#include "common.h"
#include "game.h"
#include "main.h"
#include "prim2d.h"
#include "cddir.h"

// Starts the memory card driver
// Запускає драйвер карти пам'яті
void MemCard_Init(void) {
    DisableInterrupts();
    InitCARD(0);
    _card_auto(0);
    StartCARD();
    _bu_init();
    EnableInterrupts();
    ChangeClearPAD(0);
}

// Stops the memory card driver
// Зупиняє драйвер карти пам'яті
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
    gGameState->warmUp = 1;
    gGameState->raceMode = 0x22;
    gGameState->course = 4;
    gGameState->unk38 = gGameState->qualified = gGameState->difficulty = gGameState->rankTier = gGameState->stallTime =
        gGameState->stallOver = gGameState->stall = gGameState->time = 0;
    gGameState->numPlayers = 1;
    gGameState->playerBike[1] = 9;
    gGameState->raceFlags = 3;
    gGameState->arrestQuota = 3;
    gGameState->unk5C = gGameState->unk58 = gGameState->playerBike[0] = 0;
    gGameState->unk60 = 1;
    gGameState->rival = 1;
    gGameState->timeLimit = 0x78;
}

// Starts all modules; the first mode is the menu
// Запускає всі модулі; перший режим — меню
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
    Pad_Start();
    Snd_SysInit();
    Frame_InstallVSync();
    File_SetDataDir(gDataDir);
    Sfx_Pause(1);
    Tick_Install();
    Stream_Init();
}

// Loads overlay id (OVL_*) at addr, repeating until it succeeds
// Завантажує оверлей id (OVL_*) за адресою addr, повторюючи до успіху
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

// Last preparations before the first frame: model instances and animations, distances, collision grid, sounds
// Останні приготування перед першим кадром: екземпляри моделей та анімації, відстані, сітка зіткнень, звуки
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
        if (gAnimSets[0] != 0) {
            ModelInst_SetAnimSet(v, gAnimSets[0]);
        }
        Racer_PlayAnim((model->id & 1) ? 4 : 6, model, 1);
        if (racer->active != 0) {
            Obj_UpdateSection(racer);
            Obj_UpdateBox(racer);
        } else {
            Racer_OnVisibleChange(racer, 1);
        }
        if ((racer->state >= 6 && racer->state <= 8) || (racer->state >= 15 && racer->state <= 17)) {
            model = racer->partner->model;
            v = InstPool_Alloc(&gInstPool, model);
            model->inst = v;
            if (gAnimSets[6] != 0) {
                ModelInst_SetAnimSet(v, gAnimSets[6]);
            }
            if (model->modelBits & 0x20) {
                Racer_PlayAnim(0x4D, model, 1);
            }
        }
        racer = (Racer*)((u8*)racer + list->stride);
    }
    Coll_Init();
    Coll_Step(0);
    SlotQueues_Rebuild();
    Triggers_CheckAll();
    if (!(gGameState->raceMode & 1)) {
        Racers_StartHits(1);
    }
    if (gDemoMode != 0) {
        gPlayer1Racer->input |= 0x8000000;
        Racer_SelectBikeSpec(0);
    }
#ifdef PC_PORT
    // RRJ_AUTOPILOT (tests): the game's AI rides player 1's bike, as in the demo above
    // RRJ_AUTOPILOT (тести): мотоцикл гравця 1 веде ШІ гри, як у демо вище
    if (Port_Autopilot()) {
        gPlayer1Racer->input |= 0x8000000;
    }
#endif
    EngineSnd_InitPlayers();
    if (gGameState->numPlayers == 1) {
        while (gMusicStrm.state == 2) {
            Blk_ProcessNew();
            Music_Step();
        }
    } else {
        CountdownSfx_Start2P();
    }
    RaceSnd_Init();
    if (gDemoMode != 0) {
        Sfx_Pause(0);
    }
}

// The player loop is a for (GCC itself puts the check before the do-while and does not reread gGameState),
// Hud_DrawFrame takes no argument.
// After switching to pause the fields are written directly through gGameState (not through gs): then gs stays in a0.
// Цикл гравців — for (GCC сам ставить перевірку перед do-while і не перечитує gGameState), Hud_DrawFrame — без
// аргументу.
// Після переходу в паузу поля пишуться прямо через gGameState (не через gs): тоді gs лишається в a0.
extern s32 gCopStartFlags;
extern s32 gHazardsActive;

// One frame of the race: streams (a late one pauses the game, mode 4), the world step, animation, the view of each
// player, the HUD, then results or the pause menu
// Один кадр гонки: потоки (запізнілий призупиняє гру, режим 4), крок світу, анімація, вигляд кожного гравця, HUD, тоді
// результати або меню паузи
void Race_Frame(void) {
    GameState* gs;
    u32 i;
    DrawBuffer* db;
    s8 mode;

    Race_StepStreams();
    gs = gGameState;
    if (gs->stall != 0) {
        if (gDemoMode != 0) {
            gs->mode = 2;
            gGameState->stall = 0;
            goto update;
        }
        if (gs->mode == 4) {
            goto update;
        }
        gs->resumeMode = gs->mode;
        gGameState->mode = 4;
        gGameState->stallOver = 0;
        gGameState->stallTime = gGameState->time;
        Sfx_Pause(1);
        SpuStrm_Pause(1);
    } else {
        if (gs->mode != 4) {
            goto update;
        }
        gs->stallOver = 1;
        if (gs->resumeMode == 1) {
            gs->mode = 3;
            Sfx_Pause(1);
            SpuStrm_Pause(1);
        } else {
            gs->mode = gs->resumeMode;
            Sfx_Pause(gGameState->resumeMode == 3);
            SpuStrm_Pause(gGameState->resumeMode == 3);
        }
    }

update:
    if (gGameState->mode == 1) {
        Race_StepFrame();
        Objs_UpdateDistances();
    }
    AnimSfx_PlayDue(&gInstPool);
    if (gGameState->mode == 1 || gCountdown > 0) {
        gGameState->savedSp = GetSp();
        SetSp(0x1F8003E4);
        InstPool_Step(&gInstPool);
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
        Camera_SetupFrame(i);
        VisibleList_Clear();
        if (gRacers[i]->id < gGameState->numPlayers && gRacerProfiles[i].place == 0xFF) {
            ObjNode_AddKind7(gRacers[i], 3, 600, 0);
        }
        Objs_CullForView(i);
        PtxGrp_Prepare(i);
        Frame_BeginPlayer(i);
        if (gHazardsActive != 0) {
            Hazards_PrepareDraw(i);
        }
        Ptx_DrawPlayer(i);
        Hud_DrawOt(i);
        if (gSunFlare.visible[i] != 0) {
            SunFlare_ReadVram(i, gFrameOrigin);
        }
    }

    SetGeomOffset(0xC0, 0x78);
    Race_FrameStub();
    SetDrawTPage(&gFrameTpage, 1, 1, 0);
    db = gDrawBuf;
    gFrameTpage.tag = db->ot[0] | 0x1000000;
    db->ot[0] = (u32)&gFrameTpage & 0xFFFFFF;
    Prim_AddDrArea(gFrameOrigin->x, gFrameOrigin->y, 0x180, 0xF0, 0, 0, db->ot);
#ifdef PC_PORT
    Port_HudBegin(gGameState->numPlayers == 1); // the HUD in a wide frame (one player) / HUD у широкому кадрі (один гравець)
#endif
    Hud_DrawFrame();
#ifdef PC_PORT
    Port_HudEnd();
#endif
    Hud_FrameStub();
    mode = gGameState->mode;
    if (mode == 6) {
        if ((gGameState->raceMode & 1) && gCopStartFlags != 0) {
            gCopStartFlags = 0;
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
    DrawOTag(gDrawBuf->ot);
    Frame_ClearFlip();
    Sfx_Frame();
}

// Stops all modules
// Зупиняє всі модулі
void Game_Shutdown(void) {
    Vlc_Free();
    MemCard_Stop();
    Snd_SysQuit();
    Stream_Shutdown(2);
    Sys_Shutdown();
}

// Table of 4 words in rodata of TU game; the code reads only the first word (overlay load address)
// Таблиця з 4 слів у rodata TU game; код читає лише перше слово (адресу завантаження оверлеїв)

// The game: the menu overlay, then the loader and race overlays, again and again until mode 0
// Гра: оверлей меню, тоді оверлеї завантажувача й гонки, знову й знову, доки режим не 0
s32 main(void) {
    Exc_SaveGp();
    Heap_InitDefault();
    Game_Init();
    RsqrtTbl_Init();
    if (gGameState->mode == 2) {
        Overlay_Load(OVL_F, gOverlayArea);
        Menu_RunFirst();
    }
    while (gGameState->mode != 0) {
        if (gGameState->mode == 2) {
            Overlay_Load(OVL_F, gOverlayArea);
            LoadBar_Finish();
            Menu_RunAfterRace();
        }
        Overlay_Load(OVL_I, gOverlayArea);
        Globals_Load(); // Globals_Load
        do {
            Race_Load();
            Overlay_Load(OVL_G, gOverlayArea);
            Snd_ResetVoices();
            if (gGameState->numPlayers == 1) {
                Music_Start();
                SpuStrm_Pause(0);
            }
            Race_Start();
            LoadBar_Finish();
            while (gGameState->mode != 0 && gGameState->mode != 2 && gGameState->mode != 5) {
                Pad_Frame();
                PORT_TRACE_MODE("Pad_Frame");
                if (gGameState->warmUp != 0) {
                    gCrashEndDelay = 0x50000;
                    gVisibleCount[1] = 0;
                    gVisibleCount[0] = 0;
                    Race_StepWorld(0x446);
                    Camera_Step(&gPlayers[0], 0x446);
                    if (gGameState->numPlayers >= 2) {
                        Camera_Step(&gPlayers[1], 0x446);
                    }
                    Objs_UpdateDistances();
                    InstPool_Step(&gInstPool);
                    gGameState->warmUp = 0;
                } else {
                    Frame_Tick();
                }
                PORT_TRACE_MODE("Frame_Tick");
                Race_Frame();
                PORT_TRACE_MODE("Race_Frame");
                if (gGameState->pauseRequest != 0) {
                    gGameState->mode = 3;
                    gGameState->pauseRequest = 0;
                    Sfx_Pause(1);
                    SpuStrm_Pause(1);
                }
            }
            Frame_WaitFlip();
            Race_CloseStreams();
            Overlay_Load(OVL_I, gOverlayArea);
            Race_Unload();
            if (gGameState->mode != 5) {
                break;
            }
            Career_RestoreRecs();
        } while (gGameState->mode == 5);
    }
    Game_Shutdown();
    return 0;
}

// Frame step: clamps dtRaw to 30, stores gs->dt, computes step t = dt * 218 and updates all players (remembers the
// previous position; for players with flag 0x100 — check Camera_Collide).
// t is computed from gs->dt, not from dt: cse replaces the field read with a copy, hence move a0,a1 in the original
// Крок кадру: обмежує dtRaw до 30, зберігає gs->dt, рахує крок t = dt * 218 і оновлює всіх гравців (запам'ятовує
// попередню позицію; для гравців з прапорцем 0x100 — перевірка Camera_Collide).
// t рахується з gs->dt, а не з dt: читання поля cse замінює копією, звідси move a0,a1 в оригіналі
void Race_StepFrame(void) {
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
        Race_StepWorld(t);
        for (i = 0; i < gGameState->numPlayers; i++) {
            p = &gPlayers[i];
            p->prevPos[0] = *(s32*)&p->pos.x;
            p->prevPos[1] = *(s32*)&p->pos.y;
            p->prevPos[2] = *(s32*)&p->pos.z;
            Camera_Step(p, t);
            if ((p->flags & 0x100) && Camera_Collide(p)) {
                Cam_UpdateAim(p);
            }
        }
    } else {
        gs->dt = 0;
    }
}

extern s32 gNumPassengers;

// Resets marked (resetMark < 0) objects of both arrays to their initial position
// Скидає позначені (resetMark < 0) об'єкти обох масивів у початкову позицію
void Objs_ResetMarked(void) {
    Passenger* p;
    Passenger* end;
    Kind2Obj* q;
    Kind2Obj* qend;

    p = gPassengers;
    end = p + gNumPassengers;
    for (; p < end; p++) {
        if (p->resetMark < 0) {
            p->speed = 0;
            p->x = p->pos[0] << 10;
            p->z = p->pos[2] << 10;
            p->moveFlags |= 2;
        }
        p->resetMark = 0;
    }
    if (gPoolObj23C.items != NULL) {
        qend = gPoolObj23C.items + 4;
        for (q = gPoolObj23C.items; q < qend; q++) {
            if (q->resetMark < 0) {
                if (!(q->unk184 & 1)) {
                    q->unkB8 = q->unkC << 10;
                    q->unkC0 = q->unk14 << 10;
                }
                q->unk238 |= 2;
            }
            q->resetMark = 0;
        }
    }
}

