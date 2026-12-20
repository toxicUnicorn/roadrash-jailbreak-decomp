// PrimBuf_Alloc (primbuf, restored 2026-10-29 from an old draft): 8 mismatches.
// Remaining: block layout — in the original the loop exit «gPrimEnd = …; done = 1» comes right after the first if
// (before the loop check). Permuter (10 min) — only hacks
// PrimBuf_Alloc (primbuf, відновлено 2026-10-29 зі старої чернетки): 8 розбіжностей.
// Лишилася розкладка блоків: в оригіналі вихід із циклу «gPrimEnd = …; done = 1» стоїть одразу після першого if (перед
// перевіркою циклу). Permuter (10 хв) — лише хаки
// Frees frame buffers shown more than 60 VSyncs ago and moves to the next occupied one after cur (gOldestFrame); see the
// second loop of PrimBuf_NextFrame
// Звільняє буфери кадрів, показані понад 60 VSync тому, і переходить до наступного зайнятого після cur (gOldestFrame);
// див. другий цикл PrimBuf_NextFrame
static inline void Frame_Next(void) {
    s32 k = gOldestFrame;

    if ((u32)(gVSyncCount - gFrameShownAt[k]) > 60) {
        gSunPixels[k].unk0 = 0;
    }
    gOldestFrame = gPrimFrame + 1;
    if (gOldestFrame >= gDisp->unkF4) {
        gOldestFrame = 0;
    }
    while (gSunPixels[gOldestFrame].unk0 == 0 && gOldestFrame != gPrimFrame) {
        if (++gOldestFrame >= gDisp->unkF4) {
            gOldestFrame = 0;
        }
    }
}
// Primitive buffer overflowed: looks for room for size bytes after p (or from the start of the ring), waiting for old
// frames to be freed; if there is no room, resets everything (PrimBuf_Flush). Returns the new p
// Буфер примітивів переповнився: шукає місце для size байтів після p (або з початку кільця), чекаючи, поки звільняться
// старі кадри; якщо місця немає, скидає все (PrimBuf_Flush). Повертає новий p
void* PrimBuf_Alloc(void* p, s32 size) {
    s32 done = 0;
    u8* end;

    if (gPrimEnd == gPrimLast) {
    wrap:
        p = (void*)(gDisp->unkF0 & 0xFFFFFF);
        end = (u8*)p + size;
        if (end < gPrimFrameStart[gOldestFrame]) {
            gPrimEnd = gPrimFrameStart[gOldestFrame];
            return p;
        }
        while (gOldestFrame != gPrimFrame) {
            Frame_Next();
            if (end < gPrimFrameStart[gOldestFrame]) {
                gPrimEnd = gPrimFrameStart[gOldestFrame];
                done = 1;
                break;
            }
        }
    } else {
        end = (u8*)p + size;
        while (gOldestFrame != gPrimFrame) {
            Frame_Next();
            if (gPrimEnd != gPrimFrameStart[gOldestFrame]) {
                if ((u8*)p < gPrimFrameStart[gOldestFrame]) {
                    gPrimEnd = gPrimFrameStart[gOldestFrame];
                } else {
                    gPrimEnd = gPrimLast;
                    if (!(end < gPrimLast)) {
                        goto wrap;
                    }
                    done = 1;
                    break;
                }
            }
            if (end < gPrimEnd) {
                done = 1;
                break;
            }
        }
        if (done) {
            return p;
        }
        if (gPrimEnd != gPrimFrameStart[gOldestFrame]) {
            if ((u8*)p < gPrimFrameStart[gOldestFrame]) {
                gPrimEnd = gPrimFrameStart[gOldestFrame];
            } else {
                gPrimEnd = gPrimLast;
                if (!((u8*)p + size < gPrimLast)) {
                    goto wrap;
                }
                done = 1;
            }
        }
        if ((u8*)p + size < gPrimEnd) {
            done = 1;
        }
    }
    if (!done) {
        ((void (*)(void*))PrimBuf_Flush)(p);
    }
    return p;
}
