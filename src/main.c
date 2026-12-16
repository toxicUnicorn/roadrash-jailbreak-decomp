#include "common.h"
#include "game.h"
#include "main.h"
#include "prim2d.h"
#include "cddir.h"

void MemCard_Init(void) {
    DisableInterrupts();
    InitCARD(0);
    _card_auto(0);
    StartCARD();
    _bu_init();
    EnableInterrupts();
    ChangeClearPAD(0);
}

void MemCard_Stop(void) {
    DisableInterrupts();
    StopCARD();
    EnableInterrupts();
}

extern GameState gGameStateData;

// Default game state. The zero stores are two chained assignments: only that order of stores matches the original.
// Типовий стан гри. Записи нулів — два ланцюгові присвоєння: лише такий порядок записів збігається з оригіналом.
void GameState_Init(void) {
    gGameState = &gGameStateData;
    gGameState->unk3 = 1;
    gGameState->raceMode = 0x22;
    gGameState->course = 4;
    gGameState->unk38 = gGameState->qualified = gGameState->difficulty = gGameState->rankTier = gGameState->unk2C =
        gGameState->unk2A = gGameState->unk28 = gGameState->unkC = 0;
    gGameState->numPlayers = 1;
    gGameState->unk48[1] = 9;
    gGameState->raceFlags = 3;
    gGameState->arrestQuota = 3;
    gGameState->unk5C = gGameState->unk58 = gGameState->unk48[0] = 0;
    gGameState->unk60 = 1;
    gGameState->rival = 1;
    gGameState->unk8 = 0x78;
}

void Game_Init(void) {
    GameState_Init();
    gGameState->mode = 2;
    Disp_Init();
    if (File_Init(0, 0, gFileDevices) < 0) {
        printf("Error; on File_Init.\n");
    }
    gFileDevice = 0;
    Views_Reload();
    Sys_Init(0, 0);
    LoadBar_LoadPreload();
    if (gGameState->mode == 2) {
        Sfx_Pause(0);
    }
    MemCard_Init();
    func_8001C590();
    Snd_SysInit();
    func_8001BDB0();
    File_SetDataDir(gDataDir);
    Sfx_Pause(1);
    Tick_Install();
    func_800229B0();
}

void Overlay_Load(s32 id, void* addr) {
    char path[0x80];
    s32 size;
    char* name;

    switch (id) {
        case OVL_I:
            name = "rashcdi.bin";
            gLoadedOverlays = 1;
            break;
        case OVL_G:
            name = "rashcdg.bin";
            gLoadedOverlays = 1;
            break;
        case OVL_R:
            name = "rashcdr.bin";
            break;
        case OVL_F:
            name = "rashcdf.bin";
            gLoadedOverlays = 1;
            break;
        default:
            return;
    }
    sprintf(path, gPathFmt, name);
    while (File_ReadFileDeviceToBuf(path, gFileDevice, addr, &size) < 0) {
        printf("Failed loading overlay, retrying %s at address %x (size %ld)\n", path, addr, size);
    }
    DisableInterrupts();
    FlushCache();
    EnableInterrupts();
    gLoadedOverlays |= id;
}

INCLUDE_RODATA("rodata/main", D_800107CC);

void Race_Start(void) {
    RacerList* list = gRacerList;
    s32 i = *list->lastIndex;
    Racer* racer = list->first;
    Racer* model;
    ModelInst* v;

    for (; i >= 0; i--) {
        model = racer->model;
        v = InstPool_Alloc(&gInstPool, model);
        model->inst = v;
        if (D_800CE190[0] != 0) {
            func_80012858(v, D_800CE190[0]);
        }
        func_800C4550((model->unkAC & 1) ? 4 : 6, model, 1);
        if (racer->unk140 != 0) {
            func_8008B99C(racer);
            func_8008BA18(racer);
        } else {
            func_80093F94(racer, 1);
        }
        if ((racer->state >= 6 && racer->state <= 8) || (racer->state >= 15 && racer->state <= 17)) {
            model = racer->unk358->model;
            v = InstPool_Alloc(&gInstPool, model);
            model->inst = v;
            if (D_800CE190[6] != 0) {
                func_80012858(v, D_800CE190[6]);
            }
            if (model->unk23C & 0x20) {
                func_800C4550(0x4D, model, 1);
            }
        }
        racer = (Racer*)((u8*)racer + list->stride);
    }
    func_800A41EC();
    Coll_Step(0);
    func_8008D89C();
    func_8009C308();
    if (!(gGameState->raceMode & 1)) {
        func_800901A8(1);
    }
    if (D_8005B220 != 0) {
        gPlayer1Racer->unk230 |= 0x8000000;
        func_80012764(0);
    }
#ifdef PC_PORT
    // RRJ_AUTOPILOT (tests): the game's AI rides player 1's bike, as in the demo above
    // RRJ_AUTOPILOT (тести): мотоцикл гравця 1 веде ШІ гри, як у демо вище
    if (Port_Autopilot()) {
        gPlayer1Racer->unk230 |= 0x8000000;
    }
#endif
    EngineSnd_InitPlayers();
    if (gGameState->numPlayers == 1) {
        while (D_800CD670.unk24 == 2) {
            Blk_ProcessNew();
            Music_Step();
        }
    } else {
        func_800164B4();
    }
    RaceSnd_Init();
    if (D_8005B220 != 0) {
        Sfx_Pause(0);
    }
}

// The player loop is a for (GCC itself puts the check before the do-while and does not reread gGameState),
// Hud_DrawFrame takes no argument.
// After switching to pause the fields are written directly through gGameState (not through gs): then gs stays in a0.
// Цикл гравців — for (GCC сам ставить перевірку перед do-while і не перечитує gGameState), Hud_DrawFrame — без
// аргументу.
// Після переходу в паузу поля пишуться прямо через gGameState (не через gs): тоді gs лишається в a0.
extern s32 D_8005AD48;
extern s32 gHazardsActive;

void Race_Frame(void) {
    GameState* gs;
    u32 i;
    DrawBuffer* db;
    s8 mode;

    func_8002305C();
    gs = gGameState;
    if (gs->unk28 != 0) {
        if (D_8005B220 != 0) {
            gs->mode = 2;
            gGameState->unk28 = 0;
            goto update;
        }
        if (gs->mode == 4) {
            goto update;
        }
        gs->unk1 = gs->mode;
        gGameState->mode = 4;
        gGameState->unk2A = 0;
        gGameState->unk2C = gGameState->unkC;
        Sfx_Pause(1);
        SpuStrm_Pause(1);
    } else {
        if (gs->mode != 4) {
            goto update;
        }
        gs->unk2A = 1;
        if (gs->unk1 == 1) {
            gs->mode = 3;
            Sfx_Pause(1);
            SpuStrm_Pause(1);
        } else {
            gs->mode = gs->unk1;
            Sfx_Pause(gGameState->unk1 == 3);
            SpuStrm_Pause(gGameState->unk1 == 3);
        }
    }

update:
    if (gGameState->mode == 1) {
        func_80012524();
        func_8008CFDC();
    }
    AnimSfx_PlayDue(&gInstPool);
    if (gGameState->mode == 1 || D_8005B230 > 0) {
        gGameState->savedSp = GetSp();
        SetSp(0x1F8003E4);
        func_8005E1D8(&gInstPool);
        SetSp(gGameState->savedSp);
        Objs_ResetMarked();
    }

    Frame_SwapBuffers();
    for (i = 0; i < gGameState->numPlayers; i++) {
        if (gGameState->numPlayers == 2) {
            SetGeomOffset(gCurLayout->viewport[i].x + (gCurLayout->viewport[i].w >> 1) + gCurLayout->offset[i].x,
                          gCurLayout->viewport[i].y + (gCurLayout->viewport[i].h >> 1) + gCurLayout->offset[i].y);
            if (gGameState->raceMode != 0x18) {
                Racer* racer = gRacers[i];
                if (racer->flag11) {
                    racer->flag11 ^= 1;
                    racer->model->flag11 ^= 1;
                    racer = gRacers[i ^ 1];
                    racer->flag11 ^= 1;
                    racer->model->flag11 ^= 1;
                }
            }
        }
        func_8002F2E8(i);
        func_800674C8();
        if (gRacers[i]->unkAC < gGameState->numPlayers && D_800D5758[i].unk27 == 0xFF) {
            ObjNode_AddKind7(gRacers[i], 3, 600, 0);
        }
        func_8008D56C(i);
        func_800358C0(i);
        Frame_BeginPlayer(i);
        if (gHazardsActive != 0) {
            func_800A2138(i);
        }
        Ptx_DrawPlayer(i);
        Hud_DrawOt(i);
        if (gSunFlare.visible[i] != 0) {
            SunFlare_ReadVram(i, D_800CD660);
        }
    }

    SetGeomOffset(0xC0, 0x78);
    func_8001E084();
    SetDrawTPage(&D_800CD668, 1, 1, 0);
    db = D_8005B5AC;
    D_800CD668.tag = db->ot[0] | 0x1000000;
    db->ot[0] = (u32)&D_800CD668 & 0xFFFFFF;
    Prim_AddDrArea(D_800CD660->x, D_800CD660->y, 0x180, 0xF0, 0, 0, db->ot);
#ifdef PC_PORT
    Port_HudBegin(gGameState->numPlayers == 1); // the HUD in a wide frame (one player) / HUD у широкому кадрі (один гравець)
#endif
    Hud_DrawFrame();
#ifdef PC_PORT
    Port_HudEnd();
#endif
    func_8002CA5C();
    mode = gGameState->mode;
    if (mode == 6) {
        if ((gGameState->raceMode & 1) && D_8005AD48 != 0) {
            D_8005AD48 = 0;
        }
#ifdef PC_PORT
        Port_HudBegin(2); // the results panel in a wide frame: to the centre / панель результатів у широкому кадрі: до центру
#endif
        Results_Frame();
    } else if (mode == 3 || mode == 4) {
#ifdef PC_PORT
        Port_HudBegin(2); // the pause menu in a wide frame: to the centre / меню паузи в широкому кадрі: до центру
#endif
        PauseMenu_Frame();
    }
#ifdef PC_PORT
    Port_HudEnd();
#endif
    DrawOTag(D_8005B5AC->ot);
    Frame_ClearFlip();
    Sfx_Frame();
}

void Game_Shutdown(void) {
    Vlc_Free();
    MemCard_Stop();
    Snd_SysQuit();
    func_800229F4(2);
    Sys_Shutdown();
}

// Table of 4 words in rodata of TU game; the code reads only the first word (overlay load address)
// Таблиця з 4 слів у rodata TU game; код читає лише перше слово (адресу завантаження оверлеїв)

s32 main(void) {
    Exc_SaveGp();
    Heap_InitDefault();
    Game_Init();
    RsqrtTbl_Init();
    if (gGameState->mode == 2) {
        Overlay_Load(OVL_F, gOverlayArea);
        func_8007FEDC();
    }
    while (gGameState->mode != 0) {
        if (gGameState->mode == 2) {
            Overlay_Load(OVL_F, gOverlayArea);
            LoadBar_Finish();
            func_8007FF4C();
        }
        Overlay_Load(OVL_I, gOverlayArea);
        Globals_Load(); // Globals_Load
        do {
            func_80063B90();
            Overlay_Load(OVL_G, gOverlayArea);
            Snd_ResetVoices();
            if (gGameState->numPlayers == 1) {
                func_800247A0();
                SpuStrm_Pause(0);
            }
            Race_Start();
            LoadBar_Finish();
            while (gGameState->mode != 0 && gGameState->mode != 2 && gGameState->mode != 5) {
                Pad_Frame();
                PORT_TRACE_MODE("Pad_Frame");
                if (gGameState->unk3 != 0) {
                    D_8005B228 = 0x50000;
                    gVisibleCount[1] = 0;
                    gVisibleCount[0] = 0;
                    func_8008AB00(0x446);
                    Camera_Step(&gPlayers[0], 0x446);
                    if (gGameState->numPlayers >= 2) {
                        Camera_Step(&gPlayers[1], 0x446);
                    }
                    func_8008CFDC();
                    func_8005E1D8(&gInstPool);
                    gGameState->unk3 = 0;
                } else {
                    Frame_Tick();
                }
                PORT_TRACE_MODE("Frame_Tick");
                Race_Frame();
                PORT_TRACE_MODE("Race_Frame");
                if (gGameState->unk2 != 0) {
                    gGameState->mode = 3;
                    gGameState->unk2 = 0;
                    Sfx_Pause(1);
                    SpuStrm_Pause(1);
                }
            }
            Frame_WaitFlip();
            func_80022FC0();
            Overlay_Load(OVL_I, gOverlayArea);
            func_80063A20();
            if (gGameState->mode != 5) {
                break;
            }
            func_80063FA0();
        } while (gGameState->mode == 5);
    }
    Game_Shutdown();
    return 0;
}

// Frame step: clamps dtRaw to 30, stores gs->dt, computes step t = dt * 218 and updates all players (remembers the
// previous position; for players with flag 0x100 — check func_800A421C).
// t is computed from gs->dt, not from dt: cse replaces the field read with a copy, hence move a0,a1 in the original
// Крок кадру: обмежує dtRaw до 30, зберігає gs->dt, рахує крок t = dt * 218 і оновлює всіх гравців (запам'ятовує
// попередню позицію; для гравців з прапорцем 0x100 — перевірка func_800A421C).
// t рахується з gs->dt, а не з dt: читання поля cse замінює копією, звідси move a0,a1 в оригіналі
void func_80012524(void) {
    s32 dt;
    s32 t;
    u32 i;
    Player* p;
    GameState* gs;

    gs = gGameState;
    dt = gs->dtRaw;
    if (dt != 0) {
        if (dt >= 31) {
            dt = 30;
        }
        gs->dt = dt;
        gPlayerAtRouteEnd = 0;
        gs->frame += dt;
        t = gs->dt * 218;
        func_8008AB00(t);
        for (i = 0; i < gGameState->numPlayers; i++) {
            p = &gPlayers[i];
            p->prevPos[0] = *(s32*)&p->pos.x;
            p->prevPos[1] = *(s32*)&p->pos.y;
            p->prevPos[2] = *(s32*)&p->pos.z;
            Camera_Step(p, t);
            if ((p->flags & 0x100) && func_800A421C(p)) {
                Cam_UpdateAim(p);
            }
        }
    } else {
        gs->dt = 0;
    }
}

extern s32 gNumPassengers;

// Resets marked (unk223 < 0) objects of both arrays to their initial position
// Скидає позначені (unk223 < 0) об'єкти обох масивів у початкову позицію
void Objs_ResetMarked(void) {
    Passenger* p;
    Passenger* end;
    Obj23C* q;
    Obj23C* qend;

    p = gPassengers;
    end = p + gNumPassengers;
    for (; p < end; p++) {
        if (p->unk223 < 0) {
            p->speed = 0;
            p->x = p->pos[0] << 10;
            p->z = p->pos[2] << 10;
            p->unk228 |= 2;
        }
        p->unk223 = 0;
    }
    if (gPoolObj23C.items != NULL) {
        qend = gPoolObj23C.items + 4;
        for (q = gPoolObj23C.items; q < qend; q++) {
            if (q->unk223 < 0) {
                if (!(q->unk184 & 1)) {
                    q->unkB8 = q->unkC << 10;
                    q->unkC0 = q->unk14 << 10;
                }
                q->unk238 |= 2;
            }
            q->unk223 = 0;
        }
    }
}

