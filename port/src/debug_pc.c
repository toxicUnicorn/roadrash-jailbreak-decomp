// PC port: developer diagnostics. Everything here is off unless an environment variable switches it on, so it
// costs nothing in a normal run (see port/README.md for the variables).
// ПК-порт: діагностика для розробників. Усе тут вимкнено, доки його не ввімкне змінна середовища, тож у
// звичайному запуску воно нічого не коштує (змінні — у port/README.md).
#include <SDL.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "port.h"

int StoreImage(PortRect* r, unsigned int* p);
int DrawSync(int mode);

// Game data that the diagnostics read (symbols with absolute PS1 addresses from port/gen/syms.s)
// Дані гри, які читає діагностика (символи з абсолютними адресами PS1 з port/gen/syms.s)
PORT_PS1_PTR_EXTERN(unsigned char, gGameState);
#define GAME_STATE PORT_PS1_PTR(unsigned char, gGameState)

// Writes a 24-bit BMP header for w×h / Пише заголовок 24-бітного BMP для w×h
static void BmpHeader(FILE* f, int w, int h) {
    unsigned char hdr[54] = {'B', 'M'};
    *(unsigned int*)(hdr + 2) = 54 + w * h * 3;
    *(unsigned int*)(hdr + 10) = 54;
    *(unsigned int*)(hdr + 14) = 40;
    *(int*)(hdr + 18) = w;
    *(int*)(hdr + 22) = h;
    *(unsigned short*)(hdr + 26) = 1;
    *(unsigned short*)(hdr + 28) = 24;
    fwrite(hdr, 1, 54, f);
}

// What the window actually shows: the whole OpenGL front buffer (its size in pixels, which a Windows display scale
// makes larger than the window's size), into the BMP file name
// Те, що насправді показує вікно: увесь передній буфер OpenGL (його розмір у пікселях, який масштаб екрана Windows
// робить більшим за розмір вікна), у файл BMP name
#ifdef _WIN32
static void ScreenShot(const char* name) {
    extern void __stdcall glReadBuffer(unsigned int);
    extern void __stdcall glReadPixels(int, int, int, int, unsigned int, unsigned int, void*);
    extern void __stdcall glPixelStorei(unsigned int, int);
    extern void __stdcall glGetIntegerv(unsigned int, int*);
    void(__stdcall * bind)(unsigned int, unsigned int);
    int w = 640, h = 480, prev = 0;
    unsigned char* rgb;
    FILE* f;

    if (SDL_GL_GetCurrentWindow() != NULL) SDL_GL_GetDrawableSize(SDL_GL_GetCurrentWindow(), &w, &h);
    w &= ~3; // BMP rows without padding / рядки BMP без вирівнювання
    rgb = (unsigned char*)malloc((size_t)w * h * 3);
    if (rgb == NULL) {
        return;
    }
    // PsyCross draws into a framebuffer of its own, which is the bound one between frames: read the window's
    // PsyCross малює у власний фреймбуфер, і між кадрами прив'язаний саме він: читаємо з фреймбуфера вікна
    bind = (void(__stdcall*)(unsigned int, unsigned int))SDL_GL_GetProcAddress("glBindFramebuffer");
    glGetIntegerv(0x8CAA, &prev); // GL_READ_FRAMEBUFFER_BINDING
    if (bind != NULL) bind(0x8CA8, 0); // GL_READ_FRAMEBUFFER
    glReadBuffer(0x0404);                          // GL_FRONT
    glPixelStorei(0x0D05, 1);                      // GL_PACK_ALIGNMENT
    glReadPixels(0, 0, w, h, 0x80E0, 0x1401, rgb); // GL_BGR, GL_UNSIGNED_BYTE
    if (bind != NULL) bind(0x8CA8, (unsigned int)prev);
    f = fopen(name, "wb");
    if (f != NULL) {
        BmpHeader(f, w, h);
        fwrite(rgb, 1, (size_t)w * h * 3, f);
        fclose(f);
    }
    free(rgb);
}
#else
static void ScreenShot(const char* name) { // reads the GL front buffer through the Windows GL entry points / читає передній буфер GL через точки входу GL з Windows
    (void)name;
}
#endif

// RRJ_SHOT="4,9,16": at each of these seconds after start, writes the whole VRAM (1024×512, 15-bit) to
// vram_<s>.bmp and the window's front buffer to screen_<s>.bmp in the player data folder. Runs on the game
// (OpenGL) thread.
// RRJ_SHOT="4,9,16": на кожній із цих секунд після запуску записує всю VRAM (1024×512, 15 бітів) у vram_<с>.bmp,
// а передній буфер вікна — у screen_<с>.bmp у теці даних гравця. Виконується в потоці гри (OpenGL).
static void DumpVram(int sec) {
    static unsigned short px[1024 * 512];
    static unsigned char line[1024 * 3];
    PortRect r = {0, 0, 1024, 512};
    char name[PORT_PATH_MAX];
    FILE* f;
    int x, y;

    DrawSync(0);
    StoreImage(&r, (unsigned int*)px);
    snprintf(name, sizeof(name), "%s/vram_%d.bmp", gPortDataDir, sec);
    f = fopen(name, "wb");
    if (f == NULL) {
        return;
    }
    BmpHeader(f, 1024, 512);
    for (y = 511; y >= 0; y--) {
        for (x = 0; x < 1024; x++) {
            unsigned short c = px[y * 1024 + x];
            line[x * 3 + 0] = (unsigned char)(((c >> 10) & 31) << 3);
            line[x * 3 + 1] = (unsigned char)(((c >> 5) & 31) << 3);
            line[x * 3 + 2] = (unsigned char)((c & 31) << 3);
        }
        fwrite(line, 1, sizeof(line), f);
    }
    fclose(f);
    fprintf(stderr, "VRAM snapshot: %s\n", name);

    snprintf(name, sizeof(name), "%s/screen_%d.bmp", gPortDataDir, sec);
    ScreenShot(name);
}

// Takes the RRJ_SHOT screenshots when their time comes; called from VSync and Port_Idle (on the game thread)
// Робить знімки RRJ_SHOT, коли настає їхній час; її викликають VSync і Port_Idle (у потоці гри)
void Port_ShotCheck(void) {
    static const char* shots;
    static int next = -2;
    static double quitAt = -2;

    // RRJ_QUIT=<s>: leaves the game at that second as the settings menu's Quit does (tests of the exit path)
    // RRJ_QUIT=<с>: виходить із гри в цю секунду так само, як пункт Quit меню налаштувань (перевірка виходу)
    if (quitAt == -2) quitAt = getenv("RRJ_QUIT") ? atof(getenv("RRJ_QUIT")) : -1;
    if (quitAt >= 0 && PortClock_Seconds() >= quitAt) {
        fprintf(stderr, "[%.2f] RRJ_QUIT\n", PortClock_Seconds());
        exit(0);
    }

    if (next == -2) {
        shots = getenv("RRJ_SHOT");
        next = shots ? atoi(shots) : -1;
    }
    if (next >= 0 && PortClock_Seconds() >= next) {
        DumpVram(next);
        shots = strchr(shots, ',');
        next = shots ? atoi(++shots) : -1;
    }
    // RRJ_BURST="sec,count,ms": count screenshots burst_<n>.bmp, ms apart, from second sec (to see motion)
    // RRJ_BURST="сек,кількість,мс": count знімків burst_<n>.bmp з кроком ms мс, починаючи із секунди sec (щоб побачити рух)
    {
        static int sBurst = -2, sCount, sStep, sDone;
        static double sNext;
        if (sBurst == -2) {
            const char* b = getenv("RRJ_BURST");
            sBurst = -1;
            if (b != NULL && sscanf(b, "%d,%d,%d", &sBurst, &sCount, &sStep) != 3) sBurst = -1;
            sNext = sBurst;
        }
        if (sBurst >= 0 && sDone < sCount && PortClock_Seconds() >= sNext) {
            char name[PORT_PATH_MAX];
            snprintf(name, sizeof(name), "%s/burst_%03d.bmp", gPortDataDir, sDone++);
            ScreenShot(name);
            sNext = PortClock_Seconds() + sStep / 1000.0;
        }
    }
}

void Port_Log(const char* msg) {
    fprintf(stderr, "[%.2f] %s\n", PortClock_Seconds(), msg);
}

static int StateLogOn(void) {
    static int on = -1;
    if (on < 0) on = getenv("RRJ_STATELOG") != NULL;
    return on;
}

// RRJ_STATELOG: logs every change of the game mode (gGameState->mode); checked at each VSync
// RRJ_STATELOG: пише в журнал кожну зміну режиму гри (gGameState->mode); перевіряємо на кожному VSync
void Port_StateLog(void) {
    static int lastMode = -1;
    int m;
    if (!StateLogOn()) return;
    m = GAME_STATE ? GAME_STATE[0] : -1;
    if (m != lastMode) {
        fprintf(stderr, "[%.2f] state: mode=%d\n", PortClock_Seconds(), m);
        lastMode = m;
    }
}

// RRJ_STATELOG: the main loop reports where the mode changed (PORT_TRACE_MODE in src/main.c)
// RRJ_STATELOG: головний цикл повідомляє, де змінився режим (PORT_TRACE_MODE у src/main.c)
void Port_TraceMode(const char* tag) {
    static int last = -1;
    if (!StateLogOn() || !GAME_STATE || GAME_STATE[0] == last) return;
    fprintf(stderr, "[%.2f] mode %d -> %d after %s (unk1=%d unk2=%d unk3=%d unk28=%d)\n", PortClock_Seconds(), last,
            GAME_STATE[0], tag, GAME_STATE[1], GAME_STATE[2], GAME_STATE[3], GAME_STATE[0x28]);
    last = GAME_STATE[0];
}

#ifdef _WIN32 // the watchdog and the profiler read the game thread's context through the Windows API / сторож і профайлер читають контекст потоку гри через Windows API
// Watchdog (RRJ_WATCH=seconds): at that interval it samples the EIP and the EBP frame chain of the game thread,
// which shows where the game is "stuck". The thread is resumed before anything is printed: if it was suspended
// while holding the stdio lock, printing would deadlock.
// Сторож (RRJ_WATCH=секунди): із таким інтервалом зчитує EIP і ланцюжок кадрів EBP потоку гри — так видно, де
// гра «застрягла». Потік відновлюємо ще до друку: якби його зупинили саме тоді, коли він тримав замок stdio,
// друк завис би назавжди.
static HANDLE sMainThread;
static DWORD WINAPI Watchdog(LPVOID arg) {
    int period = (int)(INT_PTR)arg;
    size_t chain[25];
    int i, n;

    for (;;) {
        CONTEXT c;
        size_t* bp;
        Sleep(period * 1000);
        SuspendThread(sMainThread);
        c.ContextFlags = CONTEXT_CONTROL;
        GetThreadContext(sMainThread, &c);
        chain[0] = CTX_IP(&c);
        bp = (size_t*)CTX_BP(&c);
        for (n = 1; n < 25 && bp != NULL && !IsBadReadPtr(bp, 2 * sizeof(size_t)); n++) {
            chain[n] = bp[1];
            bp = (size_t*)bp[0];
        }
        ResumeThread(sMainThread);
        fprintf(stderr, "stack:");
        for (i = 0; i < n; i++) fprintf(stderr, " %08llX", (unsigned long long)chain[i]);
        fprintf(stderr, "\n");
        fflush(stderr);
    }
    return 0;
}

// RRJ_PROF=t0 or t0,n: starting at second t0, samples the game thread's EIP for n seconds (5; at ~1 kHz) and writes
// the addresses, the most frequent first, to prof.txt in the current directory
// RRJ_PROF=t0 або t0,n: починаючи із секунди t0, протягом n секунд (5) зчитує EIP потоку гри (з частотою ~1 кГц) і
// записує адреси, найчастіші першими, у prof.txt у поточному каталозі
static DWORD WINAPI ProfThread(LPVOID arg) {
    static size_t addr[8192];
    static unsigned cnt[8192];
    int nAddr = 0, i, j, total = 0;
    const char* comma = strchr(getenv("RRJ_PROF"), ',');
    double t0 = atof(getenv("RRJ_PROF")), len = comma != NULL ? atof(comma + 1) : 5;
    HANDLE th = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, gPortGameThread);
    FILE* f;
    (void)arg;
    while (PortClock_Seconds() < t0) Sleep(50);
    while (PortClock_Seconds() < t0 + len) {
        CONTEXT c;
        c.ContextFlags = CONTEXT_CONTROL;
        SuspendThread(th);
        if (GetThreadContext(th, &c)) {
            size_t a = CTX_IP(&c);
            static size_t lo, hi;
            if (!lo) {
                unsigned char* m = (unsigned char*)GetModuleHandle(NULL);
                IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(m + ((IMAGE_DOS_HEADER*)m)->e_lfanew);
                lo = (size_t)m; hi = lo + nt->OptionalHeader.SizeOfImage;
            }
            // the sample is inside a system DLL: take instead the first return address along the EBP chain that
            // lies in the exe
            // семпл потрапив у системну DLL: беремо натомість першу адресу повернення в ланцюжку EBP, яка
            // лежить в exe
            if (a < lo || a >= hi) {
                size_t* fp = (size_t*)CTX_BP(&c);
                int k;
                for (k = 0; k < 24 && fp && !IsBadReadPtr(fp, 2 * sizeof(size_t)); k++) {
                    if (fp[1] >= lo && fp[1] < hi) { a = fp[1]; break; }
                    fp = (size_t*)fp[0];
                }
            }
            for (i = 0; i < nAddr && addr[i] != a; i++) {}
            if (i == nAddr && nAddr < 8192) { addr[nAddr] = a; cnt[nAddr++] = 0; }
            if (i < nAddr) cnt[i]++;
            total++;
        }
        ResumeThread(th);
        Sleep(1);
    }
    f = fopen("prof.txt", "w");
    if (f == NULL) f = stderr;
    for (j = 0; j < nAddr; j++) {
        int best = -1;
        for (i = 0; i < nAddr; i++) if (cnt[i] && (best < 0 || cnt[i] > cnt[best])) best = i;
        if (best < 0) break;
        fprintf(f, "%u %08llX\n", cnt[best], (unsigned long long)addr[best]);
        cnt[best] = 0;
    }
    fprintf(f, "total %d\n", total);
    if (f != stderr) fclose(f);
    return 0;
}

static void ProfStart(void) {
    if (getenv("RRJ_PROF")) CloseHandle(CreateThread(NULL, 0, ProfThread, NULL, 0, NULL));
}

#endif

// Starts the diagnostics threads (must be called on the game thread)
// Запускає потоки діагностики (викликати треба в потоці гри)
void Port_DebugStart(void) {
#ifdef _WIN32
    const char* w = getenv("RRJ_WATCH");
    if (w != NULL) {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &sMainThread, 0, FALSE,
                        DUPLICATE_SAME_ACCESS);
        CreateThread(NULL, 0, Watchdog, (LPVOID)(INT_PTR)atoi(w), 0, NULL);
    }
    ProfStart();
#endif
}
