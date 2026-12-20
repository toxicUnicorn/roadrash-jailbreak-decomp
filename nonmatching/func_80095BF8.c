// Draft (solo, 2026-10-28, from Ghidra): 94 structural of 603 (was 110; 2026-10-29 — n = (place − 1) / 2 before the
// counter condition). The bot target is inline Bot_Target with early returns (the original does not merge "return
// gPlayer1Racer" after the player 2 check with the final one, because there it takes an already loaded value), unk39 ≥
// 4 — an early return, counter 0x2C0 first (frame < threshold), Race_LevelIdx with a single read of unk3C. Remaining:
// the computation order in the counter condition (the original computes the place before the table and computes n again
// in the body, with a fresh read of 0x43C; an inline condition with parameter r gives 112–158), the gBotCatchUp block
// and the unk39 1/3 checks.
// Speed of bot r (limit 0x22C+0xE0) with catch-up to player o (Bot_Target): on the last lap with bit 0x10 in 0x3A0 —
// lowering the limit over time by the level tables; otherwise within gNumRacers places — bursts by the tables, braking
// next to the player (0x45/128), acceleration 0x3A1 by gBotCatchUp; outside — counter 0x2C0
// Чернетка (соло, 2026-10-28, з Ghidra): 94 структурні з 603 (було 110; 2026-10-29 — n = (місце − 1) / 2 перед умовою
// лічильника). Ціль бота — inline Bot_Target з ранніми return (оригінал не зливає «return gPlayer1Racer» після
// перевірки гравця 2 з кінцевим, бо там бере вже завантажене значення), unk39 ≥ 4 — ранній return, лічильник 0x2C0
// першим (frame < поріг), Race_LevelIdx з одним читанням unk3C. Лишилося: порядок обчислення в умові лічильника
// (оригінал рахує місце до таблиці й у тілі рахує n ще раз, зі свіжим читанням 0x43C; inline-умова з параметром r дає
// 112–158), блок gBotCatchUp і перевірки unk39 1/3.
// Швидкість бота r (межа 0x22C+0xE0) з підтягуванням до гравця o (Bot_Target): на останньому колі з бітом 0x10 у 0x3A0
// — зниження межі з часом за таблицями рівня; інакше в межах gNumRacers місць — ривки за таблицями, гальмування поруч
// із гравцем (0x45/128), розгін 0x3A1 за gBotCatchUp; поза межами — лічильник 0x2C0
extern s32 gWaitSpeed[];
extern s32 gWaitSpeed[];
extern s32 gCopModeSpeed[];
extern s32 gCopModeSpeedRolling[];
extern s32 gClassSpeedScale[];
extern s32 gStartBoostTime[];
extern s32 gBotPairGap[];
extern s16 gBotPlaceGap[][2];
extern s16 gBotSlowTblA[][2];
extern s32 gBotSlowTblB[];
extern s8 gBotCatchUp[];
extern u8* gStartVehicle;
extern s32 gBotCatchUpScale;
extern s32 gRollingStart;
extern s32 gBotStepFrame;
extern s32 gRaceQuarter;

// Difficulty table row: level gGameState->difficulty, +6 with mode bit 4, +3 with bit 1
// Рядок таблиць складності: рівень gGameState->difficulty, +6 з бітом 4 режиму, +3 з бітом 1
static inline s32 Race_LevelIdx(void) {
    s32 l = gGameState->difficulty;

    if (!(gGameState->raceMode & 4)) {
        return l + (-(gGameState->raceMode & 1) & 3);
    }
    return l + 6;
}

// The player that bot r catches up with: in a two-player game — the one still in the race; if both are — by r's place
// relative to the midpoint between them (lead — player 2 ahead)
// Гравець, до якого підтягується бот r: у грі вдвох — той, хто ще в гонці; якщо обидва — за місцем r відносно середини
// між ними (lead — гравець 2 попереду)
static inline u8* Bot_Target(u8* r) {
    ObjSlotInfo* a;
    ObjSlotInfo* b;
    s32 lead;
    s32 gap;

    if (gGameState->numPlayers == 2) {
        a = *(ObjSlotInfo**)((u8*)gPlayer1Racer + 0x43C);
        if (a->unk28 != 0 || a->place >= 0xF8) {
            return (u8*)gPlayer2Racer;
        }
        b = *(ObjSlotInfo**)((u8*)gPlayer2Racer + 0x43C);
        if (b->unk28 != 0 || b->place >= 0xF8) {
            return (u8*)gPlayer1Racer;
        }
        lead = *(s32*)((u8*)gPlayer1Racer + 0x144) < *(s32*)((u8*)gPlayer2Racer + 0x144);
        gap = a->place - b->place;
        gap = ABS(gap);
        return (u8*)gRacers[lead != ((*(ObjSlotInfo**)(r + 0x43C))->place
                                    < (*(ObjSlotInfo**)((u8*)gRacers[lead] + 0x43C))->place - gap / 2)];
    }
    return (u8*)gPlayer1Racer;
}

s32 func_80095BF8(u8* r, s32 dt) {
    HitHist* h;
    u8* o;
    u8* s;
    s32 gap;
    s32 t;
    s32 k;
    s32 d;
    s32 v;
    s32 n;
    s32 row;
    s32 col;
    s32 side;
    s32 x;
    s32 y;
    u32 fl;
    u8 lap;

    h = (HitHist*)(r + 0x3BC) + (s8)r[0x3B2] - 1;
    o = Bot_Target(r);
    lap = (*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF;
    if (lap == 2) {
        if (r[0x3A0] & 0x10) {
            if (gGameState->unk39 >= 4) {
                return gWaitSpeed[gGameState->difficulty];
            }
            k = gGameState->difficulty;
            t = (gGameState->frame - *(u16*)((u8*)*(ObjSlotInfo**)(r + 0x43C) + 0x3E) * 0x100) / 300
                - gBotPlaceGap[k][1];
            if (t > 0) {
                t = gBotCatchUpScale * (0x80 - (t / gBotSlowTblA[k][1] + 1) * gBotSlowTblB[k]) / 128;
                if (t < gCopSpeeds[k]) {
                    t = gCopSpeeds[k];
                }
                if (t < *(s32*)(*(u8**)(r + 0x22C) + 0xE0)) {
                    *(s32*)(*(u8**)(r + 0x22C) + 0xE0) = t;
                }
            }
            d = (*(s32*)(r + 0x144) - *(s32*)(o + 0x144)) >> 12;
            v = *(s32*)(*(u8**)(r + 0x22C) + 0xE0);
            if (*(s16*)(r + 0x140) != 0 && d > -0x40 && d < 0xC) {
                *(u16*)(r + 0x140) |= 2;
            }
            if (h->type != 4 || d >= 0 || (h->id >> 5) == 0) {
                return v;
            }
            return gCopSpeeds[gGameState->difficulty];
        }
    } else {
        if (gGameState->unk39 == 1 && gStartVehicle != NULL) {
            return *(s32*)(gStartVehicle + 0x1E0);
        }
        if (gGameState->unk39 == 3 && lap == ((*(ObjSlotInfo**)((u8*)gPlayer1Racer + 0x43C))->unk1 & 0xF)) {
            return 0;
        }
        gap = (*(ObjSlotInfo**)(o + 0x43C))->place - (*(ObjSlotInfo**)(r + 0x43C))->place;
        if (ABS(gap) <= gNumRacers) {
            if ((gGameState->raceMode & 1) && (gCopStartFlags & 1)) {
                if (gRollingStart == 0) {
                    return gCopModeSpeed[gGameState->difficulty];
                }
                return gCopModeSpeedRolling[gGameState->difficulty];
            }
            t = gStartBoostTime[Race_LevelIdx()];
            if (gGameState->frame < (t * 300 >> 16) + 300) {
                **(u8**)(r + 0x43C) |= 1;
                dt = *(s32*)(r + 0x2C0) - dt;
                if (*(s32*)(r + 0x2C0) > 0) {
                    if (dt <= 0) {
                        *(s32*)(r + 0x2C0) = 0;
                        *(u32*)(r + 0x234) &= ~0x200;
                    } else {
                        *(s32*)(r + 0x2C0) = dt;
                    }
                } else {
                    n = ((*(ObjSlotInfo**)(r + 0x43C))->place - 1) / 2;
                    if ((n + 1) * (gBotPairGap[Race_LevelIdx()] * 300 >> 16) < gGameState->frame
                        && !(**(u8**)(r + 0x43C) & 2)) {
                        k = gBotPairGap[Race_LevelIdx()];
                        *(u32*)(r + 0x234) |= 0x200;
                        *(s32*)(r + 0x2C0) = t - n * k * 2;
                        **(u8**)(r + 0x43C) |= 2;
                    }
                }
            } else {
                **(u8**)(r + 0x43C) &= ~1;
                if (*(s32*)(r + 0x144) <= 0) {
                    return 0xA0000;
                }
                d = (*(s32*)(r + 0x144) - *(s32*)(o + 0x144)) >> 12;
                s = *(u8**)(r + 0x43C);
                if (gGameState->raceMode == 0x2C && (s[0] & 0x10)) {
                    return s[0x45] * *(s32*)(*(u8**)(r + 0x22C) + 0xE0) / 128;
                }
                if (s[0] & 8) {
                    v = *(s32*)(o + 0x1E0) + 0xA0000;
                    if (d > 0) {
                        v -= 0xC0000;
                    }
                    fl = *(u32*)(r + 0x234);
                    if (*(s32*)(*(u8**)(r + 0x22C) + 0xE0) - 0x20000 < v) {
                        fl |= 0x200;
                    }
                    *(u32*)(r + 0x234) = fl;
                    return v;
                }
                if (*(s16*)(r + 0x140) != 0 && d > -0x40 && d < 0xC) {
                    v = s[0x45] * *(s32*)(*(u8**)(r + 0x22C) + 0xE0) / 128;
                    r[0x3A0] |= 8;
                    *(u16*)(r + 0x140) |= 2;
                    return v;
                }
                if (r[0x3A0] & 8) {
                    if (gBotStepFrame != gGameState->frame) {
                        gBotStepFrame = gGameState->frame;
                        gRaceQuarter = 3 - (((*(s32*)(o + 0x144) + 0x1000) >> 12) << 2) / gRaceLength;
                    }
                    row = 0;
                    if (gRaceQuarter > 1) {
                        row = gRaceQuarter - 1;
                    }
                    n = (*(ObjSlotInfo**)(o + 0x43C))->place;
                    col = (n - 1) / 3;
                    if (col > 4) {
                        col = 4;
                    }
                    if (gap < 0) {
                        n = gFinishedCount - n;
                    }
                    side = 0;
                    if (gap < 0) {
                        side = 3;
                    }
                    gap = ABS(gap);
                    x = gBotCatchUp[side + col * 4 + row * 0x14];
                    y = gBotCatchUp[(side ^ 1) + col * 4 + row * 0x14];
                    r[0x3A0] &= ~8;
                    r[0x3A1] = (x * (gap - 1) + y * (n - gap + 1)) / n;
                }
                v = *(s32*)(*(u8**)(r + 0x22C) + 0xE0) * ((s8)r[0x3A1] + 0x80) / 128;
                if (*(s16*)(r + 0x140) != 0) {
                    return v;
                }
                return Fix_Mul64(v, gClassSpeedScale[(*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF]);
            }
        }
        return *(s32*)(*(u8**)(r + 0x22C) + 0xE0);
    }
    return 0;
}
