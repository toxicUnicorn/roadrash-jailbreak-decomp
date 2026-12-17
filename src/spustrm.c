#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

s32 SpuStrm_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*));
void* (* P32 gSpuStrmAllocCb)(s32 size);
s32 (* P32 gSpuStrmFreeCb)(void* p);
void (* P32 D_8005B4C4)(s32 ev); // stream event callback / колбек подій потоку

s32 D_8005B4B8;
s32 D_8005B4B0; // time of the previous interrupt / час попереднього переривання
s32 D_8005B4B4; // interval between interrupts / проміжок між перериваннями
s32 SpuStrm_AllocBufs(void);
void SpuStrm_Reset(void);
extern s32 gSpuXferPrevMode;
extern s32 gSpuXferPrevCb;
#ifndef PORT_64 // 64-bit port: declared in common.h / 64-бітний порт: оголошено в common.h
void bzero(void* p, s32 n);
#endif

// Initializes streaming playback from a tag list: 5/6 — memory allocation and freeing,
// 7 — event callback, 3 — buffer count (5), 1 — frequency (44100), 2 — buffer size (0x400), 4 — flag
// Ініціалізує потокове відтворення за списком тегів: 5/6 — виділення й звільнення пам'яті,
// 7 — колбек подій, 3 — кількість буферів (5), 1 — частота (44100), 2 — розмір буфера (0x400), 4 — прапорець
s32 SpuStrm_Init(s32 tag, ...) {
    s32 alloc;
    s32 free;
    s32 cb;
    s32 nbufs;
    s32 rate;
    s32 size;
    s32 fl;
    s32 r;
    u32 i;
#ifdef PC_PORT
    KeyVal tags[PORT_TAGS_MAX]; // see Port_TagsFromVa / див. Port_TagsFromVa
    va_list ap;

    va_start(ap, tag);
    Port_TagsFromVa(tags, tag, ap);
    va_end(ap);
#define TAGS tags
#else
#define TAGS ((KeyVal*)&tag)
#endif

    nbufs = 5;
    rate = 44100;
    size = 0x400;
    fl = 1;
    alloc = 0;
    free = 0;
    cb = 0;
    bzero(&gSpuStrm, sizeof(gSpuStrm));
    D_8005B4B8 = 0;
    gSpuStrmAllocCb = NULL;
    gSpuStrmFreeCb = NULL;
    gSpuXferPrevMode = 0;
    gSpuXferPrevCb = 0;
    SpuStrm_FindKey(TAGS, 5, &alloc, NULL);
    SpuStrm_FindKey(TAGS, 6, &free, NULL);
    SpuStrm_FindKey(TAGS, 7, &cb, NULL);
    SpuStrm_FindKey(TAGS, 3, &nbufs, NULL);
    SpuStrm_FindKey(TAGS, 1, &rate, NULL);
    SpuStrm_FindKey(TAGS, 2, &size, NULL);
    SpuStrm_FindKey(TAGS, 4, &fl, NULL);
#undef TAGS
    SpuStrm_SetAllocator((void* (*)(s32))(u32)alloc, (s32 (*)(void*))(u32)free);
    gSpuStrm.count = 2;
    gSpuStrm.unk64 = 0;
    gSpuStrm.unk65 = 0;
    gSpuStrm.unk5C = 350;
    D_8005B4C4 = (void (*)(s32))(u32)cb;
    gSpuStrm.bufSize = size;
    gSpuStrm.numBufs = nbufs;
    gSpuStrm.pitch = ((u32)rate << 12) / 44100;
    func_800210BC((u8)fl);
    r = SpuStrm_AllocBufs();
    SpuStrm_Reset();
    for (i = 0; i < gSpuStrm.count; i++) {
        gSpuStrm.ch[i].unkC = 0;
    }
    return r;
}

s32 SpuStrm_Quit(void) {
    SpuStrm_StopIfPlaying();
    SpuStrm_FreeBufs();
    SpuStrm_SetAllocator(NULL, NULL);
    return 0;
}

s32 func_80020DEC(void) {
    s32 r = 0;

    if (gSpuStrm.unk2) {
        SpuStrm_Start();
    } else {
        r = -1;
    }
    return r;
}

// Pause (mute != 0) or resume of the streamed sound: pause — voice pitch 0
// Пауза (mute != 0) або відновлення потокового звуку: пауза — висота голосів 0
void SpuStrm_Pause(s32 mute) {
    SfxParams attr;
    u32 i;

    if (gSpuStrm.unk59 != 0 && mute == 0) {
        return;
    }
    gSpuStrm.unk1 = mute;
    if (gSpuStrm.unk0 == 0) {
        return;
    }
    if (mute != 0) {
        attr.pitch = 0;
    } else {
        gSpuStrm.unk60 = gGameState->unkC + gSpuStrm.unk5C;
        attr.pitch = gSpuStrm.pitch;
    }
    for (i = 0; i < (u32)gSpuStrm.count; i++) {
        if (gSpuStrm.ch[i].handle != 0) {
            attr.vol = gSpuStrm.ch[i].vol;
            attr.pan = gSpuStrm.ch[i].pan;
            Sfx_SetVolPitch(gSpuStrm.ch[i].handle, &attr);
        }
    }
}

s32 SpuStrm_StopIfPlaying(void) {
    if (gSpuStrm.unk0) {
        SpuStrm_Stop();
    }
    return 0;
}

s32 SpuStrm_IsIdle(void) {
    return gSpuStrm.ch[0].unkC == 0 && gSpuStrm.ch[1].unkC == 0;
}

void SpuStrm_SetActive(s32 v, s32 unused, s32 i) {
    gSpuStrm.ch[i].unkC = v;
}

void func_80020F9C(void) {
    if (gSpuStrm.unk58 && gSpuStrm.ch[0].unkC && gSpuStrm.unk40) {
        gSpuStrm.unkC = 0;
        SpuStrm_NextBlock();
    }
}

// Copy of Snd_SetAllocator for the second module
// Копія Snd_SetAllocator для другого модуля
s32 SpuStrm_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*)) {
    s32 r = -1;

    if ((alloc == NULL && free == NULL) || (gSpuStrmAllocCb == NULL && gSpuStrmFreeCb == NULL)) {
        if (alloc != NULL && free != NULL) {
            r = 0;
        } else if (alloc == NULL && free == NULL) {
            r = 0;
        } else {
            goto end;
        }
        gSpuStrmAllocCb = alloc;
        gSpuStrmFreeCb = free;
    }
end:
    return r;
}

// Copy of KeyVal_Find for the second module
// Копія KeyVal_Find для другого модуля
s32 SpuStrm_FindKey(KeyVal* p, s32 key, s32* val, s32* idx) {
    u8 found = 0;
    s32 i = 0;

    if (p != NULL) {
        for (; p->key != 0; p++, i++) {
            if (p->key == key) {
                found = 1;
                if (val != NULL) {
                    *val = p->val;
                }
                if (idx != NULL) {
                    *idx = i;
                }
                break;
            }
        }
    }
    return found;
}

s32 func_800210BC(s32 a) {
    return 0;
}

s32 SpuMalloc(s32 size);

s32 SpuStrm_AllocBufs(void) {
    u32 i;
    s32 r = 0;
    s32 a;

    for (i = 0; i < gSpuStrm.count; i++) {
        a = SpuMalloc(gSpuStrm.bufSize * gSpuStrm.numBufs);
        if (a < 0) {
            goto fail;
        }
        gSpuStrm.ch[i].spuAddr = a;
    }
    return r;
fail:
    r = a;
    printf("Failed to Alloc SPU Bufs\n");
    return r;
}

s32 SpuStrm_FreeBufs(void) {
    s32 i;
    s32 r = 0;

    for (i = 0; i < gSpuStrm.count; i++) {
        SpuFree(gSpuStrm.ch[i].spuAddr);
        gSpuStrm.ch[i].spuAddr = 0;
    }
    return r;
}

s32 D_8005B4C8;
extern s32 D_800D6C00[7];

void SpuStrm_Reset(void) {
    u32 i;

    gSpuStrm.unk0 = 0;
    gSpuStrm.unk1 = 1;
    gSpuStrm.unk2 = 0;
    gSpuStrm.unk3 = 0;
    gSpuStrm.unk59 = 0;
    gSpuStrm.unkC = 0;
    gSpuStrm.unk44 = 0;
    gSpuStrm.unk48 = 0;
    gSpuStrm.unk4C = 1;
    gSpuStrm.unk54 = 0;
    gSpuStrm.unk58 = 1;
    gSpuStrm.unk40 = gSpuStrm.numBufs;
    gSpuStrm.unk50 = gSpuStrm.bufSize / gSpuStrm.unk1;
    for (i = 0; i < gSpuStrm.count; i++) {
        gSpuStrm.ch[i].handle = 0;
        gSpuStrm.ch[i].vol = D_800D6C00[5];
        if (i & 1) {
            gSpuStrm.ch[i].pan = 0x7F;
        } else {
            gSpuStrm.ch[i].pan = 0;
        }
    }
    D_8005B4C8 = 0;
}

void Adpcm_SetLoopFlags(u8* p, s32 mode) {
    s32 off;

    if (mode == 0) {
        p[1] |= 4;
    }
    if (mode == 1) {
        off = gSpuStrm.bufSize - 15;
        p[off] |= 1;
    }
}

extern s32 D_800D6C00[7];
void SpuStrm_BlockIrq(void);

// Starts streaming playback: enables the SPU interrupt and, if the music volume is not 0,
// starts the channel voices (pan 0 and 127)
// Запускає потокове відтворення: вмикає переривання SPU і, якщо гучність музики не 0,
// запускає голоси каналів (панорама 0 і 127)
void SpuStrm_Start(void) {
    SfxParams p;
    u32 h[2];
    u32 i;

    gSpuStrm.unk54 = 0;
    gSpuStrm.unk48 = gSpuStrm.unk50;
    SpuSetIRQCallback(SpuStrm_BlockIrq);
    SpuStrm_EnableIRQ();
    if (D_800D6C00[5] == 0) {
        return;
    }
    if (gSpuStrm.unk1) {
        p.pitch = 0;
    } else {
        p.pitch = gSpuStrm.pitch;
    }
    for (i = 0; i < gSpuStrm.count; i++) {
        p.vol = gSpuStrm.ch[i].vol = D_800D6C00[5];
        p.pan = gSpuStrm.ch[i].pan = i * 0x7F;
        h[i] = gSpuStrm.ch[i].handle = Snd_StartRawVoice(0, &p, gSpuStrm.ch[i].spuAddr);
    }
    Sfx_StopList(gSpuStrm.count, h);
    gSpuStrm.unk60 = gGameState->unkC + gSpuStrm.unk5C;
    gSpuStrm.unk0 = 1;
}


void SpuStrm_Stop(void) {
    u32 i;

    SpuStrm_DisableIRQ();
    SpuSetIRQCallback(NULL);
    gSpuStrm.unk0 = 0;
    gSpuStrm.unk2 = 0;
    for (i = 0; i < gSpuStrm.count; i++) {
        Snd_StopLoop(gSpuStrm.ch[i].handle, 0);
    }
}

#ifdef NON_MATCHING
// SpuStrm_NextBlock (spustrm, 2026-10-28, from Ghidra): 10 mismatching instructions out of 93 — the original keeps the
// gSpuStrm address in two registers (s1 for the first checks and numBufs/bufSize, a copy in s0 via move in the bnez
// delay slot for the rest); we have one. Tried pointer s in different places and direct accesses; permuter (6 min) gave
// only hacks with empty ifs
// 2026-12-13: tried s = &gSpuStrm after the first check, before it, i/s as separate lines after unk58 = 0 — 10
// SpuStrm_NextBlock (spustrm, 2026-10-28, з Ghidra): 10 розбіжних інструкцій з 93 — в оригіналі адреса gSpuStrm у двох
// регістрах (s1 для перших перевірок і numBufs/bufSize, копія s0 з move у слоті bnez для решти); у нас одна. Пробував
// покажчик s у різних місцях і прямі звертання; permuter (6 хв) дав лише хаки з порожніми if
// 2026-12-13: спробувано s = &gSpuStrm після першої перевірки, перед нею, i/s окремими рядками після unk58 = 0 — 10
void SpuStrm_XferDone(void);

// Next stream block: on the last buffer disables the IRQ and sets unk3; for channel 0 decrements counter unk40. Sets
// the ADPCM loop flags (1 — last block, 2 — intermediate, 0 — first) and transfers the channel buffer unkC to the SPU
// (on block unk48 with stream unk0 — without the first 0x40 bytes) with callback SpuStrm_XferDone
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, sizes and offsets of
// stores).
// Наступний блок потоку: на останньому буфері вимикає IRQ і ставить unk3; для каналу 0 зменшує лічильник unk40. Ставить
// прапорці циклу ADPCM (1 — останній блок, 2 — проміжний, 0 — перший) і пересилає буфер каналу unkC у SPU (на блоці
// unk48 з потоком unk0 — без перших 0x40 байтів) з колбеком SpuStrm_XferDone
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
void SpuStrm_NextBlock(void) {
    s32 i = gSpuStrm.unkC;
    Unk7548* s = &gSpuStrm;
    SpuXfer x;
    s32 mode;

    gSpuStrm.unk58 = 0;
    if (i == 0 && (gSpuStrm.ch[0].unkC == 0 || gSpuStrm.unk40 == 0)) {
        return;
    }
    if (s->unk40 == s->numBufs) {
        SpuStrm_DisableIRQ();
        s->unk3 = 1;
    }
    if (i == 0) {
        s->unk40--;
    }
    mode = 0;
    if (s->unk44 != 0) {
        mode = 2;
        if (s->unk44 == (gSpuStrm.numBufs - 1) * gSpuStrm.bufSize) {
            mode = 1;
        }
    }
    Adpcm_SetLoopFlags((u8*)(u32)gSpuStrm.ch[i].unkC, mode);
    x.spuAddr = gSpuStrm.ch[i].spuAddr + gSpuStrm.unk44;
    x.size = gSpuStrm.bufSize;
    x.buf = (u8*)(u32)gSpuStrm.ch[i].unkC;
    if (gSpuStrm.unk0 != 0 && gSpuStrm.unk48 == gSpuStrm.unk44) {
        x.spuAddr += 0x40;
        x.size -= 0x40;
        x.buf += 0x40;
    }
    x.cb = (void (*)(s32))SpuStrm_XferDone;
    x.cbArg = 0;
    x.dir = 1;
    Spu_QueueTransfer(&x, 0);
}
#else
INCLUDE_ASM("asm/nonmatchings/spustrm", SpuStrm_NextBlock);
#endif

void SpuStrm_EnableIRQ(void) {
    SpuSetIRQAddr(gSpuStrm.ch[0].spuAddr + gSpuStrm.unk48);
    SpuSetIRQ(1);
}

void SpuStrm_DisableIRQ(void) {
    SpuSetIRQ(0);
}

// SPU interrupt at the end of a buffer block: counts blocks, at the end of the buffer advances the fill
// (event 1 → callback 5), loads more data if needed and sets the interrupt for the next block
// Переривання SPU на кінці блоку буфера: рахує блоки, на кінці буфера просуває заповнення
// (подія 1 → колбек 5), за потреби довантажує дані й ставить переривання на наступний блок
void SpuStrm_BlockIrq(void) {
    s32 ev = 0;

    SpuStrm_DisableIRQ();
    D_8005B4B4 = gGameState->unkC - D_8005B4B0;
    D_8005B4B0 = gGameState->unkC;
    if (gSpuStrm.unk64) {
        return;
    }
    gSpuStrm.unk64 = 1;
    if (gSpuStrm.unk0) {
        gSpuStrm.unk54++;
        if (gSpuStrm.unk54 == gSpuStrm.unk4C) {
            if ((u32)gSpuStrm.unk40 < (u32)gSpuStrm.numBufs) {
                gSpuStrm.unk40++;
            }
            gSpuStrm.unk54 = 0;
            ev = 1;
        }
        if (gSpuStrm.unk58 && gSpuStrm.unk40) {
            if (gSpuStrm.ch[0].unkC == 0) {
                if (D_8005B4C4 != NULL) {
                    PCALL(void (*)(s32), D_8005B4C4)(3);
                }
                if (gSpuStrm.ch[0].unkC == 0) {
                    if ((u32)gSpuStrm.unk40 >= (u32)(gSpuStrm.numBufs - 1)) {
                        if (D_8005B4C4 != NULL) {
                            PCALL(void (*)(s32), D_8005B4C4)(4);
                        }
                    }
                    if (gSpuStrm.ch[0].unkC == 0) {
                        goto next;
                    }
                }
            }
            gSpuStrm.unkC = 0;
            SpuStrm_NextBlock();
        }
    next:
        gSpuStrm.unk48 += gSpuStrm.unk50;
        if (gSpuStrm.unk48 == gSpuStrm.numBufs * gSpuStrm.bufSize) {
            gSpuStrm.unk48 = 0;
        }
        SpuSetIRQAddr(gSpuStrm.ch[0].spuAddr + gSpuStrm.unk48);
        SpuSetIRQ(1);
        gSpuStrm.unk60 = gGameState->unkC + gSpuStrm.unk5C;
        if (ev && D_8005B4C4 != NULL) {
            PCALL(void (*)(s32), D_8005B4C4)(5);
        }
    }
    gSpuStrm.unk64 = 0;
}

// Transfer completion callback of Spu_QueueTransfer (x.cb) for one channel; when all channels are transferred, moves to
// the next buffer
// Колбек завершення передачі Spu_QueueTransfer (x.cb) для одного каналу; коли передано всі канали — переходить до
// наступного буфера
void SpuStrm_XferDone(void) {
    u32 i;

    gSpuStrm.unkC++;
    if ((u32)gSpuStrm.unkC >= (u32)gSpuStrm.count) {
        gSpuStrm.unkC = 0;
        for (i = 0; i < (u32)gSpuStrm.count; i++) {
            gSpuStrm.ch[i].unkC = 0;
        }
        if (D_8005B4C4 != NULL) {
            PCALL(void (*)(s32), D_8005B4C4)(3);
        }
        gSpuStrm.unk44 += gSpuStrm.bufSize;
        if (gSpuStrm.unk44 == gSpuStrm.numBufs * gSpuStrm.bufSize) {
            gSpuStrm.unk44 = 0;
        }
        gSpuStrm.unk58 = 1;
        if (gSpuStrm.unk3) {
            gSpuStrm.unk54 = 0;
            gSpuStrm.unk48 = gSpuStrm.unk44;
            SpuStrm_EnableIRQ();
            gSpuStrm.unk3 = 0;
        }
        if (gSpuStrm.ch[0].unkC == 0 || gSpuStrm.unk40 == 0) {
            return;
        }
    }
    SpuStrm_NextBlock();
}
