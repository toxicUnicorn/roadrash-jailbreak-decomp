// PC port: the clock and the emulation of "interrupts": timer threads for the RCnt counters, delivery of VSync to
// the game at the points where it waits, and deferred SPU interrupts. Threads and locks come from SDL; precise
// waits are done with Plat_EventWait.
// ПК-порт: годинник та імітація «переривань»: потоки таймерів для лічильників RCnt, доставка VSync грі в тих
// точках, де вона чекає, і відкладені переривання SPU. Потоки й замки беремо з SDL; для точних очікувань є
// Plat_EventWait.
#include <SDL.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "port.h"

unsigned long gPortGameThread; // the game thread (main_pc.c sets it at startup) / потік гри (main_pc.c задає його під час запуску)

// Seconds since the first call / Секунди від першого виклику
double PortClock_Seconds(void) {
    static Uint64 freq, start;
    if (freq == 0) {
        freq = SDL_GetPerformanceFrequency();
        start = SDL_GetPerformanceCounter();
    }
    return (double)(SDL_GetPerformanceCounter() - start) / (double)freq;
}

static PlatEvent* sVblEvent;   // set by the PsyCross vblank thread / її встановлює потік VSync із PsyCross
static PlatEvent* sDeferEvent; // wakes the deferred-interrupt thread / будить потік відкладених переривань
static SDL_mutex* sDeferLock;
static SDL_Thread* sDeferThread;
static SDL_atomic_t sDeferQuit; // Port_TimerShutdown asks the thread to end / Port_TimerShutdown просить потік завершитися
static int DeferThread(void* arg);

// Creates the events and threads used below; main_pc.c calls it before PsyCross starts its vblank thread
// Створює події й потоки, якими користується код нижче; main_pc.c викликає її до того, як PsyCross запустить
// свій потік VSync
void Port_TimerInit(void) {
    sVblEvent = Plat_EventCreate();
    sDeferEvent = Plat_EventCreate();
    sDeferLock = SDL_CreateMutex();
    sDeferThread = SDL_CreateThread(DeferThread, "rrj_irq", NULL); // runs until Port_TimerShutdown / працює до Port_TimerShutdown
}

// ---------------------------------------------------------------- RCnt timers / таймери RCnt

typedef struct {
    double hz;
    int (*fn)(void);
    SDL_atomic_t on;
    SDL_Thread* th;
} PortTimer;

static PortTimer sTimers[4];
volatile unsigned int gPortTimerTicks;
static SDL_atomic_t sResync; // Port_ResyncTime bumps it: the timers drop the ticks they missed / Port_ResyncTime збільшує його: таймери відкидають пропущені такти

// Calls fn hz times a second while holding the "interrupt" lock; missed ticks are made up for (at most 50 in a row)
// Викликає fn із частотою hz разів на секунду, тримаючи замок «переривань»; пропущені такти надолужує (не більше
// ніж 50 підряд)
static int TimerThread(void* arg) {
    PortTimer* t = (PortTimer*)arg;
    double period = 1.0 / t->hz;
    double next = PortClock_Seconds() + period;
    int n, resync = SDL_AtomicGet(&sResync);

    while (SDL_AtomicGet(&t->on)) {
        for (n = 0; SDL_AtomicGet(&t->on) && PortClock_Seconds() >= next && n < 50; n++) {
            PortIrq_Lock();
            if (SDL_AtomicGet(&t->on)) { // the timer may have been stopped while we waited for the lock / таймер могли зупинити, поки ми чекали на замок
                t->fn();
                gPortTimerTicks++;
            }
            PortIrq_Unlock();
            next += period;
            if (SDL_AtomicGet(&sResync) != resync) { // the game was paused: no catching up / гра стояла на паузі: не надолужуємо
                resync = SDL_AtomicGet(&sResync);
                next = PortClock_Seconds() + period;
                break;
            }
        }
        if (n == 50) {
            next = PortClock_Seconds() + period;
        }
        Plat_EventWait(NULL, next - PortClock_Seconds());
    }
    return 0;
}

void PortTimer_Start(int id, double hz, int (*fn)(void)) {
    PortTimer* t = &sTimers[id];

    if (SDL_AtomicGet(&t->on)) {
        return;
    }
    if (t->th != NULL) { // a stopped thread that PortTimer_Stop did not join / зупинений потік, завершення якого PortTimer_Stop не дочекалася
        SDL_WaitThread(t->th, NULL);
    }
    t->hz = hz;
    t->fn = fn;
    SDL_AtomicSet(&t->on, 1);
    t->th = SDL_CreateThread(TimerThread, "rrj_rcnt", t);
    fprintf(stderr, "timer %d: %.1f Hz, thread %s\n", id, hz, t->th != NULL ? "started" : "FAILED");
}

// Stops the timer. If the caller holds the "interrupt" lock (or is the timer's own handler), the timer thread may
// be blocked on that lock, so we do not wait for it to finish here; PortTimer_Start joins it later.
// Зупиняє таймер. Якщо код, що викликає, тримає замок «переривань» (або це обробник самого таймера), потік
// таймера може чекати на цей замок, тож тут його завершення не чекаємо; це зробить згодом PortTimer_Start.
void PortTimer_Stop(int id) {
    PortTimer* t = &sTimers[id];

    if (!SDL_AtomicGet(&t->on)) {
        return;
    }
    SDL_AtomicSet(&t->on, 0);
    if (!PortIrq_HeldByMe() && SDL_ThreadID() != SDL_GetThreadID(t->th)) {
        SDL_WaitThread(t->th, NULL);
        t->th = NULL;
    }
}

// ---------------------------------------------------------------- VSync / VSync

// The game's VSync handler runs on the game thread (the one that owns OpenGL): the PsyCross vblank thread only
// counts frames, and the callback the game set with VSyncCallback is called from here, under the "interrupt"
// lock, at the points where the game waits: VSync(), PORT_IDLE, PORT_SPIN
// Обробник VSync гри виконується в потоці гри (тому самому, якому належить OpenGL): потік VSync із PsyCross лише
// рахує кадри, а функцію, яку гра задала через VSyncCallback, викликаємо звідси, під замком «переривань», у тих
// точках, де гра чекає: VSync(), PORT_IDLE, PORT_SPIN
extern void (*vsync_callback)(void);
static int sInPump;
static int sVblPending;

// The PsyCross vblank thread calls this after each vblank / Її викликає потік VSync із PsyCross після кожного VSync
void Port_VBlankSignal(void) {
    Plat_EventSet(sVblEvent);
}

// Called on the game thread: sleeps until the next vblank, but for at most `seconds`; returns 1 if a vblank came
// Викликають у потоці гри: спить до наступного VSync, але не довше ніж seconds секунд; повертає 1, якщо VSync
// настав
int Port_WaitVBlank(double seconds) {
    return Plat_EventWait(sVblEvent, seconds);
}

// Delivers at most one pending VSync per call (like an interrupt on the real console: the game gets some work done
// between two of them); no more than 4 are kept pending. Returns 1 if the game's handler was called.
// Доставляє не більше одного відкладеного VSync за виклик (як переривання на справжній консолі: між двома з них
// гра встигає щось зробити); у черзі тримаємо не більше ніж 4. Повертає 1, якщо обробник гри викликано.
int Port_VBlankPump(void) {
    if (SDL_ThreadID() != gPortGameThread || sInPump) {
        return 0;
    }
    sVblPending += PsyX_TakeVBlanks();
    if (sVblPending > 4) {
        sVblPending = 4;
    }
    if (vsync_callback == NULL) {
        sVblPending = 0; // no handler: the vblanks are lost, as on the real console / немає обробника: VSync пропадають, як на справжній консолі
    }
    if (sVblPending == 0) {
        return 0;
    }
    sVblPending--;
    sInPump = 1;
    // processes SDL events and copies the buttons into the PadInitDirect buffer (the game's VSync handler calls Pad_Poll)
    // обробляє події SDL і копіює стан кнопок у буфер PadInitDirect (Pad_Poll викликає обробник VSync гри)
    PsyX_UpdateInput();
    PortIrq_Lock();
    vsync_callback();
    PortIrq_Unlock();
    sInPump = 0;
    return 1;
}

// After the game stood still (the settings menu): the vblanks and timer ticks of that time are dropped, otherwise
// the game would run them all at once
// Після того як гра стояла (меню налаштувань): VSync і такти таймерів за цей час відкидаємо, інакше гра
// відпрацювала б їх усі разом
void Port_ResyncTime(void) {
    PsyX_TakeVBlanks();
    sVblPending = 0;
    SDL_AtomicAdd(&sResync, 1);
}

// One pass of a game loop that idles until VSync or another interrupt (PORT_IDLE in common.h)
// Один прохід циклу гри, що вхолосту чекає на VSync чи інше переривання (PORT_IDLE у common.h)
double gPortIdleTime; // RRJ_FPS: time spent in the game's idle loops / RRJ_FPS: час у холостих циклах гри
void Port_Idle(void) {
    int n, delivered = 0;
    double t0 = PortClock_Seconds();
    Port_ShotCheck();
    // the game is waiting, so all pending VSyncs are delivered now. Otherwise, at 45 frames/s every fifth VSync
    // would be lost and the game would run slow: its race timers count VSyncs
    // гра чекає, тож доставляємо всі відкладені VSync одразу. Інакше на 45 кадрах/с пропадав би кожен п'ятий
    // VSync і гра сповільнювалася б: її таймери перегонів рахують VSync
    for (n = 0; n < 4; n++) {
        sVblPending += PsyX_TakeVBlanks();
        if (sVblPending == 0) {
            break;
        }
        if (!Port_VBlankPump()) {
            break;
        }
        delivered = 1;
    }
    // MDEC transfers and their callbacks (Movie_DecodeCb) run on the game thread
    // передавання даних MDEC і їхні функції зворотного виклику (Movie_DecodeCb) виконуються в потоці гри
    PsyX_MDEC_Update();
    // If a VSync was delivered, return at once so that the game re-checks its condition (usually it was waiting
    // for exactly that buffer flip). Otherwise sleep until the next vblank, but for 1 ms at most: the CD, SPU and
    // timer threads set flags the game waits for without waking anyone. Sleeping after a delivery, or with a
    // timeout that Windows rounds up to 15.6 ms, made frames miss their vblank (menus 31 → 15, races 61 → 30
    // frames/s).
    // Якщо VSync доставлено, одразу повертаємося, щоб гра перевірила свою умову (зазвичай вона чекала саме на
    // цей обмін буферів). Інакше спимо до наступного VSync, але не довше ніж 1 мс: потоки CD, SPU і таймерів
    // встановлюють прапорці, на які чекає гра, нікого не будячи. Через сон після доставки чи тайм-аут, який
    // Windows округлює до 15,6 мс, кадри пропускали свій VSync (меню 31 → 15, перегони 61 → 30 кадрів/с).
    if (!delivered) {
        Port_WaitVBlank(0.001);
    }
    gPortIdleTime += PortClock_Seconds() - t0;
}

// One iteration of a busy-wait loop of the game (PORT_SPIN in common.h): counted as ~0.3 µs, about what a few
// R3000 instructions take at 33 MHz
// Одна ітерація циклу активного очікування гри (PORT_SPIN у common.h): рахуємо її за ~0,3 мкс — приблизно
// стільки тривають кілька інструкцій R3000 на 33 МГц
double gPortSpinTime;
void Port_Spin(void) {
    static double sAcc;
    sAcc += 0.3e-6;
    if (sAcc >= 1e-3) {
        double until;
        Port_VBlankPump();
        PsyX_MDEC_Update();
        until = PortClock_Seconds() + sAcc;
        sAcc = 0;
        // 1 ms of emulated busy-waiting has accumulated: sleep for that long instead of spinning
        // назбиралася 1 мс імітованого активного очікування: спимо стільки ж, а не крутимо цикл
        Plat_EventWait(NULL, until - PortClock_Seconds());
        gPortSpinTime += PortClock_Seconds() - until + 1e-3;
    }
}

// ---------------------------------------------------------------- deferred interrupts / відкладені переривання

// Deferred "interrupt": fn is called from a separate thread, under the interrupt lock, after the function that
// queued it has returned. (On the PS1 the SPU DMA signals the end of a transfer with an interrupt; PsyCross
// called the callback right away, which led to endless recursion.) Both the audio thread and the game thread add
// to the queue, so a lock guards it.
// Відкладене «переривання»: fn викликаємо з окремого потоку, під замком переривань, уже після повернення з
// функції, яка поставила його в чергу. (На PS1 DMA SPU повідомляє про кінець передавання перериванням; PsyCross
// викликав функцію зворотного виклику одразу, і виходила нескінченна рекурсія.) У чергу додають і потік звуку,
// і потік гри, тож її захищає замок.
static void (*sDeferQ[64])(void);
static unsigned sDeferHead, sDeferTail;

static int DeferThread(void* arg) {
    (void)arg;
    for (;;) {
        Plat_EventWait(sDeferEvent, -1);
        if (SDL_AtomicGet(&sDeferQuit)) return 0;
        for (;;) {
            void (*fn)(void) = NULL;
            SDL_LockMutex(sDeferLock);
            if (sDeferTail != sDeferHead) fn = sDeferQ[sDeferTail++ & 63];
            SDL_UnlockMutex(sDeferLock);
            if (fn == NULL) break;
            PortIrq_Lock();
            fn();
            PortIrq_Unlock();
        }
    }
    return 0;
}

// Leaving the game cleanly (the Switch build returns to the homebrew menu in the same process): stops the RCnt timers
// and the deferred-interrupt thread. 0 if the caller holds the interrupt lock: a timer thread may be waiting for it,
// so it cannot be joined
// Чистий вихід із гри (збірка для Switch повертається в меню homebrew у тому самому процесі): зупиняє таймери RCnt і
// потік відкладених переривань. 0, якщо той, хто викликає, тримає замок переривань: потік таймера може чекати на нього,
// тож дочекатися його завершення не можна
int Port_TimerShutdown(void) {
    int i;
    if (PortIrq_HeldByMe()) return 0;
    for (i = 0; i < 4; i++) {
        PortTimer_Stop(i);
        if (sTimers[i].th != NULL) {
            SDL_WaitThread(sTimers[i].th, NULL);
            sTimers[i].th = NULL;
        }
    }
    if (sDeferThread != NULL) {
        SDL_AtomicSet(&sDeferQuit, 1);
        Plat_EventSet(sDeferEvent);
        SDL_WaitThread(sDeferThread, NULL);
        sDeferThread = NULL;
    }
    return 1;
}

int PsyX_DeferIrq(void (*fn)(void)) {
    int queued = 0;
    if (fn == NULL || sDeferLock == NULL) return 0;
    SDL_LockMutex(sDeferLock);
    if (sDeferHead - sDeferTail < 64) { // if the queue is full, fn is dropped (never seen in practice) / якщо черга повна, fn відкидаємо (на практиці не траплялося)
        sDeferQ[sDeferHead++ & 63] = fn;
        queued = 1;
    }
    SDL_UnlockMutex(sDeferLock);
    Plat_EventSet(sDeferEvent);
    return queued;
}

// RRJ_PAD="20:start,24:cross,80+30:cross": presses buttons of pad 1 at the given seconds; a button is held for
// 0.25 s, or for the number of seconds after "+". For tests without window focus. The bit layout is the one of
// PsyCross (where pressed is 0), but here a set bit means "pressed"
// RRJ_PAD="20:start,24:cross,80+30:cross": натискає кнопки пада 1 у задані секунди; кнопка лишається натиснутою
// 0,25 с або стільки секунд, скільки вказано після «+». Для перевірок без фокуса вікна. Розташування бітів — як
// у PsyCross (де натиснута кнопка — це 0), але тут установлений біт означає «натиснуто»
static const struct { const char* name; unsigned short bit; } sPadNames[] = {
    {"select", 0x1}, {"start", 0x8}, {"up", 0x10}, {"right", 0x20}, {"down", 0x40}, {"left", 0x80},
    {"l2", 0x100}, {"r2", 0x200}, {"l1", 0x400}, {"r1", 0x800}, {"triangle", 0x1000}, {"circle", 0x2000},
    {"cross", 0x4000}, {"square", 0x8000}};

unsigned short Port_PadBit(const char* name) {
    int i;

    for (i = 0; i < (int)(sizeof(sPadNames) / sizeof(sPadNames[0])); i++) {
        if (strcmp(name, sPadNames[i].name) == 0) {
            return sPadNames[i].bit;
        }
    }
    return 0;
}

unsigned short PsyX_ForcedButtons(void) {
    static const char* script;
    static int init;
    const char* p;
    double now = PortClock_Seconds();
    unsigned short r = 0;

    if (!init) {
        script = getenv("RRJ_PAD");
        init = 1;
    }
    for (p = script; p != NULL && *p;) {
        double t = atof(p), hold = 0.25;
        const char* c = strchr(p, ':');
        const char* plus = strchr(p, '+');
        int i;
        if (c == NULL) {
            break;
        }
        if (plus != NULL && plus < c) {
            hold = atof(plus + 1);
        }
        c++;
        for (i = 0; i < (int)(sizeof(sPadNames) / sizeof(sPadNames[0])); i++) {
            size_t n = strlen(sPadNames[i].name);
            if (strncmp(c, sPadNames[i].name, n) == 0 && now >= t && now < t + hold) {
                r |= sPadNames[i].bit;
            }
        }
        p = strchr(c, ',');
        if (p != NULL) {
            p++;
        }
    }
    return r | Port_RemoteButtons();
}

