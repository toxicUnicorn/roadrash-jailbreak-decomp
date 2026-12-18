// Switch port: the OS services used by the portable parts of the port (declared in port.h as Plat_*), on libnx and
// newlib. Files live on the SD card (sdmc:), events are libnx condition variables with nanosecond timeouts.
// Порт на Switch: служби ОС, які використовують переносні частини порту (оголошені в port.h як Plat_*), на libnx і
// newlib. Файли лежать на SD-картці (sdmc:), події — умовні змінні libnx з тайм-аутами в наносекундах.
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "port.h"

// There is no atomic replace on the SD card's FAT: dst is removed first. A crash between the two steps leaves only
// src (the new file under its temporary name), which the caller can still find
// Атомарної заміни на FAT SD-картки немає: спершу видаляємо dst. Збій між двома кроками лишить тільки src (новий
// файл під тимчасовою назвою), який викликач ще може знайти
int Plat_ReplaceFile(const char* src, const char* dst) {
    remove(dst);
    return rename(src, dst) == 0;
}

// The Switch always shows the whole screen (deko3d's swapchain, no window to resize)
// Switch завжди показує весь екран (ланцюжок показу deko3d, вікна, яке можна змінити, немає)
int Plat_FixedScreen(void) {
    return 1;
}

// The picture's size on the screen changed (start, dock, handheld): the log gets it with the system's performance
// configuration (0x00010001: the docked GPU at 768 MHz). Called by the deko3d renderer
// Розмір картинки на екрані змінився (запуск, док, у руках): у журнал ідуть він і конфігурація продуктивності системи
// (0x00010001: GPU в доку на 768 МГц). Викликає рендерер deko3d
void Plat_LogOutput(int docked, int w, int h) {
    u32 conf = 0;
    Result rc = apmInitialize();
    if (R_SUCCEEDED(rc)) {
        rc = apmGetPerformanceConfiguration(docked ? ApmPerformanceMode_Boost : ApmPerformanceMode_Normal, &conf);
        apmExit();
    }
    fprintf(stderr, "video: %s, output %dx%d, performance configuration %08X (result %08X)\n",
            docked ? "docked" : "handheld", w, h, conf, rc);
}

// The dock gives a TV 1080p at most: from a larger scene scaled down to it every shown pixel is an average of several
// (supersampling), which smooths the edges
// Док дає телевізору щонайбільше 1080p: коли більшу сцену зменшено до нього, кожен показаний піксель — це середнє з
// кількох (суперсемплінг), і краї стають гладкими
int Plat_SupersampleMode(int i, int* w, int* h) {
    static const int kModes[][2] = {{2560, 1440}, {3840, 2160}};
    if (i < 0 || i >= 2) return 0;
    *w = kModes[i][0];
    *h = kModes[i][1];
    return 1;
}

int Plat_ResolutionLocked(int* w, int* h) {
    if (appletGetOperationMode() != AppletOperationMode_Handheld) return 0;
    *w = 1280;
    *h = 720;
    return 1;
}

// 1024 frames (23 ms): with 512 the mixer missed its deadline whenever the game thread held the CPU
// 1024 кадри (23 мс): з 512 мікшер не встигав щоразу, коли потік гри тримав процесор
int Plat_AudioSamples(void) {
    return 1024;
}

// Core 2 is otherwise idle (the game thread has core 1, sound and VSync core 0), so the CD drive's reads from the SD
// card do not delay them
// Ядро 2 інакше простоює (потік гри має ядро 1, звук і VSync — ядро 0), тож читання приводу CD з SD-картки їх не
// затримує
void Plat_WorkerThread(void) {
    svcSetThreadCoreMask(CUR_THREAD_HANDLE, 2, BIT(2));
}

int Plat_PathKind(const char* path) {
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    return S_ISDIR(st.st_mode) ? 2 : 1;
}

int Plat_DeleteFile(const char* path) {
    return remove(path) == 0;
}

// ---------------------------------------------------------------- events and precise waits / події й точні очікування

struct PlatEvent {
    Mutex m;
    CondVar c;
    int set;
};

// An auto-reset event: one Plat_EventSet wakes one Plat_EventWait
// Подія з автоскиданням: один Plat_EventSet будить один Plat_EventWait
PlatEvent* Plat_EventCreate(void) {
    PlatEvent* ev = calloc(1, sizeof(*ev));
    if (ev != NULL) {
        mutexInit(&ev->m);
        condvarInit(&ev->c);
    }
    return ev;
}

void Plat_EventSet(PlatEvent* ev) {
    if (ev == NULL) return;
    mutexLock(&ev->m);
    ev->set = 1;
    condvarWakeOne(&ev->c);
    mutexUnlock(&ev->m);
}

// Waits for ev for at most `seconds` (no limit if seconds < 0; just sleeps if ev is NULL); returns 1 if ev was set
// Чекає на ev не довше ніж seconds секунд (без обмеження, якщо seconds < 0; просто спить, якщо ev дорівнює NULL);
// повертає 1, якщо ev встановили
int Plat_EventWait(PlatEvent* ev, double seconds) {
    u64 end = armGetSystemTick() + armNsToTicks(seconds > 0 ? (u64)(seconds * 1e9) : 0);
    int r;

    if (ev == NULL) {
        if (seconds > 0) svcSleepThread((s64)(seconds * 1e9));
        return 0;
    }
    mutexLock(&ev->m);
    while (!ev->set) {
        if (seconds < 0) {
            condvarWait(&ev->c, &ev->m);
        } else {
            u64 now = armGetSystemTick();
            if (seconds == 0 || now >= end) break;
            condvarWaitTimeout(&ev->c, &ev->m, armTicksToNs(end - now));
        }
    }
    r = ev->set;
    ev->set = 0;
    mutexUnlock(&ev->m);
    return r;
}

// ---------------------------------------------------------------- settings file / файл налаштувань

// rrj.ini in the player data folder: "[section]" lines, then "key=value" lines. The file is small, so every call
// reads it whole; Plat_IniSet rewrites it through a temporary file
// rrj.ini у теці даних гравця: рядки «[розділ]», далі рядки «ключ=значення». Файл маленький, тож кожен виклик
// читає його цілком; Plat_IniSet переписує його через тимчасовий файл
static void IniPath(char* path, int size, const char* suffix) {
    snprintf(path, size, "%s/rrj.ini%s", gPortDataDir, suffix);
}

// Line "[name]" → name in out; returns 1 for a section line / Рядок «[назва]» → назва в out; 1 для рядка розділу
static int IniSection(const char* line, char* out, int size) {
    const char* e;
    if (line[0] != '[' || (e = strchr(line, ']')) == NULL) return 0;
    snprintf(out, size, "%.*s", (int)(e - line - 1), line + 1);
    return 1;
}

// Line "key=value" with this key → pointer to value (newline stripped), else NULL
// Рядок «ключ=значення» з цим ключем → покажчик на значення (без переведення рядка), інакше NULL
static char* IniValue(char* line, const char* key) {
    size_t n = strlen(key);
    char* v;
    if (strncmp(line, key, n) != 0 || line[n] != '=') return NULL;
    v = line + n + 1;
    v[strcspn(v, "\r\n")] = 0;
    return v;
}

void Plat_IniGet(const char* section, const char* key, const char* def, char* out, int size) {
    char path[PORT_PATH_MAX], line[1024], cur[128] = "";
    FILE* f;

    snprintf(out, size, "%s", def);
    IniPath(path, sizeof(path), "");
    if ((f = fopen(path, "r")) == NULL) return;
    while (fgets(line, sizeof(line), f) != NULL) {
        char* v;
        if (IniSection(line, cur, sizeof(cur))) continue;
        if (strcmp(cur, section) == 0 && (v = IniValue(line, key)) != NULL) {
            snprintf(out, size, "%s", v);
            break;
        }
    }
    fclose(f);
}

void Plat_IniSet(const char* section, const char* key, const char* value) {
    char path[PORT_PATH_MAX], tmp[PORT_PATH_MAX], line[1024], cur[128] = "";
    FILE *f, *o;
    int done = 0, inSec = 0, haveSec = 0;

    IniPath(path, sizeof(path), "");
    IniPath(tmp, sizeof(tmp), ".tmp");
    if ((o = fopen(tmp, "w")) == NULL) return;
    f = fopen(path, "r");
    while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
        char copy[1024];
        if (IniSection(line, cur, sizeof(cur))) {
            if (inSec && !done) { // the key was not in its section: add it at the end / ключа в розділі не було: дописуємо в кінець
                fprintf(o, "%s=%s\n", key, value);
                done = 1;
            }
            inSec = strcmp(cur, section) == 0;
            haveSec |= inSec;
        } else if (inSec && !done) {
            snprintf(copy, sizeof(copy), "%s", line);
            if (IniValue(copy, key) != NULL) {
                fprintf(o, "%s=%s\n", key, value);
                done = 1;
                continue;
            }
        }
        fputs(line, o);
        if (line[strlen(line) - 1] != '\n' && feof(f)) fputc('\n', o); // the last line had no newline / останній рядок був без переведення
    }
    if (!done) {
        if (!haveSec) fprintf(o, "[%s]\n", section);
        fprintf(o, "%s=%s\n", key, value);
    }
    if (f != NULL) fclose(f);
    fclose(o);
    Plat_ReplaceFile(tmp, path);
}
