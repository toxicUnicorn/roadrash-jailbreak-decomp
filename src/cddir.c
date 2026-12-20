#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

CdDirEntry* P32 gCdDir; // directory cache / кеш каталогу
s32 gCdDirCount; // filled entries / заповнених записів
s32 gCdDirCapacity; // cache capacity / місткість кешу
s32 gCdRootLba; // root directory LBA / LBA кореневого каталогу
s32 gCdRootSize; // root directory size / розмір кореневого каталогу
s32 gCdTrackStart; // LBA of the first track start / LBA початку першої доріжки

// Reads the ISO 9660 primary volume descriptor from the disc and builds a directory cache for n files
// Читає з диска первинний дескриптор тому ISO 9660 і будує кеш каталогу на n файлів
void CdDir_Init(s32 n) {
    CdlLOC pvd;
    u8 sector[0x800];
    CdlLOC toc[2];

    CdGetToc(toc);
    CdSync(0, NULL);
    gCdTrackStart = Cd_PosToLba(&toc[1]);
    pvd.sector = 0x16;
    pvd.track = 0;
    pvd.minute = toc[1].minute;
    pvd.second = toc[1].second;
    CdDir_ReadSector(Cd_PosToLba(&pvd) - gCdTrackStart, sector);
    Mem_Copy8(&gCdRootLba, &sector[0x9E], 4);
    Mem_Copy8(&gCdRootSize, &sector[0xA6], 4);
    CdDir_Alloc(n);
}

// Looks up a path in the directory cache; 1 — found (lba and size are filled in)
// Шукає шлях у кеші каталогу; 1 — знайдено (lba і size заповнено)
s32 CdDir_Find(char* path, s32* lba, s32* size) {
    s32 i;
    u32 h;

    if (gCdDir != NULL) {
        h = CdDir_Hash(path);
        for (i = 0; i < gCdDirCount; i++) {
            if (h == gCdDir[i].hash) {
                *lba = gCdDir[i].lba;
                *size = gCdDir[i].size;
                return 1;
            }
        }
    }
    *size = 0;
    *lba = 0;
    return 0;
}

// Allocates the directory table for n files and fills it from the disc, once
// Виділяє таблицю каталогу на n файлів і один раз заповнює її з диска
void CdDir_Alloc(s32 n) {
    if (gCdDir == NULL) {
        gCdDirCapacity = n;
        gCdDirCount = 0;
        gCdDir = Mem_Alloc(n * sizeof(CdDirEntry), 0);
        if (gCdDir != NULL) {
            walkCDDirectory(gCdRootLba, gCdRootSize, 1, gPathCdRoot);
        }
    }
}

// File name hash (without directories, case-insensitive)
// Хеш імені файлу (без каталогів, без урахування регістру)
u32 CdDir_Hash(char* path) {
    char* p = path;
    char* s;
    u32 h = 0;
    u32 sh = 0;
    s32 c;

    for (s = path; *s != '\0'; s++) {
        if (*s == '\\') {
            p = s;
        }
    }
    if (*p == '\\') {
        do {
            p++;
        } while (*p == '\\');
    }
    while (*p != '\0') {
        c = toupper(*p++);
        h ^= c << sh;
        h += c * c;
        h ^= c << (24 - sh);
        sh = (sh + 1) % 24;
    }
    return h;
}

// Reads one sector (0x800 bytes)
// Читає один сектор (0x800 байтів)
void CdDir_ReadSector(s32 lba, void* buf) {
    CdRead_SetLba(lba);
    CdRead_Sync(buf, 0x800);
}

// Recursively walks the ISO 9660 directory (lba, size) and adds files to the directory cache.
// Both exit conditions are in one `||` (separate ifs produce a copy of the rec->len check at the loop bottom); the
// cache entry is written by direct index gCdDir[gCdDirCount], without a pointer to the entry
// Рекурсивно обходить каталог ISO 9660 (lba, size) і заносить файли в кеш каталогу.
// Обидві умови виходу — одним `||` (окремі if дають копію перевірки rec->len унизу циклу); запис у кеш — прямим
// індексом gCdDir[gCdDirCount], без покажчика на запис
void walkCDDirectory(s32 lba, s32 size, s32 depth, char* prefix) {
    char name[16];
    char path[256];
    s32 recLba;
    s32 recSize;
    u8* buf;
    IsoDirRec* rec;
    s32 off;
    s32 len;
    s32 i;
    u32 h;

    buf = Mem_Alloc(0x800, 0);
    if (buf == NULL) {
        return;
    }
    CdDir_ReadSector(lba++, buf);
    // skip the "." and ".." entries
    // пропускаємо записи «.» і «..»
    off = buf[0];
    rec = (IsoDirRec*)(buf + off);
    off += rec->len;
    for (;;) {
        rec = (IsoDirRec*)(buf + off);
        do {
            if (rec->len == 0 || (rec->flags & 0x80)) {
                break;
            }
            if (rec->size != 0) {
                len = rec->nameLen;
                for (i = 0; i < len; i++) {
                    if (rec->name[i] == ';') {
                        len = i;
                    }
                }
                for (i = 0; i < len; i++) {
                    name[i] = toupper(rec->name[i]);
                }
                name[len] = '\0';
                Mem_Copy8(&recLba, &rec->lba, 4);
                Mem_Copy8(&recSize, &rec->size, 4);
                if (rec->flags & 2) {
                    sprintf(path, gFmtCdPath, prefix, name);
                    walkCDDirectory(recLba, recSize, depth + 1, path);
                } else if (gCdDirCount < gCdDirCapacity) {
                    sprintf(path, gFmtCdPath, prefix, name);
                    h = CdDir_Hash(path);
                    for (i = 0; i < gCdDirCount; i++) {
                        if (h == gCdDir[i].hash) {
                            printf("walkCDDirectory: Duplicate Hash Value Found! Change hashing scheme!!!\n");
                        }
                    }
                    gCdDir[gCdDirCount].size = recSize;
                    gCdDir[gCdDirCount].lba = recLba;
                    gCdDir[gCdDirCount].hash = h;
                    gCdDirCount++;
                } else {
                    printf("walkCDDirectory: Out Of Entry Cache Space!\n");
                }
            }
            off += rec->len;
            rec = (IsoDirRec*)(buf + off);
        } while (off < 0x800);
        size -= 0x800;
        if (size == 0) {
            break;
        }
        CdDir_ReadSector(lba++, buf);
        off = 0;
        if (size <= 0) {
            break;
        }
    }
    Mem_Free(buf);
}

void (* P32 gVSyncCb)(void); // callback the VSync handler calls every frame / колбек, який VSync-обробник викликає щокадру

void VSyncCallback(void (*cb)(void));

s32 SpuSetTransferCallback(void (*cb)(void));

void* (* P32 gSndAllocCb)(s32 size); // external allocator of the sound system / зовнішній алокатор звукової системи
s32 (* P32 gSndFreeCb)(void* p);

s32 SpuStrm_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*));

void* (* P32 gSpuStrmAllocCb)(s32 size);

s32 (* P32 gSpuStrmFreeCb)(void* p);
