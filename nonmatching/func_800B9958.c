// Draft (solo, 2026-10-29): 50 structural of 619 (the first version — 161). Found: the gRaceCfgCount != -1 branch first;
// "at a checkpoint" and "on the finish section" are bits 2 and 1 of one variable fl; the search result and fin are one
// variable; the finish section check is inline Finish_Passed with `ok = 0; if (…) ok = 1;`; the tail as `if (fin) { …
// return 1; } return 0;`; direction 0x16C is variable dir before d; min(0x2C, 0x30) << 10 is written to d (the same
// stack slot). Remaining: the merge of `fin = 1` in the time limit check (0x2C / 0x1A5E0), the copy of d into a
// register in the fl & 2 branch, the order of reading places when swapping players.
// Чернетка (соло, 2026-10-29): 50 структурних з 619 (перша версія — 161). Знайдено: гілка gRaceCfgCount != -1 перша; «на
// контрольній точці» і «на фінішній ділянці» — біти 2 і 1 однієї змінної fl; результат пошуку й fin — одна змінна;
// перевірка фінішної ділянки — inline Finish_Passed з `ok = 0; if (…) ok = 1;`; хвіст — `if (fin) { … return 1; }
// return 0;`; напрямок 0x16C — змінна dir до d; min(0x2C, 0x30) << 10 записується в d (той самий слот стека). Лишилося:
// злиття `fin = 1` у перевірці ліміту часу (0x2C / 0x1A5E0), копія d у регістр у гілці fl & 2, порядок читання місць
// під час обміну гравців.
extern RaceMark* gFinishMark;
extern s32 gFinishFrame;
s32 RaceEvent_Step(void);
void Player1_FixDirection(void);

// Position d (relative to the bound gFinishMark->pos) is already past the finish in direction dir, and section seg is
// the finish one (or any)
// Позиція d (відносно межі gFinishMark->pos) уже за фінішем у напрямку dir, і ділянка seg — фінішна (або будь-яка)
static inline s32 Finish_Passed(Ent120* seg, s32 d) {
    s32 ok = 0;

    if (((seg != NULL && seg->id == gFinishMark->seg) || gFinishMark->seg == -1) && (gFinishMark->dir ^ d) >= 0) {
        ok = 1;
    }
    return ok;
}

s32 Racer_CheckFinish(u8* r) {
    ObjSlotInfo* e;
    ObjSlotInfo* o;
    u8* m;
    u8* q;
    Ent120* seg;
    s32 fin;
    s32 fl;
    u32* key;
    s32 pos;
    RouteAt* at;
    s32 on;
    s32 t;
    s32 dir;
    u32 p1;
    u32 p2;
    s32 pt[4];
    s32 d;

    fin = 0;
    fl = 0;
    pos = 0;
    if (r == NULL) {
        return 0;
    }
    e = *(ObjSlotInfo**)(r + 0x43C);
    m = *(u8**)(r + 0x354);
    if (e->unk28 != 0) {
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers && !(*(u32*)(r + 0x230) & 0x8000000)) {
            *(u32*)(r + 0x230) |= 0x8000000;
        }
        return 1;
    }
    if (*(u16*)(r + 0xAC) < gGameState->numPlayers && gGameState->raceMode != 0x21) {
        if (gDemoMode != 0 && gDemoMode < 3 && gGameState->frame > 0x1A5E0) {
            fin = 1;
        } else if (gGameState->raceMode == 0x24 && gRaceTimeLimit < gGameState->frame) {
            fin = 1;
            e->place = 0xFA;
        } else if ((gGameState->raceMode & 1) && gRaceTimeLimit - (gGameState->frame - gRaceTimerStart) <= 0) {
            fin = 1;
            e->place = 0xFA;
        } else if (gGameState->raceMode & 4) {
            t = gGameState->frame;
            if (gGameState->raceMode == 0x2C) {
                if (t > 0x34BC0) {
                    fin = 1;
                }
            } else if (t > 0x1A5E0) {
                fin = 1;
            }
        }
    }
    if (!fin) {
        if (gRaceCfgCount[0] != -1) {
            if (gGameState->raceMode == 0x2C && *(u16*)(r + 0xAC) < gGameState->numPlayers) {
                if (gCheckpoints[gGameState->unk39].key == *(u32*)(r + 0x168)) {
                    fl = 2;
                }
                if (gGameState->unk39 == 0 && gRaceTimeLimit < gGameState->frame && !(*(u32*)(r + 0x230) & 0x8000000)) {
                    if (fl != 0 && ABS(*(s16*)(r + 0x172) - gCheckpoints[gGameState->unk39].pos) < 400) {
                        *(u32*)(r + 0x230) |= 0x28000000;
                    } else {
                        e->place = 0xFA;
                        fin = 1;
                    }
                }
            }
            if (*(u32*)(m + 0x25C) < 3) {
                key = (u32*)(r + 0x168);
                seg = *(Ent120**)(r + 0x1AC);
            } else {
                key = (u32*)(m + 0x168);
                seg = *(Ent120**)(m + 0x1AC);
            }
            on = 0;
            if (*key == gFinishMark->id && seg != NULL) {
                on = (seg->players >> *(u16*)(r + 0xAC)) & 1;
            }
            fl |= on;
            if (fl) {
                if (*(u32*)(m + 0x25C) < 3) {
                    if (*(s16*)(r + 0x140) != 0) {
                        Vec3_AddScaledS((s32*)(r + 0x1F8), (s16*)(r + 0x210), *(s32*)(r + 0x134), pt);
                        RouteNode_Project(pt, *(RouteNode**)(r + 0x154), NULL, &d);
                        pos = *(s32*)(*(u8**)(r + 0x154) + 0x28) + d;
                    } else {
                        pos = *(s32*)(r + 0x170);
                    }
                } else {
                    pos = *(s32*)(m + 0x170);
                }
            }
            if (fl & 1) {
                d = pos - gFinishMark->pos;
                fin = Finish_Passed(seg, d);
                if (*(u8*)(*(u8**)(r + 0x354) + 0x23C) & 0x10) {
                    q = *(u8**)(*(u8**)(r + 0x358) + 0x354);
                    if (*(u32*)(q + 0x25C) - 3 < 2) {
                        d = *(s32*)(q + 0x170) - gFinishMark->pos;
                        if ((*(u32*)(q + 0x168) >> 16) == 0 && (*(u32*)(q + 0x168) & 0xFFFF) == gFinishMark->id) {
                            fin |= Finish_Passed(*(Ent120**)(q + 0x1AC), d);
                        }
                    }
                }
            }
            if (fl & 2) {
                dir = *(s32*)(r + 0x16C);
                d = pos - (gCheckpoints[gGameState->unk39].pos << 16);
                if ((dir ^ gRaceDir) >= 0 && (dir ^ d) >= 0) {
                    gGameState->unk39++;
                    fin = RaceEvent_Step();
                }
                if (gGameState->unk39 == 1) {
                    Player1_FixDirection();
                }
            }
        } else {
            at = (RouteAt*)(r + 0x148);
            if (*(s16*)(r + 0x140) != 0 && (at->node->idx == 0 || at->node->idx == at->seg->count - 1)
                && Route_IsEndInDir(at, *(s32*)(r + 0x16C)) != 0) {
                fin = 1;
            }
        }
    }
    if (fin) {
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
            if (!(*(u32*)(r + 0x230) & 0x8000000)) {
                *(u32*)(r + 0x230) |= 0x8000000;
                gCountdown = 0;
            }
            if (gGameState->raceMode == 0x24 && e->place < 0xF7 && gGameState->frame <= gRaceTimeLimit) {
                e->place = 0xFB;
            } else if (gGameState->raceMode == 0x21) {
                e->place = 0xFA;
            } else if ((gGameState->raceMode & 1) && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2) {
                e->place = 0xFA;
            } else if (gGameState->unk39 == 1) {
                e->place = 0xFA;
            } else if (gGameState->unk39 == 2) {
                e->place = 0xFE;
            } else if (gGameState->raceMode & 4) {
                gFinishFrame = gGameState->frame;
                if (gGameState->raceMode == 0x2C) {
                    if (gGameState->frame > 0x34BC0) {
                        e->place = 0xFA;
                    }
                } else if (gGameState->frame > 0x1A5E0) {
                    e->place = 0xFA;
                }
            }
            if (gGameState->raceMode == 0x11 && (e->unk1 & 0xF) != 2) {
                o = gRacers[*(u16*)(r + 0xAC) == 0]->unk43C;
                if (o->unk28 == 0 && o->place < 0xF8) {
                    o->unk28 = gGameState->frame;
                }
            }
        }
        if (e->place < 0xF7) {
            e->place = Race_GetPlace((Racer*)r, 1);
        }
        e->unk28 = gGameState->frame;
        HitHist_Restart(r);
        Results_Record(*(u16*)(r + 0xAC), 1);
        if (r == (u8*)gPlayer2Racer && !(gGameState->raceMode & 1) && gPlayer1Racer->unk43C->unk28 == gGameState->frame
            && e->place < 0xF7 && (p2 = gPlayer1Racer->unk43C->place) < 0xF7) {
            p1 = e->place;
            t = gPlayer1Racer->route.pos - gFinishMark->pos;
            if (ABS(d) < ABS(t)) {
                e->place = p2;
                gPlayer1Racer->unk43C->place = p1;
                gRaceResultsFrom1[e->place - 1].id = *(u16*)(r + 0xAC);
                gRaceResultsFrom1[p1 - 1].id = gPlayer1Racer->unkAC;
            }
        }
        if (gGameState->numPlayers != 2) {
            return 1;
        }
        if (*(s16*)(r + 0x140) == 0) {
            return 1;
        }
        if (*(u32*)(m + 0x25C) < 2 && *(u16*)(r + 0xAC) >= 2) {
            t = *(s32*)(r + 0x30);
            if (*(s32*)(r + 0x2C) < t) {
                t = *(s32*)(r + 0x2C);
            }
            d = t << 10;
            if (d > 0xC80) {
                *(s16*)(r + 0x140) = 0;
                *(s16*)(m + 0x140) = 0;
            }
        }
        return 1;
    }
    return 0;
}
