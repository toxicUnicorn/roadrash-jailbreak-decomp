#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

void VSyncCallback(void (*cb)(void));
s32 SpuSetTransferCallback(void (*cb)(void));
s32 gMusicOpening;
StreamReq* P32 gStreamReq;
s32 D_8005B4F0;
s32 gStreamInited;
volatile s32 gStreamReadStart;
volatile s32 gStreamReading;
char* P32 gPathStream; // stream directory / каталог потоків

// Prepares the CD command queue; the first time also empties it
// Готує чергу команд CD; першого разу ще й спорожнює її
void Stream_Init(void) {
    if (gStreamInited == 0) {
        gCdBusy = 0;
        Stream_ClearQueue();
        gStreamInited = 1;
    }
    gStreamReadStart = 0;
    gStreamReading = 0;
    gMusicOpening = 0;
    D_8005B4F0 = 0;
}

// Cancels the queue; returns whether the CD is still busy
// Скасовує чергу; повертає, чи CD ще зайнятий
s32 Stream_Shutdown(s32 a) {
    Stream_Cancel(a);
    gStreamInited = 0;
    return gCdBusy;
}

// Drops the queued commands and the callback of the current one, then waits for the CD
// Відкидає команди в черзі й зворотний виклик поточної, тоді чекає на CD
s32 Stream_Cancel(s32 a) {
    EnterCriticalSection();
    if (gCdBusy) {
        gStreamReq->cb = NULL;
    }
    Stream_ClearQueue();
    ExitCriticalSection();
    return Cd_WaitIdle(a);
}

// Waits until the CD is free: 1 — without a limit, 2 — at most 200 frames
// Чекає, доки CD звільниться: 1 — без обмеження, 2 — не довше 200 кадрів
s32 Cd_WaitIdle(s32 mode) {
    s32 i;

    if (mode == 1) {
        while (gCdBusy != 0) {
            PORT_SPIN();
        }
    } else if (mode == 2) {
        for (i = 0; i < 200; i++) {
            if (gCdBusy == 0) {
                break;
            }
            VSync(0);
        }
    }
    return gCdBusy;
}

// Takes the next command from the queue and starts reading as soon as a slot frees up for it
// Бере з черги наступну команду й запускає читання, щойно для неї звільниться слот
void Stream_NextCmd(s32 busy) {
    s32 ok;
    s32 r;

    if (busy != 0) {
        return;
    }
    ok = 1;
    do {
        r = StrmCmd_Pop(&gStreamReq);
        if (r == 0 && gStreamReq->kind != 0x200) {
            ok = Blk_IsFree(gStreamReq->arg0, gStreamReq->arg2);
            if (!ok) {
                printf("CdAccess: Dbl Buf Overflow\n");
            }
        }
        if (r == -99) {
            goto empty;
        }
    } while (r != 0 || !ok);
    gCdBusy = 1;
    Stream_StartRead(gStreamReq);
    return;
empty:
    gCdBusy = 0;
}

// Starts the read of request r
// Починає читання запиту r
void Stream_StartRead(StreamReq* r) {
    File_SeekFd(r->fd, r->pos, 0);
    D_8005B4F0++;
    gStreamReadStart = gGameState->time;
    gStreamReading = 1;
    if (File_ReadAsync(r->fd, r->buf, r->size, Stream_ReadDone) < 0) {
        gStreamReading = 0;
    }
}

// How long the current read has lasted: 0 — up to 240 frames, 1 — up to 3000, 2 — longer
// Скільки триває поточне читання: 0 — до 240 кадрів, 1 — до 3000, 2 — довше
s32 Stream_CheckTimeout(void) {
    s32 d;

    if (gStreamReading == 0) {
        return 0;
    }
    d = gGameState->time - gStreamReadStart;
    if (d < 0) {
        d = -d;
    }
    if (d < 241) {
        return 0;
    }
    if (d >= 3001) {
        return 2;
    }
    return 1;
}

// Empties the command queue
// Спорожнює чергу команд
void Stream_ClearQueue(void) {
    gNumMusicReads = 0;
    gStrmCmdCount = 0;
    gStrmCmdRead = 0;
    gStrmCmdWrite = 0;
}

// Music reads in the queue (commands of kind 8)
// Скільки читань музики в черзі (команди kind 8)
s32 Stream_CountMusicReads(void) {
    s32 v;

    EnterCriticalSection();
    v = gNumMusicReads;
    ExitCriticalSection();
    return v;
}

extern StreamReq gStrmCmds[50];

// Puts a copy of the command into the ring queue gStrmCmds; -100 if the queue is full.
// If the queue was empty and the CD is free, starts reading at once
// Кладе копію команди в кільцеву чергу gStrmCmds; -100, якщо черга повна.
// Якщо черга була порожня і CD вільний, одразу запускає читання
s32 StrmCmd_Push(StreamReq* r) {
    s32 ret = 0;

    if (gStrmCmdCount == 49) {
        ret = -100;
    } else {
        Mem_Copy32(&gStrmCmds[gStrmCmdWrite], r, sizeof(StreamReq));
        gStrmCmdWrite++;
        gStrmCmdWrite = ((u32)gStrmCmdWrite < 50) ? gStrmCmdWrite : 0;
        EnterCriticalSection();
        gStrmCmdCount++;
        if (r->kind == 8) {
            gNumMusicReads++;
        }
        ExitCriticalSection();
        if (gStrmCmdCount == 1 && !gCdBusy) {
            Stream_NextCmd(0);
        }
    }
    return ret;
}

// Takes a command from the ring queue gStrmCmds; -99 if the queue is empty
// Бере команду з кільцевої черги gStrmCmds; -99, якщо черга порожня
s32 StrmCmd_Pop(StreamReq* P32* out) {
    s32 r = 0;

    if (gStrmCmdCount == 0) {
        r = -99;
    } else {
        *out = &gStrmCmds[gStrmCmdRead];
        gStrmCmdRead = ++gStrmCmdRead < 50 ? gStrmCmdRead : 0;
        gStrmCmdCount--;
        if ((*out)->kind == 8) {
            gNumMusicReads--;
        }
    }
    return r;
}

// The read is over: calls the request's callback and goes on to the next command
// Читання завершено: викликає функцію запиту й переходить до наступної команди
void Stream_ReadDone(void) {
    StreamReq* r = gStreamReq;

    gStreamReading = 0;
    gMusicOpening++;
    if (r->cb != NULL) {
        PCALL(void (*)(s32, s32, s32), r->cb)(r->arg0, r->kind, r->arg2);
    }
    Stream_NextCmd(0);
}

// Double CD speed (CdlSetmode, CdlModeSpeed)
// Подвійна швидкість CD (CdlSetmode, CdlModeSpeed)
void Cd_SetDoubleSpeed(void) {
    u8 param[8];

    param[0] = CdlModeSpeed;
    CdControl(CdlSetmode, param, NULL);
    VSync(3);
}

// Opens the music (one player) and track streams of the race
// Відкриває потоки музики (один гравець) і траси
void Race_OpenStreams(void) {
    if (gGameState->numPlayers == 1) {
        Music_Open();
    }
    Replay_OpenFiles();
    Stream_Cancel(2);
}

// Closes the streams of the race; restarts the file system if the CD did not stop
// Закриває потоки гонки; перезапускає файлову систему, якщо CD не зупинився
void Race_CloseStreams(void) {
    s32 r = Stream_Cancel(2);

    if (gGameState->numPlayers == 1) {
        Music_Close();
    }
    Replay_CloseFiles();
    if (r) {
        Strm_InitFiles();
    }
}

// Puts the track streams at the start line and opens them
// Ставить потоки траси на лінію старту й відкриває їх
void Race_StartStreams(void) {
    RaceMark* p = gRaceCfg.start;

    Replay_SetRoutePos(p->id, p->pos >> 16, p->dir);
    Replay_OpenAll();
}

// Frame step of the track and music streams; a late or failed read stops the race (unk28)
// Крок потоків траси й музики за кадр; запізніле чи невдале читання зупиняє гонку (unk28)
void Race_StepStreams(void) {
    s32 t;
    s32 v;

    Replay_StepAll();
    Blk_ProcessNew();
    if (gGameState->numPlayers == 1) {
        Music_Step();
    }
    t = Stream_CheckTimeout();
    if (t != 0 || gGameState->mode == 4) {
        v = ((Racers_AnyNegScore() != 0) << 1) | (t == 2);
        gGameState->stall = v;
    }
}

// Opens a file of the stream directory
// Відкриває файл із каталогу потоків
s32 Strm_OpenFile(char* name) {
    char path[128];

    path[0] = '\0';
    strcat(path, gPathStream);
    strcat(path, name);
    return File_OpenOnDevice(path, 0);
}

extern BlkSlot* P32 gStrmBlocks[]; // slots taken for reading / слоти, захоплені під читання
void Blk_ReadCb(s32 a, s32 b, s32 c);

// Takes slots for n blocks and queues their reading from stream s (0x4000 bytes each);
// 1 — everything is queued, -1 — the stream ended or the queue is full (then frees the remaining slots)
// Захоплює слоти під n блоків і ставить у чергу їх читання з потоку s (по 0x4000 байт);
// 1 — усе в черзі, -1 — потік скінчився або черга повна (тоді звільняє решту слотів)
s32 Strm_QueueBlocks(Strm* s, s32 n, s32 a, s32 b) {
    StreamReq req;
    s32 i;
    s32 cnt;

    if (s->flags & 2) {
        return -1;
    }
    cnt = Blk_Alloc(gStrmBlocks, n, s->kind, a, b);
    for (i = 0; i < cnt; i++) {
        if (Strm_CheckEof(s)) {
            Blk_ReleaseList((BlkRef* P32*)&gStrmBlocks[i], cnt - i);
            return -1;
        }
        req.kind = s->kind;
        req.fd = s->fd;
        req.pos = s->pos;
        req.arg0 = gStrmBlocks[i]->idx;
        req.buf = gStrmBlocks[i]->base;
        req.arg2 = b;
        req.cb = Blk_ReadCb;
        req.size = 0x4000;
        if (StrmCmd_Push(&req) == -100) {
            Blk_ReleaseList((BlkRef* P32*)&gStrmBlocks[i], cnt - i);
            return -1;
        }
        s->pos += 0x4000;
    }
    return 1;
}

// Position in the file
// Позиція у файлі
u32 Strm_Tell(Strm* s) {
    return s->pos;
}

// Moves to offset off from the start of the stream, but not past its end; returns the position in the file
// Пересуває на зміщення off від початку потоку, але не далі від кінця; повертає позицію у файлі
u32 Strm_Seek(Strm* s, u32 off) {
    off += s->base;
    if (off < s->end) {
        s->pos = off;
        s->flags &= ~2;
    } else {
        s->pos = s->end;
        Strm_SetEof(s);
    }
    return s->pos;
}

// Updates the end-of-file flag and returns it
// Оновлює прапорець кінця файлу й повертає його
u32 Strm_CheckEof(Strm* s) {
    if (s->pos >= s->end) {
        Strm_SetEof(s);
    } else {
        Strm_ClearEof(s);
    }
    return s->flags & 2;
}

// Releases the blocks of n list entries
// Звільняє блоки n записів списку
void Blk_ReleaseList(BlkRef* P32* list, s32 n) {
    s32 i;

    for (i = 0; i < n; i++, list++) {
        Blk_ReleaseIdx((*list)->unk4);
    }
}

// The stream has ended
// Потік скінчився
void Strm_SetEof(Strm* s) {
    s->flags |= 2;
    gStrmFlags[s->fd].flags &= ~0x100;
}

// The stream has not ended
// Потік не скінчився
void Strm_ClearEof(Strm* s) {
    s->flags &= ~2;
    gStrmFlags[s->fd].flags &= ~0x100;
}

// Starts the file system over after a CD failure
// Запускає файлову систему наново після збою CD
void Strm_InitFiles(void) {
    CdReadyCallback(NULL);
    CdReadCallback(0);
    D_80010000[0] = 0;
    if (File_Init(0, 0, gFileDevices) < 0) {
        printf("Error; on File_Init.\n");
    }
    gFileDevice = 0;
}
