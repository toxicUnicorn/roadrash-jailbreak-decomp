// PrimBuf_Alloc (primbuf, restored 2026-10-29 from an old draft): 8 mismatches.
// Remaining: block layout — in the original the loop exit «gPrimEnd = …; done = 1» comes right after the first if
// (before the loop check). Permuter (10 min) — only hacks
// PrimBuf_Alloc (primbuf, відновлено 2026-10-29 зі старої чернетки): 8 розбіжностей.
// Лишилася розкладка блоків: в оригіналі вихід із циклу «gPrimEnd = …; done = 1» стоїть одразу після першого if (перед
// перевіркою циклу). Permuter (10 хв) — лише хаки
// Frees frame buffers shown more than 60 VSyncs ago and moves to the next occupied one after cur (D_8005AE04); see the
// second loop of PrimBuf_NextFrame
// Звільняє буфери кадрів, показані понад 60 VSync тому, і переходить до наступного зайнятого після cur (D_8005AE04);
// див. другий цикл PrimBuf_NextFrame
static inline void Frame_Next(void) {
    s32 k = D_8005AE04;

    if ((u32)(D_8005B46C - D_800D75C0[k]) > 60) {
        D_800D75D0[k].unk0 = 0;
    }
    D_8005AE04 = D_8005AE00 + 1;
    if (D_8005AE04 >= gDisp->unkF4) {
        D_8005AE04 = 0;
    }
    while (D_800D75D0[D_8005AE04].unk0 == 0 && D_8005AE04 != D_8005AE00) {
        if (++D_8005AE04 >= gDisp->unkF4) {
            D_8005AE04 = 0;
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
        if (end < gPrimFrameStart[D_8005AE04]) {
            gPrimEnd = gPrimFrameStart[D_8005AE04];
            return p;
        }
        while (D_8005AE04 != D_8005AE00) {
            Frame_Next();
            if (end < gPrimFrameStart[D_8005AE04]) {
                gPrimEnd = gPrimFrameStart[D_8005AE04];
                done = 1;
                break;
            }
        }
    } else {
        end = (u8*)p + size;
        while (D_8005AE04 != D_8005AE00) {
            Frame_Next();
            if (gPrimEnd != gPrimFrameStart[D_8005AE04]) {
                if ((u8*)p < gPrimFrameStart[D_8005AE04]) {
                    gPrimEnd = gPrimFrameStart[D_8005AE04];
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
        if (gPrimEnd != gPrimFrameStart[D_8005AE04]) {
            if ((u8*)p < gPrimFrameStart[D_8005AE04]) {
                gPrimEnd = gPrimFrameStart[D_8005AE04];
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
