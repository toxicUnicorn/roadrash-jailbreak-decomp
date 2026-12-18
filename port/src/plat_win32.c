// PC port: the Windows-specific services used by the portable parts of the port (declared in port.h as Plat_*).
// Porting to another OS means replacing this file; threads, locks and timing in the rest of the code go through SDL.
// ПК-порт: служби, специфічні для Windows, які використовують переносні частини порту (оголошені в port.h як
// Plat_*). Щоб перенести порт на іншу ОС, досить замінити цей файл; потоки, замки й відлік часу в решті коду
// працюють через SDL.
#include <windows.h>
#include <stdio.h>
#include "port.h"

// Atomically replaces dst with src (both must be on the same volume) and waits until the change is on disk
// Атомарно замінює dst файлом src (обидва мають бути на одному томі) й чекає, доки зміну буде записано на диск
int Plat_ReplaceFile(const char* src, const char* dst) {
    return MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

int Plat_FixedScreen(void) {
    return 0;
}

int Plat_SupersampleMode(int i, int* w, int* h) {
    (void)i;
    (void)w;
    (void)h;
    return 0;
}

int Plat_ResolutionLocked(int* w, int* h) {
    (void)w;
    (void)h;
    return 0;
}

int Plat_AudioSamples(void) {
    return 512;
}

void Plat_WorkerThread(void) {
}

// What path is: 1 — a regular file, 2 — a directory, 0 — it does not exist
// Чим є path: 1 — звичайний файл, 2 — тека, 0 — такого шляху немає
int Plat_PathKind(const char* path) {
    DWORD a = GetFileAttributesA(path);
    if (a == INVALID_FILE_ATTRIBUTES) return 0;
    return (a & FILE_ATTRIBUTE_DIRECTORY) ? 2 : 1;
}

int Plat_DeleteFile(const char* path) {
    return DeleteFileA(path) != 0;
}

// ---------------------------------------------------------------- events and precise waits / події й точні очікування

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

// An auto-reset event: one Plat_EventSet wakes one Plat_EventWait
// Подія з автоскиданням: один Plat_EventSet будить один Plat_EventWait
PlatEvent* Plat_EventCreate(void) {
    return (PlatEvent*)CreateEventA(NULL, FALSE, FALSE, NULL);
}

void Plat_EventSet(PlatEvent* ev) {
    if (ev != NULL) SetEvent((HANDLE)ev);
}

// Waits for ev for at most `seconds` (no limit if seconds < 0; just sleeps if ev is NULL); returns 1 if ev was
// set. It uses a high-resolution waitable timer (Windows 10 1803+), which is accurate to well under 1 ms. Sleep
// and ordinary wait timeouts can be rounded up to 15.6 ms on Windows 11 even with timeBeginPeriod(1); that
// halved the frame rate and made the emulated CD drive deliver sectors too slowly.
// Чекає на ev не довше ніж seconds секунд (без обмеження, якщо seconds < 0; просто спить, якщо ev дорівнює
// NULL); повертає 1, якщо ev встановили. Користується таймером очікування високої роздільності (Windows 10
// 1803+), точним до часток мілісекунди. Sleep і звичайні тайм-аути очікування на Windows 11 можуть
// округлюватися до 15,6 мс навіть з timeBeginPeriod(1); через це частота кадрів падала вдвічі, а імітований
// CD-привід видавав сектори надто повільно.
int Plat_EventWait(PlatEvent* ev, double seconds) {
    static __thread HANDLE timer;
    static int warned;
    HANDLE h[2];
    LARGE_INTEGER due;
    DWORD r;

    if (seconds < 0) {
        return ev != NULL && WaitForSingleObject((HANDLE)ev, INFINITE) == WAIT_OBJECT_0;
    }
    if (seconds == 0) {
        return ev != NULL && WaitForSingleObject((HANDLE)ev, 0) == WAIT_OBJECT_0;
    }
    if (timer == NULL) {
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (timer == NULL) {
            timer = CreateWaitableTimerW(NULL, FALSE, NULL); // older Windows: only a low-resolution timer / старіша Windows: лише таймер низької роздільності
            if (!warned) {
                warned = 1;
                fprintf(stderr, "warning: no high-resolution timer, frame pacing may be uneven\n");
            }
        }
    }
    due.QuadPart = -(LONGLONG)(seconds * 1e7); // negative = relative time, in 100 ns units / від'ємне значення — відносний час, в одиницях по 100 нс
    SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE);
    h[0] = timer;
    h[1] = (HANDLE)ev;
    r = WaitForMultipleObjects(ev != NULL ? 2 : 1, h, FALSE, INFINITE);
    if (r != WAIT_OBJECT_0) {
        CancelWaitableTimer(timer);
    }
    return r == WAIT_OBJECT_0 + 1;
}

// ---------------------------------------------------------------- settings file / файл налаштувань

// rrj.ini in the player data folder: [section] key=value. Plat_IniGet copies the value (or def) into out
// rrj.ini у теці даних гравця: [розділ] ключ=значення. Plat_IniGet копіює значення (або def) в out
static void IniPath(char* path, int size) {
    snprintf(path, size, "%s\\rrj.ini", gPortDataDir);
}

void Plat_IniGet(const char* section, const char* key, const char* def, char* out, int size) {
    char ini[MAX_PATH];
    IniPath(ini, sizeof(ini));
    GetPrivateProfileStringA(section, key, def, out, size, ini);
}

void Plat_IniSet(const char* section, const char* key, const char* value) {
    char ini[MAX_PATH];
    IniPath(ini, sizeof(ini));
    WritePrivateProfileStringA(section, key, value, ini);
}
