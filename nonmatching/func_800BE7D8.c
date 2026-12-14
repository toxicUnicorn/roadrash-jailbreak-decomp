// func_800BE7D8 (G): 33 differences — only a register swap of r (original s4) and best (s3) and the prologue order;
// control flow and instructions match. Reordering declarations, the order of updating bd/best and a local RacerList
// pointer did not help.
// 2026-10-30: u32 best (121), a moving pointer to ids per Ghidra (36), assigning the initial values in Ghidra's order
// (33) — did not help either.
// func_800BE7D8 (G): 33 розбіжності — лише обмін регістрів r (оригінал s4) і best (s3) та порядок прологу; потік
// керування й інструкції збігаються. Перестановки оголошень, порядок оновлення bd/best і локальний покажчик RacerList
// не допомогли.
// 2026-10-30: u32 best (121), рухомий покажчик на ids за Ghidra (36), присвоєння початкових значень у порядку Ghidra
// (33) — теж не допомогли.
void Grid_QueryRadius(u16* out, s32* max, s32* pos, s32 r, u32 mask, u16 self);
s32 Ai_RateTarget(u16 id, u8* r);

u8* func_800BE7D8(u8* r) {
    u16 ids[16];
    s32 n = 16;
    u16 best = 0xE0;
    s32 bd = 0xA0000;
    s32 i;
    s32 d;
    u8* o;

    Grid_QueryRadius(ids, &n, r + 0xB8, 0x3C5997, 0x3B, *(u16*)(r + 0xAC));
    for (i = 0; i < n; i++) {
        d = Ai_RateTarget(ids[i], r);
        if (d < bd) {
            bd = d;
            best = ids[i];
        }
    }
    if (best == 0xE0) {
        if (r[0x1FD] & 0x30) {
            *(s32*)(r + 0x1E4) = 0x26666;
        }
        r[0x1FD] &= ~0x30;
        return NULL;
    }
    if ((best >> 5) == 6) {
        o = (u8*)gPoolObj118.items + (best & 0x1F) * 280;
    } else {
        o = (u8*)gRacerList[best >> 5].first + gRacerList[best >> 5].stride * (best & 0x1F) + 0xAC;
    }
    if (*(s32*)(r + 0x1E0) >= 0x84) {
        bd -= FIX_DIV_SIGNED(*(s32*)(r + 0x134) * 2, *(s32*)(r + 0x1E0));
        if (bd < 0xCCC) {
            *(s32*)(r + 0x1E4) = 0;
            *(s32*)(r + 0x1E0) = 0;
        } else {
            *(s32*)(r + 0x1E4) = FIX_DIV_SIGNED(-*(s32*)(r + 0x1E0), bd);
        }
    }
    if (!(r[0x1FD] & 0x10)) {
        r[0x1FD] |= 0x80;
    }
    r[0x1FD] |= 0x10;
    return o;
}
