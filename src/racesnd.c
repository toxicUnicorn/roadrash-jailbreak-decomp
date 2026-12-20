#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "trackobj.h"

u8 gSndDisabled;
s32 gSndBankUploaded;
s32 gSndBank;
NearSndGrp* P32 gNearSnd;
s32 gCountdownSnd;
s32 gMusicVolStep;
EngineSnd* P32 gEngineSnd;

// Starts the sound system; if that fails, the game is silent
// Запускає звукову систему; якщо не вдалося, гра мовчить
void Snd_SysInit(void) {
    s32 r;

    RaceSnd_ResetState();
    Snd_SpuInit();
    r = Snd_Init(1, 0x01002001, 4, 12, 5, 0x18, 0);
    Spu_InitTransfer();
    if (r == 0) {
        gSndDisabled = 1;
    }
}

// Stops the sound system
// Зупиняє звукову систему
void Snd_SysQuit(void) {
    Spu_QuitTransfer();
    Snd_Shutdown();
}

// A sound bank has reached the SPU: marks its slot ready and releases the read block; x == 0 — the race bank
// Банк звуків уже в SPU: позначає його слот готовим і звільняє блок читання; x == 0 — банк гонки
void SndBank_OnUploaded(u32 x) {
    if (x != 0) {
        u32 i = (x >> 16) & 0x7F;
        gSndSlots[i].state = 2;
        Blk_ReleaseNoCS(x & 0xFF);
    } else {
        gSndBankUploaded = 1;
    }
}

// Two players: starts the looped sound of the countdown
// Двоє гравців: запускає циклічний звук зворотного відліку
void CountdownSfx_Start2P(void) {
    SfxParams arg;

    if (gGameState->numPlayers == 2) {
        arg.pan = 0x40;
        arg.vol = (gAudioVol.sfx * 127) >> 7;
        arg.pitch = -1;
        gCountdownSnd = Sfx_Play(gSndBank, 0x6E, 0, 1, &arg);
    }
}

// Stops the sound of the countdown
// Зупиняє звук зворотного відліку
void CountdownSfx_Stop(void) {
    Sfx_Stop(gCountdownSnd);
    gCountdownSnd = 0;
}

extern s32 gEngineTunes[][5];
extern s32 gGearPitch[10];
s32 Fix_Mul64(s32 a, s32 b);

// For each player fills a gEngineSnd entry: the racer, bike parameters and inverses
// of its characteristics
// Для кожного гравця заповнює запис gEngineSnd: гонщик, параметри мотоцикла й обернені величини
// його характеристик
void EngineSnd_InitPlayers(void) {
    u32 i;
    s32 k;
    EngineSnd* e;
    Racer* r;
    BikeSpec* m;
    s32 v;

    for (i = 0; i < gGameState->numPlayers; i++) {
        e = &gEngineSnd[i];
        r = gRacers[i];
        e->racer = r;
        m = r->spec;
        e->tune = gEngineTunes[gGameState->playerBike[i] / 9];
        for (k = 0; k < 10; k++) {
            v = Fix_Mul64(m->maxTorque, m->gearRatios[k]);
            if (v != 0) {
                gGearPitch[k] = Fix_Mul64(m->gearRatios[0], RECIP(v));
            }
        }
        e->rpmScale = Fix_Mul64(e->tune[0] << 4, RECIP(m->redline));
        e->slideScale = RECIP(m->unkCC >> 1);
        e->brakeScale = RECIP(m->unkCC >> 2);
        e->unk50 = RECIP((m->unk190 >> 2) + (m->unk190 >> 1));
    }
}

// Places the listener of player i: position (a, b), velocity (c, d) and view angle e
// Ставить слухача гравця i: позиція (a, b), швидкість (c, d) і кут огляду e
void NearSnd_SetListener(s32 i, s32 a, s32 b, s32 c, s32 d, s32 e) {
    NearSndGrp* p = &gNearSnd[i];

    p->angle = 0x800 - e;
    p->x = a;
    p->z = b;
    p->velX = c;
    p->velZ = d;
}

extern s32 gChanVol[7];
void Snd_Calc3D(s32 i, s32 x, s32 z, s32 dx, s32 dz, s32* vol, s32* pan, s32* pitch, s32 mode);

// Starts the engine sounds of player i (if not yet started): four bank voices with volume and
// pan by the racer's position
// Запускає звуки двигуна гравця i (якщо ще не запущено): чотири голоси банку з гучністю й
// панорамою за позицією гонщика
void EngineSnd_StartPlayer(s32 i) {
    EngineSnd* e = &gEngineSnd[i];
    SfxParams p;
    s32 vol;
    s32 pan;

    if (e->started) {
        return;
    }
    Snd_Calc3D(i, e->racer->x, e->racer->z, 0, 0, &vol, &pan, NULL, 0);
    p.pan = pan;
    p.pitch = (e->pitch * e->doppler) >> 16;
    vol = (vol * gChanVol[0]) >> 7;
    p.vol = (vol * e->mix) >> 7;
    e->hLow = Sfx_Play(e->bank, 0, 0, 1, &p);
    p.vol = 0;
    e->hLoopA = Sfx_Play(e->bank, 3, 0, 1, &p);
    Sfx_SetPitchLFO(e->hLoopA, 1);
    e->pitchBase = 0x80;
    p.pitch = 0x80;
    e->hLoopB = Sfx_Play(e->bank, 2, 0, 1, &p);
    if (SND_CHAN(e->hLoopA) - SND_CHAN(e->hLoopB) != 1) {
        Sfx_Stop(e->hLoopB);
        Sfx_Stop(e->hLoopA);
        Sfx_SetPitchLFO(e->hLoopA, 0);
        e->hLoopB = -1;
        e->hLoopA = -1;
    }
    p.vol = (vol * (127 - e->mix)) >> 7;
    p.pitch = -1;
    e->hIdle = Sfx_Play(e->bank, 4, 0, 1, &p);
    e->hEngine = 0;
    e->pitchStep = 0;
    e->mixStep = 0;
    e->restart = 0;
    e->wobble = 0;
    e->hSkid1 = 0;
    e->hSkid2 = 0;
    e->skidSfx1 = -1;
    e->skidSfx2 = -1;
    e->landTicks = 0;
    e->pitchTarget = e->pitch;
    e->mixTarget = e->mix;
    e->vol = vol;
    e->pan = pan;
    e->started = 1;
}

#define MIN(a, b) ((a) < (b) ? (a) : (b))

// Engine sound of player i per frame: pitch from RPM, volume from the gear; at idle plays voice 4,
// otherwise voice 1 (with a slight tremor); picks the loop points of voices unk1C and unk20 by racer state.
// If the sound is already started, sets the pitch and volume targets for a smooth transition, otherwise starts it
// Звук двигуна гравця i за кадр: висота від обертів, гучність від передачі; на холостих грає голос 4,
// інакше голос 1 (з легким тремтінням); точки петлі голосів unk1C і unk20 вибирає за станом гонщика.
// Якщо звук уже запущено, задає цілі висоти й гучності для плавного переходу, інакше запускає його
void EngineSnd_Update(s32 i) {
    EngineSnd* e = &gEngineSnd[i];
    s32 v;
    s32 pitch;
    s32 vol;
    s32 k;
    u32 f;
    SfxParams p;
    s32 a;
    s32 pan;
    s32 pt;

    v = Fix_Mul64(e->racer->u25C.rpm >> 4, e->rpmScale);
    pitch = -(e->racer->model->u25C.animClass < 3 && e->racer->model->anim != 0) & v;
    vol = 0;
    if (e->racer->model->u25C.animClass < 2) {
        vol = -1;
    }
    vol &= MIN(Fix_Mul64(e->racer->driveForce, gGearPitch[e->racer->gear]) >> 9, 0x7F);
    Snd_Calc3D(i, e->racer->x, e->racer->z, e->racer->vel[0], e->racer->vel[2], &a, &pan, &pt, 0);
    e->vol = (a * gChanVol[0]) >> 7;
    e->pan = pan;
    e->doppler = pt;
    if (pitch < 0x380) {
        pitch = 0x380;
        if (e->hIdle == 0) {
            p.vol = (e->vol * (0x7F - e->mix)) >> 7;
            p.pan = e->pan;
            p.pitch = (e->doppler * SndBank_GetPitch(e->bank, 4, 0)) >> 16;
            e->hIdle = Sfx_Play(e->bank, 4, 0, 1, &p);
            Sfx_Stop(e->hEngine);
            e->hEngine = 0;
        }
    } else {
        if (e->hEngine == 0) {
            p.vol = (e->vol * (0x7F - e->mix)) >> 7;
            p.pan = e->pan;
            p.pitch = (e->pitch * e->doppler) >> 16;
            e->hEngine = Sfx_Play(e->bank, 1, 0, 1, &p);
            Sfx_Stop(e->hIdle);
            e->hIdle = 0;
        }
        if ((u8)(e->racer->unk216 - 1) >= 2) {
            pitch += ((GetRCnt(0xF2000002) & 0xFF) * 101) >> 8;
            vol += ((GetRCnt(0xF2000002) & 0xFF) * 11) >> 8;
        }
    }
    if (e->racer->driveForce < e->racer->maxDrive >> 1 && !(e->racer->rideFlags & 0x20)) {
        e->pitchBase = e->tune[2];
        k = 0;
    } else {
        e->pitchBase = e->tune[1];
        k = 1;
    }
    Sfx_SetLoopAddr(k << 7, e->hLoopB);
    f = e->racer->rideFlags;
    k = 0;
    if (f & 0x200) {
        k = 4;
    } else if (f & 0x20) {
        k = 2;
    }
    Sfx_SetLoopAddr(k << 7, e->hLoopA);
    if (e->gear < e->racer->gear) {
        pitch += 0x200;
    } else if (e->racer->gear < e->gear) {
        pitch -= 0x200;
        vol += 0x60;
        vol = vol >= 0x7F ? 0x7E : vol;
    }
    e->gear = e->racer->gear;
    pitch = MIN(pitch, e->tune[0]);
    if (e->started) {
        e->pitchTarget = pitch;
        e->mixTarget = vol;
        e->pitchStep = (pitch - e->pitch) >> 1;
        e->mixStep = (vol - e->mix) >> 1;
    } else {
        EngineSnd_StartPlayer(i);
    }
}

extern s32 gCommonSndBank;
extern s32 gSndMuted;

// Branchless clamp of v to the range 0..hi
// Обмеження v до діапазону 0..hi без розгалужень
#define Clamp0(v, hi) ((~((v) >> 31) & (v)) + ((((hi) - (v)) >> 31) & ((hi) - (v))))

// Volume v, or 0 if sounds are off (gSndMuted), branchless
// Гучність v або 0, якщо звуки вимкнено (gSndMuted), без розгалужень
static inline s32 Snd_Mute(s32 v) {
    return v + (-gSndMuted & -v);
}

// Racer field at a raw offset (parts of Racer that have no names yet)
// Поле гонщика за сирим зміщенням (ділянки Racer, що ще не мають назв)
#define RACER_S32(r, off) (*(s32*)((u8*)(r) + (off)))

// Extra sounds of player i per frame (bank gCommonSndBank): two voices, id1/vol1 (descriptor e->unk24)
// and id2/vol2 (e->unk28); a voice restarts when the sound number changes, otherwise only updates
// its parameters. While e->unk7C is nonzero (bit 0 — racer, bit 1 — bike after a fall), the sound
// depends on speed and ground contact and fades out when the speed drops below 0x8000; otherwise
// the number is chosen by racer state (offsets 0x24, 0x28C, 0x2A4, 0x2B8, 0x2BC). At the end —
// effects ObjNode_AddKind7 and ObjNode_AddKind2 by flags rideFlags
// Додаткові звуки гравця i за кадр (банк gCommonSndBank): два голоси, id1/vol1 (дескриптор e->unk24)
// і id2/vol2 (e->unk28); голос перезапускається, коли змінюється номер звуку, інакше лише оновлює
// параметри. Поки e->unk7C ненульове (біт 0 — гонщик, біт 1 — мотоцикл після падіння), звук
// залежить від швидкості й торкання землі й гасне, коли швидкість падає нижче 0x8000; інакше
// номер вибирають за станом гонщика (зміщення 0x24, 0x28C, 0x2A4, 0x2B8, 0x2BC). Наприкінці —
// ефекти ObjNode_AddKind7 і ObjNode_AddKind2 за прапорцями rideFlags
void SkidSnd_Update(s32 i) {
    EngineSnd* e = &gEngineSnd[i];
    Racer* m;
    s32 vol1;
    s32 vol2;
    s32 id1;
    s32 id2;
    s32 ground;
    s32 k;
    s32 t;
    s32 vol;
    s32 pan;
    SfxParams p;

    vol1 = 0;
    vol2 = 0;
    id1 = -1;
    id2 = -1;
    ground = (u8)(e->racer->unk216 - 1) >= 2;
    if (e->restart > 0) {
        if (e->restart & 1) {
            vol1 = e->racer->speed > 0x7FFFF ? 0x7F : e->racer->speed >> 12;
            if (ABS(e->racer->y - e->racer->basePos[1]) < 0x4000) {
                if (ground) {
                    id1 = ABS(e->racer->u260.bike.lean) > 0x4000 ? 0x12 : 0x10;
                } else {
                    id1 = ABS(e->racer->u260.bike.lean) > 0x4000 ? 0x11 : 0xC;
                }
            } else {
                id1 = -1;
            }
            if (e->racer->speed < 0x8000) {
                id1 = -1;
                e->restart &= ~1;
            }
        }
        if (e->restart & 2) {
            k = 0;
            if ((RACER_S32(e->racer, 0x184) & 1) || e->racer->unk216 >= 3) {
                k = 1;
            }
            m = e->racer->model;
            vol2 = m->speed > 0x7FFFF ? 0x7F : m->speed >> 12;
            id2 = k + 0x13;
            if ((m->moveFlags & 0x40000000) && ABS(m->y - m->basePos[1]) >= 0x4000) {
                id2 = -1;
            }
            if (e->skidSfx2 < 0 && id2 >= 0) {
                if (e->racer->unk216 == 4) {
                    Sfx_PlayWorld(e->racer->model->x, e->racer->model->z, 0x66, 0);
                } else {
                    Sfx_PlayWorld(e->racer->model->x, e->racer->model->z, 0x37, 0);
                }
            }
            if (e->racer->model->speed < 0x8000) {
                id2 = -1;
                e->restart &= ~2;
            }
        }
    } else if (e->racer->u238.flags & 0x400) {
        id1 = -1;
    } else {
        if ((((u32)RACER_S32(e->racer, 0x24) >> 25) & 3) != 0 || e->landTicks != 0) {
            id1 = 0x11;
            if ((((u32)RACER_S32(e->racer, 0x24) >> 25) & 3) != 0) {
                e->landTicks = 4;
            } else {
                e->landTicks--;
            }
            vol1 = e->landTicks * 32;
            vol1 = Clamp0(vol1, 0x7F);
        }
        if (e->racer->u260.bike.unk2BC > 0x11FFF) {
            if (ABS(e->racer->u260.bike.lean) > 0x4000) {
                id1 = 0xC;
                vol1 = Fix_Mul64(e->slideScale, ABS(e->racer->u260.bike.slideAngle)) >> 9;
                vol1 += (Rand_Next() & 0x3F) - 0x20;
                vol1 = Clamp0(vol1, 0x7F);
                if (vol1 < 0x28) {
                    if (e->wobble++ >= 8) {
                        e->wobble = 0;
                        id1 = -1;
                    }
                } else {
                    e->wobble = 0;
                }
                t = ABS(e->racer->u260.bike.slideAngle) - (e->racer->spec->unkCC >> 1);
                id2 = 0xE;
                if (t < 0) {
                    t = 0;
                }
                vol2 = Fix_Mul64(e->brakeScale, t) >> 9;
                vol2 += (Rand_Next() & 0x3F) - 0x20;
                vol2 = Clamp0(vol2, 0x7F);
                e->pitch += vol2;
                e->pitchTarget += vol2;
            } else {
                id1 = 0xD;
                vol1 = e->racer->u260.bike.unk2BC >> 10;
                if (vol1 >= 0x80) {
                    vol1 = 0x7F;
                }
            }
        } else if (e->racer->u260.bike.unk2B8 > 0xC7FF) {
            id1 = 0xE;
            vol1 = (e->racer->u260.bike.unk2B8 - 0xC800) >> 7;
            vol1 = Clamp0(vol1, 0x7F);
        }
        if (ground) {
            if (e->landTicks == 0 && id1 != 0x11) {
                id1 = 0x10;
                vol1 = vol2 < vol1 ? vol1 : vol2;
            }
            id2 = 0xF;
            vol2 = e->racer->speed > 0xFFFFF ? 0x7F : e->racer->speed >> 14;
        }
        if ((u32)(e->racer->model->u25C.animClass - 1) >= 3) {
            vol1 = 0;
        }
    }
    vol = e->vol;
    vol = Snd_Mute((vol * gChanVol[3]) >> 7);
    p.vol = (vol * vol1) >> 7;
    p.pitch = (e->doppler * SndBank_GetPitch(gCommonSndBank, id1, 0)) >> 16;
    p.pan = e->pan;
    if (id1 != e->skidSfx1) {
        e->skidSfx1 = id1;
        if (e->hSkid1 != 0) {
            Sfx_Stop(e->hSkid1);
        }
        if (id1 >= 0) {
            e->hSkid1 = Sfx_Play(gCommonSndBank, id1, 0, 1, &p);
        }
    } else if (e->hSkid1 != 0) {
        Sfx_SetVolPitch(e->hSkid1, &p);
    }
    if (e->restart != 0) {
        Snd_Calc3D(i, e->racer->model->x, e->racer->model->z, 0, 0, &vol, &pan, NULL, 0);
        vol = Snd_Mute((vol * gChanVol[3]) >> 7);
        p.pan = pan;
    }
    p.vol = (vol * vol2) >> 7;
    p.pitch = (e->doppler * SndBank_GetPitch(gCommonSndBank, id2, 0)) >> 16;
    if (id2 != e->skidSfx2) {
        e->skidSfx2 = id2;
        if (e->hSkid2 != 0) {
            Sfx_Stop(e->hSkid2);
        }
        if (id2 >= 0) {
            e->hSkid2 = Sfx_Play(gCommonSndBank, id2, 0, 1, &p);
        }
    } else if (e->hSkid2 != 0) {
        Sfx_SetVolPitch(e->hSkid2, &p);
    }
    if (e->racer->rideFlags & 0x18000000) {
        ObjNode_AddKind7((TrackObj*)e->racer, 1, 600, 0);
    } else if ((RACER_S32(e->racer, 0x184) & 1) && (e->racer->speed >> 16) >= 13) {
        ObjNode_AddKind2((TrackObj*)e->racer, &e->racer->x, 0);
    } else if (e->racer->u260.bike.unk2BC > 0x11FFF && (e->racer->rideFlags & 8)) {
        ObjNode_AddKind2((TrackObj*)e->racer, &e->racer->x, 0);
    }
    if (e->racer->u260.bike.unk2B8 > 0x11FFF && (e->racer->rideFlags & 4)) {
        ObjNode_AddKind2((TrackObj*)e->racer, &e->racer->x, 2);
    }
}

// Sound attached to a point on the track (0x2C bytes)
// Звук, прив'язаний до точки на трасі (0x2C байт)
typedef struct {
    /* 0x00 */ u16 owner;
    /* 0x02 */ u8 pad2[2];
    /* 0x04 */ s32 playing;
    /* 0x08 */ s32 state;
    /* 0x0C */ s32 x;
    /* 0x10 */ s32 z;
    /* 0x14 */ s32 dx; // offset per frame (×64) / зсув за кадр (×64)
    /* 0x18 */ s32 dz;
    /* 0x1C */ s32 pitch;
    /* 0x20 */ u32 handle;
    /* 0x24 */ s32 time; // frame (unkC of the game state) when the sound was stopped / кадр (unkC стану гри), коли звук зупинено
    /* 0x28 */ s32 src; // index into gSndSlots / індекс у gSndSlots
} NearSndCh;


// Starts sound j of player i: shifts the point by the velocity, computes volume, pan and pitch
// Запускає звук j гравця i: зсуває точку на швидкість, рахує гучність, панораму й висоту
void NearSnd_Start(s32 j, s32 i, s32 bank, s32 id) {
    extern NearSndCh* P32 gNearSndChs[2];
    s32 mode = 0;
    NearSndCh* e = &gNearSndChs[i][j];
    s32 x;
    s32 z;
    s32 vol;
    s32 pan;
    s32 pm;
    s32 k;
    SfxParams p;

    if (gNearSndChs[i] == NULL) {
        return;
    }
    x = e->x += e->dx >> 6;
    z = e->z += e->dz >> 6;
    if (e->state == 6) {
        mode = 3;
    }
    Snd_Calc3D(i, x, z, e->dx, e->dz, &vol, &pan, &pm, mode);
    if ((u32)(e->state - 3) < 3) {
        k = 2;
    } else if (e->state == 2) {
        k = 4;
    } else {
        k = 1;
    }
    vol = (vol * gChanVol[k]) >> 7;
    p.vol = vol;
    p.pan = pan;
    p.pitch = (e->pitch * pm) >> 16;
    e->handle = Sfx_Play(bank, id, 0, 1, &p);
    e->playing = 1;
}

// Stops sound j of player i; for a sound from the main part also stops the sounds depending on it
// of the same owner, then frees the entry
// Зупиняє звук j гравця i; для звуку з основної частини зупиняє й залежні від нього
// звуки того самого власника, потім звільняє запис
void NearSnd_Stop(s32 j, s32 i) {
    extern NearSndCh* P32 gNearSndChs[2];
    NearSndCh* P32* base = &gNearSndChs[i];
    NearSndCh* e = *base + j;
    NearSndCh* o;
    s32 k;
    SndSlot* u;
    s32 t;

    if (e == NULL) {
        return;
    }
    if (e->playing) {
        Sfx_Stop(e->handle);
        if (j < gNearSnd[i].first) {
            o = *base + gNearSnd[i].first;
            for (k = 0; k < gNearSnd[i].count; k++, o++) {
                if (e->owner == o->owner && o->state >= 3) {
                    NearSnd_Stop(gNearSnd[i].first + k, i);
                }
            }
        }
        if (e->state == 2) {
            u = &gSndSlots[e->src];
            if (u->state == 3 || e->src < 0) {
                u->state = 4;
                gNearSnd[i].unk2C = 0;
            }
        }
    }
    t = gGameState->time;
    e->owner = 0xE0;
    e->state = 0;
    e->playing = 0;
    e->time = t;
}

// Shifts sound j of player i by its velocity and updates volume, pan and pitch
// Зсуває звук j гравця i на його швидкість і оновлює гучність, панораму й висоту
void NearSnd_Update(s32 j, s32 i) {
    extern NearSndCh* P32 gNearSndChs[2];
    extern s32 gSndMuted; // object sounds are off / звуки об'єктів вимкнено
    NearSndCh* e = &gNearSndChs[i][j];
    s32 st;
    s32 x;
    s32 z;
    s32 mode;
    s32 vol;
    s32 pan;
    s32 pm;
    s32 k;
    SfxParams p;

    st = e->state;
    mode = (st == 6) << 1;
    x = e->x += e->dx >> 6;
    z = e->z += e->dz >> 6;
    if ((u32)(st - 3) < 2) {
        mode = 2;
    }
    Snd_Calc3D(i, x, z, e->dx, e->dz, &vol, &pan, &pm, mode);
    if ((u32)(e->state - 3) < 3) {
        k = 2;
    } else if (e->state == 2) {
        k = 4;
    } else {
        k = 1;
    }
    vol = (vol * gChanVol[k]) >> 7;
    if (gSndMuted != 0) {
        vol = 0;
    }
    p.vol = vol;
    p.pan = pan;
    p.pitch = (e->pitch * pm) >> 16;
    Sfx_SetVolPitch(e->handle, &p);
}

// Hit sound for force x, which is limited to 0..0x33
// Звук удару за силою x, яку обмежено до 0..0x33
s32 HitSfx_ByForce(s32 x) {
    s32 y = x, t;

    t = ~(y >> 31) & y;
    y = 0x33 - y;
    x = t;
    x += (y >> 31) & y;
    return gHitSfxByForce[x];
}

// Leaves sound b of racer a for player i; Sfx_Frame plays it at the place of the racer in c frames. Sound 0x6D has a
// cell of its own
// Відкладає звук b гонщика a для гравця i: Sfx_Frame зіграє його там, де гонщик, через c кадрів. Звук 0x6D має власну
// комірку
void HitSfx_Defer(s32 a, s32 b, s32 c, s32 i) {
    s32 k = b == 0x6D;

    gNearSnd[i].deferSfx[k] = b;
    gNearSnd[i].deferRacer[k] = a;
    gNearSnd[i].deferDelay[k] = c;
}

extern s32 gCommonSndBank; // bank whose sounds are off / банк, звуки якого вимкнено
extern s32 gChanVol[7];

// Plays sound id from bank bank (0 — default) for each player; computes volume and pan
// by point (a, b) relative to the player, (0, 0) — once, centered
// Грає звук id з банку bank (0 — типовий) для кожного гравця; гучність і панораму рахує
// за точкою (a, b) відносно гравця, (0, 0) — один раз, посередині
void Sfx_PlayWorld(s32 a, s32 b, s32 id, s32 bank) {
    u32 i;
    s32 vol;
    s32 pan;
    SfxParams p;

    if (bank == gCommonSndBank) {
        return;
    }
    for (i = 0; i < gGameState->numPlayers; i++) {
        if (a != 0 || b != 0) {
            Snd_Calc3D(i, a, b, 0, 0, &vol, &pan, 0, 0);
        } else {
            vol = 127;
            pan = 64;
            i = gGameState->numPlayers;
        }
        p.pitch = -1;
        p.vol = (vol * gChanVol[3]) >> 7;
        p.pan = pan;
        if (bank == 0) {
            bank = gSndBank;
        }
        Sfx_Play(bank, id, 0, 0, &p);
    }
}

s32 gLastPassSfxTime; // frame of the last sound / кадр останнього звуку

// Sound of something passing by player i, at a quarter of the real distance; not more often than every 76 time units
// Звук чогось, що минає гравця i, на чверті справжньої відстані; не частіше ніж раз на 76 одиниць часу
void PassSfx_Play(s32 i, s32 snd, s32 x, s32 y) {
    s32 d = gLastPassSfxTime - gGameState->time;

    if (ABS(d) >= 76) {
        if (gNearSnd != NULL) {
            x = gNearSnd[i].x + ((x - gNearSnd[i].x) >> 2);
            y = gNearSnd[i].z + ((y - gNearSnd[i].z) >> 2);
        }
        Sfx_PlayWorld(x, y, snd + 0x62, 0);
        gLastPassSfxTime = gGameState->time;
    }
}

// Animation sound event: fires when the instance time reaches time
// Звукова подія анімації: спрацьовує, коли час екземпляра досягає time
typedef struct SndEv {
    /* 0x0 */ u32 time;
    /* 0x4 */ u32 info; // high byte — kind, bits 16..23 — spread, low 16 — sound id / старший байт — вид, біти 16..23 — розкид, молодші 16 — id звуку
    /* 0x8 */ struct SndEv* P32 next;
} SndEv;


// Plays sound event ev at point (x, z) if it matches flags fl
// (bit 7 — player on screen, bits 4–5 — state); returns the next event
// Програє звукову подію ev у точці (x, z), якщо вона підходить під прапорці fl
// (біт 7 — гравець на екрані, біти 4–5 — стан); повертає наступну подію
SndEv* AnimSfx_PlayEvent(s32 x, s32 z, SndEv* ev, u8 fl) {
    s32 v = 0;
    u32 info = ev->info;
    s32 k;

    if ((info & 0x1000000) || ((info & 0x4000000) && (fl & 0x80)) || ((info & 0x2000000) && !(fl & 0x80)) ||
        ((info & 0x40000000) && ((fl >> 4) & 3) != 2) ||
        ((info & 0x20000000) && ((fl >> 4) & 3) == 0 && !(fl & 0x40) &&
         (((GetRCnt(0xF2000002) & 0xFF) * 9) >> 8) == 0)) {
        v = 1;
    }
    if (v) {
        v = *(u16*)&ev->info;
        switch (info & 0xFF000000) {
            case 0x14000000:
                v = (fl & 0xF) + 0x3D;
                break;
            case 0x09000000:
                v += ((((s32)info >> 16) & 0xFF) * (GetRCnt(0xF2000002) & 0xFF)) >> 8;
                break;
            case 0x40000000:
                k = (u32)(GetRCnt(0xF2000002) & 0xFF) >> 7;
                v = k + 0x5A;
                if (((fl >> 4) & 3) == 1) {
                    v = k + 0x5C;
                }
                break;
        }
        Sfx_PlayWorld(x, z, v, 0);
    }
    return ev->next;
}

extern NearSndCh* P32 gNearSndChs[2];

// Extra sound 0xB of racer id on top of the engine (a fall, state >= 0x12) in NearSnd channel group g: if the racer
// already has a playing channel, does nothing; otherwise takes a free channel (in mode 0x21 — at most two occupied),
// and without a free one — the first in the group, stopping it. The channel gets the racer's position and velocity and
// the pitch of sound 0xB
// Додатковий звук 0xB гонщика id поверх двигуна (падіння, стан >= 0x12) у групі каналів NearSnd g: якщо гонщик уже має
// канал, що грає, нічого не робить; інакше бере вільний канал (у режимі 0x21 — не більше двох зайнятих), а без вільного
// — перший у групі, зупинивши його. Канал отримує позицію й швидкість гонщика і висоту звуку 0xB
void NearSnd_StartRacerB(s32 id, s32 g) {
    s32 cnt = 0;
    s32 found;
    s32 i;
    s32 j;
    s32 k;
    s32 end;
    s32 first;
    NearSndCh* e;
    u8* r;
    RacerList* list;

    if (gNearSndChs[g] == NULL) {
        return;
    }
    first = gNearSnd[g].first;
    e = gNearSndChs[g] + first;
    end = first + gNearSnd[g].count;
    for (i = first; i < end; i++, e++) {
        if (e->owner == id && e->state >= 3 && e->playing != 0) {
            return;
        }
    }
    j = first;
    e = gNearSndChs[g] + gNearSnd[g].first;
    found = 0;
    for (; j < end; j++, e++) {
        if (e->playing == 0) {
            found = 1;
            break;
        }
        if (gGameState->raceMode == 0x21 && e->state >= 3) {
            if (++cnt >= 2) {
                return;
            }
        }
    }
    if (!found) {
        j = first;
        k = gNearSnd[g].first;
        for (; j < end; j++) {
        }
        j = k;
        e = gNearSndChs[g] + j;
    }
    if (e->playing != 0) {
        NearSnd_Stop(j, g);
    }
    e->owner = id;
    list = gRacerList;
    r = (u8*)list[id >> 5].first + list[id >> 5].stride * (id & 0x1F);
    e->x = *(s32*)(r + 0xB8);
    e->z = *(s32*)(r + 0xC0);
    e->dx = (*(s16*)(r + 0x1C2) * (*(s32*)(r + 0x1E0) >> 4)) >> 8;
    e->dz = (*(s16*)(r + 0x1C6) * (*(s32*)(r + 0x1E0) >> 4)) >> 8;
    e->pitch = SndBank_GetPitch(gCommonSndBank, 0xB, 0);
    if (*(s32*)(r + 0xB4) == 0) {
        e->state = 5;
    } else {
        e->state = (id & 1) + 3;
    }
    NearSnd_Start(j, g, gCommonSndBank, 0xB);
}

// Next of the three music volumes in a circle
// Наступна з трьох гучностей музики по колу
void Music_CycleVolume(void) {
    if (--gMusicVolStep < 0) {
        gMusicVolStep = 2;
    }
    gAudioVol.music = ((gMusicVolStep << 3) >> 1) * gMusicVolBase[0] >> 4;
}

// Empty in the original
// В оригіналі порожня
void RaceSnd_Stub(void) {
}

NearSndCh* P32 gNearSndChs[2];

void NearSnd_StartRacerB(s32 a, s32 b);

// Starts the extra sound of player i for themselves, unless it is already playing
// Запускає додатковий звук гравця i для нього самого, якщо той ще не грає
void NearSnd_StartOwn(s32 i) {
    NearSndCh* e = gNearSndChs[i] + gNearSnd[i].first;
    NearSndGrp* p = &gNearSnd[i];
    s32 j;

    if (e == NULL) {
        return;
    }
    for (j = p->first; j < p->first + p->count; j++, e++) {
        if (e->state >= 3 && e->owner == i) {
            return;
        }
    }
    NearSnd_StartRacerB(i, i);
}


// Stops the extra sounds of player i
// Зупиняє додаткові звуки гравця i
void NearSnd_StopOwn(s32 i) {
    NearSndCh* e = gNearSndChs[i] + gNearSnd[i].first;
    NearSndGrp* p = &gNearSnd[i];
    s32 j;
    s32 end;

    if (e == NULL) {
        return;
    }
    j = p->first;
    end = j + p->count;
    for (; j < end; j++, e++) {
        if (e->state >= 3 && e->owner == i) {
            NearSnd_Stop(j, i);
        }
    }
}

// Player i got on the bike (flag) or left it; in the latter case stops the skid sounds
// Гравець i сів на мотоцикл (flag) або лишив його; у другому разі зупиняє звуки заносу
void EngineSnd_SetMounted(s32 i, s32 flag) {
    EngineSnd* e = &gEngineSnd[i];

    if (gEngineSnd != NULL) {
        if (flag) {
            e->restart = 7;
        } else {
            Sfx_Stop(e->hSkid1);
            Sfx_Stop(e->hSkid2);
            e->skidSfx1 = -1;
            e->skidSfx2 = -1;
            e->restart = 0;
        }
    }
}

extern s32 gHazardsActive;
extern Hazard118* P32 gHazardObjs; // moving hazards (3) / рухомі перешкоди (3)
extern u8 gPlayerGridPos[][0x46C];
void Grid_QueryRadius(u16* ids, s32* n, void* p, s32 mask, s32 a, s32 b);

// Updates the engine sounds of group g: collects nearby racers (Grid_QueryRadius, at most 10) and extras, computes the
// approximate distance from the listener and keeps the `first` nearest ones; stops the sounds of racers that dropped
// off the list, gives free channels to new ones (state 1), stops duplicates. If in a game mode with bit 0 (except 0x21)
// the slot is player 2's, and the racer with id gGameState->rival is closer than 0x32000 along the track, calls
// Sfx_StartAmbient(3)
// Оновлює звуки двигунів групи g: збирає гонщиків поблизу (Grid_QueryRadius, не більше 10) і статистів, рахує наближену
// відстань від слухача й лишає first найближчих; звуки гонщиків, що випали зі списку, зупиняє, новим віддає вільні
// канали (стан 1), дублікати зупиняє. Якщо в режимі гри з бітом 0 (крім 0x21) слот гравця 2, а гонщик із id
// gGameState->rival ближче ніж 0x32000 уздовж траси, викликає Sfx_StartAmbient(3)
void Sfx_UpdateEngines(s32 g) {
    s32 dist[13];
    u16 ids[16];
    s32 slot[6];
    s32 n = 10;
    s32 i;
    s32 j;
    s32 k;
    u16 id;
    s32 d;
    s32 dx;
    s32 dz;
    s32 t;
    u8 found;
    Racer* r;
    Racer* me;
    RacerList* list;

    Grid_QueryRadius(ids, &n, gPlayerGridPos[g], 0x800000, 9, gEngineSnd[g].racer->id);
    if (gHazardsActive != 0) {
        for (i = 0; i < 3; i++) {
            if (gHazardObjs[i].id != 0 && gHazardObjs[i].setIdx != 9) {
                ids[n++] = gHazardObjs[i].id;
            }
        }
    }
    for (i = 0; i < 13; i++) {
        dist[i] = 0x7FFFFFFF;
    }
    for (i = 0; i < gNearSnd[g].first; i++) {
        slot[i] = -1;
    }
    for (i = 0; i < n; i++) {
        id = ids[i];
        if (((id >> 5) == 5) & ((id & 0x1F) >= 29)) {
            r = (Racer*)&gHazardObjs[(id & 0x1F) - 29];
        } else {
            list = gRacerList;
            r = (Racer*)((u8*)list[id >> 5].first + list[id >> 5].stride * (id & 0x1F));
        }
        dx = r->x - gNearSnd[g].x;
        dz = r->z - gNearSnd[g].z;
        dx = ABS(dx);
        dz = ABS(dz);
        if (dx < dz) {
            t = dx;
            dx = dz;
            dz = t;
        }
        t = dz + (dz >> 1);
        d = dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6);
        dist[i] = d;
        if ((gGameState->raceMode & 1) && gGameState->raceMode != 0x21) {
            me = gRacers[g];
            if ((me->slot->classRank & 0xF) == 2 && r->id == gGameState->rival &&
                ABS(r->trackDist - me->trackDist) < 0x32000) {
                Sfx_StartAmbient(3);
            }
        }
        for (j = 0; j < gNearSnd[g].first; j++) {
            if (slot[j] < 0) {
                slot[j] = i;
                break;
            }
            if (d < dist[slot[j]]) {
                for (k = gNearSnd[g].first - 1; j < k; k--) {
                    slot[k] = slot[k - 1];
                }
                slot[j] = i;
                break;
            }
        }
    }
    for (i = 0; i < gNearSnd[g].first; i++) {
        id = gNearSndChs[g][i].owner;
        if (id == 0xE0) {
            continue;
        }
        found = 0;
        for (j = 0; j < gNearSnd[g].first; j++) {
            if (slot[j] >= 0 && id == ids[slot[j]]) {
                found = 1;
                break;
            }
        }
        if (!found) {
            NearSnd_Stop(i, g);
        }
    }
    for (i = 0; i < gNearSnd[g].first; i++) {
        if (slot[i] < 0) {
            continue;
        }
        found = 0;
        for (j = 0; j < n; j++) {
            if (ids[slot[i]] == gNearSndChs[g][j].owner) {
                found = 1;
                break;
            }
        }
        if (!found) {
            for (k = 0; k < gNearSnd[g].first; k++) {
                if (gNearSndChs[g][k].owner == 0xE0) {
                    gNearSndChs[g][k].owner = ids[slot[i]];
                    gNearSndChs[g][k].state = 1;
                    break;
                }
            }
        }
    }
    for (i = 0; i < gNearSnd[g].first; i++) {
        id = gNearSndChs[g][i].owner;
        if (id == 0xE0) {
            continue;
        }
        for (j = i + 1; j < gNearSnd[g].first; j++) {
            if (id == gNearSndChs[g][j].owner) {
                NearSnd_Stop(j, g);
            }
        }
    }
}

// Background sound track (announcement, siren, etc.)
// Фонова звукова доріжка (оголошення, сирена тощо)
typedef struct {
    /* 0x00 */ u32 handle;
    /* 0x04 */ s32 until; // frame until which it plays / кадр, до якого грає
    /* 0x08 */ s32 pending; // needs a restart / треба перезапустити
    /* 0x0C */ s32 kind; // 6 — from bank gSndSlots[6], -1 — from the regular one / 6 — з банку gSndSlots[6], -1 — зі звичайного
    /* 0x10 */ s32 locked; // kind 3 already started / вид 3 уже запущено
    /* 0x14 */ s32 lockUntil;
} BgSnd;

extern BgSnd gAmbientSnd;

// mute != 0: saves volumes gChanVol into gSavedChanVol, zeroes the first three, turns off reverb
// and stops the background sounds (pitch 0); mute == 0: restores volumes and pitch. gSndMuted — the state
// (1 — sound off), a repeated call with mute != 0 does nothing
// mute != 0: зберігає гучності gChanVol у gSavedChanVol, обнуляє перші три, вимикає реверберацію
// і зупиняє фонові звуки (висота 0); mute == 0: повертає гучності й висоту. gSndMuted — стан
// (1 — звук вимкнено), повторний виклик з mute != 0 нічого не робить
void Sfx_Pause(s32 mute) {
    extern s32 gSndMuted;
    extern s32 gSavedChanVol[7];
    extern s32 D_800CDAC0[];
    SfxParams p;

    p.pan = 0x40;
    p.vol = (gChanVol[3] * 127) >> 7;
    if (mute) {
        if (gSndMuted != 0) {
            return;
        }
        Snd_SetReverbDepth(0, 0);
#ifdef PC_PORT // outside a race gNearSnd == NULL: on PS1 the write goes to low RAM, on PC page 0 is protected / поза гонкою gNearSnd == NULL: на PS1 запис іде в низьку RAM, на ПК сторінка 0 закрита
        if (gNearSnd != NULL)
#endif
        {
            gNearSnd[0].reverbState = 0;
            if (gGameState->numPlayers == 2) {
                gNearSnd[1].reverbState = 0;
            }
        }
        gSavedChanVol[0] = gChanVol[0];
        gSavedChanVol[2] = gChanVol[2];
        gSavedChanVol[3] = gChanVol[3];
        gSavedChanVol[5] = gChanVol[5];
        if (D_800CDAC0[0] != 2 || !(gGameState->raceMode & 1)) {
            gSavedChanVol[1] = gChanVol[1];
        }
        gChanVol[0] = 0;
        gChanVol[1] = 0;
        gChanVol[2] = 0;
        p.pitch = 0;
        if (gCountdownSnd != 0) {
            Sfx_SetVolPitch(gCountdownSnd, &p);
        }
        if (gAmbientSnd.handle != 0) {
            Sfx_SetVolPitch(gAmbientSnd.handle, &p);
        }
        gSndMuted = 1;
    } else {
        gChanVol[0] = gSavedChanVol[0];
        gChanVol[1] = gSavedChanVol[1];
        gChanVol[2] = gSavedChanVol[2];
        gChanVol[3] = gSavedChanVol[3];
        gChanVol[5] = gSavedChanVol[5];
        p.pitch = 0x5CE;
        if (gCountdownSnd != 0) {
            Sfx_SetVolPitch(gCountdownSnd, &p);
        }
        if (gAmbientSnd.handle != 0) {
            p.pitch = 0x2E7;
            Sfx_SetVolPitch(gAmbientSnd.handle, &p);
        }
        gSndMuted = 0;
    }
}

s32 gHazardSfxId;

// Sound of hazard kind k, -1 — none
// Звук небезпеки виду k, -1 — немає
void HazardSfx_Select(s32 k) {
    switch (k) {
    case 1:
        gHazardSfxId = 0x15;
        return;
    case 2:
        gHazardSfxId = 0x16;
        return;
    case 4:
        gHazardSfxId = 0x17;
        return;
    case 5:
        gHazardSfxId = 0x18;
        return;
    }
    gHazardSfxId = -1;
}


// Plays the animation sound events of all pool instances whose time has come
// Програє звукові події анімацій усіх екземплярів пулу, час яких настав
void AnimSfx_PlayDue(InstPool* pool) {
    s32 i;
    ModelInst* m;
    Racer* r;
    Racer* o;
    u8 fl;
    s32 f;
    s32 t;

    if (pool->count == 0) {
        return;
    }
    for (i = 0; i < pool->capacity; i++) {
        m = &pool->items[i];
        if (!(m->flags & 2)) {
            continue;
        }
        while (m->ev != NULL) {
            if (m->ev->time > m->time) {
                break;
            }
            fl = *(u8*)&m->flags & 0x80;
            r = m->model;
            f = fl;
            if ((r->id >> 5) == 1 && r->u25C.animClass < 3) {
                o = r->rider;
                t = fl | (o->slot->weapon & 0xF) | ((o->slot->classRank & 3) << 4);
                if (o->id < gGameState->numPlayers) {
                    t |= 0x40;
                }
                f = t;
                r = o;
            }
            m->ev = AnimSfx_PlayEvent(r->x, r->z, m->ev, f);
        }
    }
}

extern s32 gCopStartFlags;
extern s32 gSndFrame;
extern s32 gPendingSnd;
extern s8 gSidecarEngineIds[]; // extra's engine sound by state (modulo 6) / звук двигуна статиста за станом (за модулем 6)

// Per-frame sound. For each player: the listener (NearSnd_SetListener) — the player or their racer, reverb
// (gNearSnd[i].unk18..unk20, smoothly to 0x4FFF or 0), engine sounds and extra sounds, deferred sounds
// unk30/unk38/unk40. Every fourth frame redistributes the engine channels (Sfx_UpdateEngines), then updates the engine
// sounds of the neighbors gNearSndChs: state 1 — engine (pitch from RPM), 6 — extra, 2 — one-shot sound, 3..5 —
// collision sounds. At the end — background track gAmbientSnd and deferred sound gPendingSnd
// Звук за кадр. Для кожного гравця: слухач (NearSnd_SetListener) — гравець або його гонщик, реверберація
// (gNearSnd[i].unk18..unk20, плавно до 0x4FFF або 0), звуки двигуна й додаткові звуки, відкладені звуки
// unk30/unk38/unk40. Кожен четвертий кадр перерозподіляє канали двигунів (Sfx_UpdateEngines), далі оновлює звуки
// двигунів сусідів gNearSndChs: стан 1 — двигун (висота від обертів), 6 — статист, 2 — разовий звук, 3..5 — звуки
// зіткнень. Наприкінці — фонова доріжка gAmbientSnd і відкладений звук gPendingSnd
void Sfx_Frame(void) {
    s32 rev = 0;
    s32 i;
    s32 g;
    s32 addr;
    s32 tmp;
    s32 phase;
    s32 k;
    s32 want;
    s32 lim;
    s32 d;
    s32 pitch;
    s32 id;
    s32 bike;
    s32 spd;
    s16* v;
    Racer* r;
    NearSndCh* e;

    if (gEngineSnd != NULL) {
        if (gNearSnd == NULL) {
            goto bg;
        }
        for (i = 0; i < gGameState->numPlayers; i++) {
            // Addresses are added up as integers, tmp serves two purposes: seen from the original registers
            // Адреси складено як цілі числа, tmp має дві ролі: це видно з регістрів оригіналу
            addr = i * (sizeof(EngineSnd) / 4);
            addr <<= 2;
            addr += (s32)gEngineSnd;
            r = ((EngineSnd*)(u32)addr)->racer;
            tmp = 2;
            if (gPlayers[i].viewFlags == tmp && (gGameState->raceMode & 1)) {
                gChanVol[1] = 0;
            }
            if (gPlayers[i].specialView != 0 || r->model->u25C.animClass >= 3) {
                NearSnd_SetListener(i, ((Racer*)&gPlayers[i])->x, ((Racer*)&gPlayers[i])->z, (((Racer*)&gPlayers[i])->rot[3][0] * (((Racer*)&gPlayers[i])->speed >> 4)) >> 8,
                              (((Racer*)&gPlayers[i])->rot[3][2] * (((Racer*)&gPlayers[i])->speed >> 4)) >> 8, (s16)gCams[0]->yaw);
            } else {
                NearSnd_SetListener(i, r->x, r->z, r->vel[0], r->vel[2], (s16)gCams[0]->yaw);
            }
            want = ((r->model->u25C.animClass < 3 ? r->shade : r->model->shade) == 1) << 1;
            if (want != gNearSnd[i].reverbState && gSndMuted == 0) {
                gNearSnd[i].reverbState = 1;
                lim = 0;
                if (want) {
                    lim = 0x4FFF;
                }
                rev = 1;
                if (gNearSnd[i].reverbPos < 0) {
                    d = 0x800;
                } else {
                    d = ABS(gNearSnd[i].reverbPos - (r->route.pos >> 16)) << 11;
                }
                if (!want) {
                    d = -d;
                }
                tmp = i * sizeof(NearSndGrp) + (s32)gNearSnd;
                ((NearSndGrp*)(u32)tmp)->reverb += d;
                ((NearSndGrp*)(u32)tmp)->reverbPos = r->route.pos >> 16;
                if ((u32)((NearSndGrp*)(u32)tmp)->reverb >= 0x5000) {
                    ((NearSndGrp*)(u32)tmp)->reverbState = want;
                    ((NearSndGrp*)(u32)tmp)->reverb = lim;
                    ((NearSndGrp*)(u32)tmp)->reverbPos = -1;
                }
            }
            EngineSnd_Update(i);
            SkidSnd_Update(i);
            for (k = 0; k < 2; k++) {
                if (gNearSnd[i].deferRacer[k] != 0 && --gNearSnd[i].deferDelay[k] <= 0) {
                    gNearSnd[i].deferDelay[k] = 0;
                    Sfx_PlayWorld(((Racer*)(u32)gNearSnd[i].deferRacer[k])->x, ((Racer*)(u32)gNearSnd[i].deferRacer[k])->z,
                                  gNearSnd[i].deferSfx[k], 0);
                    gNearSnd[i].deferRacer[k] = 0;
                    gNearSnd[i].deferSfx[k] = 0;
                }
            }
        }
        if (rev) {
            if (gGameState->numPlayers == 1) {
                Snd_SetReverbDepth(gNearSnd[0].reverb, gNearSnd[0].reverb);
            } else {
                Snd_SetReverbDepth(gNearSnd[0].reverb, gNearSnd[1].reverb);
            }
        }
    }
    if (gNearSnd == NULL) {
        goto bg;
    }
    if ((gSndFrame++ & 3) == 0) {
        phase = (gSndFrame & 4) >> 2;
        if (phase != 0) {
            if (gGameState->numPlayers == 2) {
                Sfx_UpdateEngines(phase);
            }
        } else {
            Sfx_UpdateEngines(0);
        }
    }
    for (g = 0; g < gGameState->numPlayers; g++) {
        for (i = 0; i < gNearSnd[g].first + gNearSnd[g].count; i++) {
            e = &gNearSndChs[g][i];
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
                Racer* q = r;
                if ((r->id >> 5) == 0) {
                    pitch = (r->u25C.rpm >> 16) + (r->u25C.rpm >> 17);
                } else {
                    pitch = r->speed >> 10;
                }
                pitch += 0x180;
                if (pitch < 0x2C0) {
                    pitch = 0x2C0;
                }
                if (e->playing == 0) {
                    if ((r->id >> 5) == 0) {
                        if (r->state < 9) {
                            id = (q->slot->classRank >> 4) & 1;
                        } else if (r->state < 0x12) {
                            id = ((q->slot->classRank >> 4) & 1) + 2;
                        } else {
                            id = 4;
                        }
                    } else {
                        id = gSidecarEngineIds[r->state % 6];
                    }
                    e->pitch = pitch;
                    NearSnd_Start(i, g, gCommonSndBank, id);
                    e->state = 1;
                } else {
                    e->pitch = pitch;
                }
                if ((r->state >= 0x12 && r->model->u25C.animClass < 3) ||
                    ((gGameState->raceMode & 1) && (r->id >> 5) == 3 && r->state == 0)) {
                    NearSnd_StartRacerB(e->owner, g);
                }
            }
            if (e->state == 6 && e->playing == 0 && gHazardSfxId >= 0) {
                e->pitch = SndBank_GetPitch(gCommonSndBank, gHazardSfxId, 0);
                NearSnd_Start(i, g, gCommonSndBank, gHazardSfxId);
            }
            if (e->state == 2 && gGameState->time > e->time) {
                if (bike) {
                    r->modelBits &= 0xF3;
                } else {
                    r->model->modelBits &= 0xF3;
                }
                NearSnd_Stop(i, g);
            }
            if ((u32)(e->state - 3) < 3 && r->state >= 0x12 && r->model->u25C.animClass >= 3) {
                NearSnd_Stop(i, g);
            }
            if (e->owner != 0xE0 && e->playing) {
                NearSnd_Update(i, g);
            }
        }
    }
bg:
    if (gAmbientSnd.handle != 0 && gGameState->frame > gAmbientSnd.until) {
        Sfx_Stop(gAmbientSnd.handle);
        gAmbientSnd.handle = 0;
        if (gAmbientSnd.kind >= 0) {
            gAmbientSnd.pending = 1;
            gSndSlots[gAmbientSnd.kind].state = 4;
        }
    }
    if (gAmbientSnd.pending == 0 && gCopStartFlags == 8) {
        gAmbientSnd.pending = 1;
    }
    if (gAmbientSnd.locked != 0 && gGameState->frame > gAmbientSnd.lockUntil) {
        gAmbientSnd.locked = 0;
        gAmbientSnd.lockUntil = 0;
    }
    if (gPendingSnd != 0 && gSndSlots[0].state == 2) {
        Sfx_PlayWorld(0, 0, 0, gSndSlots[0].bank);
        gPendingSnd = 0;
    }
}

extern s32 gEngineSndTurn;
void RaceSfx_SetVolPitch(u32 h, SfxParams* p);
// Per-frame engine sound update of player gEngineSndTurn (in two-player mode the players alternate): RPM unk30 and mix
// unk60 approach their targets, then the pitch and volume of the four voices
// Покадрове оновлення звуку двигуна гравця gEngineSndTurn (у грі вдвох гравці по черзі): оберти unk30 і суміш unk60
// наближаються до цілей, далі висота й гучність чотирьох голосів
void EngineSnd_VSyncUpdate(void) {
    EngineSnd* e;
    SfxParams p;
    s32 k;
    s32 r;
    s32 mix;
    s32 turbo;
    s32 target;
    s32 step;
    s32 mask;
    s32 vol;
    s32 rpm;
    s32 next;

    if (gLoadedOverlays & 4) {
        if (gGameState->numPlayers == 2 || gEngineSndTurn == 0) {
            e = &gEngineSnd[gEngineSndTurn];
            step = e->pitchStep;
            r = e->pitch + step;
            e->pitch = r;
            target = e->pitchTarget;
            rpm = (r - target) * step >= 0 ? target : r;
            e->pitch = rpm;
            target = e->mixTarget;
            step = e->mixStep;
            mix = e->mix += step;
            // The original compares the revs r here, not mix
            // Оригінал порівнює тут оберти r, а не mix
            next = (r - target) * step >= 0 ? target : mix;
            e->mix = next;
            if (e->started) {
                turbo = e->racer->rideFlags >> 9;
                turbo &= 1;
                p.pan = e->pan;
                // vol is overwritten below, but the original has the check
                // Нижче vol перезаписано, але перевірка в оригіналі є
                if (mix == 0) {
                    vol = 0;
                }
                // With turbo the pitch is a quarter higher
                // З турбо висота на чверть більша
                mask = -turbo;
                k = e->pitch;
                p.pitch = k + (mask & (k >> 2));
                k = p.pitch;
                p.pitch = (k * e->doppler) >> 16;
                vol = e->vol;
                if (turbo) {
                    p.vol = vol;
                } else {
                    p.vol = (vol * mix) >> 7;
                }
                RaceSfx_SetVolPitch(e->hLow, &p);
                if (e->hEngine != 0) {
                    if (turbo) {
                        p.vol = vol;
                        p.pitch = (p.pitch >> 1) + (p.pitch >> 2);
                    } else {
                        p.vol = (vol * (0x7F - mix)) >> 7;
                    }
                    RaceSfx_SetVolPitch(e->hEngine, &p);
                } else {
                    p.pitch = (e->doppler * ((s32 (*)(s32, s32, s32))SndBank_GetPitch)(e->bank, 4, 0)) >> 16;
                    p.vol = vol;
                    RaceSfx_SetVolPitch(e->hIdle, &p);
                }
                k = e->pitch >> 4;
                p.vol = (vol * (k < 0x80 ? k : 0x7F)) >> 7;
                p.pitch = (p.pitch * e->tune[3]) >> 16;
                p.pitch = (p.pitch * e->doppler) >> 16;
                RaceSfx_SetVolPitch(e->hLoopA, &p);
                p.vol = 0;
                p.pitch = (e->pitch >> e->tune[4]) + e->pitchBase;
                p.pitch = (p.pitch * e->doppler) >> 16;
                RaceSfx_SetVolPitch(e->hLoopB, &p);
            }
        }
        gEngineSndTurn ^= 1;
    }
    Snd_FlushKeys();
}

// Updates the volume (pan p->pan) and pitch of the channel by handle h if the channel is still playing this sound.
// The same pan formula as in Sfx_Play: after clamping, pan also holds the shifted product (k >> 6)
// Оновлює гучність (панорама p->pan) і висоту каналу за дескриптором h, якщо канал ще грає цей звук.
// Та сама формула панорами, що й у Sfx_Play: після обмеження pan тримає ще й зсунутий добуток (k >> 6)
void RaceSfx_SetVolPitch(u32 h, SfxParams* p) {
    SpuVoiceAttr a;
    SndChan* c;
    s32 pan;
    s32 raw;
    s32 v;
    s32 k;
    s32 t;
    s32 l;
    s32 r;

    c = &gSnd.chans[SND_CHAN(h)];
    if (SND_SERIAL(c->handle) != SND_SERIAL(h)) {
        return;
    }
    if (gSnd.mono == 0) {
        SND_PAN_LR(p->pan, p->vol * c->sample->vol, v, l, r, raw, pan, k, t);
    } else {
        r = l = p->vol * c->sample->vol;
    }
    a.voice = 1 << c->voice;
    a.mask = 0x13;
    a.volume.left = l;
    a.volume.right = r;
    a.pitch = p->pitch;
    SpuNSetVoiceAttr(c->voice, &a);
}

s32 gCommonSndBank;
s32 gAmbientBank;
s32 gSndBankBuf;
s32 gRaceSndBank;
s32 gSongSndBank;
s32 gSndFrame;
s32 gSndLoops;
s32 gAnimNoiz;
s32 gBikeSndIds;
s32 gEngineSndTurn;
s32 gSndMuted;
extern s32 gChanVolScale[7];
extern s32 gChanVol[7];
extern s32 gSavedChanVol[7];

// Zeroes the state of race sound and sets the category volumes to 7/16
// Обнуляє стан звуку гонки й ставить гучності категорій на 7/16
void RaceSnd_ResetState(void) {
    s32 i;

    gSndBank = -1;
    gCommonSndBank = -1;
    gAmbientBank = -1;
    gNearSnd = NULL;
    gEngineSnd = NULL;
    gNearSndChs[0] = NULL;
    gNearSndChs[1] = NULL;
    gSndDisabled = 0;
    gSndBankBuf = 0;
    gRaceSndBank = 0;
    gSongSndBank = 0;
    gSndFrame = 0;
    gSndLoops = 0;
    gAnimNoiz = 0;
    gBikeSndIds = 0;
    gEngineSndTurn = 0;
    gSndMuted = 0;
    gSndBankUploaded = 1;
    for (i = 0; i < 7; i++) {
        gSavedChanVol[i] = gChanVol[i] = (gChanVolScale[i] * 7) >> 4;
    }
}

// Approximate length of vector (x, z): max - max/32 - max/128 + 1.5·min·(1/4 + 1/64)
// Наближена довжина вектора (x, z): max - max/32 - max/128 + 1.5·min·(1/4 + 1/64)
static inline s32 DistXZ(s32 x, s32 z) {
    s32 a = ABS(x);
    s32 b = ABS(z);
    s32 t;

    if (a < b) {
        t = a;
        a = b;
        b = t;
    }
    t = b + (b >> 1);
    return a - (a >> 5) - (a >> 7) + (t >> 2) + (t >> 6);
}

// cos(a - b), 16.16
static inline s32 Trig_CosDiff(s32 a, s32 b) {
    s16* t = (s16*)gSinCosTbl;

    return t[(((a - b) & 0xFFF) << 1) | 1] << 4;
}

// a / b for a > 0 and b of any sign
// a / b для a > 0 і b будь-якого знака
static inline s32 Fix_DivSigned(s32 a, s32 b) {
    if (b > 0) {
        return Fix_Div(a, b);
    }
    b = -b;
    return -Fix_Div(a, b);
}

// Volume, pan and pitch (Doppler effect) of a sound from point (x, z) for listener i; (x2, z2) — the same point in the
// previous frame, compared against the listener's previous position. pitch may be NULL
// Гучність, панорама й висота (ефект Доплера) звуку з точки (x, z) для слухача i; (x2, z2) — та сама точка в
// попередньому кадрі, порівнюється з попередньою позицією слухача. pitch може бути NULL
void Snd_Calc3D(s32 i, s32 x, s32 z, s32 x2, s32 z2, s32* vol, s32* pan, s32* pitch, s32 shift) {
    NearSndGrp* l = &gNearSnd[i];
    s32 ang = 0;
    s32 d;
    s32 d2;
    s32 a2;
    s32 v;

    if (gNearSnd == NULL) {
        *vol = 0x7F;
        *pan = 0x40;
        return;
    }
    *pan = l->pan;
    x = x - l->x;
    z = z - l->z;
    d = DistXZ(x, z);
    d >>= shift;
    if (d > 0x400000) {
        *vol = 0;
        if (pitch != NULL) {
            *pitch = 0x10000;
        }
        return;
    }
    if (d <= 0xFFFF) {
        *vol = 0x7F;
    } else {
        v = 0x7F - (d >> 15);
        v = Clamp0(v, 0x7F);
        *vol = v;
        ang = Fix_Atan2(x, -z);
        if (gGameState->numPlayers == 1) {
            *pan = ((((l->angle - ang) & 0xFFF) >> 4) + 0x40) & 0xFF;
        }
    }
    if (pitch != NULL) {
        x = x2 - l->velX;
        z = z2 - l->velZ;
        d2 = DistXZ(x, z);
        a2 = Fix_Atan2(x, -z);
        d2 = (d2 >> 8) * (Trig_CosDiff(a2, ang) >> 8);
        d2 += 0x2000000;
        *pitch = Fix_DivSigned(0x2000000, d2);
    }
}

s32 Sfx_PickVoiceSlot(s32 kind);

// Loads sound bank src of kind kind into a free slot of gSndSlots; if the slot is still playing (state 3),
// for kinds 6 and 0x16 first stops the players' sounds. 1 — started, 2 — no slot
// Завантажує банк звуків src виду kind у вільний слот gSndSlots; якщо слот ще грає (стан 3),
// для видів 6 і 0x16 спершу зупиняє звуки гравців. 1 — почато, 2 — немає слота
s32 SfxBank_Load(s32* src, s32 kind, u32 flags) {
    s32 slot;
    SndSlot* e;
    SndSlot* t;
    u32 i;
    s32 j;
    s32 end;
    NearSndCh* o;

    slot = Sfx_PickVoiceSlot(kind);
    if (slot < 0) {
        return 2;
    }
    if (gSndSlots[slot].state == 3) {
        if ((u8)kind == 6 || (u8)kind == 0x16) {
        for (i = 0; i < gGameState->numPlayers; i++) {
            o = &gNearSndChs[i][gNearSnd[i].first];
            for (j = gNearSnd[i].first, end = j + gNearSnd[i].count; j < end; j++, o++) {
                if (o->owner < gGameState->numPlayers && o->state == 2) {
                    NearSnd_Stop(j, i);
                }
            }
        }
        } else {
            return 2;
        }
    }
    t = gSndSlots;
    e = &t[slot];
    e->state = 1;
    if (e->bank >= 0) {
        Snd_ReleaseSample(e->bank);
    }
    Mem_Copy32(e->buf, src + 2, 0x38);
    e->bank = Snd_LoadBank(e->buf, (s32)(src + 16), e->bank, SndBank_OnUploaded, 0x80000000 | (slot << 16) | flags, 1);
    e->kind = kind;
    e->kinds[0] = src[0];
    e->kinds[1] = src[1];
    e->snds[0] = 0;
    e->snds[1] = 1;
    return 1;
}

extern u32 gSndSlotPrio[];

extern u32 gSndSlotPrio[];

// Picks one of the 9 sound slots (gSndSlotPrio/gSndSlots), starting from a random one: writes a priority (1 if player 1
// is in a place < 6, otherwise 2) into free slots (low nibble < 2); returns the first slot whose entry equals kind and
// whose bank has a different group (high nibble of kind), is not the current one (unk8 >= 3) or is empty (unk8 == 0);
// -1 — no such slot
// Вибирає один із 9 слотів звуку (gSndSlotPrio/gSndSlots), починаючи з випадкового: у вільні слоти (молодша тетрада
// < 2) записує пріоритет (1, якщо гравець 1 на місці < 6, інакше 2); повертає перший слот, запис якого дорівнює kind, а
// банк має іншу групу (старша тетрада kind), не є поточним (unk8 >= 3) або порожній (unk8 == 0); -1 — такого слота
// немає
s32 Sfx_PickVoiceSlot(s32 kind) {
    s32 pri = 2;
    s32 i;
    s32 n;
    u32* p;
    SndSlot* e;
    u32 hi;
    u32 key;

    if (gEngineSnd != NULL && gEngineSnd->racer != NULL && (u32)Race_GetPlace(gEngineSnd->racer, 0) < 6) {
        pri = 1;
    }
    i = ((GetRCnt(0xF2000002) & 0xFF) * 9) >> 8;
    key = (u8)kind;
    for (n = 0; n < 9; n++) {
        p = &gSndSlotPrio[i];
        if ((*p & 0xF) < 2) {
            *p = (*p & 3) | (pri << 4);
        }
        if (*p == key) {
            hi = key >> 4;
            e = &gSndSlots[i];
            if (hi != (u8)e->kind >> 4) {
                return i;
            }
            if ((e->state >= 3 && e->bank != gSndBank) || e->state == 0) {
                return i;
            }
        }
        if (++i >= 9) {
            i = 0;
        }
    }
    return -1;
}

s32 gTauntSide;
extern s32 gPendingSnd;
extern s32 gNumRacers;
extern Strm gSpeechStrm;
extern BgSnd gAmbientSnd;

// Sound at race start: bank kinds for the nine slots of gSndSlots (depending on the game mode and the player count),
// header buffers for slots without bit 8, start of background stream gSpeechStrm from a random position, reset of the
// background sound; slots 5 (player sounds) and 8 are filled in advance as ready
// Звук на початку гонки: види банків для дев'яти слотів gSndSlots (залежно від режиму гри й кількості гравців), буфери
// заголовків для слотів без біта 8, запуск фонового потоку gSpeechStrm з випадкової позиції, скидання фонового звуку;
// слоти 5 (звуки гравців) і 8 заздалегідь заповнює як готові
void RaceSnd_Init(void) {
    s32 i;

    gSndSlotPrio[0] = 6;
    gSndSlotPrio[1] = 0;
    gSndSlotPrio[2] = 1;
    gSndSlotPrio[3] = 4;
    gSndSlotPrio[4] = 3;
    gSndSlotPrio[5] = 0xB;
    gSndSlotPrio[6] = 4;
    gSndSlotPrio[7] = 0xFF;
    gSndSlotPrio[8] = 0xF;
    if (gGameState->numPlayers == 2) {
        gSndSlotPrio[7] = 0x16;
        gSndSlotPrio[8] = 7;
    }
    if (gGameState->raceMode == 0x21) {
        gSndSlotPrio[1] = 7;
        gSndSlotPrio[2] = 7;
        gSndSlotPrio[3] = 7;
        gSndSlotPrio[6] = 7;
    }
    if ((gGameState->raceMode & 1) && gGameState->raceMode != 0x21) {
        gSndSlotPrio[6] = 0x17;
        if (gGameState->numPlayers == 1) {
            gSndSlotPrio[0] = 7;
        }
        if (gNumRacers >= 3 && gRacerTbl[2].state < 9) {
            gSndSlotPrio[2] = 0xFF;
        } else {
            gSndSlotPrio[1] = 0xFF;
        }
        if (gGameState->numPlayers == 1) {
            gSndSlotPrio[3] = 0xFF;
        }
    }
    for (i = 0; i < 9; i++) {
        if (!(gSndSlotPrio[i] & 8)) {
            gSndSlots[i].buf = Mem_Alloc(0x38, 0);
        }
        gSndSlots[i].kinds[0] = 0xFF;
        gSndSlots[i].kinds[1] = 0xFF;
    }
    if (gSpeechStrm.fd < 0) {
        return;
    }
    if (gGameState->raceMode == 0x21) {
        gSpeechStrm.pos = 0x23C000;
    } else {
        gSpeechStrm.pos = (((GetRCnt(0xF2000002) & 0xFF) * 133) >> 8) << 14;
    }
    Strm_QueueBlocks(&gSpeechStrm, 7, 0, 0);
    if ((gGameState->raceMode & 1) && gGameState->raceMode != 0x21) {
        if (gSndSlotPrio[2] == 0xFF) {
            gSpeechStrm.pos = 0x234000;
        } else {
            gSpeechStrm.pos = 0x238000;
        }
        Strm_QueueBlocks(&gSpeechStrm, 1, 0, 0);
    }
    gAmbientSnd.handle = 0;
    gAmbientSnd.until = 0;
    gAmbientSnd.pending = 1;
    gAmbientSnd.locked = 0;
    gAmbientSnd.lockUntil = 0;
    gPendingSnd = 0;
    gSndSlots[5].bank = gSndBank;
    gSndSlots[5].kind = 0xB;
    gSndSlots[5].state = 2;
    gSndSlots[5].kinds[0] = 0xB;
    gSndSlots[5].kinds[1] = 0xB;
    gSndSlots[5].snds[0] = 0x58;
    gSndSlots[5].snds[1] = 0x59;
    gSndSlots[5].buf = NULL;
    if (gSndSlotPrio[8] == 0xF) {
        gSndSlots[8].bank = gSndBank;
        gSndSlots[8].kind = 7;
        gSndSlots[8].state = 2;
        gSndSlots[8].kinds[0] = gSndSlotPrio[8];
        gSndSlots[8].kinds[1] = 0xFF;
        gSndSlots[8].snds[0] = 0x6C;
        gSndSlots[8].snds[1] = 0x6C;
        gSndSlots[8].buf = NULL;
    }
    gTauntSide = 0;
}

extern s32 gTauntSide;
extern u8 gAttitudeSlots[];
s32 Grid_FindNearest(void* p, s32 k);
s32 Racer_CanInteractRival(Racer* r, Racer* o, s32 d);
void Rival_PickAttack(ObjSlotInfo* p);
void HitHist_Push(s16* q, s32 a, Racer* e);
s32 Plane_SignedDist(u8* a, u8* b, u8* c);

// v with the sign of s
// v зі знаком s
static inline s32 SignOf(s32 s, s32 v) {
    return s >= 0 ? v : -v;
}

// Voice line of racer id (bank gSndSlots) for each nearby player (force - without distance checks): chooses the line
// kind (cand: player - 6 or 7, opponent - by profile slot->unk1), searches for a bank with that kind starting from a
// random one, and plays it as a state-2 sound in a free entry of gNearSndChs (or as a one-shot via Sfx_PlayWorld). For
// an opponent also wakes a witness (HitHist_Push) and marks on the bike from which side the line sounded (bits 4 and 8
// in modelBits)
// Голосова репліка гонщика id (банк gSndSlots) для кожного гравця поблизу (force - без перевірок відстані): вибирає
// вид репліки (cand: гравець - 6 або 7, суперник - за профілем slot->unk1), шукає банк із таким видом, починаючи з
// випадкового, і грає її як звук стану 2 у вільному записі gNearSndChs (або разово через Sfx_PlayWorld). Для суперника
// ще й будить свідка (HitHist_Push) і ставить мотоциклу ознаку, з якого боку прозвучала репліка (біти 4 і 8 у
// modelBits)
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
    NearSndCh* e;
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
    s16 fl;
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
        if (gNearSndChs[i] == NULL) {
            return;
        }
        o = gRacers[i];
        if (force == 0) {
            if (ABS(o->trackDist - r->trackDist) > 0xF000) {
                continue;
            }
            if (r->id >= gGameState->numPlayers && gNearSnd[i].unk2C != 0 && r->listNext != 0) {
                continue;
            }
        }
        first = gNearSnd[i].first;
        e = &gNearSndChs[i][first];
        end = first + gNearSnd[i].count;
        for (j = first; j < end; j++, e++) {
            if (e->owner == id && e->state < 3) {
                if (force == 0 && r->id >= gGameState->numPlayers && r->listNext != 0) {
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
            } else if (r->id < gGameState->numPlayers) {
                if ((r->slot->classRank & 0xF) == 2 && gGameState->raceMode != 0x21) {
                    cand[0] = 7;
                } else {
                    cand[0] = (id << 4) | 6;
                }
                cand[1] = 0xFF;
                one = 1;
            } else {
                p = r->slot;
                fl = p->classRank;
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
                        cand[0] = p->classRank;
                    }
                    cand[1] = (r->slot->classRank & 3) + 4;
                    cand[2] = (r->slot->classRank & 3) + 0x44;
                } else {
                    cand[0] = (fl & 3) + 4;
                    cand[1] = (r->slot->classRank & 3) + 0x44;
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
                for (n = 0; n < 9 && !found; n++) {
                    if (gSndSlots[k].kinds[half] == kind) {
                        found = 1;
                    } else {
                        half ^= 1;
                        if (gSndSlots[k].kinds[half] == kind) {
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
            if (!found) {
                return;
            }
            if (kind == 6 || ((r->slot->classRank & 0xF) == 2 && r->id < gGameState->numPlayers)) {
                half = gTauntSide == 0;
                gTauntSide = half;
            }
            if (r->listNext != 0 && ((u32)(kind - 0x44) < 2 || (kind == 7 && r->id >= gGameState->numPlayers))) {
                t = gGameState->time >> 8;
                if (ABS((u16)t - r->voiceTime) < 0x15) {
                    return;
                }
                r->voiceTime = t;
            }
            bank = gSndSlots[k].bank;
            snd = gSndSlots[k].snds[half];
        }
        j = first;
        e = &gNearSndChs[i][gNearSnd[i].first];
        found = 0;
        for (; j < end; j++, e++) {
            if (e->playing == 0) {
                found = 1;
                break;
            }
        }
        if (!found) {
            if (force == 0 && r->id >= gGameState->numPlayers) {
                continue;
            }
            two = 1;
        }
        if (force == 0) {
            if (r->id < gGameState->numPlayers || r->listNext == 0) {
                q = r->listNext != 0 ? r : r->partner;
                oid = Grid_FindNearest(&q->id, 1);
                if (oid != 0xE0) {
                    o = &gRacerTbl[oid];
                    d = (o->trackDist - q->trackDist) << 4;
                    if (ABS(d) <= 0x13FFFF && (o->input & 0x8000000)) {
                        o->slot->attitude[gAttitudeSlots[q->id]] = 0xF;
                        last = o->numHits - 1;
                        if ((u32)(o->hits[last].type - 4) < 13 && Racer_CanInteractRival((u8*)o, (u8*)q, d)) {
                            Rival_PickAttack((u8*)o->slot);
                            msg[0] = 0x10;
                            msg[1] = r->id;
                            HitHist_Push(msg, 2, o);
                        }
                    }
                }
            }
            if (r->listNext != 0) {
                if (o->route.key == r->route.key && ((o->route.key >> 16) == 0 || o->at.seg == r->at.seg)) {
                    d = o->at.side - r->at.side;
                    d = SignOf(r->route.dir, d);
                } else {
                    d = Plane_SignedDist((u8*)&o->x, (u8*)r->rot, (u8*)&r->x);
                }
                if (d >= 0) {
                    r->model->modelBits |= 4;
                } else {
                    r->model->modelBits |= 8;
                }
            }
        }
        if ((kind & 0xFE) == 4 || (kind & 0xFE) == 0x44) {
            gSndSlots[k].kinds[half] = (kind & 1) + 0x44;
        } else if (!done && !(kind & 8) && !one) {
            gSndSlots[k].kinds[half] = -1;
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
            e->time = gGameState->time + 500;
            if (r->id >= gGameState->numPlayers && force == 0) {
                gNearSnd[i].unk2C = 1;
            }
            gSndSlots[k].state = 3;
            e->src = k;
        } else {
            Sfx_PlayWorld(r->x, r->z, snd, bank);
            gSndSlots[k].state = 4;
        }
        done = 1;
        lastBank = bank;
        lastSnd = snd;
    }
}


// Starts the background sound of kind kind: 4 — from a separate bank if it is ready; 3 — once
// Запускає фоновий звук виду kind: 4 — з окремого банку, якщо він готовий; 3 — один раз
void Sfx_StartAmbient(s32 kind) {
    s32 id;
    s32 bank;
    SfxParams p;

    if (kind == 4) {
        if (gSndSlotPrio[6] != 0x17 || gSndSlots[6].state != 2) {
            return;
        }
        id = 0;
        bank = gSndSlots[6].bank;
        gAmbientSnd.kind = 6;
        gSndSlots[6].state = 3;
        gSndSlotPrio[6] = kind;
    } else {
        id = kind;
        bank = gAmbientBank;
        gAmbientSnd.kind = -1;
    }
    if (kind == 3 && gAmbientSnd.locked != 0) {
        return;
    }
    if (gAmbientSnd.pending) {
        if (gAmbientSnd.handle) {
            Sfx_Stop(gAmbientSnd.handle);
        }
        p.pan = 0x40;
        p.pitch = -1;
        p.vol = (gChanVol[3] * 127) >> 7;
        gAmbientSnd.handle = Sfx_Play(bank, id, 1, 1, &p);
        gAmbientSnd.until = gGameState->frame + 1500;
        gAmbientSnd.pending = 0;
    }
    if (kind == 3) {
        gAmbientSnd.locked = 1;
        gAmbientSnd.lockUntil = gGameState->frame + 9000;
        gAmbientSnd.pending = 1;
    }
}

s32 gPendingSnd;
extern u32 gSndSlotPrio[];
extern Strm gSpeechStrm;

// a and b (the numbers of two racers passed by ovl_g) are not read by the function
// a і b (номери двох гонщиків, яких передає ovl_g) функція не читає
void Speech_PlayEliminated(s32 a, s32 b) {
    if (gGameState->numPlayers < 2 && !(gGameState->raceMode & 1)) {
        gSndSlotPrio[0] = 7;
        gSpeechStrm.pos = 0x230000;
        Strm_QueueBlocks(&gSpeechStrm, 1, 1, 0);
        gPendingSnd = 1;
        gSndSlots[0].state = 4;
    }
}

// If d is not 0, plays the hit sound of model c at point (a, b): 0x68 for model set 430, otherwise 0x67
// Якщо d не 0, грає звук удару моделі c у точці (a, b): 0x68 для набору моделей 430, інакше 0x67
void HitSfx_PlayModel(s32 a, s32 b, HitModel* c, s32 d) {
    if (d) {
        Sfx_PlayWorld(a, b, *c->unk60 - 400 == 30 ? 0x68 : 0x67, gSndBank);
    }
}
