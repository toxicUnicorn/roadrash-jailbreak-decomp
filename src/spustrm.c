#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

s32 SpuStrm_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*));
void* (* P32 gSpuStrmAllocCb)(s32 size);
s32 (* P32 gSpuStrmFreeCb)(void* p);
void (* P32 gStreamEventCb)(s32 ev); // stream event callback / колбек подій потоку

s32 D_8005B4B8;
s32 gSpuIrqTime; // time of the previous interrupt / час попереднього переривання
s32 gSpuIrqInterval; // interval between interrupts / проміжок між перериваннями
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
    gSpuStrm.retryDelay = 350;
    gStreamEventCb = (void (*)(s32))(u32)cb;
    gSpuStrm.bufSize = size;
    gSpuStrm.numBufs = nbufs;
    gSpuStrm.pitch = ((u32)rate << 12) / 44100;
    SpuStrm_CheckArgs((u8)fl);
    r = SpuStrm_AllocBufs();
    SpuStrm_Reset();
    for (i = 0; i < gSpuStrm.count; i++) {
        gSpuStrm.ch[i].data = 0;
    }
    return r;
}

// Stops the stream and frees its buffers
// Зупиняє потік і звільняє його буфери
s32 SpuStrm_Quit(void) {
    SpuStrm_StopIfPlaying();
    SpuStrm_FreeBufs();
    SpuStrm_SetAllocator(NULL, NULL);
    return 0;
}

// Starts the stream if it is ready (unk2), otherwise returns -1
// Запускає потік, якщо він готовий (unk2), інакше повертає -1
s32 SpuStrm_StartIfReady(void) {
    s32 r = 0;

    if (gSpuStrm.ready) {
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
    gSpuStrm.mute = mute;
    if (gSpuStrm.playing == 0) {
        return;
    }
    if (mute != 0) {
        attr.pitch = 0;
    } else {
        gSpuStrm.retryTime = gGameState->time + gSpuStrm.retryDelay;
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

// Stops the stream, if it plays
// Зупиняє потік, якщо він грає
s32 SpuStrm_StopIfPlaying(void) {
    if (gSpuStrm.playing) {
        SpuStrm_Stop();
    }
    return 0;
}

// Whether neither channel has a block
// Чи обидва канали без блока
s32 SpuStrm_IsIdle(void) {
    return gSpuStrm.ch[0].data == 0 && gSpuStrm.ch[1].data == 0;
}

// Gives channel i the block at v
// Дає каналу i блок за адресою v
void SpuStrm_SetActive(s32 v, s32 unused, s32 i) {
    gSpuStrm.ch[i].data = v;
}

// Sends the next block to the SPU, if there is data and free space
// Надсилає наступний блок у SPU, якщо є дані й вільне місце
void SpuStrm_Kick(void) {
    if (gSpuStrm.canWrite && gSpuStrm.ch[0].data && gSpuStrm.freeBufs) {
        gSpuStrm.curCh = 0;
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

// Always 0 in the original
// В оригіналі завжди 0
s32 SpuStrm_CheckArgs(s32 a) {
    return 0;
}

s32 SpuMalloc(s32 size);

// Allocates the SPU buffers of the channels; negative — error
// Виділяє буфери каналів у SPU; від'ємне — помилка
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

// Frees the SPU buffers of the channels
// Звільняє буфери каналів у SPU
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
extern s32 gChanVol[7];

// Stopped stream with empty buffers; channels go to the left and right speakers
// Зупинений потік із порожніми буферами; канали йдуть у лівий і правий динаміки
void SpuStrm_Reset(void) {
    u32 i;

    gSpuStrm.playing = 0;
    gSpuStrm.mute = 1;
    gSpuStrm.ready = 0;
    gSpuStrm.unk3 = 0;
    gSpuStrm.unk59 = 0;
    gSpuStrm.curCh = 0;
    gSpuStrm.writePos = 0;
    gSpuStrm.irqPos = 0;
    gSpuStrm.irqsPerBlock = 1;
    gSpuStrm.irqCount = 0;
    gSpuStrm.canWrite = 1;
    gSpuStrm.freeBufs = gSpuStrm.numBufs;
    gSpuStrm.irqStep = gSpuStrm.bufSize / gSpuStrm.mute;
    for (i = 0; i < gSpuStrm.count; i++) {
        gSpuStrm.ch[i].handle = 0;
        gSpuStrm.ch[i].vol = gChanVol[5];
        if (i & 1) {
            gSpuStrm.ch[i].pan = 0x7F;
        } else {
            gSpuStrm.ch[i].pan = 0;
        }
    }
    D_8005B4C8 = 0;
}

// ADPCM block p: mode 0 — the loop starts here, 1 — it ends here
// Блок ADPCM p: mode 0 — тут початок циклу, 1 — тут його кінець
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

extern s32 gChanVol[7];
void SpuStrm_BlockIrq(void);

// Starts streaming playback: enables the SPU interrupt and, if the music volume is not 0,
// starts the channel voices (pan 0 and 127)
// Запускає потокове відтворення: вмикає переривання SPU і, якщо гучність музики не 0,
// запускає голоси каналів (панорама 0 і 127)
void SpuStrm_Start(void) {
    SfxParams p;
    u32 h[2];
    u32 i;

    gSpuStrm.irqCount = 0;
    gSpuStrm.irqPos = gSpuStrm.irqStep;
    SpuSetIRQCallback(SpuStrm_BlockIrq);
    SpuStrm_EnableIRQ();
    if (gChanVol[5] == 0) {
        return;
    }
    if (gSpuStrm.mute) {
        p.pitch = 0;
    } else {
        p.pitch = gSpuStrm.pitch;
    }
    for (i = 0; i < gSpuStrm.count; i++) {
        p.vol = gSpuStrm.ch[i].vol = gChanVol[5];
        p.pan = gSpuStrm.ch[i].pan = i * 0x7F;
        h[i] = gSpuStrm.ch[i].handle = Snd_StartRawVoice(0, &p, gSpuStrm.ch[i].spuAddr);
    }
    Sfx_StopList(gSpuStrm.count, h);
    gSpuStrm.retryTime = gGameState->time + gSpuStrm.retryDelay;
    gSpuStrm.playing = 1;
}


// Stops both channels and the stream's interrupt
// Зупиняє обидва канали й переривання потоку
void SpuStrm_Stop(void) {
    u32 i;

    SpuStrm_DisableIRQ();
    SpuSetIRQCallback(NULL);
    gSpuStrm.playing = 0;
    gSpuStrm.ready = 0;
    for (i = 0; i < gSpuStrm.count; i++) {
        Snd_StopLoop(gSpuStrm.ch[i].handle, 0);
    }
}

void SpuStrm_XferDone(void);

// Next stream block: on the last buffer disables the IRQ and sets unk3; for channel 0 decrements counter unk40. Sets
// the ADPCM loop flags (1 — last block, 2 — intermediate, 0 — first) and transfers the channel buffer unkC to the SPU
// (on block unk48 with stream unk0 — without the first 0x40 bytes) with callback SpuStrm_XferDone
// Наступний блок потоку: на останньому буфері вимикає IRQ і ставить unk3; для каналу 0 зменшує лічильник unk40. Ставить
// прапорці циклу ADPCM (1 — останній блок, 2 — проміжний, 0 — перший) і пересилає буфер каналу unkC у SPU (на блоці
// unk48 з потоком unk0 — без перших 0x40 байтів) з колбеком SpuStrm_XferDone
void SpuStrm_NextBlock(void) {
    SpuStrmState* s;
    SpuXfer x;
    s32 i;
    s32 mode;

    i = gSpuStrm.curCh;
    gSpuStrm.canWrite = 0;
    if (i == 0 && (gSpuStrm.ch[0].data == 0 || gSpuStrm.freeBufs == 0)) {
        return;
    }
    s = &gSpuStrm;
    // mode is overwritten below, but the original has the check
    // Нижче mode перезаписано, але перевірка в оригіналі є
    if (i == 0) {
        mode = 0;
    }
    if (gSpuStrm.freeBufs == gSpuStrm.numBufs) {
        SpuStrm_DisableIRQ();
        gSpuStrm.unk3 = 1;
    }
    if (i == 0) {
        gSpuStrm.freeBufs--;
    }
    if (s->writePos == 0) {
        mode = 0;
    } else if (s->writePos == (gSpuStrm.numBufs - 1) * gSpuStrm.bufSize) {
        mode = 1;
    } else {
        mode = 2;
    }
    Adpcm_SetLoopFlags((u8*)(u32)gSpuStrm.ch[i].data, mode);
    x.spuAddr = gSpuStrm.ch[i].spuAddr + gSpuStrm.writePos;
    x.size = gSpuStrm.bufSize;
    x.buf = (u8*)(u32)gSpuStrm.ch[i].data;
    if (gSpuStrm.playing != 0 && gSpuStrm.irqPos == gSpuStrm.writePos) {
        x.spuAddr += 0x40;
        x.size -= 0x40;
        x.buf += 0x40;
    }
    x.cb = (void (*)(s32))SpuStrm_XferDone;
    x.cbArg = 0;
    x.dir = 1;
    Spu_QueueTransfer(&x, 0);
}

// SPU interrupt at the current buffer position
// Переривання SPU на поточній позиції буфера
void SpuStrm_EnableIRQ(void) {
    SpuSetIRQAddr(gSpuStrm.ch[0].spuAddr + gSpuStrm.irqPos);
    SpuSetIRQ(1);
}

// Turns the SPU interrupt off
// Вимикає переривання SPU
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
    gSpuIrqInterval = gGameState->time - gSpuIrqTime;
    gSpuIrqTime = gGameState->time;
    if (gSpuStrm.unk64) {
        return;
    }
    gSpuStrm.unk64 = 1;
    if (gSpuStrm.playing) {
        gSpuStrm.irqCount++;
        if (gSpuStrm.irqCount == gSpuStrm.irqsPerBlock) {
            if ((u32)gSpuStrm.freeBufs < (u32)gSpuStrm.numBufs) {
                gSpuStrm.freeBufs++;
            }
            gSpuStrm.irqCount = 0;
            ev = 1;
        }
        if (gSpuStrm.canWrite && gSpuStrm.freeBufs) {
            if (gSpuStrm.ch[0].data == 0) {
                if (gStreamEventCb != NULL) {
                    PCALL(void (*)(s32), gStreamEventCb)(3);
                }
                if (gSpuStrm.ch[0].data == 0) {
                    if ((u32)gSpuStrm.freeBufs >= (u32)(gSpuStrm.numBufs - 1)) {
                        if (gStreamEventCb != NULL) {
                            PCALL(void (*)(s32), gStreamEventCb)(4);
                        }
                    }
                    if (gSpuStrm.ch[0].data == 0) {
                        goto next;
                    }
                }
            }
            gSpuStrm.curCh = 0;
            SpuStrm_NextBlock();
        }
    next:
        gSpuStrm.irqPos += gSpuStrm.irqStep;
        if (gSpuStrm.irqPos == gSpuStrm.numBufs * gSpuStrm.bufSize) {
            gSpuStrm.irqPos = 0;
        }
        SpuSetIRQAddr(gSpuStrm.ch[0].spuAddr + gSpuStrm.irqPos);
        SpuSetIRQ(1);
        gSpuStrm.retryTime = gGameState->time + gSpuStrm.retryDelay;
        if (ev && gStreamEventCb != NULL) {
            PCALL(void (*)(s32), gStreamEventCb)(5);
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

    gSpuStrm.curCh++;
    if ((u32)gSpuStrm.curCh >= (u32)gSpuStrm.count) {
        gSpuStrm.curCh = 0;
        for (i = 0; i < (u32)gSpuStrm.count; i++) {
            gSpuStrm.ch[i].data = 0;
        }
        if (gStreamEventCb != NULL) {
            PCALL(void (*)(s32), gStreamEventCb)(3);
        }
        gSpuStrm.writePos += gSpuStrm.bufSize;
        if (gSpuStrm.writePos == gSpuStrm.numBufs * gSpuStrm.bufSize) {
            gSpuStrm.writePos = 0;
        }
        gSpuStrm.canWrite = 1;
        if (gSpuStrm.unk3) {
            gSpuStrm.irqCount = 0;
            gSpuStrm.irqPos = gSpuStrm.writePos;
            SpuStrm_EnableIRQ();
            gSpuStrm.unk3 = 0;
        }
        if (gSpuStrm.ch[0].data == 0 || gSpuStrm.freeBufs == 0) {
            return;
        }
    }
    SpuStrm_NextBlock();
}
