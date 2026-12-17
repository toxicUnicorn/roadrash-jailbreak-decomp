// PC port: PsyQ functions missing from PsyCross, C versions of the game's hand-written assembly GTE functions
// (asm/gte_asm.s), and trampolines for calls that the EXE makes by address into overlay or PsyQ code. The game's
// headers are not included here (their types conflict with PsyCross), so pointers are passed as void*.
// ПК-порт: функції PsyQ, яких немає в PsyCross, версії на C для GTE-функцій гри, написаних вручну на асемблері
// (asm/gte_asm.s), і проміжні функції для викликів, які EXE робить за адресою в код оверлеїв чи PsyQ. Заголовків гри
// тут не підключаємо (їхні типи конфліктують із PsyCross), тож покажчики передаємо як void*.
#include <math.h>
#include <string.h>

#include "gte_pc.h"
#include "port.h"

typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef unsigned char u8;
typedef signed long long s64;
typedef unsigned long long u64;

// ---------------------------------------------------------------- hand-written assembly functions of asm/gte_asm.s
// ---------------------------------------------------------------- функції з asm/gte_asm.s, написані вручну

// Fix_Div (80010028): unsigned a / b in 16.16 fixed point, computed through the reciprocal 0x80000000 / (b >> 1).
// The R3000 divu instruction does not trap on a zero divisor: it yields quotient 0xFFFFFFFF and remainder equal
// to the dividend. On x86 dividing by zero raises an exception, so DivU returns the R3000 result explicitly.
// Fix_Div (80010028): беззнакове a / b у форматі 16.16, обчислене через обернене значення 0x80000000 / (b >> 1).
// Інструкція divu на R3000 у разі нульового дільника не спричиняє винятку: частка дорівнює 0xFFFFFFFF, а остача —
// діленому. На x86 ділення на нуль — це виняток, тож DivU явно повертає результат R3000.
static u32 DivU(u32 a, u32 b) { return b != 0 ? a / b : 0xFFFFFFFFu; }
static u32 ModU(u32 a, u32 b) { return b != 0 ? a % b : a; }

s32 Fix_Div(s32 a, s32 b) {
    u32 q = DivU(0x80000000u, (u32)b >> 1);
    u64 r = (u64)(u32)a * q;
    return (s32)(((u32)r >> 16) | ((u32)(r >> 32) << 16));
}

// (a × b) >> 16 truncated to 32 bits, as the original computes it from the mfhi/mflo pair
// (a × b) >> 16, обрізане до 32 бітів, — так оригінал обчислює його з пари mfhi/mflo
static s32 Fm16(s32 a, s32 b) {
    s64 r = (s64)a * b;
    return (s32)(((u32)r >> 16) | ((u32)(r >> 32) << 16));
}

// func_8001005C: rotation matrix (s16 4.12, 3×3) from quaternion q (x, y, z, w in 16.16), normalized by |q|²
// func_8001005C: матриця обертання (s16 4.12, 3×3) з кватерніона q (x, y, z, w у 16.16), з нормуванням на |q|²
void func_8001005C(s32 outp, s32* q) {
    s16* m = (s16*)(size_t)(u32)outp;
    s32 x = q[0], y = q[1], z = q[2], w = q[3];
    u32 n = (u32)(Fm16(x, x) + Fm16(y, y) + Fm16(z, z) + Fm16(w, w));
    u32 hi = DivU(0x20000u, n);
    u32 lo = DivU(ModU(0x20000u, n) << 16, n);
    s32 s = (s32)((hi << 16) | (lo & 0xFFFF));
    s32 xs = Fm16(x, s), ys = Fm16(y, s), zs = Fm16(z, s);
    s32 wx = Fm16(w, xs), yz = Fm16(y, zs);
    s32 xx = Fm16(x, xs), yy = Fm16(y, ys), zz = Fm16(z, zs);
    s32 wz = Fm16(w, zs), xy = Fm16(x, ys), wy = Fm16(w, ys), xz = Fm16(x, zs);

    m[7] = (wx + yz) >> 4;
    m[5] = (yz - wx) >> 4;
    m[0] = (0x10000 - (yy + zz)) >> 4;
    m[4] = (0x10000 - (xx + zz)) >> 4;
    m[8] = (0x10000 - (xx + yy)) >> 4;
    m[1] = (xy - wz) >> 4;
    m[3] = (xy + wz) >> 4;
    m[2] = (xz + wy) >> 4;
    m[6] = (xz - wy) >> 4;
}

// func_800102A4: out is a 16×16 block of u16 (a row is 0x20 bytes); hdr is 8 bytes holding one nibble n per row
// (the high nibble is for row 2i, the low one for row 2i + 1). If n ≠ 0, the last n + 1 elements of the row
// (indices 15 - n .. 15) are zeroed
// func_800102A4: out — блок 16×16 значень u16 (рядок займає 0x20 байтів); hdr — 8 байтів, у яких на кожен рядок
// припадає один півбайт n (старший півбайт — для рядка 2i, молодший — для рядка 2i + 1). Якщо n ≠ 0, останні
// n + 1 елементів рядка (індекси 15 - n .. 15) обнуляє
void func_800102A4(u8* out, u8* hdr) {
    s32 i, j, n;

    for (i = 0; i < 16; i++) {
        n = (hdr[i >> 1] >> ((i & 1) ? 0 : 4)) & 0xF;
        if (n != 0) {
            u16* row = (u16*)(out + i * 0x20);
            for (j = 15 - n; j < 16; j++) {
                row[j] = 0;
            }
        }
    }
}

static void SetRotTrans8(const u32* m) {
    s32 i;
    for (i = 0; i < 8; i++) {
        CTC2(m[i], i);
    }
}

// func_8001034C: RTPS for n vertices (SVECTOR) by matrix m (rotation + translation); out — 16 bytes per vertex
// (MAC3 at +8), sxy — SXY2, fl — clip flags: 0x20 z < 0x400, 0x10 z < 0x28, 8 y > 0xF0, 2 x < 0, 1 x > 0x180
// func_8001034C: RTPS для n вершин (SVECTOR) матрицею m (обертання + зсув); out — по 16 байтів на вершину (MAC3
// за +8), sxy — SXY2, fl — прапорці відсікання: 0x20 z < 0x400, 0x10 z < 0x28, 8 y > 0xF0, 2 x < 0, 1 x > 0x180
void func_8001034C(u32* m, s32 n, u32* v, u8* out, u32* sxy, u8* fl) {
    s32 i, z, x, y, f;

    if (n == 0) {
        return;
    }
    SetRotTrans8(m);
    for (i = 0; i < n; i++) {
        MTC2(v[i * 2], 0);
        MTC2(v[i * 2 + 1], 1);
        doCOP2(0x0180001);
        z = (s32)MFC2(27);
        sxy[i] = MFC2(14);
        Prec_Store(&sxy[i], 2); // the "wobble fix" (gte_pc.h) / «wobble fix» (gte_pc.h)
        *(s32*)(out + i * 16 + 8) = z;
        x = (s16)sxy[i];
        y = (s32)sxy[i] >> 16;
        f = ((z < 0x400) << 5) | ((z < 0x28) << 4) | ((0xF0 < y) << 3);
        f |= (0x180u < (u32)x) + ((u32)x >> 31);
        fl[i] = (u8)f;
    }
}

// func_800104C8: the same as func_8001034C, but without the clip flags
// func_800104C8: те саме, що func_8001034C, але без прапорців відсікання
void func_800104C8(u32* m, s32 n, u32* v, u8* out, u32* sxy) {
    s32 i;

    if (n == 0) {
        return;
    }
    SetRotTrans8(m);
    for (i = 0; i < n; i++) {
        MTC2(v[i * 2], 0);
        MTC2(v[i * 2 + 1], 1);
        doCOP2(0x0180001);
        sxy[i] = MFC2(14);
        Prec_Store(&sxy[i], 2); // the "wobble fix" (gte_pc.h) / «wobble fix» (gte_pc.h)
        *(s32*)(out + i * 16 + 8) = (s32)MFC2(27);
    }
}

// func_8001064C: copies the GTE rotation matrix and translation (control registers 0..7) into the light matrix
// and background colour (control registers 8..15), then zeroes the rotation matrix and IR
// func_8001064C: копіює матрицю обертання й зсув GTE (керувальні регістри 0..7) у матрицю світла й фоновий
// колір (керувальні регістри 8..15), після чого обнуляє матрицю обертання та IR
void func_8001064C(void) {
    s32 i;
    u32 r[8];

    for (i = 0; i < 8; i++) {
        r[i] = CFC2(i);
    }
    for (i = 0; i < 8; i++) {
        CTC2(r[i], 8 + i);
    }
    for (i = 0; i < 5; i++) {
        CTC2(0, i);
    }
    MTC2(0, 9);
    MTC2(0, 10);
    MTC2(0, 11);
}

// func_800106DC: out = m × v (m is s16 4.12 stored row by row; v and out are s32); every product is shifted
// right by 12 on its own, before the products are summed
// func_800106DC: out = m × v (m — s16 у форматі 4.12, записана рядок за рядком; v і out — s32); кожен добуток
// зсуваємо на 12 бітів праворуч окремо, ще до додавання
void func_800106DC(s32* v, s32* out, void* mp) {
    s16* m = (s16*)mp;
    s32 r;

    for (r = 0; r < 3; r++) {
        out[r] = ((m[r * 3] * v[0]) >> 12) + ((m[r * 3 + 1] * v[1]) >> 12) + ((m[r * 3 + 2] * v[2]) >> 12);
    }
}

// ---------------------------------------------------------------- PsyQ functions that PsyCross lacks
// ---------------------------------------------------------------- функції PsyQ, яких немає в PsyCross

// "Interrupts disabled" means holding the PortIrq lock (port/src/cd_pc.c); the threads that emulate interrupts
// (the CD drive thread and others) hold it while they call the game's callbacks
// «Переривання вимкнено» означає, що взято замок PortIrq (port/src/cd_pc.c); потоки, які імітують переривання
// (потік приводу CD та інші), тримають його, поки викликають функції зворотного виклику гри
void PsyQ_EnterCriticalSection(void) { // the game's EnterCriticalSection (include/common.h) / EnterCriticalSection гри (include/common.h)
    PortIrq_Lock();
}
void PsyQ_ExitCriticalSection(void) {
    PortIrq_Unlock();
}
void DisableInterrupts(void) {
    PortIrq_Lock();
}
void EnableInterrupts(void) {
    PortIrq_Unlock();
}

void bzero(void* p, size_t n) {
    memset(p, 0, n);
}

// PsyQ matrix: s16 m[3][3], s32 t[3] (with alignment)
// Матриця PsyQ: s16 m[3][3], s32 t[3] (з вирівнюванням)
typedef struct {
    s16 m[3][3];
    s32 t[3];
} PcMat;

PcMat* TransposeMatrix(PcMat* src, PcMat* dst) {
    s32 i, j;
    s16 tmp[3][3];

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            tmp[i][j] = src->m[j][i];
        }
    }
    memcpy(dst->m, tmp, sizeof(tmp));
    return dst;
}

// √x in 20.12
// √x у 20.12
s32 SquareRoot12(s32 x) {
    if (x <= 0) {
        return 0;
    }
    return (s32)sqrt((double)x * 4096.0);
}

// Four vertices: RTPT for the first three, RTPS for the fourth, AVSZ4; returns OTZ
// Чотири вершини: RTPT для перших трьох, RTPS для четвертої, AVSZ4; повертає OTZ
s32 RotAverage4(void* v0, void* v1, void* v2, void* v3, s32* sxy0, s32* sxy1, s32* sxy2, s32* sxy3, s32* p, s32* flag) {
    gte_ldv3(v0, v1, v2);
    gte_rtpt();
    gte_stsxy3(sxy0, sxy1, sxy2);
    gte_ldv0(v3);
    gte_rtps();
    gte_stsxy(sxy3);
    *p = (s32)MFC2(8);
    *flag = (s32)CFC2(31);
    gte_avsz4();
    return (s32)MFC2(7);
}

// Builds a DR_OFFSET primitive: a tag with length 2, the GP0 command E5 (drawing offset) and a zero word
// Будує примітив DR_OFFSET: тег із довжиною 2, команда GP0 E5 (зміщення малювання) і нульове слово
void SetDrawOffset(u32* p, u16* ofs) {
    ((u8*)p)[3] = 2;
    p[1] = 0xE5000000u | ((ofs[1] & 0x7FF) << 11) | (ofs[0] & 0x7FF);
    p[2] = 0;
}

// TIM file: a header (0x10, flags); if flag 8 is set, a palette block follows; then comes the image block. Each
// block is: length, x, y, w, h, data
// Файл TIM: заголовок (0x10, прапорці); якщо є прапорець 8, далі йде блок палітри; за ним — блок зображення.
// Кожен блок — це довжина, x, y, w, h і дані
typedef struct {
    u32 mode;
    void* crect;
    u32* caddr;
    void* prect;
    u32* paddr;
} PcTim;

static u32* sTimPtr;

s32 OpenTIM(u32* addr) {
    sTimPtr = addr;
    return 0;
}

PcTim* ReadTIM(PcTim* img) {
    u32* p = sTimPtr;

    if (p == NULL || (p[0] & 0xFF) != 0x10) {
        return NULL;
    }
    img->mode = p[1];
    p += 2;
    if (img->mode & 8) {
        img->crect = p + 1;
        img->caddr = p + 3;
        p += p[0] / 4;
    } else {
        img->crect = NULL;
        img->caddr = NULL;
    }
    img->prect = p + 1;
    img->paddr = p + 3;
    p += p[0] / 4;
    sTimPtr = p;
    return img;
}

s32 SpuGetTransferMode(void) {
    return 0;
}

void SpuSetVoiceAttr(void* attr);
void SpuNSetVoiceAttr(s32 voice, u32* attr) {
    // PsyQ: sets the attributes of the single voice number `voice`; the voice mask (the first field of
    // SpuVoiceAttr) is filled in here
    // PsyQ: задає атрибути одного голосу з номером voice; маску голосів (перше поле SpuVoiceAttr) заповнюємо тут
    attr[0] = 1u << voice;
    SpuSetVoiceAttr(attr);
}

s32 SpuSetPitchLFOVoice(s32 on, u32 voices) {
    return 0;
}

void SpuStart(void);

// In PsyQ SsUtReverbOff calls _SpuInit (SPU initialization); in the port the mixer (spu_mix.c) is started by
// SpuStart, so we call that instead
// У PsyQ SsUtReverbOff викликає _SpuInit (ініціалізацію SPU); у порті мікшер (spu_mix.c) запускає SpuStart, тож
// викликаємо її
void SsUtReverbOff(void) {
    SpuStart();
}

// ---------------------------------------------------------------- calls the EXE makes by address into overlay and
// PsyQ functions
// ---------------------------------------------------------------- виклики, які EXE робить за адресами функцій
// оверлеїв і PsyQ

int* CdIntToPos(int i, void* p);
void DecDCTReset(int mode);
void MenuFont_Upload(signed char slot);
void Mat_Transpose(void* a, void* b);
void Objs_CullForView(s32 i);

// 80046664 is CdIntToPos (splat did not split it off: it treats the address as the middle of func_8004664C)
// 80046664 — це CdIntToPos (splat її не відокремив: для нього ця адреса — середина func_8004664C)
void func_80046664(s32 a, s32 b) {
    CdIntToPos(a, (void*)(size_t)(u32)b);
}

// 8004D7B4 is DecDCTReset (splat has it inside func_8004D780).
// In mode 0 the PsyQ version calls ResetCallback(), which does nothing after the first initialization, so the
// MDEC callbacks stay installed (the game needs Movie_DecodeCb for the next videos). DecDCTReset(0) in PsyCross
// clears them, so here we reset only the decoder state
// 8004D7B4 — це DecDCTReset (у splat вона всередині func_8004D780).
// У режимі 0 версія з PsyQ викликає ResetCallback(), яка після першої ініціалізації нічого не робить, тож
// функції зворотного виклику MDEC лишаються встановленими (Movie_DecodeCb потрібна грі для наступних роликів).
// DecDCTReset(0) у PsyCross їх скидає, тому тут скидаємо лише стан декодера
void func_8004D7B4(s32 a) {
    DecDCTReset(1);
}

// 80066188 is MenuFont_Upload of overlay F (Font_Load of overlay I calls it by its address in F)
// 80066188 — це MenuFont_Upload з оверлею F (Font_Load з оверлею I викликає її за адресою у F)
void func_80066188(signed char slot) {
    MenuFont_Upload(slot);
}

// 80070F9C is Mat_Transpose of overlay G (called by vecmath.c, which is part of the EXE)
// 80070F9C — це Mat_Transpose з оверлею G (її викликає vecmath.c, що входить до EXE)
void func_80070F9C(void* src, void* m) {
    Mat_Transpose(src, m);
}

// 8008D56C is Objs_CullForView of overlay G (called by main.c)
// 8008D56C — це Objs_CullForView з оверлею G (її викликає main.c)
void func_8008D56C(s32 i) {
    Objs_CullForView(i);
}
