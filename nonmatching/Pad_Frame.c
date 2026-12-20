typedef struct {
    /* 0x0 */ s32 x;
    /* 0x4 */ s32 y;
} Unk540;

extern s32 gPadIdleVibration[4]; // frames without throttle (idle vibration) / кадрів без газу (вібрація холостого ходу)
extern Unk540 gAnalogAxes[4]; // player analog axes (Pad_AnalogCurve) / аналогові осі гравця (Pad_AnalogCurve)
extern s32 gResultsExit;
extern s32 gPausedPlayer;
extern s32 gPadMissing;
extern s32 gHudChanged[];
extern u16 gAnimDefs[][4];
s32 Player_CycleWeapon(PadCtl* p, Racer* r, s32 k);
void Player_ReadAttack(PadCtl* p, Racer* r);
void Anim_StepEvents(PadCtl* p, Racer* r);
void Camera_SetView(u8* r, u32 k);

// Button k under layout p->layout is held; for layout 2 it is overridden by Down (0) and Up (1)
// Кнопка k за розкладкою p->layout утримується; для розкладки 2 її перекривають Down (0) і Up (1)
static inline s32 Pad_Held(PadCtl* p, s32 k) {
    if (p->layoutId == 2 && p->ent[p->layout[k]].timer > 0) {
        if (p->ent[PADK_DOWN].timer > 0) {
            return 0;
        }
        if (p->ent[PADK_UP].timer > 0) {
            return 1;
        }
    }
    return p->ent[p->layout[k]].timer > 0;
}

// Once per frame: fetches controller state, switches the game mode (pause, exit) and converts
// each player's buttons into racer flags (unk230), model flags (unk228) and vibration
// Раз на кадр: забирає стан контролерів, перемикає режим гри (пауза, вихід) і переводить
// кнопки кожного гравця в прапорці гонщика (unk230), моделі (unk228) і вібрацію
void Pad_Frame(void) {
    PadCtl* p;
    Racer* r;
    Racer* m;
    Player* pl;
    PadKey* e;
    s32 changed;
    s32 n;
    s32 i;
    s32 j;
    s32 t;
    u32 on;
    u32 set;
    u32 clr;
    u32 b;
    u32 hb;
    u32 bits;
    s32 a;
    s32 c;
    s32 w;
    s32 spd; // |unk2A4| / unk22C->unkCC (16.16)
    s32 lvl; // vibration strength / сила вібрації
    s32 slow;
    s32 k;
    u16 id;

    EnterCriticalSection();
    Mem_Copy32(gPads, gPadsLive, sizeof(gPads));
    n = gGameState->numPads;
    for (i = 0; i < n; i++) {
        for (j = 0; j < 19; j++) {
            e = &gPadsLive[i].ent[j];
            t = e->timer;
            e->pressed = 0;
            if (t < 0) {
                t = 0;
            }
            e->timer = t;
        }
    }
    if (gGameState->mode == 2) {
        ExitCriticalSection();
        return;
    }
    if (gGameState->mode == 1 && gPadMissing != 0) {
        gGameState->mode = 3;
        changed = 1;
    } else {
        changed = 0;
        for (i = 0; i < gGameState->numPads; i++) {
            p = &gPads[i];
            if (p->ent[p->layout[1]].pressed != 0) {
                // mode == 1 && unk3 == 0 as one word (the original reads a word; for the port — via fields)
                // mode == 1 && unk3 == 0 одним словом (оригінал читає word; для порту — через поля)
                if ((*(u32*)gGameState & 0xFF0000FF) == 1) {
                    gGameState->mode = 3;
                    changed = 1;
                    gPausedPlayer = i;
                } else if (gGameState->mode == 6) {
                    gResultsExit = 1;
                }
            }
        }
    }
    if (gGameState->unk3 != 0) {
        gGameState->mode = 1;
        changed = 1;
    }
    if (gGameState->mode == 1) {
        if (changed) {
            if (gGameState->unk2 != 0) {
                gGameState->dt = 15;
                gGameState->dtRaw = 15;
            } else {
                gGameState->dt = 0;
                gGameState->dtRaw = 0;
            }
        } else {
            gGameState->dtRaw = gGameState->unkC - gGameState->unk14;
        }
    } else {
        gGameState->dt = 0;
        gGameState->dtRaw = 0;
    }
    gGameState->unk14 = gGameState->unkC;
    if (gDemoMode != 0) {
        if (gPads[0].buttons != 0 || gPads[1].buttons != 0 || gPads[2].buttons != 0 ||
            gPads[3].buttons != 0) {
            gGameState->mode = 2;
        }
        return;
    }
    ExitCriticalSection();
    if (changed) {
        Sfx_Pause(gGameState->mode == 3);
    }
    n = gGameState->numPads;
    if ((gPadBufs[1] >> 4) != 8 && n > 2) {
        n = 2;
    }
    for (i = 0; i < n; i++) {
        p = &gPads[i];
        switch (i) {
        case 0:
            pl = &gPlayers[0];
            r = gPlayer1Racer;
            on = !(gPlayer1Racer->unk230 & 0x8000000);
            break;
        case 1:
            if (gPlayer2Racer != NULL) {
                r = gPlayer2Racer;
                pl = &gPlayers[1];
                on = !(gPlayer2Racer->unk230 & 0x8000000);
            } else {
                pl = NULL;
                on = !(gPlayer1Racer->unk230 & 0x8000000);
                r = gPlayer1Racer->unk358;
            }
            break;
        case 2:
            pl = NULL;
            r = gPlayer1Racer->unk358;
            on = 0;
            if (!(gPlayer1Racer->unk230 & 0x8000000)) {
                on = gGameState->monkey[0] == 1;
            }
            break;
        default:
            pl = NULL;
            r = gPlayer2Racer->unk358;
            on = 0;
            if (!(gPlayer2Racer->unk230 & 0x8000000)) {
                on = gGameState->monkey[1] == 1;
            }
            break;
        }
        if ((gGameState->mode == 1) & on) {
            if (p->analog) {
                gAnalogAxes[i].x = Pad_AnalogCurve(p->axis[1], gEnvTuning.curveX);
                gAnalogAxes[i].y = Pad_AnalogCurve(p->axis[2], gEnvTuning.curveY);
            }
            m = r->model;
            if (m->unk140 != 0) {
                if (m->u25C.animClass < 2) {
                    clr = 0;
                    set = 0;
                    if (p->analog) {
                        set = p->ent[PADK_AX1_MIN].pressed > 0;
                        if (p->ent[PADK_AX1_MAX].pressed > 0) {
                            set |= 0x20;
                        }
                        if (p->ent[PADK_AX0_MAX].pressed > 1) {
                            set |= 4;
                        }
                        c = 0;
                        if (p->ent[PADK_AX1_MIN].pressed > 1) {
                            c = 1;
                            if (r->nitros > 0) {
                                set |= 0xC;
                            } else {
                                c = 0;
                            }
                        }
                        if (p->ent[PADK_AX1_MAX].pressed > 1 && p->ent[PADK_AX0_MAX].timer > 0) {
                            set |= 0x400;
                        }
                    } else {
                        k = p->ent[p->layout[3]].timer > 0;
                        hb = (r->unk230 >> 1) & 1;
                        if (hb == 0) {
                            set = -k & 3;
                        }
                        clr = ~-k & 2;
                        k = p->ent[p->layout[4]].timer > 0;
                        hb = (r->unk230 >> 6) & 1;
                        if (hb == 0) {
                            set |= -k & 0x60;
                        }
                        if (!k) {
                            clr |= 0x40;
                        }
                        a = Pad_Held(p, 5);
                        hb = (r->unk230 >> 8) & 1;
                        bits = 0;
                        if (hb == 0) {
                            bits = -a & 0x180;
                        }
                        if (!a) {
                            set |= bits + hb * 0x80;
                        } else {
                            set |= bits;
                        }
                        clr |= ~-a & 0x100;
                        b = Pad_Held(p, 6);
                        hb = (r->unk230 >> 9) & 1;
                        bits = 0;
                        if (hb == 0) {
                            bits = -b & 0x280;
                        }
                        if (!b) {
                            set |= bits + hb * 0x80;
                        } else {
                            set |= bits;
                        }
                        clr |= ~-b & 0x200;
                        if (p->ent[p->layout[3]].pressed > 1) {
                            set |= 4;
                        }
                        c = p->ent[p->layout[7]].timer > 0;
                        if (c && p->ent[p->layout[4]].pressed > 1) {
                            set |= 0x400;
                        }
                    }
                    if (!c) {
                        clr |= 8;
                    }
                    r->unk230 = (c << 3) | (r->unk230 & ~clr) | set;
                    if ((r->hits + r->numHits - 1)->type != 0x10) {
                        Player_ReadAttack(p, r);
                    } else {
                        Anim_StepEvents(p, r);
                    }
                    if (r->model->anim != 0 && !(r->unk43C->unk0 & 0x40)) {
                        if (r->unk440 == 0) {
                            id = r->unk358->unkAC;
                        } else {
                            id = r->unkAC;
                        }
                        gHudChanged[id] |= Player_CycleWeapon(p, r, -1);
                    }
                    j = 0;
                    if (gGameState->numPlayers > 1) {
                        j = i != 0;
                    }
                    if ((gGameState->raceMode & 1) && gGameState->unk48[j] > 0x11 && p->ent[PADK_DOWN].timer > 0 &&
                        p->ent[PADK_TRIANGLE].pressed != 0) {
                        Sfx_PlayWorld(0, 0, 0x6B, 0);
                        Music_CycleVolume();
                        if (r->model->anim != 0 && !(r->unk43C->unk0 & 0x40)) {
                            if (r->unk440 == 0) {
                                id = r->unk358->unkAC;
                            } else {
                                id = r->unkAC;
                            }
                            gHudChanged[id] |= Player_CycleWeapon(p, r, 1);
                        }
                    }
                    if (p->ent[p->layout[8]].pressed > 0) {
                        Sfx_PlayVoice(r->unkAC, 0);
                    }
                    if (p->ent[p->layout[8]].timer > 0) {
                        r->model->unk228 |= 0x800000;
                    } else {
                        r->model->unk228 &= ~0x800000;
                    }
                } else if (r->unk43C->unk28 == 0) {
                    if (gAnimDefs[m->anim][1] == 8) {
                        clr = ((p->ent[PADK_UP].timer > 0) | (p->ent[PADK_CROSS].timer > 0)) << 8;
                        if (p->ent[PADK_LEFT].timer > 0) {
                            clr |= 0x200;
                        }
                        set = ((p->ent[PADK_DOWN].timer > 0) | (p->ent[PADK_SQUARE].timer > 0)) << 7;
                        if (p->ent[PADK_RIGHT].timer > 0) {
                            set |= 0x400;
                        }
                        clr |= set;
                        w = 0;
                        if (clr != 0 || (p->analog && (gAnalogAxes[i].x != 0 || gAnalogAxes[i].y != 0))) {
                            w = 1;
                        }
                        if (p->ent[PADK_TRIANGLE].timer <= 0) {
                            m->unk228 &= ~0x1000;
                        }
                    } else {
                        clr = 0;
                        w = 0;
                    }
                    if (p->ent[PADK_TRIANGLE].pressed > 0) {
                        clr |= 0x1000;
                        gPadsLive[i].ent[PADK_TRIANGLE].firstRep = -1;
                        gPadsLive[i].ent[PADK_TRIANGLE].pressed = 1;
                    }
                    m->unk228 = (m->unk228 & ~0xF80) | clr | (-w & 0x1000800);
                }
                if (pl != NULL) {
                    if (p->ent[p->layout[0]].pressed != 0 && pl->unk304 == 0) {
                        Sfx_PlayWorld(0, 0, 0x6B, 0);
                        Camera_SetView((u8*)pl, (pl->unk21C + 1) & 3);
                    }
                    if (p->ent[p->layout[2]].timer > 0) {
                        if ((u32)pl->unk21C < 4 && !(pl->flags & 1)) {
                            pl->flags |= 7;
                        }
                    } else if (pl->flags & 1) {
                        pl->flags = (pl->flags & ~1) | 6;
                    }
                }
            }
            if (gDemoMode == 0) {
                if (gPadActuators[i].until[1] != 0) {
                    goto idle;
                }
                spd = 0;
                slow = r->speed <= 0x23C35;
                if (r->u260.bike.unk2A4 != 0) {
                    t = ABS(r->u260.bike.unk2A4);
                    spd = FIX_DIV_SIGNED(t, r->unk22C->unkCC);
                }
                if (r->u260.bike.unk2BC > 0x11FFF) {
                    if (spd < 0x8000) {
                        spd = 0x8000;
                    }
                }
                if (r->unk140 != 0 && r->model->u25C.animClass < 2) {
                    if (spd == 0 && (!(r->unk174[4] & 1) || slow) && (r->state > 8 || !slow)) {
                        goto off;
                    }
                    if (spd != 0) {
                        lvl = spd * 0x91 / 0x10000 + 0x6E;
                        gPadIdleVibration[i] = 0;
                    } else {
                        lvl = 0;
                        if (slow) {
                            lvl = 50;
                            if (++gPadIdleVibration[i] > 600) {
                                lvl = 0;
                            }
                        }
                    }
                    if (r->unk174[4] & 1) {
                        t = Fix_Mul64(r->speed, 0x78000) >> 16;
                        if (t > 0x96) {
                            t = 0x96;
                        }
                        gPadIdleVibration[i] = 0;
                        lvl = t < lvl ? lvl : t;
                    }
                    Pad_SetVibrationB(i, -1, lvl);
                } else {
                off:
                    Pad_SetVibrationB(i, -1, 0);
                    gPadIdleVibration[i] = 0;
                }
            }
        } else {
            Pad_SetVibrationB(i, -1, 0);
            Pad_SetVibrationA(i, -1, 0);
        idle:
            gPadIdleVibration[i] = 0;
        }
    }
}
