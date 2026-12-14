// func_800C3630 (G): 17 instructions — only registers: r and n in s0/s1 the other way round. The declaration order of
// f/n changes nothing; permuter (600 s, 2026-10-30) — only 15 via new_var (a hack). Also (2026-10-30): s16 n (43),
// *(s16*) without a cast (74), n-- separately (95), n and f before x (95)
// func_800C3630 (G): 17 інструкцій — лише регістри: r і n у s0/s1 навпаки. Порядок оголошень f/n нічого не змінює;
// permuter (600 с, 2026-10-30) — лише 15 через new_var (хак). Також (2026-10-30): s16 n (43), *(s16*) без приведення
// типу (74), n-- окремо (95), n і f до x (95)
void Racer_UpdateKnockdown(u8* r);

#define MDL(r) (*(u8**)((r) + 0x21C))

void func_800C3630(u8* r) {
    u8* f;
    s32 n;
    s32 x;
    s32 t;

    x = ABS(*(s32*)(*(u8**)(r + 0x254) + 0x28C));
    f = *(u8**)(MDL(r) + 4) + *(s32*)(MDL(r) + 0xC) * 12;
    n = (s16)(*(u16*)((*(u8***)(*(u8**)(MDL(r) + 0x28) + 4))[*f] + 0x10) - 1);
    if (x <= 0x138C2) {
        t = Fix_Mul64(x - 0xB2B8, 0x1E8EC);
        t = CLAMP0(t, 0x10000);
        t *= n;
        *(u32*)(MDL(r) + 0x24) |= 8;
        *(s32*)(MDL(r) + 0x10) = t >> 16;
        *(s32*)(MDL(r) + 0x20) = (*(s32*)(MDL(r) + 0x18) * (t - (*(s32*)(MDL(r) + 0x10) << 16))) >> 16;
        *(s32*)(MDL(r) + 0x1C) = 0;
    } else {
        *(u32*)(MDL(r) + 0x24) |= 8;
        *(s32*)(MDL(r) + 0x10) = n;
        *(s32*)(MDL(r) + 0x20) = (*(s32*)(MDL(r) + 0x18) * ((n - *(s32*)(MDL(r) + 0x10)) << 16)) >> 16;
        *(s32*)(MDL(r) + 0x1C) = 0;
        Racer_UpdateKnockdown(r);
    }
}
