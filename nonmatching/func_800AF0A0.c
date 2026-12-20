// func_800AF0A0 (G): 78 instructions — r and f in s0/s1 the other way round; in the original d (a3) is separate from
// len (a2): move a3,a2 / negu a3,a2 / move a2,a3
// func_800AF0A0 (G): 78 інструкцій — r і f у s0/s1 навпаки; в оригіналі d (a3) окремо від len (a2): move a3,a2 /
// negu a3,a2 / move a2,a3
s32 Racer_ResolveHit(u8* r, u8* h, s16* n, s32 a3, s32 fl, s32* imp);

void func_800AF0A0(u8* r, u16* o, s16* p, u32 k, s32 e, s32* g) {
    s32 v[3];
    s32 alt;
    s32 m;
    s32 len;
    s32 f;
    s32 spd;
    s32 lim;
    s32 d;
    s16* dir;

    alt = (k & 5) == 1;
    m = -alt;
    len = *(s32*)(r + 0x130) + (m & (*(s32*)(r + 0x134) - *(s32*)(r + 0x130)));
    d = len;
    dir = (s16*)(r + 0x1B0 + (m & 0xC));
    if (k < 2) {
        d = -len;
    }
    Vec3_AddScaledS((s32*)(r + 0xB8), dir, d, v);
    f = 0;
    if (*(u16**)(r + 0x340) == o) {
        f = r[0x235] >> 7;
    }
    spd = *(s32*)(r + 0x1E0);
    if (Racer_ResolveHit(r, o, p, k, e ? 1 : 3, g)) {
        f = !f && (*(u32*)(r + 0x234) & 0x8000) && *(u16**)(r + 0x340) == o;
        lim = (*o >> 5) == 6 ? 0x30000 : 0x8000;
        if (alt || f) {
            func_800A9408(r, spd, lim, 0x10000, k);
        } else {
            func_800A9408(r, spd >> 2, lim, 0x10000, k);
        }
    }
}
