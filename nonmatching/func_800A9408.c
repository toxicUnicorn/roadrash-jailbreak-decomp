// func_800A9408 (G): 78 instructions — a (and the result) must be in s0, now s4; the tail with 0x25/0x44 of the profile
// (register copies). Needs a prototype with u32 k (switch without a slti tree)
// func_800A9408 (G): 78 інструкцій — a (і результат) має бути в s0, зараз s4; хвіст із 0x25/0x44 профілю (копії
// регістрів). Потрібен прототип з u32 k (switch без дерева slti)
s32 func_800A9408(u8* r, s32 a, s32 b, s32 c, u32 k) {
    s32 hi = 0;
    u8* m = *(u8**)(r + 0x354);
    s32 hit = (*(u32*)(r + 0x238) & 0x22C) != 0;
    s32 snd = 0x15;
    s32 v;
    u8* o;
    u8 f;

    if (hit && c != 0x10000) {
        b = FIX_DIV_SIGNED(b, c);
    }
    a = Clamp0(a * 5 / *(s32*)(*(u8**)(r + 0x22C) + 0xE0), 4);
    if (k == 0) {
        hi = 0x100;
    }
    if (*(s32*)(m + 0x25C) == 1 && !(*(u16*)(m + 0x220) >= 0x1A && *(u16*)(m + 0x220) < 0x26) && D_800541D4[*(u16*)(m + 0x220)][1] != 3
        && (*(u16*)(m + 0x260) == 0 || (!(*(u16*)(m + 0x262) >= 0x1A && *(u16*)(m + 0x262) < 0x26) && D_800541D4[*(u16*)(m + 0x262)][1] != 3))) {
        switch (k) {
            case 0:
            case 2:
                snd = 0x1A;
                break;
            case 1:
                snd = 0x1B;
                break;
            case 3:
                snd = 0x1C;
                break;
        }
        func_800C4550(snd, (Racer*)m, hi | 0xA);
    }
    if (hit) {
        o = *(u8**)(r + 0x43C);
        v = o[0x25] - (a * b >> 16);
        if (v <= 0) {
            o[0x25] = 0;
        } else {
            f = o[0x44];
            if (((s8)o[0x25] < 0 && v < 0x80) || (o[0x25] >= 0x40 && v < 0x40)) {
                f |= 0x40;
            }
            o[0x44] = f;
            (*(u8**)(r + 0x43C))[0x25] = v;
        }
    }
    return a;
}
