// func_800C569C (G, 2026-10-29: 22 structural, declarations updated to match src — Racer* and Unk6198): 133 differences
// due to register allocation: in the original sz is kept in s0 (as if it lives across the call to Blink_Update), so g &
// 0xF does not fit in the s-registers and is on the stack (frame 0x50); ours has frame 0x48, g in fp.
// func_800C569C (G, 2026-10-29: 22 структурні, оголошення оновлено під src — Racer* і Unk6198): 133 розбіжності через
// розподіл регістрів: в оригіналі sz тримається в s0 (наче живе через виклик Blink_Update), тому g & 0xF не вміщається
// в s-регістри й лежить на стеку (кадр 0x50); у нас кадр 0x48, g у fp.

void func_800C569C(Racer* r_, s32 g, s32 ang, s32 k) {
    u8* r = (u8*)r_;
    RacerList* l = gRacerList;
    u8* e = (u8*)l->first;
    s32 n = *l->lastIndex;
    u8* b = (u8*)&gDashRects[k];
    s32 v[3];
    s32 sz;
    u8 fl;

    for (; n >= 0; n--) {
        if (*(s16*)(e + 0x140) != 0 && *(u16*)(e + 0xAC) != k) {
            if (*(u32*)(*(u8**)(e + 0x354) + 0x25C) < 3) {
                v[0] = *(s32*)(e + 0xB8) - *(s32*)(r + 0xB8);
                v[1] = *(s32*)(e + 0xBC) - *(s32*)(r + 0xBC);
                v[2] = *(s32*)(e + 0xC0) - *(s32*)(r + 0xC0);
            } else {
                v[0] = *(s32*)(*(u8**)(e + 0x354) + 0xB8) - *(s32*)(r + 0xB8);
                v[1] = *(s32*)(*(u8**)(e + 0x354) + 0xBC) - *(s32*)(r + 0xBC);
                v[2] = *(s32*)(*(u8**)(e + 0x354) + 0xC0) - *(s32*)(r + 0xC0);
            }
            if (*(u16*)(e + 0xAC) < gGameState->numPlayers && k == *(u16*)(e + 0xAC)) {
                sz = 0;
            } else if (((*(u8**)(e + 0x43C))[1] & 0xF) == (g & 0xF)) {
                sz = 2;
            } else if (((*(u8**)(e + 0x43C))[1] & 0xF) == 2) {
                sz = 4;
            } else if (gGameState->raceMode == 0x2C) {
                sz = 4;
            } else {
                sz = 3;
            }
            fl = gGameState->raceMode;
            if (((fl & 0x10) && *(u16*)(e + 0xAC) == (k ^ 1))
                || ((fl & 1) && *(u16*)(e + 0xAC) != k && *(u16*)(e + 0xAC) == (u8)gGameState->rival)) {
                Blink_Update((Blink*)(b + 0x40));
                if (*(s32*)(b + 0x50) == 0) {
                    goto next;
                }
                sz = 5;
            }
            Map_DrawMarker(v, ang, k, sz);
        }
    next:
        e += l->stride;
    }
    v[2] = 0;
    v[1] = 0;
    v[0] = 0;
    Map_DrawMarker(v, ang, k, 0);
}
