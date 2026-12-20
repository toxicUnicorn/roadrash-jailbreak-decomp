// 81 structural (2026-10-29: hits[numHits - 1], u8 table gVariantByState). RaceEvent_Step (ovl_g, race mode events by
// gGameState->unk39: 1 — timed finish gRaceTimeLimit and the camera on gFinishCamObj, 2 — player crash (the camera on the
// pair's bike), 3 — placing the opponents of the same team, 4 — all the others fall, 5 — time on the board): first
// draft, 291/363. In the original gPlayer1Racer is re-read in every case (not cached). Remaining: the original uses one
// more s-variable (the result in s8), gCheckpoints is a u16 array (entries [3] and [4]), gApproachCfg is StartCfg.
// 81 структурна (2026-10-29: hits[numHits - 1], u8-таблиця gVariantByState). RaceEvent_Step (ovl_g, події режиму гонки за
// gGameState->unk39: 1 — фініш за часом gRaceTimeLimit і камера на gFinishCamObj, 2 — аварія гравця (камера на мотоцикл пари),
// 3 — розстановка суперників тієї самої команди, 4 — усі інші падають, 5 — час на табло): перша чернетка, 291/363.
// gPlayer1Racer в оригіналі перечитується в кожному case (не кешується). Лишилось: оригінал використовує на одну
// s-змінну більше (результат у s8), gCheckpoints — масив u16 (записи [3] і [4]), gApproachCfg — StartCfg.
extern Racer* gPlayer1Racer;
extern u8* gFinishCamObj;
extern s32 gCopsOn;
extern s32 gTrafficOn;
extern u8 gVariantByState[];
extern s32 gFreeCamObj[];
void func_800C9420(s32 a);

#define PW(o) (*(s32*)((u8*)gPlayer1Racer + (o)))
#define RW(o) (*(s32*)((u8*)r + (o)))

s32 RaceEvent_Step(void) {
    Racer* r;
    s32 off = gApproachCfg.unk0 << 16;
    s32 res = 0;
    s32 n;
    s32 st;
    u8 kind;
    u8* m;
    Player* p;
    s16 q[2];

    switch (gGameState->unk39) {
    case 1:
        PW(0x2C0) = 0;
        gPlayer1Racer->unk234 &= ~0x200;
        res = gRaceTimeLimit < gGameState->frame;
        if (res) {
            *(s32*)((u8*)gPlayer1Racer->unk43C + 0x28) = gGameState->frame;
            *((u8*)gPlayer1Racer->unk43C + 0x27) = 0xFA;
        }
        func_800C9420(!res);
        if (res) {
            p = &gPlayers[gPlayer1Racer->unkAC];
            p->unk308 = 6;
            p->unk2F0 = (s32*)(gFinishCamObj + 0xB8);
            p->unk2F4 = (s16*)(gFinishCamObj + 0x140);
            p->unk228 |= 0x12;
            Camera_SetView((u8*)p, 0xC);
            gPlayer1Racer->unk230 |= 0x20000000;
        }
        break;
    case 2:
        PW(0x2C0) = 0;
        PW(0x39C) = 0;
        gPlayer1Racer->unk230 |= 0x28000000;
        gPlayer1Racer->unk234 &= ~0x200;
        st = gPlayer1Racer->hits[gPlayer1Racer->numHits - 1].type;
        res = 0;
        if (st != 0) {
            res = 1;
            if (st != 0x12) {
                HitHist_Clear((u8*)gPlayer1Racer);
                q[0] = 2;
                q[1] = 0xE0;
                HitHist_Push(q, 0, gPlayer1Racer);
                *((u8*)gPlayer1Racer->unk43C + 0x45) = 0x40;
                Vec3_AddScaledS((s32*)(*(u8**)((u8*)gPlayer1Racer + 0x154) + 0x14),
                                (s16*)(*(u8**)((u8*)gPlayer1Racer + 0x154) + 0xE), *(s32*)((u8*)gPlayer1Racer + 0x15C),
                                gFreeCamObj);
                p = &gPlayers[gPlayer1Racer->unkAC];
                p->unk308 = 3;
                p->unk2F0 = (s32*)((u8*)gPlayer1Racer->unk358->model + 0xB8);
                p->unk228 |= 0x12;
                p->unk2F4 = (s16*)((u8*)gPlayer1Racer->unk358->model + 0x140);
                Camera_SetView((u8*)p, 0xC);
                res = 0;
            }
        }
        break;
    case 3:
        gPlayer1Racer->unk230 &= ~0x28000000;
        gRaceDir = 1;
        *((u8*)gPlayer1Racer->unk43C + 0x45) = gApproachCfg.unk1;
        gCopsOn = 1;
        if (gCheckpoints[4].pos < gCheckpoints[3].pos) {
            gRaceDir = -1;
        }
        kind = gPlayer1Racer->unk43C->unk1;
        if (gRaceDir < 0) {
            off = -off;
        }
        r = gRacerList[0].first;
        for (n = *gRacerList[0].lastIndex; n >= 0; n--) {
            if ((r->unk43C->unk1 & 0xF) == (kind & 0xF) && r != gPlayer1Racer) {
                RW(0x168) = gCheckpoints[3].key;
                RW(0x16C) = gRaceDir;
                RW(0x39C) = 0;
                r->speed = 0;
                RW(0x170) = (gCheckpoints[3].pos << 16) + off;
                *((u8*)r->unk43C + 0x45) = gApproachCfg.unk1;
                RW(0x2C0) = 0;
                r->unk234 &= ~0x200;
                off += gRaceDir < 0 ? -0x60000 : 0x60000;
                Racer_PutOnBike((u8*)r, 1);
                m = (u8*)r->model;
                *(s16*)((u8*)r + 0x3BC) = 1;
                ModelVar_Select(m, gVariantByState[*(s32*)(m + 0xB4)]);
                *(u32*)(m + 0x24) = (*(u32*)(m + 0x24) & ~0x3F000) | (((kind & 0xF) ? 4 : 8) << 12);
            }
            r = (Racer*)((u8*)r + gRacerList[0].stride);
        }
        res = 0;
        break;
    case 4:
        gCopsOn = 0;
        gTrafficOn = 0;
        gPlayer1Racer->unk230 |= 0x28000000;
        kind = gPlayer1Racer->unk43C->unk1;
        r = gRacerList[0].first;
        for (n = *gRacerList[0].lastIndex; n >= 0; n--) {
            if ((r->unk43C->unk1 & 0xF) != (kind & 0xF)) {
                HitHist_Clear((u8*)r);
                q[0] = 2;
                q[1] = 0xE0;
                HitHist_Push(q, 1, r);
            }
            r = (Racer*)((u8*)r + gRacerList[0].stride);
        }
        Camera_SetView((u8*)&gPlayers[gPlayer1Racer->unkAC], 10);
        res = 0;
        break;
    case 5:
        *(s32*)((u8*)gPlayer1Racer->unk43C + 0x28) = gGameState->frame;
        *((u8*)gPlayer1Racer->unk43C + 0x27) = 0xF9;
        gPlayers[0].unk228 |= 0x14;
        break;
    }
    return res;
}

#undef RW
#undef PW
