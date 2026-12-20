#include "common.h"
#include "game.h"
#include "main.h"

// Device table (gFileDevices) passed to File_Init
// Таблиця пристроїв (gFileDevices), яку передають у File_Init
typedef struct {
    /* 0x00 */ u8 pad0[0x20];
    /* 0x20 */ s32 count;
} FileDeviceTable;

s32 gFileDevice;
FileDeviceTable* P32 gFileDeviceTable;
void (* P32 gFileAsyncCb)(void); // asynchronous read callback / колбек асинхронного читання
s32 gFileReadDone;

s32 Cd_LbaToPos(CdlLOC* loc, s32 lba);

extern s32 gCdTrackStart;
extern char gCurDataDir[];

// CD read state (CdReadyCallback / CdSyncCallback handlers)
// Стан читання з CD (обробники CdReadyCallback / CdSyncCallback)
typedef struct {
    /* 0x00 */ void (* P32 cb)(void); // called after all sectors are read / викликається після прочитання всіх секторів
    /* 0x04 */ u8* P32 buf;
    /* 0x08 */ volatile s32 nsec; // how many sectors remain / скільки секторів лишилося
    /* 0x0C */ s32 size; // how many bytes remain / скільки байтів лишилося
    /* 0x10 */ s32 lba; // requested sector / потрібний сектор
    /* 0x14 */ s32 curLba; // sector under the head (-1 — unknown) / сектор під головкою (-1 — невідомо)
    /* 0x18 */ volatile u32 state;
    /* 0x1C */ s32 lastLba;
} CdReader;

// Sector header in CdlModeSize1 mode: address (BCD) and mode, followed by the XA subheader
// Заголовок сектора в режимі CdlModeSize1: адреса (BCD) і режим, далі підзаголовок XA
typedef struct {
    /* 0x0 */ CdlLOC pos; // pos.track here is the sector mode byte / pos.track тут — байт режиму сектора
    /* 0x4 */ u8 subhdr[8];
} CdSectorHdr;

extern CdReader gCdReader;
extern CdSectorHdr gCdSectorHdr;
u8 gCdMode; // CD mode (CdlSetmode) / режим CD (CdlSetmode)
s32 gCdSyncDone; // completion flag in CdRead_Sync / прапорець завершення в CdRead_Sync
s32 gCdErrorCount; // read error count / кількість помилок читання

void CdRead_Init(void);
void CdRead_Seek(s32 lba);
void CdRead_SetLba(s32 lba);
void CdRead_SetCallback(void (*cb)(void));
void CdRead_Start(void* buf, s32 size);
void CdRead_SyncDone(void);
void CdRead_SyncCb(u8 status, u8* result);
void CdRead_ReadyCb(u8 status, u8* result);
void CdRead_Retry(u8 status, u8* result);
void CdRead_Delay(void);
void CdRead_WaitShellClosed(void);
s32 Cd_PosToLba(CdlLOC* loc);
s32 PClseek(s32 fd, s32 offset, s32 whence);
s32 PCread(s32 fd, void* buf, s32 size);

// Prepares the file system; always 0
// Готує файлову систему; завжди 0
s32 File_Init(s32 arg0, s32 arg1, void* devices) {
    gFileDeviceTable = devices;
    File_InitTable();
    return 0;
}

// Whether file name exists on the current device: 0 — exists, -5 — does not
// Чи є файл name на поточному пристрої: 0 — є, -5 — ні
s32 File_Exists(char* name) {
    s32 fd = File_OpenOnDevice(name, gFileDevice);

    if (fd < 0) {
        return -5;
    }
    File_CloseFd(fd);
    return 0;
}

// Opens a file: in the ordinary mode on the current device, in mode 1 on another. -8 — no such device
// Відкриває файл: у звичайному режимі на поточному пристрої, у режимі 1 — на іншому. -8 — такого пристрою немає
s32 File_OpenOnDevice(char* name, s32 device) {
    if (device < gFileDeviceTable->count && device >= 0) {
        if (device == gFileDevice) {
            return File_Open(name);
        }
        return File_OpenAlt(name);
    }
    return -8;
}

// The same as File_OpenOnDevice
// Те саме, що File_OpenOnDevice
s32 File_OpenOnDevice2(char* name, s32 device) {
    return File_OpenOnDevice(name, device);
}

// Closes a file; always 0
// Закриває файл; завжди 0
s32 File_CloseFd(s32 fd) {
    File_Close(fd);
    return 0;
}

// Does nothing in the original
// В оригіналі нічого не робить
s32 File_SetDataDir(void* dir) {
    return 0;
}

// The same as PSXFILE_Seek
// Те саме, що PSXFILE_Seek
s32 File_SeekFd(s32 fd, s32 offset, s32 whence) {
    return PSXFILE_Seek(fd, offset, whence);
}

// Reads a whole file into a new buffer; returns its size, negative — error
// Читає весь файл у новий буфер; повертає його розмір, від'ємне — помилка
s32 File_LoadAllocOnDevice(char* name, s32 device, void* P32* buf, s32* size, s32 arg4) {
    return *size = File_LoadAlloc(name, buf);
}

// Reads a whole file to addr; returns its size, negative — error
// Читає весь файл за адресою addr; повертає його розмір, від'ємне — помилка
s32 File_ReadFileDeviceToBuf(char* path, s32 device, void* addr, s32* size) {
    s32 fd;
    s32 n = -1;

    if (gFileVerbose) {
        printf("File_ReadFileDeviceToBuf(): read file %s on device %ld at address %x\n", path, device, addr);
    }
    fd = File_Open(path);
    if (fd >= 0) {
        n = PSXFILE_Filesize(fd);
        if (n >= 0) {
            n = PSXFILE_Read(fd, n, addr);
        } else if (gFileVerbose) {
            printf("File_ReadFileDeviceToBuf(): bad size (%ld)\n", n);
        }
        File_Close(fd);
    } else if (gFileVerbose) {
        printf("File_ReadFileDeviceToBuf(): bad handle\n");
    }
    *size = n;
    return n;
}

// Reads len bytes from the current position: a partial sector (2048 bytes) at the start goes
// through a temporary buffer, the rest goes directly into dst
// Читає len байтів із поточної позиції: неповний сектор (2048 байтів) на початку йде
// через тимчасовий буфер, решта — напряму в dst
s32 File_ReadUnaligned(s32 fd, u8* dst, s32 len, s32 unused) {
    s32 head = 0;
    s32 n;
    s32 got;
    s32 off;
    u8* tmp;

    n = PSXFILE_Tell(fd);
    off = n & 0x7FF;
    if (off != 0) {
        head = 0x800 - off;
        if (len < head) {
            head = len;
        }
        tmp = Mem_Alloc(0x800, 0);
        PSXFILE_Seek(fd, n & ~0x7FF, 0);
        n = off + len;
        if (n > 0x800) {
            n = 0x800;
        }
        got = PSXFILE_Read(fd, n, tmp);
        if (got >= 0) {
            Mem_Copy8(dst, tmp + off, head);
        }
        Mem_Free(tmp);
        if (head >= len || got < head) {
            return head;
        }
    }
    return head + PSXFILE_Read(fd, len - head, dst + head);
}

// Starts a read; cb is called at its end
// Починає читання; наприкінці викликає cb
s32 File_ReadAsync(s32 fd, void* buf, u32 size, void (*cb)(void)) {
    return PSXFILE_ReadAsync(fd, size, buf, cb);
}

// Size of an open file
// Розмір відкритого файлу
s32 File_SizeFd(s32 fd) {
    return PSXFILE_Filesize(fd);
}

// CdlLOC of the start of file fd (Cd_LbaToPos returns nothing: the result is a random $v0)
// CdlLOC початку файлу fd (Cd_LbaToPos нічого не повертає: результат — випадковий $v0)
s32 File_GetCdLoc(CdlLOC* loc, s32 fd) {
    return Cd_LbaToPos(loc, File_GetLba(fd));
}

// Sector number to CD time; always returns 0
// Номер сектора в час CD; завжди повертає 0
s32 File_LbaToLoc(CdlLOC* loc, s32 lba) {
    Cd_LbaToPos(loc, lba);
    return 0;
}

// Empty in the original
// В оригіналі порожня
void File_Stub(void) {
}

// Marks all file slots free and starts the CD
// Позначає всі слоти файлів вільними й запускає CD
void File_InitTable(void) {
    s32 i;

    for (i = FILE_MAX - 1; i >= 0; i--) {
        gFiles[i].flags = 0;
    }
    PSXFILE_Init();
}

// Takes a free gFiles entry and opens the file; returns fd or -1
// Займає вільний запис gFiles і відкриває файл; повертає fd або -1
static inline s32 File_OpenMode(char* name, s32 mode) {
    s32 i;
    s32 h;

    for (i = 0; i < FILE_MAX; i++) {
        if (gFiles[i].flags == 0) {
            break;
        }
    }
    // assignment in the condition: early returns or nested ifs produce different code
    // присвоєння в умові: ранні return або вкладені if дають інший код
    if (i == FILE_MAX || (h = PSXFILE_Open(name, &gFiles[i].lba, &gFiles[i].size, mode)) == -1) {
        i = -1;
    } else {
        gFiles[i].pos = 0;
        gFiles[i].handle = h;
        gFiles[i].flags |= 1;
    }
    return i;
}

// Opens a file in the ordinary mode
// Відкриває файл у звичайному режимі
s32 File_Open(char* name) {
    return File_OpenMode(name, 0);
}

// Opens a file in mode 1
// Відкриває файл у режимі 1
s32 File_OpenAlt(char* name) {
    return File_OpenMode(name, 1);
}

// Closes a file and frees its slot
// Закриває файл і звільняє його слот
void File_Close(u32 fd) {
    if (fd < FILE_MAX && (gFiles[fd].flags & 1)) {
        gFiles[fd].flags = 0;
        PSXFILE_Close(gFiles[fd].handle);
    }
}

// Reads the whole file into a new buffer (*buf); returns the size or -1
// Читає файл цілком у новий буфер (*buf); повертає розмір або -1
s32 File_LoadAlloc(char* name, void* P32* buf) {
    s32 fd = File_Open(name);
    s32 n;

    if (fd == -1) {
        *buf = NULL;
        n = -1;
    } else {
        *buf = Mem_Alloc(gFiles[fd].size, 0);
        if (*buf == NULL) {
            n = -1;
        } else {
            n = PSXFILE_Read(fd, gFiles[fd].size, *buf);
        }
    }
    File_Close(fd);
    return n;
}

// Reads up to size bytes from the current position and waits for the end
// Читає до size байтів від поточної позиції й чекає на завершення
s32 PSXFILE_Read(u32 fd, u32 size, void* buf) {
    s32 n;

    if (fd < FILE_MAX) {
        if (gFiles[fd].flags == 0) {
            n = -1;
            if (gFileVerbose) {
                printf("PSXFILE_Read(): handle %ld not open\n", fd);
            }
        } else {
            if (gFiles[fd].size < gFiles[fd].pos + size) {
                if (gFileVerbose) {
                    printf("PSXFILE_Read(): size %ld modified %ld\n", size, gFiles[fd].size - gFiles[fd].pos);
                }
                size = gFiles[fd].size - gFiles[fd].pos;
            }
            n = PSXFILE_ReadSync(gFiles[fd].handle, gFiles[fd].lba, gFiles[fd].pos, buf, size);
            gFiles[fd].pos += size;
            PSXFILE_UpdateEof(fd);
        }
    }
    return n;
}

// Asynchronous read: cb is called on completion
// Асинхронне читання: cb викличеться після завершення
s32 PSXFILE_ReadAsync(s32 fd, u32 size, void* buf, void (*cb)(void)) {
    if (gFiles[fd].flags != 0) {
        if (gFiles[fd].size < gFiles[fd].pos + size) {
            size = gFiles[fd].size - gFiles[fd].pos;
        }
        gFileAsyncCb = cb;
        if (PSXFILE_ReadAsyncRaw(gFiles[fd].handle, gFiles[fd].lba, gFiles[fd].pos, buf, size, PSXFILE_AsyncDone) != 0) {
            gFiles[fd].pos += size;
            PSXFILE_UpdateEof(fd);
        } else {
            size = -1;
        }
    } else {
        size = -1;
    }
    return size;
}

// Size of an open file, -1 — it is not open
// Розмір відкритого файлу, -1 — його не відкрито
s32 PSXFILE_Filesize(s32 fd) {
    s32 n = -1;

    if (gFiles[fd].flags & 1) {
        n = gFiles[fd].size;
    } else if (gFileVerbose) {
        printf("PSXFILE_Filesize(): handle %ld not open\n", fd);
    }
    return n;
}

// Moves the position (whence: 0 — from the start, 1 — from the current position, 2 — from the end),
// clamping it to the file size
// Переставляє позицію (whence: 0 — від початку, 1 — від поточної, 2 — від кінця),
// обмежуючи її розміром файлу
s32 PSXFILE_Seek(s32 fd, s32 offset, s32 whence) {
    s32 pos = -1;

    if (gFiles[fd].flags & 1) {
        switch (whence) {
        case 0:
            pos = offset;
            break;
        case 1:
            pos = gFiles[fd].pos + offset;
            break;
        case 2:
            pos = gFiles[fd].size + offset;
            break;
        default:
            pos = offset;
            break;
        }
        pos = CLAMP0(pos, gFiles[fd].size);
        gFiles[fd].pos = pos;
        PSXFILE_UpdateEof(fd);
    }
    return pos;
}

// Moves the position and the CD head
// Пересуває позицію й голівку CD
s32 File_SeekCd(s32 fd, s32 offset, s32 whence) {
    s32 pos = PSXFILE_Seek(fd, offset, whence);

    if (pos != -1) {
        PSXFILE_SeekRaw(gFiles[fd].handle, gFiles[fd].lba, gFiles[fd].pos);
    }
    return pos;
}

// Current position, -1 — the file is not open
// Поточна позиція, -1 — файл не відкрито
s32 PSXFILE_Tell(s32 fd) {
    s32 pos = -1;

    if (gFiles[fd].flags & 1) {
        pos = gFiles[fd].pos;
    }
    return pos;
}

// Whether the end is reached, -1 — the file is not open
// Чи досягнуто кінця, -1 — файл не відкрито
s32 File_IsEof(s32 fd) {
    s32 r = -1;

    if (gFiles[fd].flags & 1) {
        r = gFiles[fd].flags >> 1;
        r &= 1;
    }
    return r;
}

// First sector of the file on the disc, -1 — it is not open
// Перший сектор файлу на диску, -1 — його не відкрито
s32 File_GetLba(s32 fd) {
    s32 r = -1;

    if (gFiles[fd].flags & 1) {
        r = gFiles[fd].lba + gCdTrackStart;
    }
    return r;
}

// Handle of the file system below, -1 — the file is not open
// Дескриптор нижчої файлової системи, -1 — файл не відкрито
s32 PSXFILE_Handle(s32 fd) {
    s32 h = -1;

    if (gFiles[fd].flags & 1) {
        h = gFiles[fd].handle;
    }
    return h;
}

// Updates bit 1 (end of file) from the current position
// Оновлює біт 1 (кінець файлу) за поточною позицією
void PSXFILE_UpdateEof(s32 fd) {
    if (gFiles[fd].flags & 1) {
        if (gFiles[fd].pos >= gFiles[fd].size) {
            gFiles[fd].flags |= 2;
        } else {
            gFiles[fd].flags &= ~2;
        }
    }
}

// An asynchronous read is over: calls the user's callback
// Асинхронне читання завершено: викликає функцію користувача
void PSXFILE_AsyncDone(void) {
    if (gFileAsyncCb != NULL) {
        PCALL(void (*)(void), gFileAsyncCb)();
    }
}

// Starts the CD with room for 500 files
// Запускає CD з місцем на 500 файлів
void PSXFILE_Init(void) {
    PSXFILE_InitCd(500);
}

// Looks up a file on CD; 0 — found, -1 — not found
// Шукає файл на CD; 0 — знайдено, -1 — ні
s32 PSXFILE_Open(char* name, s32* arg1, s32* size, s32 mode) {
    char path[128];
    s32 r;

    File_MakePath(path, gCurDataDir, name);
    if (CdDir_Find(path, arg1, size) != 0) {
        r = 0;
    } else {
        r = -1;
    }
    return r;
}

// Writing is not supported
// Запису немає
s32 PSXFILE_Write(void) {
    printf("Warning: write called but _PCIO not defined\n");
    return -1;
}

// Closes a file of the development PC (type 1 in the high half); CD files need nothing
// Закриває файл комп'ютера розробника (тип 1 у старшій половині); для файлів CD робити нічого
void PSXFILE_Close(u32 handle) {
    s32 id = handle & 0xFFFF;

    if ((handle >> 16) == 1) {
        PCclose(id);
    }
}

// End of the read PSXFILE_ReadSync waits for
// Кінець читання, на яке чекає PSXFILE_ReadSync
void PSXFILE_SyncReadDone(void) {
    gFileReadDone = 1;
}

// Reads size bytes at position pos and waits
// Читає size байтів з позиції pos і чекає
s32 PSXFILE_ReadSync(s32 handle, s32 lba, s32 pos, void* buf, s32 size) {
    s32 id = handle & 0xFFFF;

    if ((u32)handle >> 16 == 1) {
        PClseek(id, pos, 0);
        return PCread(id, buf, size);
    }
    gFileReadDone = 0;
    if (gFileVerbose) {
        printf("hw_psxfile_readSync(): read handle %ld start %ld current %ld buffer %x size %ld\n", handle, lba, pos, buf, size);
    }
    PSXFILE_ReadAsyncRaw(handle, lba, pos, buf, size, PSXFILE_SyncReadDone);
    while (*(volatile s32*)&gFileReadDone == 0) {
    }
    if (gFileVerbose) {
        printf("hw_psxfile_readSync(): done reading\n");
    }
    return size;
}

// Starts a read at position pos; from the development PC it is done at once
// Починає читання з позиції pos; з комп'ютера розробника — одразу
s32 PSXFILE_ReadAsyncRaw(s32 handle, s32 lba, s32 pos, void* buf, s32 size, void (*cb)(void)) {
    if ((u32)handle >> 16 == 1) {
        PClseek(handle, pos, 0);
        PCread(handle, buf, size);
        if (cb != NULL) {
            cb();
        }
    } else {
        CdRead_SetLba(lba + pos / 2048);
        CdRead_SetCallback(cb);
        if (gFileVerbose) {
            printf("hw_psxfile_readAsync(): read %ld bytes in %x\n", size, buf);
        }
        CdRead_Start(buf, size);
    }
    return 1;
}

// Moves the CD head to position pos of the file
// Пересуває голівку CD на позицію pos файлу
void PSXFILE_SeekRaw(s32 handle, s32 lba, s32 pos) {
    if ((u32)handle >> 16 != 1) {
        CdRead_Seek(lba + pos / 2048);
    }
}

// Full path: name if it is absolute (\... or X:...), otherwise dir + name
// Повний шлях: name, якщо він абсолютний (\... або X:...), інакше dir + name
void File_MakePath(char* dst, char* dir, char* name) {
    if (name[0] == '\\' || name[1] == ':') {
        strcpy(dst, name);
    } else {
        strcpy(dst, dir);
        strcat(dst, name);
    }
}

// Resets the CD reader and reads the directory for up to n files
// Скидає читач CD і читає каталог на щонайбільше n файлів
void PSXFILE_InitCd(s32 n) {
    gCdMode = CdlModeSpeed | CdlModeSize1;
    CdRead_Init();
    gCdReader.cb = NULL;
    gCdReader.nsec = 0;
    gCdReader.size = 0;
    gCdReader.buf = NULL;
    gCdReader.lba = 0;
    gCdReader.state = 0;
    gCdReader.curLba = -1;
    gCdReader.lastLba = 0;
    CdDir_Init(n);
}

// Detaches the reader from the CD (e.g. during a video); CdRead_Resume reattaches it
// Відключає читач від CD (напр., на час відео), CdRead_Resume підключає знову
void CdRead_Suspend(void) {
    CdReadyCallback(NULL);
    gCdReader.curLba = -1;
    gCdReader.state = 0;
}

// Returns the CD to the file reader after a movie
// Повертає CD читачеві файлів після відео
void CdRead_Resume(void) {
    CdReadyCallback(CdRead_ReadyCb);
    CdSyncCallback(NULL);
    CdControlB(CdlSetmode, &gCdMode, NULL);
}

// Positions the drive at sector lba: CdlSetloc, then CdlReadN; while the state is 0, sectors are only counted in curLba
// Ставить привід на сектор lba: CdlSetloc, потім CdlReadN; поки стан 0, сектори лише рахуються в curLba
void CdRead_Seek(s32 lba) {
    CdlLOC loc;
    CdReader* r = &gCdReader;

    if (r->state != 0) {
        while (r->state != 0) {
            PORT_SPIN();
        }
    }
    gCdReader.lba = lba + gCdTrackStart;
    Cd_LbaToPos(&loc, gCdReader.lba);
    CdSyncCallback(CdRead_SyncCb);
    gCdReader.state = 3;
    gCdReader.curLba = -1;
    CdSync(0, NULL);
    CdControlF(CdlSetloc, (u8*)&loc);
}

// Sets the first sector of the next read (waits for the previous one)
// Задає перший сектор наступного читання (чекає на попереднє)
void CdRead_SetLba(s32 lba) {
    while (gCdReader.state != 0) {
        PORT_SPIN();
    }
    gCdReader.lba = lba + gCdTrackStart;
}

// Sets the end callback of the next read (waits for the previous one)
// Задає зворотний виклик наступного читання (чекає на попереднє)
void CdRead_SetCallback(void (*cb)(void)) {
    while (gCdReader.state != 0) {
        PORT_SPIN();
    }
    gCdReader.cb = cb;
}

// Starts reading size bytes into buf from sector gCdReader.lba
// Починає читання size байтів у buf із сектора gCdReader.lba
void CdRead_Start(void* buf, s32 size) {
    CdlLOC loc;
    s32 nsec = (size + 0x7FF) / 2048;

    if (gCdReader.state != 0) {
        if (gCdReader.state != 4) {
            gCdReader.state; // state read only: looks like a leftover of disabled debug output / лише читання стану: схоже на залишок вимкненого налагоджувального виводу
        }
        do {
        } while (gCdReader.state != 0);
    }
    gCdReader.buf = buf;
    gCdReader.nsec = nsec;
    gCdReader.size = size;
    if (gCdReader.curLba == gCdReader.lba) {
        gCdReader.state = 5;
    } else {
        Cd_LbaToPos(&loc, gCdReader.lba);
        gCdReader.state = 1;
        gCdReader.curLba = -1;
        CdSyncCallback(CdRead_SyncCb);
        CdSync(0, NULL);
        CdControlF(CdlSetloc, (u8*)&loc);
    }
}

// End of the read CdRead_Sync waits for
// Кінець читання, на яке чекає CdRead_Sync
void CdRead_SyncDone(void) {
    gCdSyncDone = 1;
}

// Synchronous read from the current sector
// Синхронне читання з поточного сектора
void CdRead_Sync(void* buf, s32 size) {
    gCdSyncDone = 0;
    CdRead_SetCallback(CdRead_SyncDone);
    CdRead_Start(buf, size);
    while (*(volatile s32*)&gCdSyncDone == 0) {
    }
}

// CdSyncCallback: a CD command has completed
// CdSyncCallback: завершилася команда CD
void CdRead_SyncCb(u8 status, u8* result) {
    if (status == CdlComplete) {
        switch (gCdReader.state) {
            case 1:
                gCdReader.state = 2;
                CdControlF(CdlReadN, NULL);
                break;
            case 2:
                gCdReader.state = 5;
                gCdReader.curLba = gCdReader.lba;
                CdSyncCallback(NULL);
                break;
            case 3:
                gCdReader.state = 4;
                CdControlF(CdlReadN, NULL);
                break;
            case 4:
                gCdReader.state = 0;
                gCdReader.lastLba = gCdReader.lba;
                CdSyncCallback(NULL);
                break;
        }
    } else {
        CdRead_Retry(status, result);
    }
}

// CdReadyCallback: a sector has arrived
// CdReadyCallback: прийшов сектор
void CdRead_ReadyCb(u8 status, u8* result) {
    u8 tmp[4];
    s32 lba;
    s32 len;
    s32 n;
    u8* p;

    if (status != CdlDataReady) {
        if (status == CdlDiskError) {
            CdRead_Retry(status, result);
        }
        return;
    }
    switch (gCdReader.state) {
        case 0:
            gCdReader.curLba++;
            break;
        case 1:
        case 2:
        case 3:
        case 4:
            break;
        case 5:
            CdGetSector(&gCdSectorHdr, 3);
            CdDataSync(0);
            lba = Cd_PosToLba(&gCdSectorHdr.pos);
            gCdReader.curLba = lba + 1;
            if (lba != gCdReader.lba) {
                gCdReader.state = 0;
                CdRead_Start(gCdReader.buf, gCdReader.size);
                break;
            }
            len = gCdReader.size;
            if (len > 0x800) {
                len = 0x800;
            }
            n = len & ~3;
            CdGetSector(gCdReader.buf, n >> 2);
            gCdReader.buf += n;
            gCdReader.size -= n;
            if (n < 0x800 && gCdReader.size != 0) {
                p = tmp;
                CdGetSector(p, 1);
                CdDataSync(0);
                Mem_Copy8(gCdReader.buf, p, gCdReader.size);
                gCdReader.buf += gCdReader.size;
                gCdReader.size = 0;
            }
            gCdReader.nsec--;
            gCdReader.lba++;
            if (gCdReader.nsec == 0) {
                CdDataSync(0);
                gCdReader.state = 0;
                gCdReader.lastLba = gCdReader.curLba;
                if (gCdReader.cb != NULL) {
                    PCALL(void (*)(void), gCdReader.cb)();
                }
            }
            break;
    }
}

// CD error: resets the position and retries the current operation
// Помилка CD: скидає позицію й повторює поточну операцію
void CdRead_Retry(u8 status, u8* result) {
    gCdReader.curLba = -1;
    gCdErrorCount++;
    CdSyncCallback(NULL);
    if (result[0] & CdlStatShellOpen) {
        CdRead_WaitShellClosed();
    } else {
        CdSync(0, NULL);
    }
    switch (gCdReader.state) {
        case 1:
        case 2:
        case 5:
            gCdReader.state = 0;
            CdRead_Start(gCdReader.buf, gCdReader.size);
            break;
        case 0:
        case 3:
        case 4:
            gCdReader.state = 0;
            CdRead_Seek(gCdReader.lba - gCdTrackStart);
            break;
    }
}

// Delay: an empty loop
// Пауза: порожній цикл
void CdRead_Delay(void) {
    volatile s32 i = 0;

    while (i++ <= 0x16E35F) {
        PORT_SPIN();
    }
}

// Lid is open: waits until it is closed and restarts the drive
// Кришку відкрито: чекає, поки її закриють, і знову запускає привід
void CdRead_WaitShellClosed(void) {
    u8 result[8];

    do {
        CdControl(CdlNop, result, NULL);
    } while (CdStatus() & CdlStatShellOpen);
    CdSync(0, NULL);
    CdRead_Delay();
    CdRead_Delay();
    CdRead_Delay();
    CdRead_Delay();
    CdRead_Delay();
    CdRead_Delay();
    CdRead_Delay();
    do {
        CdControl(CdlGetTN, NULL, result);
    } while (CdSync(0, result) != CdlComplete);
}

#define BTOI(b) (((b) >> 4) * 10 + ((b) & 0xF))

// CdlLOC (BCD min:s:frame) → sector number
// Unlike CdPosToInt, does not subtract 150 (the offset is accounted for via gCdTrackStart)
// CdlLOC (BCD хв:с:кадр) → номер сектора
// На відміну від CdPosToInt не віднімає 150 (зсув рахують через gCdTrackStart)
s32 Cd_PosToLba(CdlLOC* loc) {
    s32 r;

    r = BTOI(loc->minute) * 60;
    r += BTOI(loc->second);
    r *= 75;
    r += BTOI(loc->sector);
    return r;
}

#define ITOB(i) ((i) / 10 * 16 + (i) % 10)

// Sector number → CdlLOC (BCD). Returns no value, although File_GetCdLoc uses it
// Номер сектора → CdlLOC (BCD). Значення не повертає, хоч File_GetCdLoc і бере його
s32 Cd_LbaToPos(CdlLOC* loc, s32 lba) {
    s32 s = lba / 75;

    loc->sector = lba % 75;
    loc->second = s % 60;
    loc->track = 0;
    loc->minute = s / 60;
    loc->sector = ITOB(loc->sector);
    loc->second = ITOB(loc->second);
    loc->minute = ITOB(loc->minute);
}

// Starts the CD and installs the reader's callbacks
// Запускає CD і встановлює зворотні виклики читача
void CdRead_Init(void) {
    CdInit();
    CdControlB(CdlSetmode, &gCdMode, NULL);
    CdReadyCallback(CdRead_ReadyCb);
    CdSyncCallback(NULL);
}
