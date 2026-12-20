// func_8005E414 (ovl_f): 12 differences — r is in a0 in the original (ours v1), hence -1 in v1 and the beq branch
// without inversion. Explicit return 1 / return r >= 0 in the -3 branch give the right structure; an inline tail,
// switch, u32 r — worse.
// Permuter (2026-10-30): the closest is only via new_var = 1 for all "return 1" (a hack); a result variable res — 21.
// func_8005E414 (ovl_f): 12 розбіжностей — r в оригіналі в a0 (у нас v1), через це -1 у v1 і гілка beq без інверсії.
// Явні return 1 / return r >= 0 у гілці -3 дають правильну структуру; inline-хвіст, switch, u32 r — гірше. Permuter
// (2026-10-30): найближче — лише через new_var = 1 для всіх «return 1» (хак); змінна-результат res — 21.
s32 func_8005E414(s32 x) {
    s32 r = MemCard_GetStatus(x);

    if (r == -2) {
        return 1;
    }
    if (r == -3) {
        r = MemCard_GetStatus(x);
        if (r == -2) {
            return 1;
        }
        if (r == -1) {
            return 1;
        }
        return r >= 0;
    }
    if (r == -1) {
        return 1;
    }
    return r >= 0;
}
