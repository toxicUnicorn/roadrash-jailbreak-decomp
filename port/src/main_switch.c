// Switch port: entry point of the game's NRO (rrj_game.nro, mapped below 4 GB by the loader rrj.nro, see
// port/switch/loader.c). It maps the PS1 memory at the PS1 addresses, as main_pc.c does on Windows: RAM (2 MB at
// 0x80000000), the scratchpad and I/O registers (0x1F800000) and the bigger primitive buffer (4 MB at 0x80400000),
// each a heap block aliased there with svcMapProcessCodeMemory and made read-write. Player files and the log are in
// sdmc:/switch/rrj, where the disc image is looked for too (else the player picks it on the SD card). The game runs on a stack inside its own NRO (below
// 4 GB), because it may keep pointers to its locals in PS1 structures.
// Порт на Switch: точка входу NRO гри (rrj_game.nro, його розміщує нижче 4 ГБ завантажувач rrj.nro, див.
// port/switch/loader.c). Відображає пам'ять PS1 на адреси PS1, як main_pc.c на Windows: RAM (2 МБ з 0x80000000),
// scratchpad і регістри введення-виведення (0x1F800000) та більший буфер примітивів (4 МБ з 0x80400000); кожне —
// блок купи, відображений туди через svcMapProcessCodeMemory з правами на читання й запис. Файли гравця й журнал
// лежать у sdmc:/switch/rrj, там же шукаємо образ диска (інакше гравець обирає його на SD-картці). Гра працює на стеку всередині власного NRO (нижче 4 ГБ),
// бо може тримати покажчики на свої локальні змінні в структурах PS1.
#include <switch.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <SDL.h>
#include "port.h"

void PsyX_Initialise(char* windowName, int screenWidth, int screenHeight, int fullscreen);
int SetVideoMode(int mode);
int Game_Main(void);
int Port_CallOnStack(void* top, int (*fn)(void));
extern volatile u32 gPortLowHits;
extern volatile u64 gPortLastLowPc;

#define DATA_DIR "sdmc:/switch/rrj"
char gPortDataDir[PORT_PATH_MAX] = DATA_DIR;

// The game's stack: 1 MB in the NRO's BSS, which the loader maps below 4 GB
// Стек гри: 1 МБ у BSS цього NRO, яке завантажувач розміщує нижче 4 ГБ
static u8 sGameStack[0x100000] __attribute__((aligned(0x1000)));

// ---- shown errors / показ помилок

static int sVideoUp; // SDL video is up: the text console can no longer be used / відео SDL уже працює: текстову консоль більше не можна взяти
static int sStdoutFd = -1; // stdout as it was before OpenLog sent it to the log / stdout до того, як OpenLog спрямував його в журнал

// The libnx text console prints through stdout, which OpenLog points at the log: while the console is up stdout gets
// its first target back
// Текстова консоль libnx друкує через stdout, який OpenLog спрямовує в журнал: поки консоль на екрані, stdout
// повертається до первісного призначення
static void ConsoleOpen(void) {
    fflush(stdout);
    if (sStdoutFd >= 0) dup2(sStdoutFd, fileno(stdout));
    consoleInit(NULL);
}

static void ConsoleClose(void) {
    consoleExit(NULL);
    fflush(stdout);
    if (sStdoutFd >= 0) dup2(fileno(stderr), fileno(stdout));
    // consoleInit made stdout unbuffered; the log is written line by line again
    // consoleInit вимкнув буфер stdout; журнал знову пишемо порядково
    setvbuf(stdout, NULL, _IOLBF, 4096);
}

// Prints msg on the screen (libnx text console) and waits for + before returning; once SDL owns the screen only
// the log gets it
// Виводить msg на екран (текстова консоль libnx) і чекає на +, перш ніж повернутися; коли екраном уже володіє SDL,
// повідомлення йде лише в журнал
static void ShowError(const char* msg) {
    PadState pad;
    fprintf(stderr, "error: %s\n", msg);
    fflush(NULL);
    if (sVideoUp) return;
    ConsoleOpen();
    padInitializeDefault(&pad);
    padUpdate(&pad); // a button still held is not a press / кнопка, яку ще тримають, — не натискання
    printf("Road Rash: Jailbreak (Switch port %s)\n\n%s\n\nPress + to exit.\n", RRJ_VERSION, msg);
    consoleUpdate(NULL);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
    }
    ConsoleClose();
}

void Port_Break(const char* file, int line) {
    char msg[256];
    snprintf(msg, sizeof(msg), "Internal error (%s:%d).\nPlease send " DATA_DIR "/rrj.log with your bug report.", file, line);
    ShowError(msg);
    exit(1);
}

void Port_PrintStack(size_t fp, int max) {
    size_t* bp = (size_t*)fp;
    int i;
    for (i = 0; i < max && bp != NULL && ((size_t)bp & 7) == 0; i++) {
        fprintf(stderr, " %08llX", (unsigned long long)bp[1]);
        bp = (size_t*)bp[0];
    }
    fprintf(stderr, "\n");
}

// ---- PS1 memory / пам'ять PS1

typedef struct {
    u64 addr, size;
    void* src;
} LowMap;
static LowMap sMaps[4];
static int sNumMaps;

// Maps size bytes (zeroed, read-write) at addr; 0 if the address is taken
// Відображає size байтів (обнулених, з читанням і записом) на addr; 0, якщо адресу зайнято
static int MapLow(u64 addr, u64 size) {
    Handle proc = envGetOwnProcessHandle();
    void* src = aligned_alloc(0x1000, size);
    Result rc;

    if (src == NULL || proc == INVALID_HANDLE) {
        free(src);
        return 0;
    }
    memset(src, 0, size);
    armDCacheFlush(src, size);
    rc = svcMapProcessCodeMemory(proc, addr, (u64)src, size);
    if (R_SUCCEEDED(rc)) rc = svcSetProcessMemoryPermission(proc, addr, size, Perm_Rw);
    if (R_FAILED(rc)) {
        fprintf(stderr, "cannot map %08llX..%08llX: result %08X\n", (unsigned long long)addr,
                (unsigned long long)(addr + size), rc);
        svcUnmapProcessCodeMemory(proc, addr, (u64)src, size);
        free(src);
        return 0;
    }
    sMaps[sNumMaps].addr = addr;
    sMaps[sNumMaps].size = size;
    sMaps[sNumMaps].src = src;
    sNumMaps++;
    return 1;
}

// ---- finding the disc image / пошук образу диска

// The largest .bin in dir and the folders right inside it (the data track is the largest file of a dump)
// Найбільший .bin у dir і в теках безпосередньо в ній (доріжка даних — найбільший файл образу)
static long long FindBin(const char* dir, char* best, long long bestSize, int depth) {
    DIR* d = opendir(dir);
    struct dirent* e;
    if (d == NULL) return bestSize;
    while ((e = readdir(d)) != NULL) {
        char path[PORT_PATH_MAX];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth == 0) bestSize = FindBin(path, best, bestSize, 1);
        } else if (Port_HasExt(e->d_name, ".bin") && st.st_size > bestSize) {
            bestSize = st.st_size;
            snprintf(best, PORT_PATH_MAX, "%s", path);
        }
    }
    closedir(d);
    return bestSize;
}

// ---- disc image browser (libnx text console) / вибір образу диска (текстова консоль libnx)

#define BROWSE_MAX 2048 // entries shown per folder / скільки записів показуємо в теці
#define BROWSE_ROWS 38  // list lines on the 80x45 console / рядків списку на консолі 80x45

typedef struct {
    char name[256];
    int dir;
} BrowseEntry;

// Folders first, then files, each in case-insensitive order / Спершу теки, потім файли, і ті, й інші без урахування регістру
static int BrowseCmp(const void* a, const void* b) {
    const BrowseEntry* x = a;
    const BrowseEntry* y = b;
    const unsigned char* p = (const unsigned char*)x->name;
    const unsigned char* q = (const unsigned char*)y->name;
    if (x->dir != y->dir) return y->dir - x->dir;
    while (*p != 0 && tolower(*p) == tolower(*q)) p++, q++;
    return tolower(*p) - tolower(*q);
}

// dir/name in out; dir may already end in '/' (the root "sdmc:/") / dir/name в out; dir може закінчуватися на '/'
static void JoinPath(char* out, const char* dir, const char* name) {
    size_t n = strlen(dir);
    snprintf(out, PORT_PATH_MAX, "%s%s%s", dir, n > 0 && dir[n - 1] == '/' ? "" : "/", name);
}

// Reads folder dir: ".." (unless dir is the root), its folders and its .cue/.bin/.img files, and .iso ones to explain
// they do not work; returns the count
// Читає теку dir: «..» (якщо dir не корінь), її теки й файли .cue/.bin/.img, а також .iso, щоб пояснити, що вони не
// підходять; повертає кількість
static int BrowseRead(const char* dir, BrowseEntry* list) {
    DIR* d = opendir(dir);
    struct dirent* e;
    int n = 0, skip;
    if (strcmp(dir, "sdmc:/") != 0) {
        snprintf(list[n].name, sizeof(list[n].name), "..");
        list[n++].dir = 1;
    }
    skip = n; // ".." stays on top / «..» лишається вгорі
    if (d == NULL) return n;
    while ((e = readdir(d)) != NULL && n < BROWSE_MAX) {
        char path[PORT_PATH_MAX];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        JoinPath(path, dir, e->d_name);
        if (stat(path, &st) != 0) continue;
        if (!S_ISDIR(st.st_mode) && !Port_HasExt(e->d_name, ".cue") && !Port_HasExt(e->d_name, ".bin") &&
            !Port_HasExt(e->d_name, ".img") && !Port_HasExt(e->d_name, ".iso"))
            continue;
        snprintf(list[n].name, sizeof(list[n].name), "%s", e->d_name);
        list[n++].dir = S_ISDIR(st.st_mode);
    }
    closedir(d);
    qsort(list + skip, n - skip, sizeof(*list), BrowseCmp);
    return n;
}

static void BrowseDraw(const char* dir, const BrowseEntry* list, int n, int sel, int top, const char* note) {
    int i;
    printf("\x1b[2J\x1b[1;1HRoad Rash: Jailbreak %s - choose your disc image (.cue or .bin)\n", RRJ_VERSION);
    printf("\x1b[36m%.79s\x1b[0m\n\n", dir);
    if (n == 0) printf("  (empty folder)\n");
    for (i = top; i < n && i < top + BROWSE_ROWS; i++) {
        printf("%s%c %.74s%s\x1b[0m\n", i == sel ? "\x1b[33m" : "", i == sel ? '>' : ' ', list[i].name,
               list[i].dir ? "/" : "");
    }
    printf("\x1b[43;1H\x1b[31m%.79s\x1b[0m", note);
    printf("\x1b[45;1HA: open/choose  B: up a folder  L/R: page  +: exit");
    fflush(stdout);
}

// Lets the player walk the SD card and pick the image; the choice is kept in rrj.ini. Returns 1 with the .bin in
// bin, 0 if the player left with +
// Дає гравцеві пройти SD-картку й обрати образ; вибір зберігаємо в rrj.ini. Повертає 1 і .bin у bin, 0, якщо
// гравець вийшов через +
static int BrowseImage(char* bin) {
    static BrowseEntry list[BROWSE_MAX + 1];
    char dir[PORT_PATH_MAX] = "sdmc:/", path[PORT_PATH_MAX];
    const char* note = "";
    int n, sel = 0, top = 0, held = 0, redraw = 1, chosen = 0;
    PadState pad;

    ConsoleOpen();
    padInitializeDefault(&pad);
    padUpdate(&pad); // a button still held (L, A from hbmenu) is not a press / кнопка, яку ще тримають (L, A з hbmenu), — не натискання
    n = BrowseRead(dir, list);
    while (appletMainLoop()) {
        u64 down, now;
        int step = 0;
        padUpdate(&pad);
        down = padGetButtonsDown(&pad);
        now = padGetButtons(&pad);
        // up/down repeat while held / вгору-вниз повторюються, поки кнопку тримають
        if (now & (HidNpadButton_AnyUp | HidNpadButton_AnyDown)) held++;
        else held = 0;
        if ((down & HidNpadButton_AnyUp) || ((now & HidNpadButton_AnyUp) && held > 20 && held % 4 == 0)) step = -1;
        if ((down & HidNpadButton_AnyDown) || ((now & HidNpadButton_AnyDown) && held > 20 && held % 4 == 0)) step = 1;
        if (down & HidNpadButton_L) step = -BROWSE_ROWS;
        if (down & HidNpadButton_R) step = BROWSE_ROWS;
        if (step != 0 && n > 0) {
            sel += step;
            if (sel < 0) sel = 0;
            if (sel >= n) sel = n - 1;
            redraw = 1;
        }
        if (down & HidNpadButton_Plus) break;
        if ((down & HidNpadButton_B) && strcmp(dir, "sdmc:/") != 0) {
            down |= HidNpadButton_A; // B = open ".." (always entry 0 below the root) / B = відкрити «..»
            sel = 0;
        }
        if ((down & HidNpadButton_A) && n > 0) {
            note = "";
            if (list[sel].dir && strcmp(list[sel].name, "..") == 0) {
                char* s = strrchr(dir, '/');
                if (s != NULL) *s = 0;
                if (strchr(dir, '/') == NULL) snprintf(dir, sizeof(dir), "sdmc:/");
                n = BrowseRead(dir, list);
                sel = top = 0;
            } else if (list[sel].dir) {
                JoinPath(path, dir, list[sel].name);
                snprintf(dir, sizeof(dir), "%s", path);
                n = BrowseRead(dir, list);
                sel = top = 0;
            } else {
                JoinPath(path, dir, list[sel].name);
                Port_ResolveImage(path, bin);
                if (Port_HasExt(path, ".iso")) {
                    note = "A 2048-byte .iso is not supported: dump the disc as a raw .bin/.cue.";
                } else if (Port_IsGameImage(bin)) {
                    Plat_IniSet("disc", "image", path);
                    chosen = 1;
                    break;
                } else {
                    note = "Not a Road Rash: Jailbreak (USA) image (a raw MODE2/2352 .bin/.cue is needed).";
                }
            }
            redraw = 1;
        }
        if (redraw) {
            if (sel < top) top = sel;
            if (sel >= top + BROWSE_ROWS) top = sel - BROWSE_ROWS + 1;
            BrowseDraw(dir, list, n, sel, top, note);
            redraw = 0;
        }
        consoleUpdate(NULL);
    }
    ConsoleClose();
    return chosen;
}

// [disc] image in rrj.ini (a .cue or .bin), else the largest .bin in sdmc:/switch/rrj, else the image the player
// picks in the browser (holding L at start opens it too); NULL if the player left the browser
// [disc] image у rrj.ini (.cue чи .bin), інакше найбільший .bin у sdmc:/switch/rrj, інакше образ, який гравець
// обере у вікні вибору (воно відкривається й тоді, коли на старті тримають L); NULL, якщо гравець з нього вийшов
static const char* ChooseImage(void) {
    static char bin[PORT_PATH_MAX];
    char cand[PORT_PATH_MAX];
    PadState pad;

    int i;

    // the first samples after the pads are configured may still be empty: wait up to 200 ms for one
    // перші зразки після налаштування падів можуть бути порожні: чекаємо на справжній до 200 мс
    padInitializeDefault(&pad);
    for (i = 0; i < 20; i++) {
        padUpdate(&pad);
        if (padIsConnected(&pad)) break;
        svcSleepThread(10000000);
    }
    if (!(padGetButtons(&pad) & HidNpadButton_L)) {
        Plat_IniGet("disc", "image", "", cand, sizeof(cand));
        if (cand[0] != 0) {
            Port_ResolveImage(cand, bin);
            if (Port_IsGameImage(bin)) return bin;
        }
        if (FindBin(DATA_DIR, bin, 0, 0) > 0 && Port_IsGameImage(bin)) return bin;
    }
    return BrowseImage(bin) ? bin : NULL;
}

// ---- log / журнал

static void OpenLog(void) {
    char path[PORT_PATH_MAX], prev[PORT_PATH_MAX];
    snprintf(path, sizeof(path), "%s/rrj.log", gPortDataDir);
    snprintf(prev, sizeof(prev), "%s/rrj.prev.log", gPortDataDir);
    // the previous run's log is kept: a crash is noticed only after the next start
    // журнал попереднього запуску зберігаємо: про збій дізнаються вже після наступного запуску
    remove(prev);
    rename(path, prev);
    if (freopen(path, "w", stderr) != NULL) {
        setvbuf(stderr, NULL, _IOLBF, 4096);
        sStdoutFd = dup(fileno(stdout));
        dup2(fileno(stderr), fileno(stdout));
    }
}

// Leaving the game ends the whole process, as a console game does: the port's threads (timer, CD, memory card)
// keep running after exit() and would run into the game's code once the loader unmapped it. Registered first, so it
// runs after every other atexit handler
// Вихід із гри завершує весь процес, як у звичайної гри на консолі: потоки порту (таймер, CD, карта пам'яті)
// працюють і після exit() і натрапили б на код гри, щойно завантажувач зняв би його відображення. Реєструємо першим,
// тож він виконується після всіх інших обробників atexit
static void ExitProcessNow(void) {
    fflush(NULL);
    svcExitProcess();
}

static int RunGame(void) {
    return Game_Main();
}

int main(int argc, char** argv) {
    const char* image;
    int ok;
    (void)argc;
    (void)argv;

    atexit(ExitProcessNow);
    mkdir(DATA_DIR, 0777);
    OpenLog();
    fprintf(stderr, "Road Rash: Jailbreak Switch port %s (built %s %s)\n", RRJ_VERSION, __DATE__, __TIME__);
    fprintf(stderr, "game NRO at %p (main %p), stack %p..%p\n", (void*)&gPortDataDir, (void*)main, (void*)sGameStack,
            (void*)(sGameStack + sizeof(sGameStack)));
    if ((u64)(uintptr_t)&main >= 0x100000000ull) {
        ShowError("The game must be started through rrj.nro (it was loaded above 4 GB).");
        return 1;
    }
    gPortGameThread = SDL_ThreadID();
    padConfigureInput(1, HidNpadStyleSet_NpadStandard); // once, for the browser and the error screen / один раз, для вибору образу й екрана помилки
    Port_TimerInit();
    ok = MapLow(0x80000000u, 0x200000) && MapLow(0x1F800000u, 0x3000);
    fprintf(stderr, "PS1 RAM and scratchpad: %s\n", ok ? "ok" : "FAILED");
    if (!ok) {
        ShowError("Cannot map the PS1 memory addresses (0x80000000, 0x1F800000).\n"
                  "Close the game and start it again (the system layout changes with every start).\n"
                  "Atmosphere is required.");
        return 1;
    }
    Port_SetPrimBuffer(MapLow(0x80400000u, 0x400000) ? (void*)(uintptr_t)0x80400000u : NULL);

    image = ChooseImage();
    if (image == NULL) {
        fprintf(stderr, "no disc image chosen, exiting\n");
        return 0;
    }
    fprintf(stderr, "disc image: %s\n", image);
    Port_DebugStart();
    if (!Port_LoadExe("", image)) {
        ShowError("Cannot read SLUS_010.53 from the disc image.");
        return 1;
    }
    Port_PsyQStart();
    {
        int w, h;
        Port_VideoInit(&w, &h);
        PsyX_Initialise("Road Rash: Jailbreak", 1280, 720, 1);
        sVideoUp = 1;
        Port_VideoStart();
    }
    SetVideoMode(0); // MODE_NTSC (see main_pc.c) / MODE_NTSC (див. main_pc.c)
    PortCd_Open(image);
    ok = Port_CallOnStack(sGameStack + sizeof(sGameStack), RunGame);
    fprintf(stderr, "game returned %d; low-memory accesses redirected: %u (last at %llX)\n", ok, gPortLowHits,
            (unsigned long long)gPortLastLowPc);
    exit(ok); // through ExitProcessNow / через ExitProcessNow
}
