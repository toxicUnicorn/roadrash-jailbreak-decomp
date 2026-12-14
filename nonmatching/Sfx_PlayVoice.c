// Draft of Sfx_PlayVoice (racesnd, 697 instructions): control flow, calls and the frame (all stack slots) match, 33
// difference blocks, mostly a shift of data addresses (the function is 3 instructions longer). Remaining: cand[0] for 2
// players — in the original a single insertion with a re-read of p->unk1 in the branch numPlayers != 2 (GCC reduces the
// ternary operator to a copy of fl); the original reads o->unk43C before q->unkAC; the sign of the route.dir difference
// goes through a temporary copy (move v1,a2 / negu / move a2,v1); the found check before the inner loop is one
// instruction earlier
// Чернетка Sfx_PlayVoice (racesnd, 697 інструкцій): потік керування, виклики й кадр (усі слоти стека) збігаються, 33
// блоки розбіжностей, переважно зсув адрес даних (функція на 3 інструкції довша).
// Лишилося: cand[0] для 2 гравців — в оригіналі одна вставка з перечитуванням p->unk1 у гілці numPlayers != 2
// (тернарний оператор GCC зводить до копії fl); o->unk43C оригінал читає до q->unkAC; знак різниці route.dir — через
// тимчасову копію (move v1,a2 / negu / move a2,v1); перевірка found перед внутрішнім циклом стоїть на одну інструкцію
// раніше
extern s32 D_8005B440;
extern u8 D_800D38B0[];
s32 Grid_FindNearest(void* p, s32 k);
s32 Racer_CanInteractRival(u8* r, u8* o, s32 d);
void func_800B92C0(u8* p);
void HitHist_Push(s16* q, s32 a, Racer* e);
s32 Plane_SignedDist(u8* a, u8* b, u8* c);

// An entry of the racer's hit history (from 0x3BC, 8 bytes each)
// Запис історії ударів гонщика (з 0x3BC, по 8 байтів)
typedef struct {
    /* 0x0 */ u16 id;
    /* 0x2 */ u8 pad2[6];
} HitHistRec;

// Voice line of racer id (bank D_800D6AA0) for each nearby player (force — without distance checks): picks the line
// kind (cand: player — 6 or 7, opponent — by profile unk43C->unk1), looks for a bank with that kind starting from a
// random one, and plays it as a state-2 sound in a free entry of D_8005B410 (or once via Sfx_PlayWorld). For an
// opponent it also wakes the witness (HitHist_Push) and marks on the bike which side the line came from (bits 4 and 8
// in unk23C)
// Голосова репліка гонщика id (банк D_800D6AA0) для кожного гравця поблизу (force — без перевірок відстані): вибирає
// вид репліки (cand: гравець — 6 або 7, суперник — за профілем unk43C->unk1), шукає банк із таким видом, починаючи з
// випадкового, і грає її як звук стану 2 у вільному записі D_8005B410 (або разово через Sfx_PlayWorld). Для суперника
// ще й будить свідка (HitHist_Push) і ставить мотоциклу ознаку, з якого боку прозвучала репліка (біти 4 і 8 у unk23C)
void Sfx_PlayVoice(u32 id, s32 force) {
    s32 cand[4];
    s16 msg[4];
    u32 end;
    s32 one;
    s32 two;
    s32 lastBank;
    s32 lastSnd;
    u32 i;
    s32 done;
    s32 bank;
    s32 snd;
    Racer* r;
    Racer* o;
    Racer* q;
    Ent44* e;
    u32 j;
    u32 first;
    s32 found;
    s32 c;
    s32 n;
    s32 kind;
    u32 k;
    s32 half;
    s32 t;
    s32 d;
    u16 oid;
    ObjSlotInfo* p;
    u32 fl;
    u32 grp;
    s32 last;

    kind = 0xFF;
    k = 0;
    half = 0;
    r = &gRacerTbl[id];
    one = 0;
    two = 0;
    lastBank = 0;
    lastSnd = 0;
    done = 0;
    for (i = 0; i < gGameState->numPlayers; i++) {
        if (D_8005B410[i] == NULL) {
            return;
        }
        o = gRacers[i];
        if (force == 0) {
            if (ABS(o->unk144 - r->unk144) > 0xF000) {
                continue;
            }
            if (r->unkAC >= gGameState->numPlayers && D_8005B40C[i].unk2C != 0 && r->unk440 != 0) {
                continue;
            }
        }
        first = D_8005B40C[i].first;
        e = &D_8005B410[i][first];
        end = first + D_8005B40C[i].count;
        for (j = first; j < end; j++, e++) {
            if (e->owner == id && e->state < 3) {
                if (force == 0 && r->unkAC >= gGameState->numPlayers && r->unk440 != 0) {
                    return;
                }
                NearSnd_Stop(j, i);
                break;
            }
        }
        if (done) {
            bank = lastBank;
            snd = lastSnd;
        } else {
            if (force) {
                cand[0] = 3;
                cand[1] = 0xB;
                cand[2] = 0xFF;
            } else if (r->unkAC < gGameState->numPlayers) {
                if ((r->unk43C->unk1 & 0xF) == 2 && gGameState->raceMode != 0x21) {
                    cand[0] = 7;
                } else {
                    cand[0] = (id << 4) | 6;
                }
                cand[1] = 0xFF;
                one = 1;
            } else {
                p = r->unk43C;
                fl = p->unk1;
                grp = fl >> 4;
                if ((fl & 0xF) == 2 || gGameState->raceMode == 0x21) {
                    one = 1;
                    cand[0] = 7;
                    cand[1] = 0xF;
                    cand[2] = 0xFF;
                } else if ((u32)(grp - 1) < 2 || grp == 5) {
                    if (gGameState->numPlayers == 2) {
                        cand[0] = fl & 3;
                    } else {
                        cand[0] = p->unk1;
                    }
                    cand[1] = (r->unk43C->unk1 & 3) + 4;
                    cand[2] = (r->unk43C->unk1 & 3) + 0x44;
                } else {
                    cand[0] = (fl & 3) + 4;
                    cand[1] = (r->unk43C->unk1 & 3) + 0x44;
                    cand[2] = 0xFF;
                }
            }
            found = 0;
            for (c = 0; c < 3 && !found; c++) {
                if (cand[c] == 0xFF) {
                    break;
                }
                kind = cand[c];
                half = (u32)(GetRCnt(0xF2000002) & 0xFF) >> 7;
                k = ((GetRCnt(0xF2000002) & 0xFF) * 9) >> 8;
                if (!found) {
                    for (n = 0; n < 9; n++) {
                        if (D_800D6AA0[k].kinds[half] == kind) {
                            found = 1;
                        } else {
                            half ^= 1;
                            if (D_800D6AA0[k].kinds[half] == kind) {
                                found = 1;
                            }
                        }
                        if (found) {
                            break;
                        }
                        if (++k >= 9) {
                            k = 0;
                        }
                    }
                }
            }
            if (!found) {
                return;
            }
            if (kind == 6 || ((r->unk43C->unk1 & 0xF) == 2 && r->unkAC < gGameState->numPlayers)) {
                half = D_8005B440 == 0;
                D_8005B440 = half;
            }
            if (r->unk440 != 0 &&
                ((u32)(kind - 0x44) < 2 || (kind == 7 && r->unkAC >= gGameState->numPlayers))) {
                t = gGameState->unkC >> 8;
                if (ABS((u16)t - *(s16*)((u8*)r + 0x366)) < 0x15) {
                    return;
                }
                *(s16*)((u8*)r + 0x366) = t;
            }
            bank = D_800D6AA0[k].bank;
            snd = D_800D6AA0[k].snds[half];
        }
        j = first;
        e = &D_8005B410[i][D_8005B40C[i].first];
        found = 0;
        for (; j < end; j++, e++) {
            if (e->playing == 0) {
                found = 1;
                break;
            }
        }
        if (!found) {
            if (force == 0 && r->unkAC >= gGameState->numPlayers) {
                continue;
            }
            two = 1;
        }
        if (force == 0) {
            if (r->unkAC < gGameState->numPlayers || r->unk440 == 0) {
                q = r->unk440 != 0 ? r : r->unk358;
                oid = Grid_FindNearest(&q->unkAC, 1);
                if (oid != 0xE0) {
                    o = &gRacerTbl[oid];
                    d = (o->unk144 - q->unk144) << 4;
                    if (ABS(d) <= 0x13FFFF && (o->unk230 & 0x8000000)) {
                        ((u8*)o->unk43C)[0x10 + D_800D38B0[q->unkAC]] = 0xF;
                        last = o->numHits - 1;
                        if ((u32)(((HitHistRec*)((u8*)o + 0x3BC))[last].id - 4) < 13 &&
                            Racer_CanInteractRival((u8*)o, (u8*)q, d)) {
                            func_800B92C0((u8*)o->unk43C);
                            msg[0] = 0x10;
                            msg[1] = r->unkAC;
                            HitHist_Push(msg, 2, o);
                        }
                    }
                }
            }
            if (r->unk440 != 0) {
                if (o->route.key == r->route.key && ((o->route.key >> 16) == 0 || o->unk148[2] == r->unk148[2])) {
                    d = o->unk148[4] - r->unk148[4];
                    d = r->route.dir >= 0 ? d : -d;
                } else {
                    d = Plane_SignedDist((u8*)&o->x, (u8*)r->rot, (u8*)&r->x);
                }
                if (d >= 0) {
                    r->model->unk23C |= 4;
                } else {
                    r->model->unk23C |= 8;
                }
            }
        }
        if ((kind & 0xFE) == 4 || (kind & 0xFE) == 0x44) {
            D_800D6AA0[k].kinds[half] = (kind & 1) + 0x44;
        } else if (!done && !(kind & 8) && !one) {
            D_800D6AA0[k].kinds[half] = -1;
        }
        if (!two) {
            e->owner = id;
            e->x = r->x;
            e->z = r->z;
            e->dx = (r->rot[3][0] * (r->speed >> 4)) >> 8;
            e->dz = (r->rot[3][2] * (r->speed >> 4)) >> 8;
            e->pitch = SndBank_GetPitch(bank, snd, 0);
            e->state = 2;
            NearSnd_Start(j, i, bank, snd);
            e->time = gGameState->unkC + 500;
            if (r->unkAC >= gGameState->numPlayers && force == 0) {
                D_8005B40C[i].unk2C = 1;
            }
            D_800D6AA0[k].unk8 = 3;
            e->src = k;
        } else {
            Sfx_PlayWorld(r->x, r->z, snd, bank);
            D_800D6AA0[k].unk8 = 4;
        }
        done = 1;
        lastBank = bank;
        lastSnd = snd;
    }
}
