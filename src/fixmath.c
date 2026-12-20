#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

u32 gRandSeed; // random number generator state / стан генератора випадкових чисел

// Linear congruential generator (constants from Numerical Recipes)
// Лінійний конгруентний генератор (константи з Numerical Recipes)
u32 Rand_Next(void) {
    return gRandSeed = gRandSeed * 0x19660D + 0x3C6EF35F;
}

// Sets the state of the random generator
// Задає стан генератора випадкових чисел
void Rand_Seed(u32 seed) {
    gRandSeed = seed;
}

// Multiplication of 16.16 numbers with a 64-bit result
// Множення чисел 16.16 з 64-бітним результатом
s64 Fix_Mul64(s32 a, s32 b) {
    return ((s64)a * b) >> 16;
}

// Approximate vector length: max + (sum of the other two) * 3/8 - max/16
// Наближена довжина вектора: max + (сума двох інших) * 3/8 - max/16
s32 Vec_ApproxLen(s32 x, s32 y, s32 z) {
    s32 s;

    x = ABS(x);
    y = ABS(y);
    z = ABS(z);
    if (x < y) {
        x ^= y;
        y ^= x;
        x ^= y;
    }
    if (x < z) {
        x ^= z;
        z ^= x;
        x ^= z;
    }
    s = y + z;
    return x - (x >> 4) + (s >> 2) + (s >> 3);
}

// 3×3 rotation matrix (4.12) from angles rx, ry, rz (4096 per turn) into m: rows m[0..2], m[3..5], m[6..8];
// i — byte offset of the {sin, cos} entry in gSinCosTbl
// Матриця обертання 3×3 (4.12) з кутів rx, ry, rz (4096 на коло) у m: рядки m[0..2], m[3..5], m[6..8];
// i — зміщення запису {sin, cos} у gSinCosTbl у байтах
void Mat3_FromAngles(s32 rx, s32 ry, s32 rz, s16* m) {
    s32* t = gSinCosTbl;
    s32 i;
    s16* p;
    s16* q;
    s16* r;
    s32 sx;
    s32 cy;
    s32 cx;
    s32 sy;
    s32 cz;
    s32 sz;
    s32 sxsy;
    s32 czcx;
    s32 szcx;

    i = (rx & 0xFFF) << 2;
    p = (s16*)((u8*)t + i);
    i = (ry & 0xFFF) << 2;
    q = (s16*)((u8*)t + i);
    sx = p[0];
    cy = q[1];
    cx = p[1];
    sy = q[0];
    m[6] = -sy;
    m[7] = (sx * cy) >> 12;
    m[8] = (cx * cy) >> 12;
    i = (rz & 0xFFF) << 2;
    r = (s16*)((u8*)t + i);
    cz = r[1];
    sz = r[0];
    sxsy = (sx * sy) >> 12;
    czcx = (cz * cx) >> 12;
    szcx = (sz * cx) >> 12;
    m[1] = ((sxsy * cz) >> 12) - szcx;
    m[0] = (cz * cy) >> 12;
    m[2] = ((sx * sz) >> 12) + ((czcx * sy) >> 12);
    m[4] = czcx + ((sxsy * sz) >> 12);
    m[3] = (cy * sz) >> 12;
    m[5] = ((szcx * sy) >> 12) - ((sx * cz) >> 12);
}

// Sine in *a and cosine in *b of angle ang (4096 per turn), 16.16
// Синус у *a та косинус у *b кута ang (4096 на оберт), 16.16
void Trig_SinCos(s32 ang, s32* a, s32* b) {
    s32* e = &gSinCosTbl[ang & 0xFFF];
    s32 v = *e;

    *a = (s16)v << 4;
    *b = (v >> 16) << 4;
}

// Tangent of angle ang (4096 per turn), 16.16
// Тангенс кута ang (4096 на оберт), 16.16
s32 Trig_Tan(s32 ang) {
    s16* t = (s16*)gSinCosTbl;
    s32 i = ang & 0xFFF;
    s32 a = t[i << 1] << 4;
    s32 b = t[(i << 1) | 1] << 4;
    s32 r;

    if (a > 0) {
        if (b > 0) {
            r = Fix_Div(a, b);
        } else {
            r = -Fix_Div(a, -b);
        }
    } else if (b > 0) {
        r = -Fix_Div(-a, b);
    } else {
        r = Fix_Div(-a, -b);
    }
    return r;
}

extern u16 gAsinTbl[];

// Piecewise linear function from table gAsinTbl (segments halving in length up to 0x10000);
// odd, gives 0x400 for |x| > 0xFFFF
// Кусково-лінійна функція за таблицею gAsinTbl (відрізки, що вдвічі коротшають до 0x10000);
// непарна, для |x| > 0xFFFF дає 0x400
s32 Fix_ArcSin(s32 x) {
    s32 neg;
    s32 lo;
    s32 sh;
    s32 i;
    s32 d;
    s32 r;
    u16* t;
    s32 a;

    neg = 0;
    if (x < 0) {
        neg = 1;
        x = -x;
    }
    if (x > 0xFFFF) {
        r = 0x400;
    } else {
        // Segment x falls into: [0x8000, 0xFFF8) is split into octaves, each half as long, 4 nodes each
        // Відрізок, у який потрапив x: [0x8000, 0xFFF8) ділиться на октави, кожна вдвічі коротша, по 4 вузли
        lo = 0xFFF8;
        i = 0;
        if (x < lo) {
            lo = 0x8000;
            sh = 15;
            while (x >= lo) {
                sh--;
                lo += 1 << sh;
                i += 4;
            }
            lo -= 1 << sh;
            sh -= 2;
        } else {
            i = 0x34;
            sh = 0;
        }
        d = (x - lo) >> sh;
        lo += d << sh;
        i += d;
        // Linear interpolation between adjacent table nodes
        // Лінійна інтерполяція між сусідніми вузлами таблиці
        t = &gAsinTbl[i];
        a = t[0];
        d = x - lo;
        r = ((d * (t[1] - a)) >> sh) + 8;
        r += a;
        r >>= 4;
    }
    if (neg) {
        r = -r;
    }
    return r;
}

extern s32 gAtanTbl[]; // arctangent on [0, 1] with step 1/16 (×2^20, 0x400 — 45°) / арктангенс на [0, 1] з кроком 1/16 (×2^20, 0x400 — 45°)

// Angle of vector (b, a) in units of 0x1000 per turn: arctangent from the table and the octant
// Кут вектора (b, a) у одиницях 0x1000 на коло: арктангенс за таблицею й октантом
s32 Fix_Atan2(s32 a, s32 b) {
    s32 oct;
    s32 t;
    s32 i;

    if (b == 0 && a == 0) {
        return 0;
    }
    oct = (b >> 31) & 2;
    if (a < 0) {
        oct |= 4;
    }
    b = ABS(b);
    a = ABS(a);
    if (b < a) {
        oct |= 1;
        t = Fix_SDivInl(b, a);
    } else {
        t = Fix_SDivInl(a, b);
    }
    i = t >> 12;
    t = (Fix_MulInl(t & 0xFFF, ((gAtanTbl[i + 1] - gAtanTbl[i]) << 4) + 8) + gAtanTbl[i]) >> 20;
    switch (oct) {
        case 0:
            return t;
        case 1:
            return 0x400 - t;
        case 2:
            return 0x800 - t;
        case 3:
            return t + 0x400;
        case 4:
            return -t;
        case 5:
            return t - 0x400;
        case 6:
            return t - 0x800;
        case 7:
            return -0x400 - t;
    }
    return 0;
}
