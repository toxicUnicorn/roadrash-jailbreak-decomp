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
void func_8005E848(s32 n);
#ifdef PC_PORT // in the PS1 build a call without a prototype: the argument is not truncated to u16 in the caller / у збірці PS1 виклик без прототипу: аргумент не обрізається до u16 у викликача
void func_8006ACD0(u16 a, s32 b, s32 c);
#endif

extern s16 D_800CE560[][4];
extern u8 D_8006B898[][4];
extern s32 D_8005AD14;
extern s32 D_8005B234;
extern s32 D_8005AD24;
extern s32 D_8005AD28;
extern s32 D_8005B308;
extern u8 D_800D83B0[];
extern void* P32 D_8005B428;
extern s32 D_8005B3E4;
extern s32 D_8005B408;
extern s32 D_8005B598;
extern u8 D_8005AF55;
extern u8 D_8005AF54;
extern u8 D_80052FA0[];
extern s32 D_8005AD34;
extern s32 D_8005B338[2];
extern s32 D_8005AD54;
extern u8 D_800CF588[];
extern s32 D_8006B890;
extern u8* P32 D_8006B6A0[];
extern s32 D_8005B360;
extern s32 D_8005ACD8;
extern s32 gPanoDisabled;
extern u8 gSkyGrid[];
extern u8 D_8006B51C[];
extern u8 D_8006B5DC[];
extern void* P32 D_8005B298[2];
extern void* P32 D_8005B350[2];
extern void* P32 D_8005B2D8[2];
extern void* P32 D_8005B378[2];
extern void* P32 D_8005B270[2];
extern s32 D_800CF578[4];

typedef struct {
    u8 pad0[0xA];
    s16 unkA[27];
} Unk5EE8;
extern Unk5EE8 gSkyGridCols;
extern u8 D_800CF5D8[];
extern u8 D_800523D0[];
extern Unk84* P32 D_8005B42C;
extern u8 D_800D81F0[];
extern char D_8005B804[];
extern EnvFile gEnvFile;
extern void* P32 D_8005B340[2];
extern s32 D_8005B208[2];
extern u8 D_800CD7B8[];
extern MapStart* P32 gHazardStarts;
extern s32 gHazardsActive;
extern Hazard118* P32 gHazardObjs;
extern void* P32 D_8005B250;
extern u8 D_800D4CA8[];
extern s32 D_8005B410[2];
extern s32 D_8005B41C;
extern s32 D_8005AE78;
extern u16 D_8005B54E;
extern u16 D_8005B548;
extern u16 D_8005B54A;
extern u16 D_8005B550;
extern u16 D_800D5F40[];
extern u8 D_800D4B88[];
extern s8 D_8006B49C[];
extern s16 gIdMapPool[];
extern TexLayout D_80053254[];
extern s32 D_800D6118[];
extern s32 D_8005AD2C;
extern char D_8005243C[];
extern u8 D_8006B8B4[];
extern u8 D_8006EB10[];
extern u8 D_8005AD31;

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
} Unk5730;
extern Unk5730 D_800D5730[];

void Hud_UpdateViewportCenters(void);
void func_8005BA9C(u8* p);
void ModelHdr_RelocData(u8* p);
void Res_ParseChunks(u8* buf, s32 size);
void Blk_Distribute(void);
u8* VertTbl_Alloc(s32 n);
void Ptx_ResetAll(s32 n);
void func_8005D968(void);
void TrackObj_ListInit(void);
s32 ObjTex_Load(s32 n);
void NoiseTex_Generate(s32 n);
void func_800606FC(void);
void ObjTex_LoadAll(s32 n);
s32 func_80068614(s32 a, s32* out);
void Race_Cleanup(void);
void func_800686B8(void);
void func_80068A50(void);
void ObjPools_ResetAll(void);
void ObjPools_Free(void);
s32 Grf_Load(char* dir);
s32 Map_Load(char* dir);
void ModelSet_Free(s32 i);
void ModelVar_LoadTim(void* buf);
void Pano_InitDecoder(s32 k);
void func_80060EFC(s32 n);
void Screen_DrawGradient(void);
void Ot_Alloc(void);
void Race_InitOT(void);
void Strips_Alloc(void);
void func_80063C20(void);
void func_80063C00(void);
void func_8005D330(void);
void func_8005D500(void);
void func_80063500(void);
void func_800635D0(void);
void Race_InitWorld(void);
void Hud_InitPlayers(void);
#ifndef PC_PORT // on PC — from <string.h> / на ПК — з <string.h>
char* strncpy(char* d, const char* s, s32 n);
#endif
void ModelPart_RelocData(u8* p);
void func_80062384(s32 a, u8* c);
void SceneLight_SetFx(s32 a, u8* b);
void func_800626E4(s32 a, void* src);
void func_8006270C(u16* p, s32 a);
void func_80062750(u16* p, s32 a);
void func_800627A8(u16* p, void* src);
void Pktc_Parse(u8* p);
s32 func_8005DA38(u8* p);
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
void func_80068684(void);
void func_80068470(s32 a, s32 b);
void ObjPools_FreeEntryBufs(void);
void func_8006860C(void);
#ifndef PC_PORT // on PC — from <string.h> / на ПК — з <string.h>
int strncmp(const char* a, const char* b, int n);
char* strchr(const char* s, int c);
int strlen(const char* s);
#endif
char* Str_NextWord(char* str, char* out);
char* Str_ParseInt(char* s, s32* out);
void func_8006A0C8(u8* p, s32 n);
IdTables* Map_ParseBlocks(s32 buf, s32 size);
extern s32 D_8005B3E0;
extern char D_80052478[];
extern s8 D_8005B2B8[];
extern s32 gNumPassengers;
extern s32 gPassengerLastIdx;

// Track object textures (ObjTex_Load)
// Текстури об'єктів траси (ObjTex_Load)
typedef struct {
    /* 0x0 */ u16 tpage;
    /* 0x2 */ u8 pad2[6];
    /* 0x8 */ s32 y;
} ObjTex;

extern ObjTex D_800D6160;

// Prototypes the 64-bit port needs: without them a P32 argument would be passed as 4 bytes to a callee that
// reads 8 (calls with no prototype in scope)
// Прототипи, потрібні 64-бітному порту: без них аргумент P32 передавався б 4 байтами функції, що читає 8
// (виклики без прототипу в області видимості)
s32 LoadImage(Rect16* r, u32* p);
#ifndef PORT_64 // 64-bit port: declared in common.h / 64-бітний порт: оголошено в common.h
void bzero(void* p, s32 n);
#endif

#endif // OVL_I_H
