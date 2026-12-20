// Draft (overlay G): 76 differing instructions. Control flow matches; r/d and q/ky1 are swapped in the s-registers, and
// the original computes q+0xB8 as (q+0x1F8) − 0x140 from a shared register (CSE of "related values"), ours has GCC fold
// the offset
// Чернетка (оверлей G): 76 розбіжних інструкцій. Потік керування збігається; r/d і q/ky1 у s-регістрах навпаки, а
// оригінал рахує q+0xB8 як (q+0x1F8) − 0x140 від спільного регістра (CSE «пов'язаних значень»), у нас GCC згортає
// зміщення
void func_8008E50C(u8* r) {
    u8* o = *(u8**)(r + 0x21C);
    s32 t = (*(s32*)(o + 0x20) << 16) / *(s32*)(o + 0x18);
    AnimEv* e = &(*(AnimEv**)(o + 4))[*(s32*)(o + 0xC)];
    s32 n = (s16)(*(u16*)((*(u8***)(*(u8**)(o + 0x28) + 4))[e->id] + 0x10) - 1);
    s32 f = (*(s32*)(o + 0x10) << 16) + t;
    u8* q;
    s16* d;
    s32* b;
    s32 kx;
    s32 ky0;
    s32 ky1;
    s32 kz;

    if (r[0x23C] & 0x20) {
        kx = 0x9041;
        ky1 = -0x20F76;
        kz = -0x54DD;
        ky0 = -0xA666;
        q = *(u8**)(*(u8**)(r + 0x254) + 0x358);
    } else {
        q = *(u8**)(r + 0x254);
        kx = -0x41;
        ky1 = -0x1DC36;
        kz = 0x1120;
        ky0 = -0xA666;
    }
    if (*(u32*)(r + 0x228) & 0x10000) {
        kz = 0;
        ky1 = -0x29999;
        d = (s16*)(q + 0x204);
        if (*(u32*)(q + 0x238) & 0x600) {
            b = (s32*)(q + 0x1F8) - 0x50;
        } else {
            b = (s32*)(q + 0x1F8);
        }
        Mat3_CopyS(9, (u16*)(q + 0x1B0), (u16*)(r + 0x1B0));
    } else {
        d = (s16*)(r + 0x1B0);
        *(s32*)(r + 0xB8) = *(s32*)(q + 0x1F8) + *(s32*)(r + 0x244);
        *(s32*)(r + 0xBC) = *(s32*)(q + 0x1FC) + *(s32*)(r + 0x248);
        *(s32*)(r + 0xC0) = *(s32*)(q + 0x200) + *(s32*)(r + 0x24C);
        b = (s32*)(r + 0xB8);
        ky1 = ky0 + Fix_Mul64(ky1 - ky0, f) / n;
    }
    *(s32*)(r + 0xB8) = b[0] + Fix_Mul64(kx, d[0] << 4) + Fix_Mul64(ky1, d[3] << 4) + Fix_Mul64(kz, d[6] << 4);
    *(s32*)(r + 0xBC) = b[1] + Fix_Mul64(kx, d[1] << 4) + Fix_Mul64(ky1, d[4] << 4) + Fix_Mul64(kz, d[7] << 4);
    *(s32*)(r + 0xC0) = b[2] + Fix_Mul64(kx, d[2] << 4) + Fix_Mul64(ky1, d[5] << 4) + Fix_Mul64(kz, d[8] << 4);
    *(s16*)(r + 0x1C2) = *(s16*)(r + 0x1B6);
    *(s16*)(r + 0x1C4) = *(s16*)(r + 0x1B8);
    *(s16*)(r + 0x1C6) = *(s16*)(r + 0x1BA);
    *(s16*)(r + 0x1C2) = -*(s16*)(r + 0x1C2);
    *(s16*)(r + 0x1C4) = -*(s16*)(r + 0x1C4);
    *(s16*)(r + 0x1C6) = -*(s16*)(r + 0x1C6);
    if (*(s32*)(q + 0x1E0) > 0x4FFFF) {
        *(s32*)(r + 0x1E0) = *(s32*)(q + 0x1E0);
    } else {
        *(s32*)(r + 0x1E0) = 0x50000;
    }
}
