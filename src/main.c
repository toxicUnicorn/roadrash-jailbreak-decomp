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

#ifdef NON_MATCHING
// 9/33 differing (2 structural): the original loads 1 for 0x30/0x60/0x6 into a0 early (after li 4), but leaves the
// numPlayers store itself after unk38. Here numPlayers = 1 right after course gives an early li a0, but the store also
// comes early. In the source order (22/33) GCC hoists these stores with li v1,1 above the zero stores. A shared
// variable n = 1 also folds unk3; permuter (5 min) gave only new_var hacks (best 120).
// Trying 5832 orders of the three stores of 1 and chains a = b = 1 (2026-10-30) gave nothing better than this.
// 2026-12-13: local GameState* gs (same code), s32 n = 1 for the three stores — the stores stay in place, but n also
// takes unk3 (li a0 at the start); n = 1 after unk3 folds into a constant; trying the numPlayers position with gs — the
// current one is the best
// 9/33 розбіжних (2 структурні): оригінал завантажує 1 для 0x30/0x60/0x6 в a0 рано (після li 4), а сам запис numPlayers
// лишає після unk38. Тут numPlayers = 1 одразу після course дає ранній li a0, але й запис іде рано. У вихідному порядку
// (22/33) GCC піднімає ці збереження з li v1,1 над записами нулів. Спільна змінна n = 1 згортає й unk3; permuter (5 хв)
// дав лише new_var-хаки (найкраще 120).
// Перебір 5832 порядків трьох записів 1 і ланцюжків a = b = 1 (2026-10-30) кращого за цей не дав.
// 2026-12-13: локальний GameState* gs (той самий код), s32 n = 1 для трьох записів — записи стоять на місці, але n
// забирає й unk3 (li a0 на початку); n = 1 після unk3 згортається в сталу; перебір позицій numPlayers із gs — поточна
// найкраща
extern GameState gGameStateData;

// 2026-12-13 (wave 7): sched dump: sched1 does not change the order, sched2 reorders the stores (reverse list, equal
// priorities — by LUID). In the original li a0,1 is early, and sw a0,0x30 is between unk38 and unk48[0]. Trying the
// numPlayers position (with 1 and with n = 1 + numPlayers = n, n in three stores) — 2 (qd with alignment), nothing
// better than the current: GCC substitutes n = 1 as a constant near its first use
// Checked against asm 2026-12-14: the logic matches.
// 2026-12-13 (хвиля 7): дамп sched: sched1 порядок не міняє, записи переставляє sched2 (зворотний список, рівні
// пріоритети — за LUID). В оригіналі li a0,1 рано, а sw a0,0x30 — між unk38 і unk48[0]. Перебір позиції numPlayers (з 1
// і з n = 1 + numPlayers = n, n у трьох записах) — 2 (qd з вирівнюванням), кращого за поточний варіант немає: n = 1
// GCC підставляє сталою біля першого використання
// Звірено з asm 2026-12-14: логіка збігається.
void GameState_Init(void) {
    gGameState = &gGameStateData;
    gGameState->unk3 = 1;
    gGameState->raceMode = 0x22;
    gGameState->course = 4;
    gGameState->numPlayers = 1;
    gGameState->unk48[1] = 9;
    gGameState->raceFlags = 3;
    gGameState->arrestQuota = 3;
    gGameState->unkC = 0;
    gGameState->unk28 = 0;
    gGameState->unk2A = 0;
    gGameState->unk2C = 0;
    gGameState->rankTier = 0;
    gGameState->difficulty = 0;
    gGameState->qualified = 0;
    gGameState->unk38 = 0;
    gGameState->unk48[0] = 0;
    gGameState->unk58 = 0;
    gGameState->unk5C = 0;
    gGameState->unk60 = 1;
    gGameState->rival = 1;
    gGameState->unk8 = 0x78;
}
#else
INCLUDE_ASM("asm/nonmatchings/main", GameState_Init);
#endif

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

