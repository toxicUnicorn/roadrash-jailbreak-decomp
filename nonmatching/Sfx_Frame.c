// Draft of Sfx_Frame (racesnd, 633 instructions): control flow and calls match, 46 difference blocks. Remaining: frame
// 0x38 versus 0x40 — in the original the second loop also has fp as a copy of s7 = &D_8005B410[i] (induction with step
// 4), ours computes the address from the index; the original places the Sfx_UpdateEngines call differently (branch k ==
// 0 as a separate block after the numPlayers check); minor v0/v1 differences in re-reads of e->time/e->playing and the
// `move a0,s0` copy for r->unk43C.
// Needs Ent44, Slot118, BgSnd from racesnd.c (put the function in its place in the TU)
// Чернетка Sfx_Frame (racesnd, 633 інструкції): потік керування й виклики збігаються, 46 блоків розбіжностей. Лишилося:
// кадр 0x38 проти 0x40 — в оригіналі в другому циклі ще й fp як копія s7 = &D_8005B410[i] (індукція з кроком 4), у нас
// адресу обчислено з індексу; виклик Sfx_UpdateEngines оригінал розміщує інакше (гілка k == 0 окремим блоком після
// перевірки numPlayers); дрібні розбіжності v0/v1 у перечитуваннях e->time/e->playing і копія `move a0,s0` для
// r->unk43C.
// Потрібні Ent44, Slot118, BgSnd з racesnd.c (функцію ставити на її місце в TU)
extern s32 D_8005AD48;
extern s32 D_8005B430;
extern s32 D_8005B424;
extern s8 D_80052630[]; // extra's engine sound by state (modulo 6) / звук двигуна статиста за станом (за модулем 6)

// Per-frame sound. For each player: the listener (func_80016768) — the player or their racer, reverb
// (D_8005B40C[i].unk18..unk20, smoothly to 0x4FFF or 0), engine sounds and extra sounds, deferred sounds
// unk30/unk38/unk40. Every fourth frame redistributes the engine channels (Sfx_UpdateEngines), then updates the engine
// sounds of neighbours D_8005B410: state 1 — engine (pitch from revs), 6 — extra, 2 — one-shot sound, 3..5 — collision
// sounds. At the end — the background track D_800D6BC0 and the deferred sound D_8005B424
// Звук за кадр. Для кожного гравця: слухач (func_80016768) — гравець або його гонщик, реверберація
// (D_8005B40C[i].unk18..unk20, плавно до 0x4FFF або 0), звуки двигуна й додаткові звуки, відкладені звуки
// unk30/unk38/unk40. Кожного четвертого кадру перерозподіляє канали двигунів (Sfx_UpdateEngines), далі оновлює звуки
// двигунів сусідів D_8005B410: стан 1 — двигун (висота від обертів), 6 — статист, 2 — разовий звук, 3..5 — звуки
// зіткнень. Наприкінці — фонова доріжка D_800D6BC0 і відкладений звук D_8005B424
void Sfx_Frame(void) {
    s32 rev = 0;
    u32 i;
    s32 k;
    s32 j;
    s32 want;
    s32 lim;
    s32 d;
    s32 pitch;
    s32 id;
    s32 bike;
    s32 spd;
    s16* v;
    Racer* r;
    Player* pl;
    Ent44* e;

    if (D_8005B42C != NULL) {
        if (D_8005B40C == NULL) {
            goto bg;
        }
        for (i = 0; i < gGameState->numPlayers; i++) {
            pl = &gPlayers[i];
            r = D_8005B42C[i].racer;
            if (pl->unk228 == 2 && (gGameState->raceMode & 1)) {
                D_800D6C00[1] = 0;
            }
            if (pl->unk304 != 0 || r->model->u25C.animClass >= 3) {
                func_80016768(i, ((Racer*)pl)->x, ((Racer*)pl)->z, (((Racer*)pl)->rot[3][0] * (((Racer*)pl)->speed >> 4)) >> 8,
                              (((Racer*)pl)->rot[3][2] * (((Racer*)pl)->speed >> 4)) >> 8, (s16)gCams[0]->unk7C);
            } else {
                func_80016768(i, r->x, r->z, r->vel[0], r->vel[2], (s16)gCams[0]->unk7C);
            }
            want = (((r->model->u25C.animClass < 3 ? r->flags0 : r->model->flags0) >> 5 & 3) == 1) << 1;
            if (want != D_8005B40C[i].unk18 && D_8005B434 == 0) {
                D_8005B40C[i].unk18 = 1;
                lim = 0;
                if (want) {
                    lim = 0x4FFF;
                }
                rev = 1;
                if (D_8005B40C[i].unk1C < 0) {
                    d = 0x800;
                } else {
                    d = ABS(D_8005B40C[i].unk1C - (r->route.pos >> 16)) << 11;
                }
                if (!want) {
                    d = -d;
                }
                D_8005B40C[i].unk20 += d;
                D_8005B40C[i].unk1C = r->route.pos >> 16;
                if ((u32)D_8005B40C[i].unk20 >= 0x5000) {
                    D_8005B40C[i].unk18 = want;
                    D_8005B40C[i].unk20 = lim;
                    D_8005B40C[i].unk1C = -1;
                }
            }
            EngineSnd_Update(i);
            SkidSnd_Update(i);
            for (k = 0; k < 2; k++) {
                if (D_8005B40C[i].unk38[k] != 0 && --D_8005B40C[i].unk40[k] <= 0) {
                    D_8005B40C[i].unk40[k] = 0;
                    Sfx_PlayWorld(((Racer*)D_8005B40C[i].unk38[k])->x, ((Racer*)D_8005B40C[i].unk38[k])->z,
                                  D_8005B40C[i].unk30[k], 0);
                    D_8005B40C[i].unk38[k] = 0;
                    D_8005B40C[i].unk30[k] = 0;
                }
            }
        }
        if (rev) {
            if (gGameState->numPlayers == 1) {
                Snd_SetReverbDepth(D_8005B40C[0].unk20, D_8005B40C[0].unk20);
            } else {
                Snd_SetReverbDepth(D_8005B40C[0].unk20, D_8005B40C[1].unk20);
            }
        }
    }
    if (D_8005B40C == NULL) {
        goto bg;
    }
    if ((D_8005B430++ & 3) == 0) {
        k = (D_8005B430 & 4) >> 2;
        if (k == 0 || gGameState->numPlayers == 2) {
            Sfx_UpdateEngines(k);
        }
    }
    for (i = 0; i < gGameState->numPlayers; i++) {
        for (j = 0; j < D_8005B40C[i].first + D_8005B40C[i].count; j++) {
            e = &D_8005B410[i][j];
            if (e->owner == 0xE0) {
                continue;
            }
            if (((e->owner >> 5) == 5) & ((e->owner & 0x1F) >= 29)) {
                r = (Racer*)&gHazardObjs[(e->owner & 0x1F) - 29];
            } else {
                r = (Racer*)((u8*)gRacerList[e->owner >> 5].first + gRacerList[e->owner >> 5].stride * (e->owner & 0x1F));
            }
            bike = 0;
            if (e->state == 2 && r->model->u25C.animClass >= 3) {
                r = r->model;
                bike = 1;
            }
            e->x = r->x;
            e->z = r->z;
            if (((e->owner >> 5) == 5) & ((e->owner & 0x1F) >= 29)) {
                v = (s16*)((u8*)r + 0xD6);
                spd = *(s32*)((u8*)r + 0xDC);
                e->state = 6;
            } else {
                v = &r->rot[3][0];
                spd = r->speed;
            }
            spd >>= 4;
            e->dx = (v[0] * spd) >> 8;
            e->dz = (v[2] * spd) >> 8;
            if (e->state == 1) {
                if ((r->unkAC >> 5) == 0) {
                    pitch = (r->u25C.rpm >> 16) + (r->u25C.rpm >> 17);
                } else {
                    pitch = r->speed >> 10;
                }
                pitch += 0x180;
                if (pitch < 0x2C0) {
                    pitch = 0x2C0;
                }
                if (e->playing == 0) {
                    if ((r->unkAC >> 5) == 0) {
                        if (r->state < 9) {
                            id = (r->unk43C->unk1 >> 4) & 1;
                        } else if (r->state < 0x12) {
                            id = ((r->unk43C->unk1 >> 4) & 1) + 2;
                        } else {
                            id = 4;
                        }
                    } else {
                        id = D_80052630[r->state % 6];
                    }
                    e->pitch = pitch;
                    NearSnd_Start(j, i, D_8005B420, id);
                    e->state = 1;
                } else {
                    e->pitch = pitch;
                }
                if ((r->state >= 0x12 && r->model->u25C.animClass < 3) ||
                    ((gGameState->raceMode & 1) && (r->unkAC >> 5) == 3 && r->state == 0)) {
                    NearSnd_StartRacerB(e->owner, i);
                }
            }
            if (e->state == 6 && e->playing == 0 && gHazardSfxId >= 0) {
                e->pitch = SndBank_GetPitch(D_8005B420, gHazardSfxId, 0);
                NearSnd_Start(j, i, D_8005B420, gHazardSfxId);
            }
            if (e->state == 2 && e->time < gGameState->unkC) {
                if (bike) {
                    r->unk23C &= 0xF3;
                } else {
                    r->model->unk23C &= 0xF3;
                }
                NearSnd_Stop(j, i);
            }
            if ((u32)(e->state - 3) < 3 && r->state >= 0x12 && r->model->u25C.animClass >= 3) {
                NearSnd_Stop(j, i);
            }
            if (e->owner != 0xE0 && e->playing) {
                NearSnd_Update(j, i);
            }
        }
    }
bg:
    if (D_800D6BC0.handle != 0 && D_800D6BC0.until < gGameState->frame) {
        Sfx_Stop(D_800D6BC0.handle);
        D_800D6BC0.handle = 0;
        if (D_800D6BC0.kind >= 0) {
            D_800D6BC0.pending = 1;
            D_800D6AA0[D_800D6BC0.kind].unk8 = 4;
        }
    }
    if (D_800D6BC0.pending == 0 && D_8005AD48 == 8) {
        D_800D6BC0.pending = 1;
    }
    if (D_800D6BC0.locked != 0 && D_800D6BC0.lockUntil < gGameState->frame) {
        D_800D6BC0.locked = 0;
        D_800D6BC0.lockUntil = 0;
    }
    if (D_8005B424 != 0 && D_800D6AA0[0].unk8 == 2) {
        Sfx_PlayWorld(0, 0, 0, D_800D6AA0[0].bank);
        D_8005B424 = 0;
    }
}
