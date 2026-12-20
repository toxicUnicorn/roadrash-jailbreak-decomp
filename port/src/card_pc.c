// PC port: memory card. Slot 1 (chan 0) is the file named by RRJ_MCD, or else memcard1.mcd in the player data
// folder (128 KB: 1024 frames of 128 bytes, the format emulators use); there are no other cards. As on the PS1,
// an operation completes with an event. The event is delivered ~2 ms later from a separate thread, under the
// interrupt lock: the game's handlers start the next operation themselves, so delivering it synchronously would
// recurse.
// _card_info/_card_load raise software events (SwCARD 0xF4000001); _card_read/_card_write/_card_clear raise
// hardware ones (HwCARD 0xF0000011). The game starts a read or write sequence from its software event handler
// and ignores the first hardware IOE that follows (counter 0x994 in MemCard_OnIoEnd), so a _card_read/_card_write
// called from that handler posts one extra IOE before its own. Specifiers: 4 — IOE (done), 0x8000 — error,
// 0x100 — timeout (no card), 0x2000 — new card.
// ПК-порт: карта пам'яті. Гніздо 1 (chan 0) — це файл, заданий у RRJ_MCD, або ж memcard1.mcd у теці даних гравця
// (128 КБ: 1024 кадри по 128 байтів, формат емуляторів); інших карт немає. Як і на PS1, операція завершується
// подією. Подію доставляємо через ~2 мс з окремого потоку, під замком переривань: обробники гри самі запускають
// наступну операцію, тож синхронна доставка призвела б до рекурсії.
// _card_info/_card_load дають програмні події (SwCARD 0xF4000001), _card_read/_card_write/_card_clear — апаратні
// (HwCARD 0xF0000011). Послідовність читання чи запису гра починає з обробника програмної події й першу апаратну
// IOE після цього ігнорує (лічильник 0x994 у MemCard_OnIoEnd), тож _card_read/_card_write, викликана з цього
// обробника, надсилає одну зайву IOE перед власною. Специфікатори: 4 — IOE (готово), 0x8000 — помилка, 0x100 —
// тайм-аут (немає карти), 0x2000 — нова карта.
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "port.h"

#define PATH_LEN 260

#define CARD_SIZE 0x20000
#define EV_SW 0xF4000001u
#define EV_HW 0xF0000011u
// event specifiers / специфікатори подій
#define SPEC_IOE 4         // operation done / операцію виконано
#define SPEC_TIMEOUT 0x100 // no card / немає карти
#define SPEC_NEWCARD 0x2000
#define SPEC_ERROR 0x8000
#define CARD_FRAMES 1024   // 128-byte frames / кадрів по 128 байтів

static unsigned char sCard[CARD_SIZE];
static int sCardOk = -1;
static int sCardNew = 1;
static char sCardPath[PATH_LEN];
static SDL_sem* sCardEv;    // wakes the card thread / будить потік карти
static SDL_mutex* sCardCs;  // guards the event queue / захищає чергу подій
static SDL_Thread* sCardThread;
static SDL_sem* sCardDone;  // the thread posts it as it ends / потік подає його, завершуючись
static SDL_atomic_t sCardQuit; // PortCard_Close asks the thread to end / PortCard_Close просить потік завершитися
static SDL_atomic_t sCardSaving; // a save is under way (snapshot taken, file not written yet) / триває збереження (знімок зроблено, файл ще не записано)
static struct { unsigned int desc; int spec; } sCardQ[32];
static int sCardHead, sCardTail;
static SDL_atomic_t sCardDirty; // the card has changed since it was last saved to the file / карта змінилася після останнього збереження у файл
static SDL_atomic_t sCardWrote; // SDL_GetTicks of the last write by the game / SDL_GetTicks останнього запису гри

static void CardTouched(void) {
    SDL_AtomicSet(&sCardWrote, (int)SDL_GetTicks());
    SDL_AtomicSet(&sCardDirty, 1);
}
static int sCardLog = -1;        // RRJ_CARDLOG

static void CardChecksum(unsigned char* f) {
    unsigned char x = 0;
    int i;
    for (i = 0; i < 127; i++) x ^= f[i];
    f[127] = x;
}

// Makes an empty formatted card: "MC" in frame 0, 15 free directory entries and an empty list of bad sectors
// Створює порожню відформатовану карту: «MC» у кадрі 0, 15 вільних записів каталогу й порожній список
// пошкоджених секторів
static void CardFormat(void) {
    int i;
    memset(sCard, 0, CARD_SIZE);
    sCard[0] = 'M';
    sCard[1] = 'C';
    CardChecksum(sCard);
    for (i = 1; i < 16; i++) {
        unsigned char* f = sCard + i * 128;
        f[0] = 0xA0;
        f[8] = f[9] = 0xFF;
        CardChecksum(f);
    }
    for (i = 16; i < 36; i++) {
        unsigned char* f = sCard + i * 128;
        memset(f, 0xFF, 4);
        f[8] = f[9] = 0xFF;
        CardChecksum(f);
    }
    memcpy(sCard + 63 * 128, sCard, 128);
}

// One save by the game is a burst of ~70 frame writes, so the file is written once, 200 ms after the last of them
// Одне збереження в грі — це серія з ~70 записів кадрів, тож файл пишемо один раз, через 200 мс після
// останнього з них
#define CARD_SAVE_DELAY_MS 200

static int CardQuiet(void) {
    // signed: a write during the subtraction gives a small negative age, not a huge one / зі знаком: запис під час віднімання дає малий від'ємний вік, а не величезний
    return SDL_AtomicGet(&sCardDirty) && (Sint32)(SDL_GetTicks() - (Uint32)SDL_AtomicGet(&sCardWrote)) >= CARD_SAVE_DELAY_MS;
}

// Saves the card: writes a temporary file and then replaces the card file with it, so a crash in the middle of
// saving cannot leave a truncated card. What is written is a snapshot taken under the interrupt lock, so the
// game can keep writing to the card meanwhile.
// Зберігає карту: пише тимчасовий файл і вже ним замінює файл карти, тож збій посеред збереження не лишить
// обрізаної карти. Записуємо знімок, зроблений під замком переривань, тож гра тим часом може писати на карту
// далі.
// Returns 0 when another save is under way: one at a time, and the flag is taken together with the snapshot under
// the interrupt lock
// Повертає 0, коли вже триває інше збереження: по одному за раз, а прапорець беремо разом зі знімком під замком
// переривань
// lockMs < 0: waits for the interrupt lock as long as it takes; otherwise (at exit) at most lockMs, then the snapshot is
// taken without it: the game no longer runs, and a thread stuck with the lock must not lose the save
// lockMs < 0: чекає на замок переривань скільки треба; інакше (на виході) не довше за lockMs, потім знімок робимо без
// нього: гра вже не працює, а потік, що застряг із замком, не має коштувати збереження
// quiet: saves only when the last write is CARD_SAVE_DELAY_MS old. Checked under the lock, so a burst of writes that begins
// just before the snapshot postpones the save
// quiet: зберігає, лише коли від останнього запису минуло CARD_SAVE_DELAY_MS. Перевіряємо під замком, тож серія записів, що
// почалася перед самим знімком, відкладає збереження
static int CardSaveTry(int lockMs, int quiet) {
    static unsigned char snap[CARD_SIZE];
    char tmp[PATH_LEN + 8];
    FILE* f;
    int ok, locked = 1;
    if (sCardPath[0] == 0) return 1; // saves are off / збереження вимкнено
    if (lockMs < 0) {
        PortIrq_Lock();
    } else if (!PortIrq_LockFor(lockMs)) {
        locked = 0;
        fprintf(stderr, "CARD: the interrupt lock is held by thread %X, saving without it\n", (unsigned)PortIrq_Owner());
    }
    if ((quiet && !CardQuiet()) || !SDL_AtomicCAS(&sCardSaving, 0, 1)) {
        if (locked) PortIrq_Unlock();
        return 0;
    }
    memcpy(snap, sCard, CARD_SIZE);
    SDL_AtomicSet(&sCardDirty, 0);
    if (locked) PortIrq_Unlock();
    snprintf(tmp, sizeof(tmp), "%s.tmp", sCardPath);
    f = fopen(tmp, "wb");
    if (f == NULL) {
        fprintf(stderr, "CARD: cannot write %s\n", tmp);
    } else {
        ok = fwrite(snap, 1, CARD_SIZE, f) == CARD_SIZE;
        ok = fclose(f) == 0 && ok;
        if (!ok || !Plat_ReplaceFile(tmp, sCardPath)) {
            fprintf(stderr, "CARD: save to %s failed\n", sCardPath);
            Plat_DeleteFile(tmp);
        }
    }
    SDL_AtomicSet(&sCardSaving, 0);
    return 1;
}

static void CardSave(void) {
    CardSaveTry(-1, 0);
}

static int sInSw; // the software event handler is running now / зараз працює обробник програмної події

static void CardDeliver(unsigned int desc, int spec) {
    sInSw = desc == EV_SW;
    Port_DeliverEvent(desc, spec);
    sInSw = 0;
}

// At exit: a save under way finishes first (it no longer needs the interrupt lock, which exit() may be holding), then
// whatever is still unsaved is written. The dirty flag is cleared when the snapshot is taken, so without the wait an
// exit during a save would end the process before the file was written
// На виході: спершу завершується поточне збереження (замок переривань, який exit() може тримати, йому вже не потрібен),
// потім записуємо те, що ще не збережено. Прапорець змін скидаємо під час знімка, тож без очікування вихід посеред
// збереження завершив би процес, перш ніж файл записано
// Bounded (about 4 s at worst; the whole PortCard_Close about 8 s), so that the exit cannot hang here
// Обмежене (у найгіршому разі близько 4 с; уся PortCard_Close — близько 8 с), щоб вихід тут не зависав
static void CardFlush(void) {
    Uint32 start = SDL_GetTicks();
    for (;;) {
        if (SDL_AtomicGet(&sCardSaving)) {
            if (SDL_GetTicks() - start > 3000) {
                fprintf(stderr, "CARD: a save did not finish in 3 s\n");
                break;
            }
            SDL_Delay(1);
            continue;
        }
        if (!SDL_AtomicGet(&sCardDirty) || CardSaveTry(1000, 0)) break;
    }
}

static int CardThread(void* arg);

// Leaving the game cleanly: writes what is unsaved and ends the card thread (the caller does not hold the interrupt
// lock)
// Чистий вихід із гри: записує незбережене й завершує потік карти (той, хто викликає, не тримає замка переривань)
// The thread is joined only once it has said it is done: if it is stuck (in an event handler, waiting for the
// interrupt lock), it is left behind and the exit goes on
// Потоку дочікуємося лише тоді, коли він повідомив, що завершився: якщо він застряг (в обробнику події, чекаючи на
// замок переривань), лишаємо його й вихід триває
void PortCard_Close(void) {
    if (sCardThread == NULL) return;
    fprintf(stderr, "CARD: close: flush\n");
    CardFlush();
    fprintf(stderr, "CARD: close: thread\n");
    SDL_AtomicSet(&sCardQuit, 1);
    SDL_SemPost(sCardEv);
    if (SDL_SemWaitTimeout(sCardDone, 2000) == 0) {
        SDL_WaitThread(sCardThread, NULL);
    } else {
        fprintf(stderr, "CARD: the card thread did not end (interrupt lock held by %X), left behind\n",
                (unsigned)PortIrq_Owner());
        // not detached: SDL's thread on the Switch would free the stack of a thread that is still running; it stays
        // blocked until the process ends
        // не від'єднуємо: потік SDL на Switch звільнив би стек потоку, що ще працює; він лишається заблокованим до
        // кінця процесу
    }
    sCardThread = NULL;
    CardFlush(); // anything the thread saw last / те, що потік побачив останнім
    fprintf(stderr, "CARD: close: done\n");
}

// Saves the file when the game has not written to the card for a while. Counted from the last write, not from the last
// event: the save screen asks for the state of the card hundreds of times a second, each time from the handler of the
// event before, so the queue never gets empty there, and "Game Saved" was shown while the file was not written yet
// Зберігає файл, коли гра вже якийсь час не писала на карту. Відлік від останнього запису, а не від останньої події:
// екран збереження питає стан карти сотні разів на секунду, щоразу з обробника попередньої події, тож черга там ніколи не
// порожніє, і «Game Saved» було на екрані, поки файл ще не записано
static void CardSaveIfQuiet(void) {
    if (CardQuiet()) { // without the lock first: this runs after every event / спершу без замка: це виконується після кожної події
        CardSaveTry(-1, 1);
    }
}

static int CardThread(void* arg) {
    (void)arg;
    fprintf(stderr, "CARD: thread %X\n", (unsigned)SDL_ThreadID()); // for the exit log / для журналу виходу
    for (;;) {
        int r = SDL_AtomicGet(&sCardDirty) ? SDL_SemWaitTimeout(sCardEv, CARD_SAVE_DELAY_MS) : SDL_SemWait(sCardEv);
        if (SDL_AtomicGet(&sCardQuit)) break; // PortCard_Close saves it itself / PortCard_Close збереже сам
        CardSaveIfQuiet();
        if (r == SDL_MUTEX_TIMEDOUT) continue;
        for (;;) {
            unsigned int desc;
            int spec;
            SDL_LockMutex(sCardCs);
            if (sCardTail == sCardHead) {
                SDL_UnlockMutex(sCardCs);
                break;
            }
            desc = sCardQ[sCardTail & 31].desc;
            spec = sCardQ[sCardTail & 31].spec;
            sCardTail++;
            SDL_UnlockMutex(sCardCs);
            SDL_Delay(2);
            PortIrq_Lock();
            // not after the exit has begun: the game's handlers would run while its subsystems are being shut down
            // не після початку виходу: обробники гри працювали б, поки її підсистеми вимикаються
            if (!SDL_AtomicGet(&sCardQuit)) CardDeliver(desc, spec);
            PortIrq_Unlock();
            if (SDL_AtomicGet(&sCardQuit)) break;
            CardSaveIfQuiet();
        }
    }
    SDL_SemPost(sCardDone);
    return 0;
}

static void CardPost(unsigned int desc, int spec) {
    if (sCardLog) fprintf(stderr, "[%.2f] CARD: event %s %X\n", PortClock_Seconds(), desc == EV_SW ? "Sw" : "Hw", spec);
    SDL_LockMutex(sCardCs);
    if (sCardHead - sCardTail >= 32) { // the queue is full; never seen, as the game waits for each event / черга повна; не траплялося, бо гра чекає на кожну подію
        SDL_UnlockMutex(sCardCs);
        fprintf(stderr, "CARD: event queue full, event dropped\n");
        return;
    }
    sCardQ[sCardHead & 31].desc = desc;
    sCardQ[sCardHead & 31].spec = spec;
    sCardHead++;
    SDL_UnlockMutex(sCardCs);
    SDL_SemPost(sCardEv);
}

static void CardOpen(void) {
    FILE* f;
    if (sCardOk >= 0) return;
    sCardLog = getenv("RRJ_CARDLOG") != NULL;
    sCardCs = SDL_CreateMutex();
    atexit(CardFlush); // in case the window is closed right after a save / на випадок, якщо вікно закриють одразу після збереження
    sCardEv = SDL_CreateSemaphore(0);
    sCardDone = SDL_CreateSemaphore(0);
    sCardThread = SDL_CreateThread(CardThread, "rrj_card", NULL); // runs until PortCard_Close / працює до PortCard_Close
    if (getenv("RRJ_MCD") != NULL) {
        snprintf(sCardPath, sizeof(sCardPath), "%s", getenv("RRJ_MCD"));
    } else {
        // started from the repository root: the card is port/memcard1.mcd; otherwise it is memcard1.mcd in the
        // player data folder (Documents)
        // запуск із кореня репозиторію: карта — port/memcard1.mcd; інакше це memcard1.mcd у теці даних гравця
        // (Документи)
        if (Plat_PathKind("port/src/api_pc.c") == 1) { // started from the repository root / запуск з кореня репозиторію
            snprintf(sCardPath, sizeof(sCardPath), "port/memcard1.mcd");
        } else {
            snprintf(sCardPath, sizeof(sCardPath), "%s/memcard1.mcd", gPortDataDir);
        }
    }
    f = fopen(sCardPath, "rb");
    if (f != NULL && fread(sCard, 1, CARD_SIZE, f) == CARD_SIZE) {
        fclose(f);
        fprintf(stderr, "CARD: %s\n", sCardPath);
    } else {
        if (f != NULL) {
            // a damaged card is kept as .bad, not overwritten / пошкоджену карту зберігаємо як .bad, не перезаписуємо
            char bad[PATH_LEN + 8];
            fclose(f);
            snprintf(bad, sizeof(bad), "%s.bad", sCardPath);
            Plat_ReplaceFile(sCardPath, bad);
            fprintf(stderr, "CARD: %s is damaged, kept as %s\n", sCardPath, bad);
        } else if (Plat_PathKind(sCardPath) != 0) {
            fprintf(stderr, "CARD: cannot read %s, saves are off for this run\n", sCardPath);
            CardFormat();
            sCardPath[0] = 0;
            sCardOk = 1;
            return;
        }
        CardFormat();
        CardSave();
        fprintf(stderr, "CARD: new empty card %s\n", sCardPath);
    }
    sCardOk = 1;
}

// Checks the slot: chan 0 has a card; for any other slot a timeout event is posted
// Перевіряє гніздо: у chan 0 карта є; для будь-якого іншого гнізда надсилаємо подію тайм-ауту
static int CardValid(int chan, unsigned int desc) {
    CardOpen();
    if (chan != 0) {
        CardPost(desc, SPEC_TIMEOUT);
        return 0;
    }
    return 1;
}

void InitCARD(int val) {
    (void)val;
    CardOpen();
}
int StartCARD(void) {
    return 1;
}
int StopCARD(void) {
    return 1;
}
void _bu_init(void) {
}
int _card_auto(int val) {
    return 1;
}
int _card_info(int chan) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_info(%d)\n", chan);
    if (CardValid(chan, EV_SW)) {
        CardPost(EV_SW, sCardNew ? SPEC_NEWCARD : SPEC_IOE);
        sCardNew = 0;
    }
    return 1;
}
int _card_load(int chan) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_load(%d)\n", chan);
    if (CardValid(chan, EV_SW)) {
        CardPost(EV_SW, SPEC_IOE);
    }
    return 1;
}
int _card_clear(int chan) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_clear(%d)\n", chan);
    if (CardValid(chan, EV_HW)) CardPost(EV_HW, SPEC_IOE);
    return 1;
}
int _card_read(int chan, int block, unsigned char* buf) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_read(%d, %d)\n", chan, block);
    if (CardValid(chan, EV_HW)) {
        if (sInSw) CardPost(EV_HW, SPEC_IOE);
        if (block >= 0 && block < CARD_FRAMES) memcpy(buf, sCard + block * 128, 128);
        CardPost(EV_HW, block >= 0 && block < CARD_FRAMES ? SPEC_IOE : SPEC_ERROR);
    }
    return 1;
}
int _card_write(int chan, int block, unsigned char* buf) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_write(%d, %d)\n", chan, block);
    if (CardValid(chan, EV_HW)) {
        if (sInSw) CardPost(EV_HW, SPEC_IOE);
        if (block >= 0 && block < CARD_FRAMES) {
            PortIrq_Lock(); // not halfway through a save's snapshot / не посеред знімка для збереження
            memcpy(sCard + block * 128, buf, 128);
            CardTouched(); // CardThread saves the file once the burst of writes ends / CardThread збереже файл, коли серія записів закінчиться
            PortIrq_Unlock();
        }
        CardPost(EV_HW, block >= 0 && block < CARD_FRAMES ? SPEC_IOE : SPEC_ERROR);
    }
    return 1;
}
