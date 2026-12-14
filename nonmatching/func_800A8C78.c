// func_800A8C78 (G): 34 (was 43). Shifting off per player gives the original's pos = off + (base − 0x104) in every
// iteration; remaining: in the original rot[2] and rot[0] are separate givs, parameters r/lim/maxd are spilled to the
// stack
// func_800A8C78 (G): 34 (було 43). Зсув off по гравцях дає оригінальне pos = off + (база − 0x104) у кожній ітерації;
// лишилось: в оригіналі rot[2] і rot[0] — окремі giv, параметри r/lim/maxd вивантажено на стек
s32 func_800A8C78(s32 a, s32 lim, s32 maxd) {
    u8* r = (u8*)a;
    s32 off = 0;
    u32 i = 0;
    s32 res = 0;
    s32 d;

    if (*(u16*)(r + 0x140) & 8) {
        return (*(u16*)(r + 0x140) >> 2) & 1;
    }
    *(s32*)(r + 0x30) = 0x7FFFFFFF;
    do {
        d = Plane_SignedDist(r + 0xB8, (u8*)&gPlayers->rot[2] + off, (u8*)&gPlayers->pos + off);
        if (d > 0x8000 && d < maxd) {
            d = Plane_SignedDist(r + 0xB8, (u8*)&gPlayers->rot[0] + off, (u8*)&gPlayers->pos + off);
            if (ABS(d) < lim) {
                res = 1;
            }
        }
        ((s32*)(r + 0x2C))[i] = d >> 10;
        i++;
        off += sizeof(Player);
    } while (i < gGameState->numPlayers);
    *(u16*)(r + 0x140) |= 8 | (res << 2);
    return res;
}
