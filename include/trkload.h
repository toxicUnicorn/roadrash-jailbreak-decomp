#ifndef TRKLOAD_H
#define TRKLOAD_H

// trkload.c types needed by other TUs
// Типи trkload.c, потрібні іншим TU
#include "common.h"
#include "game.h"
#include "cddir.h"

typedef struct {
    /* 0x00 */ u16 unk0; // low 5 bits — player, high bits — type / молодші 5 бітів — гравець, старші — тип
    /* 0x02 */ u8 pad2[0x94 - 0x2];
    /* 0x94 */ s16 unk94;
    /* 0x96 */ u8 pad96[6];
    /* 0x9C */ s32* P32 unk9C; // id of the current entry / id поточного запису
} Unk39DFC;

// BZDT entry: first BSDT entry and their count
// Запис BZDT: перший запис BSDT і їх кількість
typedef struct ZoneRef {
    /* 0x0 */ s16 idx;
    /* 0x2 */ u8 unk2;
    /* 0x3 */ u8 count;
} ZoneRef;

// Track object as seen by func_8003A9D8 (same base as Racer/Unk36614)
// Об'єкт траси з погляду func_8003A9D8 (та сама основа, що й Racer/Unk36614)
typedef struct Obj3A9D8 {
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
        struct Obj3A9D8* P32 next;
        s32 pad;
    } link[2];
    /* 0x048 */ u8 pad48[0xAC - 0x48];
    /* 0x0AC */ u16 unkAC;
    /* 0x0AE */ u8 padAE[0x148 - 0xAE];
    /* 0x148 */ Ent20List* P32 unk148;
    /* 0x14C */ u8 pad14C[0x158 - 0x14C];
    /* 0x158 */ s32 unk158;
    /* 0x15C */ u8 pad15C[0x1E0 - 0x15C];
    /* 0x1E0 */ s32 speed;
    /* 0x1E4 */ u8 pad1E4[0x1EC - 0x1E4];
    /* 0x1EC */ u8* P32 unk1EC;
    /* 0x1F0 */ ZoneRef* P32 unk1F0;
} Obj3A9D8;

typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ u8 pad4[0x30 - 0x4];
    /* 0x30 */ u8* P32 data;
} Unk3BD2C0;

typedef struct {
    /* 0x00 */ u8 pad0[0x14];
    /* 0x14 */ s16 base;
    /* 0x16 */ s16 count;
} Unk3BD2C4;

typedef struct Unk3BD2C {
    /* 0x00 */ Unk3BD2C0* P32 unk0;
    /* 0x04 */ Unk3BD2C4* P32 unk4;
    /* 0x08 */ u8 pad8[0x18 - 0x8];
    /* 0x18 */ ItemGroup* P32 grp;
} Unk3BD2C;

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
    /* 0x04 */ u16 unk4;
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

// Road block (Ent20List.blocks, 0x108 bytes): two halves
// Блок дороги (Ent20List.blocks, 0x108 байтів): дві половини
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
void func_8003A9D8(Obj3A9D8* p);
u8* TrkData_FindAtPos(Unk3BD2C* a, s32 pos, s32 sub, s32* val);
Seg34* SegCursor_Advance(SegCursor* c, void* pt);
RoadSect* func_8003E1E8(Ent20List* l, s32 id, s32* dir);
Edge18* Route_FindEdge(Obj1F0* o);
Ent20List* func_80039DFC(Unk39DFC* o, void* b);
s32 func_8003A700(Ent20List* l, RoutePos* p, RouteAt* at);

#endif // TRKLOAD_H
