// Cosine of angle a (4096 steps per circle) in 4.12 format
// Косинус кута a (4096 кроків на коло) у форматі 4.12
static inline s32 Trig_CosS(s32 a) {
    s16* t = (s16*)gSinCosTbl;

    return t[((a & 0xFFF) << 1) | 1];
}

s32 Racer_ResolveHit(u8* r, u8* h, s16* n, s32 a3, s32 fl, s32* imp);

void func_800B12A0(u8* r, s16* dir, s32 c, s32 d, u8* o, s32* v) {
    s32 slide;
    s32 kind;
    s32 dot;
    s32 side;
    s32 save;
    s32 n;
    s32 vol;
    s16* p;

    if (*(u8**)(r + 0x340) == r + 0xAC && !(*(u32*)(r + 0x234) & 0x8000)) {
        return;
    }
    slide = !(*(u32*)(r + 0x230) & 0x8000000) && !(c & 0x200) && (*(u32*)(r + 0x184) & 0x10) &&
            *(s32*)(r + 0x1E0) > gEnvTuning.slideSpdMin;
    if (slide && (*(u32*)(r + 0x238) & 0x400)) {
        p = (s16*)(r + 0x360);
        if (!(*(u32*)(r + 0x238) & 0x2000000)) {
            *(s16*)(r + 0x360) = *(s16*)(r + 0x1C2);
            *(s16*)(r + 0x362) = *(s16*)(r + 0x1C4);
            *(s16*)(r + 0x364) = *(s16*)(r + 0x1C6);
            *(s32*)(r + 0x35C) = *(s32*)(r + 0x1E0);
            *(u32*)(r + 0x238) |= 0x2000000;
        }
        func_8007E868(p, *(s32*)(r + 0x240), Trig_CosS(0x555 - Fix_ArcSin(p[1] << 4)), 0x6A51E);
        Vec3_ScaleS(*(s32*)(r + 0x35C), p, (s32*)(r + 0x1C8));
        return;
    }
    kind = (c & 0x400) ? (slide << 3) | 1 : (slide << 3) | 5;
    dot = Vec3_DotS((s16*)(r + 0x1C2), dir);
    side = 3;
    if (dot >= -0xDDB2) {
        side = (*(s16*)(r + 0x1C2) * dir[2] >= *(s16*)(r + 0x1C6) * dir[0]) << 1;
    }
    save = *(s32*)(o + 4);
    *(s32*)(o + 4) = d;
    if (d < 0) {
        *(s32*)(o + 4) = 0x640000;
    }
    if (Racer_ResolveHit(r, o, dir, side, kind, v)) {
        dot = Fix_Mul64(ABS(dot), *(s32*)(r + 0x1E0));
        if ((c & 0xF) == 8) {
            kind = 0;
        } else {
            kind = ((c & 0xF) == 2 || (c & 0x400)) ? 4 : 6;
        }
        n = func_800A9408(r, dot, kind << 16, 0x10000, side);
        if (*(s32*)(r + 0x1E0) > 0x1017E) {
            switch (c & 0xF) {
                case 2:
                    vol = 0xD;
                    break;
                case 7:
                    vol = 4;
                    break;
                case 6:
                    vol = 0xC;
                    break;
                case 3:
                case 5:
                    if (n >= 3) {
                        vol = 0x11;
                        break;
                    }
                default:
                    vol = ((u8)GetRCnt(0xF2000002) * 5 >> 8) + 0x32;
                    break;
            }
            switch ((c & 0xF0) >> 4) {
                case 1:
                    vol = 0xA;
                    break;
                case 2:
                    vol = 0xB;
                    break;
                case 3:
                    vol = 0xC;
                    break;
                case 4:
                    vol = 0xD;
                    break;
            }
            Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), vol, 0);
            if (*(u16*)(r + 0xAC) < gGameState->numPlayers && *(u32*)(*(u8**)(r + 0x354) + 0x25C) < 2 && gDemoMode == 0) {
                Racer_HitRumble(r, NULL, *(s32*)(r + 0x1E0), 0x165A1C, 1);
            }
            if (n >= 2) {
                Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), 0x31, 0);
            }
        }
        if (side == 0) {
            ObjNode_AddKind1(r, 4);
        } else if (side == 2) {
            ObjNode_AddKind1(r, 3);
        }
    }
    *(s32*)(o + 4) = save;
}
