#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "trackobj.h"

u8 gSndDisabled;
s32 D_8005B3E0;
s32 gSndBank;
Unk48b* P32 D_8005B40C;
s32 D_8005B438;
s32 D_8005B3E8;
Unk84* P32 D_8005B42C;

void Snd_SysInit(void) {
    s32 r;

    func_80019D9C();
    Snd_SpuInit();
    r = Snd_Init(1, 0x01002001, 4, 12, 5, 0x18, 0);
    Spu_InitTransfer();
    if (r == 0) {
        gSndDisabled = 1;
    }
}

void Snd_SysQuit(void) {
    Spu_QuitTransfer();
    Snd_Shutdown();
}

void func_80016464(u32 x) {
    if (x != 0) {
        u32 i = (x >> 16) & 0x7F;
        D_800D6AA0[i].unk8 = 2;
        Blk_ReleaseNoCS(x & 0xFF);
    } else {
        D_8005B3E0 = 1;
    }
}

void func_800164B4(void) {
    SfxParams arg;

    if (gGameState->numPlayers == 2) {
        arg.pan = 0x40;
        arg.vol = (gAudioVol.sfx * 127) >> 7;
        arg.pitch = -1;
        D_8005B438 = Sfx_Play(gSndBank, 0x6E, 0, 1, &arg);
    }
}

void func_80016528(void) {
    Sfx_Stop(D_8005B438);
    D_8005B438 = 0;
}

extern s32 D_800525F4[][5];
extern s32 D_800D6BD8[10];
s32 Fix_Mul64(s32 a, s32 b);

// For each player fills a D_8005B42C entry: the racer, bike parameters and inverses
// of its characteristics
// Для кожного гравця заповнює запис D_8005B42C: гонщик, параметри мотоцикла й обернені величини
// його характеристик
void EngineSnd_InitPlayers(void) {
    u32 i;
    s32 k;
    Unk84* e;
    Racer* r;
    Unk1C0* m;
    s32 v;

    for (i = 0; i < gGameState->numPlayers; i++) {
        e = &D_8005B42C[i];
        r = gRacers[i];
        e->racer = r;
        m = r->unk22C;
        e->unk2C = D_800525F4[gGameState->unk48[i] / 9];
        for (k = 0; k < 10; k++) {
            v = Fix_Mul64(m->unkBC, m->unk14[k]);
            if (v != 0) {
                D_800D6BD8[k] = Fix_Mul64(m->unk14[0], RECIP(v));
            }
        }
        e->unk3C = Fix_Mul64(e->unk2C[0] << 4, RECIP(m->unkB4));
        e->unk44 = RECIP(m->unkCC >> 1);
        e->unk48 = RECIP(m->unkCC >> 2);
        e->unk50 = RECIP((m->unk190 >> 2) + (m->unk190 >> 1));
    }
}

void func_80016768(s32 i, s32 a, s32 b, s32 c, s32 d, s32 e) {
    Unk48b* p = &D_8005B40C[i];

    p->unk0 = 0x800 - e;
    p->unk4 = a;
    p->unk8 = b;
    p->unkC = c;
    p->unk10 = d;
}

extern s32 D_800D6C00[7];
void Snd_Calc3D(s32 i, s32 x, s32 z, s32 dx, s32 dz, s32* vol, s32* pan, s32* pitch, s32 mode);

// Starts the engine sounds of player i (if not yet started): four bank voices with volume and
// pan by the racer's position
// Запускає звуки двигуна гравця i (якщо ще не запущено): чотири голоси банку з гучністю й
// панорамою за позицією гонщика
void EngineSnd_StartPlayer(s32 i) {
    Unk84* e = &D_8005B42C[i];
    SfxParams p;
    s32 vol;
    s32 pan;

    if (e->started) {
        return;
    }
    Snd_Calc3D(i, e->racer->x, e->racer->z, 0, 0, &vol, &pan, NULL, 0);
    p.pan = pan;
    p.pitch = (e->unk30 * e->unk78) >> 16;
    vol = (vol * D_800D6C00[0]) >> 7;
    p.vol = (vol * e->unk60) >> 7;
    e->unk10 = Sfx_Play(e->bank, 0, 0, 1, &p);
    p.vol = 0;
    e->unk1C = Sfx_Play(e->bank, 3, 0, 1, &p);
    Sfx_SetPitchLFO(e->unk1C, 1);
    e->unk40 = 0x80;
    p.pitch = 0x80;
    e->unk20 = Sfx_Play(e->bank, 2, 0, 1, &p);
    if (SND_CHAN(e->unk1C) - SND_CHAN(e->unk20) != 1) {
        Sfx_Stop(e->unk20);
        Sfx_Stop(e->unk1C);
        Sfx_SetPitchLFO(e->unk1C, 0);
        e->unk20 = -1;
        e->unk1C = -1;
    }
    p.vol = (vol * (127 - e->unk60)) >> 7;
    p.pitch = -1;
    e->unk18 = Sfx_Play(e->bank, 4, 0, 1, &p);
    e->unk14 = 0;
    e->unk38 = 0;
    e->unk68 = 0;
    e->unk7C = 0;
    e->unk4C = 0;
    e->unk24 = 0;
    e->unk28 = 0;
    e->unk54 = -1;
    e->unk58 = -1;
    e->unk5C = 0;
    e->unk34 = e->unk30;
    e->unk64 = e->unk60;
    e->unk70 = vol;
    e->unk74 = pan;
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
    Unk84* e = &D_8005B42C[i];
    s32 v;
    s32 pitch;
    s32 vol;
    s32 k;
    u32 f;
    SfxParams p;
    s32 a;
    s32 pan;
    s32 pt;

    v = Fix_Mul64(e->racer->u25C.rpm >> 4, e->unk3C);
    pitch = -(e->racer->model->u25C.animClass < 3 && e->racer->model->anim != 0) & v;
    vol = 0;
    if (e->racer->model->u25C.animClass < 2) {
        vol = -1;
    }
    vol &= MIN(Fix_Mul64(e->racer->unk24C, D_800D6BD8[e->racer->unk351]) >> 9, 0x7F);
    Snd_Calc3D(i, e->racer->x, e->racer->z, e->racer->vel[0], e->racer->vel[2], &a, &pan, &pt, 0);
    e->unk70 = (a * D_800D6C00[0]) >> 7;
    e->unk74 = pan;
    e->unk78 = pt;
    if (pitch < 0x380) {
        pitch = 0x380;
        if (e->unk18 == 0) {
            p.vol = (e->unk70 * (0x7F - e->unk60)) >> 7;
            p.pan = e->unk74;
            p.pitch = (e->unk78 * SndBank_GetPitch(e->bank, 4, 0)) >> 16;
            e->unk18 = Sfx_Play(e->bank, 4, 0, 1, &p);
            Sfx_Stop(e->unk14);
            e->unk14 = 0;
        }
    } else {
        if (e->unk14 == 0) {
            p.vol = (e->unk70 * (0x7F - e->unk60)) >> 7;
            p.pan = e->unk74;
            p.pitch = (e->unk30 * e->unk78) >> 16;
            e->unk14 = Sfx_Play(e->bank, 1, 0, 1, &p);
            Sfx_Stop(e->unk18);
            e->unk18 = 0;
        }
        if ((u8)(e->racer->unk216 - 1) >= 2) {
            pitch += ((GetRCnt(0xF2000002) & 0xFF) * 101) >> 8;
            vol += ((GetRCnt(0xF2000002) & 0xFF) * 11) >> 8;
        }
    }
    if (e->racer->unk24C < e->racer->unk250 >> 1 && !(e->racer->unk234 & 0x20)) {
        e->unk40 = e->unk2C[2];
        k = 0;
    } else {
        e->unk40 = e->unk2C[1];
        k = 1;
    }
    Sfx_SetLoopAddr(k << 7, e->unk20);
    f = e->racer->unk234;
    k = 0;
    if (f & 0x200) {
        k = 4;
    } else if (f & 0x20) {
        k = 2;
    }
    Sfx_SetLoopAddr(k << 7, e->unk1C);
    if (e->unk6C < e->racer->unk351) {
        pitch += 0x200;
    } else if (e->racer->unk351 < e->unk6C) {
        pitch -= 0x200;
        vol += 0x60;
        vol = vol >= 0x7F ? 0x7E : vol;
    }
    e->unk6C = e->racer->unk351;
    pitch = MIN(pitch, e->unk2C[0]);
    if (e->started) {
        e->unk34 = pitch;
        e->unk64 = vol;
        e->unk38 = (pitch - e->unk30) >> 1;
        e->unk68 = (vol - e->unk60) >> 1;
    } else {
        EngineSnd_StartPlayer(i);
    }
}

extern s32 D_8005B420;
extern s32 D_8005B434;

// Branchless clamp of v to the range 0..hi
// Обмеження v до діапазону 0..hi без розгалужень
#define Clamp0(v, hi) ((~((v) >> 31) & (v)) + ((((hi) - (v)) >> 31) & ((hi) - (v))))

// Volume v, or 0 if sounds are off (D_8005B434), branchless
// Гучність v або 0, якщо звуки вимкнено (D_8005B434), без розгалужень
static inline s32 Snd_Mute(s32 v) {
    return v + (-D_8005B434 & -v);
}

// Racer field at a raw offset (parts of Racer that have no names yet)
// Поле гонщика за сирим зміщенням (ділянки Racer, що ще не мають назв)
#define RACER_S32(r, off) (*(s32*)((u8*)(r) + (off)))

// Extra sounds of player i per frame (bank D_8005B420): two voices, id1/vol1 (descriptor e->unk24)
// and id2/vol2 (e->unk28); a voice restarts when the sound number changes, otherwise only updates
// its parameters. While e->unk7C is nonzero (bit 0 — racer, bit 1 — bike after a fall), the sound
// depends on speed and ground contact and fades out when the speed drops below 0x8000; otherwise
// the number is chosen by racer state (offsets 0x24, 0x28C, 0x2A4, 0x2B8, 0x2BC). At the end —
// effects ObjNode_AddKind7 and ObjNode_AddKind2 by flags unk234
// Додаткові звуки гравця i за кадр (банк D_8005B420): два голоси, id1/vol1 (дескриптор e->unk24)
// і id2/vol2 (e->unk28); голос перезапускається, коли змінюється номер звуку, інакше лише оновлює
// параметри. Поки e->unk7C ненульове (біт 0 — гонщик, біт 1 — мотоцикл після падіння), звук
// залежить від швидкості й торкання землі й гасне, коли швидкість падає нижче 0x8000; інакше
// номер вибирають за станом гонщика (зміщення 0x24, 0x28C, 0x2A4, 0x2B8, 0x2BC). Наприкінці —
// ефекти ObjNode_AddKind7 і ObjNode_AddKind2 за прапорцями unk234
void SkidSnd_Update(s32 i) {
    Unk84* e = &D_8005B42C[i];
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
    if (e->unk7C > 0) {
        if (e->unk7C & 1) {
            vol1 = e->racer->speed > 0x7FFFF ? 0x7F : e->racer->speed >> 12;
            if (ABS(e->racer->y - e->racer->unk1F8[1]) < 0x4000) {
                if (ground) {
                    id1 = ABS(e->racer->u260.bike.unk28C) > 0x4000 ? 0x12 : 0x10;
                } else {
                    id1 = ABS(e->racer->u260.bike.unk28C) > 0x4000 ? 0x11 : 0xC;
                }
            } else {
                id1 = -1;
            }
            if (e->racer->speed < 0x8000) {
                id1 = -1;
                e->unk7C &= ~1;
            }
        }
        if (e->unk7C & 2) {
            k = 0;
            if ((RACER_S32(e->racer, 0x184) & 1) || e->racer->unk216 >= 3) {
                k = 1;
            }
            m = e->racer->model;
            vol2 = m->speed > 0x7FFFF ? 0x7F : m->speed >> 12;
            id2 = k + 0x13;
            if ((m->unk228 & 0x40000000) && ABS(m->y - m->unk1F8[1]) >= 0x4000) {
                id2 = -1;
            }
            if (e->unk58 < 0 && id2 >= 0) {
                if (e->racer->unk216 == 4) {
                    Sfx_PlayWorld(e->racer->model->x, e->racer->model->z, 0x66, 0);
                } else {
                    Sfx_PlayWorld(e->racer->model->x, e->racer->model->z, 0x37, 0);
                }
            }
            if (e->racer->model->speed < 0x8000) {
                id2 = -1;
                e->unk7C &= ~2;
            }
        }
    } else if (e->racer->u238.flags & 0x400) {
        id1 = -1;
    } else {
        if ((((u32)RACER_S32(e->racer, 0x24) >> 25) & 3) != 0 || e->unk5C != 0) {
            id1 = 0x11;
            if ((((u32)RACER_S32(e->racer, 0x24) >> 25) & 3) != 0) {
                e->unk5C = 4;
            } else {
                e->unk5C--;
            }
            vol1 = e->unk5C * 32;
            vol1 = Clamp0(vol1, 0x7F);
        }
        if (e->racer->u260.bike.unk2BC > 0x11FFF) {
            if (ABS(e->racer->u260.bike.unk28C) > 0x4000) {
                id1 = 0xC;
                vol1 = Fix_Mul64(e->unk44, ABS(e->racer->u260.bike.unk2A4)) >> 9;
                vol1 += (Rand_Next() & 0x3F) - 0x20;
                vol1 = Clamp0(vol1, 0x7F);
                if (vol1 < 0x28) {
                    if (e->unk4C++ >= 8) {
                        e->unk4C = 0;
                        id1 = -1;
                    }
                } else {
                    e->unk4C = 0;
                }
                t = ABS(e->racer->u260.bike.unk2A4) - (e->racer->unk22C->unkCC >> 1);
                id2 = 0xE;
                if (t < 0) {
                    t = 0;
                }
                vol2 = Fix_Mul64(e->unk48, t) >> 9;
                vol2 += (Rand_Next() & 0x3F) - 0x20;
                vol2 = Clamp0(vol2, 0x7F);
                e->unk30 += vol2;
                e->unk34 += vol2;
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
            if (e->unk5C == 0 && id1 != 0x11) {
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
    vol = e->unk70;
    vol = Snd_Mute((vol * D_800D6C00[3]) >> 7);
    p.vol = (vol * vol1) >> 7;
    p.pitch = (e->unk78 * SndBank_GetPitch(D_8005B420, id1, 0)) >> 16;
    p.pan = e->unk74;
    if (id1 != e->unk54) {
        e->unk54 = id1;
        if (e->unk24 != 0) {
            Sfx_Stop(e->unk24);
        }
        if (id1 >= 0) {
            e->unk24 = Sfx_Play(D_8005B420, id1, 0, 1, &p);
        }
    } else if (e->unk24 != 0) {
        Sfx_SetVolPitch(e->unk24, &p);
    }
    if (e->unk7C != 0) {
        Snd_Calc3D(i, e->racer->model->x, e->racer->model->z, 0, 0, &vol, &pan, NULL, 0);
        vol = Snd_Mute((vol * D_800D6C00[3]) >> 7);
        p.pan = pan;
    }
    p.vol = (vol * vol2) >> 7;
    p.pitch = (e->unk78 * SndBank_GetPitch(D_8005B420, id2, 0)) >> 16;
    if (id2 != e->unk58) {
        e->unk58 = id2;
        if (e->unk28 != 0) {
            Sfx_Stop(e->unk28);
        }
        if (id2 >= 0) {
            e->unk28 = Sfx_Play(D_8005B420, id2, 0, 1, &p);
        }
    } else if (e->unk28 != 0) {
        Sfx_SetVolPitch(e->unk28, &p);
    }
    if (e->racer->unk234 & 0x18000000) {
        ObjNode_AddKind7((TrackObj*)e->racer, 1, 600, 0);
    } else if ((RACER_S32(e->racer, 0x184) & 1) && (e->racer->speed >> 16) >= 13) {
        ObjNode_AddKind2((TrackObj*)e->racer, &e->racer->x, 0);
    } else if (e->racer->u260.bike.unk2BC > 0x11FFF && (e->racer->unk234 & 8)) {
        ObjNode_AddKind2((TrackObj*)e->racer, &e->racer->x, 0);
    }
    if (e->racer->u260.bike.unk2B8 > 0x11FFF && (e->racer->unk234 & 4)) {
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
    /* 0x28 */ s32 src; // index into D_800D6AA0 / індекс у D_800D6AA0
} Ent44;


// Starts sound j of player i: shifts the point by the velocity, computes volume, pan and pitch
// Запускає звук j гравця i: зсуває точку на швидкість, рахує гучність, панораму й висоту
void NearSnd_Start(s32 j, s32 i, s32 bank, s32 id) {
    extern Ent44* P32 D_8005B410[2];
    s32 mode = 0;
    Ent44* e = &D_8005B410[i][j];
    s32 x;
    s32 z;
    s32 vol;
    s32 pan;
    s32 pm;
    s32 k;
    SfxParams p;

    if (D_8005B410[i] == NULL) {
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
    vol = (vol * D_800D6C00[k]) >> 7;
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
    extern Ent44* P32 D_8005B410[2];
    Ent44* P32* base = &D_8005B410[i];
    Ent44* e = *base + j;
    Ent44* o;
    s32 k;
    Unk6AA0* u;
    s32 t;

    if (e == NULL) {
        return;
    }
    if (e->playing) {
        Sfx_Stop(e->handle);
        if (j < D_8005B40C[i].first) {
            o = *base + D_8005B40C[i].first;
            for (k = 0; k < D_8005B40C[i].count; k++, o++) {
                if (e->owner == o->owner && o->state >= 3) {
                    NearSnd_Stop(D_8005B40C[i].first + k, i);
                }
            }
        }
        if (e->state == 2) {
            u = &D_800D6AA0[e->src];
            if (u->unk8 == 3 || e->src < 0) {
                u->unk8 = 4;
                D_8005B40C[i].unk2C = 0;
            }
        }
    }
    t = gGameState->unkC;
    e->owner = 0xE0;
    e->state = 0;
    e->playing = 0;
    e->time = t;
}

// Shifts sound j of player i by its velocity and updates volume, pan and pitch
// Зсуває звук j гравця i на його швидкість і оновлює гучність, панораму й висоту
void NearSnd_Update(s32 j, s32 i) {
    extern Ent44* P32 D_8005B410[2];
    extern s32 D_8005B434; // object sounds are off / звуки об'єктів вимкнено
    Ent44* e = &D_8005B410[i][j];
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
    vol = (vol * D_800D6C00[k]) >> 7;
    if (D_8005B434 != 0) {
        vol = 0;
    }
    p.vol = vol;
    p.pan = pan;
    p.pitch = (e->pitch * pm) >> 16;
    Sfx_SetVolPitch(e->handle, &p);
}

s32 func_80017B30(s32 x) {
    s32 y = x, t;

    t = ~(y >> 31) & y;
    y = 0x33 - y;
    x = t;
    x += (y >> 31) & y;
    return D_800525C0[x];
}

void func_80017B6C(s32 a, s32 b, s32 c, s32 i) {
    s32 k = b == 0x6D;

    D_8005B40C[i].unk30[k] = b;
    D_8005B40C[i].unk38[k] = a;
    D_8005B40C[i].unk40[k] = c;
}

extern s32 D_8005B420; // bank whose sounds are off / банк, звуки якого вимкнено
extern s32 D_800D6C00[7];

// Plays sound id from bank bank (0 — default) for each player; computes volume and pan
// by point (a, b) relative to the player, (0, 0) — once, centered
// Грає звук id з банку bank (0 — типовий) для кожного гравця; гучність і панораму рахує
// за точкою (a, b) відносно гравця, (0, 0) — один раз, посередині
void Sfx_PlayWorld(s32 a, s32 b, s32 id, s32 bank) {
    u32 i;
    s32 vol;
    s32 pan;
    SfxParams p;

    if (bank == D_8005B420) {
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
        p.vol = (vol * D_800D6C00[3]) >> 7;
        p.pan = pan;
        if (bank == 0) {
            bank = gSndBank;
        }
        Sfx_Play(bank, id, 0, 0, &p);
    }
}

s32 D_8005B41C; // frame of the last sound / кадр останнього звуку

void func_80017CF0(s32 i, s32 snd, s32 x, s32 y) {
    s32 d = D_8005B41C - gGameState->unkC;

    if (ABS(d) >= 76) {
        if (D_8005B40C != NULL) {
            x = D_8005B40C[i].unk4 + ((x - D_8005B40C[i].unk4) >> 2);
            y = D_8005B40C[i].unk8 + ((y - D_8005B40C[i].unk8) >> 2);
        }
        Sfx_PlayWorld(x, y, snd + 0x62, 0);
        D_8005B41C = gGameState->unkC;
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
SndEv* func_80017DA0(s32 x, s32 z, SndEv* ev, u8 fl) {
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

extern Ent44* P32 D_8005B410[2];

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
    Ent44* e;
    u8* r;
    RacerList* list;

    if (D_8005B410[g] == NULL) {
        return;
    }
    first = D_8005B40C[g].first;
    e = D_8005B410[g] + first;
    end = first + D_8005B40C[g].count;
    for (i = first; i < end; i++, e++) {
        if (e->owner == id && e->state >= 3 && e->playing != 0) {
            return;
        }
    }
    j = first;
    e = D_8005B410[g] + D_8005B40C[g].first;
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
        k = D_8005B40C[g].first;
        for (; j < end; j++) {
        }
        j = k;
        e = D_8005B410[g] + j;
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
    e->pitch = SndBank_GetPitch(D_8005B420, 0xB, 0);
    if (*(s32*)(r + 0xB4) == 0) {
        e->state = 5;
    } else {
        e->state = (id & 1) + 3;
    }
    NearSnd_Start(j, g, D_8005B420, 0xB);
}

void func_80018260(void) {
    if (--D_8005B3E8 < 0) {
        D_8005B3E8 = 2;
    }
    gAudioVol.music = ((D_8005B3E8 << 3) >> 1) * D_80052640[0] >> 4;
}

void func_800182A8(void) {
}

Ent44* P32 D_8005B410[2];

void NearSnd_StartRacerB(s32 a, s32 b);

void func_800182B0(s32 i) {
    Ent44* e = D_8005B410[i] + D_8005B40C[i].first;
    Unk48b* p = &D_8005B40C[i];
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


void func_8001836C(s32 i) {
    Ent44* e = D_8005B410[i] + D_8005B40C[i].first;
    Unk48b* p = &D_8005B40C[i];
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

void func_80018440(s32 i, s32 flag) {
    Unk84* e = &D_8005B42C[i];

    if (D_8005B42C != NULL) {
        if (flag) {
            e->unk7C = 7;
        } else {
            Sfx_Stop(e->unk24);
            Sfx_Stop(e->unk28);
            e->unk54 = -1;
            e->unk58 = -1;
            e->unk7C = 0;
        }
    }
}

extern s32 gHazardsActive;
extern Hazard118* P32 gHazardObjs; // moving hazards (3) / рухомі перешкоди (3)
extern u8 D_800CD950[][0x46C];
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

    Grid_QueryRadius(ids, &n, D_800CD950[g], 0x800000, 9, D_8005B42C[g].racer->unkAC);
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
    for (i = 0; i < D_8005B40C[g].first; i++) {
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
        dx = r->x - D_8005B40C[g].unk4;
        dz = r->z - D_8005B40C[g].unk8;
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
            if ((me->unk43C->unk1 & 0xF) == 2 && r->unkAC == gGameState->rival &&
                ABS(r->unk144 - me->unk144) < 0x32000) {
                Sfx_StartAmbient(3);
            }
        }
        for (j = 0; j < D_8005B40C[g].first; j++) {
            if (slot[j] < 0) {
                slot[j] = i;
                break;
            }
            if (d < dist[slot[j]]) {
                for (k = D_8005B40C[g].first - 1; j < k; k--) {
                    slot[k] = slot[k - 1];
                }
                slot[j] = i;
                break;
            }
        }
    }
    for (i = 0; i < D_8005B40C[g].first; i++) {
        id = D_8005B410[g][i].owner;
        if (id == 0xE0) {
            continue;
        }
        found = 0;
        for (j = 0; j < D_8005B40C[g].first; j++) {
            if (slot[j] >= 0 && id == ids[slot[j]]) {
                found = 1;
                break;
            }
        }
        if (!found) {
            NearSnd_Stop(i, g);
        }
    }
    for (i = 0; i < D_8005B40C[g].first; i++) {
        if (slot[i] < 0) {
            continue;
        }
        found = 0;
        for (j = 0; j < n; j++) {
            if (ids[slot[i]] == D_8005B410[g][j].owner) {
                found = 1;
                break;
            }
        }
        if (!found) {
            for (k = 0; k < D_8005B40C[g].first; k++) {
                if (D_8005B410[g][k].owner == 0xE0) {
                    D_8005B410[g][k].owner = ids[slot[i]];
                    D_8005B410[g][k].state = 1;
                    break;
                }
            }
        }
    }
    for (i = 0; i < D_8005B40C[g].first; i++) {
        id = D_8005B410[g][i].owner;
        if (id == 0xE0) {
            continue;
        }
        for (j = i + 1; j < D_8005B40C[g].first; j++) {
            if (id == D_8005B410[g][j].owner) {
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
    /* 0x0C */ s32 kind; // 6 — from bank D_800D6AA0[6], -1 — from the regular one / 6 — з банку D_800D6AA0[6], -1 — зі звичайного
    /* 0x10 */ s32 locked; // kind 3 already started / вид 3 уже запущено
    /* 0x14 */ s32 lockUntil;
} BgSnd;

extern BgSnd D_800D6BC0;

// mute != 0: saves volumes D_800D6C00 into D_800D6C20, zeroes the first three, turns off reverb
// and stops the background sounds (pitch 0); mute == 0: restores volumes and pitch. D_8005B434 — the state
// (1 — sound off), a repeated call with mute != 0 does nothing
// mute != 0: зберігає гучності D_800D6C00 у D_800D6C20, обнуляє перші три, вимикає реверберацію
// і зупиняє фонові звуки (висота 0); mute == 0: повертає гучності й висоту. D_8005B434 — стан
// (1 — звук вимкнено), повторний виклик з mute != 0 нічого не робить
void Sfx_Pause(s32 mute) {
    extern s32 D_8005B434;
    extern s32 D_800D6C20[7];
    extern s32 D_800CDAC0[];
    SfxParams p;

    p.pan = 0x40;
    p.vol = (D_800D6C00[3] * 127) >> 7;
    if (mute) {
        if (D_8005B434 != 0) {
            return;
        }
        Snd_SetReverbDepth(0, 0);
#ifdef PC_PORT // outside a race D_8005B40C == NULL: on PS1 the write goes to low RAM, on PC page 0 is protected / поза гонкою D_8005B40C == NULL: на PS1 запис іде в низьку RAM, на ПК сторінка 0 закрита
        if (D_8005B40C != NULL)
#endif
        {
            D_8005B40C[0].unk18 = 0;
            if (gGameState->numPlayers == 2) {
                D_8005B40C[1].unk18 = 0;
            }
        }
        D_800D6C20[0] = D_800D6C00[0];
        D_800D6C20[2] = D_800D6C00[2];
        D_800D6C20[3] = D_800D6C00[3];
        D_800D6C20[5] = D_800D6C00[5];
        if (D_800CDAC0[0] != 2 || !(gGameState->raceMode & 1)) {
            D_800D6C20[1] = D_800D6C00[1];
        }
        D_800D6C00[0] = 0;
        D_800D6C00[1] = 0;
        D_800D6C00[2] = 0;
        p.pitch = 0;
        if (D_8005B438 != 0) {
            Sfx_SetVolPitch(D_8005B438, &p);
        }
        if (D_800D6BC0.handle != 0) {
            Sfx_SetVolPitch(D_800D6BC0.handle, &p);
        }
        D_8005B434 = 1;
    } else {
        D_800D6C00[0] = D_800D6C20[0];
        D_800D6C00[1] = D_800D6C20[1];
        D_800D6C00[2] = D_800D6C20[2];
        D_800D6C00[3] = D_800D6C20[3];
        D_800D6C00[5] = D_800D6C20[5];
        p.pitch = 0x5CE;
        if (D_8005B438 != 0) {
            Sfx_SetVolPitch(D_8005B438, &p);
        }
        if (D_800D6BC0.handle != 0) {
            p.pitch = 0x2E7;
            Sfx_SetVolPitch(D_800D6BC0.handle, &p);
        }
        D_8005B434 = 0;
    }
}

s32 gHazardSfxId;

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
            if ((r->unkAC >> 5) == 1 && r->u25C.animClass < 3) {
                o = r->rider;
                t = fl | (o->unk43C->unk2E & 0xF) | ((o->unk43C->unk1 & 3) << 4);
                if (o->unkAC < gGameState->numPlayers) {
                    t |= 0x40;
                }
                f = t;
                r = o;
            }
            m->ev = func_80017DA0(r->x, r->z, m->ev, f);
        }
    }
}

#ifdef NON_MATCHING
// Sfx_Frame draft (racesnd, 633 instructions): control flow and calls match, 46 blocks
// of mismatches. Remaining: frame 0x38 vs 0x40 — in the original the second loop also has fp as a copy of s7 =
// &D_8005B410[i] (induction with step 4), ours computes the address from the index; the Sfx_UpdateEngines call the
// original places differently (branch k == 0 as a separate block after the numPlayers check); minor v0/v1 mismatches in
// the rereads of e->time/e->playing and the copy `move a0,s0` for r->unk43C.
// Needs Ent44, Slot118, BgSnd from racesnd.c (put the function in its place in the TU)
// Чернетка Sfx_Frame (racesnd, 633 інструкції): потік керування й виклики збігаються, 46 блоків розбіжностей.
// Лишилося: кадр 0x38 проти 0x40 — в оригіналі в другому циклі ще й fp як копія s7 = &D_8005B410[i] (індукція з кроком
// 4), у нас адресу обчислено з індексу; виклик Sfx_UpdateEngines оригінал розміщує інакше (гілка k == 0 окремим блоком
// після перевірки numPlayers); дрібні розбіжності v0/v1 у перечитуваннях e->time/e->playing і копія `move a0,s0` для
// r->unk43C.
// Потрібні Ent44, Slot118, BgSnd з racesnd.c (функцію ставити на її місце в TU)
extern s32 D_8005AD48;
extern s32 D_8005B430;
extern s32 D_8005B424;
extern s8 D_80052630[]; // extra's engine sound by state (modulo 6) / звук двигуна статиста за станом (за модулем 6)

// Per-frame sound. For each player: the listener (func_80016768) — the player or their racer, reverb
// (D_8005B40C[i].unk18..unk20, smoothly to 0x4FFF or 0), engine sounds and extra sounds, deferred sounds
// unk30/unk38/unk40. Every fourth frame redistributes the engine channels (Sfx_UpdateEngines), then updates the engine
// sounds of the neighbors D_8005B410: state 1 — engine (pitch from RPM), 6 — extra, 2 — one-shot sound, 3..5 —
// collision sounds. At the end — background track D_800D6BC0 and deferred sound D_8005B424
// Checked against asm 2026-12-14: logic matches.
// Звук за кадр. Для кожного гравця: слухач (func_80016768) — гравець або його гонщик, реверберація
// (D_8005B40C[i].unk18..unk20, плавно до 0x4FFF або 0), звуки двигуна й додаткові звуки, відкладені звуки
// unk30/unk38/unk40. Кожен четвертий кадр перерозподіляє канали двигунів (Sfx_UpdateEngines), далі оновлює звуки
// двигунів сусідів D_8005B410: стан 1 — двигун (висота від обертів), 6 — статист, 2 — разовий звук, 3..5 — звуки
// зіткнень. Наприкінці — фонова доріжка D_800D6BC0 і відкладений звук D_8005B424
// Звірено з asm 2026-12-14: логіка збігається.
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
                    Sfx_PlayWorld(((Racer*)(u32)D_8005B40C[i].unk38[k])->x, ((Racer*)(u32)D_8005B40C[i].unk38[k])->z,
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
#else
INCLUDE_ASM("asm/nonmatchings/racesnd", Sfx_Frame);
#endif

#ifdef NON_MATCHING
// EngineSnd_VSyncUpdate (racesnd, restored 2026-10-29 from the old wip): 2 structural — registers of r (unk38 in a0 in
// the original) and of the pair m/vol (s2/s3 swapped). Found (permuter): `m = e->unk60 = e->unk60 + e->unk68`. Did not
// help: declaration order, `e->unk30 = r = …`, unk30 + unk38. The r2 form (rpm = clamped unk30, then pitch = rpm +
// (-turbo & (e->unk30 >> 2))) gives 0 structural and 30 register mismatches, but the mixed read is unnatural
// 2026-12-13 (wave 4): r = e->unk30 for the pitch (ALIGNED 37 → 29); k/m/r/turbo in the role of k, term order r = unk30
// + unk38, += — 29…38; remaining r/unk38 (a0/v1) and m/vol (s2/s3) swapped
// EngineSnd_VSyncUpdate (racesnd, відновлено 2026-10-29 зі старої wip): 2 структурних — регістри r (unk38 у a0 в
// оригіналі) і пари m/vol (s2/s3 навпаки). Знайдено (permuter): `m = e->unk60 = e->unk60 + e->unk68`. Не допомогли:
// порядок оголошень, `e->unk30 = r = …`, unk30 + unk38. r2-форма (rpm = обмежене unk30, далі pitch = rpm + (-turbo &
// (e->unk30 >> 2))) дає 0 структурних і 30 регістрових, але змішане читання неприродне
// 2026-12-13 (хвиля 4): r = e->unk30 для висоти (ALIGNED 37 → 29); k/m/r/turbo у ролі k, порядок доданків r = unk30 +
// unk38, += — 29…38; лишились r/unk38 (a0/v1) і m/vol (s2/s3) навпаки
extern s32 D_8005B3EC;
void RaceSfx_SetVolPitch(u32 h, SfxParams* p);
// Per-frame engine sound update of player D_8005B3EC (in two-player mode the players alternate): RPM unk30 and mix
// unk60 approach their targets, then the pitch and volume of the four voices
// 2026-12-13 (wave 6): unk30 + unk38 in various forms (+=, chain, if instead of ?:, r in ?:) — 29 or a one-instruction
// shift (149); k or block variable d for unk38 — 29
// Checked against asm 2026-12-14: logic matches.
// Покадрове оновлення звуку двигуна гравця D_8005B3EC (у грі вдвох гравці по черзі): оберти unk30 і суміш unk60
// наближаються до цілей, далі висота й гучність чотирьох голосів
// 2026-12-13 (хвиля 6): unk30 + unk38 у різних формах (+=, ланцюг, if замість ?:, r у ?:) — 29 або зсув на інструкцію
// (149); k чи змінна блоку d для unk38 — 29
// Звірено з asm 2026-12-14: логіка збігається.
void EngineSnd_VSyncUpdate(void) {
    Unk84* e;
    SfxParams p;
    s32 r;
    s32 m;
    s32 turbo;
    s32 vol;
    s32 k;

    if (gLoadedOverlays & 4) {
        if (gGameState->numPlayers == 2 || D_8005B3EC == 0) {
            e = &D_8005B42C[D_8005B3EC];
            r = e->unk38 + e->unk30;
            e->unk30 = r;
            e->unk30 = ((e->unk30 - e->unk34) * e->unk38 >= 0) ? e->unk34 : e->unk30;
            m = e->unk60 = e->unk60 + e->unk68;
            e->unk60 = ((r - e->unk64) * e->unk68 >= 0) ? e->unk64 : e->unk60;
            if (e->started) {
                vol = e->unk70;
                turbo = e->racer->unk234 >> 9;
                turbo &= 1;
                p.pan = e->unk74;
                r = e->unk30;
                p.pitch = r + (-turbo & (r >> 2));
                p.pitch = (p.pitch * e->unk78) >> 16;
                if (turbo) {
                    p.vol = vol;
                } else {
                    p.vol = (vol * m) >> 7;
                }
                RaceSfx_SetVolPitch(e->unk10, &p);
                if (e->unk14 != 0) {
                    if (turbo) {
                        p.vol = vol;
                        p.pitch = (p.pitch >> 1) + (p.pitch >> 2);
                    } else {
                        p.vol = (vol * (0x7F - m)) >> 7;
                    }
                    RaceSfx_SetVolPitch(e->unk14, &p);
                } else {
                    p.pitch = (e->unk78 * ((s32 (*)(s32, s32, s32))SndBank_GetPitch)(e->bank, 4, 0)) >> 16;
                    p.vol = vol;
                    RaceSfx_SetVolPitch(e->unk18, &p);
                }
                k = e->unk30 >> 4;
                p.vol = (vol * (k < 0x80 ? k : 0x7F)) >> 7;
                p.pitch = (p.pitch * e->unk2C[3]) >> 16;
                p.pitch = (p.pitch * e->unk78) >> 16;
                RaceSfx_SetVolPitch(e->unk1C, &p);
                p.vol = 0;
                p.pitch = (e->unk30 >> e->unk2C[4]) + e->unk40;
                p.pitch = (p.pitch * e->unk78) >> 16;
                RaceSfx_SetVolPitch(e->unk20, &p);
            }
        }
        D_8005B3EC ^= 1;
    }
    Snd_FlushKeys();
}
#else
INCLUDE_ASM("asm/nonmatchings/racesnd", EngineSnd_VSyncUpdate);
#endif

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

s32 D_8005B420;
s32 D_8005B3FC;
s32 D_8005B3F8;
s32 D_8005B418;
s32 D_8005B3F0;
s32 D_8005B430;
s32 D_8005B408;
s32 D_8005B428;
s32 D_8005B3E4;
s32 D_8005B3EC;
s32 D_8005B434;
extern s32 D_80052638[7];
extern s32 D_800D6C00[7];
extern s32 D_800D6C20[7];

void func_80019D9C(void) {
    s32 i;

    gSndBank = -1;
    D_8005B420 = -1;
    D_8005B3FC = -1;
    D_8005B40C = NULL;
    D_8005B42C = NULL;
    D_8005B410[0] = NULL;
    D_8005B410[1] = NULL;
    gSndDisabled = 0;
    D_8005B3F8 = 0;
    D_8005B418 = 0;
    D_8005B3F0 = 0;
    D_8005B430 = 0;
    D_8005B408 = 0;
    D_8005B428 = 0;
    D_8005B3E4 = 0;
    D_8005B3EC = 0;
    D_8005B434 = 0;
    D_8005B3E0 = 1;
    for (i = 0; i < 7; i++) {
        D_800D6C20[i] = D_800D6C00[i] = (D_80052638[i] * 7) >> 4;
    }
}

#ifdef NON_MATCHING
// Snd_Calc3D (racesnd, restored 2026-10-29 from the old wip): 22 — ours copies parameter z into t0 on entry (in the
// original it is modified in a2), then a register shift; permuter (10 min) — only a hack with duplicated branches
// 2026-12-13 (wave 4): v in a block for the volume clamp — z is no longer copied on entry (ALIGNED 58 → 49); remaining:
// GCC places the Fix_Atan2 arguments before the clamp, 127 — in a2 instead of a0 (2 extra instructions); t/d in the
// role of v, z = -z separately, v -= … — 49…64
// 2026-12-16: the Doppler cosine via Trig_CosInl(…) >> 8 (lh + sra 4, as in the original): vt 49 -> 44
// Volume, pan and pitch (Doppler effect) of a sound from point (x, z) for listener i; (x2, z2) — the same point in the
// previous frame, compared against the listener's previous position. pitch may be NULL
// Checked against asm 2026-12-14: logic matches.
// Snd_Calc3D (racesnd, відновлено 2026-10-29 зі старої wip): 22 — у нас параметр z копіюється в t0 на вході (в
// оригіналі змінюється в a2), далі зсув регістрів; permuter (10 хв) — лише хак із дублем гілок
// 2026-12-13 (хвиля 4): v у блоці для обмеження гучності — z більше не копіюється на вході (ALIGNED 58 → 49); лишилось:
// аргументи Fix_Atan2 GCC ставить до обмеження, 127 — в a2 замість a0 (2 інструкції зайві); t/d у ролі v, z = -z
// окремо, v -= … — 49…64
// 2026-12-16: косинус для Доплера через Trig_CosInl(…) >> 8 (lh + sra 4, як в оригіналі): vt 49 -> 44
// Гучність, панорама й висота (ефект Доплера) звуку з точки (x, z) для слухача i; (x2, z2) — та сама точка в
// попередньому кадрі, порівнюється з попередньою позицією слухача. pitch може бути NULL
// Звірено з asm 2026-12-14: логіка збігається.
void Snd_Calc3D(s32 i, s32 x, s32 z, s32 x2, s32 z2, s32* vol, s32* pan, s32* pitch, s32 shift) {
    Unk48b* l = &D_8005B40C[i];
    s32 ang = 0;
    s32 t;
    s32 a;
    s32 b;
    s32 d;

    if (D_8005B40C == NULL) {
        *vol = 0x7F;
        *pan = 0x40;
        return;
    }
    *pan = l->unk14;
    x -= l->unk4;
    z -= l->unk8;
    a = ABS(x);
    b = ABS(z);
    if (a < b) {
        t = a;
        a = b;
        b = t;
    }
    t = b + (b >> 1);
    d = (a - (a >> 5) - (a >> 7) + (t >> 2) + (t >> 6)) >> shift;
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
        {
            s32 v = 0x7F - (d >> 15);

            *vol = CLAMP0(v, 0x7F);
        }
        ang = Fix_Atan2(x, -z);
        if (gGameState->numPlayers == 1) {
            *pan = ((((l->unk0 - ang) & 0xFFF) >> 4) + 0x40) & 0xFF;
        }
    }
    if (pitch != NULL) {
        s32 x3 = x2 - l->unkC;
        s32 z3 = z2 - l->unk10;
        s32 a2;
        s32 b2;
        s32 t2;
        s32 d2;

        a2 = ABS_BR(x3);
        b2 = ABS(z3);
        if (a2 < b2) {
            t2 = a2;
            a2 = b2;
            b2 = t2;
        }
        t2 = b2 + (b2 >> 1);
        d2 = a2 - (a2 >> 5) - (a2 >> 7) + (t2 >> 2) + (t2 >> 6);
        a2 = Fix_Atan2(x3, -z3);
        d2 = (d2 >> 8) * (Trig_CosInl(a2 - ang) >> 8);
        t2 = d2 + 0x2000000;
        if (t2 > 0) {
            *pitch = Fix_Div(0x2000000, t2);
        } else {
            *pitch = -Fix_Div(0x2000000, -t2);
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/racesnd", Snd_Calc3D);
#endif

s32 Sfx_PickVoiceSlot(s32 kind);

// Loads sound bank src of kind kind into a free slot of D_800D6AA0; if the slot is still playing (state 3),
// for kinds 6 and 0x16 first stops the players' sounds. 1 — started, 2 — no slot
// Завантажує банк звуків src виду kind у вільний слот D_800D6AA0; якщо слот ще грає (стан 3),
// для видів 6 і 0x16 спершу зупиняє звуки гравців. 1 — почато, 2 — немає слота
s32 SfxBank_Load(s32* src, s32 kind, u32 flags) {
    s32 slot;
    Unk6AA0* e;
    Unk6AA0* t;
    u32 i;
    s32 j;
    s32 end;
    Ent44* o;

    slot = Sfx_PickVoiceSlot(kind);
    if (slot < 0) {
        return 2;
    }
    if (D_800D6AA0[slot].unk8 == 3) {
        if ((u8)kind == 6 || (u8)kind == 0x16) {
        for (i = 0; i < gGameState->numPlayers; i++) {
            o = &D_8005B410[i][D_8005B40C[i].first];
            for (j = D_8005B40C[i].first, end = j + D_8005B40C[i].count; j < end; j++, o++) {
                if (o->owner < gGameState->numPlayers && o->state == 2) {
                    NearSnd_Stop(j, i);
                }
            }
        }
        } else {
            return 2;
        }
    }
    t = D_800D6AA0;
    e = &t[slot];
    e->unk8 = 1;
    if (e->bank >= 0) {
        Snd_ReleaseSample(e->bank);
    }
    Mem_Copy32(e->buf, src + 2, 0x38);
    e->bank = Snd_LoadBank(e->buf, (s32)(src + 16), e->bank, func_80016464, 0x80000000 | (slot << 16) | flags, 1);
    e->kind = kind;
    e->kinds[0] = src[0];
    e->kinds[1] = src[1];
    e->snds[0] = 0;
    e->snds[1] = 1;
    return 1;
}

extern u32 D_800D6C40[];

#ifdef NON_MATCHING
// Sfx_PickVoiceSlot (racesnd): 5 mismatches (2026-10-28) — with `(u8)kind == *p` (not `*p == kind`: then CSE takes the
// shift from *p) the invariants are hoisted correctly, but the D_800D6AA0 base comes before kind & 0xFF, and bne has
// swapped operands. A u8 parameter and a separate variable for kind >> 4 — worse
// Permuter (600 s, 130 → 10): only a copy `new_var = (u8)kind >> 4` before the comparison inside the loop — a hack, not
// taken
// Also did not help (2026-10-30): `*p == (kind & 0xFF)` (55), reversed comparison of the shifts (6), three separate ifs
// and a do/while loop per Ghidra (32)
// Picks one of the 9 sound slots (D_800D6C40/D_800D6AA0), starting from a random one: writes a priority (1 if player 1
// is in a place < 6, otherwise 2) into free slots (low nibble < 2); returns the first slot whose entry equals kind and
// whose bank has a different group (high nibble of kind), is not the current one (unk8 >= 3) or is empty (unk8 == 0);
// -1 — no such slot
// 2026-12-13: loop/sched dump: loop.c hoists andi, srl and the D_800D6AA0 base in the right order, but sched1 puts the
// base lui/addiu before andi (andi depends on the GetRCnt call); D_800D6AA0[i] without e, a separate k = (u8)kind — no
// change; 5
// Sfx_PickVoiceSlot (racesnd): 5 розбіжностей (2026-10-28) — з `(u8)kind == *p` (не `*p == kind`: тоді CSE бере зсув
// від *p) інваріанти виносяться правильно, але база D_800D6AA0 іде до kind & 0xFF, а bne має операнди навпаки.
// u8-параметр і окрема змінна для kind >> 4 — гірше
// Permuter (600 с, 130 → 10): лише копія `new_var = (u8)kind >> 4` перед порівнянням усередині циклу — хак, не беремо
// Також не допомогли (2026-10-30): `*p == (kind & 0xFF)` (55), обернене порівняння зсувів (6), три окремі if і цикл
// do/while за Ghidra (32)
// Вибирає один із 9 слотів звуку (D_800D6C40/D_800D6AA0), починаючи з випадкового: у вільні слоти (молодша тетрада
// < 2) записує пріоритет (1, якщо гравець 1 на місці < 6, інакше 2); повертає перший слот, запис якого дорівнює kind, а
// банк має іншу групу (старша тетрада kind), не є поточним (unk8 >= 3) або порожній (unk8 == 0); -1 — такого слота
// немає
// 2026-12-13: дамп loop/sched: loop.c виносить andi, srl і базу D_800D6AA0 у правильному порядку, але sched1 ставить
// lui/addiu бази перед andi (andi залежить від виклику GetRCnt); D_800D6AA0[i] без e, окрема k = (u8)kind — без змін; 5
extern u32 D_800D6C40[];

// Checked against asm 2026-12-14: logic matches.
// Звірено з asm 2026-12-14: логіка збігається.
// 2026-12-15: (u8)kind >> 4 in a variable before e (permuter hint) — 5 → 1: only the operand order of the bne for
// (u8)kind == *p differs (with *p == (u8)kind GCC substitutes *p for kind further on — 29).
// 2026-12-16: *p == (u8)kind with hi computed before the compare gives the right bne order, but then hi costs an
// extra andi (2, any type or place of hi); `!(*p ^ k)`, `*p - k == 0`, (u32) casts: 1–29
// 2026-12-15: (u8)kind >> 4 у змінній до e (підказка permuter) — 5 → 1: різниться лише порядок операндів bne для
// (u8)kind == *p (з *p == (u8)kind GCC далі підставляє *p замість kind — 29).
// 2026-12-16: *p == (u8)kind з hi, обчисленою до порівняння, дає правильний порядок bne, але hi тоді коштує зайвий
// andi (2, за будь-якого типу й місця hi); `!(*p ^ k)`, `*p - k == 0`, приведення (u32) — 1–29
s32 Sfx_PickVoiceSlot(s32 kind) {
    s32 pri = 2;
    s32 i;
    s32 n;
    u32* p;
    Unk6AA0* e;
    u32 hi;

    if (D_8005B42C != NULL && D_8005B42C->racer != NULL && (u32)Race_GetPlace(D_8005B42C->racer, 0) < 6) {
        pri = 1;
    }
    i = ((GetRCnt(0xF2000002) & 0xFF) * 9) >> 8;
    for (n = 0; n < 9; n++) {
        p = &D_800D6C40[i];
        if ((*p & 0xF) < 2) {
            *p = (*p & 3) | (pri << 4);
        }
        if ((u8)kind == *p) {
            hi = (u8)kind >> 4;
            e = &D_800D6AA0[i];
            if (hi != (u8)e->kind >> 4) {
                return i;
            }
            if ((e->unk8 >= 3 && e->bank != gSndBank) || e->unk8 == 0) {
                return i;
            }
        }
        if (++i >= 9) {
            i = 0;
        }
    }
    return -1;
}
#else
INCLUDE_ASM("asm/nonmatchings/racesnd", Sfx_PickVoiceSlot);
#endif

s32 D_8005B440;
extern s32 D_8005B424;
extern s32 gNumRacers;
extern Strm D_800D6858;
extern BgSnd D_800D6BC0;

// Sound at race start: bank kinds for the nine slots of D_800D6AA0 (depending on the game mode and the player count),
// header buffers for slots without bit 8, start of background stream D_800D6858 from a random position, reset of the
// background sound; slots 5 (player sounds) and 8 are filled in advance as ready
// Звук на початку гонки: види банків для дев'яти слотів D_800D6AA0 (залежно від режиму гри й кількості гравців), буфери
// заголовків для слотів без біта 8, запуск фонового потоку D_800D6858 з випадкової позиції, скидання фонового звуку;
// слоти 5 (звуки гравців) і 8 заздалегідь заповнює як готові
void RaceSnd_Init(void) {
    s32 i;

    D_800D6C40[0] = 6;
    D_800D6C40[1] = 0;
    D_800D6C40[2] = 1;
    D_800D6C40[3] = 4;
    D_800D6C40[4] = 3;
    D_800D6C40[5] = 0xB;
    D_800D6C40[6] = 4;
    D_800D6C40[7] = 0xFF;
    D_800D6C40[8] = 0xF;
    if (gGameState->numPlayers == 2) {
        D_800D6C40[7] = 0x16;
        D_800D6C40[8] = 7;
    }
    if (gGameState->raceMode == 0x21) {
        D_800D6C40[1] = 7;
        D_800D6C40[2] = 7;
        D_800D6C40[3] = 7;
        D_800D6C40[6] = 7;
    }
    if ((gGameState->raceMode & 1) && gGameState->raceMode != 0x21) {
        D_800D6C40[6] = 0x17;
        if (gGameState->numPlayers == 1) {
            D_800D6C40[0] = 7;
        }
        if (gNumRacers >= 3 && gRacerTbl[2].state < 9) {
            D_800D6C40[2] = 0xFF;
        } else {
            D_800D6C40[1] = 0xFF;
        }
        if (gGameState->numPlayers == 1) {
            D_800D6C40[3] = 0xFF;
        }
    }
    for (i = 0; i < 9; i++) {
        if (!(D_800D6C40[i] & 8)) {
            D_800D6AA0[i].buf = Mem_Alloc(0x38, 0);
        }
        D_800D6AA0[i].kinds[0] = 0xFF;
        D_800D6AA0[i].kinds[1] = 0xFF;
    }
    if (D_800D6858.unk0 < 0) {
        return;
    }
    if (gGameState->raceMode == 0x21) {
        D_800D6858.pos = 0x23C000;
    } else {
        D_800D6858.pos = (((GetRCnt(0xF2000002) & 0xFF) * 133) >> 8) << 14;
    }
    Strm_QueueBlocks(&D_800D6858, 7, 0, 0);
    if ((gGameState->raceMode & 1) && gGameState->raceMode != 0x21) {
        if (D_800D6C40[2] == 0xFF) {
            D_800D6858.pos = 0x234000;
        } else {
            D_800D6858.pos = 0x238000;
        }
        Strm_QueueBlocks(&D_800D6858, 1, 0, 0);
    }
    D_800D6BC0.handle = 0;
    D_800D6BC0.until = 0;
    D_800D6BC0.pending = 1;
    D_800D6BC0.locked = 0;
    D_800D6BC0.lockUntil = 0;
    D_8005B424 = 0;
    D_800D6AA0[5].bank = gSndBank;
    D_800D6AA0[5].kind = 0xB;
    D_800D6AA0[5].unk8 = 2;
    D_800D6AA0[5].kinds[0] = 0xB;
    D_800D6AA0[5].kinds[1] = 0xB;
    D_800D6AA0[5].snds[0] = 0x58;
    D_800D6AA0[5].snds[1] = 0x59;
    D_800D6AA0[5].buf = NULL;
    if (D_800D6C40[8] == 0xF) {
        D_800D6AA0[8].bank = gSndBank;
        D_800D6AA0[8].kind = 7;
        D_800D6AA0[8].unk8 = 2;
        D_800D6AA0[8].kinds[0] = D_800D6C40[8];
        D_800D6AA0[8].kinds[1] = 0xFF;
        D_800D6AA0[8].snds[0] = 0x6C;
        D_800D6AA0[8].snds[1] = 0x6C;
        D_800D6AA0[8].buf = NULL;
    }
    D_8005B440 = 0;
}

#ifdef NON_MATCHING
// Sfx_PlayVoice draft (racesnd, 697 instructions): control flow, calls and the frame (all stack slots) match, 33 blocks
// of mismatches, mostly a shift of data addresses (the function is 3 instructions longer). Remaining: cand[0] for 2
// players — in the original a single insertion rereading p->unk1 in the numPlayers != 2 branch (GCC reduces the ternary
// operator to a copy of fl); the original reads o->unk43C before q->unkAC; the sign of the route.dir difference — via a
// temporary copy (move v1,a2 / negu / move a2,v1); the found check before the inner loop is one instruction earlier
// 2026-12-13 (wave 4): numPlayers != 2 first — 25 (of 26); r->unk43C->unk1, p->unk1 & 3, (u8), grp from p->unk1, fl =
// r->unk43C->unk1 before p — 25…31 (the original keeps p in a2 and rereads unk1)
// Чернетка Sfx_PlayVoice (racesnd, 697 інструкцій): потік керування, виклики й кадр (усі слоти стека) збігаються, 33
// блоки розбіжностей, переважно зсув адрес даних (функція на 3 інструкції довша).
// Лишилося: cand[0] для 2 гравців — в оригіналі одна вставка з перечитуванням p->unk1 у гілці numPlayers != 2
// (тернарний оператор GCC зводить до копії fl); o->unk43C оригінал читає до q->unkAC; знак різниці route.dir — через
// тимчасову копію (move v1,a2 / negu / move a2,v1); перевірка found перед внутрішнім циклом стоїть на одну інструкцію
// раніше
// 2026-12-13 (хвиля 4): numPlayers != 2 першим — 25 (з 26); r->unk43C->unk1, p->unk1 & 3, (u8), grp з p->unk1, fl =
// r->unk43C->unk1 до p — 25…31 (оригінал тримає p в a2 і перечитує unk1)
extern s32 D_8005B440;
extern u8 D_800D38B0[];
s32 Grid_FindNearest(void* p, s32 k);
s32 Racer_CanInteractRival(Racer* r, u8* o, s32 d);
void func_800B92C0(u8* p);
void HitHist_Push(s16* q, s32 a, Racer* e);
s32 Plane_SignedDist(u8* a, u8* b, u8* c);

// Racer hit history entry (from 0x3BC, 8 bytes each)
// Запис історії ударів гонщика (з 0x3BC, по 8 байтів)
typedef struct {
    /* 0x0 */ u16 id;
    /* 0x2 */ u8 pad2[6];
} HitHistRec;

// Voice line of racer id (bank D_800D6AA0) for each nearby player (force — without distance checks): chooses the line
// kind (cand: player — 6 or 7, opponent — by profile unk43C->unk1), searches for a bank with that kind starting from a
// random one, and plays it as a state-2 sound in a free entry of D_8005B410 (or as a one-shot via Sfx_PlayWorld). For
// an opponent also wakes a witness (HitHist_Push) and marks on the bike from which side the line sounded (bits 4 and 8
// in unk23C)
// Checked against asm 2026-12-14: logic matches.
// Голосова репліка гонщика id (банк D_800D6AA0) для кожного гравця поблизу (force — без перевірок відстані): вибирає
// вид репліки (cand: гравець — 6 або 7, суперник — за профілем unk43C->unk1), шукає банк із таким видом, починаючи з
// випадкового, і грає її як звук стану 2 у вільному записі D_8005B410 (або разово через Sfx_PlayWorld). Для суперника
// ще й будить свідка (HitHist_Push) і ставить мотоциклу ознаку, з якого боку прозвучала репліка (біти 4 і 8 у unk23C)
// Звірено з asm 2026-12-14: логіка збігається.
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
            if (r->unkAC >= gGameState->numPlayers && D_8005B40C[i].unk2C != 0 && r->listNext != 0) {
                continue;
            }
        }
        first = D_8005B40C[i].first;
        e = &D_8005B410[i][first];
        end = first + D_8005B40C[i].count;
        for (j = first; j < end; j++, e++) {
            if (e->owner == id && e->state < 3) {
                if (force == 0 && r->unkAC >= gGameState->numPlayers && r->listNext != 0) {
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
            if (r->listNext != 0 &&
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
            if (r->unkAC < gGameState->numPlayers || r->listNext == 0) {
                q = r->listNext != 0 ? r : r->unk358;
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
            if (r->listNext != 0) {
                if (o->route.key == r->route.key && ((o->route.key >> 16) == 0 || o->at.seg == r->at.seg)) {
                    d = o->at.unk10 - r->at.unk10;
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
#else
INCLUDE_ASM("asm/nonmatchings/racesnd", Sfx_PlayVoice);
#endif


// Starts the background sound of kind kind: 4 — from a separate bank if it is ready; 3 — once
// Запускає фоновий звук виду kind: 4 — з окремого банку, якщо він готовий; 3 — один раз
void Sfx_StartAmbient(s32 kind) {
    s32 id;
    s32 bank;
    SfxParams p;

    if (kind == 4) {
        if (D_800D6C40[6] != 0x17 || D_800D6AA0[6].unk8 != 2) {
            return;
        }
        id = 0;
        bank = D_800D6AA0[6].bank;
        D_800D6BC0.kind = 6;
        D_800D6AA0[6].unk8 = 3;
        D_800D6C40[6] = kind;
    } else {
        id = kind;
        bank = D_8005B3FC;
        D_800D6BC0.kind = -1;
    }
    if (kind == 3 && D_800D6BC0.locked != 0) {
        return;
    }
    if (D_800D6BC0.pending) {
        if (D_800D6BC0.handle) {
            Sfx_Stop(D_800D6BC0.handle);
        }
        p.pan = 0x40;
        p.pitch = -1;
        p.vol = (D_800D6C00[3] * 127) >> 7;
        D_800D6BC0.handle = Sfx_Play(bank, id, 1, 1, &p);
        D_800D6BC0.until = gGameState->frame + 1500;
        D_800D6BC0.pending = 0;
    }
    if (kind == 3) {
        D_800D6BC0.locked = 1;
        D_800D6BC0.lockUntil = gGameState->frame + 9000;
        D_800D6BC0.pending = 1;
    }
}

s32 D_8005B424;
extern u32 D_800D6C40[];
extern Strm D_800D6858;

// a and b (the numbers of two racers passed by ovl_g) are not read by the function
// a і b (номери двох гонщиків, яких передає ovl_g) функція не читає
void func_8001B3C8(s32 a, s32 b) {
    if (gGameState->numPlayers < 2 && !(gGameState->raceMode & 1)) {
        D_800D6C40[0] = 7;
        D_800D6858.pos = 0x230000;
        Strm_QueueBlocks(&D_800D6858, 1, 1, 0);
        D_8005B424 = 1;
        D_800D6AA0[0].unk8 = 4;
    }
}

void func_8001B44C(s32 a, s32 b, Unk1B44C* c, s32 d) {
    if (d) {
        Sfx_PlayWorld(a, b, *c->unk60 - 400 == 30 ? 0x68 : 0x67, gSndBank);
    }
}
