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
extern s32 gAnimSets[];
extern ModelSet gModelSets[50];
extern s32 gDemoMode;
extern Racer* P32 gPlayer1Racer; // first player's racer (also gRacers[0]); see Racers_AnyNegScore / гонщик першого гравця (він же gRacers[0]); див. Racers_AnyNegScore
extern MusicStrm gMusicStrm;
extern s32 gCrashEndDelay;
extern s16 gVisibleCount[2];
extern Player gPlayers[];
extern void* P32 gOverlayArea;
extern s32 gCountdown;
extern s32 gVisibleList;
extern Racer* P32 gRacers[2]; // one per player / по одному на гравця
extern SplitLayout* P32 gCurLayout;
extern RacerProfile gRacerProfiles[];
extern SunFlare gSunFlare;
extern Point16* P32 gFrameOrigin;
extern DR_TPAGE gFrameTpage;
extern DrawBuffer* P32 gDrawBuf;
extern PlayerRec gPlayerRecs[]; // player entries (6 × 0x24 bytes) / записи гравців (6 × 0x24 байти)
extern s32 gHasPool23C;
extern s32 gCopState[]; // [0] value, [1] limit, [6] bit mask / [0] значення, [1] межа, [6] бітова маска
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
void Pad_Start(void);
void Snd_SysInit(void);
void Frame_InstallVSync(void);
void Tick_Install(void);
void Stream_Init(void);
int sprintf(char*, const char*, ...);
void FlushCache(void);
ModelInst* InstPool_Alloc(InstPool* pool, Racer* model);
void ModelInst_SetAnimSet(ModelInst* inst, s32 arg1);
s32 Racer_PlayAnim(s32, Racer*, s32);
s32 Obj_UpdateSection(Racer*);
void Obj_UpdateBox(Racer*);
void Racer_OnVisibleChange(Racer*, s32);
void Coll_Init(void);
void Coll_Step(s32);
void SlotQueues_Rebuild(void);
void Triggers_CheckAll(void);
void Racers_StartHits(s32);
void Racer_SelectBikeSpec(s32);
void EngineSnd_InitPlayers(void);
void Blk_ProcessNew(void);
void Music_Step(void);
void CountdownSfx_Start2P(void);
void RaceSnd_Init(void);
void Vlc_Free(void);
void Snd_SysQuit(void);
s32 Stream_Shutdown(s32);
void Sys_Shutdown(void);
void Exc_SaveGp(void);
void Game_Init(void);
void RsqrtTbl_Init(void);
void Overlay_Load(s32 id, void* addr);
void Menu_RunFirst(void);
void LoadBar_Finish(void);
void Menu_RunAfterRace(void);
// Globals_Load (overlay I). The EXE keeps the address-based name: symbol 0x80064610 in symbol_addrs.txt splits
// Pano_Draw in G
// Globals_Load (оверлей I). У EXE лишено назву з адреси: символ 0x80064610 у symbol_addrs.txt розрізає Pano_Draw у G
void Globals_Load(void);
void Race_Load(void);
void Snd_ResetVoices(void);
void Music_Start(void);
void Race_Start(void);
void Pad_Frame(void);
void Frame_Tick(void);
void Race_StepWorld(s32);
void Camera_Step(void*, s32);
void Objs_UpdateDistances(void);
void InstPool_Step(void*);
void Race_Frame(void);
void Frame_WaitFlip(void);
void Race_CloseStreams(void);
void Race_Unload(void);
void Career_RestoreRecs(void);
void Game_Shutdown(void);
void Race_StepStreams(void);
void Race_StepFrame(void);
void AnimSfx_PlayDue(InstPool* pool);
s32 GetSp(void);
void SetSp(s32);
void Objs_ResetMarked(void);
void Frame_SwapBuffers(void);
void SetGeomOffset(s32, s32);
void Camera_SetupFrame(s32);
void VisibleList_Clear(void);
void Objs_CullForView(s32); // Objs_CullForView in overlay G (named only in symbol_addrs_ovl_g.txt: the address overlaps F data) / Objs_CullForView в оверлеї G (назва лише в symbol_addrs_ovl_g.txt: адреса перетинається з даними F)
void PtxGrp_Prepare(s32);
void Frame_BeginPlayer(s32);
void Hazards_PrepareDraw(s32);
void Ptx_DrawPlayer(s32);
void Hud_DrawOt(s32);
void Race_FrameStub(void);
void SetDrawTPage(DR_TPAGE*, s32, s32, s32);
void Prim_AddDrArea(s32, s32, s32, s32, s32, s32, u32*);
void Hud_DrawFrame(); // two functions at this address: in G — no arguments (Race_Frame), in I — (s32 n) / за цією адресою дві функції: у G — без аргументів (Race_Frame), у I — (s32 n)
void Hud_FrameStub(void);
void Results_Frame(void);
void PauseMenu_Frame(void);
void DrawOTag(u32*);
void Frame_ClearFlip(void);
void Sfx_Frame(void);
void SpuStrm_Pause(s32);

#endif /* MAIN_H */
