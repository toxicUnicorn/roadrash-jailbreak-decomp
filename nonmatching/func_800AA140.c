// func_800AA140 (G): 88 instructions — choosing the smaller overlap and the sign (the original copies via v0/v1), GCC
// combines +0x100 and +0x200 before the division by 0x400 into +0x300; needs a prototype with u8* a, b (and a cast in
// Coll_PushApart)
// 2026-10-30: the "unreachable blocks" 0x800AA2CC and 0x800AA308 in Ghidra are the signed division correction for `/
// 0x400` (bgez; addiu 0x5FF), so the division in Ang_Quadrant is correct; the literal Ghidra form (one Vec3_ScaleS
// after the branches, nested if (!out), `>> 10`) — 126 of 131
// func_800AA140 (G): 88 інструкцій — вибір меншого перекриття й знак (оригінал копіює через v0/v1), +0x100 і +0x200
// перед діленням на 0x400 GCC зводить у +0x300; потрібен прототип з u8* a, b (і приведення у Coll_PushApart)
// 2026-10-30: «недосяжні блоки» 0x800AA2CC і 0x800AA308 у Ghidra — поправка знакового ділення `/ 0x400` (bgez; addiu
// 0x5FF), тож ділення в Ang_Quadrant правильне; дослівна форма Ghidra (один Vec3_ScaleS після гілок, вкладені if
// (!out), `>> 10`) — 126 з 131
void Box_BoundsInPlane(u8* a, u8* b, s32* box);

static inline s32 Ang_Quadrant(s32 a) {
    a = (a & 0xFFF) + 0x100;
    return (a + 0x200) / 0x400;
}

void* func_800AA140(u8* p, u8* q, s32* c, s32* d, u8* e) {
    u8* seg = *(u8**)(p + 0x154);
    s32 A[4];
    s32 B[4];
    s32 out;
    s32 dx0;
    s32 dx1;
    s32 dz0;
    s32 dz1;
    s32 lo;
    s32 lo2;
    s32 fx;
    s32 fz;
    s32 s0;
    s32 s1;
    s32 ang;
    s32 k;

    Box_BoundsInPlane(p + 0xC4, seg, A);
    Box_BoundsInPlane(q + 0xC4, seg, B);
    out = 0;
    dx0 = B[2] - A[0];
    dx1 = A[2] - B[0];
    if (dx0 < 0 || dx1 < 0) {
        out = 1;
    }
    if (!out) {
        dz0 = B[3] - A[1];
        dz1 = A[3] - B[1];
        if (dz0 < 0 || dz1 < 0) {
            out = 1;
        }
    }
    if (out) {
        *d = 0;
        *c = 0;
        return NULL;
    }
    lo = dx1;
    fx = dx0 < lo;
    if (fx) {
        lo = dx0;
    }
    lo2 = dz1;
    fz = dz0 < lo2;
    if (fz) {
        lo2 = dz0;
    }
    if (lo < lo2) {
        s0 = fx << 1;
        Vec3_ScaleS(fx ? -lo : lo, (s16*)(*(u8**)(p + 0x154) + 2), (s32*)e);
    } else {
        k = fz ? -lo2 : lo2;
        s0 = fz ? 3 : 1;
        Vec3_ScaleS(k, (s16*)(*(u8**)(p + 0x154) + 0xE), (s32*)e);
    }
    s1 = s0 ^ 2;
    ang = Fix_Atan2(*(s16*)(seg + 0xE) << 4, *(s16*)(seg + 0x12) << 4);
    s0 = (s0 + Ang_Quadrant(*(s32*)(q + 0x124) - ang + 0x2000)) & 3;
    *d = s0 | 0x200;
    s1 = (s1 + Ang_Quadrant(*(s32*)(p + 0x124) - ang + 0x2000)) & 3;
    *c = s1 | 0x200;
    return q;
}
