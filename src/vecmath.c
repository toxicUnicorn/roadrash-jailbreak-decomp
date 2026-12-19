#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "inline_c.h"

// Table of normalized roots (RsqrtTbl_Init)
// Таблиця нормалізованих коренів (RsqrtTbl_Init)
u16* P32 D_8005B560;

// Here Fix_Mul64 is declared as returning s32: its callers use only v0
// Тут Fix_Mul64 оголошено з результатом s32: функції, які її викликають, беруть лише v0
s32 Fix_Mul64(s32 a, s32 b);

// Rotates a 2D vector (16.16) by angle ang
// Обертає 2D-вектор (16.16) на кут ang
void Vec2_Rotate(s32 ang, s32* v) {
    s32 s;
    s32 c;
    s32 x;

    Trig_SinCos(ang, &s, &c);
    x = v[0];
    v[0] = Fix_Mul64(c, x) - Fix_Mul64(s, v[1]);
    v[1] = Fix_Mul64(s, x) + Fix_Mul64(c, v[1]);
}

void Vec2_Scale(s32* v, s32 k) {
    v[0] = Fix_Mul64(k, v[0]);
    v[1] = Fix_Mul64(k, v[1]);
}

// Normalizes the 2D vector v (s32[2], 16.16) to length 1.0; does nothing for a zero vector
// Нормалізує двовимірний вектор v (s32[2], 16.16) до довжини 1.0; для нульового вектора нічого не робить
s32 Vec2_Normalize(s32* v) {
    s32 len = Vec2_Len(v);
    s32 k;

    if (len != 0) {
        if (len < 0) {
            k = -RECIP(-len);
        } else {
            k = RECIP(len);
        }
        len = k;
        v[0] = Fix_Mul64(k, v[0]);
        v[1] = Fix_Mul64(len, v[1]);
        return 1;
    }
    return 0;
}

s32 Vec2_Dot(s32* a, s32* b) {
    return Fix_Mul64(a[0], b[0]) + Fix_Mul64(a[1], b[1]);
}

s32 Vec2_Len(s32* v) {
    return SquareRoot12(Fix_MulInl(v[0], v[0]) + Fix_MulInl(v[1], v[1])) << 2;
}

// Table D_8005B560 of 0x400 u16 values for k = 0..0x3FF: x = √(2³¹ / (k / 2, at least 1)) (SquareRoot12 << 2),
// normalized to 21 bits by the leading zero count (GTE LZCS/LZCR): the upper bits are x << 5, the lower 5 hold the
// shift
// Таблиця D_8005B560 з 0x400 значень u16 для k = 0..0x3FF: x = √(2³¹ / (k / 2, не менше 1)) (SquareRoot12 << 2),
// нормалізоване до 21 біта за кількістю провідних нулів (LZCS/LZCR GTE): старші біти x << 5, у молодших 5 — зсув
void RsqrtTbl_Init(void) {
    u32 k;
    s32 i;
    u32 x;
    s32 n;

    D_8005B560 = Mem_Alloc(0x800, 0);
    for (k = 0, i = 0; i < 0x400; k++, i++) {
        x = SquareRoot12(0x80000000 / ((k >> 1) + ((k - 2) >> 31))) << 2;
        if (x != 0) {
            gte_ldlzc(x);
            gte_stlzc(&n);
        } else {
            n = 0;
        }
        n = 21 - n;
        if (n > 0) {
            x >>= n;
        }
        x <<= 5;
        x |= n;
        D_8005B560[i] = x;
    }
}

// Factor 1/√sq from table D_8005B560, as in the three handwritten functions below: sh = 22 − (LZCR(sq) & ~1)
// (at least 0), entry e = D_8005B560[sq >> sh], x = (e >> 5) << (e & 0x1F); *raw gets x, returns x >> (sh / 2)
// Множник 1/√sq за таблицею D_8005B560, як у трьох рукописних функціях нижче: sh = 22 − (LZCR(sq) & ~1)
// (не менше 0), запис e = D_8005B560[sq >> sh], x = (e >> 5) << (e & 0x1F); у *raw — x, повертає x >> (sh / 2)
static inline s32 Rsqrt_FromTbl(s32 sq, s32* raw) {
    s32 lz;
    s32 sh;
    s32 e;
    s32 x;

    gte_ldlzc(sq);
    gte_stlzc(&lz);
    sh = 22 - (lz & ~1);
    if (sh <= 0) {
        sh = 0;
    }
    e = D_8005B560[sq >> sh];
    x = (e >> 5) << (e & 0x1F);
    *raw = x;
    return x >> (sh >> 1);
}

#if defined(NON_MATCHING) && !defined(NM_KEEP_HANDASM) // NM_KEEP_HANDASM: the emulator image (tools/nm_image.sh) keeps the handwritten asm — the C version is longer and would shift the EXE data / NM_KEEP_HANDASM: образ для емулятора (tools/nm_image.sh) лишає рукописний asm — C-версія довша й зсунула б дані EXE
// Handwritten assembly (will not match from C); here is an equivalent for the port, written 2026-12-14 from the asm.
// Normalizes a 16.16 vector in place: first shifts all components so that the largest by magnitude has its top bit at
// 20 (GTE LZCR), then sq = Σ (c² >> 16) (64-bit products); if sq > 0 — c = (c · 1/√sq) >> 16 and returns the
// unnormalized table factor (x before the shift by sh / 2), otherwise leaves the vector unchanged and returns sq
// Рукописний асемблер (з C не збіжеться); тут — еквівалент для порту, написано 2026-12-14 за asm.
// Нормує вектор 16.16 на місці: спершу зсуває всі компоненти так, щоб найбільша за модулем мала старший біт 20 (LZCR
// GTE), далі sq = Σ (c² >> 16) (64-бітні добутки); якщо sq > 0 — c = (c · 1/√sq) >> 16 і повертає ненормований множник
// таблиці (x до зсуву на sh / 2), інакше вектор не змінює й повертає sq
s32 Vec3_NormalizeFix(s32* v) {
    s32 x = v[0];
    s32 y = v[1];
    s32 z = v[2];
    s32 m;
    s32 sh;
    s32 sq;
    s32 raw;
    s32 k;

    m = ABS(y) < ABS(x) ? ABS(x) : ABS(y);
    if (!(ABS(z) < m)) {
        m = ABS(z);
    }
    if (m != 0) {
        gte_ldlzc(m);
        gte_stlzc(&sh);
        sh = 31 - sh;
    } else {
        sh = 0;
    }
    if (sh >= 21) {
        sh -= 20;
        x >>= sh;
        y >>= sh;
        z >>= sh;
    } else {
        sh = 20 - sh;
        x <<= sh;
        y <<= sh;
        z <<= sh;
    }
    sq = (s32)(((s64)z * z) >> 16) + ((s32)(((s64)y * y) >> 16) + (s32)(((s64)x * x) >> 16));
    if (sq <= 0) {
        return sq;
    }
    k = Rsqrt_FromTbl(sq, &raw);
    v[0] = ((s64)x * k) >> 16;
    v[1] = ((s64)y * k) >> 16;
    v[2] = ((s64)z * k) >> 16;
    return raw;
}
#else
INCLUDE_ASM("asm/nonmatchings/vecmath", Vec3_NormalizeFix);
#endif

#if defined(NON_MATCHING) && !defined(NM_KEEP_HANDASM)
// Handwritten assembly; equivalent for the port (2026-12-14). Normalizes an s32 vector (4.12) in place and returns the
// squared length before normalization. The square is computed by GTE SQR from IR1–3, so only the lower 16 bits of the
// components (s16) go into it; the multiplication by 1/√sq uses the full 32-bit components, the lower 32 bits of the
// product >> 12
// Рукописний асемблер; еквівалент для порту (2026-12-14). Нормує вектор s32 (4.12) на місці й повертає квадрат довжини
// до нормування. Квадрат рахує GTE SQR з IR1–3, тож у нього йдуть лише молодші 16 біт компонент (s16); множення на
// 1/√sq — уже повних 32-бітних компонент, молодші 32 біти добутку >> 12
s32 Vec3_Normalize(s32* v) {
    s32 x = v[0];
    s32 y = v[1];
    s32 z = v[2];
    s32 sq = (s16)x * (s16)x + (s16)y * (s16)y + (s16)z * (s16)z;
    s32 raw;
    s32 k = Rsqrt_FromTbl(sq, &raw);

    v[0] = (x * k) >> 12;
    v[2] = (z * k) >> 12;
    v[1] = (y * k) >> 12;
    return sq;
}
#else
INCLUDE_ASM("asm/nonmatchings/vecmath", Vec3_Normalize);
#endif

#if defined(NON_MATCHING) && !defined(NM_KEEP_HANDASM)
// Handwritten assembly; equivalent for the port (2026-12-14). The same for an s16 vector (4.12): normalizes in place,
// returns the squared length before normalization (0 — a zero vector, it stays zero)
// Рукописний асемблер; еквівалент для порту (2026-12-14). Те саме для вектора s16 (4.12): нормує на місці, повертає
// квадрат довжини до нормування (0 — нульовий вектор, він лишається нульовим)
s32 Vec3S_Normalize(s16* v) {
    s32 x = v[0];
    s32 y = v[1];
    s32 z = v[2];
    s32 sq = x * x + y * y + z * z;
    s32 raw;
    s32 k = Rsqrt_FromTbl(sq, &raw);

    v[0] = (x * k) >> 12;
    v[1] = (y * k) >> 12;
    v[2] = (z * k) >> 12;
    return sq;
}
#else
INCLUDE_ASM("asm/nonmatchings/vecmath", Vec3S_Normalize);
#endif

s32 Vec3_Len(s32* x) {
    return SquareRoot12(Vec3_LenSq(x)) << 2;
}

// out = a + b * k (16.16 vectors)
// out = a + b * k (вектори 16.16)
void Vec3_AddScaled(s32* a, s32* b, s32 k, s32* out) {
    out[0] = Fix_MulInl(b[0], k) + a[0];
    out[1] = Fix_MulInl(b[1], k) + a[1];
    out[2] = Fix_MulInl(b[2], k) + a[2];
}

s32 Vec3_Dot(s32* a, s32* b) {
    return Fix_MulInl(a[0], b[0]) + Fix_MulInl(a[1], b[1]) + Fix_MulInl(a[2], b[2]);
}

// Dot product of s16 vectors via the GTE: a — in IR1..IR3, b — in the first row of the light colour matrix (LCM), MVMVA
// (sf=0, mx=LCM, v=IR, no translation); the result is MAC1 >> 8. The whole function is inline assembly, as in the
// original
// Скалярний добуток s16-векторів через GTE: a — в IR1..IR3, b — у перший рядок матриці кольорів світла (LCM), MVMVA
// (sf=0, mx=LCM, v=IR, без зсуву); результат MAC1 >> 8. Уся функція — асемблерна вставка, як в оригіналі
s32 Vec3_DotS(s16* a, s16* b) {
    s32 r;

#ifdef PC_PORT
    gte_DotLR(a, b, &r);
#else
    __asm__ volatile("lh\t$12, 0(%1)\n\tlh\t$13, 2(%1)\n\tlh\t$14, 4(%1)\n\t"
                     "mtc2\t$12, $9\n\tmtc2\t$13, $10\n\tmtc2\t$14, $11\n\t"
                     "lhu\t$12, 0(%2)\n\tlhu\t$13, 2(%2)\n\tlh\t$14, 4(%2)\n\t"
                     "sll\t$13, $13, 16\n\tor\t$12, $12, $13\n\t"
                     ".word\t0x48CC8000\n\t.word\t0x48CE8800\n\t"
                     "nop\n\tnop\n\t.word\t0x4A45E012\n\t"
                     "mfc2\t$12, $25\n\tnop\n\tsra\t$12, $12, 8\n\tsw\t$12, %0"
                     : "=m"(r)
                     : "r"(a), "r"(b)
                     : "$12", "$13", "$14");
#endif
    return r;
}

// out = a * ka + b * kb (16.16 vectors)
// out = a * ka + b * kb (вектори 16.16)
void Vec3_Combine(s32* a, s32* b, s32* out, s32 ka, s32 kb) {
    out[0] = Fix_MulInl(ka, a[0]) + Fix_MulInl(kb, b[0]);
    out[1] = Fix_MulInl(ka, a[1]) + Fix_MulInl(kb, b[1]);
    out[2] = Fix_MulInl(ka, a[2]) + Fix_MulInl(kb, b[2]);
}

void Vec3_Scale(s32 k, s32* v, s32* out) {
    out[0] = Fix_Mul64(k, v[0]);
    out[1] = Fix_Mul64(k, v[1]);
    out[2] = Fix_Mul64(k, v[2]);
}

// out = a x b
void Vec3_Cross(s32* a, s32* b, s32* out) {
    out[0] = Fix_Mul64(a[1], b[2]) - Fix_Mul64(a[2], b[1]);
    out[1] = Fix_Mul64(a[2], b[0]) - Fix_Mul64(a[0], b[2]);
    out[2] = Fix_Mul64(a[0], b[1]) - Fix_Mul64(a[1], b[0]);
}

// out = v * m (row times a 3x3 matrix, 16.16)
// out = v * m (рядок на матрицю 3x3, 16.16)
void Vec3_MulMat(s32* v, s32* m, s32* out) {
    out[0] = Fix_Mul64(v[0], m[0]) + Fix_Mul64(v[1], m[3]) + Fix_Mul64(v[2], m[6]);
    out[1] = Fix_Mul64(v[0], m[1]) + Fix_Mul64(v[1], m[4]) + Fix_Mul64(v[2], m[7]);
    out[2] = Fix_Mul64(v[0], m[2]) + Fix_Mul64(v[1], m[5]) + Fix_Mul64(v[2], m[8]);
}

// out = a + b * k (a, b — s16 vectors with factor 16)
// out = a + b * k (a, b — s16-вектори з множником 16)
void Vec3S_AddScaled(s16* a, s16* b, s32 k, s32* out) {
    out[0] = Fix_MulInl(b[0] << 4, k) + (a[0] << 4);
    out[1] = Fix_MulInl(b[1] << 4, k) + (a[1] << 4);
    out[2] = Fix_MulInl(b[2] << 4, k) + (a[2] << 4);
}

// out = a + sv * k, where sv is a short 12.4 vector
// out = a + sv * k, де sv — короткий вектор 12.4
void Vec3_AddScaledS(s32* a, s16* sv, s32 k, s32* out) {
    out[0] = Fix_MulInl(sv[0] << 4, k) + a[0];
    out[1] = Fix_MulInl(sv[1] << 4, k) + a[1];
    out[2] = Fix_MulInl(sv[2] << 4, k) + a[2];
}

// out = (a * x + b * y) for SVECTOR vectors (x, y — 16.16)
// out = (a * x + b * y) для векторів SVECTOR (x, y — 16.16)
void Vec3S_CombineToS(s16* a, s16* b, s16* out, s32 x, s32 y) {
    s32 r0 = Fix_MulInl(x, a[0] << 4) + Fix_MulInl(y, b[0] << 4);
    s32 r1 = Fix_MulInl(x, a[1] << 4) + Fix_MulInl(y, b[1] << 4);
    s32 r2 = Fix_MulInl(x, a[2] << 4) + Fix_MulInl(y, b[2] << 4);

    out[0] = r0 >> 4;
    out[1] = r1 >> 4;
    out[2] = r2 >> 4;
}

// out = a*ka + b*kb (s16 vectors in 4.12, shifted by 4 before multiplication)
// out = a*ka + b*kb (s16-вектори у 4.12, перед множенням зсув на 4)
void Vec3S_Combine(s16* a, s16* b, s32* out, s32 ka, s32 kb) {
    out[0] = Fix_Mul64(ka, a[0] << 4) + Fix_Mul64(kb, b[0] << 4);
    out[1] = Fix_Mul64(ka, a[1] << 4) + Fix_Mul64(kb, b[1] << 4);
    out[2] = Fix_Mul64(ka, a[2] << 4) + Fix_Mul64(kb, b[2] << 4);
}


// Rotates the pair of vectors v, w in their plane by angle ang: v = c·v − s·w, w = s·v + c·w (matrix rows)
// Обертає пару векторів v, w у їхній площині на кут ang: v = c·v − s·w, w = s·v + c·w (рядки матриці)
void Vec3S_RotatePair(s16* v, s16* w, s32 ang) {
    s16 tmp[3];
    s16* t = (s16*)gSinCosTbl;
    s32 i = ang & 0xFFF;
    s32 c = t[(i << 1) | 1] << 4;
    s32 s = t[i << 1] << 4;

    Vec3S_CombineToS(v, w, tmp, c, -s);
    Vec3S_CombineToS(v, w, w, s, c);
    v[0] = tmp[0];
    v[1] = tmp[1];
    v[2] = tmp[2];
}

void Vec3_ScaleS(s32 k, s16* sv, s32* out) {
    out[0] = Fix_MulInl(k, sv[0] << 4);
    out[1] = Fix_MulInl(k, sv[1] << 4);
    out[2] = Fix_MulInl(k, sv[2] << 4);
}

void Vec3_ScaleToS(s32 k, s32* v, s16* out) {
    out[0] = Fix_Mul64(k, v[0]) >> 4;
    out[1] = Fix_Mul64(k, v[1]) >> 4;
    out[2] = Fix_Mul64(k, v[2]) >> 4;
}


// Converts a 3x3 matrix from s16 (x16) to s32 and multiplies vector v by it
// Переводить матрицю 3x3 з s16 (x16) у s32 і множить на неї вектор v
void Vec3_MulMatS(s32* v, s16* m, s32* out) {
    s32 t[9];

    t[0] = m[0] << 4;
    t[1] = m[1] << 4;
    t[2] = m[2] << 4;
    t[3] = m[3] << 4;
    t[4] = m[4] << 4;
    t[5] = m[5] << 4;
    t[6] = m[6] << 4;
    t[7] = m[7] << 4;
    t[8] = m[8] << 4;
    Vec3_MulMat(v, t, out);
}

// out = v * m (s16, 4.12)
void Vec3S_MulMat(s16* v, s16* m, s16* out) {
    out[0] = (v[0] * m[0] >> 12) + (v[1] * m[3] >> 12) + (v[2] * m[6] >> 12);
    out[1] = (v[0] * m[1] >> 12) + (v[1] * m[4] >> 12) + (v[2] * m[7] >> 12);
    out[2] = (v[0] * m[2] >> 12) + (v[1] * m[5] >> 12) + (v[2] * m[8] >> 12);
}

s32 Vec3_LenSq(s32* v) {
    return Fix_MulInl(v[0], v[0]) + Fix_MulInl(v[1], v[1]) + Fix_MulInl(v[2], v[2]);
}

Cam* P32 gCams[2];

void func_80070F9C(s16* src, Mat* m);
void TransposeMatrix(Mat* src, Mat* dst);

// Sets up player i's camera from their position and orientation
// Ставить камеру гравця i за його позицією й орієнтацією
void Cam_SetupPlayer(s32 i) {
    Player* p = &gPlayers[i];
    Cam* c = gCams[i];

    func_80070F9C(p->rot[0], &c->rot);
    TransposeMatrix(&c->rot, &c->view);
    c->view.m[1][0] = c->view.m[1][0] * 3413 >> 12;
    c->view.m[1][1] = c->view.m[1][1] * 3413 >> 12;
    c->view.m[1][2] = c->view.m[1][2] * 3413 >> 12;
    c->pos[0] = *(s32*)&p->pos.x;
    c->pos[1] = *(s32*)&p->pos.y;
    c->pos[2] = *(s32*)&p->pos.z;
    c->posK[0] = c->pos[0] >> 10;
    c->posK[1] = c->pos[1] >> 10;
    c->posK[2] = c->pos[2] >> 10;
    c->unk7C = p->u2E8.lo;
}

void func_8002F2E8(s32 a) {
    Cam_SetupPlayer(a);
}

// Initializes player p from racer src: default parameters, route and position
// The function does not read a5, but ovl_i passes it (1)
// Ініціалізує гравця p за гонщиком src: типові параметри, маршрут і позиція
// a5 функція не читає, але ovl_i передає його (1)
void Player_InitFromRacer(Racer* src, Player* p, s32 id, s32 a3, s32 a4, s32 a5) {
    s32 k;

    p->src = src;
    Mem_Set32(p, 0, 0xAC);
    p->unk130 = 0x18000;
    p->unk134 = 0x2000;
    p->unk140 = 1;
    p->flags = 0x100;
    p->unkAC = id;
    p->unk220 = a3;
    p->unk21C = a3;
    p->state = 0;
    p->unk138 = 0x1CCCC;
    p->unk13C = 0;
    p->unk228 = 0;
    p->unk294 = 0;
    p->followBlend = 0;
    p->unk26C = 0;
    p->unk268 = 0;
    p->unk45C = 0x10000;
    if (a4 != 0) {
        p->unk304 = 1;
        p->unk228 |= 0x40;
    } else {
        k = (src->unk43C->unk0 & 0x20) || (gGameState->raceMode & 1);
        p->unk304 = k;
        if (k) {
            p->unk21C = 7;
            p->flags &= ~0x100;
        } else {
            p->flags |= 6;
        }
    }
    Mem_Copy32(p->unk148, &src->at, sizeof(RouteAt));
    Mem_Copy32(&p->routeId, &src->route, sizeof(RoutePos));
    Obj_SetRouteEnt((Unk3AF9C*)&p->unkAC, 0, (Racer*)src);
    p->unk1EC = src->unk1EC;
    p->unk1F0 = src->unk1F0;
    Mem_Copy32(p->unk174, src->unk174, 0x38);
    *(s32*)&p->pos.x = src->unk1F8[0];
    *(s32*)&p->pos.y = src->unk1F8[1];
    *(s32*)&p->pos.z = src->unk1F8[2];
    p->unk2D4 = 0;
    p->unk2D0 = 0;
    p->unk2E0 = 0;
    p->unk2DC = 0;
}

// A row of the spline tridiagonal system from values p0..p2 and steps a = h[i-1], b = h[i] (16.16):
// o0 — the constant term, o1 = b, o2 = 2(a + b), o3 = a
// Рядок тридіагональної системи сплайна за значеннями p0..p2 і кроками a = h[i-1], b = h[i] (16.16):
// o0 — вільний член, o1 = b, o2 = 2(a + b), o3 = a
void Spline_TridiagRow(s32 p0, s32 p1, s32 p2, s32 a, s32 b, s32* o0, s32* o1, s32* o2, s32* o3) {
    s32 t;
    s32 inv;

    t = FIX_DIV_SIGNED(b, a);
    inv = RECIP_SIGNED(t);
    t = Fix_Mul64(p0, t) + Fix_Mul64(p1, inv - t) - Fix_Mul64(p2, inv);
    *o0 = t * 3;
    *o1 = b;
    *o2 = (a + b) * 2;
    *o3 = a;
}

// Derivatives out[] of a cubic spline at n knots (steps h[], values y[]; n ≤ 10, out[0] = 0 and out[n] are given): the
// C2 condition at each knot; each out[i] is expressed linearly through out[1] (out[i] = a[i]·out[1] + b[i]), out[1] is
// found from the last equation
// Похідні out[] кубічного сплайна в n вузлах (кроки h[], значення y[]; n ≤ 10, out[0] = 0 і out[n] задано): умова C2 у
// кожному вузлі; кожне out[i] виражено лінійно через out[1] (out[i] = a[i]·out[1] + b[i]), out[1] знаходимо з
// останнього рівняння
void Spline_Solve(s32* h, s32* y, s32* out, s32 n) {
    s32 a[10];
    s32 b[10];
    s32 c0;
    s32 c1;
    s32 c2;
    s32 c3;
    s32 p;
    s32 q;
    s32 r = 0;
    s32 i;

    a[1] = 0x10000;
    b[1] = 0;
    b[0] = 0;
    a[0] = 0;
    for (i = 1; i < n; i++) {
        Spline_TridiagRow(y[i - 1], y[i], y[i + 1], h[i - 1], h[i], &c0, &c1, &c2, &c3);
        p = Fix_Mul64(c1, a[i - 1]) + Fix_Mul64(c2, a[i]);
        q = c0 + Fix_Mul64(c1, b[i - 1]) + Fix_Mul64(c2, b[i]);
        if (i == n - 1) {
            r = -FIX_DIV_SIGNED(q + Fix_Mul64(c3, out[i + 1]), p);
        } else {
            c3 = RECIP_SIGNED(c3);
            a[i + 1] = -Fix_Mul64(p, c3);
            b[i + 1] = -Fix_Mul64(q, c3);
        }
    }
    out[1] = r;
    for (i = 2; i < n; i++) {
        out[i] = Fix_Mul64(a[i], r) + b[i];
    }
}

// Derivatives of the spline basis functions at point t (16.16)
// Похідні базисних функцій сплайна в точці t (16.16)
void Spline_BasisDeriv(s32 t, s32* p1, s32* p2, s32* p3, s32* p4) {
    s32 t2x = t * 2;
    s32 t2 = Fix_Mul64(t, t);

    *p4 = t2 * 3 - t2x;
    *p3 = *p4 - t2x + 0x10000;
    *p1 = *p4 * 2 - t2x;
    *p2 = -*p1;
}

// Spline basis functions at point t (16.16)
// Базисні функції сплайна в точці t (16.16)
void Spline_Basis(s32 t, s32* p1, s32* p2, s32* p3, s32* p4) {
    s32 t2 = Fix_Mul64(t, t);
    s32 t3 = Fix_Mul64(t2, t);

    *p4 = t3 - t2;
    *p3 = *p4 - t2;
    *p2 = -*p3 - *p4;
    *p1 = 0x10000 - *p2;
    *p3 += t;
}
