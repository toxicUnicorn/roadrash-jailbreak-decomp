#ifndef MAIN_H
#define MAIN_H

#include "game.h"
#include "heap.h"
#include "file.h"

// Main EXE global variables
// Глобальні змінні головного EXE
extern GameState* P32 gGameState;
extern InstPool gInstPool;
extern s32 gFileDevice;
extern u8 gFileDevices[];
extern u8 gDataDir[];
extern s32 gLoadedOverlays;
extern char gPathFmt[];
extern RacerList gRacerList[]; // object group lists (group = id >> 5; 0 — racers) / списки груп об'єктів (група = id >> 5; 0 — гонщики)
extern s32 D_800CE190[];
extern ModelSet gModelSets[50];
extern s32 D_8005B220;
extern Racer* P32 gPlayer1Racer; // first player's racer (also gRacers[0]); see Racers_AnyNegScore / гонщик першого гравця (він же gRacers[0]); див. Racers_AnyNegScore
extern UnkCD670 D_800CD670;
extern s32 D_8005B228;
extern s16 gVisibleCount[2];
extern Player gPlayers[];
extern void* P32 gOverlayArea;
extern s32 D_8005B230;
extern s32 D_8005B280;
extern Racer* P32 gRacers[2]; // one per player / по одному на гравця
extern SplitLayout* P32 gCurLayout;
extern Unk48 D_800D5758[];
extern SunFlare gSunFlare;
extern Point16* P32 D_800CD660;
extern DR_TPAGE D_800CD668;
extern DrawBuffer* P32 D_8005B5AC;
extern PlayerRec gPlayerRecs[]; // player entries (6 × 0x24 bytes) / записи гравців (6 × 0x24 байти)
extern s32 D_8005B254;
extern s32 D_800D86F0[]; // [0] value, [1] limit, [6] bit mask / [0] значення, [1] межа, [6] бітова маска
extern struct Path138* P32 gHazardPathBuf; // obstacle path entries per race (6 of 0x138 bytes) / записи шляхів перешкод на гонку (6 по 0x138 байтів)

// Main EXE and PsyQ functions
// Функції головного EXE та PsyQ
void DisableInterrupts(void);
void InitCARD(int);
void _card_auto(int);
void StartCARD(void);
void _bu_init(void);
void EnableInterrupts(void);
void ChangeClearPAD(int);
void StopCARD(void);
void GameState_Init(void);
void Disp_Init(void);
int printf(const char*, ...);
void Views_Reload(void);
s32 Sys_Init(s32, s32);
void LoadBar_LoadPreload(void);
void Sfx_Pause(s32);
void MemCard_Init(void);
void func_8001C590(void);
void Snd_SysInit(void);
void func_8001BDB0(void);
void Tick_Install(void);
void func_800229B0(void);
int sprintf(char*, const char*, ...);
void FlushCache(void);
ModelInst* InstPool_Alloc(InstPool* pool, Racer* model);
void func_80012858(ModelInst* inst, s32 arg1);
s32 func_800C4550(s32, Racer*, s32);
s32 func_8008B99C(Racer*);
void func_8008BA18(Racer*);
void func_80093F94(Racer*, s32);
void func_800A41EC(void);
void Coll_Step(s32);
void func_8008D89C(void);
void func_8009C308(void);
void func_800901A8(s32);
void func_80012764(s32);
void EngineSnd_InitPlayers(void);
void Blk_ProcessNew(void);
void Music_Step(void);
void func_800164B4(void);
void RaceSnd_Init(void);
void Vlc_Free(void);
void Snd_SysQuit(void);
s32 func_800229F4(s32);
void Sys_Shutdown(void);
void Exc_SaveGp(void);
void Game_Init(void);
void RsqrtTbl_Init(void);
void Overlay_Load(s32 id, void* addr);
void func_8007FEDC(void);
void LoadBar_Finish(void);
void func_8007FF4C(void);
// Globals_Load (overlay I). The EXE keeps the address-based name: symbol 0x80064610 in symbol_addrs.txt splits
// Pano_Draw in G
// Globals_Load (оверлей I). У EXE лишено назву з адреси: символ 0x80064610 у symbol_addrs.txt розрізає Pano_Draw у G
void Globals_Load(void);
void func_80063B90(void);
void Snd_ResetVoices(void);
void func_800247A0(void);
void Race_Start(void);
void Pad_Frame(void);
void Frame_Tick(void);
void func_8008AB00(s32);
void Camera_Step(void*, s32);
void func_8008CFDC(void);
void func_8005E1D8(void*);
void Race_Frame(void);
void Frame_WaitFlip(void);
void func_80022FC0(void);
void func_80063A20(void);
void func_80063FA0(void);
void Game_Shutdown(void);
void func_8002305C(void);
void func_80012524(void);
void AnimSfx_PlayDue(InstPool* pool);
s32 GetSp(void);
void SetSp(s32);
void Objs_ResetMarked(void);
void Frame_SwapBuffers(void);
void SetGeomOffset(s32, s32);
void func_8002F2E8(s32);
void func_800674C8(void);
void func_8008D56C(s32); // Objs_CullForView in overlay G (named only in symbol_addrs_ovl_g.txt: the address overlaps F data) / Objs_CullForView в оверлеї G (назва лише в symbol_addrs_ovl_g.txt: адреса перетинається з даними F)
void func_800358C0(s32);
void Frame_BeginPlayer(s32);
void func_800A2138(s32);
void Ptx_DrawPlayer(s32);
void Hud_DrawOt(s32);
void func_8001E084(void);
void SetDrawTPage(DR_TPAGE*, s32, s32, s32);
void Prim_AddDrArea(s32, s32, s32, s32, s32, s32, u32*);
void Hud_DrawFrame(); // two functions at this address: in G — no arguments (Race_Frame), in I — (s32 n) / за цією адресою дві функції: у G — без аргументів (Race_Frame), у I — (s32 n)
void func_8002CA5C(void);
void Results_Frame(void);
void PauseMenu_Frame(void);
void DrawOTag(u32*);
void Frame_ClearFlip(void);
void Sfx_Frame(void);
void SpuStrm_Pause(s32);

#endif /* MAIN_H */
