#ifndef OVL_I_H
#define OVL_I_H

// Overlay I declarations: types, data and prototypes for ovl_i.c (included only by it)
// Оголошення оверлея I: типи, дані й прототипи для ovl_i.c (його підключає лише він)
#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "trackobj.h"
#include "modelvar.h"
#include "trkload.h"
#include "gamestate.h"
#include "prim2d.h"

// Prototypes of functions called before they are defined (otherwise an implicit int declaration)
// Прототипи функцій, які викликано раніше, ніж означено (інакше — неявне оголошення з int)
void ModelVars_Reset(s32 n);
#ifdef PC_PORT // in the PS1 build a call without a prototype: the argument is not truncated to u16 in the caller / у збірці PS1 виклик без прототипу: аргумент не обрізається до u16 у викликача
void StartPos_Set(u16 a, s32 b, s32 c);
#endif

extern s16 gModelRanges[][4];
extern u8 gPlayerPals[][4];
extern s32 gHudSplitMode;
extern s32 gMapScale;
extern s32 gSkyGridOn;
extern s32 gSkyOn;
extern s32 gBackdropOn;
extern u8 gPathKeys[];
extern void* P32 gAnimNoiz;
extern s32 gBikeSndIds;
extern s32 gSndLoops;
extern s32 gHudOt;
extern u8 gCreditWin;
extern u8 gRecordMsg;
extern u8 gClassSpeedScale[];
extern s32 gRacePrepActive;
extern s32 gMapBufs[2];
extern s32 gTrkDataList;
extern u8 gStartPos[];
extern s32 gAnimModelCount;
extern u8* P32 gAnimModelList[];
extern s32 gObjNodeFrame;
extern s32 gHudOn;
extern s32 gPanoDisabled;
extern u8 gSkyGrid[];
extern u8 gRiderModelNames[];
extern u8 gRiderModelNames2[];
extern void* P32 gRacersStopped[2];
extern void* P32 gRacersSliding[2];
extern void* P32 gRacersFalling[2];
extern void* P32 gRacersWrecked[2];
extern void* P32 gRacersOnTrack[2];
extern s32 gPlayer1Route[4];

typedef struct {
    u8 pad0[0xA];
    s16 colX[27];
} SkyGridInfo;
extern SkyGridInfo gSkyGridCols;
extern u8 gDmPoolMem[];
extern u8 gSkyQuad[];
extern EngineSnd* P32 gEngineSnd;
extern u8 gItemCounters[];
extern char gMsgCannotOpen[];
extern EnvFile gEnvFile;
extern void* P32 gStartObjs[2];
extern s32 gNumStartObjs[2];
extern u8 gCamSprings[];
extern MapStart* P32 gHazardStarts;
extern s32 gHazardsActive;
extern Hazard118* P32 gHazardObjs;
extern void* P32 gHazardModels;
extern u8 gFadeTables[];
extern s32 gNearSndChs[2];
extern s32 gLastPassSfxTime;
extern s32 gStrTbl;
extern u16 gFontVramX;
extern u16 gFontClutX;
extern u16 gFontClutY;
extern u16 gFontVramY;
extern u16 gAnimExtra[];
extern u8 gModelSetCounts[];
extern s8 D_8006B49C[];
extern s16 gIdMapPool[];
extern TexLayout gTexLayouts[];
extern s32 gPlayerPalSlot[];
extern s32 gGameFont;
extern char gPathModels[];
extern u8 gHazardCount[];
extern u8 gHazardPoints[];
extern u8 gRaceObjsReady;

typedef struct {
    s16 unk0;
    s16 unk2;
    u8* P32 unk4;
} E560;

typedef struct {
    s32 unk0;
    u32 unk4;
    u32 unk8;
} E653;

typedef struct {
    s16 a;
    s16 b;
    u8 c;
    u8 pad;
} Kind2Anim;
extern Kind2Anim gPassengerAnims[];

void Hud_UpdateViewportCenters(void);
void DmPool_FreeEntry(u8* p);
void ModelHdr_RelocData(u8* p);
void Res_ParseChunks(u8* buf, s32 size);
void Blk_Distribute(void);
u8* VertTbl_Alloc(s32 n);
void Ptx_ResetAll(s32 n);
void ObjDraw_InitStub(void);
void TrackObj_ListInit(void);
s32 ObjTex_Load(s32 n);
void NoiseTex_Generate(s32 n);
void Pano_Free(void);
void ObjTex_LoadAll(s32 n);
s32 Racers_CountClass(s32 a, s32* out);
void Race_Cleanup(void);
void RaceMode2C_Free(void);
void RaceObjs_Free(void);
void ObjPools_ResetAll(void);
void ObjPools_Free(void);
s32 Grf_Load(char* dir);
s32 Map_Load(char* dir);
void ModelSet_Free(s32 i);
void ModelVar_LoadTim(void* buf);
void Pano_InitDecoder(s32 k);
void SkyGrid_Init(s32 n);
void Screen_DrawGradient(void);
void Ot_Alloc(void);
void Race_InitOT(void);
void Strips_Alloc(void);
void Fonts_InitRace(void);
void Frame_InitState(void);
void RaceInit_Stub(void);
void Blk_Init(void);
void Race_InitModules(void);
void Race_LoadData(void);
void Race_InitWorld(void);
void Hud_InitPlayers(void);
#ifndef PC_PORT // on PC — from <string.h> / на ПК — з <string.h>
char* strncpy(char* d, const char* s, s32 n);
#endif
void ModelPart_RelocData(u8* p);
void SkyColors_Load(s32 a, u8* c);
void SceneLight_SetFx(s32 a, u8* b);
void Chunk6_Load(s32 a, void* src);
void ResChunk_LoadSolo(u16* p, s32 a);
void ResChunk_LoadOther(u16* p, s32 a);
void SkyGrid_Load(u16* p, void* src);
void Pktc_Parse(u8* p);
s32 ResTex_Upload(u8* p);
s32 PlayerPal_UploadRows(u8* p);
s32 atoi(const char* s);
u16 GetTPage(s32 tp, s32 abr, s32 x, s32 y);
u16 GetClut(s32 x, s32 y);
void Light_Setup(u16* p, u8* src);
void Tim_Upload(u8* src, s32 n);
void Pal_LoadToVram(u16* p, u8* src);
void TexRects_Load(u16* p, u8* src);
s32 ModelSet_Find(s32 a);
void IdMaps_Init(void);
s32 Models_LoadForLevel(s32 a);
void GameBin_Load(void);
s32 RaceModels_Load(s32 a);
void RaceSnd_Setup(void);
void Dash_LoadCsv(void);
s8 Font_Load(char* name, s32 a, s32 b);
void StrTbl_Load(char* name, s32 a);
void EnvFile_Load(void);
void ObjPools_AllocEntryBufs(void);
void Cops_Count(void);
void Globals_LoadHazards(s32 a, s32 b);
void ObjPools_FreeEntryBufs(void);
void AnimExtra_FreeStub(void);
#ifndef PC_PORT // on PC — from <string.h> / на ПК — з <string.h>
int strncmp(const char* a, const char* b, int n);
char* strchr(const char* s, int c);
int strlen(const char* s);
#endif
char* Str_NextWord(char* str, char* out);
char* Str_ParseInt(char* s, s32* out);
void RaceCfg_Load(u8* p, s32 n);
IdTables* Map_ParseBlocks(s32 buf, s32 size);
extern s32 gSndBankUploaded;
extern char gPathFonts[];
extern s8 gPoolCounts[];
extern s32 gNumPassengers;
extern s32 gPassengerLastIdx;

// Track object textures (ObjTex_Load)
// Текстури об'єктів траси (ObjTex_Load)
typedef struct {
    /* 0x0 */ u16 tpage;
    /* 0x2 */ u8 pad2[6];
    /* 0x8 */ s32 y;
} ObjTex;

extern ObjTex gStubTex;

// Prototypes the 64-bit port needs: without them a P32 argument would be passed as 4 bytes to a callee that
// reads 8 (calls with no prototype in scope)
// Прототипи, потрібні 64-бітному порту: без них аргумент P32 передавався б 4 байтами функції, що читає 8
// (виклики без прототипу в області видимості)
s32 LoadImage(Rect16* r, u32* p);
#ifndef PORT_64 // 64-bit port: declared in common.h / 64-бітний порт: оголошено в common.h
void bzero(void* p, s32 n);
#endif

#endif // OVL_I_H
