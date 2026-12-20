#ifndef SCENE_H
#define SCENE_H

// Track objects and their nodes, player cameras, model vertex projection (trackobj.c, prim2d.c)
// Об'єкти траси та їхні вузли, камери гравців, проєкція вершин моделей (trackobj.c, prim2d.c)
#include "common.h"
#include "game.h"
#include "main.h"
#include "fixmath.h"

// Track object (?)
// Об'єкт траси (?)
typedef struct {
    /* 0x00 */ ModelDef* P32 def;
    /* 0x04 */ Bone* P32 bones;
    /* 0x08 */ s8 variant;
    /* 0x09 */ u8 unk9; // bit 3 — nodes already processed / біт 3 — вузли вже оброблено
    /* 0x0A */ u8 padA[0x24 - 0xA];
    /* 0x24 */ u32 flags;
    /* 0x28 */ u8 pad28[4];
    /* 0x2C */ s32 unk2C[2]; // bits 6..21 — angle (signed) / біти 6..21 — кут (знаковий)
    /* 0x34 */ struct Racer* P32 owner; // object whose position and up vector the shadow takes; NULL — its own / об'єкт, чию позицію й вектор угору бере тінь; NULL — власні
    /* 0x38 */ s16 angle;
    /* 0x3A */ s16 spin;
    /* 0x3C */ u8 pad3C[0x49 - 0x3C];
    /* 0x49 */ s8 firstNode; // list head in gTrackObjNodes, -1 — empty / голова списку в gTrackObjNodes, -1 — порожній
    /* 0x4A */ s16 var; // texture set (index into gModelVars) / набір текстур (індекс у gModelVars)
    /* 0x4C */ u8 pad4C[0xAC - 0x4C];
    /* 0xAC */ u16 id; // low 5 bits — player, upper — type / молодші 5 бітів — гравець, старші — тип
    /* 0xAE */ u8 padAE[0xB4 - 0xAE];
    /* 0xB4 */ s32 state;
    /* 0xB8 */ s32 pos[3];
    /* 0xC4 */ s32 corner[4][3]; // four corners (1/1024), Obj_DrawShadowQuad / чотири кути (1/1024), Obj_DrawShadowQuad
    /* 0xF4 */ u8 padF4[0x130 - 0xF4];
    /* 0x130 */ s32 halfWidth; // x scale / масштаб по x
    /* 0x134 */ s32 halfLength; // z scale / масштаб по z
    /* 0x138 */ s32 height; // y scale / масштаб по y
    /* 0x13C */ u8 pad13C[0x1B0 - 0x13C];
    /* 0x1B0 */ s16 rot[3][3]; // 4.12 orientation / орієнтація 4.12
    /* 0x1C2 */ s16 moveDir[3]; // velocity (Vec3_ScaleS) / швидкість (Vec3_ScaleS)
    /* 0x1C8 */ u8 pad1C8[0x1E0 - 0x1C8];
    /* 0x1E0 */ union {
        s32 w; // 16.16
        Fixed f;
    } unk1E0;
    /* 0x1E4 */ u8 pad1E4[0x1F8 - 0x1E4];
    /* 0x1F8 */ s32 basePos[3]; // position (16.16), like Racer.basePos / позиція (16.16), як Racer.basePos
    /* 0x204 */ s16 unk204[3][3]; // orientation there (4.12), [1] — up / орієнтація там (4.12), [1] — угору
    /* 0x216 */ s8 unk216; // index into gNodeTexNos / індекс у gNodeTexNos
    /* 0x217 */ u8 pad217[0x228 - 0x217];
    /* 0x228 */ u32 moveFlags;
    /* 0x22C */ u8 pad22C[0x234 - 0x22C];
    /* 0x234 */ u32 rideFlags;
    /* 0x238 */ u32 unk238;
    /* 0x23C */ u8 pad23C[0x354 - 0x23C];
    /* 0x354 */ struct Racer* P32 model;
    /* 0x358 */ void* P32 partner;
    /* 0x35C */ u8 pad35C[0x440 - 0x35C];
    /* 0x440 */ s32 unk440;
} TrackObj;

// List node: low 6 bits — index of the next one (-1 — end)
// Вузол списку: молодші 6 бітів — індекс наступного (-1 — кінець)
typedef struct {
    /* 0x00 */ s32 next : 6;
    /* 0x00 */ u32 kind : 4;
    /* 0x00 */ u32 state : 4;
    /* 0x00 */ u32 point : 8;
    /* 0x00 */ u32 rest : 10;
    /* 0x04 */ s32 pos[3]; // point / точка
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ s32 unk14v[4];
    /* 0x24 */ s32 dx;
    /* 0x28 */ s32 dy;
    /* 0x2C */ s32 dz;
    /* 0x30 */ s32 frame; // creation frame / кадр створення
    /* 0x34 */ u32 life; // duration / тривалість
    /* 0x38 */ s16 angle; // angle / кут
    /* 0x3A */ u8 pad3A[2];
    /* 0x3C */ u8 flags;
    /* 0x3D */ s8 unk3D; // swaying by gTrackObjList.unkC with amplitude unk40 / хитання за gTrackObjList.unkC з амплітудою unk40
    /* 0x3E */ u16 size; // size / розмір
    /* 0x40 */ s32 driftSpeed;
    /* 0x44 */ s16 viewPos[4]; // point (SVec16, Cam_WorldToView) / точка (SVec16, Cam_WorldToView)
    /* 0x4C */ u16 vertIdx;
    /* 0x4E */ u16 unk4E;
    /* 0x50 */ s32 vert[4]; // point (Vec4i) or an s16 pair and two parameters / точка (Vec4i) або пара s16 і два параметри
    /* 0x60 */ s32 frameTime; // for kind 5 — two bytes (see StageNode.unk61) / для виду 5 — два байти (див. StageNode.unk61)
    /* 0x64 */ s32 frameStart;
    /* 0x68 */ u8 frames[4];
    /* 0x6C */ u8 curFrame;
    /* 0x6D */ u8 numFrames;
    /* 0x6E */ u8 pad6E[0x70 - 0x6E];
} ObjNode; // track object node (gTrackObjNodes, ObjNode_*) / вузол об'єкта траси (gTrackObjNodes, ObjNode_*)

typedef struct {
    /* 0x0 */ s8 ent;
    /* 0x1 */ s8 axes;
} NodePoint;

typedef struct { NodePoint hdr; NodePoint ent[2]; } NodePointRow; extern NodePointRow gNodePoints[];

extern ObjNode gTrackObjNodes[];

void ObjNode_AddKind7(TrackObj* o, s32 a, s32 b, s32 flags);

typedef struct { ObjNode* P32 ent; s32 unk4; s32 unk8; s32 unkC; } ObjNodeList; extern ObjNodeList gTrackObjList;

// The same ObjNode node described with other field types: flags bits 10..13 — bit field unk10, unk30 — frame
// (here unk61 is signed, in ObjNode it is not)
// Той самий вузол ObjNode, описаний іншими типами полів: біти 10..13 flags — бітове поле unk10, unk30 — frame
// (тут unk61 знаковий, у ObjNode — ні)
typedef struct {
    /* 0x00 */ u32 flags; // bits 10..13 — state / біти 10..13 — стан
    /* 0x04 */ u8 pad4[0x30 - 0x4];
    /* 0x30 */ s32 stageStart;
    /* 0x34 */ u8 pad34[0x61 - 0x34];
    /* 0x61 */ s8 stage;
} StageNode;

extern u32 gNodeStageTimes[];

extern GlowSpot gGlowSpots[];

void Cam_SetupPlayer(s32);

// Player camera
// Камера гравця
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s32 projH; // distance to the projection plane (H) / відстань до площини проєкції (H)
    /* 0x08 */ u8 pad8[8];
    /* 0x10 */ s32 pos[3]; // 16.16
    /* 0x1C */ s32 posK[3]; // pos >> 10
    /* 0x28 */ u8 pad28[0x14];
    /* 0x3C */ Mat rot;
    /* 0x5C */ Mat view; // transposed rot with row 1 compressed / транспонована rot зі стиснутим рядком 1
    /* 0x7C */ u16 yaw;
} Cam;

extern Cam* P32 gCams[2]; // player cameras (there can be two on screen) / камери гравців (на екрані може бути двоє)

s32 TrackObj_HasNitroNode(TrackObj* o, s32 j);
void TrackObj_RandomSpin(TrackObj* o, s32 n);
void TrackObj_RandomSpinSlow(TrackObj* o);
s32 TrackObj_FindFree(void);
void TrackObj_ListAppend(TrackObj* o, s32 v);
void TrackObj_ClearNodeFlags(TrackObj* o);
void TrackObj_Spin(TrackObj* o);
void ObjNode_NextStage(u32 t, StageNode* o);

void ObjNode_Add(TrackObj* o, s32 a, s32 b, s32 kind, u8 flags);
void ObjNode_StepAll(TrackObj* o, s32 a);

void TrackObj_Draw(TrackObj* o, s32 k);

void ObjNode_AddKind1(TrackObj* o, s32 a);
void ObjNode_AddKind5(TrackObj* o);
void ObjNode_RemoveAll(TrackObj* o);

// Model vertex tables (VertTbl_Alloc, Verts_Project): in camera space, 16 bytes each (+8 — depth),
// on screen (x, y) and clipping bits
// Таблиці вершин моделі (VertTbl_Alloc, Verts_Project): у просторі камери по 16 байтів (+8 — глибина),
// на екрані (x, y) і біти відсікання
extern u8* P32 gVertCam;
extern Point16* P32 gVertSxy;
extern u8* P32 gVertClip;
void Verts_Project(Mat* m, s32 n, s16* v, s32* out, s16* xy, u8* clip);

#endif // SCENE_H
