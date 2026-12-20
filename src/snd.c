#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

void* (* P32 gSndAllocCb)(s32 size); // external allocator of the sound system / зовнішній алокатор звукової системи
s32 (* P32 gSndFreeCb)(void* p);
volatile s32 gSndUploadDone;
s32 SpuStrm_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*));

// Allocates a zeroed block through the external allocator or Mem_Alloc
// Виділяє обнулений блок через зовнішній алокатор або Mem_Alloc
void* Snd_Alloc(s32 size) {
    u8* p;
    u8* q;
    s32 n;

    if (gSndAllocCb != NULL) {
        p = PCALL(void* (*)(s32), gSndAllocCb)(size);
    } else {
        p = Mem_Alloc(size, 0);
    }
    if (p != NULL) {
        q = p;
        n = size;
        while (n--) {
            *q++ = 0;
        }
    }
    return p;
}

// Frees p with the user's function or Mem_Free
// Звільняє p функцією користувача або Mem_Free
s32 Snd_Free(void* p) {
    s32 r = 0;

    if (gSndFreeCb != NULL) {
        r = PCALL(s32 (*)(void*), gSndFreeCb)(p);
    } else {
        Mem_Free(p);
    }
    return r;
}

// Sets a pair of external alloc/free (both or neither); an already set pair cannot be replaced
// goto, not return: with early returns GCC lays out a different branch order
// Ставить пару зовнішніх alloc/free (обидві або жодної); замінити вже задану пару не можна
// goto, а не return: з ранніми return GCC розставляє гілки в іншому порядку
s32 Snd_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*)) {
    s32 r = -1;

    if ((alloc == NULL && free == NULL) || (gSndAllocCb == NULL && gSndFreeCb == NULL)) {
        if (alloc != NULL && free != NULL) {
            r = 0;
        } else if (alloc == NULL && free == NULL) {
            r = 0;
        } else {
            goto end;
        }
        gSndAllocCb = alloc;
        gSndFreeCb = free;
    }
end:
    return r;
}

// Empty state of the sound module
// Порожній стан звукового модуля
void Snd_ResetState(void) {
    s32 i;

    gSnd.numSamples = 0;
    gSnd.samples = NULL;
    gSnd.numSlots = 0;
    gSnd.chans = NULL;
    gSnd.allocated = 0;
    gSnd.flags = 0;
    gSnd.keyOffMask = 0;
    for (i = 2; i >= 0; i--) {
        gSnd.rawVoices[i].unk0 = 0;
    }
    gSnd.masterVol = 0x7F;
    gSnd.mono = 0;
    Snd_ResetVoiceTables();
}

// Allocates the sample and channel tables; sizes come from tags 4 (samples, default 1) and 5 (channels, default 24).
// -1 — out of memory (then frees everything)
// Виділяє таблиці семплів і каналів; розміри беруть із тегів 4 (семпли, типово 1) і 5 (канали, типово 24).
// -1 — не вистачило пам'яті (тоді все звільняє)
s32 Snd_AllocTables(KeyVal* tags) {
    s32 r = 0;
    s32 nSamples = 1;
    s32 nChans;
    s32 v;
    s32 i;

    if (KeyVal_Find(tags, 4, &v, NULL)) {
        nSamples = v;
        gSnd.numSamples = v;
    }
    nChans = 24;
    if (KeyVal_Find(tags, 5, &v, NULL)) {
        nChans = v;
    }
    if ((gSnd.samples = Snd_Alloc(nSamples * sizeof(SndSample* P32))) == NULL
        || (gSnd.chans = Snd_Alloc(nChans * sizeof(SndChan))) == NULL) {
        r = -1;
    } else {
        for (i = 0; i < nChans; i++) {
            gSnd.chans[i].voice = i;
        }
        gSnd.numSlots = nChans;
    }
    if (r != 0) {
        Snd_FreeAll();
    }
    return r;
}

// Frees the samples and the channel table
// Звільняє семпли й таблицю каналів
void Snd_FreeAll(void) {
    if (gSnd.samples != NULL) {
        Snd_FreeSamples();
        Snd_Free(gSnd.samples);
        gSnd.samples = NULL;
        gSnd.numSamples = 0;
    }
    if (gSnd.chans != NULL) {
        Snd_Free(gSnd.chans);
        gSnd.chans = NULL;
        gSnd.numSlots = 0;
    }
}

// Searches the pair list for key; 1 — found (val and idx are filled if not NULL)
// Шукає key у списку пар; 1 — знайдено (val і idx заповнено, якщо не NULL)
s32 KeyVal_Find(KeyVal* p, s32 key, s32* val, s32* idx) {
    s32 found = 0;
    s32 i;

    if (p != NULL) {
        for (i = 0; p->key != 0; p++, i++) {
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

// Releases all samples
// Звільняє всі семпли
void Snd_FreeSamples(void) {
    s32 i;

    for (i = 0; i < gSnd.numSamples; i++) {
        Snd_ReleaseSample(i);
    }
}

// Group i of bank b, or NULL
// Група i банку b або NULL
SndBankGroup* SndBank_GetGroup(SndBank* b, s32 i) {
    s32 ok = i < b->count;
    SndBankGroup* g;
    s32 off;

    if (!ok || i < 0) {
        return NULL;
    }
    off = *(b->offs + i);
    g = off ? (SndBankGroup*)((u8*)b + off) : NULL;
    if (!ok) {
        g = NULL;
    }
    return g;
}

// Empty in the original
// В оригіналі порожня
void Snd_Stub(void) {
}

// Full master volume; CD and external input are silent
// Повна загальна гучність; CD і зовнішній вхід вимкнено
void Snd_InitCommonAttr(void) {
    SpuCommonAttr attr;

    attr.mask = 0x3FC3;
    attr.mvol.left = 0x3FFF;
    attr.mvol.right = 0x3FFF;
    attr.mvolmode.left = 0;
    attr.mvolmode.right = 0;
    attr.mvolx.left = 0;
    attr.mvolx.right = 0;
    attr.cd.volume.left = 0;
    attr.cd.volume.right = 0;
    attr.cd.reverb = 0;
    attr.cd.mix = 0;
    attr.ext.volume.left = 0;
    attr.ext.volume.right = 0;
    attr.ext.reverb = 0;
    attr.ext.mix = 0;
    SpuSetCommonAttr(&attr);
}

// The bank has reached the SPU
// Банк уже в SPU
void Snd_UploadDoneCb(void) {
    gSndUploadDone = 1;
}

// Allocates SPU memory for the bank's samples and queues them for transfer.
// Without cb waits for completion (with a limit); returns the SPU address, 0 — timeout, -1 — no memory
// Виділяє пам'ять SPU під семпли банку й ставить їх у чергу пересилання.
// Без cb чекає завершення (з обмеженням); повертає адресу в SPU, 0 — тайм-аут, -1 — нема пам'яті
s32 Snd_UploadBank(SndBank* b, s32 buf, void* cb, s32 cbArg, s32 crit) {
    s32 r = 0;
    s32 n = 0xFFFFF;
    s32 size = b->size;
    s32 addr;
    SpuXfer x;

    addr = SpuMalloc(size);
    if (addr < 0) {
        r = -1;
        goto end;
    }
    x.spuAddr = addr;
    x.size = size;
    x.buf = (u8*)(u32)buf;
    x.dir = 1;
    if (cb != NULL) {
        x.cb = cb;
        x.cbArg = cbArg;
    } else if (crit == 0) {
        x.cb = NULL;
        gSndUploadDone = 1;
    } else {
        x.cb = (void (*)(s32))Snd_UploadDoneCb;
        gSndUploadDone = 0;
    }
    Spu_QueueTransfer(&x, crit);
    if (cb == NULL) {
        while (!gSndUploadDone) {
            if (n-- <= 0) {
                goto end;
            }
        }
    }
    r = addr;
end:
    return r;
}

// Frees the SPU memory of sample i
// Звільняє пам'ять SPU семпла i
void Snd_FreeSample(s32 i) {
    SndSample* smp = gSnd.samples[i];

    if (smp != NULL) {
        SpuFree(smp->spuAddr);
        smp->spuAddr = -1;
    }
}

// Shifts the SPU addresses of all bank entries by delta
// Зсуває SPU-адреси всіх записів банку на delta
void SndBank_Relocate(SndBank* b, s32 delta) {
    s32 i;
    s32 j;
    SndBank* bank = b;
    s32* offs = bank->offs;
    SndBankGroup* g;
    SndBankEntry* e;

    for (i = 0; i < bank->count; i++) {
        if (offs[i] != 0) {
            g = (SndBankGroup*)((u8*)b + offs[i]);
            for (j = 0, e = g->ent; j < g->count; j++, e++) {
                e->spuAddr += delta;
            }
        }
    }
}

// Channels m will be keyed on by Snd_FlushKeys
// Канали m увімкне Snd_FlushKeys
void Snd_SetFlags(s32 m) {
    gSnd.flags |= m;
}

// Voices m will be keyed off by Snd_FlushKeys
// Голоси m вимкне Snd_FlushKeys
void Snd_QueueKeyOff(s32 m) {
    gSnd.keyOffMask |= m;
}

// The same for Snd_StopAll (a separate copy)
// Те саме для Snd_StopAll (окрема копія)
void Snd_QueueKeyOffAll(s32 m) {
    gSnd.keyOffMask |= m;
}

// Sets the voice of channel c: sample, envelope, pitch and volume
// Налаштовує голос каналу c: семпл, обвідна, висота й гучність
void Snd_VoiceStart(SndChan* c, s32 pitch, s32 volL, s32 volR) {
    SpuVoiceAttr a;
    SndSample* smp = c->sample;

    a.voice = 1 << c->voice;
    a.mask = 0x60093;
    a.volume.left = volL;
    a.volume.right = volR;
    a.pitch = pitch;
    a.addr = smp->spuAddr;
    a.adsr1 = smp->adsr1;
    a.adsr2 = smp->adsr2;
    SpuNSetVoiceAttr(c->voice, &a);
}

// Starts the SPU and its memory manager
// Запускає SPU та його розподіл пам'яті
void Snd_SpuInit(void) {
    SsUtReverbOff();
    SpuStart();
    SpuInitMalloc(12, gSpuMallocTbl);
    Snd_InitCommonAttr();
}

s32 Snd_AllocTables(KeyVal* tags);

// Initializes sound from a tag list: 2 — memory allocation function, 3 — freeing
// Ініціалізує звук за списком тегів: 2 — функція виділення пам'яті, 3 — звільнення
s32 Snd_Init(s32 tag, ...) {
    s32 v = 0;
    void* (*alloc)(s32) = NULL;
    s32 (*free)(void*) = NULL;
    s32 r;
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

    Snd_ResetState();
    if (KeyVal_Find(TAGS, 2, &v, NULL)) {
        alloc = (void* (*)(s32))(u32)v;
    }
    if (KeyVal_Find(TAGS, 3, &v, NULL)) {
        free = (s32 (*)(void*))(u32)v;
    }
    Snd_SetAllocator(alloc, free);
    r = Snd_AllocTables(TAGS);
#undef TAGS
    if (r != 0) {
        Snd_Shutdown();
    }
    return r;
}

// Stops the sounds, the SPU and frees everything
// Зупиняє звуки й SPU та звільняє все
void Snd_Shutdown(void) {
    Snd_StopAll();
    SpuQuit();
    Snd_FreeAll();
    Snd_SetAllocator(NULL, NULL);
}

s32 Snd_UploadBank(SndBank* b, s32 buf, void* cb, s32 cbArg, s32 crit);

// Loads a bank into slot slot (< 0 — the first free one); returns the slot,
// -1 — no free slots, -2 — slot occupied, -3 — failed to load into the SPU
// Завантажує банк у слот slot (< 0 — перший вільний); повертає слот,
// -1 — немає вільних, -2 — слот зайнятий, -3 — не вдалося завантажити в SPU
s32 Snd_LoadBank(SndBank* b, s32 a1, s32 slot, void* cb, s32 flags, s32 arg) {
    s32 i = 0;
    SndSample* P32* p = gSnd.samples;
    s32 addr;
    s32 r;

    if (slot < 0) {
        while (*p++ != NULL) {
            if (++i > gSnd.numSamples) {
                r = -1;
                goto end;
            }
        }
    } else {
        i = slot;
    }
    if (gSnd.samples[i] != NULL) {
        r = -2;
    } else {
        addr = Snd_UploadBank(b, a1, cb, flags, arg);
        if (addr <= 0) {
            r = -3;
        } else {
            b->spuAddr = addr;
            SndBank_Relocate(b, addr);
            gSnd.samples[i] = (SndSample*)b;
            r = i;
        }
    }
end:
    return r;
}

// Frees sample i and its table cell
// Звільняє семпл i та його комірку в таблиці
void Snd_ReleaseSample(s32 i) {
    // The original checks i <= numSamples, not i < numSamples
    // Оригінал перевіряє i <= numSamples, а не i < numSamples
    if (i <= gSnd.numSamples && i >= 0 && gSnd.samples != NULL) {
        Snd_FreeSample(i);
        gSnd.samples[i] = NULL;
    }
}

// Performs deferred voice actions: turns off the voices from unk18, starts the voices from flags
// and turns them on with one SpuSetKey call
// Виконує відкладені дії з голосами: вимикає голоси з unk18, запускає голоси з flags
// і вмикає їх одним викликом SpuSetKey
void Snd_FlushKeys(void) {
    s32 n;
    SndChan* c;

    if (gSnd.allocated != 0) {
        return;
    }
    gSnd.allocated = 1;
    if (gSnd.keyOffMask != 0) {
        SpuSetKey(0, gSnd.keyOffMask);
        gSnd.keyOffMask = 0;
    }
    if (gSnd.flags != 0) {
        c = gSnd.chans;
        n = gSnd.numSlots;
        while (--n != -1) {
            if ((1 << c->voice) & gSnd.flags) {
                Snd_VoiceStart(c, c->pitch, c->volL, c->volR);
            }
            c->unk10 = 2;
            c++;
        }
        if (gSnd.flags != 0) {
            SpuSetKey(1, gSnd.flags);
        }
    }
    gSnd.flags = 0;
    gSnd.allocated = 0;
}

// Master volume, limited to 0..0x7F
// Загальна гучність, обмежена до 0..0x7F
void Snd_SetMasterVol(s32 v) {
    SndState* st = &gSnd;

    if (v >= 0) {
        if (v < 0x80) {
            st->masterVol = v;
        } else {
            st->masterVol = 0x7F;
        }
    } else {
        st->masterVol = 0;
    }
}

// Mono or stereo
// Моно чи стерео
void Snd_SetMono(s32 v) {
    gSnd.mono = v;
}

// Turns reverb (mode 3) on for all voices, or off
// Вмикає реверберацію (режим 3) для всіх голосів або вимикає її
void Snd_SetReverb(s32 on) {
    SpuReverbAttr r;

    if (on) {
        SpuReserveReverbWorkArea(1);
        SpuSetReverb(1);
        r.mask = 1;
        r.mode = 3;
        SpuSetReverbModeParam(&r);
        SpuSetReverbVoice(1, 0xFFFFFF);
    } else {
        SpuReserveReverbWorkArea(0);
        SpuSetReverb(0);
    }
}

// Reverb depth, left and right
// Глибина реверберації, ліворуч і праворуч
void Snd_SetReverbDepth(s32 l, s32 r) {
    SpuReverbAttr a;

    a.mask = 0;
    a.depth.left = l;
    a.depth.right = r;
    SpuSetReverbDepth(&a);
}

// Silences all 24 voices
// Вимикає звук усіх 24 голосів
void Snd_ResetVoices(void) {
    SpuVoiceAttr a;

    a.voice = 0xFFFFFF;
    a.mask = 0x93;
    a.addr = 0x4096;
    a.pitch = 0;
    a.volume.left = 0;
    a.volume.right = 0;
    SpuSetVoiceAttr(&a);
    SpuSetKey(1, a.voice);
}

// Stops all sounds at once
// Одразу зупиняє всі звуки
void Snd_StopAll(void) {
    s32 n = gSnd.numSlots;
    SndChan* c = gSnd.chans;
    u32 mask = 0;

    for (; n != 0; c++, n--) {
        if (c->handle != 0) {
            mask |= 1 << c->voice;
            Snd_ReleaseVoice(c);
        }
    }
    Snd_QueueKeyOffAll(mask);
    Snd_FlushKeys();
}

SndChan* Snd_AllocVoice(s32 own);

// Plays sound j of group grp of bank i on a free voice (own — reserve the voice) with volume and pan p; returns the
// channel handle or 0.
// The pan formula is SND_PAN_LR (its form is required for the match).
// Запускає звук j групи grp банку i на вільному голосі (own — закріпити голос) з гучністю й панорамою p; повертає
// дескриптор каналу або 0.
// Формула панорами — SND_PAN_LR (її форма потрібна для збігу).
s32 Sfx_Play(s32 i, s32 grp, s32 j, s32 own, SfxParams* p) {
    u32 h = 0;
    s32 rev = 0;
    SndBankGroup* g;
    SndSample* smp;
    SndChan* c;
    s32 pan;
    s32 raw;
    s32 v;
    s32 d;
    s32 t;
    s32 l;
    s32 r;

    if (i <= gSnd.numSamples && i >= 0 && gSnd.samples[i] != NULL) {
        g = SndBank_GetGroup((SndBank*)gSnd.samples[i], grp);
        if (g != NULL) {
            if (j != 0) {
                rev = 1;
                j = 0;
            }
            smp = (SndSample*)((u8*)g + 4) + j;
            if (((u32)smp & 3) == 0) {
                if (gSnd.mono == 0) {
                    SND_PAN_LR(p->pan, p->vol * smp->vol, v, l, r, raw, pan, d, t);
                } else {
                    r = l = p->vol * smp->vol;
                }
                c = Snd_AllocVoice(own);
                if (c != NULL) {
                    c->sample = smp;
                    if (p->pitch == -1) {
                        c->pitch = smp->pitch;
                    } else {
                        c->pitch = p->pitch;
                    }
                    c->volL = l;
                    c->volR = r;
                    if (rev) {
                        SpuSetReverbVoice(0, 1 << c->voice);
                    }
                    h = (c->voice << 27) + SND_SERIAL(c->handle);
                    Snd_SetFlags(1 << c->voice);
                }
            }
        }
    }
    return h;
}

// Starts a voice with raw sample data at SPU address addr (volume and pan from p, reverb on; rev picks the ADSR
// preset); the sample description takes one of the 3 gSnd.rawVoices entries. Returns the sound handle or 0
// Запускає голос із сирими даними семпла за адресою SPU addr (гучність і панорама з p, реверберацію ввімкнено; rev
// вибирає набір ADSR); опис семпла займає один із 3 записів gSnd.rawVoices. Повертає дескриптор звуку або 0
u32 Snd_StartRawVoice(s32 rev, SfxParams* p, s32 addr) {
    u32 h = 0;
    s32 pan;
    s32 raw;
    s32 v;
    s32 d;
    s32 t;
    s32 l;
    s32 r;
    SndChan* c;
    s32 i;

    if (gSnd.mono == 0) {
        SND_PAN_LR(p->pan, p->vol << 7, v, l, r, raw, pan, d, t);
    } else {
        v = p->vol << 7;
        l = v;
        r = v;
    }
    c = Snd_AllocVoice(1);
    if (c != NULL) {
        h = (c->voice << 27) + SND_SERIAL(c->handle);
        c->sample = NULL;
        for (i = 0; i < 3; i++) {
            if (gSnd.rawVoices[i].unk0 == 0) {
                gSnd.rawVoices[i].unk0 = 1;
                gSnd.rawVoices[i].handle = h;
                gSnd.rawVoices[i].s.spuAddr = addr;
                gSnd.rawVoices[i].s.vol = 0x7F;
                gSnd.rawVoices[i].s.pad1 = 0x7F;
                if (rev) {
                    gSnd.rawVoices[i].s.adsr1 = 0xB9FF;
                    gSnd.rawVoices[i].s.adsr2 = 0x5FCE;
                } else {
                    gSnd.rawVoices[i].s.adsr1 = 0x98FF;
                    gSnd.rawVoices[i].s.adsr2 = 0x5FCE;
                }
                c->sample = &gSnd.rawVoices[i].s;
                break;
            }
        }
        if (c->sample == NULL) {
            Snd_ReleaseVoice(c);
            h = 0;
        } else {
            c->pitch = p->pitch;
            c->volL = l;
            c->volR = r;
            SpuSetReverbVoice(0, 1 << c->voice);
        }
    }
    return h;
}

// Queues the n sounds of list h for Snd_FlushKeys (Snd_SetFlags)
// Ставить n звуків списку h у чергу для Snd_FlushKeys (Snd_SetFlags)
void Sfx_StopList(s32 n, u32* h) {
    s32 i;
    u32 mask = 0;
    SndChan* c;

    for (i = 0; i < n; i++, h++) {
        c = &gSnd.chans[SND_CHAN(*h)];
        if (SND_SERIAL(c->handle) == SND_SERIAL(*h)) {
            mask |= 1 << SND_CHAN(*h);
        }
    }
    Snd_SetFlags(mask);
}

// Stops looping sound h; fade — first set a fast fade-out
// Зупиняє тривалий звук h; fade — спершу задати швидке згасання
void Snd_StopLoop(u32 h, s32 fade) {
    s32 i = 0;
    u32 ch = SND_CHAN(h);
    s32 one = 1;
    u32 bit = one << ch;
    SpuVoiceAttr a;

    for (; i < 3; i++) {
        if (gSnd.rawVoices[i].handle == h) {
            if (fade) {
                a.mask = 0x40000;
                a.voice = bit;
                a.adsr2 = 0x1FC0;
                SpuNSetVoiceAttr(SND_CHAN(gSnd.rawVoices[i].handle), &a);
            }
            Sfx_Stop(h);
            SpuSetReverbVoice(1, one << SND_CHAN(gSnd.rawVoices[i].handle));
            gSnd.rawVoices[i].unk0 = 0;
            gSnd.rawVoices[i].handle = 0;
        }
    }
}

// Updates the volume (pan p->pan) and pitch of the channel by handle h if the channel is still playing this sound (the
// same formula as in RaceSfx_SetVolPitch and Sfx_Play: after clamping pan holds d >> 6)
// Оновлює гучність (панорама p->pan) і висоту каналу за дескриптором h, якщо канал ще грає цей звук (та сама формула,
// що в RaceSfx_SetVolPitch і Sfx_Play: pan після обмеження тримає d >> 6)
void Sfx_SetVolPitch(u32 h, SfxParams* p) {
    SndChan* c = &gSnd.chans[SND_CHAN(h)];
    SpuVoiceAttr a;
    s32 pan;
    s32 raw;
    s32 v;
    s32 d;
    s32 t;
    s32 l;
    s32 r;

    if (SND_SERIAL(c->handle) != SND_SERIAL(h)) {
        return;
    }
    if (gSnd.mono == 0) {
        SND_PAN_LR(p->pan, p->vol * c->sample->vol, v, l, r, raw, pan, d, t);
    } else {
        r = l = p->vol * c->sample->vol;
    }
    a.voice = 1 << c->voice;
    a.mask = 0x13;
    a.volume.left = l;
    a.volume.right = r;
    a.pitch = p->pitch;
    SpuNSetVoiceAttr(c->voice, &a);
}

// Stops sound h, if it is still playing
// Зупиняє звук h, якщо він ще грає
void Sfx_Stop(u32 h) {
    SndChan* c = &gSnd.chans[SND_CHAN(h)];

    if (SND_SERIAL(c->handle) == SND_SERIAL(h)) {
        Snd_QueueKeyOff(1 << c->voice);
        Snd_ReleaseVoice(c);
        SpuSetReverbVoice(1, 1 << c->voice);
    }
}

// Moves the loop point of sound h to offset off in its sample
// Пересуває точку циклу звуку h на зміщення off у його семплі
void Sfx_SetLoopAddr(s32 off, u32 h) {
    SpuVoiceAttr a;
    SndChan* c = &gSnd.chans[SND_CHAN(h)];
    s32 addr;

#ifdef PC_PORT
    if (c->sample == NULL) { // the voice has been released: the original took the address from the kernel's RAM / голос уже звільнено: оригінал брав адресу з пам'яті ядра
        return;
    }
#endif
    if (SND_SERIAL(c->handle) == SND_SERIAL(h)) {
        addr = c->sample->spuAddr + off;
        a.voice = 1 << c->voice;
        a.mask = 0x10000;
        a.loop_addr = addr;
        SpuNSetVoiceAttr(c->voice, &a);
    }
}

// Lets the previous voice modulate the pitch of sound h, or stops that
// Дозволяє попередньому голосу модулювати висоту звуку h або забороняє
void Sfx_SetPitchLFO(u32 h, s32 on) {
    u32 ch = SND_CHAN(h);

    if (on) {
        SpuSetPitchLFOVoice(1, 1 << ch);
    } else {
        SpuSetPitchLFOVoice(0, 1 << ch);
    }
}

// Pitch of entry j in group grp of bank i, 0 — none
// Висота запису j у групі grp банку i, 0 — немає
s32 SndBank_GetPitch(s32 i, s32 grp, s32 j) {
    u16 r = 0;
    SndBankGroup* g;

    if (i <= gSnd.numSamples && i >= 0) {
        if (gSnd.samples[i] != NULL) {
            g = SndBank_GetGroup((SndBank*)gSnd.samples[i], grp);
            if (g != NULL) {
                r = ((SndBankEntry*)((u8*)g + 4))[j].unk6;
            }
        }
    }
    return r;
}

u32 gLastSndSerial; // last serial number of a handle / останній серійний номер дескриптора

// Takes a free voice: first from the stack of unused ones, then from the queue of released ones.
// With own the voice is reserved in voiceOwner, otherwise it is returned to the queue at once. NULL — no voices
// Бере вільний голос: спершу зі стеку невикористаних, потім із черги звільнених.
// З own голос закріплюють у voiceOwner, інакше одразу повертають у чергу. NULL — голосів немає
SndChan* Snd_AllocVoice(s32 own) {
    s32 v = -1;
    SndChan* c;
    s32 i;
    u32 n;

    if (gSnd.freeTop >= 0) {
        v = gSnd.freeStack[gSnd.freeTop];
        gSnd.freeStack[gSnd.freeTop] = -1;
        gSnd.freeTop--;
    } else if (gSnd.freeTail != gSnd.freeHead) {
        v = gSnd.freeVoices[gSnd.freeHead];
        gSnd.freeVoices[gSnd.freeHead] = -1;
        gSnd.freeHead++;
        gSnd.freeHead = gSnd.freeHead < 25 ? gSnd.freeHead : 0;
        Snd_QueueKeyOff(1 << v);
    }
    if (v == -1) {
        return NULL;
    }
    c = &gSnd.chans[v];
    if (own) {
        for (i = 0; i < 22; i++) {
            if (gSnd.voiceOwner[i] == -1) {
                gSnd.voiceOwner[i] = v;
                break;
            }
        }
    } else {
        gSnd.freeVoices[gSnd.freeTail++] = v;
        gSnd.freeTail = gSnd.freeTail < 25 ? gSnd.freeTail : 0;
    }
    n = gLastSndSerial = SND_SERIAL(gLastSndSerial + 1);
    if (n == 0) {
        n = gLastSndSerial = 1;
    }
    c->handle = n;
    c->unk10 = 1;
    return c;
}

// Releases a channel and returns its voice to the ring queue of free ones
// Звільняє канал і повертає його голос у кільцеву чергу вільних
void Snd_ReleaseVoice(SndChan* c) {
    s32 i;
    s32 v = c->voice;

    c->handle = 0;
    c->unk10 = 0;
    for (i = 0; i < 22; i++) {
        if (gSnd.voiceOwner[i] == v) {
            gSnd.voiceOwner[i] = -1;
            gSnd.freeVoices[gSnd.freeTail++] = v;
            gSnd.freeTail = gSnd.freeTail < 25 ? gSnd.freeTail : 0;
            return;
        }
    }
}

// All voices are free
// Усі голоси вільні
void Snd_ResetVoiceTables(void) {
    s32 i;

    for (i = 0; i < 22; i++) {
        gSnd.voiceOwner[i] = -1;
    }
    for (i = 0; i < 24; i++) {
        gSnd.freeStack[i] = i;
    }
    for (i = 0; i < 25; i++) {
        gSnd.freeVoices[i] = -1;
    }
    gSnd.freeTop = 23;
    gSnd.freeTail = 0;
    gSnd.freeHead = 0;
}
