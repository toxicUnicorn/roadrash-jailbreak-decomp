// func_80066E1C (ovl_i, string number with a name/phrase for racer r by mode gGameState->raceMode): 152/184.
// The original keeps the result in a1 with a single return, the "+ n" tails are shared (crossjump); ours has a
// different allocation.
// func_80066E1C (ovl_i, номер рядка з іменем/фразою для гонщика r за режимом gGameState->raceMode): 152/184. Оригінал
// тримає результат в a1 з одним return, хвости «+ n» спільні (crossjump); у нас інший розподіл.
extern u8 gRacerNameProfiles[];

s32 func_80066E1C(Racer* r) {
    ObjSlotInfo* s = r->unk43C;
    s32 n = *((u8*)s + 0x26);
    s32 res;
    u16 id;
    s32 v;
    s32 a;
    s32 k;
    s32 j;
    u8 m;

    if (n >= 9) {
        n -= 8;
    }
    id = r->unkAC;
    if (id < gGameState->numPlayers) {
        if (gGameState->raceMode & 0x20) {
            if (gPlayerRecs[id].gang == 0) {
                res = gPlayerRecs[id].alias + 0x6E;
            } else {
                res = gPlayerRecs[id].alias + 0x71;
            }
        } else if (gGameState->raceMode & 0x10) {
            if (gGameState->raceMode & 8) {
                res = id + 0x6C;
            } else {
                res = id + 0x1E;
            }
        } else {
            res = 0x5C;
        }
    } else if ((s->unk1 & 0xF) == 2) {
        a = Rand_Next() & 7;
        v = gGameState->difficulty;
        v = CLAMP0(v, 2);
        res = (u8)(v * 8 + 0x42 + a);
    } else {
        m = gGameState->raceMode;
        if (m == 0x2C) {
            k = gPlayer1Racer->unk43C->unk1 & 0xF;
            a = ((k == gRacerNameProfiles[id] ? -1 : 0) & (k == 0 ? -0x30 : -0x28)) + 0x52;
            res = a - 1 + n;
        } else if (m == 0x21) {
            if (gRacerNameProfiles[id] != (*(u32*)((u8*)gPlayer1Racer + 0xB4) < 9)) {
                res = n + 0x51;
            } else {
                res = n + 0x49;
            }
        } else if (m == 0x24 || (m & 4)) {
            k = gPlayer1Racer->unk43C->unk1 & 0xF;
            a = k == 0 ? 0x22 : 0x2A;
            if (gRacerNameProfiles[id] != k) {
                res = a + 0xF + n;
            } else {
                res = a - 1 + n;
            }
        } else if (m & 1) {
            j = (gPlayer1Racer->unk43C->unk1 & 0xF) == 2 ? 1 : gGameState->numPlayers < 2;
            k = gRacerTbl[j].unk43C->unk1 & 0xF;
            a = k == 0 ? 0x22 : 0x2A;
            if (gRacerNameProfiles[id] != k) {
                res = a + 0xF + n;
            } else {
                res = a - 1 + n;
            }
        } else if (gRacerNameProfiles[id] != 0) {
            res = n + 0x29;
        } else {
            res = n + 0x21;
        }
    }
    return res;
}
