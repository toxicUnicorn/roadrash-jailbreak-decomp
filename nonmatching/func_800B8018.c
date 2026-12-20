// Draft (solo, 2026-10-29): 111 structural of 998. Temporaries are block-scoped (one variable = one pseudo-register for
// the whole function), the sign by 0x16C — ApplySign. Remaining: registers (in the original lvl in t0, preserved around
// the call, &gRelationWeights hoisted out of loop j), the index gMoodDelta[i - 2] (ours has GCC make a derived loop variable
// from i - 2), the far check.
// Чернетка (соло, 2026-10-29): 111 структурних з 998. Тимчасові — блокові (одна змінна = один псевдорегістр на всю
// функцію), знак за 0x16C — ApplySign. Лишилося: регістри (в оригіналі lvl у t0 зі збереженням навколо виклику,
// &gRelationWeights винесено з циклу j), індекс gMoodDelta[i - 2] (у нас GCC робить з i - 2 похідну змінну циклу), перевірка
// far.
extern u16 gAttackerMasks[];
extern u32 gPlayerHitFlags;
extern u8 gMoodDelta[];
extern u16 gMaxVisibleRivals[];
extern s32 gRelationBits;
extern s32 gRelationWeights[];
extern s32 gAttitudeWeights[];
extern u8 gAttitudeSlots[];
extern u8 gAttitudeOwners[];
s32 Rival_ReactTo(u8* r, s8 lvl, u8* o);
void Rival_PickAttack(u8* p);

u32 Racer_RivalRelFlags(u8* r, u8* o);
void Nibble_AddClamped(u8* p, s32 d);
void Nibble_StepToHigh(u8* p, s32 d);
void Rivals_StepMood(s32 dt) {
    s16 msg[2];
    RacerList* l;
    u8* first;
    s32 n;
    s32 mask;
    u16 side;
    s32 i;
    u8* r;
    ObjSlotInfo* p;
    HitHist* h;

    mask = 0;
    if (gGameState->numPlayers == 2) {
        s32 d = (gPlayer1Racer->unk144 >> 12) - (gPlayer2Racer->unk144 >> 12);
        s32 far;

        side = (u32)d >> 31;
        far = ABS(d) >= 0x339;
        if (!(gPlayerHitFlags & 1) && far) {
            gPlayerHitFlags |= 0x11;
        }
        if (!far & gPlayerHitFlags & 1) {
            gPlayerHitFlags = (gPlayerHitFlags & ~1) | 0x40;
        }
    }
    l = gRacerList;
    first = (u8*)l->first;
    n = *l->count;
    for (i = 0, r = first; i < n; i++, r += 0x448) {
        r[0x353] = 0;
        if (gMaxVisibleRivals[gGameState->numPlayers - 1] < (u16)gVisibleCount && (*(u16*)(r + 0x140) & 0x30)) {
            s32 j;
            u8* o;

            for (j = 0, o = first; j < n; j++, o += 0x448) {
                s32 c = 0;

                if (*(u16*)(o + 0x140) & 0x30) {
                    c = o[0x352] < r[0x352];
                }
                r[0x353] += c;
            }
        }
    }
    for (i = 0, r = first; i < n; i++, r += 0x448) {
        s32 place;
        s32 a;
        s32 q;
        u32 fl;
        s32 sum;
        s32 b;
        s32 j;
        u8* o;
        s32 d;
        s32 last;

        if (r == NULL) {
            continue;
        }
        if (!((*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2)
              || ((*(ObjSlotInfo**)(r + 0x43C))->unk28 == 0 && (*(ObjSlotInfo**)(r + 0x43C))->place < 0xF8))) {
            continue;
        }
        if (*(u8**)(r + 0x358) != NULL && *(s32*)(r + 0x440) != 0) {
            r = *(u8**)(r + 0x358);
        }
        do {
            p = *(ObjSlotInfo**)(r + 0x43C);
            if (p->unkC[3] < p->unkC[2]) {
                u32 kind = (*(Racer**)(r + 0x354))->u25C.animClass;

                if (kind < 3) {
                    p->unkC[3] = p->unkC[3] + 2 < p->unkC[2] ? p->unkC[3] + 2 : p->unkC[2];
                } else if (kind == 4) {
                    p->unkC[3] = p->unkC[3] + 4 < p->unkC[2] ? p->unkC[3] + 4 : p->unkC[2];
                }
            }
            last = *(s32*)(r + 0x440) == 0;
            if (last) {
                r = *(u8**)(r + 0x358);
            }
        } while (last > 0);
        place = (*(ObjSlotInfo**)(r + 0x43C))->place;
        if (!(gRaceStage & 1)) {
            (*(ObjSlotInfo**)(r + 0x43C))->place = Race_GetPlace((Racer*)r, 0);
            r[0x3A0] |= 8;
        }
        p->unk0 &= ~8;
        if (i >= 2 && (gPlayerHitFlags & 0xF0)) {
            if (gPlayerHitFlags & 0x10) {
                s32 t = 0xF - (*(ObjSlotInfo**)(r + 0x43C))->unk10[side ^ 1];

                if (t < 8) {
                    gMoodDelta[i - 2] = t;
                } else {
                    gMoodDelta[i - 2] = 8;
                }
                (*(ObjSlotInfo**)(r + 0x43C))->unk10[side ^ 1] += gMoodDelta[i - 2];
            }
            if (gPlayerHitFlags & 0x40) {
                (*(ObjSlotInfo**)(r + 0x43C))->unk10[side ^ 1] -= gMoodDelta[i - 2];
            }
            (*(ObjSlotInfo**)(r + 0x43C))->unk10[0] = CLAMP_LOHI((*(ObjSlotInfo**)(r + 0x43C))->unk10[0], -15, 15);
            (*(ObjSlotInfo**)(r + 0x43C))->unk10[1] = CLAMP_LOHI((*(ObjSlotInfo**)(r + 0x43C))->unk10[1], -15, 15);
        }
        if (*(s16*)(r + 0x140) == 0) {
            continue;
        }
        if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2
            && !(r[0x3A0] & 0x10)) {
            continue;
        }
        if ((gGameState->raceMode & 1) && *(u16*)(r + 0xAC) < gGameState->numPlayers) {
            Cop_CheckArrests(r);
            if ((*(ObjSlotInfo**)(r + 0x43C))->unk28 != 0) {
                continue;
            }
        }
        if ((*(u32*)(r + 0x230) & 0x18000000) != 0x8000000 || gRaceStage == 0) {
            continue;
        }
        a = p->unk4 + dt;
        q = (a >> 16) / p->unk3;
        p->unk4 = a;
        h = (HitHist*)(r + (s8)r[0x3B2] * 8 + 0x3B4);
        if (q != 0) {
            Nibble_StepToHigh(&p->unk2, q);
        }
        if (p->unk3 << 16 < p->unk4) {
            p->unk4 -= p->unk3 << 16;
        }
        sum = 0;
        fl = Racer_PlaceFlags((Racer*)r, place) | p->unk44;
        p->unk44 = 0;
        for (b = 0; b < 7; b++) {
            if (fl & (1 << b)) {
                sum += (gRelationBits << (b * 4)) >> 28;
            }
        }
        if (fl & 0x20) {
            if ((p->unk3D >> 4) >= 2) {
                p->unk3D = (p->unk3D & 0xF) | (((p->unk3D >> 4) - 1) << 4);
            }
        }
        if (fl & 0x40) {
            u8 hi = p->unk3D >> 4;

            if (hi >= 3) {
                p->unk3D = (p->unk3D & 0xF) | ((hi - 2) << 4);
            } else if (hi >= 2) {
                p->unk3D = (p->unk3D & 0xF) | ((hi - 1) << 4);
            }
        }
        for (j = 0, o = first; j < n; j++, o += 0x448) {
            if (i != j && o != NULL) {
                u32 rel = Racer_RivalRelFlags(r, o);

                if (rel != 0) {
                    s32 add = 0;

                    for (b = 0; b < 13; b++) {
                        if (rel & (1 << b)) {
                            sum += (gRelationWeights[b / 8] << ((b & 7) * 4)) >> 28;
                            add += (gAttitudeWeights[b / 8] << ((b & 7) * 4)) >> 28;
                        }
                    }
                    if (add != 0) {
                        u32 k = gAttitudeSlots[*(u16*)(o + 0xAC)];
                        s8 t = p->unk10[k] + add;

                        p->unk10[k] = CLAMP_LOHI(t, -15, 15);
                    }
                }
            }
        }
        if (sum != 0) {
            Nibble_AddClamped(&p->unk2, sum);
        }
        if ((u32)(h->type - 10) < 6 && IdSet_Contains(h->id, *(u32*)(r + 0x390))) {
            Nibble_AddClamped(&p->unk3D, 1);
        }
        if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2) {
            Racer_ReactToHit((Racer*)r);
            continue;
        }
        if ((u32)(h->type - 3) >= 14 || (*(ObjSlotInfo**)(r + 0x43C))->unk28 != 0) {
            continue;
        }
        d = (*(s32*)(r + 0x144) - gPlayer1Racer->unk144) >> 12;
        if (gGameState->numPlayers == 2) {
            s32 d2;

            d = ABS(d);
            d2 = (*(s32*)(r + 0x144) - gPlayer2Racer->unk144) >> 12;
            if (ABS(d2) < d) {
                d = ABS(d2);
            }
        }
        if ((u32)(d + 0x3F) < 0x4B) {
            if (h->type != 4 && h->id < gGameState->numPlayers) {
                continue;
            }
            if (r[0x353] < gMaxVisibleRivals[gGameState->numPlayers - 1] || *(u16*)(r + 0xAC) < gGameState->numPlayers) {
                mask |= 1 << i;
                continue;
            }
        } else if (r[0x353] < gMaxVisibleRivals[gGameState->numPlayers - 1]) {
            continue;
        }
        p->unk0 |= 8;
    }
    if ((gGameState->raceMode & 1) && (gCopStartFlags & 0x1F)) {
        for (i = 0; i < (s32)gGameState->numPlayers; i++) {
            if ((gRacers[i]->unk43C->unk1 & 0xF) == 2 && (gRacers[i]->unk230 & 0x8000000)) {
                mask = 0;
            }
        }
    }
    for (i = 0, r = first; i < n; i++, r += 0x448) {
        p = *(ObjSlotInfo**)(r + 0x43C);
        *(s32*)(r + 0x390) = 0;
        p->unk40 = 0;
        *(u16*)&p->pad42 = 0;
        p->unk47 = 0x1F;
        p->unk46 = 0x1F;
        h = (HitHist*)(r + (s8)r[0x3B2] * 8 + 0x3B4);
        h->unk6 &= ~0x4000;
    }
    for (i = 0, r = first; i < n; i++, r += 0x448) {
        if ((mask >> i) & 1) {
            s32 best = 0x13;
            s8 lvl = -15;
            s32 j;
            u8* o;

            p = *(ObjSlotInfo**)(r + 0x43C);
            for (j = 0; j < 20; j++) {
                if (lvl < p->unk10[j]) {
                    u32 k = gAttitudeOwners[j];

                    if (k != *(u16*)(r + 0xAC) && k != 0x1F) {
                        o = (u8*)gRacerTbl + k * 0x448;
                        if (Racer_CanReachPoint(o + 0xAC, (Racer*)r)) {
                            lvl = p->unk10[j];
                            best = k;
                        }
                    }
                }
            }
            if (best < gNumRacers) {
                s32 ok;

                o = (u8*)gRacerTbl + best * 0x448;
                ok = 1;
                if (*(u16*)(o + 0xAC) < gGameState->numPlayers && gGameState->raceMode != 0x24
                    && gGameState->raceMode != 0x2C) {
                    s32 m = gAttackerMasks[best] & (0xFFFF - (1 << (*(u16*)(r + 0xAC) - 1)));

                    if ((m & -m) != m) {
                        ok = m < 1;
                    }
                    gAttackerMasks[*(u16*)(o + 0xAC)] &= ~(1 << (*(u16*)(r + 0xAC) - 1));
                }
                if (ok) {
                    Rival_ReactTo(r, lvl, o);
                }
            }
        }
    }
    for (i = 0; i < gGameState->numPlayers; i++) {
        u8* bike;
        u8* o;
        u8* x;
        s32 m;
        s32 k;
        s32 a;

        r = (u8*)gRacers[i];
        if (gGameState->monkey[i] != 2) {
            continue;
        }
        bike = *(u8**)(r + 0x358);
        if ((*(Racer**)(bike + 0x354))->u25C.animClass >= 2) {
            continue;
        }
        if (gAttackerMasks[i] == 0) {
            if (gGameState->numPlayers < 2) {
                continue;
            }
            o = (u8*)gRacers[i == 0];
            x = o + ((s8)o[0x3B2] - 1) * 8;
            if (*(u16*)(x + 0x3BC) != 0x10) {
                continue;
            }
            if (*(u16*)(x + 0x3BE) != *(u16*)(r + 0xAC)) {
                continue;
            }
        }
        x = bike + ((s8)bike[0x3B2] - 1) * 8;
        if (*(u16*)(x + 0x3BC) == 0x10) {
            continue;
        }
        m = gAttackerMasks[i];
        if (gAttackerMasks[i] == 0) {
            k = i == 0;
            goto check;
        }
        for (k = 1; m != 0; k++) {
            if ((m >> (k - 1)) & 1) {
            check:
                o = (u8*)gRacerTbl + k * 0x448;
                if (*(u32*)(o + 0x168) == *(u32*)(r + 0x168)
                    && ((*(u32*)(o + 0x168) >> 16) == 0 || *(s32*)(o + 0x150) == *(s32*)(r + 0x150))) {
                    a = *(s32*)(o + 0x158) - *(s32*)(r + 0x158);
                    a = ApplySign(*(s32*)(r + 0x16C), a);
                } else {
                    a = Plane_SignedDist(o + 0xB8, r + 0x1B0, r + 0xB8);
                }
                if (a > 0) {
                    Rival_PickAttack((u8*)(*(Racer**)(r + 0x358))->unk43C);
                    msg[0] = 0x10;
                    msg[1] = k;
                    HitHist_Push(msg, 2, *(Racer**)(r + 0x358));
                    break;
                }
                m &= 0xFFFF - (1 << (k - 1));
            }
        }
    }
    gAttackerMasks[1] = 0;
    gAttackerMasks[0] = 0;
    gPlayerHitFlags &= ~0xF0;
}
