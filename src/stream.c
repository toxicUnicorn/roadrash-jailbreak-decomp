#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

void VSyncCallback(void (*cb)(void));
s32 SpuSetTransferCallback(void (*cb)(void));
s32 D_8005B4E8;
StreamReq* P32 D_8005B4EC;
s32 D_8005B4F0;
s32 D_8005AE18;
volatile s32 D_8005AE1C;
volatile s32 D_8005AE20;
char* P32 D_8005AE2C; // stream directory / каталог потоків

void func_800229B0(void) {
    if (D_8005AE18 == 0) {
        gCdBusy = 0;
        func_80022CC4();
        D_8005AE18 = 1;
    }
    D_8005AE1C = 0;
    D_8005AE20 = 0;
    D_8005B4E8 = 0;
    D_8005B4F0 = 0;
}

s32 func_800229F4(s32 a) {
    func_80022A1C(a);
    D_8005AE18 = 0;
    return gCdBusy;
}

s32 func_80022A1C(s32 a) {
    EnterCriticalSection();
    if (gCdBusy) {
        D_8005B4EC->cb = NULL;
    }
    func_80022CC4();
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
        r = StrmCmd_Pop(&D_8005B4EC);
        if (r == 0 && D_8005B4EC->kind != 0x200) {
            ok = Blk_IsFree(D_8005B4EC->unkC, D_8005B4EC->unk14);
            if (!ok) {
                printf("CdAccess: Dbl Buf Overflow\n");
            }
        }
        if (r == -99) {
            goto empty;
        }
    } while (r != 0 || !ok);
    gCdBusy = 1;
    Stream_StartRead(D_8005B4EC);
    return;
empty:
    gCdBusy = 0;
}

void Stream_StartRead(StreamReq* r) {
    File_SeekFd(r->fd, r->pos, 0);
    D_8005B4F0++;
    D_8005AE1C = gGameState->unkC;
    D_8005AE20 = 1;
    if (File_ReadAsync(r->fd, r->buf, r->size, Stream_ReadDone) < 0) {
        D_8005AE20 = 0;
    }
}

// How long the current read has lasted: 0 — up to 240 frames, 1 — up to 3000, 2 — longer
// Скільки триває поточне читання: 0 — до 240 кадрів, 1 — до 3000, 2 — довше
s32 Stream_CheckTimeout(void) {
    s32 d;

    if (D_8005AE20 == 0) {
        return 0;
    }
    d = gGameState->unkC - D_8005AE1C;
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

void func_80022CC4(void) {
    D_80053474 = 0;
    gStrmCmdCount = 0;
    gStrmCmdRead = 0;
    gStrmCmdWrite = 0;
}

s32 func_80022CEC(void) {
    s32 v;

    EnterCriticalSection();
    v = D_80053474;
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
            D_80053474++;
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
            D_80053474--;
        }
    }
    return r;
}

void Stream_ReadDone(void) {
    StreamReq* r = D_8005B4EC;

    D_8005AE20 = 0;
    D_8005B4E8++;
    if (r->cb != NULL) {
        PCALL(void (*)(s32, s32, s32), r->cb)(r->unkC, r->kind, r->unk14);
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

void func_80022F78(void) {
    if (gGameState->numPlayers == 1) {
        Music_Open();
    }
    Replay_OpenFiles();
    func_80022A1C(2);
}

void func_80022FC0(void) {
    s32 r = func_80022A1C(2);

    if (gGameState->numPlayers == 1) {
        func_80024760();
    }
    func_800236C0();
    if (r) {
        Strm_InitFiles();
    }
}

void func_80023020(void) {
    RaceMark* p = D_800D6170.start;

    Replay_SetRoutePos(p->id, p->pos >> 16, p->dir);
    func_80023714();
}

void func_8002305C(void) {
    s32 t;
    s32 v;

    func_800237B8();
    Blk_ProcessNew();
    if (gGameState->numPlayers == 1) {
        Music_Step();
    }
    t = Stream_CheckTimeout();
    if (t != 0 || gGameState->mode == 4) {
        v = ((Racers_AnyNegScore() != 0) << 1) | (t == 2);
        gGameState->unk28 = v;
    }
}

s32 Strm_OpenFile(char* name) {
    char path[128];

    path[0] = '\0';
    strcat(path, D_8005AE2C);
    strcat(path, name);
    return File_OpenOnDevice(path, 0);
}

extern BlkSlot* P32 D_800D7D80[]; // slots taken for reading / слоти, захоплені під читання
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
    cnt = Blk_Alloc(D_800D7D80, n, s->unk8, a, b);
    for (i = 0; i < cnt; i++) {
        if (func_80023300(s)) {
            func_80023358((Unk23358* P32*)&D_800D7D80[i], cnt - i);
            return -1;
        }
        req.kind = s->unk8;
        req.fd = s->unk0;
        req.pos = s->pos;
        req.unkC = D_800D7D80[i]->unk4;
        req.buf = D_800D7D80[i]->base;
        req.unk14 = b;
        req.cb = Blk_ReadCb;
        req.size = 0x4000;
        if (StrmCmd_Push(&req) == -100) {
            func_80023358((Unk23358* P32*)&D_800D7D80[i], cnt - i);
            return -1;
        }
        s->pos += 0x4000;
    }
    return 1;
}

u32 Strm_Tell(Strm* s) {
    return s->pos;
}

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

u32 func_80023300(Strm* s) {
    if (s->pos >= s->end) {
        Strm_SetEof(s);
    } else {
        Strm_ClearEof(s);
    }
    return s->flags & 2;
}

void func_80023358(Unk23358* P32* list, s32 n) {
    s32 i;

    for (i = 0; i < n; i++, list++) {
        Blk_ReleaseIdx((*list)->unk4);
    }
}

void Strm_SetEof(Strm* s) {
    s->flags |= 2;
    D_800D6510[s->unk0].flags &= ~0x100;
}

void Strm_ClearEof(Strm* s) {
    s->flags &= ~2;
    D_800D6510[s->unk0].flags &= ~0x100;
}

void Strm_InitFiles(void) {
    CdReadyCallback(NULL);
    CdReadCallback(0);
    D_80010000[0] = 0;
    if (File_Init(0, 0, gFileDevices) < 0) {
        printf("Error; on File_Init.\n");
    }
    gFileDevice = 0;
}
