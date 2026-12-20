#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

void VSyncCallback(void (*cb)(void));
s32 gSpuXferHead;
s32 gSpuXferPrevCb;
s32 gSpuXferInited;
s32 gSpuXferPrevMode;
s32 gSpuXferBusy;
s32 gSpuXferTail;
s32 gSpuXferInCb;
s32 SpuSetTransferCallback(void (*cb)(void));
void* (* P32 gSndAllocCb)(s32 size); // external allocator of the sound system / зовнішній алокатор звукової системи
s32 (* P32 gSndFreeCb)(void* p);
s32 SpuStrm_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*));

// Empty transfer queue; remembers the previous callback and mode
// Порожня черга передач; запам'ятовує попередні зворотний виклик і режим
void Spu_InitTransfer(void) {
    gSpuXferPrevCb = SpuSetTransferCallback(Spu_TransferDone);
    gSpuXferPrevMode = SpuGetTransferMode();
    SpuSetTransferMode(0);
    gSpuXferTail = 0;
    gSpuXferHead = 0;
    gSpuXferBusy = 0;
    gSpuXferInCb = 0;
    gSpuXferInited = 1;
}

// Waits for the transfers and restores the callback and the mode
// Чекає на передачі й відновлює зворотний виклик і режим
void Spu_QuitTransfer(void) {
    if (gSpuXferInited) {
        Spu_WaitTransfer();
        SpuSetTransferMode(gSpuXferPrevMode);
        SpuSetTransferCallback((void (*)(void))(u32)gSpuXferPrevCb);
    }
    gSpuXferBusy = 0;
    gSpuXferInCb = 0;
    gSpuXferInited = 0;
}

// Marks the current request as done and waits (at most 0xFFFF attempts) for the end of the transfer
// Позначає поточний запит виконаним і чекає (не довше 0xFFFF спроб) кінця пересилання
void Spu_WaitTransfer(void) {
    s32 n;

    if (gSpuXferInited) {
        n = 0xFFFF;
        gSpuXferHead = gSpuXferTail;
        gSpuXfers[gSpuXferTail].cb = NULL;
        while (gSpuXferBusy != 0) {
            if (--n == -1) {
                break;
            }
        }
    }
}

// Puts a transfer into the queue of 8; if the queue was empty, starts it at once.
// crit != 0 — a call outside an interrupt, the queue is protected by a critical section
// Ставить пересилання в чергу на 8; якщо черга була порожня, одразу його запускає.
// crit != 0 — виклик поза перериванням, черга захищається критичною секцією
void Spu_QueueTransfer(SpuXfer* x, s32 crit) {
    if ((u32)x->size < 16) {
        return;
    }
    if (crit) {
        EnterCriticalSection();
    }
    gSpuXfers[gSpuXferHead].spuAddr = x->spuAddr;
    gSpuXfers[gSpuXferHead].size = x->size;
    gSpuXfers[gSpuXferHead].buf = x->buf;
    gSpuXfers[gSpuXferHead].cb = x->cb;
    gSpuXfers[gSpuXferHead].cbArg = x->cbArg;
    gSpuXfers[gSpuXferHead].dir = x->dir;
    if (gSpuXferHead == gSpuXferTail) {
        if (++gSpuXferHead >= 8) {
            gSpuXferHead = 0;
        }
        Spu_StartTransfer(x);
    } else {
        if (++gSpuXferHead >= 8) {
            gSpuXferHead = 0;
        }
    }
    if (crit) {
        ExitCriticalSection();
    }
}

// SPU transfer end callback: calls the request callback and starts the next one from the queue of 8
// Колбек кінця пересилання SPU: викликає колбек запиту й запускає наступний із черги на 8
void Spu_TransferDone(void) {
    SpuXfer x;

    if (gSpuXferInCb == 0 && gSpuXferTail != gSpuXferHead) {
        x = gSpuXfers[gSpuXferTail];
        gSpuXferInCb = 1;
        if (x.cb != NULL) {
            PCALL(void (*)(s32), x.cb)(x.cbArg);
        }
        if (++gSpuXferTail >= 8) {
            gSpuXferTail = 0;
        }
        if (gSpuXferHead != gSpuXferTail) {
            Spu_StartTransfer(&gSpuXfers[gSpuXferTail]);
        } else {
            gSpuXferBusy = 0;
        }
        gSpuXferInCb = 0;
    }
}

// Starts transfer x: dir 1 — to the SPU, otherwise from it
// Починає передачу x: dir 1 — у SPU, інакше з нього
void Spu_StartTransfer(SpuXfer* x) {
    gSpuXferBusy = 1;
    SpuSetTransferStartAddr(x->spuAddr);
    if (x->dir == 1) {
        SpuWrite(x->buf, x->size);
    } else {
        SpuRead(x->buf, x->size);
    }
}
