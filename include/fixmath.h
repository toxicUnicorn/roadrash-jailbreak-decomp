#ifndef FIXMATH_H
#define FIXMATH_H

// Fixed-point math, trigonometry, vectors and 3x3 matrices (fixmath.c, vecmath.c, mat3.c)
// Арифметика з фіксованою комою, тригонометрія, вектори й матриці 3x3 (fixmath.c, vecmath.c, mat3.c)
#include "common.h"
#include "game.h"
#include "main.h"

extern s32 gSinCosTbl[0x1000]; // sine and cosine (s16 each) over 4096 steps of the circle / синус і косинус (s16 кожен) на 4096 кроків кола

s32 Fix_Div(s32 a, s32 b);
s32 Fix_Atan2(s32 a, s32 b);

void Trig_SinCos(s32 ang, s32* a, s32* b);

s32 SquareRoot12(s32 x);

s32 Vec3_LenSq(s32* v);
s32 Vec3_DotS(s16* a, s16* b);

// GTE matrix: 4.12 rotation and translation
// Матриця GTE: поворот 4.12 і зсув
typedef struct {
    /* 0x00 */ s16 m[3][3];
    /* 0x14 */ s32 t[3];
} Mat;

static inline s32 Fix_MulInl(s32 a, s32 b) {
    return ((s64)a * b) >> 16;
}

// Signed 16.16 division via the unsigned Fix_Div
// Ділення 16.16 зі знаком через беззнакове Fix_Div
static inline s32 Fix_SDivInl(s32 a, s32 b) {
    if (a > 0) {
        if (b > 0) {
            return Fix_Div(a, b);
        }
        return -Fix_Div(a, -b);
    }
    if (b > 0) {
        return -Fix_Div(-a, b);
    }
    return Fix_Div(-a, -b);
}

// out = org + d * k (d — 4.12 direction)
// out = org + d * k (d — напрямок 4.12)
static inline void Vec_AddScaledInl(s16* d, s32 k, s32* org, s32* out) {
    out[0] = Fix_MulInl(d[0] << 4, k) + org[0];
    out[1] = Fix_MulInl(d[1] << 4, k) + org[1];
    out[2] = Fix_MulInl(d[2] << 4, k) + org[2];
}

// Dot product of direction r (4.12) and p - o
// Скалярний добуток напрямку r (4.12) і p - o
static inline s32 Dot_RelInl(s16* r, s32* p, s32* o) {
    return Fix_MulInl(r[0] << 4, p[0] - o[0]) + Fix_MulInl(r[1] << 4, p[1] - o[1]) + Fix_MulInl(r[2] << 4, p[2] - o[2]);
}

// Sine and cosine of angle a (4096 steps per circle) in 16.16 format
// Синус і косинус кута a (4096 кроків на коло) у форматі 16.16
static inline s32 Trig_SinInl(s32 a) {
    s16* t = (s16*)gSinCosTbl;

    return t[(a & 0xFFF) << 1] << 4;
}

static inline s32 Trig_CosInl(s32 a) {
    s16* t = (s16*)gSinCosTbl;

    return t[((a & 0xFFF) << 1) | 1] << 4;
}

// Division rounding toward zero regardless of signs (as in Trig_Tan)
// Ділення з округленням до нуля незалежно від знаків (як у Trig_Tan)
#define FIX_DIV_SIGNED(a, b) ((a) > 0 ? ((b) > 0 ? Fix_Div(a, b) : -Fix_Div(a, -(b))) : ((b) > 0 ? -Fix_Div(-(a), b) : Fix_Div(-(a), -(b))))
// 2^31 / (x/2); for x < 2 the divisor is -1, so the result is 0
// 2^31 / (x/2); для x < 2 дільник -1, тож результат 0
#define RECIP(x) (0x80000000u / (((x) >> 1) + (((x) - 2) >> 31)))
// RECIP with the sign of x (x is evaluated several times)
// RECIP зі знаком x (x обчислюється кілька разів)
#define RECIP_SIGNED(x) ((x) < 0 ? -RECIP(-(x)) : RECIP(x))

void Vec2_Rotate(s32 ang, s32* v);
void Vec2_Scale(s32* v, s32 k);
s32 Vec2_Dot(s32* a, s32* b);
s32 Vec2_Len(s32* v);
s32 Vec3_Len(s32* x);
void Vec3_AddScaled(s32* a, s32* b, s32 k, s32* out);
s32 Vec3_Dot(s32* a, s32* b);
void Vec3_Scale(s32 k, s32* v, s32* out);
void Vec3_Cross(s32* a, s32* b, s32* out);
void Vec3_AddScaledS(s32* a, s16* sv, s32 k, s32* out);
void Vec3_ScaleS(s32 k, s16* sv, s32* out);
void Vec3_ScaleToS(s32 k, s32* v, s16* out);
void func_8002F2E8(s32 a);

s32 Fix_Lerp(s32 t, s32 a, s32 b);

void Mat3_CopyS(s32 n, u16* src, u16* dst);

u32 Rand_Next(void);
void Rand_Seed(u32 seed);
s32 Vec_ApproxLen(s32 x, s32 y, s32 z);
s32 Trig_Tan(s32 ang);

void Mat3_MulS(s16* a, s16* b, s16* c);
void Mat3_RotAxisS(s16* v, s32 ang, s16* out);

void Vec3S_CombineToS(s16* a, s16* b, s16* out, s32 x, s32 y);
void Vec3_Combine(s32* a, s32* b, s32* out, s32 ka, s32 kb);

s32 Fix_ArcSin(s32 x);

void Mat3_FromAngles(s32 rx, s32 ry, s32 rz, s16* m);

#endif // FIXMATH_H
