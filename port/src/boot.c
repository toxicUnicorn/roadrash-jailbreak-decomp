// PC port: the start-up steps every platform shares — reading files from the disc image (ISO9660 in raw 2352-byte
// sectors), loading the EXE's data from SLUS_010.53, the PsyQ start code, the primitive buffer and the VSync wrapper.
// The platform's own main (main_pc.c for Windows, main_switch.c for the Switch) maps the PS1 memory and calls these.
// ПК-порт: кроки запуску, спільні для всіх платформ, — читання файлів з образу диска (ISO9660 у сирих секторах по
// 2352 байти), завантаження даних EXE з SLUS_010.53, стартовий код PsyQ, буфер примітивів і обгортка VSync.
// Власний main платформи (main_pc.c для Windows, main_switch.c для Switch) відображає пам'ять PS1 і кличе їх.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "port.h"

// Case-insensitive compares of ASCII names (<strings.h> is shadowed by PsyCross's PsyQ header of the same name)
// Порівняння ASCII-назв без урахування регістру (<strings.h> затінює однойменний PsyQ-заголовок PsyCross)
static int NameCmpN(const char* a, const char* b, size_t n) {
    for (; n > 0; n--, a++, b++) {
        int d = tolower((unsigned char)*a) - tolower((unsigned char)*b);
        if (d != 0 || *a == 0) return d;
    }
    return 0;
}

static int NameCmp(const char* a, const char* b) {
    return NameCmpN(a, b, (size_t)-1);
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


unsigned char* Port_ReadFile(const char* path, long* size) {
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
unsigned char* Port_ReadFromImage(const char* image, const char* name, long* size) {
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
            if (r[32] >= nl && NameCmpN((char*)r + 33, name, nl) == 0 && (r[32] == nl || r[33 + nl] == ';')) {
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


int Port_HasExt(const char* path, const char* ext) {
    size_t n = strlen(path), e = strlen(ext);
    return n >= e && NameCmp(path + n - e, ext) == 0;
}


// For a .cue, out is the .bin named in its first FILE line (a relative name is taken relative to the .cue); any
// other path is copied as it is
// Для .cue в out потрапляє .bin з першого рядка FILE (відносну назву беремо відносно .cue); будь-який інший шлях
// копіюємо без змін
void Port_ResolveImage(const char* in, char* out) {
    FILE* f;
    char line[512];
    strncpy(out, in, PORT_PATH_MAX - 1);
    out[PORT_PATH_MAX - 1] = 0;
    if (!Port_HasExt(in, ".cue") || (f = fopen(in, "r")) == NULL) return;
    while (fgets(line, sizeof(line), f) != NULL) {
        char* q1 = strchr(line, '"');
        char* q2 = q1 != NULL ? strchr(q1 + 1, '"') : NULL;
        if (strstr(line, "FILE") != NULL && q2 != NULL) {
            char dir[PORT_PATH_MAX], *slash;
            *q2 = 0;
            strncpy(dir, in, PORT_PATH_MAX - 1);
            dir[PORT_PATH_MAX - 1] = 0;
            slash = strrchr(dir, '\\');
            if (strrchr(dir, '/') > slash) slash = strrchr(dir, '/');
            if (q1[1] == '\\' || q1[1] == '/' || (q1[1] != 0 && q1[2] == ':')) {
                snprintf(out, PORT_PATH_MAX, "%s", q1 + 1); // absolute path in the .cue / абсолютний шлях у .cue
            } else if (slash != NULL) {
                slash[1] = 0;
                snprintf(out, PORT_PATH_MAX, "%s%s", dir, q1 + 1);
            } else {
                snprintf(out, PORT_PATH_MAX, "%s", q1 + 1);
            }
            break;
        }
    }
    fclose(f);
}


// 1 if the image is Road Rash: Jailbreak (USA): its root directory has SLUS_010.53, and that file is a PS-X EXE
// 1, якщо образ — це Road Rash: Jailbreak (USA): у кореневому каталозі є SLUS_010.53, і цей файл — PS-X EXE
int Port_IsGameImage(const char* bin) {
    long size;
    unsigned char* b = Port_ReadFromImage(bin, "SLUS_010.53", &size);
    int ok = b != NULL && memcmp(b, "PS-X EXE", 8) == 0;
    free(b);
    return ok;
}


// Loads the PS-X EXE: after its 0x800-byte header comes the body; t_addr (+0x18) is the address to copy it to and
// t_size (+0x1C) is its size in bytes. BSS needs no copying (PsyQ_Start zeroes it)
// Завантажує PS-X EXE: після заголовка на 0x800 байтів іде тіло; t_addr (+0x18) — адреса, куди його копіювати,
// t_size (+0x1C) — його розмір у байтах. BSS копіювати не треба (його обнуляє PsyQ_Start)
int Port_LoadExe(const char* path, const char* image) {
    long size;
    unsigned char* b = Port_ReadFile(path, &size);
    unsigned int taddr, tsize;

    if (b == NULL) {
        b = Port_ReadFromImage(image, "SLUS_010.53", &size); // no extracted disc: read the EXE from the image / розпакованого диска немає: читаємо EXE з образу
    }

    if (b != NULL && memcmp(b, "PS-X EXE", 8) != 0) { // not an EXE — take it from the image / не EXE — беремо з образу
        free(b);
        b = Port_ReadFromImage(image, "SLUS_010.53", &size);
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
    memcpy((void*)(size_t)taddr, b + 0x800, tsize);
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
#define PROPPOOL_SIZE 0x10000u
static void* sPrimBuf;

void Port_SetPrimBuffer(void* p) {
    sPrimBuf = p;
}

void* Port_PrimBuffer(unsigned* blocks) {
    *blocks = (PRIMBUF_SIZE - PROPPOOL_SIZE) / 60; // in 60-byte blocks, as gPrimBlocks / у 60-байтових блоках, як gPrimBlocks
    return sPrimBuf;
}

// The pools of roadside objects (draw distance): the end of the same memory, as the game keeps 32-bit pointers to them
// Пули придорожніх об'єктів (дальність промальовування): кінець тієї самої пам'яті, бо гра тримає 32-бітні вказівники на них
void* Port_PropPool(void) {
    return (char*)sPrimBuf + PRIMBUF_SIZE - PROPPOOL_SIZE;
}

void Port_PsyQStart(void) {
    unsigned int top = D_8005AC98 - 8;
    unsigned int base = EXE_BSS_END & 0x1FFFFFFF;

    memset((void*)EXE_BSS_START, 0, EXE_BSS_END - EXE_BSS_START);
    gHeapSize = top - D_8005AC9C - base;
    gHeapBase = base | 0x80000000u;
}
