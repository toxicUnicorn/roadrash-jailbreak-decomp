// func_80065A94 (I): a draft from Ghidra pseudocode, 200 structural differences of 1250 instructions (2026-10-28), the
// length already matches. To build from C it needs the symbol func_80066188 = 0x80066188 (an address inside the
// function: it is called by func_80061528, shared with F) — add it to the linker once the function matches. The `fl &
// 9` branches come first (Ghidra inverts them); "ph" is copied as an Ext3 struct in the block (temporarily); parameter
// slot becomes the entry index (as in the original: the same s0), the argument of ObjSlotInfo_Setup is a separate
// variable who; the slot loop via goto retry
// Creates a racer and its model (fl: 1 — player 1, 8 — player 2, 4 — a given id in fl >> 4): a slot in table used,
// profile and gang, model file name, animations (for player 1), the position on the route pos (section, offset,
// direction)
// func_80065A94 (I): чернетка з псевдокоду Ghidra, 200 структурних розбіжностей з 1250 інструкцій (2026-10-28), довжина
// вже збігається. Для збірки з C потрібен символ func_80066188 = 0x80066188 (адреса всередині функції: її викликає
// func_80061528, спільна з F) — додати в лінкер, коли функція збіжеться. Гілки `fl & 9` — першими (Ghidra їх обертає);
// "ph" копіюється структурою Ext3 у блоці (тимчасово); параметр slot стає індексом запису (як в оригіналі: той самий
// s0), аргумент ObjSlotInfo_Setup — окрема змінна who; цикл слота через goto retry
// Створює гонщика і його модель (fl: 1 — гравець 1, 8 — гравець 2, 4 — заданий id у fl >> 4): слот у таблиці used,
// профіль і банду, ім'я файлу моделі, анімації (для гравця 1), положення на маршруті pos (ділянка, зсув, напрям)
extern char gPathAnim2[];
extern char gPathAnimJ3[];
extern char gPathAnim3[];
extern char gPathAnimB[];
extern char gPathAnim1[];
extern char gPathAnimW[];
extern char gPathAnimSb[];
extern char gPathAnimS1[];
extern char gPathAnimSw[];
extern char gPathAnimJ[];
extern char gPathAnimS[];
extern char gPathAnimP[];
extern u8 gRacerNameProfiles[];
extern Racer* gLastSpawned;
extern s32 gLoadedBikes;
extern void* gBikeSpecs;
extern u8 gAttitudeSlots[];
extern u8 gAttitudeOwners[];
extern u32 gCopStartFlags;

extern u8 gWeaponModels[];
extern char gPathWeapons[];
extern char gPathModels[];

typedef struct {
    char s[3];
} Ext3;

void StartPos_Copy(void* dst);
u8* func_80065A94(s32* pos, u8* tbl, u32 slot, u32* used, u32 fl) {
    char name[0x80];
    char ext[4];
    s32 at[8];
    s32 tp[3];
    s32 placed;
    s32 same;
    s32 id;
    u8* r;
    u8* m;
    u32 col;
    u32 row;
    u32 lane;
    u32 who;
    s32 t;
    u32 prof;
    u32 grp;
    u32 v;
    s32 i;
    s32 n;
    s32 d;
    u8* s;
    u8* q;
    char* p;
    u8 b;

    same = 0;
    id = -1;
    placed = 0;
    if (fl & 4) {
        id = (s32)fl >> 4;
    }
    r = (u8*)Racer_Alloc(id);
    *(u8**)(r + 0x440) = r + 0x440;
    if (r == NULL) {
        return NULL;
    }
    if (fl & 1) {
        gPlayer1Racer = (Racer*)r;
        gRacers[0] = (Racer*)r;
    }
    if (fl & 8) {
        gPlayer2Racer = (Racer*)r;
        gLastSpawned = (Racer*)r;
    }
    m = (u8*)Passenger_Alloc(id);
    if (m == NULL) {
        return NULL;
    }
    *(u8**)(m + 0x254) = r;
    *(u8**)(r + 0x354) = m;
    if (fl & 9) {
        slot = (fl >> 3) & 1;
        t = gGameState->unk48[slot] / 9;
        if (t == 2) {
            who = 0x1A;
        } else if (gPlayerRecs[slot].alias > 0) {
            who = (gPlayerRecs[slot].alias - 1) * 2 + t + 0x16;
        } else {
            who = t;
        }
    } else if (slot > 0x10) {
        who = ++slot;
    } else {
    retry:
        col = (slot + 1) >> 1;
        row = (slot + 1) & 1;
        while (*used & (1 << (col + row * 10))) {
            col++;
        }
        if ((s32)col >= 9) {
            slot++;
            goto retry;
        }
        *used |= 1 << (col + row * 10);
        gRacerNameProfiles[*(u16*)(r + 0xAC)] = row;
        slot = col + row * 8 + 1;
        if (gGameState->raceMode == 0x21) {
            row = *(u32*)((u8*)gPlayer1Racer + 0xB4) < 9;
        } else {
            if ((gGameState->raceMode & 1) && gNumRacers >= 3) {
                row = 1;
                if ((gPlayer1Racer->unk43C->unk1 & 0xF) != 2) {
                    row = gGameState->numPlayers < 2;
                }
                row = (gRacerTbl)[row].unk43C->unk1 & 0xF;
            } else if ((gGameState->raceMode & 4) && gGameState->raceMode != 0x2C) {
                row = gPlayer1Racer->unk43C->unk1 & 0xF;
            }
        }
        who = col + row * 8 + 1;
    }
    gAttitudeSlots[*(u16*)(r + 0xAC)] = slot;
    gAttitudeOwners[slot] = *(u16*)(r + 0xAC);
    *(Unk48**)(r + 0x43C) = &gRacerProfiles[slot];
    ObjSlotInfo_Setup(tbl, who, (Racer*)r);
    if ((gGameState->raceMode == 0x21 || gGameState->raceMode == 0x2C) &&
        (((ObjSlotInfo*)*(u8**)(r + 0x43C))->unk1 & 0xF) != (gPlayer1Racer->unk43C->unk1 & 0xF)) {
        same = 1;
        *(u32*)(r + 0x24) = (*(u32*)(r + 0x24) & 0xFFFC0FFF) | ((tbl[0x4B6] & 0x3F) << 12);
        *(u32*)(*(u8**)(r + 0x354) + 0x24) =
            (*(u32*)(*(u8**)(r + 0x354) + 0x24) & 0xFFFC0FFF) | ((tbl[0x4B7] & 0x3F) << 12);
        Mem_Copy32(r + 0x4C, tbl + 0x4B8, 4);
        Mem_Copy32(*(u8**)(r + 0x354) + 0x4C, tbl + 0x4BC, 4);
    }
    (*(u8**)(r + 0x43C))[0x26] = func_80066E1C((Racer*)r);
    if ((fl & 9) && (!(gGameState->raceMode & 1) || gGameState->raceMode == 0x21)) {
        v = Player_PaletteVariant((fl ^ 1) & 1);
        if (v != -1) {
            *(u32*)(r + 0x24) = (*(u32*)(r + 0x24) & 0xFFFC0FFF) | ((v & 0x3F) << 12);
            *(u32*)(*(u8**)(r + 0x354) + 0x24) =
                (*(u32*)(*(u8**)(r + 0x354) + 0x24) & 0xFFFC0FFF) | (((v + 1) & 0x3F) << 12);
        }
    }
    if (gGameState->raceMode & 8) {
        *(u16*)(*(u8**)(r + 0x43C) + 0x2C) &= 0xFECD;
        b = (*(u8**)(r + 0x43C))[0x2E];
        if ((u32)(b - 4) < 2 || b == 1 || b == 8) {
            (*(u8**)(r + 0x43C))[0x2E] = 9;
            (*(u8**)(r + 0x43C))[0x2F] = 0;
        }
    }
    if (fl & 9) {
        prof = gGameState->unk48[(fl & 1) ^ 1];
        (*(u8**)(r + 0x43C))[1] = prof / 9;
        n = Player_StartRank();
        (*(u8**)(r + 0x43C))[1] |= n << 4;
        if (n < 2) {
            n = 8;
        }
        if ((fl & 8) && ((*(u8**)(r + 0x43C))[1] & 0xF) == (gPlayer1Racer->unk43C->unk1 & 0xF)) {
            if (n == 5 || n == 2) {
                n++;
            } else {
                n--;
            }
        }
        lane = 3;
        *used |= 1 << (n + (*(u8**)(r + 0x43C))[1] * 10);
        if (fl & 8) {
            lane = 4;
        }
        strcpy(name, gPathModels);
        v = prof;
        if (prof > 8 && (gGameState->raceMode & 8) && gGameState->monkey[*(u16*)(r + 0xAC)] != 1) {
            v = prof - 9;
        }
        strcat(name, (char*)RiderModel_Name(0, v));
    } else {
        b = (*(u8**)(r + 0x43C))[1];
        lane = b & 0xF;
        n = lane + (-same & (2 - lane));
        grp = 0;
        if (n < 2) {
            grp = !(b >> 4 < 2);
        }
        prof = n * 9 + grp * 3 + gGameState->difficulty;
    }
    *(u8**)(r + 0x22C) = (u8*)gBikeSpecs + lane * 0x1C0;
    if (!((1 << lane) & gLoadedBikes)) {
        n = strlen(name);
        name[n] = '.';
        *(Ext3*)ext = *(Ext3*)"ph";
        name[n + 1] = 0;
        strcat(name, ext);
        BikeSpec_Load(name, *(u8**)(r + 0x22C));
    }
    if (fl & 9) {
        if (gGameState->raceMode & 1) {
            *(u32*)(r + 0x230) |= 0x8000000;
        }
        if (gGameState->raceMode & 0x20) {
            ((Racer*)r)->unk22C->baseNitros = 0;
        }
        i = 0;
        b = ((Racer*)r)->unk22C->baseNitros;
        r[0x350] = b;
        if (fl & 8) {
            i = 1;
        }
        r[0x350] = b + gPlayerRecs[i].nitroStock + gSave.bonusNitros;
    } else {
        *(u32*)(r + 0x230) |= 0x8000000;
        if (fl & 4) {
            *(u32*)(r + 0x230) |= 0x10000000;
        }
    }
    gLoadedBikes |= 1 << lane;
    *(s32*)(r + 0xB4) = Model_ApplyVariant(r, 2, prof, 1);
    Obj_InitBox(r, 0);
    *(u32*)(r + 0x21C) = 0;
    *(s32*)(r + 0x13C) = **(s32**)(r + 0x22C) + *(s32*)(*(u8**)(r + 0x354) + 0x13C);
    if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
        same = 0;
    }
    b = (*(u8**)(r + 0x43C))[1];
    lane = b & 0xF;
    same = lane + (-same & (2 - lane));
    n = 2 - ((0x1112222 >> ((b >> 4) * -4 + 32)) & 0xF);
    if (same > 1) {
        n = 0;
    }
    *(s32*)(m + 0xB4) = Model_ApplyVariant(m, 1, same * 9 + n * 3 + gGameState->difficulty, 1);
    Obj_InitBox(m, 0);
    Obj_AttachPart(r, m, 2, 0);
    if (fl & 1) {
        gAnimSets[1] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnim2);
        gAnimSets[2] = (s32)DmPool_Load((DmPool*)&gInstPool, gGameState->raceMode == 0x2C ? gPathAnimJ3 : gPathAnim3);
        if (!(gGameState->raceMode & 8)) {
            gAnimSets[4] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimB);
            gAnimSets[0] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnim1);
            gAnimSets[3] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimW);
            gAnimSets[6] = 0;
        } else {
            gAnimSets[4] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimSb);
            gAnimSets[0] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimS1);
            gAnimSets[3] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimSw);
            gAnimSets[6] = (s32)DmPool_Load((DmPool*)&gInstPool, gGameState->raceMode == 0x2C ? gPathAnimJ : gPathAnimS);
        }
        if (gHasPool23C == 0) {
            gAnimSets[5] = 0;
        } else {
            gAnimSets[5] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimP);
        }
        p = strrchr(gPathWeapons, '.');
        if (p == NULL) {
            strcat(gPathWeapons, ".");
            strcat(gPathWeapons, ext);
        } else if (strncmp(p + 1, ext, 3) != 0) {
            strcpy(p + 1, ext);
        }
        q = gWeaponModels;
        for (i = 0; i < 8; i++) {
            Model_ApplyVariant(q, 5, 0, 1);
            q += 0xAC;
        }
        func_80063158();
    }
    b = 0;
    if (fl & 9) {
        b = (gGameState->raceMode & 1) ^ 1;
    }
    **(u8**)(r + 0x43C) |= -b & 0x60;
    if (gGameState->raceMode == 0x21 && *(u16*)(r + 0xAC) < gGameState->numPlayers) {
        (*(u8**)(r + 0x43C))[1] = ((*(u8**)(r + 0x43C))[1] & 0xF0) | 2;
    }
    *(s32*)(r + 0x3B4) = 0;
    *(s32*)(r + 0x3B8) = 0;
    if (ABS(pos[1]) < 0x83) {
        pos[1] = 0x83;
    }
    StartPos_Copy(r + 0x148);
    Mem_Copy32(r + 0x168, gPlayer1Route, 0xC);
    r[0x216] = 1;
    d = pos[1];
    RoutePos_Advance((RoutePos*)(r + 0x168), tp, d - (d >> 7) - (d >> 6));
    d = RouteList_ForPos(0, tp);
    if (d == 0) {
        Mem_Copy32(r + 0x168, tp, 0xC);
        *(s16*)(r + 0x140) = 0;
        Mem_Set32(r + 0x148, 0, 0x20);
        *(s32*)(r + 0x15C) = 0;
        d = pos[0];
        *(s32*)(r + 0x1EC) = 0;
        *(s32*)(r + 0x1F0) = 0;
        *(s32*)(r + 0x174) = 0;
        *(s32*)(r + 0x184) = 0;
    } else {
        if (gPlayer1Route[0] == tp[0]) {
            pos[0] = -pos[0];
            pos[1] = -pos[1];
        }
        if (pos[2] == 1) {
            pos[0] = -pos[0];
            pos[1] = -pos[1];
        }
        if (RouteAt_Set(d, tp, r + 0x148)) {
            s = *(u8**)(r + 0x154);
            d = pos[0];
            pos[0] = d - (d >> 7) - (d >> 6);
            Vec3_AddScaledS((s32*)(s + 0x14), (s16*)(s + 0xE), *(s32*)(r + 0x15C), (s32*)(r + 0xB8));
            Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(s + 2), pos[0], (s32*)(r + 0xB8));
            *(u8**)(r + 0x154) = s;
            *(s16*)(r + 0x140) = 1;
            *(s32*)(r + 0x158) = pos[0];
            *(s32*)(r + 0x1F8) = *(s32*)(r + 0xB8);
            *(s32*)(r + 0x1FC) = *(s32*)(r + 0xBC);
            *(s32*)(r + 0x200) = *(s32*)(r + 0xC0);
            *(s32*)(r + 0x1D4) = *(s32*)(r + 0xB8);
            *(s32*)(r + 0x1D8) = *(s32*)(r + 0xBC);
            *(s32*)(r + 0x1DC) = *(s32*)(r + 0xC0);
            StartPos_Copy(at);
            placed = 0;
            if ((gGameState->raceMode & 1) && *(u16*)(r + 0xAC) < gGameState->numPlayers &&
                ((*(u8**)(r + 0x43C))[1] & 0xF) == 2) {
                gCopStartFlags |= 1;
                RoutePos_FromAt(r + 0x1C2, r + 0x148, r + 0x168);
                Route_UpdateMove(r, 1, 0, -1);
                placed = Racer_PlaceOnTrack((Racer*)r);
            }
            if (placed == 0) {
                *(s16*)(r + 0x1B0) = *(s16*)(s + 2);
                *(s16*)(r + 0x1B2) = *(s16*)(s + 4);
                *(s16*)(r + 0x1B4) = *(s16*)(s + 6);
                *(s16*)(r + 0x1B6) = *(s16*)(s + 8);
                *(s16*)(r + 0x1B8) = *(s16*)(s + 0xA);
                *(s16*)(r + 0x1BA) = *(s16*)(s + 0xC);
                *(s16*)(r + 0x1B6) = -*(s16*)(r + 0x1B6);
                *(s16*)(r + 0x1BA) = -*(s16*)(r + 0x1BA);
                *(s16*)(r + 0x1B8) = -*(s16*)(r + 0x1B8);
                *(s16*)(r + 0x1BC) = *(s16*)(s + 0xE);
                *(s16*)(r + 0x1BE) = *(s16*)(s + 0x10);
                *(s16*)(r + 0x1C0) = *(s16*)(s + 0x12);
                if (gPlayer1Route[0] == tp[0] && gPlayer1Route[1] < 0) {
                    *(s16*)(r + 0x1BC) = -*(s16*)(r + 0x1BC);
                    *(s16*)(r + 0x1BE) = -*(s16*)(r + 0x1BE);
                    *(s16*)(r + 0x1C0) = -*(s16*)(r + 0x1C0);
                    *(s16*)(r + 0x1B0) = -*(s16*)(r + 0x1B0);
                    *(s16*)(r + 0x1B2) = -*(s16*)(r + 0x1B2);
                    *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1B4);
                }
                if (pos[2] == 1) {
                    *(s16*)(r + 0x1BC) = -*(s16*)(r + 0x1BC);
                    *(s16*)(r + 0x1BE) = -*(s16*)(r + 0x1BE);
                    *(s16*)(r + 0x1C0) = -*(s16*)(r + 0x1C0);
                    *(s16*)(r + 0x1B0) = -*(s16*)(r + 0x1B0);
                    *(s16*)(r + 0x1B2) = -*(s16*)(r + 0x1B2);
                    *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1B4);
                }
            }
            *(s16*)(r + 0x204) = *(s16*)(r + 0x1B0);
            *(s16*)(r + 0x206) = *(s16*)(r + 0x1B2);
            *(s16*)(r + 0x208) = *(s16*)(r + 0x1B4);
            *(s16*)(r + 0x20A) = *(s16*)(r + 0x1B6);
            *(s16*)(r + 0x20C) = *(s16*)(r + 0x1B8);
            *(s16*)(r + 0x20E) = *(s16*)(r + 0x1BA);
            *(s16*)(r + 0x210) = *(s16*)(r + 0x1BC);
            *(s16*)(r + 0x212) = *(s16*)(r + 0x1BE);
            *(s16*)(r + 0x214) = *(s16*)(r + 0x1C0);
            v = Fix_Atan2(*(s16*)(r + 0x1BC) << 4, *(s16*)(r + 0x1C0) << 4);
            *(u32*)(r + 0x124) = v;
            *(s32*)(r + 0x128) = *(s16*)((u8*)gSinCosTbl + (((v & 0xFFF) << 2) | 2)) << 4;
            *(s32*)(r + 0x12C) = ((s16*)gSinCosTbl)[(*(u32*)(r + 0x124) & 0xFFF) * 2] << 4;
            Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x210), *(s32*)(r + 0x134) << 1, (s32*)(r + 0x370));
            *(s16*)(r + 0x1C2) = *(s16*)(r + 0x1BC);
            *(s16*)(r + 0x1C4) = *(s16*)(r + 0x1BE);
            *(s16*)(r + 0x1C6) = *(s16*)(r + 0x1C0);
            *(s16*)(r + 0x32E) = *(s16*)(r + 0x1B0);
            *(s16*)(r + 0x330) = *(s16*)(r + 0x1B2);
            *(s16*)(r + 0x332) = *(s16*)(r + 0x1B4);
            RoutePos_FromAt(r + 0x1C2, r + 0x148, r + 0x168);
            Route_UpdateMove(r, 1, 0, -1);
            Obj_UpdateZones(r, 1, -1);
            goto done;
        }
        *(s32*)(r + 0x15C) = 0;
        d = pos[0];
        *(s16*)(r + 0x140) = 0;
    }
    *(s32*)(r + 0x158) = d - (d >> 7) - (d >> 6);
done:
    *(s32*)(r + 0x39C) = 0;
    Obj_SetRouteEnt((Unk3AF9C*)(r + 0xAC), 0, 0);
    *(s32*)(r + 0x144) = Racer_TrackDist(r + 0xAC);
    *(u16*)(r + 0x3BC) = (gGameState->raceMode & 1) && placed == 0 ? 4 : 1;
    *(u16*)(r + 0x3BE) = 0xE0;
    r[0x3B2] = 1;
    if (*(s16*)(r + 0x140) != 0) {
        Mem_Copy32(m + 0x148, r + 0x148, 0x20);
        *(s32*)(m + 0xB8) = *(s32*)(r + 0xB8);
        *(s32*)(m + 0xBC) = *(s32*)(r + 0xBC);
        *(s32*)(m + 0xC0) = *(s32*)(r + 0xC0);
        *(s32*)(m + 0x1D8) = *(s32*)(m + 0xBC);
        *(s32*)(m + 0x1D4) = *(s32*)(m + 0xB8);
        *(s32*)(m + 0x1DC) = *(s32*)(m + 0xC0);
    }
    *(s16*)(m + 0x140) = *(s16*)(r + 0x140);
    *(s16*)(m + 0x1BC) = *(s16*)(r + 0x1BC);
    *(s16*)(m + 0x1BE) = *(s16*)(r + 0x1BE);
    *(s16*)(m + 0x1C0) = *(s16*)(r + 0x1C0);
    *(s16*)(m + 0x1B6) = *(s16*)(r + 0x1B6);
    *(s16*)(m + 0x1B8) = *(s16*)(r + 0x1B8);
    *(s16*)(m + 0x1BA) = *(s16*)(r + 0x1BA);
    *(s16*)(m + 0x1B0) = *(s16*)(r + 0x1B0);
    *(s16*)(m + 0x1B2) = *(s16*)(r + 0x1B2);
    *(s16*)(m + 0x1B4) = *(s16*)(r + 0x1B4);
    m[0x23B] = 0xFF;
    m[0x239] = 0x29;
    m[0x23A] = 0;
    m[0x23C] = 0;
    *(s32*)(m + 0x22C) = 0;
    *(s32*)(m + 0x21C) = 0;
    if (!(gGameState->raceMode & 1)) {
        *(s32*)(m + 0x25C) = 0;
    } else {
        *(s32*)(m + 0x25C) = 1;
    }
    *(u16*)(m + 0x220) = 0xE0;
    *(s32*)(r + 0xB0) = -1;
    *(s32*)(m + 0xB0) = -1;
    if (gGameState->raceMode != 0x21) {
        s = *(u8**)(r + 0x43C);
        if ((s[1] & 0xF) == 2 && (*(u16*)(s + 0x2C) & 4)) {
            s[0x2E] = 2;
        }
    }
    if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(u8**)(r + 0x43C))[1] & 0xF) == 2) {
        CopProfile_Store(r);
        *(s16*)(r + 0x140) = 0;
        r[0x3A0] |= 0x30;
    }
    *(s16*)(r + 0x366) = 0;
    return r;
}
