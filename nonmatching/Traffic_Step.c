// Traffic_Step (G, 2026-10-28, from Ghidra): 23 structural differences of 562 — scheduling and registers: placement of
// the distance checks to the player (−0x140000…0x280000 / 0…0x5A0000), the order of lhu in negating directions, several
// moves near Fix_Div; permuter (15 min) gave only hacks with new_var. In src the prototype is `void Traffic_Step(void*
// a)`, here dt
// Traffic_Step (G, 2026-10-28, з Ghidra): 23 структурні розбіжності з 562 — планування й регістри: розміщення перевірок
// відстані до гравця (−0x140000…0x280000 / 0…0x5A0000), порядок lhu у запереченні напрямків, кілька move біля Fix_Div;
// permuter (15 хв) дав лише хаки з new_var. У src прототип — `void Traffic_Step(void* a)`, тут dt
extern s32 gCopStartLimits[];
u8* func_800BE7D8(u8* r);
void Traffic_TryLaneChange(u8* r, s32 dt);

void Traffic_StepJunction(u8* r, s32 a, s32 force);
void Traffic_Honk(u8* r, u16* id);
// Traffic movement step for list gRacerList[3] over time dt. For each visible vehicle (Obj_CheckVisible): speed 0x1E0
// grows by acceleration 0x1E4 × dt (in mode unk39 1–2 slow vehicles of kind 0/0xF stop, the others brake with −0x26666
// near the player). Speed cap: 0x8F0D8 if flag 8 is set in 0x1FD; when bit 0 of raceMode is set and field 0xB4 is 0 — a
// limit derived from the difficulty (gCopStartLimits) and the speed of the player's racer, and the vehicle stops if
// Traffic_IsClearOfRacer returns non-zero. Then advances the route point (Route_AdvanceBy); on a new section takes its
// directions (reversed if the dot product is negative) and angle 0x124; smoothly shifts the lateral offset 0x158
// towards a random one (Traffic_LateralOffset), sets position 0xB8 and handles collisions (func_800BE7D8, Traffic_IsOutOfSight). A
// vehicle that is no longer visible or has reached the end of the section is passed to ObjPool_Free(…, 3)
// Крок руху трафіку зі списку gRacerList[3] за час dt. Для кожної видимої машини (Obj_CheckVisible): швидкість 0x1E0
// зростає на прискорення 0x1E4 × dt (у режимі unk39 1–2 повільні машини виду 0/0xF зупиняються, решта біля гравця
// гальмує з −0x26666). Межа швидкості: 0x8F0D8, якщо в 0x1FD встановлено прапорець 8; коли встановлено біт 0 raceMode і
// поле 0xB4 дорівнює 0 — межа, що залежить від складності (gCopStartLimits) і швидкості гонщика гравця, а якщо Traffic_IsClearOfRacer
// повертає не нуль, машина зупиняється. Далі просуває точку маршруту (Route_AdvanceBy); на новій ділянці бере її
// напрямки (обернені, якщо скалярний добуток від’ємний) і кут 0x124; плавно зсуває бічне зміщення 0x158 до випадкового
// (Traffic_LateralOffset), ставить позицію 0xB8 й обробляє зіткнення (func_800BE7D8, Traffic_IsOutOfSight). Машину, якої вже не видно
// або яка доїхала до кінця ділянки, передає у ObjPool_Free(…, 3)
void Traffic_Step(s32 dt) {
    RacerList* l = &gRacerList[3];
    s32 n = *l->lastIndex;
    u8* e = (u8*)l->first;
    s32 fl;
    s32 boost;
    s32 kind;
    s32 dist;
    s32 k;
    s32 top;
    s32 dot;
    s32 side;
    s32 rate;
    s32 maxd;
    s32 lim;
    s32 t;
    s32 step;
    u8* seg0;
    u8* seg;
    s32 pos;
    s32 key;
    s32 want;
    s32 cur;
    u8 f;
    u8* hit;
    Racer* pl;
    s32 v[4];

    for (; n >= 0; n--, e += l->stride) {
        if (e == NULL || *(u16*)(e + 0xAC) == 0 || Traffic_IsOnTrack((Racer*)e) == 0) {
            continue;
        }
        *(s16*)(e + 0x140) = Obj_CheckVisible(e + 0xAC);
        if (*(s16*)(e + 0x140) == 0) {
            ObjPool_Free(e + 0xAC, 3);
            continue;
        }
        fl = 0;
        ((Racer*)e)->unk1D4[0] = ((Racer*)e)->x;
        ((Racer*)e)->unk1D4[1] = ((Racer*)e)->y;
        ((Racer*)e)->unk1D4[2] = ((Racer*)e)->z;
        boost = 0;
        if ((gGameState->raceMode & 1) && *(s32*)(e + 0xB4) == 0) {
            boost = 1;
            if (Traffic_IsClearOfRacer(e) != 0) {
                *(s32*)(e + 0x1E4) = 0;
                *(s32*)(e + 0x1E0) = 0;
            }
        }
        if ((u32)(gGameState->unk39 - 1) < 2) {
            kind = *(s32*)(e + 0xB4);
            if (kind == 0 || kind == 0xF) {
                if (*(s32*)(e + 0x1E0) < 0x83 && *(s32*)(e + 0x1E4) < 0x83) {
                    *(s32*)(e + 0x1E4) = 0;
                    *(s32*)(e + 0x1E0) = 0;
                    continue;
                }
            } else if (gPlayer1Racer->unk43C->unk28 == 0) {
                dist = *(s32*)(e + 0x170) - (gCheckpoint1Pos << 16);
                if ((*(s32*)(e + 0x16C) ^ gRaceDir) >= 0) {
                    if (dist > -0x140000) {
                        if (dist <= 0x27FFFF) {
                            *(s32*)(e + 0x1E4) = -0x26666;
                        }
                    }
                } else if (dist > 0) {
                    if (dist < 0x5A0000) {
                        *(s32*)(e + 0x1E4) = -0x26666;
                    }
                }
            }
        }
        *(s32*)(e + 0x1E0) += Fix_Mul64(*(s32*)(e + 0x1E4), dt);
        if (*(s32*)(e + 0x1E0) < 0) {
            *(s32*)(e + 0x1E4) = 0;
            *(s32*)(e + 0x1E0) = 0;
        } else {
            if (!boost && (e[0x1FD] & 8) && *(s32*)(e + 0x1E0) > 0x8F0D8) {
                *(s32*)(e + 0x1E0) = 0x8F0D8;
            } else {
                lim = 0x141DDD;
                if (boost) {
                    k = gCopStartLimits[gGameState->difficulty];
                    top = FIX_DIV_SIGNED(0x9C0000, k);
                    pl = gRacers[(gPlayer1Racer->unk43C->unk1 & 0xF) != 2];
                    if (pl != NULL) {
                        top -= *(s32*)((u8*)pl + 0x1E0);
                        lim = 0x10000;
                        if (top > 0xFFFF) {
                            lim = top;
                        }
                    }
                }
                if (*(s32*)(e + 0x1E0) < lim) {
                    goto moved;
                }
                *(s32*)(e + 0x1E0) = lim;
            }
            *(s32*)(e + 0x1E4) = 0;
        }
    moved:
        seg0 = *(u8**)(e + 0x154);
        pos = *(s32*)(e + 0x15C);
        key = *(u16*)(e + 0x16A);
        step = Fix_Mul64(dt, *(s32*)(e + 0x1E0));
        seg = Route_AdvanceBy(e + 0xAC, e + 0x148, step);
        if (seg0 != seg) {
            dot = Vec3_DotS((s16*)(seg + 0xE), (s16*)(e + 0x1C2));
            *(s16*)(e + 0x1BC) = *(s16*)(seg + 0xE);
            *(s16*)(e + 0x1BE) = *(s16*)(seg + 0x10);
            *(s16*)(e + 0x1C0) = *(s16*)(seg + 0x12);
            *(s16*)(e + 0x1B0) = *(s16*)(seg + 2);
            *(s16*)(e + 0x1B2) = *(s16*)(seg + 4);
            *(s16*)(e + 0x1B4) = *(s16*)(seg + 6);
            *(s16*)(e + 0x1C2) = *(s16*)(seg + 0xE);
            *(s16*)(e + 0x1C4) = *(s16*)(seg + 0x10);
            *(s16*)(e + 0x1C6) = *(s16*)(seg + 0x12);
            if (dot < 0) {
                fl |= 2;
                *(s16*)(e + 0x1C6) = -*(s16*)(e + 0x1C6);
                *(s16*)(e + 0x1C2) = -*(s16*)(e + 0x1C2);
                *(s16*)(e + 0x1BE) = -*(s16*)(e + 0x1BE);
                *(s16*)(e + 0x1C4) = -*(s16*)(e + 0x1C4);
                *(s16*)(e + 0x1B0) = -*(s16*)(e + 0x1B0);
                *(s16*)(e + 0x1BC) = -*(s16*)(e + 0x1BC);
                *(s16*)(e + 0x1C0) = -*(s16*)(e + 0x1C0);
                *(s16*)(e + 0x1B4) = -*(s16*)(e + 0x1B4);
                *(s16*)(e + 0x1B2) = -*(s16*)(e + 0x1B2);
            }
            *(s16*)(e + 0x1B6) = *(s16*)(seg + 8);
            *(s16*)(e + 0x1B8) = *(s16*)(seg + 0xA);
            *(s16*)(e + 0x1BA) = *(s16*)(seg + 0xC);
            *(s16*)(e + 0x1B6) = -*(s16*)(e + 0x1B6);
            *(s16*)(e + 0x1BA) = -*(s16*)(e + 0x1BA);
            *(s16*)(e + 0x1B8) = -*(s16*)(e + 0x1B8);
            *(s32*)(e + 0x124) = Fix_Atan2(*(s16*)(e + 0x1BC) << 4, *(s16*)(e + 0x1C0) << 4);
            *(s32*)(e + 0x128) = Trig_SinCosInl(*(s32*)(e + 0x124), 1);
            *(s32*)(e + 0x12C) = Trig_SinCosInl(*(s32*)(e + 0x124), 0);
        } else if ((*(s32*)(e + 0x16C) > 0 && step >= *(s32*)(seg0 + 0x20) - pos) ||
                   (*(s32*)(e + 0x16C) < 0 && step >= pos)) {
            goto drop;
        }
        if (Traffic_IsOnTrack((Racer*)e) == 0) {
            continue;
        }
        RoutePos_FromAt(e + 0x1C2, (RouteAt*)(e + 0x148), (RoutePos*)(e + 0x168));
        side = Obj_FindInterval((Obj1F0*)e);
        Route_UpdateMove(e, 0, 0, side);
        Obj_UpdateZones((Obj1F0*)e, 0, side);
        Obj_UpdateShade(e);
        Obj_SetRouteEnt((Unk3AF9C*)(e + 0xAC), 1, 0);
        *(s32*)(e + 0x144) = Racer_TrackDist(e + 0xAC);
        Vec3_AddScaledS((s32*)(seg + 0x14), (s16*)(seg + 0xE), *(s32*)(e + 0x15C), v);
        want = ABS(Traffic_LateralOffset(e)); // the macro calls the function three times, like the original / макрос викликає функцію тричі, як і оригінал
        if (*(s8*)(e + 0x1FC) < 0) {
            want = -want;
        }
        cur = ABS(*(s32*)(e + 0x158));
        if (want != cur) {
            if ((e[0x1FD] & 0x10) && *(s32*)(e + 0x1E0) >= 0x84) {
                rate = FIX_DIV_SIGNED(*(s32*)(e + 0x1E0), 0x50000);
            } else {
                rate = FIX_DIV_SIGNED(*(s32*)(e + 0x1E0), 0xA0000);
            }
            maxd = Fix_Mul64(dt, rate);
            t = want - ABS(cur);
            t = ABS(t);
            if (t > maxd) {
                t = maxd;
            }
            if (cur < want) {
                cur += t;
            } else {
                cur -= t;
            }
            fl |= 2;
            *(s32*)(e + 0x158) = cur;
            fl |= ((e[0x1FE] & 2) && ABS(t) > 0x1000) << 2;
        }
        f = e[0x1FE];
        if (!(fl & 4)) {
            f &= ~2;
        }
        e[0x1FE] = f;
        if ((fl & 2) || key != *(u16*)(e + 0x16A)) {
            if (*(s32*)(e + 0x16C) > 0) {
                *(s32*)(e + 0x158) = ABS(*(s32*)(e + 0x158));
            } else {
                *(s32*)(e + 0x158) = -ABS(*(s32*)(e + 0x158));
            }
        }
        if (*(s8*)(e + 0x1FC) < 0) {
            *(s32*)(e + 0x158) = -cur;
        }
        Vec3_AddScaledS(v, (s16*)(seg + 2), *(s32*)(e + 0x158), (s32*)(e + 0xB8));
        fl |= Obj_CheckOncoming(e);
        hit = func_800BE7D8(e);
        if (hit != NULL && (e[0x1FD] & 0x10)) {
            if (!(fl & 1)) {
                Traffic_Honk(e, (u16*)hit);
            }
            if (Traffic_IsOutOfSight((Racer*)e, (RacerSub*)hit) != 0) {
            drop:
                *(s16*)(e + 0x140) = 0;
                ObjPool_Free(e + 0xAC, 3);
                continue;
            }
        }
        if (*(s32*)(e + 0x1E0) < (0x141DDD << boost) >> 1 && !(e[0x1FD] & 0x11)) {
            *(s32*)(e + 0x1E4) = 0x26666;
        }
        Traffic_StepJunction(e, dt, seg0 != seg);
        e[0x1FD] &= 0x7F;
        Obj_UpdateBox((Racer*)e);
        Traffic_TryLaneChange(e, dt);
    }
}
