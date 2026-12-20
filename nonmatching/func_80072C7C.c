extern s32 gAnalogAxes[][2];
#define CLAMP_LOHI(v, lo, hi) ((v) + ((((v) - (lo)) >> 31) & ((lo) - (v))) + ((((hi) - (v)) >> 31) & ((hi) - (v))))
s32 func_80072C7C(u8* r, s32 dt) {
    u8* o;
    u8* m;
    u32 fl;
    s32 an;
    s32 on;
    s32 ax;
    s32 c;
    s32 b;
    s32 t;
    s32 clr;
    s32 v;
    s32 n;
    s32 s;

    o = *(u8**)(r + 0x358);
    if (*(s32*)(o + 0x2D0) != 0) {
        return 0;
    }
    fl = *(u32*)(o + 0x230);
    m = *(u8**)(r + 0x22C);
    if (*(s32*)(r + 0x240) == 0) {
        fl &= ~0x300;
    }
    *(u32*)(o + 0x230) = fl;
    an = (fl >> 20) & 1;
    if (an) {
        on = an;
        ax = gAnalogAxes[*(u16*)(r + 0xAC) + (gGameState->numPlayers < 2 ? on : on * 2)][1];
        c = *(s32*)(o + 0x2A0);
        b = (ax < c) << 8;
        if (c < ax) {
            b += 0x200;
        }
        t = 0;
        if (b) {
            t = (*(u32*)(o + 0x230) & b) == 0;
        }
        fl = *(u32*)(o + 0x230) | (b | (t << 7));
        *(u32*)(o + 0x230) = fl;
        clr = 0x300;
        if (b == 0x200) {
            clr = 0x100;
        }
        if (b == 0x100) {
            clr -= 0x100;
        }
        *(u32*)(o + 0x230) = fl & ~clr;
    } else {
        on = 0;
        ax = 0;
    }
    fl = *(u32*)(o + 0x230);
    if (fl & 0x100) {
        v = (fl & 0x200) ? 0 : -*(s32*)(m + 0x1AC);
    } else if (fl & 0x200) {
        v = *(s32*)(m + 0x1AC);
    } else if (an) {
        v = 0;
    } else {
        on = 1;
        c = *(s32*)(o + 0x2A0);
        if (c > 0) {
            v = -*(s32*)(m + 0x1AC);
        } else if (c < 0) {
            v = *(s32*)(m + 0x1AC);
        } else {
            v = 0;
        }
        v <<= 1;
    }
    c = *(s32*)(o + 0x2A0);
    n = Fix_MulInl(v, dt) + c;
    t = 0;
    if (on && !((c > ax || n < ax) && (c < ax || n > ax))) {
        t = 1;
    }
    n = Select01(t, ax, n);
    n = CLAMP_LOHI(n, -0x10000, 0x10000);
    *(s32*)(o + 0x2A0) = n;
    s = 0;
    if (*(s32*)(r + 0x240) > 0x8000) {
        s = -1;
    }
    return s & FIX_DIV_SIGNED(Fix_Mul64(*(s32*)(o + 0x2A0), *(s32*)(m + 0x1B0)), *(s32*)(r + 0x240));
}
