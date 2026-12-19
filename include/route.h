#ifndef ROUTE_H
#define ROUTE_H

// Routes and track tables: id tables, route nodes, sections and zones, object motion along routes, race start
// and finish marks (trkload.c)
// Маршрути й таблиці траси: таблиці за id, вузли, ділянки й зони маршруту, рух об'єктів маршрутом, позначки
// старту й фінішу (trkload.c)
#include "common.h"
#include "game.h"
#include "main.h"

struct Unk150 {
    /* 0x0 */ u8 pad0[6];
    /* 0x6 */ s16 unk6;
};

typedef struct Unk340 {
    /* 0x00 */ u16 unk0; // upper bits — kind, low 5 — index / старші біти — вид, молодші 5 — індекс
    /* 0x02 */ u8 pad2[0xC0 - 0x2];
    /* 0xC0 */ s32 unkC0;
} Unk340;

typedef struct Unk36614 {
    /* 0x000 */ u8 pad0[0x34];
    /* 0x034 */ u32 unk34; // 4-bit fields / поля по 4 біти
    /* 0x038 */ u8 pad38[0xAC - 0x38];
    /* 0x0AC */ u16 unkAC;
    /* 0x0AE */ u8 padAE[0xB8 - 0xAE];
    /* 0x0B8 */ u8 unkB8[0x144 - 0xB8];
    /* 0x144 */ s32 unk144;
    /* 0x148 */ struct Ent20List* P32 unk148; // 0x148..0x168 — RouteAt, as in Obj1F0 / 0x148..0x168 — RouteAt, як в Obj1F0
    /* 0x14C */ s16* P32 unk14C;
    /* 0x150 */ struct Unk150* P32 unk150;
    /* 0x154 */ struct RouteNode* P32 unk154; // RouteAt.node
    /* 0x158 */ s32 unk158;
    /* 0x15C */ s32 unk15C;
    /* 0x160 */ u8 pad160[0x164 - 0x160];
    /* 0x164 */ s32 unk164;
    /* 0x168 */ RoutePos route;
    /* 0x174 */ s32 unk174; // = Obj1F0.trk.unk0
    /* 0x178 */ u8 pad178[0x184 - 0x178];
    /* 0x184 */ u32 flags;
    /* 0x188 */ u8 pad188[0x1AC - 0x188];
    /* 0x1AC */ struct Ent120* P32 unk1AC; // current route entry / поточний запис маршруту
    /* 0x1B0 */ u8 pad1B0[0x1C2 - 0x1B0];
    /* 0x1C2 */ u8 unk1C2[0x1E0 - 0x1C2];
    /* 0x1E0 */ s32 speed;
    /* 0x1E4 */ u8 pad1E4[0x1E8 - 0x1E4];
    /* 0x1E8 */ s32 unk1E8;
    /* 0x1EC */ u8 pad1EC[0x204 - 0x1EC];
    /* 0x204 */ s16 unk204[3][3]; // previous rot[0..2] (as in Racer) / попередня rot[0..2] (як у Racer)
    /* 0x216 */ u8 pad216[0x228 - 0x216];
    /* 0x228 */ u32 unk228;
    /* 0x22C */ u8 pad22C[0x230 - 0x22C];
    /* 0x230 */ u32 unk230;
    /* 0x234 */ u32 unk234;
    /* 0x238 */ u32 unk238;
    /* 0x23C */ u8 pad23C[0x244 - 0x23C];
    /* 0x244 */ s32 unk244;
    /* 0x248 */ u8 pad248[0x33C - 0x248];
    /* 0x33C */ struct RouteNode* P32 markNode; // marked route node (Route_AdvanceTo) / вузол маршруту з позначкою (Route_AdvanceTo)
    /* 0x340 */ struct Unk340* P32 unk340;
    /* 0x344 */ u8 pad344[0x358 - 0x344];
    /* 0x358 */ struct Unk36614* P32 unk358; // trailer or passenger / причіп або пасажир
    /* 0x35C */ u8 pad35C[0x3B2 - 0x35C];
    /* 0x3B2 */ s8 unk3B2; // number of unk3BE entries / кількість записів unk3BE
    /* 0x3B3 */ s8 unk3B3; // remembered fork choice (Route_ChooseBranch), -1 — none / запам'ятований вибір розгалуження (Route_ChooseBranch), -1 — немає
    /* 0x3B4 */ struct Ent12* P32 unk3B4; // for which fork (RouteAt.unk18) / для якого розгалуження (RouteAt.unk18)
    /* 0x3B8 */ struct Ent12* P32 unk3B8; // RouteAt.item
    /* 0x3BC */ u8 pad3BC[0x3BE - 0x3BC];
    /* 0x3BE */ struct {
        u16 id; // racer in gRacerTbl; 0xE0 — none / гонщик у gRacerTbl; 0xE0 — немає
        u8 pad2[6];
    } unk3BE[15];
    /* 0x436 */ u8 pad436[0x43C - 0x436];
    /* 0x43C */ ObjSlotInfo* P32 unk43C;
} Unk36614;

typedef struct {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 fwd; // id of the neighboring group past the route end (larger pos side; Route_StepFwd) / id сусідньої групи за кінцем маршруту (бік більшого pos; Route_StepFwd)
    /* 0x4 */ s16 back; // id of the neighboring group before the start (smaller pos side; Route_StepBack) / id сусідньої групи перед початком (бік меншого pos; Route_StepBack)
    /* 0x6 */ u8 pad6[2];
} Ent8;

typedef struct Ent12 {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 unk2; // index into gIdTables->refs / індекс у gIdTables->refs
    /* 0x4 */ s16 unk4;
    /* 0x6 */ s16 unk6; // direction sign / знак напрямку
    /* 0x8 */ s16 kind;
    /* 0xA */ s16 unkA;
} Ent12;

// Entry tables by id
// Таблиці записів за id
typedef struct {
    /* 0x00 */ u8 pad0[0x1C];
    /* 0x1C */ struct Unk39A08* P32 tbl32;
    /* 0x20 */ Ent8* P32 ents;
    /* 0x24 */ struct Ent104* P32 tbl104;
    /* 0x28 */ s16 tbl32Count;
    /* 0x2A */ s16 count;
    /* 0x2C */ s16 base;
    /* 0x2E */ u8 pad2E[2];
    /* 0x30 */ Ent12* P32 list;
    /* 0x34 */ Ent12* P32 items;
    /* 0x38 */ Ent12* P32 refs;
    /* 0x3C */ s16 listCount;
    /* 0x3E */ s16 itemCount;
    /* 0x40 */ s16 refCount;
} IdTables;

typedef struct {
    /* 0x0 */ u8 pad0[6];
    /* 0x6 */ s16 first;
    /* 0x8 */ s16 count;
} ItemGroup;

typedef struct {
    /* 0x0 */ u8 pad0[2];
    /* 0x2 */ s16 ref;
} RefHolder;

typedef struct {
    /* 0x00 */ u8 pad0[2];
    /* 0x02 */ s16 unk2;
    /* 0x04 */ u8 pad4[8];
    /* 0x0C */ s32 unkC;
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ s16 seg; // index into Ent32Holder.segs / індекс у Ent32Holder.segs
    /* 0x16 */ u8 pad16[0x1A - 0x16];
    /* 0x1A */ s16 lo; // range [lo, hi] / діапазон [lo, hi]
    /* 0x1C */ u8 pad1C[2];
    /* 0x1E */ s16 hi;
} Ent32;

// Route segment (0x1C bytes): its links are links[first .. first + n)
// Відрізок маршруту (0x1C байтів): його зв'язки — links[first .. first + n)
typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ s16 n;
    /* 0x12 */ s16 first;
    /* 0x14 */ u8 pad14[8];
} Seg1C;

// Segment link (0x10 bytes): field node — the node, or -1
// Зв'язок відрізка (0x10 байтів): поле node — вузол або -1
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s16 node;
    /* 0x06 */ u8 pad6[0xA];
} Link10;

typedef struct {
    /* 0x000 */ u8 pad0[0x108];
} Node108;

typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ u8 pad4[8];
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s16 unk10;
    /* 0x12 */ s16 count;
    /* 0x14 */ u8 pad14[0x2C - 0x14];
    /* 0x2C */ Ent32* P32 ents;
    /* 0x30 */ Seg1C* P32 segs;
    /* 0x34 */ u8 pad34[4];
    /* 0x38 */ Link10* P32 links;
    /* 0x3C */ Node108* P32 nodes;
} Ent32Holder;

typedef struct Ent24 {
    /* 0x00 */ s16 link; // id of the neighbor across this boundary / id сусіда через цю межу
    /* 0x02 */ s16 unk2; // > 0 — link lies toward larger pos (RouteGrp_FwdRoutes takes it, BackRoutes takes Ent104.next), otherwise the reverse / > 0 — link лежить у бік більшого pos (його бере RouteGrp_FwdRoutes, а BackRoutes — Ent104.next), інакше навпаки
    /* 0x04 */ s16 id;
    /* 0x06 */ s16 n[3]; // boundary plane normal (4.12) / нормаль площини межі (4.12)
    /* 0x0C */ s32 pt[3]; // point on the plane / точка на площині
} Ent24;

typedef struct {
    /* 0x000 */ u8 pad0[0x1E0];
    /* 0x1E0 */ s32 speed;
} Unk3A98C;

typedef struct {
    /* 0x0 */ s32 id;
    /* 0x4 */ s32 dir;
    /* 0x8 */ s32 unk8;
    /* 0xC */ s16 unkC; // id of the next section when dir <= 0 (-1 — none) / id наступної ділянки, коли dir <= 0 (-1 — немає)
    /* 0xE */ s16 unkE; // the same when dir > 0 / те саме, коли dir > 0
} TrackDirEnt;

typedef struct Ent120 Ent120;

typedef struct {
    /* 0x000 */ u16 unk0;
    /* 0x002 */ u8 pad2[0xBC - 0x2];
    /* 0x0BC */ u16 unkBC; // direction id / id напрямку
    /* 0x0BE */ u8 padBE[0x100 - 0xBE];
    /* 0x100 */ void* P32 unk100;
} Unk3AF9C;

// Loaded track file slot gTrkSlots (6 of them): file id and a buffer for each side
// Слот завантаженого файлу траси gTrkSlots (6 штук): id файлу й буфер для кожної зі сторін
typedef struct {
    /* 0x0 */ s32 id; // -1 — free / -1 — вільний
    /* 0x4 */ s32 side; // side that created the entry / сторона, що створила запис
    /* 0x8 */ s32 buf[2]; // file buffer for the side (0 — none) / буфер файлу для сторони (0 — немає)
} TrkSlot;

extern s16 D_800D6182[]; // = D_800D6170.count; kept for G (splat gives no ld symbol D_800D6170 because G asm does not reference it) / = D_800D6170.count; лишився для G (splat не дає ld символа D_800D6170, бо asm G на нього не посилається)

extern s32 D_8005B31C; // last used gTrkSlots index / останній зайнятий індекс gTrkSlots
extern s32 D_8005B320; // number of used gTrkSlots entries / кількість зайнятих записів gTrkSlots

extern TrkSlot gTrkSlots[];

void Obj_InitRouteEnt(Unk3AF9C* p, Racer* e, u32 k, Racer* x);

extern IdTables* P32 gIdTables;

void Route_ChooseFork(Unk36614* p);

s32 func_80037450(Unk36614* p);

typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ u8 pad4[0x10];
} Ent20;

// BSDT block entry (0x28 bytes): two points
// Запис блоку BSDT (0x28 байтів): дві точки
typedef struct Bsdt28 {
    /* 0x00 */ u16 unk0;
    /* 0x02 */ s16 kind; // low 4 bits — kind (func_8003A9D8), bit 9 — flag / молодші 4 біти — вид (func_8003A9D8), біт 9 — прапорець
    /* 0x04 */ s32 height; // of the wall above p0 / висота стінки над p0
    /* 0x08 */ s32 p0[3];
    /* 0x14 */ s32 p1[3];
    /* 0x20 */ s16 n[3]; // normal (4.12) / нормаль (4.12)
    /* 0x26 */ u16 slope; // the height grows along the segment: 1 — from p1, otherwise from p0 / висота зростає вздовж відрізка: 1 — від p1, інакше від p0
} Bsdt28;

typedef struct Ent20List {
    /* 0x00 */ s32 unk0; // group id in gIdTables->list / id групи в gIdTables->list
    /* 0x04 */ u8 pad4[0x8 - 0x4];
    /* 0x08 */ s32 unk8; // Ent120 entry id / id запису Ent120
    /* 0x0C */ s32 unkC; // 1 — neighbor by the edge direction sign / 1 — сусід за знаком напрямку ребра
    /* 0x10 */ s16 unk10; // 0 — a single route entry / 0 — один запис маршруту
    /* 0x12 */ s16 numRoutes;
    /* 0x14 */ u8 pad14[0x1C - 0x14];
    /* 0x1C */ s16 numMarks;
    /* 0x1E */ s16 count;
    /* 0x20 */ u8 pad20[0x2C - 0x20];
    /* 0x2C */ struct RouteEnt* P32 routes;
    /* 0x30 */ struct RouteSeg* P32 segs;
    /* 0x34 */ struct RouteNode* P32 nodes;
    /* 0x38 */ struct RouteZone* P32 zones; // section zones (Route_UpdateZone) / зони ділянок (Route_UpdateZone)
    /* 0x3C */ struct RoadSect* P32 blocks; // road blocks of 0x108 bytes each / блоки дороги по 0x108 байтів
    /* 0x40 */ struct Xsai14* P32 xsai; // XSAI block / блок XSAI
    /* 0x44 */ struct RouteMark {
        s16 unk0;
        s16 node; // node number from the section start / номер вузла від початку ділянки
    }* P32 marks;
    /* 0x48 */ Ent20* P32 ents;
    /* 0x4C */ u8 pad4C[0x4E - 0x4C];
    /* 0x4E */ s16 numEdges;
    /* 0x50 */ u8 pad50[0x5C - 0x50];
    /* 0x5C */ struct Edge14* P32 edges; // graph edges (Obj_FindRouteEdge) / ребра графа (Obj_FindRouteEdge)
    /* 0x60 */ struct Bsdt28* P32 unk60; // BSDT block / блок BSDT
    /* 0x64 */ u8* P32 unk64; // BZDT block / блок BZDT
    /* 0x68 */ struct Edge18List* P32 edgeList; // edges between Ent104 nodes (Route_FindEdge) / ребра між вузлами Ent104 (Route_FindEdge)
} Ent20List;

// XSAI block entry (Ent20List.xsai): a zone with two road sections and their Ent104 nodes
// Запис блоку XSAI (Ent20List.xsai): зона з двома ділянками дороги та їхні вузли Ent104
typedef struct Xsai14 {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s16 sectA; // index into Ent20List.blocks, -1 — none / індекс у Ent20List.blocks, -1 — немає
    /* 0x06 */ s16 sectB;
    /* 0x08 */ u8 pad8[2];
    /* 0x0A */ s16 idA; // id of the Ent24 node on the sectA side / id вузла Ent24 на боці sectA
    /* 0x0C */ s16 idB;
    /* 0x0E */ u8 padE[6];
} Xsai14;

// Route node: a plane with directions r0, dir, r1 (4.12 rows; r1 — along the node) and origin org,
// length len along r1 and tilt angle
// Вузол маршруту: площина з напрямками r0, dir, r1 (рядки 4.12; r1 — уздовж вузла) і початком org,
// довжина len уздовж r1 і кут нахилу
typedef struct RouteNode {
    /* 0x00 */ s16 idx;
    /* 0x02 */ s16 r0[3];
    /* 0x08 */ s16 dir[3];
    /* 0x0E */ s16 r1[3];
    /* 0x14 */ s32 org[3];
    /* 0x20 */ s32 len;
    /* 0x24 */ s16 ang;
    /* 0x26 */ s8 unk26; // lateral offset of the node middle (<< 13) for the forward direction / бічний зсув середини вузла (<< 13) для напрямку вперед
    /* 0x27 */ s8 unk27; // the same for the backward direction / те саме для напрямку назад
    /* 0x28 */ s32 start; // distance from the route start / відстань від початку маршруту
    /* 0x2C */ u8 zoneRefs[2][2]; // {first ZoneRef, count}: [0] — for lateral offset < 0, [1] — for >= 0 / {перший ZoneRef, кількість}: [0] — для бічного зсуву < 0, [1] — для >= 0
    /* 0x30 */ u8 width[2]; // half-widths of the road to the right and to the left, units of 0.5 / пів ширини дороги праворуч і ліворуч, одиниця 0,5
    /* 0x32 */ s16 mark; // mark (Route_AdvanceTo writes the node to Racer.markNode) / позначка (Route_AdvanceTo записує вузол у Racer.markNode)
} RouteNode;

// Zone on a route section (0x10 bytes): segment start..end and a block in Ent20List.blocks (negative — none)
// Зона на ділянці маршруту (0x10 байтів): відрізок start..end і блок у Ent20List.blocks (від'ємний — немає)
typedef struct RouteZone {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ s16 block;
    /* 0x6 */ u8 pad6[2];
    /* 0x8 */ s32 start;
    /* 0xC */ s32 end;
} RouteZone;

typedef struct RouteSeg {
    /* 0x00 */ u8 pad0[8];
    /* 0x08 */ s16 first; // first node in Ent20List.nodes / перший вузол у Ent20List.nodes
    /* 0x0A */ s16 count; // nodes in the section / вузлів у ділянці
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s16 numZones; // zones in Ent20List.zones / зон у Ent20List.zones
    /* 0x12 */ s16 firstZone;
    /* 0x14 */ s16 firstMark; // first mark in Ent20List.marks / перша позначка в Ent20List.marks
    /* 0x16 */ s16 numMarks; // marks (one per 50 distance units) / позначок (по одній на 50 одиниць відстані)
    /* 0x18 */ u8 pad18[0x1C - 0x18];
} RouteSeg;

// Route in a group: key (upper and lower halves), section and distance bounds
// Маршрут у групі: ключ (старша й молодша половини), ділянка й межі по відстані
typedef struct RouteEnt {
    /* 0x00 */ u8 pad0[2];
    /* 0x02 */ s16 hi;
    /* 0x04 */ u8 pad4[8];
    /* 0x0C */ s32 lo;
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ s16 seg;
    /* 0x16 */ u8 pad16[2];
    /* 0x18 */ s32 start;
    /* 0x1C */ s32 len;
} RouteEnt;

// Value from the zone block (UnkEE68.ent)
// Значення з блоку зони (UnkEE68.ent)
typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ u8 pad4[4];
    /* 0x8 */ u16 unk8;
    /* 0xA */ u8 padA[2];
} UnkEE68Ent;

// Object's route motion state (Obj1F0 + 0x174)
// Стан руху об'єкта маршрутом (Obj1F0 + 0x174)
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ struct RouteZone* P32 zone; // current route zone (Route_UpdateZone) / поточна зона маршруту (Route_UpdateZone)
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 flags;
    /* 0x14 */ s16 unk14[2]; // func_8003E67C result / результат func_8003E67C
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ UnkEE68Ent ent[2]; // copy of RoadSide.w/unk4 from the zone block / копія RoadSide.w/unk4 з блоку зони
    /* 0x34 */ s32 unk34; // copy of RoadSect.unk4 / копія RoadSect.unk4
} UnkEE68;

// Part of Racer from offset 0xAC
// Частина Racer від зміщення 0xAC
typedef struct {
    /* 0x000 */ u16 unk0; // low 5 bits — player, upper — type / молодші 5 бітів — гравець, старші — тип
    /* 0x002 */ u8 pad2[2];
    /* 0x004 */ s32 unk4; // slot by route position (Blk_FindNearObj), -1 — none / слот за позицією на маршруті (Blk_FindNearObj), -1 — немає
    /* 0x008 */ s32 unk8;
    /* 0x00C */ FixVec3 pt; // point on the route (16.16) / точка на маршруті (16.16)
    /* 0x018 */ s32 corner[8][3]; // box corners (16.16) / кути паралелепіпеда (16.16)
    /* 0x078 */ u8 pad78[4];
    /* 0x07C */ s32 unk7C; // 0x7C–0x98 — Racer.unk128–unk144 / 0x7C–0x98 — Racer.unk128–unk144
    /* 0x080 */ s32 unk80;
    /* 0x084 */ s32 unk84;
    /* 0x088 */ s32 unk88;
    /* 0x08C */ s32 unk8C;
    /* 0x090 */ u8 pad90[4];
    /* 0x094 */ s16 unk94; // visibility flag (Obj_CheckVisible) / ознака видимості (Obj_CheckVisible)
    /* 0x096 */ s16 unk96;
    /* 0x098 */ s32 unk98; // distance along the track / відстань уздовж траси
    /* 0x09C */ RouteAt at;
    /* 0x0BC */ RoutePos route; // pos — position along the route (22.10) / pos — позиція вздовж маршруту (22.10)
    /* 0x0C8 */ UnkEE68 trk; // route motion state (Obj1F0.trk); flags bit 7 — write the marked node to Racer.markNode (Route_AdvanceTo) / стан руху маршрутом (Obj1F0.trk); у flags біт 7 — записати вузол з позначкою в Racer.markNode (Route_AdvanceTo)
    /* 0x100 */ Ent120* P32 unk100;
} RacerSub;

// RacerSub part of a racer or object o (from 0xAC)
// Частина RacerSub гонщика чи об'єкта o (з 0xAC)
#define RACER_SUB(o) ((RacerSub*)((u8*)(o) + 0xAC))
// The object that RacerSub part s belongs to
// Об'єкт, до якого належить частина RacerSub s
#define SUB_OWNER(s) ((Racer*)((u8*)(s) - 0xAC))

// Contact with a surface (kind 8), passed to func_800AF3B0 where objects pass their RacerSub
// Контакт із поверхнею (вид 8): у func_800AF3B0 передають його там, де для об'єктів — їхній RacerSub
typedef struct {
    /* 0x00 */ u16 id; // 8 << 5 — as in RacerSub.unk0 / 8 << 5 — як у RacerSub.unk0
    /* 0x02 */ s16 flags;
    /* 0x04 */ s32 dist;
    /* 0x08 */ s32 pt[3]; // point on the surface (16.16) / точка на поверхні (16.16)
} SurfHit;

void Obj_UpdateRouteEnt(RacerSub* p, u32 k, Racer* e, Racer* x);

s32 Route_IsEndInDir(RouteAt* at, s32 dir);
RouteNode* Route_AdvanceTo(RacerSub* o, RouteAt* at, s32* pos); // returns the new node / повертає новий вузол
extern s32 gPlayerAtRouteEnd; // player reached the route end (Route_AdvanceTo) / гравець дійшов до кінця маршруту (Route_AdvanceTo)
void RoutePos_FromAt(u8* a, RouteAt* at, RoutePos* c);
void RouteNode_Project(s32* pos, RouteNode* m, s32* a, s32* b);
s32 RouteNode_ProjFromEdge(s32 a, s32 b, RouteNode* m, s32* pos);

typedef struct Unk39A08 {
    /* 0x00 */ s32 id;
    /* 0x04 */ s16 kind;
    /* 0x06 */ u8 pad6[6];
    /* 0x0C */ Ent20List* P32 list;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ u8 pad14[8];
    /* 0x1C */ s32 unk1C;
} Unk39A08;

Unk39A08* func_80039A08(s32 key);

typedef struct {
    /* 0x0 */ u8 pad0[2];
    /* 0x2 */ s16 kind;
    /* 0x4 */ u8 pad4[8];
    /* 0xC */ s32 seg;
} UnkC520Src;

typedef struct {
    /* 0x0 */ u8 pad0[0xC];
    /* 0xC */ s32 unkC;
} UnkC520Val;

typedef struct {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ UnkC520Src* P32 src;
    /* 0x8 */ UnkC520Val* P32 val;
} UnkC520;

// Copy of the Obj1F0 + 0x148 block (object route)
// Копія блоку Obj1F0 + 0x148 (маршрут об'єкта)
typedef struct {
    /* 0x00 */ s32* P32 unk0;
    /* 0x04 */ s16* P32 unk4;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ u8 pad10[0x10];
} UnkEE68b;

typedef struct {
    /* 0x000 */ u8 pad0[0x9C];
    /* 0x09C */ s32 ptrs[4];
    /* 0x0AC */ u16 unkAC;
    /* 0x0AE */ u8 padAE[0xB8 - 0xAE];
    /* 0x0B8 */ u8 unkB8[0x10];
    /* 0x0C8 */ s32 optPtrs[4];
    /* 0x0D8 */ u8 padD8[0x140 - 0xD8];
    /* 0x140 */ s16 unk140;
    /* 0x142 */ u8 pad142[0x148 - 0x142];
    /* 0x148 */ Ent20List* P32 unk148; // 0x148..0x168 — RouteAt (see RouteObj_Step) / 0x148..0x168 — RouteAt (див. RouteObj_Step)
    /* 0x14C */ s16* P32 unk14C;
    /* 0x150 */ s32 unk150;
    /* 0x154 */ struct RouteNode* P32 unk154; // RouteAt.node
    /* 0x158 */ u8 pad158[0x168 - 0x158];
    /* 0x168 */ u16 unk168; // start of a 12-byte block (see Route_UpdateZone) / початок 12-байтного блоку (див. Route_UpdateZone)
    /* 0x16A */ u16 unk16A; // route type: upper half of RoutePos.key at 0x168 / тип маршруту: старша половина RoutePos.key за 0x168
    /* 0x16C */ u8 pad16C[0x174 - 0x16C];
    /* 0x174 */ UnkEE68 trk;
    /* 0x1AC */ struct Ent120* P32 unk1AC; // current route entry / поточний запис маршруту
    /* 0x1B0 */ u8 pad1B0[0x1C2 - 0x1B0];
    /* 0x1C2 */ u8 unk1C2[0x1EC - 0x1C2];
    /* 0x1EC */ u8* P32 unk1EC; // unk16A != 1: pairs {first ZoneRef, count} (RouteNode.zoneRefs), -1 — not determined yet; unk16A == 1: 0x1EC..0x1F7 is Hit1EC / unk16A != 1: пари {перший ZoneRef, кількість} (RouteNode.zoneRefs), -1 — ще не визначено; unk16A == 1: 0x1EC..0x1F7 займає Hit1EC
    /* 0x1F0 */ struct ZoneRef* P32 unk1F0; // current ZoneRef (as Obj3A9D8.unk1F0) or, when the block is read as Hit1EC, &v (0x1F4); 0 — none, -1 — not determined yet / поточний ZoneRef (як Obj3A9D8.unk1F0) або, якщо блок читати як Hit1EC, &v (0x1F4); 0 — немає, -1 — ще не визначено
    /* 0x1F4 */ u16 unk1F4;
    /* 0x1F6 */ u8 unk1F6;
    /* 0x1F7 */ u8 unk1F7;
} Obj1F0;

typedef struct Ent104 {
    /* 0x00 */ s16 id;
    /* 0x02 */ s16 count; // boundaries in ents / меж у ents
    /* 0x04 */ u8 pad4[2];
    /* 0x06 */ s16 next; // default neighbor: without a boundary — both ways; with one — on the side opposite Ent24.link (sign of Ent24.unk2), so fwd/back do not fit here / типовий сусід: без межі — в обидва боки; з межею — з боку, протилежного Ent24.link (знак Ent24.unk2), тож fwd/back тут не підходять
    /* 0x08 */ Ent24 ents[4];
} Ent104;

Ent104* func_80039AFC(s32 id);

s32 Route_FindInterval(void* a, struct Ent104* b, Ent24* P32* c, Ent24* P32* d, s32 e);

// Route entry for a track node (0x78 bytes, element of D_800D6170.ents): node id (TrackJunction), neighbor nodes links,
// sections ids and directions dirs (Route_FindDir); the racer object's +0x1AC points to it.
// Запис маршруту для вузла траси (0x78 байтів, елемент D_800D6170.ents): id вузла (TrackJunction), сусідні вузли links,
// ділянки ids і напрямки dirs (Route_FindDir); на нього вказує +0x1AC об'єкта гонщика.
struct Ent120 {
    /* 0x00 */ s32 id;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 dirCount; // filled dirs / заповнених dirs
    /* 0x10 */ s32 count; // filled ids and links / заповнених ids і links
    /* 0x14 */ TrackDirEnt dirs[4]; // travel directions along the sections / напрямки руху по ділянках
    /* 0x54 */ s32 ids[4]; // track sections (TrackSeg) of this entry / ділянки траси (TrackSeg) цього запису
    /* 0x64 */ s32 links[4]; // neighbor node ids, -1 — none / id сусідніх вузлів, -1 — немає
    /* 0x74 */ u8 pad74[2];
    /* 0x76 */ u16 players; // one bit per player on the section / біт на кожного гравця, що на ділянці
};

// Start or finish mark from the race config («[START]», «[FINISH]», 0x1C-byte block)
// Позначка старту чи фінішу з конфігурації гонки («[START]», «[FINISH]», блок 0x1C байтів)
typedef struct {
    /* 0x0 */ s32 id; // route entry id / id запису маршруту
    /* 0x4 */ s32 pos; // line position (16.16) / позиція лінії (16.16)
    /* 0x8 */ s32 dir;
    /* 0xC */ s32 seg; // section id (-1 — any) / id ділянки (-1 — будь-яка)
    // «[START_CHECKER]» / «[FINISH_CHECKER]»: flag on the track
    // «[START_CHECKER]» / «[FINISH_CHECKER]»: прапорець на трасі
    /* 0x10 */ s32 chkId; // flag object id (slot block, sae.c) / id об'єкта-прапорця (блок слота, sae.c)
    /* 0x14 */ s32 chkPart; // model part highlighted by Model_HighlightFace / частина моделі, яку підсвічує Model_HighlightFace
    /* 0x18 */ s32 chkFace; // face of part chkPart / грань частини chkPart
} RaceMark;

extern RaceMark* P32 gActiveMark; // START or FINISH whose flag has just been loaded (sae.c); NULL — none / START чи FINISH, прапорець якого щойно завантажено (sae.c); NULL — немає

typedef struct {
    /* 0x00 */ s32* P32 unk0; // block of [START], [FINISH] and section entries (func_8006A0C8) / блок записів [START], [FINISH] і ділянок (func_8006A0C8)
    /* 0x04 */ s32 unk4; // «[RMAGIC]»
    /* 0x08 */ s16 unk8; // number of «[NUM_ENTRIES]» entries / кількість записів «[NUM_ENTRIES]»
    /* 0x0A */ s16 unkA; // «[VEHICLE_DEFAULT_DENSITY]»
    /* 0x0C */ s16 unkC; // «[VEHICLE_DEFAULT_RATE]»
    /* 0x0E */ s16 unkE; // «[REACTIVE_DEFAULT_DENSITY]»
    /* 0x10 */ s16 unk10; // «[REACTIVE_DEFAULT_RATE]»
    /* 0x12 */ s16 count; // «[RACEINTS]»
    /* 0x14 */ RaceMark* P32 start;
    /* 0x18 */ RaceMark* P32 finish; // = D_800D6188
    /* 0x1C */ u8* P32 text; // race section text / текст розділу гонки
    /* 0x20 */ s32 textLen;
    /* 0x24 */ Ent120* P32 ents;
} Unk6170;

extern Unk6170 D_800D6170;

s32 func_800374D4(Unk36614* p, s32 on);
Ent8* IdTables_Find(s32 id);
Ent12* IdTables_FindInList(s32 id);
s32 IdTables_CollectKind(ItemGroup* g, s32 kind, Ent12* P32* out, s32 max);
Ent12* func_80039C38(RefHolder* p);
Ent32* func_80039C90(Ent32Holder* h, s32 x);
Ent24* func_8003A37C(Ent104* l, s32 id);
s32 func_8003A98C(s32 v, Unk3A98C* o);
void Obj_SetRouteEnt(Unk3AF9C* p, s32 flag, Racer* x);
s32 func_8003B96C(Racer* r);
Ent20* func_8003C494(s32 id, s32 key);
s32 func_8003C520(UnkC520* p);
void Obj_RelocateZoneRefs(Obj1F0* o, s32 d);
void func_8003D7C4(Obj1F0* o, s32 d);
s32 func_8003DDB0(Obj1F0* o);
void RouteObj_Step(Obj1F0* o);

void Obj_SetNodeZoneRefs(Obj1F0* o);
Ent120* Route_Find(s32 id);
s32 Route_HasSeg(Ent120* p, s32 id);

Ent120* Route_FindLinked(Ent120* l, s32 id);

void Obj_FindRouteEdge(Obj1F0* o, s32 x);

TrackDirEnt* Route_FindDir(Ent120* l, s32 id);

Unk39A08* func_8003B9A8(s32 a, s32 b);
void func_8003DF54(Obj1F0* o, s32 reset, s32 x);
void Obj_StepRouteAll(void);
Ent120* Route_FindByDir(s32 id);

s32 Obj_CheckVisible(RacerSub* o);

s32 Racer_HasRouteDir(RacerSub* p);
void Route_PointAhead(void* o, s32 dist, s32 ofs, s32 dir, RouteAt* at, s32* out, RouteAt* res);

RouteNode* Route_AdvanceBy(void* o, RouteAt* at, s32 d);
s32 Route_DirAt(void* o, s32 b, s32 c, RouteAt* at, s16* out);
s32 Route_AtFromPos(RoutePos* p, RouteAt* at);
u8 Route_UpdateMove(Obj1F0* o, s32 reset, UnkEE68b* b, s32 c);
s32 Racer_TrackDist(RacerSub* p);

#endif // ROUTE_H
