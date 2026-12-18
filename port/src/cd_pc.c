// PC port: the CD drive instead of libcd from PsyCross (it lacks CdSyncCallback, CdlReadN, CdSync(0)).
// The game's driver (src/file.c, stream.c, F) is interrupt-driven: command → CdSyncCallback(CdlComplete), then
// for each sector CdReadyCallback(CdlDataReady), in which the game fetches the data with CdGetSector. Here the
// interrupts are emulated by a separate drive thread: while it calls a callback it holds PortIrq_Lock (the lock
// that EnterCriticalSection takes), so callbacks never run inside the game's critical sections. The image is raw
// 2352-byte sectors; LBA 150 (00:02:00) is the first sector of the file.
// ПК-порт: CD-привід замість libcd з PsyCross (у ньому немає CdSyncCallback, CdlReadN, CdSync(0)).
// Драйвер гри (src/file.c, stream.c, F) працює на перериваннях: команда → CdSyncCallback(CdlComplete), далі на
// кожен сектор CdReadyCallback(CdlDataReady), у якому гра забирає дані через CdGetSector. Тут переривання імітує
// окремий потік приводу: викликаючи функцію зворотного виклику, він тримає PortIrq_Lock (той самий замок, що
// його бере EnterCriticalSection), тож такі виклики ніколи не потрапляють усередину критичних секцій гри.
// Образ складається із сирих секторів по 2352 байти; LBA 150 (00:02:00) — перший сектор файлу.
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "port.h"

typedef unsigned char u8;
typedef void (*CdlCB)(u8 status, u8* result);
typedef void (*CdlDataCB)(void);

enum { CdlNop = 1, CdlSetloc = 2, CdlPlay = 3, CdlReadN = 6, CdlStandby = 7, CdlStop = 8, CdlPause = 9, CdlInit = 0xA,
       CdlMute = 0xB, CdlDemute = 0xC, CdlSetfilter = 0xD, CdlSetmode = 0xE, CdlGetparam = 0xF, CdlGetlocL = 0x10,
       CdlGetlocP = 0x11, CdlGetTN = 0x13, CdlGetTD = 0x14, CdlSeekL = 0x15, CdlSeekP = 0x16, CdlReadS = 0x1B };
enum { CdlNoIntr = 0, CdlDataReady = 1, CdlComplete = 2, CdlAcknowledge = 3, CdlDataEnd = 4, CdlDiskError = 5 };
enum { CdlStatStandby = 0x02, CdlStatRead = 0x20, CdlStatSeek = 0x40 };
enum { CdlModeSize1 = 0x20, CdlModeRT = 0x40, CdlModeSpeed = 0x80 };

#define SECTOR 2352
#define SECTOR_DATA 24      // Mode 2 Form 1 data offset / зміщення даних Mode 2 Form 1
#define SECTOR_HEADER 12    // with CdlModeSize1 the header is returned too / з CdlModeSize1 повертаємо й заголовок
#define SUBMODE 18          // subheader submode byte / байт submode підзаголовка
#define SUBMODE_AUDIO 0x04

// The "interrupt" lock (the PsyQ EnterCriticalSection in psyq_extra.c takes it). It is recursive, because
// critical sections nest. SDL mutexes are recursive already; the owner is tracked separately for
// PortIrq_HeldByMe. The mutex is created on first use, since the lock may be taken before PortCd_Open.
// Замок «переривань» (його бере EnterCriticalSection PsyQ з psyq_extra.c). Він рекурсивний, бо критичні секції
// бувають вкладеними. М'ютекси SDL рекурсивні й так; власника відстежуємо окремо для PortIrq_HeldByMe. М'ютекс
// створюємо під час першого використання, бо замок можуть узяти ще до PortCd_Open.
static SDL_mutex* sIrq;
static SDL_atomic_t sIrqOwner; // SDL_threadID of the holder, 0 = free / SDL_threadID власника, 0 — вільний
static int sIrqDepth;          // changed only by the holder / змінює лише власник
static SDL_mutex* IrqMutex(void) {
    if (SDL_AtomicGetPtr((void**)&sIrq) == NULL) {
        SDL_mutex* m = SDL_CreateMutex();
        if (!SDL_AtomicCASPtr((void**)&sIrq, NULL, m)) {
            SDL_DestroyMutex(m); // another thread won the race / інший потік встиг першим
        }
    }
    return sIrq;
}
void PortIrq_Lock(void) {
    SDL_LockMutex(IrqMutex());
    if (sIrqDepth++ == 0) {
        SDL_AtomicSet(&sIrqOwner, (int)SDL_ThreadID());
    }
}
void PortIrq_Unlock(void) {
    if (!PortIrq_HeldByMe()) { // unlock without a matching lock: ignored / відпускання без парного захоплення: ігноруємо
        return;
    }
    if (--sIrqDepth == 0) {
        SDL_AtomicSet(&sIrqOwner, 0);
    }
    SDL_UnlockMutex(sIrq);
}
// Like PortIrq_Lock, but gives up after ms milliseconds (only for leaving the game: a thread stuck with the lock must
// not hang the exit). 1 — taken
// Як PortIrq_Lock, але здається через ms мілісекунд (лише для виходу з гри: потік, що застряг із замком, не має
// вішати вихід). 1 — замок узято
int PortIrq_LockFor(int ms) {
    Uint32 start = SDL_GetTicks();
    while (SDL_TryLockMutex(IrqMutex()) != 0) {
        if (SDL_GetTicks() - start >= (Uint32)ms) return 0;
        SDL_Delay(1);
    }
    if (sIrqDepth++ == 0) {
        SDL_AtomicSet(&sIrqOwner, (int)SDL_ThreadID());
    }
    return 1;
}
// the SDL_threadID of the holder, 0 if free (for the exit log) / SDL_threadID власника, 0 — вільний (для журналу виходу)
int PortIrq_Owner(void) {
    return SDL_AtomicGet(&sIrqOwner);
}
// 1 if the calling thread holds the lock ("interrupts disabled" in the game's terms)
// 1, якщо замок тримає потік, що викликав функцію («переривання вимкнено» в термінах гри)
int PortIrq_HeldByMe(void) {
    return SDL_AtomicGet(&sIrqOwner) == (int)SDL_ThreadID();
}

static FILE* sImage;
static long sImageSectors;
// guards the drive state (not to be confused with PortIrq, which means "interrupts disabled")
// захищає стан приводу (не плутати з PortIrq, який означає «переривання вимкнено»)
static SDL_mutex* sCdLock;
static PlatEvent *sWake, *sDone; // sWake wakes the drive thread; sDone: a command has completed / sWake будить потік приводу; sDone: команда завершилася

static CdlCB sSyncCb, sReadyCb;
static CdlDataCB sDataCb;
static volatile int sPending; // the command is waiting for CdlComplete / команда чекає на CdlComplete
static volatile int sReading; // reading sectors (ReadN/ReadS) / читаємо сектори (ReadN/ReadS)
static int sLba = 150; // current position (absolute, from 150) / поточна позиція (абсолютна, з 150)
static u8 sMode;
static u8 sStatus = CdlStatStandby;
static u8 sResult[8];
static u8 sSector[SECTOR];
static int sSectorPos; // offset in sSector that the next CdGetSector reads from / зміщення в sSector, з якого читатиме наступний CdGetSector

static int sLog = -1;
static int sLogSectors;
#define CDLOG(...) do { if (sLog) { fprintf(stderr, "[%.2f] ", PortClock_Seconds()); fprintf(stderr, __VA_ARGS__); fflush(stderr); } } while (0)

static int Bcd2i(u8 b) {
    return (b >> 4) * 10 + (b & 0xF);
}
static u8 I2bcd(int i) {
    return (u8)(i / 10 * 16 + i % 10);
}

int CdPosToInt(u8* p) {
    return (Bcd2i(p[0]) * 60 + Bcd2i(p[1])) * 75 + Bcd2i(p[2]) - 150;
}

u8* CdIntToPos(int i, u8* p) {
    i += 150;
    p[2] = I2bcd(i % 75);
    p[1] = I2bcd(i / 75 % 60);
    p[0] = I2bcd(i / 75 / 60);
    return p;
}

// Reads absolute sector lba into out (zeros outside the image or on a read error)
// Читає абсолютний сектор lba в out (нулі поза образом або в разі помилки читання)
// Only the drive thread calls it. A seek only when the sector is not the next one: fseek drops the stdio buffer, and
// reading through that buffer is what keeps it to one SD access per many sectors on the Switch
// Викликає лише потік приводу. Шукаємо позицію, лише коли сектор не наступний: fseek скидає буфер stdio, а саме
// читання через буфер дає на Switch один доступ до SD на багато секторів
static long sNextSector = -1; // sector the file position is at, -1: unknown / сектор, на якому стоїть позиція файлу, -1: невідомо
static int ReadSector(int lba, u8* out) {
    long n = lba - 150;

    if (sImage == NULL || n < 0 || n >= sImageSectors || (n != sNextSector && fseek(sImage, n * SECTOR, SEEK_SET) != 0) ||
        fread(out, 1, SECTOR, sImage) != SECTOR) {
        sNextSector = -1;
        memset(out, 0, SECTOR);
        return 0;
    }
    sNextSector = n + 1;
    return 1;
}

static SDL_threadID sCdThreadId;
static SDL_Thread* sCdThread;
static SDL_atomic_t sCdQuit; // PortCd_Close asks the thread to end / PortCd_Close просить потік завершитися

// The drive thread. Sector rate: 75 per second, 150 at double speed. Each sector is due one period after the
// previous due time (next += period), not after the previous delivery, so the rate does not depend on how long
// the callback runs or on the Sleep granularity.
// Потік приводу. Швидкість видачі секторів: 75 за секунду, 150 на подвійній швидкості. Час кожного сектора
// відлічуємо від запланованого часу попереднього (next += period), а не від моменту його видачі, тож швидкість
// не залежить від тривалості функції зворотного виклику чи від точності Sleep.
static int SDLCALL CdThread(void* arg) {
    static u8 buf[SECTOR];
    double next = 0.0;
    (void)arg;
    sCdThreadId = SDL_ThreadID();
    fprintf(stderr, "CD: thread %X\n", (unsigned)sCdThreadId); // for the exit log / для журналу виходу
    sLog = getenv("RRJ_CDLOG") != NULL;
    Plat_WorkerThread();
    for (;;) {
        int deliver = 0, lba;
        CdlCB cb;
        if (sReading && !sPending) {
            double now = PortClock_Seconds();
            // the first sector, or more than 0.1 s behind schedule: start the schedule anew
            // перший сектор або відставання від розкладу понад 0,1 с: починаємо розклад заново
            if (next == 0.0 || now - next > 0.1) next = now + 1.0 / 150.0;
            Plat_EventWait(sWake, next > now ? next - now : 0.0); // until the next sector is due or a new command arrives / до часу наступного сектора або нової команди
        } else {
            Plat_EventWait(sWake, -1.0);
        }
        if (SDL_AtomicGet(&sCdQuit)) return 0;

        if (sPending) {
            PortIrq_Lock();
            SDL_LockMutex(sCdLock);
            sPending = 0;
            sResult[0] = sStatus;
            cb = sSyncCb;
            SDL_UnlockMutex(sCdLock);
            CDLOG("CD: complete -> %s\n", cb ? "callback" : "no callback");
            if (cb != NULL) {
                cb(CdlComplete, sResult);
            }
            PortIrq_Unlock();
            Plat_EventSet(sDone);
            // the first sector of a new read comes one sector period after the command, as on a real drive: the
            // game sets up its callbacks in between. A sector delivered at once was lost, and the game then waited
            // until its own timeout
            // перший сектор нового читання надходить через один період сектора після команди, як на справжньому
            // приводі: гра тим часом встановлює свої функції зворотного виклику. Сектор, виданий одразу, губився,
            // і гра потім чекала, доки спливе її власний тайм-аут
            next = PortClock_Seconds() + ((sMode & CdlModeSpeed) ? 1.0 / 150.0 : 1.0 / 75.0);
            continue;
        }
        if (!sReading || PortClock_Seconds() < next) {
            continue;
        }
        next += (sMode & CdlModeSpeed) ? 1.0 / 150.0 : 1.0 / 75.0;
        // the file is read with no lock held; if the game has moved the head meanwhile, the sector is discarded
        // файл читаємо, не тримаючи жодного замка; якщо гра тим часом перемістила головку, сектор відкидаємо
        lba = sLba;
        ReadSector(lba, buf);
        PortIrq_Lock();
        SDL_LockMutex(sCdLock);
        // if a command was issued meanwhile (e.g. Setloc during a read), it must complete first: no sector now
        // якщо тим часом подано команду (напр. Setloc під час читання), спершу має завершитися вона: сектор зараз
        // не видаємо
        if (sReading && !sPending && sLba == lba) {
            memcpy(sSector, buf, SECTOR);
            sLba++;
            sSectorPos = (sMode & CdlModeSize1) ? SECTOR_HEADER : SECTOR_DATA;
            // On the PS1 real-time XA audio sectors (bit 2 of the subheader's submode byte) go to the SPU, not to the
            // callback; the port has no XA playback yet, so such sectors are skipped
            // Сектори XA-звуку реального часу (біт 2 байта submode в підзаголовку) на PS1 ідуть у SPU, а не у
            // функцію зворотного виклику; порт XA поки не відтворює, тож такі сектори пропускаємо
            deliver = !((sMode & CdlModeRT) && (sSector[SUBMODE] & SUBMODE_AUDIO));
        }
        cb = sReadyCb;
        sResult[0] = sStatus;
        SDL_UnlockMutex(sCdLock);
        if (sLog > 0 && sLogSectors++ < 100000) {
            CDLOG("CD: sector %d submode=%02X %s\n", lba, sSector[SUBMODE], !deliver ? "skipped" : cb ? "callback" : "no callback");
        }
        if (deliver && cb != NULL) {
            cb(CdlDataReady, sResult);
        }
        if (deliver && sDataCb != NULL) {
            sDataCb();
        }
        PortIrq_Unlock();
    }
    return 0;
}

void PortCd_Open(const char* path) {
    SDL_Thread* t;
    sCdLock = SDL_CreateMutex();
    sWake = Plat_EventCreate();
    sDone = Plat_EventCreate();
    sImage = fopen(path, "rb");
    sNextSector = -1;
    if (sImage != NULL) {
        // 64 sectors at a time instead of the small default buffer / 64 сектори за раз замість малого типового буфера
        setvbuf(sImage, NULL, _IOFBF, 64 * SECTOR);
        fseek(sImage, 0, SEEK_END);
        sImageSectors = ftell(sImage) / SECTOR;
    } else {
        fprintf(stderr, "CD: no image %s\n", path);
    }
    t = SDL_CreateThread(CdThread, "rrj_cd", NULL);
    if (t == NULL) {
        fprintf(stderr, "CD: cannot start the drive thread: %s\n", SDL_GetError());
        return;
    }
    sCdThread = t; // runs until PortCd_Close / працює до PortCd_Close
}

// Leaving the game cleanly: ends the drive thread and closes the image (the caller does not hold the interrupt lock)
// Чистий вихід із гри: завершує потік приводу й закриває образ (той, хто викликає, не тримає замка переривань)
void PortCd_Close(void) {
    if (sCdThread != NULL) {
        SDL_AtomicSet(&sCdQuit, 1);
        Plat_EventSet(sWake);
        SDL_WaitThread(sCdThread, NULL);
        sCdThread = NULL;
    }
    if (sImage != NULL) {
        fclose(sImage);
        sImage = NULL;
    }
}

int CdInit(void) {
    sReading = 0;
    sPending = 0;
    return sImage != NULL;
}

static int Command(u8 com, u8* param, u8* result) {
    if (sLog < 0) {
        sLog = getenv("RRJ_CDLOG") != NULL;
    }
    CDLOG("CD: command %02X%s lba=%d mode=%02X\n", com, param ? " (param)" : "", com == CdlSetloc && param ? CdPosToInt(param) + 150 : sLba, sMode);
    SDL_LockMutex(sCdLock);
    switch (com) {
        case CdlSetloc:
            if (param != NULL) sLba = CdPosToInt(param) + 150;
            break;
        case CdlReadN:
        case CdlReadS:
            if (param != NULL) {
                sLba = CdPosToInt(param) + 150;
            }
            sReading = 1;
            sStatus = CdlStatStandby | CdlStatRead;
            break;
        case CdlPause:
        case CdlStop:
        case CdlInit:
        case CdlStandby:
            sReading = 0;
            sStatus = CdlStatStandby;
            break;
        case CdlSetmode:
            if (param != NULL) sMode = param[0];
            break;
        case CdlSeekL:
        case CdlSeekP:
            break;
        case CdlGetTN:
            if (result != NULL) {
                result[0] = sStatus;
                result[1] = 1;
                result[2] = 1;
            }
            break;
        case CdlGetparam:
            if (result != NULL) {
                result[0] = sStatus;
                result[1] = sMode;
            }
            break;
        default:
            break;
    }
    if (result != NULL && com != CdlGetTN && com != CdlGetparam) {
        result[0] = sStatus;
    }
    sPending = 1;
    SDL_UnlockMutex(sCdLock);
    Plat_EventSet(sWake);
    return 1;
}

int CdControl(u8 com, u8* param, u8* result) {
    return Command(com, param, result);
}

int CdControlF(u8 com, u8* param) {
    return Command(com, param, NULL);
}

int CdSync(int mode, u8* result);
int CdControlB(u8 com, u8* param, u8* result) {
    Command(com, param, result);
    CdSync(0, result);
    return 1;
}

// mode 0 — wait until the command completes; 1 — only return the status. If the callback issues a new command, we
// wait for that one too. Command() changes the drive state at once, so on the drive thread itself (CdSync called
// from a CD callback) there is no need to wait, and waiting there would hang: only that thread completes
// commands.
// mode 0 — чекати, доки команда завершиться; 1 — лише повернути стан. Якщо функція зворотного виклику подає нову
// команду, чекаємо й на неї. Command() змінює стан приводу одразу, тож у самому потоці приводу (CdSync,
// викликана з функції зворотного виклику CD) чекати немає потреби, та й очікування там зависло б: команди
// завершує лише цей потік.
int CdSync(int mode, u8* result) {
    // we do not wait with interrupts disabled either: the drive thread needs the IRQ lock to complete the command
    // не чекаємо й тоді, коли переривання вимкнено: щоб завершити команду, потокові приводу потрібен замок
    // переривань
    if (mode == 0 && SDL_ThreadID() != sCdThreadId && !PortIrq_HeldByMe()) {
        while (sPending) {
            Plat_EventWait(sDone, 0.001);
        }
    }
    if (result != NULL) {
        result[0] = sStatus;
    }
    return sPending ? CdlNoIntr : CdlComplete;
}

int CdReady(int mode, u8* result) {
    if (result != NULL) {
        result[0] = sStatus;
    }
    return sReading ? CdlDataReady : CdlNoIntr;
}

int CdStatus(void) {
    return sStatus;
}

int CdLastCom(void) {
    return 0;
}

// Copies the next `words` 32-bit words of the current sector (starting from the header if CdlModeSize1 is set)
// Копіює наступні words 32-бітних слів поточного сектора (починаючи із заголовка, якщо задано CdlModeSize1)
int CdGetSector(void* madr, int words) {
    int n = words * 4;

    if (sSectorPos + n > SECTOR) {
        n = SECTOR - sSectorPos;
    }
    memcpy(madr, sSector + sSectorPos, n);
    sSectorPos += n;
    return 1;
}

int CdDataSync(int mode) {
    return 0;
}

CdlCB CdSyncCallback(CdlCB f) {
    CdlCB old = sSyncCb;
    sSyncCb = f;
    return old;
}

CdlCB CdReadyCallback(CdlCB f) {
    CdlCB old = sReadyCb;
    sReadyCb = f;
    return old;
}

// The game installs this callback, but the port's drive never calls it: the game's driver does not use CdRead
// Гра встановлює цю функцію зворотного виклику, але привід порту її не викликає: драйвер гри не користується
// CdRead
CdlCB CdReadCallback(CdlCB f) {
    (void)f;
    return NULL;
}

void* CdDataCallback(CdlDataCB f) {
    CdlDataCB old = sDataCb;
    sDataCb = f;
    return (void*)old;
}

// Disc table of contents: a single data track that starts at 00:02:00; loc[0] is the end of the disc
// Зміст диска: одна доріжка даних, що починається з 00:02:00; loc[0] — кінець диска
int CdGetToc(u8* loc) {
    int end = (int)sImageSectors + 150;

    loc[0] = I2bcd(end / 75 / 60);
    loc[1] = I2bcd(end / 75 % 60);
    loc[2] = I2bcd(end % 75);
    loc[3] = 0;
    loc[4] = 0x00;
    loc[5] = 0x02;
    loc[6] = 0x00;
    loc[7] = 1;
    return 1;
}

// PsyCross (PsyX_main.cpp) calls this on exit to stop its own CD streaming; that module is not built into the
// port, so this is an empty stub
// PsyCross (PsyX_main.cpp) викликає цю функцію під час виходу, щоб зупинити власне потокове читання CD; цього
// модуля в порті немає, тож тут порожня заглушка
void PsyX_CDStream_Stop(void) {
}
