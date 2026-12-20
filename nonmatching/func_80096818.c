// Player_StepCopStart (G): 38 structural differences. The racer loop is as in HitHist_TryFinish (RacerList* l); n + 1
// separately (fold otherwise gives (a − 1) − n); in the dir < 0 branch the original writes all three components of d
// and then d[1] = y again. Remaining: the 2/0 choice for Sfx_StartAmbient (GCC does xori/sltu, the original a branch),
// the store order of 0x39C and gCopStartTime, the gDashRects base.
// Player_StepCopStart (G): 38 структурних розбіжностей. Цикл гонщиків — як у HitHist_TryFinish (RacerList* l); n + 1 окремо
// (fold інакше дає (a − 1) − n); у гілці dir < 0 оригінал пише всі три компоненти d і знову d[1] = y. Лишилися: вибір
// 2/0 для Sfx_StartAmbient (GCC робить xori/sltu, в оригіналі перехід), порядок запису 0x39C і gCopStartTime, база
// gDashRects.

extern s32 gCopStartTime;
extern s32 gRollingStart;
extern s32 gCopModeSpeed[];
extern s32 gCopModeSpeedRolling[];
extern s32 gWaitSpeed[];
extern s32 gWaitSpeedRolling[];
extern s32 gCopStartPlaces[];
extern s32 gCopStartLimits[];
extern s32 gRaceTimerStart;

s32 Player_StepCopStart(u8* r, s32 dt) {
    s32 n;
    s32 i;
    Racer* o;
    RacerList* l;
    TrackDirEnt* e;
    s16 d[3];
    s16 y;
    s32 ok;
    s32 fin;
    s32 k;
    s32 ahead;
    HitHist* h;

    n = 0;
    switch (gCopStartFlags) {
        case 1:
            gCopStartTime = 0;
            Sfx_StartAmbient(4);
            if (((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) != 2) {
                if (gRollingStart == 0) {
                    *(s32*)(r + 0x39C) = gCopModeSpeed[gGameState->difficulty];
                } else {
                    *(s32*)(r + 0x39C) = gCopModeSpeedRolling[gGameState->difficulty];
                }
                return 0;
            }
            (*(ObjSlotInfo**)(r + 0x43C))->place = Race_GetPlace((Racer*)r, 0);
            l = gRacerList;
            i = *l->lastIndex;
            o = l->first;
            for (; i >= 0; i--) {
                if (o->unk140 != 0 && (u32)(o->model->u25C.animClass - 3) < 2) {
                    n++;
                }
                o = (Racer*)((u8*)o + l->stride);
            }
            ahead = n + 1;
            if ((*(ObjSlotInfo**)(r + 0x43C))->place < gNumRacers - ahead - gCopStartPlaces[gGameState->difficulty]) {
                if (gRollingStart == 0) {
                    *(s32*)(r + 0x39C) = gWaitSpeed[gGameState->difficulty];
                } else {
                    *(s32*)(r + 0x39C) = gWaitSpeedRolling[gGameState->difficulty];
                }
                return 0;
            }
            if (((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2 && *(u32*)(*(u8**)(r + 0x354) + 0x25C) < 3 &&
                !((*(u32*)(r + 0x24) >> 27) & 1)) {
                ObjNode_AddKind5(r);
                SpuStrm_Pause(0);
            }
            e = Route_FindDir(*(Ent120**)(r + 0x1AC), *(u16*)(r + 0x168));
            if (e != NULL) {
                d[0] = *(s16*)(*(u8**)(r + 0x154) + 0xE);
                y = *(s16*)(*(u8**)(r + 0x154) + 0x10);
                d[1] = y;
                d[2] = *(s16*)(*(u8**)(r + 0x154) + 0x12);
                if (e->dir < 0) {
                    d[0] = -d[0];
                    d[1] = -d[1];
                    d[2] = -d[2];
                    d[1] = y;
                }
                if (ABS(Vec3_DotS((s16*)(r + 0x1BC), d)) < 0xF333) {
                    if (gRollingStart == 0) {
                        *(s32*)(r + 0x39C) = gWaitSpeed[gGameState->difficulty];
                    } else {
                        *(s32*)(r + 0x39C) = gWaitSpeedRolling[gGameState->difficulty];
                    }
                    if (gDemoMode == 0) {
                        return 0;
                    }
                }
            }
            gRaceTimerStart = gGameState->frame;
            break;
        case 2:
            if (((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) != 2) {
                goto skip;
            }
            gDashRects[*(u16*)(r + 0xAC)].unk74 = gGameState->frame;
            gCopStartTime = 0;
            gDashRects[*(u16*)(r + 0xAC)].unk6C = 0;
            if (*(u16*)(r + *(s8*)(r + 0x3B2) * 8 + 0x3B4) > 2) {
                gCopStartFlags = (gCopStartFlags & ~2) | 4;
                return 0;
            }
            break;
        case 4:
            if (((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) != 2) {
                goto skip;
            }
            gCopStartTime += dt;
            fin = (u8)((*(ObjSlotInfo**)(r + 0x43C))->place + 4) < 2;
            if (gCopStartTime > 20000 && !fin && *(u32*)(r + 0xB4) > 0x11) {
                Sfx_StartAmbient(1);
            }
            if (gCopStartTime >= gCopStartLimits[gGameState->difficulty] >> 1) {
                gCopStartFlags &= ~4;
                if (fin) {
                    k = 2;
                    if ((*(ObjSlotInfo**)(r + 0x43C))->place == 0xFC) {
                        k = 0;
                    }
                    Sfx_StartAmbient(k);
                    gCopStartFlags |= 0x10;
                    return 0;
                }
                gCopStartFlags |= 8;
                gCopStartTime = 0;
                gDashRects[*(u16*)(r + 0xAC)].unk74 = gGameState->frame;
            }
            return 0;
        case 8:
            if (((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) != 2) {
                goto skip;
            }
            if (gCopStartTime + dt <= gCopStartLimits[gGameState->difficulty] >> 1) {
                gCopStartTime += dt;
                return 0;
            }
            gCopStartFlags &= ~8;
            gCopStartTime = 0;
            return 0;
        case 0x10:
            if (((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) != 2) {
                goto skip;
            }
            return 0;
    }
    if (((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2) {
        gCopStartFlags &= ~7;
    }
skip:
    if (gDemoMode == 0 && (*(ObjSlotInfo**)(r + 0x43C))->unk28 == 0 && gPlayers[*(u16*)(r + 0xAC)].unk304 == 0 &&
        !(gPlayers[*(u16*)(r + 0xAC)].flags & 0x2008)) {
        h = &((HitHist*)(r + 0x3BC))[*(s8*)(r + 0x3B2) - 1];
        ok = 0;
        if (h->type == 3) {
            ok = h->id >> 5 == 3;
        }
        if (*(s32*)(r + 0x1E0) <= 0x6B4A1 || (!ok && *(u16*)(r + 0x16A) == 0)) {
            *(u32*)(r + 0x230) &= 0xD7FFFFFF;
        }
    }
    return 1;
}
