#ifndef TRKLOAD_H
#define TRKLOAD_H

// trkload.c types needed by other TUs
// Типи trkload.c, потрібні іншим TU
#include "common.h"
#include "game.h"
#include "cddir.h"

typedef struct {
    /* 0x00 */ u16 id; // low 5 bits — player, high bits — type / молодші 5 бітів — гравець, старші — тип
    /* 0x02 */ u8 pad2[0x94 - 0x2];
    /* 0x94 */ s16 active;
    /* 0x96 */ u8 pad96[6];
    /* 0x9C */ s32* P32 list; // id of the current entry / id поточного запису
} RouteListObj;

// BZDT entry: first BSDT entry and their count
// Запис BZDT: перший запис BSDT і їх кількість
typedef struct ZoneRef {
    /* 0x0 */ s16 idx;
    /* 0x2 */ u8 unk2;
    /* 0x3 */ u8 count;
} ZoneRef;

// Track object as seen by Obj_UpdateShade (same base as Racer/RouteMover)
// Об'єкт траси з погляду Obj_UpdateShade (та сама основа, що й Racer/RouteMover)
typedef struct ShadeObj {
    /* 0x000 */ u8 pad0[0x24];
    /* 0x024 */ u32 b0 : 1;
    /* 0x024 */ u32 cnt : 4;
    /* 0x024 */ u32 st : 2;
    /* 0x024 */ u32 b7 : 1;
    /* 0x024 */ u32 b8 : 1;
    /* 0x024 */ u32 b9 : 1;
    /* 0x024 */ u32 b10 : 22;
    /* 0x028 */ u8 pad28[0x38 - 0x28];
    /* 0x038 */ struct {
        struct ShadeObj* P32 next;
        s32 pad;
    } link[2];
    /* 0x048 */ u8 pad48[0xAC - 0x48];
    /* 0x0AC */ u16 id;
    /* 0x0AE */ u8 padAE[0x148 - 0xAE];
    /* 0x148 */ RouteList* P32 list;
    /* 0x14C */ u8 pad14C[0x158 - 0x14C];
    /* 0x158 */ s32 side;
    /* 0x15C */ u8 pad15C[0x1E0 - 0x15C];
    /* 0x1E0 */ s32 speed;
    /* 0x1E4 */ u8 pad1E4[0x1EC - 0x1E4];
    /* 0x1EC */ u8* P32 zoneList;
    /* 0x1F0 */ ZoneRef* P32 zoneRef;
} ShadeObj;

typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ u8 pad4[0x30 - 0x4];
    /* 0x30 */ u8* P32 data;
} TrkDataList;

typedef struct {
    /* 0x00 */ u8 pad0[0x14];
    /* 0x14 */ s16 base;
    /* 0x16 */ s16 count;
} TrkDataBase;

typedef struct TrkDataAt {
    /* 0x00 */ TrkDataList* P32 unk0;
    /* 0x04 */ TrkDataBase* P32 unk4;
    /* 0x08 */ u8 pad8[0x18 - 0x8];
    /* 0x18 */ ItemGroup* P32 grp;
} TrkDataAt;

// Track segment (0x34 bytes)
// Відрізок траси (0x34 байти)
typedef struct {
    /* 0x00 */ s16 idx;
    /* 0x02 */ u8 pad2[0xE - 0x2];
    /* 0x0E */ u8 a[6];
    /* 0x14 */ u8 b[0x34 - 0x14];
} Seg34;

typedef struct {
    /* 0x00 */ u8 pad0[0x34];
    /* 0x34 */ Seg34* P32 segs;
} SegHdr;

typedef struct {
    /* 0x0 */ u8 pad0[8];
    /* 0x8 */ s16 first;
    /* 0xA */ s16 count;
} SegGroup;

typedef struct {
    /* 0x0 */ SegHdr* P32 hdr;
    /* 0x4 */ u8 pad4[4];
    /* 0x8 */ SegGroup* P32 grp;
    /* 0xC */ Seg34* P32 cur;
} SegCursor;

// Road half (0x80 bytes): width and, for n != 0, shoulder width
// Половина дороги (0x80 байтів): ширина й, для n != 0, ширина узбіччя
typedef struct {
    /* 0x00 */ s16 unk0;
    /* 0x02 */ s16 n;
    /* 0x04 */ u16 numLanes;
    /* 0x06 */ s16 unk6;
    /* 0x08 */ s32 w;
    /* 0x0C */ u8 padC[6];
    /* 0x12 */ s16 unk12;
    /* 0x14 */ u8 pad14[4];
    /* 0x18 */ s32 w2;
    /* 0x1C */ u8 pad1C[0x48 - 0x1C];
    /* 0x48 */ s32 unk48;
    /* 0x4C */ u8 pad4C[6];
    /* 0x52 */ s16 unk52;
    /* 0x54 */ u8 pad54[0x80 - 0x54];
} RoadSide;

// Road block (RouteList.blocks, 0x108 bytes): two halves
// Блок дороги (RouteList.blocks, 0x108 байтів): дві половини
typedef struct RoadSect {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s32 unk4;
    /* 0x08 */ RoadSide side[2];
} RoadSect;

// Edge between two nodes (0x18 bytes)
// Ребро між двома вузлами (0x18 байтів)
typedef struct {
    /* 0x00 */ s16 a;
    /* 0x02 */ s16 b;
    /* 0x04 */ u8 pad4[0x14];
} Edge18;

// trkload.c functions called by other TUs
// Функції trkload.c, які викликають інші TU
void Obj_UpdateShade(ShadeObj* p);
u8* TrkData_FindAtPos(TrkDataAt* a, s32 pos, s32 sub, s32* val);
Seg34* SegCursor_Advance(SegCursor* c, void* pt);
RoadSect* RouteList_EdgeBlock(RouteList* l, s32 id, s32* dir);
Edge18* Route_FindEdge(RouteObj* o);
RouteList* RouteList_ForPos(RouteListObj* o, void* b);
s32 RouteAt_Set(RouteList* l, RoutePos* p, RouteAt* at);

#endif // TRKLOAD_H
