extern s32 gGridOriginX[2];
extern s32 gGridOriginZ[2];
extern s32 gGridPosOffsets[];

s32 Grid_FindNearest(u8* p, s32 mask) {
    u16 best;
    s32 bestd;
    u16 id;
    s32 gx;
    s32 gz;
    s32 n;
    s32 base;
    s32 x0;
    s32 x1;
    s32 z1;
    s32 x;
    s32 z;
    s32 k;
    s32 e;
    s32 t;
    u8* o;
    s32 dx;
    s32 dz;
    s32 lo;
    s32 d;
    RacerList* list;
    u16 oid;
    s32* pos;

    best = 0xE0;
    bestd = 0x7FFF0000;
    pos = (s32*)(p + 0xC);
    id = *(u16*)p;
    gx = ((pos[0] - gGridOriginX[0]) >> 21) + 11;
    gz = ((pos[2] - gGridOriginZ[0]) >> 21) + 11;
    if (gGameState->numPlayers != 1) {
        if ((u32)gx < 24 && (u32)gz < 24) {
            n = 1;
            goto found;
        }
        gx = ((pos[0] - gGridOriginX[1]) >> 21) + 11;
        gz = ((pos[2] - gGridOriginZ[1]) >> 21) + 11;
        gz += 24 << (gz >> 31);
    }
    n = 1;
found:
    base = -(((gz < 24) ^ n) & (gz < (24 << (gGameState->numPlayers - 1)))) & 24;
    gz -= base;
    while ((u32)gx < 24 || (u32)gz < 24 || (u32)(gx + n) < 24 || (u32)(gz + n) < 24) {
        z = gz & ((u32)gz >> 31) - 1;
        x0 = gx & ((u32)gx >> 31) - 1;
        x1 = gx + n;
        x1 = (x1 & ((x1 - 24) >> 31)) | ((((u32)(x1 - 24) >> 31) - 1) & 24);
        z1 = gz + n;
        z1 = (z1 & ((z1 - 24) >> 31)) | ((((u32)(z1 - 24) >> 31) - 1) & 24);
        for (; z < z1; z++) {
            for (x = x0; x < x1; x++) {
                for (k = gCollGrid[base + z][x]; k != 0x80; k = gGridNodes[k * 2]) {
                    e = gGridNodes[k * 2 + 1];
                    t = e >> 5;
                    if (!(mask & (1 << t))) {
                        continue;
                    }
                    switch (t) {
                        case 0:
                            o = (u8*)&gRacerTbl[(u16)e];
                            oid = *(u16*)(o + 0xAC);
                            if (oid == id) {
                                continue;
                            }
                            dx = *(s32*)(o + 0xB8) - pos[0];
                            dz = *(s32*)(o + 0xC0) - pos[2];
                            break;
                        case 1:
                            o = (u8*)&gPassengers[e & 0x1F];
                            oid = *(u16*)(o + 0xAC);
                            if (oid == id || *(s32*)(o + 0x25C) != 4) {
                                continue;
                            }
                            dx = *(s32*)(o + 0xB8) - pos[0];
                            dz = *(s32*)(o + 0xC0) - pos[2];
                            break;
                        default:
                            list = gRacerList;
                            o = (u8*)list[t].first + (e & 0x1F) * list[t].stride + gGridPosOffsets[t - 2];
                            oid = *(u16*)o;
                            if (oid == id) {
                                continue;
                            }
                            dx = *(s32*)(o + 0xC) - pos[0];
                            dz = *(s32*)(o + 0x14) - pos[2];
                            break;
                    }
                    dx = ABS(dx);
                    dz = ABS(dz);
                    lo = dz;
                    if (dx < lo) {
                        lo = dx;
                    }
                    d = dx + dz - lo / 2;
                    if (d < bestd) {
                        bestd = d;
                        best = oid;
                    }
                }
            }
        }
        n += 2;
        gx--;
        gz--;
        if (best != 0xE0) {
            return best;
        }
    }
    return best;
}
