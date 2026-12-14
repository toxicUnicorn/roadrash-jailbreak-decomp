// func_800B6E08 (G): 10 instructions — the registers of axes a/b (a3/v1 in the original); permuter matches only with
// do{}while(0) around the computation of b.
// if instead of ternaries (both or one), == 3, % 3, a + 1 < 3 ? a + 1 : 0, ++a in the condition (2026-10-30) — worse
// (62–76)
// func_800B6E08 (G): 10 інструкцій — регістри осей a/b (a3/v1 в оригіналі); permuter збігається лише з do{}while(0)
// довкола обчислення b. if замість тернарних (обидва чи одне), == 3, % 3, a + 1 < 3 ? a + 1 : 0, ++a у умові
// (2026-10-30) — гірше (62–76)
s32 func_800B6E08(s32* p, s32 (*v)[3], s32 n, s32 a) {
    s32 b;
    s32 i;
    s32 j;
    s32 d;
    s32 t;

    a++;
    a = a < 3 ? a : 0;
    b = a + 1;
    b = b < 3 ? b : 0;
    j = n - 1;
    for (i = 0; i < n; i++) {
        d = v[i][a] - v[j][a];
        t = Fix_Mul64(v[i][b] - v[j][b], p[a] - v[j][a]);
        if (t - Fix_Mul64(d, p[b] - v[j][b]) >= 0) {
            return 0;
        }
        j = i;
    }
    return 1;
}
