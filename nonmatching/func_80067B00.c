// func_80067B00 (I): a draft from Ghidra, 94 structural differences of 604 (2026-10-28)
// Creates the race's racers (once, gRacersSpawned): tables gRacerTbl/models for cnt entries, start places from rec (the
// first s32 — count, then in threes: slot, offset, side), for 2 players — redistribution of places; func_80065A94 for
// each, lists gRacersOnTrack (on track) and gRacersStopped; without racers — only the players; func_800670FC for players on
// bikes 6–8/15–17
// A racer's start place: offset along the section, lateral offset and desired slot (0x11+ — no slot)
// func_80067B00 (I): чернетка з Ghidra, 94 структурні розбіжності з 604 (2026-10-28)
// Створює гонщиків гонки (один раз, gRacersSpawned): таблиці gRacerTbl/моделей на cnt записів, місця старту з rec (перший
// s32 — кількість, далі по 3: слот, зсув, бік), для 2 гравців — перерозподіл місць; func_80065A94 для кожного, списки
// gRacersOnTrack (на трасі) і gRacersStopped; без гонщиків — лише гравці; func_800670FC для гравців на мотоциклах 6–8/15–17
// Місце старту гонщика: зсув уздовж ділянки, бічний зсув і бажаний слот (0x11+ — без слота)
typedef struct {
    s32 pos;
    s32 side;
    s32 slot;
} Spawn12;

extern s32 gRaceLength;
extern Racer* gLastSpawned;
extern u32 gCopStartFlags;
u8* func_80065A94(s32* pos, u8* tbl, u32 slot, u32* used, u32 fl);
void func_800670FC(Racer* r, s32 a, s32 slot, s32 id);

void func_80067B00(u8* rec, s32 has) {
    s32* cfg = (s32*)rec;
    Spawn12 tmp;
    Spawn12 sp[18];
    u8 tbl[0x800];
    u32 used;
    s32 n;
    s32 lim;
    s32 cnt;
    s32 big;
    s32 i;
    s32 j;
    s32 k;
    s32 x;
    s32 m;
    u32 v;
    u8 fl;
    u8* r;
    Spawn12* s;
    Spawn12* d;

    big = 0;
    used = 0;
    if (gRacersSpawned != 0) {
        return;
    }
    gPlayer2Racer = NULL;
    gRacers[1] = NULL;
    gPlayer1Racer = NULL;
    gRaceLength = 0;
    gCopStartFlags = 0;
    gRacers[0] = NULL;
    gCountdown = 0;
    Mem_Set32(gAttitudeOwners, 0x1F, 0x14);
    Mem_Set8(gAttitudeSlots, 0x1F, 0x12);
    k = 5;
    if (gGameState->numPlayers == 1) {
        k = 4;
    }
    gBikeSpecs = Mem_Alloc(k * 0x1C0, 0);
    ListHeads_Init();
    Level_LoadPh(gBikeSpecs);
    gLoadedBikes = (1 << (k - gGameState->numPlayers)) - 1;
    Level_LoadBi(tbl, 0x800);
    n = 0;
    gLoadedBikes |= k << 24;
    if (has) {
        n = *cfg++;
    }
    if (n > 0x12) {
        n = 0x12;
    }
    fl = gGameState->raceMode;
    if (fl & 4) {
        if ((u8)gGameState->unk38 == 0) {
            n = 1;
            if (fl & 8) {
                n = 2;
            }
        } else if ((u8)gGameState->unk38 == 2) {
            n = 3;
            if (fl & 8) {
                n = 4;
            }
        }
    }
    v = gGameState->numPlayers;
    fl = gGameState->raceMode;
    lim = v;
    if (fl & 8) {
        lim = v << 1;
    }
    cnt = n;
    if (n <= lim) {
        cnt = lim;
    }
    if (fl & 8) {
        x = v == 1 ? -1 : 0;
        m = x & 2;
        if (fl == 0x2C) {
            m = x & 3;
        }
        if (n < m + 12) {
            cnt += gGameState->numPlayers;
        }
        if (m + 12 + gGameState->numPlayers <= cnt) {
            cnt = m + 12 + gGameState->numPlayers;
        }
    }
    gPoolCounts[0] = cnt;
    gPoolCounts[2] = gPoolCounts[0];
    gRacerTbl = Mem_Alloc(cnt * 0x448, 0);
    gPassengers = Mem_Alloc(cnt * sizeof(Passenger), 0);
    Mem_Set32(gRacerTbl, 0, cnt * 0x448);
    Mem_Set32(gPassengers, 0, cnt * sizeof(Passenger));
    gRacerList[0].first = gRacerTbl;
    gRacerList[1].first = (Racer*)gPassengers;
    Mem_Set32(sp, 0xFF, 0xD8);
    for (i = 0, s = sp; i < n; i++, s++) {
        s->slot = *cfg++;
        s->pos = *cfg++;
        s->side = *cfg++;
        big += !(s->slot < 0x11);
    }
    if (gGameState->raceMode == 0x11) {
        if (gGameState->unk48[1] > 0x11) {
            tmp.pos = sp[0].pos;
            tmp.side = sp[0].side;
            sp[0].pos = sp[1].pos;
            sp[0].side = sp[1].side;
            sp[1].pos = tmp.pos;
            sp[1].side = tmp.side;
        }
    } else if ((gGameState->raceMode & 4) && (u8)gGameState->unk38 == 2) {
        sp[1].slot = 0x11;
        sp[2].slot = 0x12;
    } else if (gGameState->raceMode & 8) {
        x = gGameState->numPlayers == 1 ? -1 : 0;
        if (gGameState->raceMode == 0x2C) {
            x &= 3;
        } else {
            x &= 2;
        }
        big = n - big - 10 - x;
        if (big > 0) {
            n -= big;
            i = gGameState->numPlayers;
            gFinishedCount = i;
            for (s = &sp[i], k = i + big; i < n; i++, s++, k++) {
                x = gGameState->numPlayers == 1 ? -1 : 0;
                m = x & 2;
                if (gGameState->raceMode == 0x2C) {
                    m = x & 3;
                }
                if (m + 10 <= gFinishedCount) {
                    break;
                }
                if (s->slot < 0x11) {
                    j = 0;
                    while (sp[k + j].slot > 0x10) {
                        j++;
                    }
                    s->pos = sp[k + j].pos;
                    gFinishedCount++;
                    s->side = sp[k + j].side;
                }
            }
            for (j = i + 1, s = &sp[j], d = &sp[i]; j < n + big; j++, s++) {
                if (s->slot > 0x10) {
                    Mem_Copy32(d, s, 0xC);
                    d++;
                }
            }
        }
    }
    gFinishedCount = 0;
    for (i = 0; i < n; i++) {
        v = sp[i].slot;
        sp[i].slot = 0;
        r = func_80065A94(&sp[i].pos, tbl, v, &used, ((gGameState->numPlayers == 2 && i == 1) << 3) | (i == 0));
        k = 0;
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers || ((*(u8**)(r + 0x43C))[1] & 0xF) != 2) {
            k = 1;
        }
        gFinishedCount += k;
        if (*(s16*)(r + 0x140) == 0) {
            *(void**)gRacersOnTrack[1] = r + 0x440;
            *(void**)(r + 0x444) = gRacersOnTrack[1];
            gRacersOnTrack[1] = r + 0x440;
            *(void***)(r + 0x440) = gRacersOnTrack;
        } else {
            *(void**)gRacersStopped[1] = r + 0x440;
            *(void**)(r + 0x444) = gRacersStopped[1];
            gRacersStopped[1] = r + 0x440;
            *(void***)(r + 0x440) = gRacersStopped;
        }
    }
    for (i = 0, r = (u8*)gRacerList[0].first; i < gNumRacers; i++, r += 0x448) {
        (*(u8**)(r + 0x43C))[0x27] = Race_GetPlace((Racer*)r, 0);
        Racer_AdjustGangAttitudes((Racer*)r);
    }
    if (gNumRacers == 0) {
        Mem_Set32(&tmp, 0, 0xC);
        for (v = 0; v < gGameState->numPlayers; v++) {
            tmp.pos = v * 0x20000;
            r = func_80065A94(&tmp.pos, NULL, v, &used, v == 0 ? 1 : 8);
            *(void**)gRacersStopped[1] = r + 0x440;
            *(void**)(r + 0x444) = gRacersStopped[1];
            gRacersStopped[1] = r + 0x440;
            *(void***)(r + 0x440) = gRacersStopped;
            (*(u8**)(r + 0x43C))[0x27] = v + 1;
        }
        gFinishedCount = gGameState->numPlayers;
    }
    v = *(u32*)((u8*)gPlayer1Racer + 0xB4);
    if (v - 6 < 3 || v - 0xF < 3) {
        if (gGameState->numPlayers == 1) {
            k = 1;
        } else {
            k = 0x11;
            if (v < 9) {
                k = 9;
            }
        }
        func_800670FC((u8*)gPlayer1Racer, tbl, k, gNumRacers);
    }
    if (gPlayer2Racer != NULL) {
        v = *(u32*)((u8*)gPlayer2Racer + 0xB4);
        k = 0x10;
        if (v - 6 < 3 || v - 0xF < 3) {
            if (v < 9) {
                k = 8;
            }
            func_800670FC((u8*)gPlayer2Racer, tbl, k, gNumRacers + 1);
        }
    }
    gRacersSpawned = 1;
    gRaceLength = *(s32*)((u8*)gPlayer1Racer + 0x144) >> 12;
}
