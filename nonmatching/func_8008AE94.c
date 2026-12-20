// Grid_QueryRadius (ovl_g, search for objects in a 24×24 grid of 2^21 cells around pos within radius r): first draft,
// 334/357, the instruction count is the same. Object types (info >> 5): 0 — gRacerTbl (0x448), 1 — gPassengers (0x274),
// 2+ — list gRacerList[kind] with offset gGridPosOffsets[kind - 2]. Remaining: register allocation (in the original out in
// t9, n in t0, pos in t5, r in s0, grid gCollGrid is chosen by sel in s8; ours spills sel to the stack), the order of
// computations at the start.
// Grid_QueryRadius (ovl_g, пошук об'єктів у сітці 24×24 клітинок по 2^21 навколо pos у радіусі r): перша чернетка,
// 334/357, кількість інструкцій та сама. Типи об'єктів (info >> 5): 0 — gRacerTbl (0x448), 1 — gPassengers (0x274), 2+
// — список gRacerList[kind] зі зсувом gGridPosOffsets[kind - 2]. Лишилось: розподіл регістрів (в оригіналі out у t9, n у t0,
// pos у t5, r у s0, сітка gCollGrid обирається за sel у s8; у нас sel іде в стек), порядок обчислень на початку.
extern s32 gGridOriginX[2];
extern s32 gGridOriginZ[2];
extern u8 gCollGrid[48][24];
extern s32 gGridPosOffsets[];

// XZ distance to pos (approximation: dx + dz - min/2)
// Відстань по XZ до pos (наближення: dx + dz - min/2)
static inline s32 Grid_Dist(s32 x, s32 z, s32* pos) {
    s32 dx = x - pos[0];
    s32 dz = z - pos[2];
    s32 m;

    dx = ABS(dx);
    dz = ABS(dz);
    m = dz;
    if (dx < dz) {
        m = dx;
    }
    return dx + dz - m / 2;
}

void Grid_QueryRadius(u16* out, s32* max, s32* pos, s32 r, u32 mask, u16 self) {
    s32 n = 0;
    s32 gx;
    s32 gz;
    s32 sel;
    s32 h;
    s32 x0;
    s32 x1;
    s32 z0;
    s32 z1;
    s32 x;
    s32 z;
    s32 e;
    s32 info;
    s32 kind;
    s32 i;
    u16 id;
    u8* p;

    gz = ((pos[2] - gGridOriginZ[0]) >> 21) + 11;
    gx = ((pos[0] - gGridOriginX[0]) >> 21) + 11;
    if (gGameState->numPlayers != 1 && ((u32)gx >= 24 || (u32)gz >= 24)) {
        gz = ((pos[2] - gGridOriginZ[1]) >> 21) + 11;
        gz += 24 << (gz >> 31);
    }
    h = r + r / 2;
    sel = (gz >= 24) & (gz < 24 << (gGameState->numPlayers - 1));
    x0 = ((pos[0] - h - gGridOriginX[sel]) >> 21) + 11;
    x1 = ((pos[0] + h - gGridOriginX[sel]) >> 21) + 11;
    z0 = ((pos[2] - h - gGridOriginZ[sel]) >> 21) + 11;
    z1 = ((pos[2] + h - gGridOriginZ[sel]) >> 21) + 11;
    if (x0 < 0) {
        x0 = 0;
    }
    if (z0 < 0) {
        z0 = 0;
    }
    if (x1 >= 24) {
        x1 = 23;
    }
    if (z1 >= 24) {
        z1 = 23;
    }
    if (x0 >= 24 || z0 >= 24 || x1 < 0 || z1 < 0) {
        *max = 0;
        return;
    }
    sel = -sel & 0x18;
    for (z = z0; z <= z1; z++) {
        for (x = x0; x <= x1; x++) {
            for (e = gCollGrid[sel + z][x]; e != 0x80; e = gGridNodes[e * 2]) {
                info = gGridNodes[e * 2 + 1];
                kind = info >> 5;
                if (!(mask & (1 << kind))) {
                    continue;
                }
                switch (kind) {
                case 0:
                    p = (u8*)gRacerTbl + (u16)info * 0x448;
                    if (*(u16*)(p + 0xAC) == self || Grid_Dist(*(s32*)(p + 0xB8), *(s32*)(p + 0xC0), pos) > r) {
                        continue;
                    }
                    for (i = 0; i != n; i++) {
                        if (out[i] == *(u16*)(p + 0xAC)) {
                            break;
                        }
                    }
                    if (i != n) {
                        continue;
                    }
                    out[n++] = *(u16*)(p + 0xAC);
                    break;
                case 1:
                    p = (u8*)&gPassengers[info & 0x1F];
                    if (*(u16*)(p + 0xAC) == self || Grid_Dist(*(s32*)(p + 0xB8), *(s32*)(p + 0xC0), pos) > r) {
                        continue;
                    }
                    for (i = 0; i != n; i++) {
                        if (out[i] == *(u16*)(p + 0xAC)) {
                            break;
                        }
                    }
                    if (i != n) {
                        continue;
                    }
                    out[n++] = *(u16*)(p + 0xAC);
                    break;
                default: {
                    RacerList* l = &gRacerList[(u8)info >> 5];

                    p = (u8*)l->first + l->stride * (info & 0x1F) + gGridPosOffsets[kind - 2];
                    id = *(u16*)p;
                    if (id == self || Grid_Dist(*(s32*)(p + 0xC), *(s32*)(p + 0x14), pos) > r) {
                        continue;
                    }
                    for (i = 0; i != n; i++) {
                        if (out[i] == id) {
                            break;
                        }
                    }
                    if (i != n) {
                        continue;
                    }
                    out[n++] = id;
                    break;
                }
                }
                if (n == *max) {
                    return;
                }
            }
        }
    }
    *max = n;
}
