
void func_800976C4(u8* r, s32 dt) {
    s32 face;
    s32 hit;
    s16* nrm;
    u8* e;
    u8* s;
    s32 dx;
    s32 dz;
    s32 t;
    s32 v;
    s32 d;
    s16 neg[3];
    u8 lo;

    if (!(*(u32*)(r + 0x228) & 0x80000)) {
        face = 0;
        hit = 0;
        nrm = NULL;
        if (((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) {
            e = gResElemStates + *(u16*)(*(u8**)(r + 0x254) + 0xAC) * 28;
            if (*(s16*)(e + 0x16) != 0 && *(s32*)e == *(s32*)(r + 0x168)) {
                dx = (*(s32*)(e + 4) - *(s32*)(r + 0xB8)) >> 16;
                dz = (*(s32*)(e + 0xC) - *(s32*)(r + 0xC0)) >> 16;
                dx = ABS(dx);
                dz = ABS(dz);
                if (dx < dz) {
                    t = dx;
                    dx = dz;
                    dz = t;
                }
                t = dz + (dz >> 1);
                if (dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6) < 0x32) {
                    if (Vec3_DotS((s16*)(r + 0x1C2), (s16*)(e + 0x10)) <= 0) {
                        face = *(s16*)(e + 0x10) * ((*(s32*)(e + 4) - *(s32*)(r + 0xB8)) >> 16) +
                                   *(s16*)(e + 0x14) * ((*(s32*)(e + 0xC) - *(s32*)(r + 0xC0)) >> 16) >
                               0;
                    }
                    nrm = (s16*)(e + 0x10);
                }
            }
        }
        if ((*(u32*)(r + 0x184) & 1) && *(s32*)(r + 0x174) != 0 && !((*(u32*)(r + 0x24) >> 9) & 1)) {
            s = *(u8**)(r + 0x154);
            v = *(s32*)(r + 0x158);
            lo = s[0x31];
            if ((v > 0 ? s[0x30] : lo) != 0) {
                d = Vec3_DotS((s16*)(r + 0x1C2), (s16*)(*(u8**)(r + 0x154) + 2));
                hit = 0;
                s = *(u8**)(r + 0x154);
                if ((v > s[0x30] << 15 && d > 0) || (v < -(s[0x31] << 15) && d < 0)) {
                    hit = 1;
                }
                if (hit) {
                    nrm = (s16*)(*(u8**)(r + 0x154) + 2);
                    if (d > 0) {
                        neg[0] = -nrm[0];
                        neg[1] = -nrm[1];
                        neg[2] = -nrm[2];
                        nrm = neg;
                    }
                }
            } else {
                e = Route_FindEdge(r);
                if (e != NULL) {
                    hit = 0;
                    if (Vec3_DotS((s16*)(r + 0x1C2), (s16*)(e + 0x10)) <= 0) {
                        hit = *(s16*)(e + 0x10) * ((*(s32*)(e + 4) - *(s32*)(r + 0xB8)) >> 16) +
                                  *(s16*)(e + 0x14) * ((*(s32*)(e + 0xC) - *(s32*)(r + 0xC0)) >> 16) >
                              0;
                    }
                    if (hit) {
                        nrm = (s16*)(e + 0x10);
                    }
                }
            }
        }
        if (hit || face) {
            if (Obj_AlignToNormal(r, nrm, 0x80000) == 2) {
                Racer_PlayAnim(0x2B, (Racer*)r, 3);
            }
        }
    }
    d = Fix_Mul64(*(s32*)(r + 0x244), dt);
    *(s32*)(r + 0x1C8) -= Fix_Mul64(d, *(s32*)(r + 0x1C8));
    *(s32*)(r + 0x1CC) -= Fix_Mul64(d, *(s32*)(r + 0x1CC)) - Fix_Mul64(0x9D087, dt);
    *(s32*)(r + 0x1D0) -= Fix_Mul64(d, *(s32*)(r + 0x1D0));
    d = Vec3_Len((s32*)(r + 0x1C8));
    *(s32*)(r + 0x1E0) = d;
    if (d != 0) {
        Vec3_ScaleToS(RECIP_SIGNED(d), (s32*)(r + 0x1C8), (s16*)(r + 0x1C2));
    }
    Basis_OrthoFromZ(r);
    if ((((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) &&
        !(*(u32*)(r + 0x184) & 1)) {
        if (Route_DirAt(r, *(s32*)(r + 0x15C), *(s32*)(r + 0x158), r + 0x148, (s16*)(r + 0x20A)) == 1) {
            *(s16*)(r + 0x20A) = -*(s16*)(r + 0x20A);
            *(s16*)(r + 0x20C) = -*(s16*)(r + 0x20C);
            *(s16*)(r + 0x20E) = -*(s16*)(r + 0x20E);
        }
    }
    *(u32*)(r + 0x228) &= ~0x80060000;
}
