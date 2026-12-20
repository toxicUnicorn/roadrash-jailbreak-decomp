#define MAX(a, b) ((a) > (b) ? (a) : (b))
void Player1_StepApproach(void);

void HitHist_React(u8* r, HitHist* h) {
    s32 k;
    s32 s;
    s32 a;
    s32 b;
    s32 grp;
    u8* q;
    u8* o;
    u8* m;
    ObjSlotInfo* slot;

    if (*(u16*)(r + 0xAC) < gGameState->numPlayers && (gGameState->unk39 == 1 || gGameState->unk39 == 2)) {
        Player1_StepApproach();
    } else if (*(s32*)(r + 0x1E0) > 0x8000) {
        grp = (*(u8**)(r + 0x43C))[1] & 0xF;
        if (gGameState->unk39 >= 4 && grp != ((*(u8**)((u8*)gPlayer1Racer + 0x43C))[1] & 0xF)) {
            *(s32*)(r + 0x39C) = *(s32*)(r + 0x240) - 0xA0000;
            if (*(s32*)(r + 0x39C) < 0) {
                *(s32*)(r + 0x39C) = 0;
            }
            q = (u8*)gPlayer1Racer;
            a = *(s32*)(r + 0x158);
            b = *(s32*)(q + 0x158);
            s = (*(s32*)(r + 0x16C) ^ *(s32*)(q + 0x16C)) < 0 ? a + b : a - b;
            if (*(s32*)(r + 0x174) != 0 && *(u16*)(r + 0x16A) == 0) {
                k = *(s32*)(r + 0x1A8) * (s >= 0 ? *(s16*)(r + 0x1A4) : *(s16*)(r + 0x198));
            } else {
                k = 0x39999;
            }
            if (s < 0) {
                k = -k;
            }
            k -= *(s16*)(r + 0x36E) << 5;
            Racer_StartMove(r, NULL, (s16*)(r + 0x368), &k, 1);
            return;
        }
        *(s32*)(r + 0x39C) = 0;
        k = 0;
        if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && grp == 2 && h->id != 0xE0) {
            o = (u8*)&gRacerTbl[h->id];
            k = MAX(ABS(Dist_Approx2D(r, o)), 0x10000);
            if (*(s32*)(o + 0x174) != 0) {
                if (*(u32*)(o + 0x184) & 1) {
                    Vec3_AddScaledS((s32*)(*(u8**)(o + 0x154) + 0x14), (s16*)(*(u8**)(o + 0x154) + 0xE),
                                    *(s32*)(o + 0x15C), (s32*)(r + 0x370));
                } else {
                    Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(*(u8**)(o + 0x154) + 0xE),
                                    Fix_Mul64(*(s32*)(o + 0x16C) < 0 ? -0x10000 : 0x10000, *(s32*)(r + 0x134)),
                                    (s32*)(r + 0x370));
                }
            }
        } else {
            Vec3_AddScaledS((s32*)(r + 0x1F8), (s16*)(r + 0x1C2), Fix_Mul64(0x80000, *(s32*)(r + 0x134)), (s32*)(r + 0x370));
            *(u32*)(r + 0x230) |= 0x40000;
        }
        if (*(u32*)(r + 0x234) & 0x200) {
            *(u32*)(r + 0x234) &= ~0x200;
        }
        if (!(*(u32*)(r + 0x234) & 0x80000)) {
            *(s32*)(r + 0x398) = 0;
            *(s32*)(r + 0x394) = k;
            *(u32*)(r + 0x234) &= ~0x80000;
        }
    }
    m = *(u8**)(r + 0x354);
    if ((h->unk6 & 0x8000) && *(s32*)(m + 0x25C) == 1 && !(*(u16*)(m + 0x220) >= 0x1A && *(u16*)(m + 0x220) < 0x26) &&
        gAnimDefs[*(u16*)(m + 0x220)][1] != 3) {
        slot = *(ObjSlotInfo**)(r + 0x43C);
        Racer_PlayAnim((*(u16*)(r + 0xAC) < gGameState->numPlayers && slot->unk28 != 0 && slot->place < 4 && gGameState->unk39 == 0) ? 1 : 9,
                      (Racer*)m, 2);
    }
    if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
        if (!(gPlayers[*(u16*)(r + 0xAC)].unk228 & 0x44) && gGameState->raceMode != 0x2C) {
            Camera_SetView((u8*)&gPlayers[*(u16*)(r + 0xAC)], 10);
        }
    }
}

#undef MAX
