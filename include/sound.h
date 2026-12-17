#ifndef SOUND_H
#define SOUND_H

// Sound: race sounds, sound banks, SPU voices and transfers, SPU streaming and the music stream (racesnd.c,
// snd.c, spuxfer.c, spustrm.c, musstream.c), PsyQ libspu
// Звук: звуки гонки, банки звуків, голоси й пересилання SPU, потокове SPU й музичний потік (racesnd.c, snd.c,
// spuxfer.c, spustrm.c, musstream.c), libspu з PsyQ
#include "common.h"
#include "game.h"
#include "main.h"
#include "cdio.h"

typedef struct {
    /* 0x00 */ s32 bank; // sound bank / банк звуків
    /* 0x04 */ s32 kind; // low byte — kind (6, 0x16 — player sounds) / молодший байт — вид (6, 0x16 — звуки гравців)
    /* 0x08 */ u32 unk8; // state: 1 — loading, 2 — ready, 3 — playing, 4 — freed / стан: 1 — завантажується, 2 — готовий, 3 — грає, 4 — звільнено
    /* 0x0C */ s32 kinds[2]; // speech kind in each half of the bank (0xFF — none) / вид репліки в кожній половині банку (0xFF — немає)
    /* 0x14 */ s32 snds[2]; // sound number for each half / номер звуку для кожної половини
    /* 0x1C */ void* P32 buf; // copy of the bank header / копія заголовка банку
} Unk6AA0;

typedef struct {
    /* 0x0 */ s32 pitch; // -1 — default / -1 — типова
    /* 0x4 */ s32 vol;
    /* 0x8 */ s32 pan; // 0x40 — center / 0x40 — центр
} SfxParams;

typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ s32 unk14; // default pan / типова панорама
    /* 0x18 */ s32 unk18; // reverb: 0 — none, 2 — full, 1 — transition / реверберація: 0 — немає, 2 — повна, 1 — перехід
    /* 0x1C */ s32 unk1C; // previous route position (upper half), -1 — none / попередня позиція на маршруті (старша половина), -1 — немає
    /* 0x20 */ s32 unk20; // reverb depth (0..0x4FFF) / глибина реверберації (0..0x4FFF)
    /* 0x24 */ s32 first; // first entry in D_8005B410[] / перший запис у D_8005B410[]
    /* 0x28 */ s32 count;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30[2];
    /* 0x38 */ s32 unk38[2];
    /* 0x40 */ s32 unk40[2];
} Unk48b;

typedef struct {
    /* 0x00 */ struct Racer* P32 racer;
    /* 0x04 */ u8 started; // engine sound started / звук двигуна запущено
    /* 0x05 */ u8 pad5[3];
    /* 0x08 */ s32 bank;
    /* 0x0C */ void* P32 buf; // bank header (RaceSnd_Setup) / заголовок банку (RaceSnd_Setup)
    /* 0x10 */ u32 unk10; // sound handles (Sfx_Play) / дескриптори звуків (Sfx_Play)
    /* 0x14 */ s32 unk14;
    /* 0x18 */ u32 unk18;
    /* 0x1C */ u32 unk1C;
    /* 0x20 */ u32 unk20;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32* P32 unk2C; // D_800525F4 entry (5 words each) / запис D_800525F4 (по 5 слів)
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38;
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44;
    /* 0x48 */ s32 unk48;
    /* 0x4C */ s32 unk4C;
    /* 0x50 */ s32 unk50;
    /* 0x54 */ s32 unk54;
    /* 0x58 */ s32 unk58;
    /* 0x5C */ s32 unk5C;
    /* 0x60 */ s32 unk60;
    /* 0x64 */ s32 unk64;
    /* 0x68 */ s32 unk68;
    /* 0x6C */ s32 unk6C; // gear at the previous step / передача на попередньому кроці
    /* 0x70 */ s32 unk70; // volume and pan at start / гучність і панорама під час запуску
    /* 0x74 */ s32 unk74;
    /* 0x78 */ s32 unk78;
    /* 0x7C */ s32 unk7C;
    /* 0x80 */ s32 unk80;
} Unk84;

typedef struct {
    /* 0x00 */ u8 pad0[0x60];
    /* 0x60 */ s32* P32 unk60;
} Unk1B44C;

extern Unk6AA0 D_800D6AA0[];

typedef struct {
    /* 0x0 */ s32 music;
    /* 0x4 */ s32 sfx;
    /* 0x8 */ s32 unk8;
} AudioVol;

extern AudioVol gAudioVol;

extern u8 D_800525C0[];

extern s32 D_80052640[5];

void Sfx_PlayWorld(s32, s32, s32, s32);

s32 SpuGetTransferMode(void);

void SpuSetTransferMode(s32);

void Spu_TransferDone(void);

void Spu_WaitTransfer(void);

// Transfer request between RAM and SPU
// Запит на пересилання між RAM і SPU
typedef struct {
    /* 0x00 */ u32 spuAddr;
    /* 0x04 */ s32 size;
    /* 0x08 */ u8* P32 buf;
    /* 0x0C */ void (* P32 cb)(s32 arg); // called after the transfer / викликається після пересилання
    /* 0x10 */ s32 cbArg;
    /* 0x14 */ s32 dir; // 1 — write to SPU, otherwise read / 1 — запис у SPU, інакше читання
} SpuXfer;

void Spu_StartTransfer(SpuXfer* x);

typedef struct {
    /* 0x0 */ u8 vol; // sample volume / гучність семпла
    /* 0x1 */ u8 pad1;
    /* 0x2 */ u16 adsr1;
    /* 0x4 */ u16 adsr2;
    /* 0x6 */ u16 pitch; // default pitch (see Sfx_Play) / типова висота (див. Sfx_Play)
    /* 0x8 */ s32 spuAddr;
} SndSample;

// Playback channel. Sound handle: upper 5 bits — channel number, the rest — serial number
// Канал відтворення. Дескриптор звуку: старші 5 бітів — номер каналу, решта — серійний номер
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u32 handle; // 0 — free / 0 — вільний
    /* 0x08 */ SndSample* P32 sample;
    /* 0x0C */ u8 padC[0x10 - 0xC];
    /* 0x10 */ s32 unk10;
    /* 0x14 */ u8 pad14[0x1C - 0x14];
    /* 0x1C */ s32 voice;
    /* 0x20 */ s32 pitch; // deferred voice start (see Snd_FlushKeys) / відкладений старт голосу (див. Snd_FlushKeys)
    /* 0x24 */ s32 volL;
    /* 0x28 */ s32 volR;
} SndChan;

#define SND_CHAN(h) ((u32)(h) >> 27)

#define SND_SERIAL(h) ((h) & 0x7FFFFFF)

// Left (l) and right (r) channel volumes from pan pan_ (0..255, 64 — center; > 128 mirrored) and volume vexpr (stored
// in v). raw, pan, d, t are the caller's temporaries; a macro rather than inline: pan also holds d >> 6, and with an
// inline function GCC allocates pseudos differently
// Гучності лівого (l) і правого (r) каналів із панорами pan_ (0..255, 64 — центр; > 128 дзеркально) і гучності vexpr
// (зберігається у v). raw, pan, d, t — тимчасові змінні викликача; саме макрос, а не inline: pan тримає ще й d >> 6, і
// з inline-функцією GCC інакше розподіляє pseudo
#define SND_PAN_LR(pan_, vexpr, v, l, r, raw, pan, d, t) \
    raw = (pan_);                                         \
    pan = raw;                                            \
    if (pan > 128) {                                      \
        pan = 256 - pan;                                  \
    }                                                     \
    v = (vexpr);                                          \
    d = (pan - 64) * v;                                   \
    pan = d >> 6;                                         \
    t = (v - (pan & ((-pan) >> 31))) ^ (raw >> 31);       \
    if (raw > 128) {                                      \
        t = -t;                                           \
    }                                                     \
    l = t;                                                \
    r = v + (pan & (d >> 31))

// Long-playing sound (a stream or a loop)
// Тривалий звук (потік або цикл)
typedef struct {
    /* 0x00 */ s32 unk0; // 1 — busy / 1 — зайнятий
    /* 0x04 */ SndSample s; // stream sample description for the channel / опис семпла потоку для каналу
    /* 0x10 */ u32 handle;
} Unk14;

typedef struct {
    /* 0x000 */ s32 numSamples;
    /* 0x004 */ SndSample* P32* P32 samples;
    /* 0x008 */ s32 numSlots;
    /* 0x00C */ SndChan* P32 chans;
    /* 0x010 */ s32 unk10;
    /* 0x014 */ s32 flags;
    /* 0x018 */ s32 unk18;
    /* 0x01C */ Unk14 unk1C[3];
    /* 0x058 */ s32 voiceOwner[22]; // -1 — voice free / -1 — голос вільний
    /* 0x0B0 */ s32 unkB0[24];
    /* 0x110 */ s32 freeVoices[25]; // ring queue of freed voices / кільцева черга звільнених голосів
    /* 0x174 */ s32 unk174;
    /* 0x178 */ s32 freeTail;
    /* 0x17C */ s32 unk17C;
    /* 0x180 */ s32 unk180;
    /* 0x184 */ s32 mono; // 1 — mono: both channels at the same volume, no pan (Snd_SetMono) / 1 — моно: обидва канали з однаковою гучністю, без панорами (Snd_SetMono)
} SndState;

extern SpuXfer gSpuXfers[];

extern SndState gSnd;

void SpuSetTransferStartAddr(u32);

void SpuWrite(u8*, s32);

void SpuRead(u8*, s32);

void SpuFree(s32);

void Snd_ResetVoiceTables(void);

void Snd_FreeSamples(void);

void Snd_ReleaseSample(s32 i);

// Sound bank: table of offsets (from the bank start) to entry groups
// Банк звуків: таблиця зміщень (від початку банку) до груп записів
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u8 count;
    /* 0x05 */ u8 pad5[3];
    /* 0x08 */ s32 spuAddr; // where the samples are loaded / куди завантажено семпли
    /* 0x0C */ s32 size; // sample size in bytes / розмір семплів у байтах
    /* 0x10 */ s32 offs[1];
} SndBank;

typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ u16 unk4;
    /* 0x6 */ u16 unk6;
    /* 0x8 */ s32 spuAddr;
} SndBankEntry;

typedef struct {
    /* 0x0 */ u8 count;
    /* 0x1 */ u8 pad1[3];
    /* 0x4 */ SndBankEntry ent[1];
} SndBankGroup;

typedef struct {
    /* 0x0 */ s32 key; // 0 — end of list / 0 — кінець списку
    /* 0x4 */ s32 val;
} KeyVal;

#ifdef PC_PORT
#include <stdarg.h>
#define PORT_TAGS_MAX 16
// Snd_Init and SpuStrm_Init read their variadic tag list as a KeyVal array at &tag: on the PS1 (and x86) the
// arguments lie on the stack as consecutive words, on x64 each takes an 8-byte slot and on AArch64 they come in
// registers. The port collects the pairs into a real array (at most PORT_TAGS_MAX - 1 pairs)
// Snd_Init і SpuStrm_Init читають свій варіадичний список тегів як масив KeyVal за адресою &tag: на PS1 (і x86)
// аргументи лежать на стеку підряд по слову, на x64 кожен займає 8-байтовий слот, а на AArch64 вони йдуть у регістрах.
// Порт збирає пари в справжній масив (щонайбільше PORT_TAGS_MAX - 1 пар)
static inline void Port_TagsFromVa(KeyVal* out, s32 tag, va_list ap) {
    s32 k = 0;

    out[0].key = tag;
    while (out[k].key != 0 && k < PORT_TAGS_MAX - 1) {
        out[k].val = va_arg(ap, s32);
        out[++k].key = va_arg(ap, s32);
    }
    out[k].key = 0;
}
#endif

typedef struct {
    /* 0x0 */ s16 left;
    /* 0x2 */ s16 right;
} SpuVolume;

typedef struct {
    /* 0x0 */ SpuVolume volume;
    /* 0x4 */ s32 reverb;
    /* 0x8 */ s32 mix;
} SpuExtAttr;

typedef struct {
    /* 0x00 */ u32 mask;
    /* 0x04 */ SpuVolume mvol;
    /* 0x08 */ SpuVolume mvolmode;
    /* 0x0C */ SpuVolume mvolx;
    /* 0x10 */ SpuExtAttr cd;
    /* 0x1C */ SpuExtAttr ext;
} SpuCommonAttr;

void SpuSetCommonAttr(SpuCommonAttr* attr);

typedef struct {
    /* 0x00 */ u32 voice;
    /* 0x04 */ u32 mask;
    /* 0x08 */ SpuVolume volume;
    /* 0x0C */ SpuVolume volmode;
    /* 0x10 */ SpuVolume volumex;
    /* 0x14 */ u16 pitch;
    /* 0x16 */ u16 note;
    /* 0x18 */ u16 sample_note;
    /* 0x1A */ s16 envx;
    /* 0x1C */ u32 addr;
    /* 0x20 */ u32 loop_addr;
    /* 0x24 */ s32 a_mode;
    /* 0x28 */ s32 s_mode;
    /* 0x2C */ s32 r_mode;
    /* 0x30 */ u16 ar;
    /* 0x32 */ u16 dr;
    /* 0x34 */ u16 sr;
    /* 0x36 */ u16 rr;
    /* 0x38 */ u16 sl;
    /* 0x3A */ u16 adsr1;
    /* 0x3C */ u16 adsr2;
} SpuVoiceAttr;

typedef struct {
    /* 0x00 */ u32 mask;
    /* 0x04 */ s32 mode;
    /* 0x08 */ SpuVolume depth;
    /* 0x0C */ s32 delay;
    /* 0x10 */ s32 feedback;
} SpuReverbAttr;

extern u8 D_800D6A38[]; // SpuInitMalloc table / таблиця SpuInitMalloc

// SPU streaming channel
// Канал потокового SPU
typedef struct {
    /* 0x00 */ u32 handle; // sound handle from Snd_StartRawVoice / дескриптор звуку з Snd_StartRawVoice
    /* 0x04 */ s32 vol;
    /* 0x08 */ s32 pan; // 0 — left, 0x7F — right / 0 — ліворуч, 0x7F — праворуч
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 spuAddr;
} SpuStrmCh;

// State of the second sound module (streaming playback?); it has its own copies of
// Snd_SetAllocator and KeyVal_Find, so it is a separate library
// Стан другого звукового модуля (потокове відтворення?); у нього власні копії
// Snd_SetAllocator і KeyVal_Find, тож це окрема бібліотека
typedef struct {
    /* 0x00 */ u8 unk0;
    /* 0x01 */ u8 unk1;
    /* 0x02 */ u8 unk2;
    /* 0x03 */ u8 unk3;
    /* 0x04 */ s32 count;
    /* 0x08 */ s32 pitch; // voice pitch (4.12: 0x1000 — 44100 Hz) / висота голосів (4.12: 0x1000 — 44100 Гц)
    /* 0x0C */ s32 unkC;
    /* 0x10 */ SpuStrmCh ch[2];
    /* 0x38 */ u32 bufSize;
    /* 0x3C */ s32 numBufs;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44;
    /* 0x48 */ s32 unk48;
    /* 0x4C */ s32 unk4C;
    /* 0x50 */ s32 unk50;
    /* 0x54 */ s32 unk54;
    /* 0x58 */ volatile u8 unk58; // block played (set by the interrupt) / блок відіграно (ставить переривання)
    /* 0x59 */ u8 unk59;
    /* 0x5A */ u8 pad5A[2];
    /* 0x5C */ s32 unk5C;
    /* 0x60 */ volatile s32 unk60;
    /* 0x64 */ u8 unk64;
    /* 0x65 */ u8 unk65;
    /* 0x66 */ u8 pad66[2];
} Unk7548;

extern Unk7548 gSpuStrm;

s32 SpuStrm_FreeBufs(void);

void SpuStrm_Start(void);

void SpuStrm_Stop(void);

s32 SpuStrm_StopIfPlaying(void);

void SpuStrm_NextBlock(void);

void SpuSetIRQAddr(s32 addr);

void SpuSetIRQ(s32 on);

void Music_Open(void);

void func_80024760(void);

void Music_Step(void);

void func_80024A54(s32);

typedef struct {
    /* 0x0 */ s32 start;
    /* 0x4 */ s32 len;
    /* 0x8 */ u32 flags; // bit 0 — song in the jukebox playlist; bit 1 — already played (Music_PickRandom) / біт 0 — пісня в плейлисті джукбокса; біт 1 — уже грала (Music_PickRandom)
} MusSong;

typedef struct {
    /* 0x0 */ u32 count;
    /* 0x4 */ s32 unk4;
    /* 0x8 */ MusSong ent[1];
} MusSongTbl;

extern MusSongTbl gMusSongs;

void func_80025038(s32 a, s32 b);

void func_800249C8(void);

s32 PairQueue_PopLocked(s32* out);

void func_80024AA0(s32 p);

s32 func_80024EF4(s32);

void Music_OpenIntro(void);

void MusStrm_Feed(s32);

void SpuStrm_SetActive(s32 v, s32 unused, s32 i);

s32 SpuStrm_IsIdle(void);

void func_80020F9C(void);

typedef struct {
    /* 0x0 */ s32 a;
    /* 0x4 */ s32 b;
} Unk7E90Ent;

// Ring queue of 30 pairs
// Кільцева черга на 30 пар
typedef struct {
    /* 0x00 */ Unk7E90Ent ent[30];
    /* 0xF0 */ s32 head;
    /* 0xF4 */ s32 unkF4;
    /* 0xF8 */ s32 count;
} Unk7E90;

extern Unk7E90 D_800D7E90;

extern s32 D_800D7F88[];

extern Strm D_800D7F90;

extern s32 D_80053658;

s32 Music_PickRandom(void);

s32 PairQueue_Pop(s32* out);

void SpuNSetVoiceAttr(s32 voice, SpuVoiceAttr* attr);

void SpuSetVoiceAttr(SpuVoiceAttr* attr);

void SpuSetKey(s32 on, u32 voices);

void SsUtReverbOff(void);

void SpuStart(void);

void SpuInitMalloc(s32 n, u8* tbl);

void Snd_StopAll(void);

void SpuQuit(void);

void SpuReserveReverbWorkArea(s32 on);

void SpuSetReverb(s32 on);

void SpuSetReverbModeParam(SpuReverbAttr* attr);

void SpuSetReverbDepth(SpuReverbAttr* attr);

u32 SpuSetReverbVoice(s32 on, u32 voices);

void Snd_ReleaseVoice(SndChan* c);

void Snd_FlushKeys(void);

void SpuSetPitchLFOVoice(s32 on, u32 voices);

void func_80019D9C(void);

void Snd_SpuInit(void);

s32 Snd_Init(s32 tag, ...); // tag list, 0 — end / список тегів, 0 — кінець

void Spu_InitTransfer(void);

void Spu_QuitTransfer(void);

void Snd_Shutdown(void);

s32 Sfx_Play(s32, s32, s32, s32, SfxParams*);
void Sfx_SetVolPitch(u32 h, SfxParams* p); // new parameters of the already playing sound h / нові параметри звуку h, що вже грає

void Sfx_Stop(u32 h);

void func_80016464(u32 x);
void func_800164B4(void);
void func_80016528(void);
void func_80016768(s32 i, s32 a, s32 b, s32 c, s32 d, s32 e);
s32 func_80017B30(s32 x); // sound number from table D_800525C0 for x (clamped to 0..0x33) / номер звуку з таблиці D_800525C0 для x (обмежено 0..0x33)
void func_80017B6C(s32 a, s32 b, s32 c, s32 i);
void func_80018260(void);
void func_800182A8(void);
void func_80018440(s32 i, s32 flag);
void func_8001B44C(s32 a, s32 b, Unk1B44C* c, s32 d);

void* Snd_Alloc(s32 size);
s32 Snd_Free(void* p);
s32 Snd_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*));
void Snd_ResetState(void);
void Snd_FreeAll(void);
s32 KeyVal_Find(KeyVal* p, s32 key, s32* val, s32* idx);
SndBankGroup* SndBank_GetGroup(SndBank* b, s32 i);
void func_8001E8BC(void);
void Snd_InitCommonAttr(void);
void Snd_UploadDoneCb(void);
void Snd_FreeSample(s32 i);
void SndBank_Relocate(SndBank* b, s32 delta);
void Snd_SetFlags(s32 m);
void func_8001EB44(s32 m);
void func_8001EB60(s32 m);
void Snd_VoiceStart(SndChan* c, s32 pitch, s32 volL, s32 volR);
void Snd_SetMasterVol(s32 v);
void Snd_SetMono(s32 v);
void Snd_SetReverb(s32 on);
void Snd_SetReverbDepth(s32 l, s32 r);
void Snd_ResetVoices(void);
void Sfx_StopList(s32 n, u32* h);
void Sfx_SetLoopAddr(s32 off, u32 h);
void Sfx_SetPitchLFO(u32 h, s32 on);
s32 SndBank_GetPitch(s32 i, s32 grp, s32 j);

s32 SpuStrm_Init(s32 tag, ...); // tag–value pairs, end — tag 0 / пари тег–значення, кінець — тег 0
s32 SpuStrm_Quit(void);
s32 func_80020DEC(void);
s32 SpuStrm_SetAllocator(void* (*alloc)(s32), s32 (*free)(void*));
s32 SpuStrm_FindKey(KeyVal* p, s32 key, s32* val, s32* idx);
s32 func_800210BC(s32 a);
void Adpcm_SetLoopFlags(u8* p, s32 mode);
void SpuStrm_EnableIRQ(void);
void SpuStrm_DisableIRQ(void);

void func_800247A0(void);
void func_800248E4(s32 a, s32 b);
void MusSong_SetInPlaylist(s32 i, s32 on);
u32 MusSong_InPlaylist(s32 i);
s32 func_800249B8(void);
void Music_ReadAhead(u32 max);
void MusSong_GetRange(s32 i, s32* start, s32* end);
void func_80024F78(s32 x);
void func_80024FF8(void);
s32 func_80025190(void);
s32 func_800251D4(void);

void NearSnd_Stop(s32 j, s32 i);

void Sfx_PlayVoice(u32 id, s32 force);
void Sfx_StartAmbient(s32 kind);

u32 Snd_StartRawVoice(s32 rev, SfxParams* p, s32 addr);

void Snd_StopLoop(u32 h, s32 fade);

s32 Snd_LoadBank(SndBank* b, s32 a1, s32 slot, void* cb, s32 flags, s32 arg);

void func_8001B3C8(s32 a, s32 b);

#endif // SOUND_H
