// PC port: our own libspu instead of the one in PsyCross (LIBSPU.C + PsyX_SPUAL on OpenAL). PsyCross decoded a
// voice's whole sample once at key on, but the game's music is a stream: a ring buffer in SPU RAM that the game
// keeps refilling with SpuWrite from the SPU interrupt. So this file is a mixer of the kind emulators have:
// 512 KB of SPU RAM, 24 ADPCM voices with pitch, ADSR envelopes and looping driven by the ADPCM block flags, an
// IRQ when a voice reaches the IRQ address, output through SDL audio at 44100 Hz and a reverb that follows the
// SPU reverb unit (see below).
// ПК-порт: власна libspu замість тієї, що в PsyCross (LIBSPU.C + PsyX_SPUAL на OpenAL). PsyCross декодував увесь
// семпл голосу один раз у момент key on, а музика гри — це потік: кільцевий буфер у SPU RAM, який гра весь час
// поповнює через SpuWrite з переривання SPU. Тому цей файл — мікшер на зразок тих, що в емуляторах: 512 КБ SPU
// RAM, 24 голоси ADPCM зі зміною висоти тону, обвідними ADSR і зацикленням за прапорцями блоків ADPCM, IRQ, коли
// голос доходить до адреси IRQ, виведення через SDL audio на 44100 Гц і реверберація за зразком блока
// реверберації SPU (див. нижче).
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"


typedef struct { short left, right; } SpuVolume;
typedef struct {
    unsigned int voice, mask;
    SpuVolume volume, volmode, volumex;
    unsigned short pitch, note, sample_note;
    short envx;
    unsigned int addr, loop_addr;
    int a_mode, s_mode, r_mode;
    unsigned short ar, dr, sr, rr, sl, adsr1, adsr2;
} SpuVoiceAttr;
typedef struct { SpuVolume volume; int reverb, mix; } SpuExtAttr;
typedef struct {
    unsigned int mask;
    SpuVolume mvol, mvolmode, mvolx;
    SpuExtAttr cd, ext;
} SpuCommonAttr;
typedef struct { unsigned int mask; int mode; SpuVolume depth; int delay, feedback; } SpuReverbAttr;
typedef void (*SpuCb)(void);

#define RAM_SIZE 0x80000
#define NVOICE 24
#define OUT_HZ 44100 // mixer output rate / частота виходу мікшера

enum { ENV_OFF, ENV_ATTACK, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE };

typedef struct {
    unsigned int start, loop, cur; // byte addresses in RAM / байтові адреси в RAM
    unsigned short pitch, adsr1, adsr2;
    short volL, volR;
    int keyed; // 1 — after key on, 0 — after key off / 1 — після key on, 0 — після key off
    int phase, level, envCnt;
    int counter, idx; // fractional position (12 bits) and sample number in the block / дробова позиція (12 біт) і номер семпла в блоці
    short buf[28];
    int s1, s2, flags;
} Voice;

static unsigned char sRam[RAM_SIZE];
static Voice sV[NVOICE];
static unsigned int sXferAddr;
static SpuCb sXferCb;
static SpuCb volatile sIrqCb;
static volatile int sIrqOn;
static unsigned int sIrqAddr;
static short sMvolL = 0x3FFF, sMvolR = 0x3FFF;
static int sMute;
static SDL_AudioDeviceID sDev;
static int sLog; // RRJ_SPULOG, read in SpuInit / RRJ_SPULOG, зчитуємо в SpuInit
static FILE* sWav; // RRJ_WAV=file: raw mixer output (s16 stereo 44100) for checking without headphones / RRJ_WAV=файл: сирий вихід мікшера (s16 стерео 44100) для перевірки без навушників

static void Lock(void) {
    if (sDev) SDL_LockAudioDevice(sDev);
}
static void Unlock(void) {
    if (sDev) SDL_UnlockAudioDevice(sDev);
}

// ---------------------------------------------------------------- ADPCM and ADSR
// ---------------------------------------------------------------- ADPCM і ADSR

static const int kFilt[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

// Number of SPU "interrupts" that were raised but that the game has not handled yet. While there are any, the
// mixer pauses the voices and outputs silence. Otherwise a stream voice whose next block the handler has not
// written yet would play on through the whole SPU RAM (stale data has no loop-end flag): at the EA logo this
// stalled the music for 23 s whenever the handler ran ~250 ms late.
// Кількість «переривань» SPU, які вже виникли, але яких гра ще не обробила. Поки вони є, мікшер зупиняє
// голоси й видає тишу. Інакше голос потоку, наступного блока якого обробник ще не записав, грав би далі через
// усю SPU RAM (у старих даних немає прапорця кінця циклу): на логотипі EA музика через це зупинялася на 23 с,
// щойно обробник запізнювався на ~250 мс.
static SDL_atomic_t sSpuBusy;
static void RunIrqCb(void) {
    SpuCb f = sIrqCb;
    if (f) f();
    SDL_AtomicAdd(&sSpuBusy, -1);
}
static void RunXferCb(void) {
    SpuCb f = sXferCb;
    if (f) f();
    SDL_AtomicAdd(&sSpuBusy, -1);
}
static void RaiseSpuIrq(void (*run)(void)) {
    SDL_AtomicAdd(&sSpuBusy, 1);
    if (!PsyX_DeferIrq(run)) SDL_AtomicAdd(&sSpuBusy, -1); // the queue is full: the interrupt is dropped / черга повна: переривання втрачено
}

static void FireIrq(void) {
    sIrqOn = 0; // on the PS1 the IRQ does not fire again until the game acknowledges it (SpuSetIRQ) / на PS1 IRQ повторно не приходить, доки гра не підтвердить (SpuSetIRQ)
    if (sIrqCb) RaiseSpuIrq(RunIrqCb);
}

static void DecodeBlock(Voice* v) {
    const unsigned char* b = sRam + (v->cur & (RAM_SIZE - 16));
    int shift = b[0] & 0xF, f = (b[0] >> 4) & 7, i;
    if (shift > 12) shift = 9;
    if (f > 4) f = 4;
    v->flags = b[1];
    if (v->flags & 4) v->loop = v->cur;
    if (sIrqOn && sIrqAddr >= v->cur && sIrqAddr < v->cur + 16) FireIrq();
    for (i = 0; i < 28; i++) {
        int n = (b[2 + (i >> 1)] >> ((i & 1) * 4)) & 0xF;
        int s = (short)(n << 12) >> shift;
        s += (v->s1 * kFilt[f][0] + v->s2 * kFilt[f][1] + 32) >> 6;
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        v->s2 = v->s1;
        v->s1 = s;
        v->buf[i] = (short)s;
    }
}

// Moves the voice to its next block. If the current block has the loop-end flag (bit 0), that is the loop start;
// without the repeat flag (bit 1) the voice also goes silent
// Переводить голос на наступний блок. Якщо поточний блок має прапорець кінця циклу (біт 0), це початок циклу;
// без прапорця повтору (біт 1) голос до того ж замовкає
static void NextBlock(Voice* v) {
    if (v->flags & 1) {
        v->cur = v->loop;
        if (!(v->flags & 2)) {
            v->phase = ENV_OFF;
            v->level = 0;
        }
    } else {
        v->cur = (v->cur + 16) & (RAM_SIZE - 1);
    }
    DecodeBlock(v);
}

static void EnvStep(Voice* v, int rate, int decrease, int exponential) {
    int shift = rate >> 2;
    int step = decrease ? (-8 + (rate & 3)) : (7 - (rate & 3));
    int cycles = 1 << (shift > 11 ? shift - 11 : 0);
    if (shift < 11) step <<= 11 - shift;
    if (exponential && !decrease && v->level > 0x6000) cycles <<= 2;
    if (exponential && decrease) step = (step * v->level) >> 15;
    if (++v->envCnt < cycles) return;
    v->envCnt = 0;
    v->level += step;
    if (v->level > 0x7FFF) v->level = 0x7FFF;
    if (v->level < 0) v->level = 0;
}

static void EnvTick(Voice* v) {
    switch (v->phase) {
    case ENV_ATTACK:
        EnvStep(v, (v->adsr1 >> 8) & 0x7F, 0, v->adsr1 >> 15);
        if (v->level >= 0x7FFF) { v->phase = ENV_DECAY; v->envCnt = 0; }
        break;
    case ENV_DECAY:
        EnvStep(v, ((v->adsr1 >> 4) & 0xF) << 2, 1, 1);
        if (v->level <= ((v->adsr1 & 0xF) + 1) * 0x800) { v->phase = ENV_SUSTAIN; v->envCnt = 0; }
        break;
    case ENV_SUSTAIN:
        EnvStep(v, (v->adsr2 >> 6) & 0x7F, (v->adsr2 >> 14) & 1, v->adsr2 >> 15);
        break;
    case ENV_RELEASE:
        EnvStep(v, (v->adsr2 & 0x1F) << 2, 1, (v->adsr2 >> 5) & 1);
        if (v->level <= 0) v->phase = ENV_OFF;
        break;
    }
}

// ---------------------------------------------------------------- reverb (as in the SPU reverb unit, 22050 Hz)
// ---------------------------------------------------------------- реверберація (як у блоці SPU, 22050 Гц)

// Reverb presets below are taken from PsyCross (https://github.com/OpenDriver2/PsyCross), Copyright (c) 2020
// REDRIVER2 Project, MIT License — see port/patches/PsyCross-LICENSE.txt.
// Two tables from PsyCross (PsyX_SPUReverb.cpp), one entry per libspu reverb mode: the start of the mode's work
// area (in 8-byte units) and the values of the reverb unit registers (0x1F801DC0..). Register order: dAPF1 dAPF2
// vIIR vCOMB1..4 vWALL vAPF1 vAPF2 mLSAME mRSAME mLCOMB1 mRCOMB1 mLCOMB2 mRCOMB2 dLSAME dRSAME mLDIFF mRDIFF
// mLCOMB3 mRCOMB3 mLCOMB4 mRCOMB4 dLDIFF dRDIFF mLAPF1 mRAPF1 mLAPF2 mRAPF2 vLIN vRIN
// Дві таблиці з PsyCross (PsyX_SPUReverb.cpp), по одному запису на кожен режим реверберації libspu: початок
// робочої області режиму (в одиницях по 8 байтів) і значення регістрів блока реверберації (0x1F801DC0..).
// Порядок регістрів: dAPF1 dAPF2 vIIR vCOMB1..4 vWALL vAPF1 vAPF2 mLSAME mRSAME mLCOMB1 mRCOMB1 mLCOMB2 mRCOMB2
// dLSAME dRSAME mLDIFF mRDIFF mLCOMB3 mRCOMB3 mLCOMB4 mRCOMB4 dLDIFF dRDIFF mLAPF1 mRAPF1 mLAPF2 mRAPF2 vLIN vRIN
static const unsigned short s_reverbWorkAreas[10] =
{
	0xFFFE, 0xFB28, 0xFC18, 0xF6F8, 0xF204, 0xEA44, 0xE128, 0xCFF8, 0xCFF8, 0xF880
};

// the register values libspu sets for each mode, in the order of SPUReverbRegs (PsyCross, MIT)
// значення регістрів, які libspu задає для кожного режиму, у порядку SPUReverbRegs (PsyCross, MIT)
static const unsigned short s_reverbModes[10][32] =
{
	// SPU_REV_MODE_OFF
	{ 0 },
	// SPU_REV_MODE_ROOM
	{
		0x007D, 0x005B, 0x6D80, 0x54B8, 0xBED0, 0x0000, 0x0000, 0xBA80, 0x5800, 0x5300, 0x04D6, 0x0333, 0x03F0, 0x0227, 0x0374, 0x01EF,
		0x0334, 0x01B5, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x01B4, 0x0136, 0x00B8, 0x005C, 0x8000, 0x8000
	},
	// SPU_REV_MODE_STUDIO_A
	{
		0x0033, 0x0025, 0x70F0, 0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00, 0x5280, 0x4EC0, 0x03E4, 0x031B, 0x03A4, 0x02AF, 0x0372, 0x0266,
		0x031C, 0x025D, 0x025C, 0x018E, 0x022F, 0x0135, 0x01D2, 0x00B7, 0x018F, 0x00B5, 0x00B4, 0x0080, 0x004C, 0x0026, 0x8000, 0x8000
	},
	// SPU_REV_MODE_STUDIO_B
	{
		0x00B1, 0x007F, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xB4C0, 0x5280, 0x4EC0, 0x0904, 0x076B, 0x0824, 0x065F, 0x07A2, 0x0616,
		0x076C, 0x05ED, 0x05EC, 0x042E, 0x050F, 0x0305, 0x0462, 0x02B7, 0x042F, 0x0265, 0x0264, 0x01B2, 0x0100, 0x0080, 0x8000, 0x8000
	},
	// SPU_REV_MODE_STUDIO_C
	{
		0x00E3, 0x00A9, 0x6F60, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xA680, 0x5680, 0x52C0, 0x0DFB, 0x0B58, 0x0D09, 0x0A3C, 0x0BD9, 0x0973,
		0x0B59, 0x08DA, 0x08D9, 0x05E9, 0x07EC, 0x04B0, 0x06EF, 0x03D2, 0x05EA, 0x031D, 0x031C, 0x0238, 0x0154, 0x00AA, 0x8000, 0x8000
	},
	// SPU_REV_MODE_HALL
	{
		0x01A5, 0x0139, 0x6000, 0x5000, 0x4C00, 0xB800, 0xBC00, 0xC000, 0x6000, 0x5C00, 0x15BA, 0x11BB, 0x14C2, 0x10BD, 0x11BC, 0x0DC1,
		0x11C0, 0x0DC3, 0x0DC0, 0x09C1, 0x0BC4, 0x07C1, 0x0A00, 0x06CD, 0x09C2, 0x05C1, 0x05C0, 0x041A, 0x0274, 0x013A, 0x8000, 0x8000
	},
	// SPU_REV_MODE_SPACE
	{
		0x033D, 0x0231, 0x7E00, 0x5000, 0xB400, 0xB000, 0x4C00, 0xB000, 0x6000, 0x5400, 0x1ED6, 0x1A31, 0x1D14, 0x183B, 0x1BC2, 0x16B2,
		0x1A32, 0x15EF, 0x15EE, 0x1055, 0x1334, 0x0F2D, 0x11F6, 0x0C5D, 0x1056, 0x0AE1, 0x0AE0, 0x07A2, 0x0464, 0x0232, 0x8000, 0x8000
	},
	// SPU_REV_MODE_ECHO
	{
		0x0001, 0x0001, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x8100, 0x0000, 0x0000, 0x1FFF, 0x0FFF, 0x1005, 0x0005, 0x0000, 0x0000,
		0x1005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1004, 0x1002, 0x0004, 0x0002, 0x8000, 0x8000
	},
	// SPU_REV_MODE_DELAY
	{
		0x0001, 0x0001, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1FFF, 0x0FFF, 0x1005, 0x0005, 0x0000, 0x0000,
		0x1005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1004, 0x1002, 0x0004, 0x0002, 0x8000, 0x8000
	},
	// SPU_REV_MODE_PIPE
	{
		0x0017, 0x0013, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0x8500, 0x5F80, 0x54C0, 0x0371, 0x02AF, 0x02E5, 0x01DF, 0x02B0, 0x01D7,
		0x0358, 0x026A, 0x01D6, 0x011E, 0x012D, 0x00B1, 0x011F, 0x0059, 0x01A0, 0x00E3, 0x0058, 0x0040, 0x0028, 0x0014, 0x8000, 0x8000
	},
};

enum { dAPF1, dAPF2, vIIR, vCOMB1, vCOMB2, vCOMB3, vCOMB4, vWALL, vAPF1, vAPF2, mLSAME, mRSAME, mLCOMB1, mRCOMB1,
       mLCOMB2, mRCOMB2, dLSAME, dRSAME, mLDIFF, mRDIFF, mLCOMB3, mRCOMB3, mLCOMB4, mRCOMB4, dLDIFF, dRDIFF, mLAPF1,
       mRAPF1, mLAPF2, mRAPF2, vLIN, vRIN };

static short sRevBuf[RAM_SIZE / 2]; // separate from SPU RAM: the game's work area (SpuReserveReverbWorkArea) is empty / окремо від SPU RAM: робоча область гри (SpuReserveReverbWorkArea) — порожня
static int sRevSize = 2, sRevPos, sRevMode;
static unsigned int sRevVoices;
static int sRevOn;
static short sRevDepthL, sRevDepthR;

static int Sat16(int v) {
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}
// Returns the reverb buffer cell at offset a (in 16-bit samples) from the current position in the ring
// Повертає комірку буфера реверберації зі зміщенням a (у 16-бітних семплах) від поточної позиції в кільці
// (the division only when the offset leaves the ring: ~45 calls per step at 22050 Hz / ділення лише тоді, коли
// зміщення виходить за кільце: ~45 викликів на крок за 22050 Гц)
static short* RevAt(int a) {
    int i = sRevPos + a;
    if ((unsigned)i >= (unsigned)sRevSize) {
        i %= sRevSize;
        if (i < 0) i += sRevSize;
    }
    return &sRevBuf[i];
}
#define RR(r) ((int)(short)s_reverbModes[sRevMode][r])
#define RA(r) ((int)s_reverbModes[sRevMode][r] * 4)

// One step of the reverb at 22050 Hz (the algorithm is "SPU Reverb Formula" from psx-spx); in is the input sample,
// out is the output before the reverb depth (volume) is applied
// Один крок реверберації на 22050 Гц (алгоритм — «SPU Reverb Formula» з psx-spx); in — вхідний семпл, out —
// вихідний до множення на глибину (гучність) реверберації
static void RevStep(int inL, int inR, int* outL, int* outR) {
    int Lin = (RR(vLIN) * inL) >> 15, Rin = (RR(vRIN) * inR) >> 15, L, R, t;
    int w = RR(vWALL), iir = RR(vIIR);

    t = *RevAt(RA(mLSAME) - 1);
    *RevAt(RA(mLSAME)) = (short)Sat16((((Lin + ((*RevAt(RA(dLSAME)) * w) >> 15) - t) * iir) >> 15) + t);
    t = *RevAt(RA(mRSAME) - 1);
    *RevAt(RA(mRSAME)) = (short)Sat16((((Rin + ((*RevAt(RA(dRSAME)) * w) >> 15) - t) * iir) >> 15) + t);
    t = *RevAt(RA(mLDIFF) - 1);
    *RevAt(RA(mLDIFF)) = (short)Sat16((((Lin + ((*RevAt(RA(dRDIFF)) * w) >> 15) - t) * iir) >> 15) + t);
    t = *RevAt(RA(mRDIFF) - 1);
    *RevAt(RA(mRDIFF)) = (short)Sat16((((Rin + ((*RevAt(RA(dLDIFF)) * w) >> 15) - t) * iir) >> 15) + t);

    L = (RR(vCOMB1) * *RevAt(RA(mLCOMB1)) + RR(vCOMB2) * *RevAt(RA(mLCOMB2)) +
         RR(vCOMB3) * *RevAt(RA(mLCOMB3)) + RR(vCOMB4) * *RevAt(RA(mLCOMB4))) >> 15;
    R = (RR(vCOMB1) * *RevAt(RA(mRCOMB1)) + RR(vCOMB2) * *RevAt(RA(mRCOMB2)) +
         RR(vCOMB3) * *RevAt(RA(mRCOMB3)) + RR(vCOMB4) * *RevAt(RA(mRCOMB4))) >> 15;
    L = Sat16(L);
    R = Sat16(R);

    t = *RevAt(RA(mLAPF1) - RA(dAPF1));
    L = Sat16(L - ((RR(vAPF1) * t) >> 15));
    *RevAt(RA(mLAPF1)) = (short)L;
    L = Sat16(((L * RR(vAPF1)) >> 15) + t);
    t = *RevAt(RA(mRAPF1) - RA(dAPF1));
    R = Sat16(R - ((RR(vAPF1) * t) >> 15));
    *RevAt(RA(mRAPF1)) = (short)R;
    R = Sat16(((R * RR(vAPF1)) >> 15) + t);

    t = *RevAt(RA(mLAPF2) - RA(dAPF2));
    L = Sat16(L - ((RR(vAPF2) * t) >> 15));
    *RevAt(RA(mLAPF2)) = (short)L;
    L = Sat16(((L * RR(vAPF2)) >> 15) + t);
    t = *RevAt(RA(mRAPF2) - RA(dAPF2));
    R = Sat16(R - ((RR(vAPF2) * t) >> 15));
    *RevAt(RA(mRAPF2)) = (short)R;
    R = Sat16(((R * RR(vAPF2)) >> 15) + t);

    *outL = L;
    *outR = R;
    if (++sRevPos >= sRevSize) sRevPos = 0;
}

// ---------------------------------------------------------------- mixer (SDL audio thread)
// ---------------------------------------------------------------- мікшер (потік SDL audio)

// RRJ_SPULOG: once a second, the voices that are playing: number:address*envelope*volume@pitch
// RRJ_SPULOG: раз на секунду голоси, що звучать: номер:адреса*обвідна*гучність@висота
static void LogVoices(int frames) {
    static int left;
    char line[NVOICE * 48];
    int i, n = 0;
    if ((left -= frames) > 0) return;
    left = OUT_HZ;
    line[0] = 0;
    for (i = 0; i < NVOICE; i++) {
        const Voice* v = &sV[i];
        if (v->phase == ENV_OFF) continue;
        n += snprintf(line + n, sizeof(line) - n, " %d:%X*%X*%d/%d@%X", i, v->start, v->level, v->volL, v->volR, v->pitch);
    }
    fprintf(stderr, "SPU: master %d/%d mute %d voices%s\n", sMvolL, sMvolR, sMute, line);
}

static void SDLCALL Mix(void* user, Uint8* stream, int len) {
    short* out = (short*)stream;
    int frames = len / 4, f, i;
    static int sHeld; // how many frames the voices have been paused for / скільки кадрів голоси вже стоять на паузі
    (void)user;
    // an SPU interrupt is waiting for the game: pause the voices (for at most 0.5 s, in case the handler never runs)
    // переривання SPU чекає на гру: зупиняємо голоси (не довше ніж на 0,5 с — на випадок, якщо обробник так
    // і не виконається)
    if (SDL_AtomicGet(&sSpuBusy) == 0) {
        sHeld = 0;
    } else if (sHeld < OUT_HZ / 2) {
        sHeld += frames;
        memset(stream, 0, len);
        if (sWav) fwrite(stream, 1, len, sWav);
        return;
    }
    // the voices playing at the start of the block, in order: none can start during it (keys are set by the game under
    // the device lock, which SDL holds for the whole callback); one that ends inside the block is still skipped below
    // голоси, що звучать на початку блоку, по порядку: жоден не може почати звучати посеред нього (клавіші гра ставить
    // під замком пристрою, який SDL тримає на весь виклик); той, що замовк усередині блоку, нижче так само пропускаємо
    int act[NVOICE], nAct = 0, k;
    for (i = 0; i < NVOICE; i++)
        if (sV[i].phase != ENV_OFF) act[nAct++] = i;
    if (sLog) LogVoices(frames);
    for (f = 0; f < frames; f++) {
        int L = 0, R = 0, rL = 0, rR = 0;
        static int sPrevL, sPrevR, sOutL, sOutR, sOdd;
        for (k = 0; k < nAct; k++) {
            Voice* v = &sV[act[k]];
            int s, p, vl, vr;
            i = act[k];
            if (v->phase == ENV_OFF) continue;
            s = v->buf[v->idx];
            s = (s * v->level) >> 15;
            vl = (s * v->volL) >> 14;
            vr = (s * v->volR) >> 14;
            L += vl;
            R += vr;
            if (sRevVoices & (1u << i)) {
                rL += vl;
                rR += vr;
            }
            EnvTick(v);
            p = v->pitch > 0x3FFF ? 0x3FFF : v->pitch;
            v->counter += p;
            while (v->counter >= 0x1000) {
                v->counter -= 0x1000;
                if (++v->idx >= 28) {
                    v->idx = 0;
                    NextBlock(v);
                }
            }
        }
        // the reverb unit runs at 22050 Hz: its input is the average of two samples, and each output value lasts
        // for two samples
        // блок реверберації працює на 22050 Гц: на вхід подаємо середнє двох семплів, а кожне вихідне значення
        // триває два семпли
        if (sRevOn && sRevMode != 0) {
            if (sOdd) {
                int oL, oR;
                RevStep(Sat16((sPrevL + rL) >> 1), Sat16((sPrevR + rR) >> 1), &oL, &oR);
                sOutL = (oL * sRevDepthL) >> 15;
                sOutR = (oR * sRevDepthR) >> 15;
            }
            sPrevL = rL;
            sPrevR = rR;
            sOdd ^= 1;
            L += sOutL;
            R += sOutR;
        }
        // 64-bit: the sum of 24 voices times the master volume does not fit in 32 bits
        // 64 біти: сума 24 голосів, помножена на загальну гучність, не вміщується в 32 біти
        L = (int)(((long long)L * sMvolL) >> 14);
        R = (int)(((long long)R * sMvolR) >> 14);
        if (sMute) L = R = 0;
        if (L > 32767) L = 32767;
        if (L < -32768) L = -32768;
        if (R > 32767) R = 32767;
        if (R < -32768) R = -32768;
        out[f * 2] = (short)L;
        out[f * 2 + 1] = (short)R;
    }
    if (sWav) fwrite(stream, 1, len, sWav);
}

// ---------------------------------------------------------------- libspu

void SpuInit(void) {
    SDL_AudioSpec want, have;
    if (sDev) return;
    sLog = getenv("RRJ_SPULOG") != NULL ? (atoi(getenv("RRJ_SPULOG")) > 1 ? 2 : 1) : 0; // 2: also every write to the sound RAM / 2: ще й кожен запис у звукову RAM
    if (getenv("RRJ_WAV")) sWav = fopen(getenv("RRJ_WAV"), "wb");
    memset(sV, 0, sizeof(sV));
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SPU: SDL audio: %s\n", SDL_GetError());
        return;
    }
    memset(&want, 0, sizeof(want));
    want.freq = OUT_HZ;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = (Uint16)Plat_AudioSamples();
    want.callback = Mix;
    sDev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!sDev) {
        // no output device: the dummy driver still runs the mixer, so SPU interrupts and the music stream keep working
        // немає пристрою виведення: драйвер dummy однаково викликає мікшер, тож переривання SPU й потік музики
        // працюють далі
        fprintf(stderr, "SPU: SDL_OpenAudioDevice: %s, using the dummy driver (no sound)\n", SDL_GetError());
        SDL_AudioQuit();
        if (SDL_AudioInit("dummy") == 0) sDev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (!sDev) {
            fprintf(stderr, "SPU: dummy audio: %s\n", SDL_GetError());
            return;
        }
    }
    SDL_PauseAudioDevice(sDev, 0);
    fprintf(stderr, "SPU: mixer %d Hz, buffer %d\n", have.freq, have.samples);
}

// The settings menu stops the sound while the game stands still (the voices would keep looping)
// Меню налаштувань зупиняє звук, поки гра стоїть (інакше голоси й далі звучали б по колу)
void SpuMix_Pause(int on) {
    if (sDev) SDL_PauseAudioDevice(sDev, on);
}

void SpuQuit(void) {
    if (sDev) SDL_CloseAudioDevice(sDev);
    sDev = 0;
}

void SpuStart(void) {
    SpuInit();
}

unsigned int SpuSetTransferStartAddr(unsigned int addr) {
    if (addr >= RAM_SIZE) return 0;
    sXferAddr = addr;
    return addr;
}

unsigned int SpuWrite(unsigned char* addr, unsigned int size) {
    unsigned int n = size;
    if (sXferAddr + n > RAM_SIZE) n = RAM_SIZE - sXferAddr;
    if (sLog > 1) fprintf(stderr, "SPU: write %X..%X\n", sXferAddr, sXferAddr + n);
    memcpy(sRam + sXferAddr, addr, n);
    sXferAddr += n;
    // on the PS1 the DMA reports the end of a transfer with an interrupt, so the callback runs after SpuWrite returns
    // на PS1 DMA повідомляє про кінець передачі перериванням, тож функція зворотного виклику виконується вже
    // після повернення зі SpuWrite
    if (sXferCb) RaiseSpuIrq(RunXferCb);
    return size;
}

unsigned int SpuRead(unsigned char* addr, unsigned int size) {
    unsigned int n = size;
    if (sXferAddr + n > RAM_SIZE) n = RAM_SIZE - sXferAddr;
    memcpy(addr, sRam + sXferAddr, n);
    sXferAddr += n;
    if (sXferCb) RaiseSpuIrq(RunXferCb);
    return size;
}

int SpuSetTransferMode(int mode) {
    return mode == 0 ? 0 : 1;
}
int SpuIsTransferCompleted(int flag) {
    (void)flag;
    return 1;
}
SpuCb SpuSetTransferCallback(SpuCb f) {
    SpuCb o = sXferCb;
    sXferCb = f;
    return o;
}

static unsigned short ComposeAdsr1(const SpuVoiceAttr* a, unsigned short r) {
    if (a->mask & (1 << 8)) r = (r & 0x7FFF) | (a->a_mode == 5 ? 0x8000 : 0);
    if (a->mask & (1 << 11)) r = (r & ~0x7F00) | ((a->ar & 0x7F) << 8);
    if (a->mask & (1 << 12)) r = (r & ~0x00F0) | ((a->dr & 0xF) << 4);
    if (a->mask & (1 << 15)) r = (r & ~0x000F) | (a->sl & 0xF);
    return r;
}

static unsigned short ComposeAdsr2(const SpuVoiceAttr* a, unsigned short r) {
    if (a->mask & (1 << 9)) {
        int m = a->s_mode, bits = 0;
        if (m == 3 || m == 4) bits = 0x4000; // linear decrease / лінійне зменшення
        else if (m == 5 || m == 6) bits = 0x8000; // exponential increase / експоненційне зростання
        else if (m == 7) bits = 0xC000; // exponential decrease / експоненційне зменшення
        r = (r & 0x3FFF) | bits;
    }
    if (a->mask & (1 << 13)) r = (r & ~0x1FC0) | ((a->sr & 0x7F) << 6);
    if (a->mask & (1 << 10)) r = (r & ~0x0020) | (a->r_mode == 7 ? 0x20 : 0);
    if (a->mask & (1 << 14)) r = (r & ~0x001F) | (a->rr & 0x1F);
    return r;
}

static int NoteToPitch(int note, int sampleNote) {
    // a PsyQ note and "sample note" hold semitones in the high byte and a fraction of a semitone in the low byte
    // нота й «нота семпла» PsyQ містять півтони в старшому байті й частку півтону в молодшому
    double d = ((note >> 8) - (sampleNote >> 8)) + ((note & 0xFF) - (sampleNote & 0xFF)) / 128.0;
    double p = 4096.0 * SDL_pow(2.0, d / 12.0);
    return p > 0x3FFF ? 0x3FFF : (int)p;
}

void SpuSetVoiceAttr(SpuVoiceAttr* a) {
    unsigned int m = a->mask ? a->mask : 0xFFFFFFFF;
    int i;
    Lock();
    for (i = 0; i < NVOICE; i++) {
        Voice* v = &sV[i];
        if (!(a->voice & (1u << i))) continue;
        if (m & 1) v->volL = a->volume.left;
        if (m & 2) v->volR = a->volume.right;
        if (m & 0x10) v->pitch = a->pitch;
        if (m & 0x20) v->pitch = (unsigned short)NoteToPitch(a->note, a->sample_note);
        if (m & 0x80) v->start = a->addr & (RAM_SIZE - 8);
        if (m & 0x10000) v->loop = a->loop_addr & (RAM_SIZE - 8);
        if (m & 0x20000) v->adsr1 = a->adsr1;
        if (m & 0x40000) v->adsr2 = a->adsr2;
        if (a->mask) {
            v->adsr1 = ComposeAdsr1(a, v->adsr1);
            v->adsr2 = ComposeAdsr2(a, v->adsr2);
        }
    }
    Unlock();
}

// For the key-on log: a hash of the first 64 bytes of the sample (0 — the sound RAM there is empty)
// Для журналу key on: хеш перших 64 байтів семпла (0 — звукова RAM там порожня)
static unsigned int RamHash(unsigned int a) {
    unsigned int h = 0, i;
    for (i = 0; i < 64 && a + i < RAM_SIZE; i++) h = h * 31 + sRam[a + i];
    return h;
}

static void KeyOn(Voice* v) {
    v->cur = v->start;
    v->loop = v->start;
    v->s1 = v->s2 = 0;
    v->idx = 0;
    v->counter = 0;
    v->level = 0;
    v->envCnt = 0;
    v->phase = ENV_ATTACK;
    v->keyed = 1;
    DecodeBlock(v);
}

void SpuSetKey(int on, unsigned int bits) {
    int i;
    Lock();
    for (i = 0; i < NVOICE; i++) {
        Voice* v = &sV[i];
        if (!(bits & (1u << i))) continue;
        if (on) {
            KeyOn(v);
            if (sLog) fprintf(stderr, "SPU: key on %d addr %X data %08X pitch %X vol %d/%d adsr %04X %04X\n", i, v->start,
                              RamHash(v->start), v->pitch,
                              v->volL, v->volR, v->adsr1, v->adsr2);
        } else {
            v->keyed = 0;
            if (v->phase != ENV_OFF) {
                v->phase = ENV_RELEASE;
                v->envCnt = 0;
            }
        }
    }
    Unlock();
}

void SpuSetKeyOnWithAttr(SpuVoiceAttr* a) {
    SpuSetVoiceAttr(a);
    SpuSetKey(1, a->voice);
}

static int KeyStatus(int i) {
    Voice* v = &sV[i];
    int env = v->phase != ENV_OFF && v->level > 0;
    if (v->keyed) return env ? 1 : 3;
    return env ? 2 : 0;
}

int SpuGetKeyStatus(unsigned int bit) {
    int i;
    for (i = 0; i < NVOICE; i++) {
        if (bit & (1u << i)) return KeyStatus(i);
    }
    return -1;
}

void SpuGetAllKeysStatus(char* st) {
    int i;
    for (i = 0; i < NVOICE; i++) st[i] = (char)KeyStatus(i);
}

void SpuGetVoiceVolume(int n, short* l, short* r) {
    *l = sV[n].volL;
    *r = sV[n].volR;
}
void SpuGetVoicePitch(int n, unsigned short* p) {
    *p = sV[n].pitch;
}
void SpuSetVoiceVolume(int n, short l, short r) {
    sV[n].volL = l;
    sV[n].volR = r;
}
void SpuSetVoicePitch(int n, unsigned short p) {
    sV[n].pitch = p;
}
void SpuSetVoiceStartAddr(int n, unsigned int a) {
    sV[n].start = a & (RAM_SIZE - 8);
}
void SpuSetVoiceAR(int n, unsigned short x) { sV[n].adsr1 = (sV[n].adsr1 & ~0x7F00) | ((x & 0x7F) << 8); }
void SpuSetVoiceDR(int n, unsigned short x) { sV[n].adsr1 = (sV[n].adsr1 & ~0xF0) | ((x & 0xF) << 4); }
void SpuSetVoiceSR(int n, unsigned short x) { sV[n].adsr2 = (sV[n].adsr2 & ~0x1FC0) | ((x & 0x7F) << 6); }
void SpuSetVoiceRR(int n, unsigned short x) { sV[n].adsr2 = (sV[n].adsr2 & ~0x1F) | (x & 0x1F); }
void SpuSetVoiceSL(int n, unsigned short x) { sV[n].adsr1 = (sV[n].adsr1 & ~0xF) | (x & 0xF); }
void SpuSetVoiceARAttr(int n, unsigned short ar, int mode) {
    SpuSetVoiceAR(n, ar);
    sV[n].adsr1 = (sV[n].adsr1 & 0x7FFF) | (mode == 5 ? 0x8000 : 0);
}
void SpuSetVoiceRRAttr(int n, unsigned short rr, int mode) {
    SpuSetVoiceRR(n, rr);
    sV[n].adsr2 = (sV[n].adsr2 & ~0x20) | (mode == 7 ? 0x20 : 0);
}
void SpuSetVoiceADSR(int n, unsigned short ar, unsigned short dr, unsigned short sr, unsigned short rr, unsigned short sl) {
    SpuSetVoiceAR(n, ar);
    SpuSetVoiceDR(n, dr);
    SpuSetVoiceSR(n, sr);
    SpuSetVoiceRR(n, rr);
    SpuSetVoiceSL(n, sl);
}

void SpuSetCommonAttr(SpuCommonAttr* a) {
    unsigned int m = a->mask ? a->mask : 0xFFFFFFFF;
    if (m & 1) sMvolL = a->mvol.left;
    if (m & 2) sMvolR = a->mvol.right;
    // the CD audio volume and mix (bits 0x40, 0x80, 0x200) are ignored: the port has no XA/CD-DA playback yet
    // гучність і мікшування CD-звуку (біти 0x40, 0x80, 0x200) ігноруємо: XA/CD-DA порт поки не відтворює
}
void SpuSetCommonMasterVolume(short l, short r) {
    sMvolL = l;
    sMvolR = r;
}
void SpuSetCommonCDMix(int m) { (void)m; }
void SpuSetCommonCDVolume(short l, short r) {
    (void)l;
    (void)r;
}
void SpuSetCommonCDReverb(int x) { (void)x; }
int SpuSetMute(int on) {
    int o = sMute;
    sMute = on;
    return o;
}

// The SPU interrupt fires when a voice starts the block that contains the IRQ address
// Переривання SPU виникає, коли голос починає блок, у якому лежить адреса IRQ
int SpuSetIRQ(int on) {
    Lock();
    sIrqOn = on == 1 || on == 3; // SPU_ON, SPU_RESET
    Unlock();
    return on;
}
unsigned int SpuSetIRQAddr(unsigned int a) {
    Lock();
    sIrqAddr = a & (RAM_SIZE - 8);
    Unlock();
    return a;
}
SpuCb SpuSetIRQCallback(SpuCb f) {
    SpuCb o = sIrqCb;
    sIrqCb = f;
    return o;
}

int SpuSetReverb(int on) { return sRevOn = on; }
int SpuGetReverb(void) { return sRevOn; }
int SpuSetReverbModeParam(SpuReverbAttr* a) {
    // mask 0 — all fields; bit 1 — mode, 2/4 — depth L/R
    // маска 0 — усі поля; біт 1 — режим, 2/4 — глибина L/R
    if (a->mask == 0 || (a->mask & 1)) {
        int m = a->mode & 0xFF;
        if (m < 0 || m > 9) m = 0;
        Lock();
        sRevMode = m;
        sRevSize = (RAM_SIZE - s_reverbWorkAreas[m] * 8) / 2;
        if (sRevSize <= 0 || sRevSize > RAM_SIZE / 2) sRevSize = 2;
        memset(sRevBuf, 0, sRevSize * sizeof(sRevBuf[0])); // only the ring in use (RevAt never leaves it) / лише кільце, що використовується (RevAt за нього не виходить)
        sRevPos = 0;
        Unlock();
    }
    if (a->mask == 0 || (a->mask & 2)) sRevDepthL = a->depth.left;
    if (a->mask == 0 || (a->mask & 4)) sRevDepthR = a->depth.right;
    return 0;
}
void SpuGetReverbModeParam(SpuReverbAttr* a) {
    memset(a, 0, sizeof(*a));
    a->mode = sRevMode;
    a->depth.left = sRevDepthL;
    a->depth.right = sRevDepthR;
}
int SpuSetReverbDepth(SpuReverbAttr* a) {
    if (a->mask == 0 || (a->mask & 2)) sRevDepthL = a->depth.left;
    if (a->mask == 0 || (a->mask & 4)) sRevDepthR = a->depth.right;
    return 0;
}
int SpuReserveReverbWorkArea(int on) { return on; }
int SpuIsReverbWorkAreaReserved(int on) { (void)on; return 0; }
unsigned int SpuSetReverbVoice(int on, unsigned int bits) {
    if (on) sRevVoices |= bits;
    else sRevVoices &= ~bits;
    return sRevVoices;
}
unsigned int SpuGetReverbVoice(void) { return sRevVoices; }
int SpuClearReverbWorkArea(int mode) { (void)mode; return 0; }
int SpuSetReverbModeType(int mode) { (void)mode; return 0; }
void SpuSetReverbModeDepth(short l, short r) { sRevDepthL = l; sRevDepthR = r; }
unsigned int SpuFlush(unsigned int ev) { (void)ev; return 0; }
int SpuReadDecodedData(void* d, int flag) { (void)d; (void)flag; return 0; }

// SPU RAM allocation as in PsyQ: a table of at most num blocks; a request gets the first free gap that is large
// enough, searching from the end of the system area (0x1010)
// Виділення SPU RAM, як у PsyQ: таблиця щонайбільше на num блоків; запит отримує перший достатньо великий
// вільний проміжок, пошук починається від кінця системної області (0x1010)
#define MALLOC_MAX 64
static struct { unsigned int addr, size; } sBlk[MALLOC_MAX];
static int sBlkNum, sBlkMax = MALLOC_MAX;

int SpuInitMalloc(int num, char* top) {
    (void)top;
    sBlkNum = 0;
    sBlkMax = num < MALLOC_MAX ? num : MALLOC_MAX;
    return num;
}

int SpuMallocWithStartAddr(unsigned int addr, int size) {
    int i, j;
    size = (size + 15) & ~15;
    for (i = 0; i < sBlkNum; i++) {
        if (addr < sBlk[i].addr + sBlk[i].size && sBlk[i].addr < addr + size) return -1;
    }
    if (sBlkNum >= sBlkMax || addr + size > RAM_SIZE) return -1;
    for (i = 0; i < sBlkNum && sBlk[i].addr < addr; i++) {
    }
    for (j = sBlkNum; j > i; j--) sBlk[j] = sBlk[j - 1];
    sBlk[i].addr = addr;
    sBlk[i].size = size;
    sBlkNum++;
    return addr;
}

int SpuMalloc(int size) {
    unsigned int at = 0x1010;
    int i;
    size = (size + 15) & ~15;
    for (i = 0; i <= sBlkNum; i++) {
        unsigned int end = i < sBlkNum ? sBlk[i].addr : RAM_SIZE;
        if (at + size <= end) return SpuMallocWithStartAddr(at, size);
        if (i < sBlkNum) at = sBlk[i].addr + sBlk[i].size;
    }
    if (sLog) fprintf(stderr, "SPU: SpuMalloc(%d) - out of space\n", size);
    return -1;
}

void SpuFree(unsigned int addr) {
    int i;
    for (i = 0; i < sBlkNum; i++) {
        if (sBlk[i].addr == addr) {
            memmove(&sBlk[i], &sBlk[i + 1], (sBlkNum - i - 1) * sizeof(sBlk[0]));
            sBlkNum--;
            return;
        }
    }
}
