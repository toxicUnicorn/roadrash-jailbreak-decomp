#include "common.h"
#include "game.h"
#include "cddir.h"
#include "inline_c.h"

s32 Fix_Mul64(s32 a, s32 b); // take only the low word, as in vecmath.c / беремо лише молодше слово, як у vecmath.c

// 3×3 matrices (s16, 4.12): multiplication via GTE, rotation about an axis and by Euler angles, transposition
// Матриці 3×3 (s16, 4.12): множення через GTE, поворот навколо осі й за кутами Ейлера, транспонування

// Copies n 16-bit values (9 for a matrix)
// Копіює n 16-бітних значень (9 для матриці)
void Mat3_CopyS(s32 n, u16* src, u16* dst) {
    while (n > 0) {
        n--;
        *dst++ = *src++;
    }
}

// c = a × b (3×3 matrices via GTE), like MulMatrix0 in PsyQ
// c = a × b (матриці 3×3 через GTE), як MulMatrix0 у PsyQ
void Mat3_MulS(s16* a, s16* b, s16* c) {
    gte_MulMatrix0(a, b, c);
}

// 3x3 rotation matrix (s16, 4.12) by angle ang about unit axis v (4.12) using Rodrigues' formula;
// the transposed matrix is written: out[1] = xy(1 - cos) + z sin
// Матриця повороту 3x3 (s16, 4.12) на кут ang навколо одиничної осі v (4.12) за формулою Родріга;
// записано транспоновану матрицю: out[1] = xy(1 - cos) + z sin
void Mat3_RotAxisS(s16* v, s32 ang, s16* out) {
    s32 m[9];
    s32 u[3];
    s16* t = (s16*)gSinCosTbl;
    s32 c;
    s32 s;
    s32 one;
    s32 omc;
    s32 sq;
    s32 a;
    s32 b;
    s32 i = ang & 0xFFF;

    u[0] = v[0] << 4;
    u[1] = v[1] << 4;
    u[2] = v[2] << 4;
    c = t[(i << 1) | 1] << 4;
    s = t[i << 1] << 4;
    sq = Fix_Mul64(v[0] << 4, v[0] << 4);
    a = Fix_Mul64(v[0] << 4, s);
    one = 0x10000;
    omc = one - c;
    b = Fix_Mul64(((v[1] * v[2] << 4) >> 16) << 4, omc);
    m[0] = sq + Fix_Mul64(c, one - sq);
    m[7] = b - a;
    m[5] = b + a;
    sq = Fix_Mul64(v[1] << 4, v[1] << 4);
    a = Fix_Mul64(v[1] << 4, s);
    b = Fix_Mul64(((v[2] * v[0] << 4) >> 16) << 4, omc);
    m[4] = sq + Fix_Mul64(c, one - sq);
    m[6] = b + a;
    m[2] = b - a;
    sq = Fix_Mul64(v[2] << 4, v[2] << 4);
    a = Fix_Mul64(v[2] << 4, s);
    b = Fix_Mul64(((v[0] * v[1] << 4) >> 16) << 4, omc);
    m[8] = sq + Fix_Mul64(c, one - sq);
    m[1] = b + a;
    m[3] = b - a;
    out[0] = m[0] >> 4;
    out[1] = m[1] >> 4;
    out[2] = m[2] >> 4;
    out[3] = m[3] >> 4;
    out[4] = m[4] >> 4;
    out[5] = m[5] >> 4;
    out[6] = m[6] >> 4;
    out[7] = m[7] >> 4;
    out[8] = m[8] >> 4;
}

// 3x3 rotation matrix (s16, 4.12) from angles ax, ay, az: transposed Ry(ay) · Rx(ax) · Rz(az)
// Матриця повороту 3x3 (s16, 4.12) з кутів ax, ay, az: транспонована Ry(ay) · Rx(ax) · Rz(az)
void Mat3_RotEulerS(s32 ax, s32 ay, s32 az, s16* out) {
    s32 m[9];
    s16* t = (s16*)gSinCosTbl;
    s32 sx, cx, sy, cy, sz, cz;
    s32 szsx, sxcz;
    s32 w;

    sx = t[(ax & 0xFFF) << 1] << 4;
    cx = t[((ax & 0xFFF) << 1) | 1] << 4;
    sy = t[(ay & 0xFFF) << 1] << 4;
    cy = t[((ay & 0xFFF) << 1) | 1] << 4;
    sz = t[(az & 0xFFF) << 1] << 4;
    cz = t[((az & 0xFFF) << 1) | 1] << 4;
    szsx = Fix_Mul64(sz, sx);
    sxcz = Fix_Mul64(sx, cz);
    m[0] = Fix_Mul64(cz, cy) + Fix_Mul64(szsx, sy);
    m[1] = Fix_Mul64(sz, cx);
    m[2] = -Fix_Mul64(cz, sy) + Fix_Mul64(szsx, cy);
    m[3] = -Fix_Mul64(sz, cy) + Fix_Mul64(sxcz, sy);
    m[4] = Fix_Mul64(cz, cx);
    m[5] = Fix_Mul64(sz, sy) + Fix_Mul64(sxcz, cy);
    m[6] = Fix_Mul64(cx, sy);
    m[7] = -sx;
    w = Fix_Mul64(cx, cy);
    out[0] = m[0] >> 4;
    out[1] = m[1] >> 4;
    out[2] = m[2] >> 4;
    out[3] = m[3] >> 4;
    out[4] = m[4] >> 4;
    out[5] = m[5] >> 4;
    m[8] = w;
    out[6] = m[6] >> 4;
    out[7] = m[7] >> 4;
    out[8] = w >> 4;
}

// Transposes a 3x3 matrix (s16); src and dst may be the same
// Транспонує матрицю 3x3 (s16); src і dst можуть збігатися
void Mat3_TransposeS(s16 (*src)[3], s16 (*dst)[3]) {
    s16 t;

    if (src == dst) {
        t = dst[0][1];
        dst[0][1] = dst[1][0];
        dst[1][0] = t;
        t = dst[0][2];
        dst[0][2] = dst[2][0];
        dst[2][0] = t;
        t = dst[1][2];
        dst[1][2] = dst[2][1];
        dst[2][1] = t;
        return;
    }
    dst[0][0] = src[0][0];
    dst[0][1] = src[1][0];
    dst[0][2] = src[2][0];
    dst[1][0] = src[0][1];
    dst[1][1] = src[1][1];
    dst[1][2] = src[2][1];
    dst[2][0] = src[0][2];
    dst[2][1] = src[1][2];
    dst[2][2] = src[2][2];
}
