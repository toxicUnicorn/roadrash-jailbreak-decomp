// Road_ClassifyOffset (trkload): 3 instructions — registers v0/v1 in ABS(x) right after the branches merge (x = 0 when
// the signs of x and sgn differ); permuter finds only a hack with an uninitialized variable
// Explicit ABS forms ((x + s) ^ s, (s ^ x) - s), a separate variable d (before or after zeroing), ternary zeroing — the
// same 3 or worse. Zeroing x with a ternary or if/else with ABS in a branch gives 95+ (a different structure). Permuter
// (900 s, 2026-10-30): `x = (x >> 31) ^ ((x >> 31) + x)` instead of ABS(x) gives 2 differences — no match, so ABS is
// kept
// Compares |x| with the road width w and the width with shoulder w2, interpolated between cross-sections sa and sb (t —
// 16.16): |x| not less than both — out->kind 0 and result 1, not less than w2 but less than w — kind 1, less than w2 —
// kind 4
// Road_ClassifyOffset (trkload): 3 інструкції — регістри v0/v1 в ABS(x) одразу після злиття гілок (x = 0, якщо знаки x
// і sgn різні); permuter знаходить лише хак із неініціалізованою змінною
// Явні форми ABS ((x + s) ^ s, (s ^ x) - s), окрема змінна d (до чи після обнулення), тернарне обнулення — ті самі 3
// або гірше. Обнулення x тернарним виразом чи if/else з ABS у гілці дає 95+ (інша структура).
// Permuter (900 с, 2026-10-30): `x = (x >> 31) ^ ((x >> 31) + x)` замість ABS(x) дає 2 розбіжності — збігу немає, тож
// лишено ABS
// Порівнює |x| із шириною дороги w і шириною з узбіччям w2, інтерпольованими між перетинами sa і sb (t — 16.16): |x| не
// менше за обидві — out->kind 0 і результат 1, не менше за w2, але менше за w — kind 1, менше за w2 — kind 4
s32 Road_ClassifyOffset(RoadSect* sa, RoadSect* sb, s32 t, s32 x, s32 ka, s32 kb, s32 sgn, RoadHit* out) {
    s32 res = 0;
    RoadSide* a;
    RoadSide* b;
    s32 w;
    s32 w2;
    s32 wa;
    s32 wb;

    if ((x ^ sgn) < 0) {
        x = 0;
    }
    x = ABS(x);
    a = &sa->side[0];
    if (ka == 2) {
        a = &sa->side[1];
    }
    b = &sb->side[0];
    if (kb == 2) {
        b = &sb->side[1];
    }
    w = Fix_Lerp(t, ABS(a->w), ABS(b->w));
    w2 = w;
    wa = ABS(a->w);
    wb = ABS(b->w);
    if (a->n > 0 || b->n > 0) {
        if (a->n != 0) {
            wa = ABS(a->w2);
        }
        if (b->n != 0) {
            wb = ABS(b->w2);
        }
        w2 = Fix_Lerp(t, wa, wb);
    }
    if (x >= ABS(w2)) {
        if (x >= ABS(w)) {
            res |= 1;
            out->w = w;
            out->unk2 = 0;
            out->kind = 0;
        } else {
            out->w = w2;
            out->unk2 = a->unk12;
            out->kind = 1;
        }
    } else {
        out->unk2 = 1;
        out->w = 0;
        out->kind = 4;
    }
    return res;
}
