// PC port: entry point. PS1 RAM (2 MB at 0x80000000) and the scratchpad (0x1F800000) are mapped at the same
// addresses as on the PS1, and the game's data symbols point straight into them (port/gen/syms.s).
// /LARGEADDRESSAWARE is required: without it a 32-bit process cannot use addresses above 2 GB. The EXE data are
// copied from the original SLUS_010.53; the game loads the overlays itself from the disc image through the port's
// CD drive (cd_pc.c).
// ПК-порт: точка входу. RAM PS1 (2 МБ з 0x80000000) і scratchpad (0x1F800000) розміщено на тих самих адресах, що
// й на PS1, а символи даних гри вказують просто туди (port/gen/syms.s). Потрібен /LARGEADDRESSAWARE: без нього
// 32-бітний процес не може користуватися адресами вище 2 ГБ. Дані EXE копіюємо з оригінального SLUS_010.53;
// оверлеї гра завантажує сама з образу диска через CD-привід порту (cd_pc.c).
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SDL_MAIN_HANDLED // our own main() / свій main()
#include <SDL.h>
#include "port.h"

void PsyX_Initialise(char* windowName, int screenWidth, int screenHeight, int fullscreen);

int Game_Main(void);

void Port_Break(const char* file, int line) {
    char msg[512];
    fprintf(stderr, "break 1, 7 at %s:%d\n", file, line);
    fflush(NULL);
    snprintf(msg, sizeof(msg), "Road Rash: Jailbreak stopped with an internal error (%s:%d).\n\n"
             "Please send rrj.log from Documents\\My Games\\Road Rash Jailbreak with your bug report.", file, line);
    MessageBoxA(NULL, msg, "Road Rash: Jailbreak", MB_ICONERROR);
    exit(1);
}

// Low memory (see LowMemHandler below): on the PS1 addresses 0..0xFFFF are kernel RAM, and the game in places
// reads or writes through NULL + offset (a field of a struct that is not allocated yet). Windows never lets a
// program use the first 64 KB, so we catch such accesses: from the instruction's ModRM/SIB bytes we find the base
// (or index) register, check that the decoded address is the one that faulted, add 0x80000000 (PS1 RAM) to the
// register, execute that single instruction in single-step mode and then restore the register. This is done only
// for code inside rrj.exe; any other fault (or an instruction we cannot decode) is reported as a crash.
// Низька пам'ять (див. LowMemHandler нижче): на PS1 адреси 0..0xFFFF — це RAM ядра, і гра місцями читає чи пише
// через NULL + зміщення (поле структури, якої ще не виділено). Windows ніколи не надає програмі перших 64 КБ, тож
// такі звертання перехоплюємо: за байтами ModRM/SIB інструкції знаходимо базовий (або індексний) регістр,
// перевіряємо, що розібрана адреса — саме та, що спричинила збій, додаємо до регістра 0x80000000 (RAM PS1),
// виконуємо цю одну інструкцію в покроковому режимі й повертаємо регістрові попереднє значення. Так робимо лише
// для коду всередині rrj.exe; про будь-який інший збій (або інструкцію, яку не вдалося розібрати) звітуємо як
// про аварійне завершення.

// Prints the return addresses of the frame-pointer chain (for llvm-addr2line, port/tools/a2l.sh) and ends the line
// Друкує адреси повернення ланцюжка вказівників кадрів (для llvm-addr2line, port/tools/a2l.sh) і завершує рядок
void Port_PrintStack(size_t fp, int max) {
    size_t* bp = (size_t*)fp;
    int i;
    for (i = 0; i < max && bp != NULL && !IsBadReadPtr(bp, 2 * sizeof(size_t)); i++) {
        fprintf(stderr, " %08llX", (unsigned long long)bp[1]);
        bp = (size_t*)bp[0];
    }
    fprintf(stderr, "\n");
}

// Prints the call stack of a faulting context: on x64 by the unwind tables (system DLLs keep no frame-pointer
// chain), on x86 by the EBP chain
// Друкує стек викликів контексту зі збоєм: на x64 за таблицями розгортання (системні DLL не ведуть ланцюжка
// вказівників кадрів), на x86 — за ланцюжком EBP
static void PrintStackCtx(const CONTEXT* ctx, int max) {
#ifdef _WIN64
    CONTEXT c = *ctx;
    int i;
    for (i = 0; i < max && c.Rip != 0; i++) {
        DWORD64 base;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, NULL);
        if (i > 0) fprintf(stderr, " %08llX", (unsigned long long)c.Rip);
        if (f == NULL) { // a leaf function: the return address is on top of the stack / листова функція: адреса повернення на вершині стека
            if (IsBadReadPtr((void*)c.Rsp, 8)) break;
            c.Rip = *(DWORD64*)c.Rsp;
            c.Rsp += 8;
        } else {
            void* handlerData;
            DWORD64 establisher;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &handlerData, &establisher, NULL);
        }
    }
    fprintf(stderr, "\n");
#else
    Port_PrintStack(ctx->Ebp, max);
#endif
}

// a general-purpose register of the context by its x86 number (0..7; 8..15 with REX on x64)
// регістр загального призначення з контексту за його номером у x86 (0..7; 8..15 з REX на x64)
#ifdef _WIN64
typedef DWORD64 Reg;
static Reg* CtxReg(CONTEXT* c, int r) {
    return &(&c->Rax)[r]; // Rax, Rcx, Rdx, Rbx, Rsp, Rbp, Rsi, Rdi, R8..R15 lie in this order / лежать саме в такому порядку
}
#else
typedef DWORD Reg;
static Reg* CtxReg(CONTEXT* c, int r) {
    switch (r) {
        case 0: return &c->Eax;
        case 1: return &c->Ecx;
        case 2: return &c->Edx;
        case 3: return &c->Ebx;
        case 4: return &c->Esp;
        case 5: return &c->Ebp;
        case 6: return &c->Esi;
        default: return &c->Edi;
    }
}
#endif

static __thread int sFixReg = -1;
static __thread Reg sFixOld, sFixDelta;
static volatile LONG sLowHits;
static size_t sExeLo, sExeHi; // address range of rrj.exe / діапазон адрес rrj.exe

static void InitExeRange(void) {
    unsigned char* b = (unsigned char*)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
    sExeLo = (size_t)b;
    sExeHi = sExeLo + nt->OptionalHeader.SizeOfImage;
}

// Decodes the memory operand of the instruction at ip: base and index registers, scale and displacement. Returns
// 0 for instructions it does not handle: those known to have no ModRM memory operand (string ops, moffs, xlat,
// register-only forms), 3-byte opcodes, 16-bit addressing (32-bit) and RIP-relative operands (x64). *addr32 is set
// when the address is 32 bits wide (the 0x67 prefix on x64, always on x86)
// Розбирає операнд пам'яті інструкції за адресою ip: базовий та індексний регістри, масштаб і зміщення. Повертає
// 0 для інструкцій, яких не обробляє: відомих інструкцій без операнда пам'яті ModRM (рядкові, moffs, xlat, форми
// лише з регістрами), 3-байтових кодів операцій, 16-бітної адресації (32 біти) і адрес відносно RIP (x64). *addr32
// ставимо, коли адреса 32-бітна (префікс 0x67 на x64, на x86 — завжди)
static int DecodeMem(const unsigned char* ip, int* base, int* index, int* scale, int* disp, int* addr32) {
    int modrm, mod, rm, op, rex = 0;

    *addr32 = sizeof(void*) == 4;
    while (*ip == 0x66 || *ip == 0x67 || *ip == 0xF0 || *ip == 0xF2 || *ip == 0xF3 || *ip == 0x2E || *ip == 0x36 ||
           *ip == 0x3E || *ip == 0x26 || *ip == 0x64 || *ip == 0x65) {
        if (*ip == 0x67) {
            if (sizeof(void*) == 4) return 0; // 16-bit addressing / 16-бітна адресація
            *addr32 = 1;
        }
        ip++;
    }
#ifdef _WIN64
    if ((*ip & 0xF0) == 0x40) rex = *ip++; // REX: B (bit 0) extends base/rm, X (bit 1) the index / REX: B (біт 0) розширює base/rm, X (біт 1) — індекс
#endif
    op = *ip++;
    if (op == 0x0F) {
        op = 0x100 | *ip++;
        if (op == 0x138 || op == 0x13A) return 0;
    } else if ((op >= 0xA0 && op <= 0xA7) || (op >= 0xAA && op <= 0xAF) || op == 0xD7) {
        return 0; // moffs, string instructions, xlat / moffs, рядкові інструкції, xlat
    } else if (op == 0xC4 || op == 0xC5 || op == 0x62) {
        return 0; // VEX/EVEX: not emitted by our build flags / VEX/EVEX: наші прапорці збірки їх не дають
    }
    modrm = *ip++;
    mod = modrm >> 6;
    rm = modrm & 7;
    *base = *index = -1;
    *scale = 0;
    *disp = 0;
    if (mod == 3) return 0;
    if (rm == 4) {
        int sib = *ip++;
        *scale = sib >> 6;
        *index = ((sib >> 3) & 7) | (rex & 2 ? 8 : 0);
        *base = (sib & 7) | (rex & 1 ? 8 : 0);
        if (*index == 4) *index = -1;
        if ((sib & 7) == 5 && mod == 0) {
            *base = -1;
            *disp = *(const int*)ip;
            return 1;
        }
    } else if (rm == 5 && mod == 0) {
        if (sizeof(void*) == 8) return 0; // RIP-relative: never a low address / відносно RIP: низькою адресою не буває
        *disp = *(const int*)ip;
        return 1;
    } else {
        *base = rm | (rex & 1 ? 8 : 0);
    }
    if (mod == 1) *disp = (signed char)*ip;
    if (mod == 2) *disp = *(const int*)ip;
    return 1;
}

static LONG WINAPI LowMemHandler(EXCEPTION_POINTERS* e) {
    EXCEPTION_RECORD* r = e->ExceptionRecord;
    CONTEXT* c = e->ContextRecord;

    if (r->ExceptionCode == EXCEPTION_SINGLE_STEP && sFixReg >= 0) {
        Reg* reg = CtxReg(c, sFixReg);
        if (*reg == sFixOld + sFixDelta) {
            *reg = sFixOld;
        }
        sFixReg = -1;
        c->EFlags &= ~0x100;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    // Only data accesses made by code in rrj.exe are fixed up; an execute fault (for example a jump through NULL)
    // is not, because there is no instruction to decode
    // Виправляємо лише доступ до даних із коду rrj.exe; помилку виконання (наприклад, перехід через NULL) — ні,
    // бо тоді немає інструкції, яку можна розібрати
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->ExceptionInformation[1] < 0x10000 && sFixReg < 0 &&
        r->ExceptionInformation[0] != 8 && CTX_IP(c) >= sExeLo && CTX_IP(c) < sExeHi) {
        int base, index, scale, reg, disp, addr32;
        Reg ea;

        if (!DecodeMem((const unsigned char*)CTX_IP(c), &base, &index, &scale, &disp, &addr32)) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        ea = (Reg)(SSIZE_T)disp + (base >= 0 ? *CtxReg(c, base) : 0) + (index >= 0 ? *CtxReg(c, index) << scale : 0);
        if (addr32) ea = (DWORD)ea;
        if (ea != (Reg)r->ExceptionInformation[1]) {
            // the decoded address is not the faulting one: report a crash instead of guessing
            // розібрана адреса не та, що спричинила збій: звітуємо про збій, а не вгадуємо
            return EXCEPTION_CONTINUE_SEARCH;
        }
        if (base >= 0 && *CtxReg(c, base) < 0x10000) {
            reg = base;
            sFixDelta = 0x80000000u;
        } else if (index >= 0 && *CtxReg(c, index) < 0x10000) {
            reg = index;
            sFixDelta = 0x80000000u >> scale; // so that index << scale grows by 0x80000000 / щоб index << scale зріс на 0x80000000
        } else {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        sFixReg = reg;
        sFixOld = *CtxReg(c, reg);
        *CtxReg(c, reg) += sFixDelta;
        c->EFlags |= 0x100;
        if (InterlockedIncrement(&sLowHits) <= 20) {
            fprintf(stderr, "low memory: %s %08lX at %p\n", r->ExceptionInformation[0] ? "write" : "read",
                    (unsigned long)r->ExceptionInformation[1], r->ExceptionAddress);
        }
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || r->ExceptionCode == EXCEPTION_STACK_OVERFLOW ||
        r->ExceptionCode == EXCEPTION_ILLEGAL_INSTRUCTION) {
        fprintf(stderr, "EXCEPTION (thread %lu): code %08lX at %p, address %08llX\nstack: %p", GetCurrentThreadId(),
                r->ExceptionCode, r->ExceptionAddress, (unsigned long long)r->ExceptionInformation[1], r->ExceptionAddress);
        PrintStackCtx(c, 24);
        fflush(stderr);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static char sLogPath[MAX_PATH]; // rrj.log when the output goes there (started without a console) / rrj.log, коли вивід іде туди (запуск без консолі)

// Crash report: logs the instruction address, the address that was accessed and the EBP frame chain (for
// llvm-addr2line -e rrj.exe)
// Звіт про збій: пише в журнал адресу інструкції, адресу, до якої зверталися, і ланцюжок кадрів EBP (для
// llvm-addr2line -e rrj.exe)
static LONG WINAPI CrashFilter(EXCEPTION_POINTERS* e) {
    EXCEPTION_RECORD* r = e->ExceptionRecord;

    fprintf(stderr, "CRASH (%s): code %08lX at %p", RRJ_VERSION, r->ExceptionCode, r->ExceptionAddress);
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        fprintf(stderr, " (%s %08llX)", r->ExceptionInformation[0] ? "write" : "read", (unsigned long long)r->ExceptionInformation[1]);
    }
    fprintf(stderr, "\nstack: %p", r->ExceptionAddress);
    PrintStackCtx(e->ContextRecord, 32);
    fflush(NULL);
    if (sLogPath[0] != 0) {
        // the output goes to rrj.log (the player started the game without a console): show where the log is — it
        // has everything a bug report needs
        // вивід іде в rrj.log (гравець запустив гру без консолі): показуємо, де лежить журнал, — у ньому є все
        // потрібне для звіту про помилку
        char msg[MAX_PATH + 256];
        snprintf(msg, sizeof(msg), "Road Rash: Jailbreak has crashed.\n\nPlease send this file with your bug report:\n%s", sLogPath);
        MessageBoxA(NULL, msg, "Road Rash: Jailbreak", MB_ICONERROR);
        ShellExecuteA(NULL, "open", gPortDataDir, NULL, NULL, SW_SHOWNORMAL);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

int __real_VSync(int mode);
int __wrap_VSync(int mode) {
    int r;

    Port_ShotCheck();
    Port_StateLog();
    Port_VBlankPump();
    r = __real_VSync(mode);
    Port_VBlankPump();
    return r;
}

static unsigned char* ReadFile_(const char* path, long* size) {
    FILE* f = fopen(path, "rb");
    unsigned char* b;

    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = *size > 0 ? malloc(*size) : NULL;
    if (b != NULL && fread(b, 1, *size, f) != (size_t)*size) {
        free(b);
        b = NULL;
    }
    fclose(f);
    return b;
}

// ---- Finding the disc image and reading files from it (double-click launch: the exe lies next to the .bin)
// ---- Пошук образу диска й читання файлів з нього (запуск подвійним клацанням: exe лежить поруч з .bin)

// Reads the 2048 data bytes of ISO sector lba (Mode 2 Form 1 in a raw 2352-byte sector: the data start at byte
// 24); LBA 0 is the first sector of the image file
// Читає 2048 байтів даних сектора ISO з номером lba (Mode 2 Form 1 у сирому секторі на 2352 байти: дані
// починаються з байта 24); LBA 0 — перший сектор файлу образу
static int ReadIsoSector(FILE* f, unsigned int lba, unsigned char* out) {
    if (fseek(f, (long)lba * 2352 + 24, SEEK_SET) != 0) return 0;
    return fread(out, 1, 2048, f) == 2048;
}

// Reads the file called name (given without ";1") from the ISO9660 root directory of the image; NULL if there is
// no such file
// Читає файл із назвою name (без «;1») з кореневого каталогу ISO9660 образу; NULL, якщо такого файлу немає
static unsigned char* ReadFromImage(const char* image, const char* name, long* size) {
    FILE* f = fopen(image, "rb");
    unsigned char sec[2048], *b = NULL;
    unsigned int rootLba, rootSize, off, i;
    size_t nl = strlen(name);

    if (f == NULL) return NULL;
    if (!ReadIsoSector(f, 16, sec) || memcmp(sec + 1, "CD001", 5) != 0) { fclose(f); return NULL; }
    rootLba = *(unsigned int*)(sec + 156 + 2);
    rootSize = *(unsigned int*)(sec + 156 + 10);
    for (i = 0; i * 2048 < rootSize && b == NULL; i++) {
        if (!ReadIsoSector(f, rootLba + i, sec)) break;
        for (off = 0; off + 34 <= 2048 && sec[off] != 0; off += sec[off]) {
            unsigned char* r = sec + off;
            if (off + 33 + nl + 1 > 2048) break; // the record runs past the sector end / запис виходить за кінець сектора
            if (r[32] >= nl && _strnicmp((char*)r + 33, name, nl) == 0 && (r[32] == nl || r[33 + nl] == ';')) {
                unsigned int lba = *(unsigned int*)(r + 2), n = *(unsigned int*)(r + 10), k;
                if (n > 0x1000000 || (b = malloc(n + 2048)) == NULL) break; // corrupt record / пошкоджений запис
                for (k = 0; k * 2048 < n; k++) {
                    if (!ReadIsoSector(f, lba + k, b + k * 2048)) { // a truncated image / обрізаний образ
                        free(b);
                        b = NULL;
                        break;
                    }
                }
                *size = (long)n;
                break;
            }
        }
    }
    fclose(f);
    return b;
}

static char sExeDir[MAX_PATH];
char gPortDataDir[MAX_PATH]; // Documents\My Games\Road Rash Jailbreak: rrj.log, rrj.ini, memory cards / журнал, налаштування, карти пам'яті

// 1 if files can really be created in dir (Controlled folder access or read-only media may forbid it)
// 1, якщо в теці dir справді можна створювати файли (завадити можуть контрольований доступ до тек або носій лише
// для читання)
static int DirWritable(const char* dir) {
    char test[MAX_PATH];
    HANDLE h;
    DWORD a = GetFileAttributesA(dir);
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    snprintf(test, sizeof(test), "%s\\rrj_write_test.tmp", dir);
    h = CreateFileA(test, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(h);
    return 1;
}

// The player's files go where most PC games keep them (Documents\My Games); if that folder is not writable, the
// folder of rrj.exe is used, then %TEMP%
// Файли гравця лежать там, де їх тримає більшість ігор на ПК (Documents\My Games); якщо туди писати не можна,
// беремо теку rrj.exe, далі %TEMP%
static void InitDataDir(void) {
    char docs[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathA(NULL, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, NULL, 0, docs))) {
        snprintf(gPortDataDir, MAX_PATH, "%s\\My Games", docs);
        CreateDirectoryA(gPortDataDir, NULL);
        snprintf(gPortDataDir, MAX_PATH, "%s\\My Games\\Road Rash Jailbreak", docs);
        CreateDirectoryA(gPortDataDir, NULL);
        if (DirWritable(gPortDataDir)) return;
    }
    snprintf(gPortDataDir, MAX_PATH, "%s", sExeDir);
    if (DirWritable(gPortDataDir)) return;
    if (GetTempPathA(MAX_PATH, docs) != 0) {
        snprintf(gPortDataDir, MAX_PATH, "%sRoad Rash Jailbreak", docs);
        CreateDirectoryA(gPortDataDir, NULL);
        if (DirWritable(gPortDataDir)) return;
    }
    MessageBoxA(NULL, "Cannot find a writable folder for saves and the log (Documents, the game folder and %TEMP% "
                      "all failed).\nSaves will not be kept.", "Road Rash: Jailbreak", MB_ICONWARNING);
}

// Looks in folder dir for a .bin larger than bestSize (the data track is the largest file of a disc dump); stores
// its path in best and returns the new largest size
// Шукає в теці dir файл .bin, більший за bestSize (доріжка даних — найбільший файл образу диска); шлях до нього
// записує в best і повертає новий найбільший розмір
static long long FindBinIn(const char* dir, char* best, long long bestSize) {
    char pat[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pat, sizeof(pat), "%s\\*.bin", dir);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return bestSize;
    do {
        long long sz = ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
        if (sz > bestSize) {
            bestSize = sz;
            snprintf(best, MAX_PATH, "%s\\%s", dir, fd.cFileName);
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return bestSize;
}

// Finds the image: the default path def (where it lies in the repository) if that file exists, otherwise the
// largest .bin next to the exe or in the folders next to it
// Шукає образ: типовий шлях def (там він лежить у репозиторії), якщо такий файл є, інакше найбільший .bin поруч
// з exe або в теках поруч із ним
static const char* FindImage(const char* def) {
    static char best[MAX_PATH];
    char pat[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    long long size;
    FILE* f = fopen(def, "rb");

    if (f != NULL) { fclose(f); return def; }
    size = FindBinIn(sExeDir, best, 0);
    snprintf(pat, sizeof(pat), "%s\\*", sExeDir);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
                char sub[MAX_PATH];
                snprintf(sub, sizeof(sub), "%s\\%s", sExeDir, fd.cFileName);
                size = FindBinIn(sub, best, size);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return size > 0 ? best : def;
}

// ---- Choosing the disc image: drag and drop / command line, rrj.ini, next to rrj.exe, or a file dialog
// ---- Вибір образу диска: перетягування / рядок команд, rrj.ini, поруч із rrj.exe або діалог вибору файлу

static int FileExists(const char* path) {
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int HasExt(const char* path, const char* ext) {
    size_t n = strlen(path), e = strlen(ext);
    return n >= e && _stricmp(path + n - e, ext) == 0;
}

// For a .cue, out is the .bin named in its first FILE line (a relative name is taken relative to the .cue); any
// other path is copied as it is
// Для .cue в out потрапляє .bin з першого рядка FILE (відносну назву беремо відносно .cue); будь-який інший шлях
// копіюємо без змін
static void ResolveImage(const char* in, char* out) {
    FILE* f;
    char line[512];
    strncpy(out, in, MAX_PATH - 1);
    out[MAX_PATH - 1] = 0;
    if (!HasExt(in, ".cue") || (f = fopen(in, "r")) == NULL) return;
    while (fgets(line, sizeof(line), f) != NULL) {
        char* q1 = strchr(line, '"');
        char* q2 = q1 != NULL ? strchr(q1 + 1, '"') : NULL;
        if (strstr(line, "FILE") != NULL && q2 != NULL) {
            char dir[MAX_PATH], *slash;
            *q2 = 0;
            strncpy(dir, in, MAX_PATH - 1);
            dir[MAX_PATH - 1] = 0;
            slash = strrchr(dir, '\\');
            if (strrchr(dir, '/') > slash) slash = strrchr(dir, '/');
            if (q1[1] == '\\' || q1[1] == '/' || (q1[1] != 0 && q1[2] == ':')) {
                snprintf(out, MAX_PATH, "%s", q1 + 1); // absolute path in the .cue / абсолютний шлях у .cue
            } else if (slash != NULL) {
                slash[1] = 0;
                snprintf(out, MAX_PATH, "%s%s", dir, q1 + 1);
            } else {
                snprintf(out, MAX_PATH, "%s", q1 + 1);
            }
            break;
        }
    }
    fclose(f);
}

// 1 if the image is Road Rash: Jailbreak (USA): its root directory has SLUS_010.53, and that file is a PS-X EXE
// 1, якщо образ — це Road Rash: Jailbreak (USA): у кореневому каталозі є SLUS_010.53, і цей файл — PS-X EXE
static int IsGameImage(const char* bin) {
    long size;
    unsigned char* b = ReadFromImage(bin, "SLUS_010.53", &size);
    int ok = b != NULL && memcmp(b, "PS-X EXE", 8) == 0;
    free(b);
    return ok;
}

static int PickImageDialog(char* out) {
    OPENFILENAMEA ofn;
    out[0] = 0;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = "PS1 disc image (*.cue;*.bin)\0*.cue;*.bin\0All files\0*.*\0";
    ofn.lpstrFile = out;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = "Road Rash: Jailbreak (USA) - choose your disc image (.cue or .bin)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameA(&ofn);
}

// Returns the path of the .bin to read, or NULL if the player cancelled the file dialog
// Повертає шлях до .bin, який читатимемо, або NULL, якщо гравець скасував діалог вибору файлу
static const char* ChooseImage(int argc, char** argv) {
    static char bin[MAX_PATH];
    char ini[MAX_PATH], cand[MAX_PATH];
    const char* def = "Road Rash - Jailbreak (USA)/Road Rash - Jailbreak (USA).bin";
    int i;

    snprintf(ini, sizeof(ini), "%s\\rrj.ini", gPortDataDir);
    // 1. dropped on rrj.exe or given on the command line (old form: rrj.exe SLUS_010.53 image.bin)
    // 1. перетягнуто на rrj.exe або передано в рядку команд (стара форма: rrj.exe SLUS_010.53 image.bin)
    for (i = 1; i < argc; i++) {
        if (HasExt(argv[i], ".cue") || HasExt(argv[i], ".bin") || HasExt(argv[i], ".img")) {
            ResolveImage(argv[i], bin);
            if (FileExists(bin) && IsGameImage(bin)) {
                char full[MAX_PATH];
                if (GetFullPathNameA(argv[i], MAX_PATH, full, NULL) == 0) snprintf(full, sizeof(full), "%s", argv[i]);
                WritePrivateProfileStringA("disc", "image", full, ini);
                return bin;
            }
        }
    }
    // 2. remembered in rrj.ini / запам'ятований у rrj.ini
    GetPrivateProfileStringA("disc", "image", "", cand, MAX_PATH, ini);
    if (cand[0] != 0) {
        ResolveImage(cand, bin);
        if (FileExists(bin) && IsGameImage(bin)) return bin;
    }
    // 3. the default path in the repository, then the largest .bin next to rrj.exe or in a folder next to it
    // 3. типовий шлях у репозиторії, потім найбільший .bin поруч із rrj.exe або в теці поруч
    snprintf(bin, sizeof(bin), "%s", FindImage(def));
    if (FileExists(bin) && IsGameImage(bin)) return bin;
    // 4. ask the player (file dialog) / запитати гравця (діалог вибору файлу)
    for (;;) {
        if (!PickImageDialog(cand)) return NULL;
        ResolveImage(cand, bin);
        if (FileExists(bin) && IsGameImage(bin)) {
            WritePrivateProfileStringA("disc", "image", cand, ini);
            return bin;
        }
        MessageBoxA(NULL, "This is not a Road Rash: Jailbreak (USA) disc image (SLUS-01053).\n\n"
                          "Choose the .cue or .bin of the USA disc. The image must be a raw MODE2/2352 dump "
                          "(a 2048-byte .iso is not supported).", "Road Rash: Jailbreak", MB_ICONWARNING);
    }
}

// Loads the PS-X EXE: after its 0x800-byte header comes the body; t_addr (+0x18) is the address to copy it to and
// t_size (+0x1C) is its size in bytes. BSS needs no copying (PsyQ_Start zeroes it)
// Завантажує PS-X EXE: після заголовка на 0x800 байтів іде тіло; t_addr (+0x18) — адреса, куди його копіювати,
// t_size (+0x1C) — його розмір у байтах. BSS копіювати не треба (його обнуляє PsyQ_Start)
static int LoadExe(const char* path, const char* image) {
    long size;
    unsigned char* b = ReadFile_(path, &size);
    unsigned int taddr, tsize;

    if (b == NULL) {
        b = ReadFromImage(image, "SLUS_010.53", &size); // no extracted disc: read the EXE from the image / розпакованого диска немає: читаємо EXE з образу
    }

    if (b != NULL && memcmp(b, "PS-X EXE", 8) != 0) { // not an EXE — take it from the image / не EXE — беремо з образу
        free(b);
        b = ReadFromImage(image, "SLUS_010.53", &size);
    }
    if (b == NULL || size < 0x800 || memcmp(b, "PS-X EXE", 8) != 0) {
        fprintf(stderr, "could not read %s\n", path);
        free(b);
        return 0;
    }
    taddr = *(unsigned int*)(b + 0x18);
    tsize = *(unsigned int*)(b + 0x1C);
    if (taddr < 0x80010000u || tsize > (unsigned int)size - 0x800 || taddr + tsize > 0x80200000u) {
        fprintf(stderr, "bad EXE header in %s\n", path);
        free(b);
        return 0;
    }
    memcpy((void*)taddr, b + 0x800, tsize);
    free(b);
    return 1;
}

// What the PsyQ startup code does (start, 8004032C): zeroes BSS (8005B1F0..800DC0C8) and gives the heap the space
// from the end of BSS up to the top of RAM (D_8005AC98 - 8), less the stack size (D_8005AC9C). On PC the game
// runs on the native stack of the process.
// Те, що робить стартовий код PsyQ (start, 8004032C): обнуляє BSS (8005B1F0..800DC0C8) і віддає купі простір від
// кінця BSS до верху RAM (D_8005AC98 - 8) за вирахуванням розміру стека (D_8005AC9C). На ПК гра працює на
// власному стеку процесу.
// BSS bounds of SLUS_010.53 (constant, because the EXE data are copied from the original file)
// Межі BSS у SLUS_010.53 (сталі, бо дані EXE копіюємо з оригінального файлу)
#define EXE_BSS_START 0x8005B1F0u
#define EXE_BSS_END 0x800DC0C8u
extern unsigned int D_8005AC98, D_8005AC9C; // RAM top, stack size (PsyQ start) / верх RAM, розмір стека (start PsyQ)
extern unsigned int gHeapBase, gHeapSize;

#define PRIMBUF_ADDR 0x80400000u
#define PRIMBUF_SIZE 0x400000u
static void* sPrimBuf;

void* Port_PrimBuffer(unsigned* blocks) {
    *blocks = PRIMBUF_SIZE / 60; // in 60-byte blocks, as D_8005AD84 / у 60-байтових блоках, як D_8005AD84
    return sPrimBuf;
}

static void PsyQ_Start(void) {
    unsigned int top = D_8005AC98 - 8;
    unsigned int base = EXE_BSS_END & 0x1FFFFFFF;

    memset((void*)EXE_BSS_START, 0, EXE_BSS_END - EXE_BSS_START);
    gHeapSize = top - D_8005AC9C - base;
    gHeapBase = base | 0x80000000u;
}

int main(int argc, char** argv) {
    // The EXE file: the old developer form "rrj.exe <SLUS_010.53> <image>" names it; otherwise it is taken from the
    // unpacked disc (disc/) if that is present, else from the image (see LoadExe)
    // Файл EXE: стара форма для розробників «rrj.exe <SLUS_010.53> <образ>» задає його явно; інакше беремо його
    // з розпакованого диска (disc/), якщо він є, або з образу (див. LoadExe)
    const char* exe = argc > 2 && !HasExt(argv[1], ".cue") && !HasExt(argv[1], ".bin") && !HasExt(argv[1], ".img")
                          ? argv[1] : "disc/SLUS_010.53";
    const char* image;
    void* ram;
    void* spad;

    gPortGameThread = SDL_ThreadID();
    Port_TimerInit();
    {
        char* slash;
        GetModuleFileNameA(NULL, sExeDir, MAX_PATH);
        slash = strrchr(sExeDir, '\\');
        if (slash != NULL) *slash = 0;
    }
    InitDataDir();
    {
        // Started without a console (double click): stdout and stderr go to rrj.log in the data folder, so that
        // players can attach it to bug reports
        // Запуск без консолі (подвійне клацання): stdout і stderr ідуть у rrj.log у теці даних, щоб гравці могли
        // додати його до звіту про помилку
        DWORD t = GetFileType(GetStdHandle(STD_ERROR_HANDLE));
        if (t == FILE_TYPE_UNKNOWN || t == FILE_TYPE_CHAR) {
            char logPath[MAX_PATH];
            snprintf(logPath, sizeof(logPath), "%s\\rrj.log", gPortDataDir);
            // both streams are reopened below in append mode: every write goes to the end of the file, so stdout
            // and stderr lines do not overwrite each other
            // обидва потоки нижче відкриваємо в режимі дописування: кожен запис іде в кінець файлу, тож рядки
            // stdout і stderr не затирають одні одних
            snprintf(sLogPath, sizeof(sLogPath), "%s", logPath);
            {
                // the previous run's log is kept as rrj.prev.log: a hang is noticed only after the game has been
                // closed, and the next start would otherwise erase its log
                // журнал попереднього запуску зберігаємо як rrj.prev.log: зависання помічають уже після закриття
                // гри, а наступний запуск інакше стер би його журнал
                char prev[MAX_PATH];
                snprintf(prev, sizeof(prev), "%s\\rrj.prev.log", gPortDataDir);
                MoveFileExA(logPath, prev, MOVEFILE_REPLACE_EXISTING);
            }
            {
                FILE* lf = fopen(logPath, "w");
                if (lf != NULL) {
                    fclose(lf);
                    if (freopen(logPath, "a", stderr) == NULL || freopen(logPath, "a", stdout) == NULL) sLogPath[0] = 0;
                } else {
                    sLogPath[0] = 0; // the log file cannot be created / файл журналу створити не вдалося
                }
            }
        }
        // fully buffered: an unbuffered log costs one WriteFile per fprintf. gpu_pc.c flushes the buffer once a
        // second; the crash handler and a normal exit flush it too
        // з повною буферизацією: без буфера кожен fprintf — це окремий WriteFile. gpu_pc.c скидає буфер на диск
        // раз на секунду; обробник збою і звичайний вихід теж його скидають
        setvbuf(stderr, NULL, _IOFBF, 16384);
        setvbuf(stdout, NULL, _IOFBF, 16384);
    }
    {
        SYSTEMTIME st;
        OSVERSIONINFOA ov;
        GetLocalTime(&st);
        memset(&ov, 0, sizeof(ov));
        ov.dwOSVersionInfoSize = sizeof(ov);
        {
            // GetVersionEx reports 6.2 to programs without a manifest; RtlGetVersion from ntdll returns the real version
            // GetVersionEx повідомляє програмам без маніфесту версію 6.2; RtlGetVersion з ntdll повертає справжню
            typedef LONG(WINAPI * RtlGetVersionFn)(OSVERSIONINFOA*);
            RtlGetVersionFn rgv = (RtlGetVersionFn)(void*)GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion");
            if (rgv == NULL || rgv(&ov) != 0) GetVersionExA(&ov);
        }
        fprintf(stderr, "Road Rash: Jailbreak PC port %s (built %s %s)\n", RRJ_VERSION, __DATE__, __TIME__);
        fprintf(stderr, "started %04d-%02d-%02d %02d:%02d:%02d, Windows %lu.%lu.%lu\n", st.wYear, st.wMonth, st.wDay, st.wHour,
                st.wMinute, st.wSecond, ov.dwMajorVersion, ov.dwMinorVersion, ov.dwBuildNumber);
        fprintf(stderr, "exe dir: %s\ndata dir: %s\n", sExeDir, gPortDataDir);
    }
    timeBeginPeriod(1); // 1 ms Sleep/wait granularity for the frame, CD and timer threads / точність Sleep 1 мс для потоків кадру, CD і таймера
    InitExeRange();
    SetUnhandledExceptionFilter(CrashFilter);
    AddVectoredExceptionHandler(1, LowMemHandler);
    // RAM is one 2 MB section mapped twice: at 0x80000000 (KSEG0) and at 0xA0000000 (KSEG1). We also try to map
    // the KUSEG mirror (PS1 addresses from 0), but only from 0x00010000 up: Windows never gives out the first
    // 64 KB (see LowMemHandler). In a 32-bit process that range is often already taken by the stack or early
    // heaps, so the mapping may fail and the game code does not rely on it (common.h turns physical addresses
    // into KSEG0 pointers)
    // RAM — це одна секція на 2 МБ, відображена двічі: на 0x80000000 (KSEG0) і на 0xA0000000 (KSEG1). Пробуємо
    // відобразити й дзеркало KUSEG (адреси PS1 від 0), але лише від 0x00010000: перших 64 КБ Windows не надає
    // ніколи (див. LowMemHandler). У 32-бітному процесі цей діапазон часто вже зайнятий стеком чи ранніми
    // купами, тож відобразити його вдається не завжди, і код гри на нього не покладається (common.h перетворює
    // фізичні адреси на покажчики KSEG0)
    {
        HANDLE sec = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x200000, NULL);
        void* kseg1;
        void* kuseg;
        ram = sec ? MapViewOfFileEx(sec, FILE_MAP_ALL_ACCESS, 0, 0, 0x200000, (void*)0x80000000u) : NULL;
        kseg1 = sec ? MapViewOfFileEx(sec, FILE_MAP_ALL_ACCESS, 0, 0, 0x200000, (void*)0xA0000000u) : NULL;
        kuseg = sec ? MapViewOfFileEx(sec, FILE_MAP_ALL_ACCESS, 0, 0x10000, 0x1F0000, (void*)0x00010000u) : NULL;
        if (kseg1 == NULL) ram = NULL;
        fprintf(stderr, "PS1 RAM: KSEG0 %s, KSEG1 %s, KUSEG mirror %s\n", ram ? "ok" : "FAILED", kseg1 ? "ok" : "FAILED",
                kuseg ? "ok" : "not available");
    }
    // The scratchpad (0x1F800000) and the I/O registers (0x1F801000..0x1F802FFF) are plain zero-filled memory: in
    // places the game polls hardware registers directly, and since the DMA busy bit reads as 0, such waits end at
    // once
    // Scratchpad (0x1F800000) і регістри введення-виведення (0x1F801000..0x1F802FFF) — це звичайна пам'ять,
    // заповнена нулями: гра місцями сама опитує апаратні регістри, а оскільки біт зайнятості DMA читається як 0,
    // такі очікування закінчуються одразу
    spad = VirtualAlloc((void*)0x1F800000u, 0x3000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    // A bigger primitive buffer than the PS1's 120 KB, past the 2 MB of RAM (Port_PrimBuffer): the draw distance
    // draws more and more detailed models in a frame. The ordering table keeps 24-bit addresses, so it still reaches
    // there; if the addresses are taken, the game keeps its own buffer
    // Більший буфер примітивів, ніж 120 КБ на PS1, за межами 2 МБ RAM (Port_PrimBuffer): дальність промальовування
    // малює за кадр більше й детальніших моделей. Таблиця впорядкування зберігає 24-бітні адреси, тож дістає й туди;
    // якщо ці адреси зайняті, гра лишається з власним буфером
    sPrimBuf = VirtualAlloc((void*)PRIMBUF_ADDR, PRIMBUF_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    fprintf(stderr, "primitive buffer: %s\n", sPrimBuf ? "4 MB at 0x80400000" : "the game's own");

    if (ram == NULL || spad == NULL) {
        fprintf(stderr, "failed to allocate PS1 memory (ram=%p spad=%p)\n", ram, spad);
        MessageBoxA(NULL, "Cannot reserve the PS1 memory addresses (0x80000000, 0x1F800000).\n\n"
                          "64-bit Windows 10/11 is required.", "Road Rash: Jailbreak", MB_ICONERROR);
        return 1;
    }
    image = ChooseImage(argc, argv);
    if (image == NULL) {
        fprintf(stderr, "no disc image chosen, exiting\n");
        return 0;
    }
    fprintf(stderr, "disc image: %s\n", image);
    Port_DebugStart();
    if (!LoadExe(exe, image)) {
        MessageBoxA(NULL, "Road Rash: Jailbreak (USA) disc image not found.\n\nPut the .bin/.cue of your disc next to rrj.exe "
                          "(or in a folder next to it) and start rrj.exe again.", "Road Rash: Jailbreak", MB_ICONERROR);
        return 1;
    }
    PsyQ_Start();
    {
        int w, h;
        Port_VideoInit(&w, &h); // the window size and the rest of [video] from rrj.ini / розмір вікна й решта [video] з rrj.ini
        PsyX_Initialise("Road Rash: Jailbreak", w, h, 0);
        Port_VideoStart();
    }
    {
        // The SLUS (USA) release is NTSC, 60 Hz. The game never calls SetVideoMode (a US console is NTSC anyway),
        // and without that call PsyCross times VSync at 50 Hz
        // Видання SLUS (США) — це NTSC, 60 Гц. Гра SetVideoMode не викликає (консоль для США й так NTSC), а без
        // цього виклику PsyCross відлічує VSync із частотою 50 Гц
        extern int SetVideoMode(int mode);
        SetVideoMode(0); // MODE_NTSC
    }
    // PsyCross installs its own exception filter (its MessageBox blocks a windowless launch), so we restore ours
    // PsyCross встановлює власний фільтр винятків (його MessageBox блокує запуск без вікна), тож повертаємо наш
    SetUnhandledExceptionFilter(CrashFilter);
    PortCd_Open(image);
    return Game_Main();
}
