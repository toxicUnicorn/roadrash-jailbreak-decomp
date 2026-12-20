// Kind2_ReactToPlayer (G): 16 differences in 4 blocks. Two consequences remain of the fact that in the original CSE does not
// carry the value across the choice of o (gPlayer1Racer or its bike 0x354): 1) the original does `side |= 1` as `ori
// s3,s3,1`, while GCC knows side == 0 and emits `li s3,1`; 2) for Vec3_DotS the original loads %hi(gPlayer1Racer) a
// second time, ours keeps it in t2. Did not help: if/else with both assignments of o, static inline with an early
// return, types side u8/u32; permuter (15 min) — nothing.
// Kind2_ReactToPlayer (G): 16 розбіжностей у 4 блоках. Лишились два наслідки того, що в оригіналі CSE не переносить значення
// через вибір o (gPlayer1Racer чи його мотоцикл 0x354): 1) `side |= 1` оригінал робить як `ori s3,s3,1`, а GCC знає
// side == 0 і ставить `li s3,1`; 2) для Vec3_DotS оригінал вдруге завантажує %hi(gPlayer1Racer), у нас він лишається в
// t2.
// Не допомогли: if/else з обома присвоєннями o, static inline з раннім return, типи side u8/u32; permuter (15 хв) —
// нічого.
extern s32 gKind2ReactDelay;

void Kind2_ReactToPlayer(u8* r) {
    u8* o = (u8*)gPlayer1Racer;
    s32 held = r[0x229];
    s32 side = 0;
    s32 dv[3];
    s32 sp;
    s32 d;
    s32 dot;
    s32 a;
    s32 x;
    s32 y;
    s32 z;

    if (*(u32*)(*(u8**)(o + 0x354) + 0x25C) >= 3) {
        o = *(u8**)(o + 0x354);
    }
    dv[0] = *(s32*)(r + 0xB8) - *(s32*)(o + 0xB8);
    dv[1] = *(s32*)(r + 0xBC) - *(s32*)(o + 0xBC);
    dv[2] = *(s32*)(r + 0xC0) - *(s32*)(o + 0xC0);
    sp = ABS(*(s32*)(r + 0x1E0) - *(s32*)(o + 0x1E0));
    if (((u32)*(s32*)(r + 0x16C) >> 31) != (*(s32*)(r + 0x158) < *(s32*)(o + 0x158))) {
        side |= 1;
    }
    x = Fix_MulInl(dv[0], *(s16*)(r + 0x1BC) << 4);
    y = Fix_MulInl(dv[1], *(s16*)(r + 0x1BE) << 4);
    z = Fix_MulInl(dv[2], *(s16*)(r + 0x1C0) << 4);
    d = z + (y + x);
    dot = Vec3_DotS((s16*)((u8*)gPlayer1Racer + 0x1BC), (s16*)(r + 0x1BC));
    if (d < 0 && (a = ABS(d)) < Fix_Mul64(sp, 0x6FC48) && dot < -0xE666) {
        if ((u32)(held - 1) >= 2 && gGameState->frame - *(s32*)(r + 0x224) > gKind2ReactDelay) {
            *(u32*)(r + 0x228) = (side << 16) | (*(u32*)(r + 0x228) & 0xFF00FFFF);
            if (Fix_Mul64(sp, 0x3FDE0) < a) {
                *(u32*)(r + 0x228) = (*(u32*)(r + 0x228) & 0xFFFF00FF) | 0x101;
            } else {
                *(u32*)(r + 0x228) = (*(u32*)(r + 0x228) & 0xFFFF00FF) | 0x201;
            }
            *(s32*)(r + 0x224) = gGameState->frame;
            gKind2ReactDelay = (u32)Rand_Next() % 900 + 300;
        }
    } else if ((u32)(held - 1) < 2) {
        *(u32*)(r + 0x228) = (((side << 16) | (*(u32*)(r + 0x228) & 0xFF00FFFF)) & 0xFFFF00FF) | 1;
    }
}
