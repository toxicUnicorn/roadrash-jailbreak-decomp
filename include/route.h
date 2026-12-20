#ifndef ROUTE_H
#define ROUTE_H

// Routes and track tables: id tables, route nodes, sections and zones, object motion along routes, race start
// and finish marks (trkload.c)
// Маршрути й таблиці траси: таблиці за id, вузли, ділянки й зони маршруту, рух об'єктів маршрутом, позначки
// старту й фінішу (trkload.c)
#include "common.h"
#include "game.h"
#include "main.h"

struct SegTag {
    /* 0x0 */ u8 pad0[6];
    /* 0x6 */ s16 unk6;
};

typedef struct FollowObj {
    /* 0x00 */ u16 unk0; // upper bits — kind, low 5 — index / старші біти — вид, молодші 5 — індекс
    /* 0x02 */ u8 pad2[0xC0 - 0x2];
    /* 0xC0 */ s32 unkC0;
} FollowObj;

typedef struct RouteMover {
    /* 0x000 */ u8 pad0[0x34];
    /* 0x034 */ u32 partFlags; // 4-bit fields / поля по 4 біти
    /* 0x038 */ u8 pad38[0xAC - 0x38];
    /* 0x0AC */ u16 id;
    /* 0x0AE */ u8 padAE[0xB8 - 0xAE];
    /* 0x0B8 */ u8 pos[0x144 - 0xB8];
    /* 0x144 */ s32 trackDist;
    /* 0x148 */ struct RouteList* P32 unk148; // 0x148..0x168 — RouteAt, as in RouteObj / 0x148..0x168 — RouteAt, як в RouteObj
    /* 0x14C */ s16* P32 unk14C;
    /* 0x150 */ struct SegTag* P32 seg;
    /* 0x154 */ struct RouteNode* P32 node; // RouteAt.node
    /* 0x158 */ s32 side;
    /* 0x15C */ s32 unk15C;
    /* 0x160 */ u8 pad160[0x164 - 0x160];
    /* 0x164 */ s32 unk164;
    /* 0x168 */ RoutePos route;
    /* 0x174 */ s32 road; // = RouteObj.trk.unk0
    /* 0x178 */ u8 pad178[0x184 - 0x178];
    /* 0x184 */ u32 flags;
    /* 0x188 */ u8 pad188[0x1AC - 0x188];
    /* 0x1AC */ struct RouteEntry* P32 routeEnt; // current route entry / поточний запис маршруту
    /* 0x1B0 */ u8 pad1B0[0x1C2 - 0x1B0];
    /* 0x1C2 */ u8 moveDir[0x1E0 - 0x1C2];
    /* 0x1E0 */ s32 speed;
    /* 0x1E4 */ u8 pad1E4[0x1E8 - 0x1E4];
    /* 0x1E8 */ s32 unk1E8;
    /* 0x1EC */ u8 pad1EC[0x204 - 0x1EC];
    /* 0x204 */ s16 unk204[3][3]; // previous rot[0..2] (as in Racer) / попередня rot[0..2] (як у Racer)
    /* 0x216 */ u8 pad216[0x228 - 0x216];
    /* 0x228 */ u32 unk228;
    /* 0x22C */ u8 pad22C[0x230 - 0x22C];
    /* 0x230 */ u32 input;
    /* 0x234 */ u32 rideFlags;
    /* 0x238 */ u32 unk238;
    /* 0x23C */ u8 pad23C[0x244 - 0x23C];
    /* 0x244 */ s32 unk244;
    /* 0x248 */ u8 pad248[0x33C - 0x248];
    /* 0x33C */ struct RouteNode* P32 markNode; // marked route node (Route_AdvanceTo) / вузол маршруту з позначкою (Route_AdvanceTo)
    /* 0x340 */ struct FollowObj* P32 unk340;
    /* 0x344 */ u8 pad344[0x358 - 0x344];
    /* 0x358 */ struct RouteMover* P32 partner; // trailer or passenger / причіп або пасажир
    /* 0x35C */ u8 pad35C[0x3B2 - 0x35C];
    /* 0x3B2 */ s8 numHits; // number of unk3BE entries / кількість записів unk3BE
    /* 0x3B3 */ s8 forkChoice; // remembered fork choice (Route_ChooseBranch), -1 — none / запам'ятований вибір розгалуження (Route_ChooseBranch), -1 — немає
    /* 0x3B4 */ struct RouteGroup* P32 forkGrp; // for which fork (RouteAt.unk18) / для якого розгалуження (RouteAt.unk18)
    /* 0x3B8 */ struct RouteGroup* P32 forkItem; // RouteAt.item
    /* 0x3BC */ u8 pad3BC[0x3BE - 0x3BC];
    /* 0x3BE */ struct {
        u16 id; // racer in gRacerTbl; 0xE0 — none / гонщик у gRacerTbl; 0xE0 — немає
        u8 pad2[6];
    } unk3BE[15];
    /* 0x436 */ u8 pad436[0x43C - 0x436];
    /* 0x43C */ ObjSlotInfo* P32 slot;
} RouteMover;

typedef struct {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 fwd; // id of the neighboring group past the route end (larger pos side; Route_StepFwd) / id сусідньої групи за кінцем маршруту (бік більшого pos; Route_StepFwd)
    /* 0x4 */ s16 back; // id of the neighboring group before the start (smaller pos side; Route_StepBack) / id сусідньої групи перед початком (бік меншого pos; Route_StepBack)
    /* 0x6 */ u8 pad6[2];
} RouteLinkEnt;

typedef struct RouteGroup {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 ref; // index into gIdTables->refs / індекс у gIdTables->refs
    /* 0x4 */ s16 segOfs;
    /* 0x6 */ s16 dir; // direction sign / знак напрямку
    /* 0x8 */ s16 kind;
    /* 0xA */ s16 unkA;
} RouteGroup;

// Entry tables by id
// Таблиці записів за id
typedef struct {
    /* 0x00 */ u8 pad0[0x1C];
    /* 0x1C */ struct TrkEnt* P32 tbl32;
    /* 0x20 */ RouteLinkEnt* P32 ents;
    /* 0x24 */ struct TrkLinks* P32 tbl104;
    /* 0x28 */ s16 tbl32Count;
    /* 0x2A */ s16 count;
    /* 0x2C */ s16 base;
    /* 0x2E */ u8 pad2E[2];
    /* 0x30 */ RouteGroup* P32 list;
    /* 0x34 */ RouteGroup* P32 items;
    /* 0x38 */ RouteGroup* P32 refs;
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
    /* 0x14 */ s16 seg; // index into RouteFinder.segs / індекс у RouteFinder.segs
    /* 0x16 */ u8 pad16[0x1A - 0x16];
    /* 0x1A */ s16 lo; // range [lo, hi] / діапазон [lo, hi]
    /* 0x1C */ u8 pad1C[2];
    /* 0x1E */ s16 hi;
} RouteFindEnt;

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
    /* 0x2C */ RouteFindEnt* P32 ents;
    /* 0x30 */ Seg1C* P32 segs;
    /* 0x34 */ u8 pad34[4];
    /* 0x38 */ Link10* P32 links;
    /* 0x3C */ Node108* P32 nodes;
} RouteFinder;

typedef struct TrkLink {
    /* 0x00 */ s16 link; // id of the neighbor across this boundary / id сусіда через цю межу
    /* 0x02 */ s16 dir; // > 0 — link lies toward larger pos (RouteGrp_FwdRoutes takes it, BackRoutes takes TrkLinks.next), otherwise the reverse / > 0 — link лежить у бік більшого pos (його бере RouteGrp_FwdRoutes, а BackRoutes — TrkLinks.next), інакше навпаки
    /* 0x04 */ s16 id;
    /* 0x06 */ s16 n[3]; // boundary plane normal (4.12) / нормаль площини межі (4.12)
    /* 0x0C */ s32 pt[3]; // point on the plane / точка на площині
} TrkLink;

typedef struct {
    /* 0x000 */ u8 pad0[0x1E0];
    /* 0x1E0 */ s32 speed;
} SpeedObj;

typedef struct {
    /* 0x0 */ s32 id;
    /* 0x4 */ s32 dir;
    /* 0x8 */ s32 unk8;
    /* 0xC */ s16 unkC; // id of the next section when dir <= 0 (-1 — none) / id наступної ділянки, коли dir <= 0 (-1 — немає)
    /* 0xE */ s16 unkE; // the same when dir > 0 / те саме, коли dir > 0
} TrackDirEnt;

typedef struct RouteEntry RouteEntry;

typedef struct {
    /* 0x000 */ u16 id;
    /* 0x002 */ u8 pad2[0xBC - 0x2];
    /* 0x0BC */ u16 routeKey; // direction id / id напрямку
    /* 0x0BE */ u8 padBE[0x100 - 0xBE];
    /* 0x100 */ void* P32 routeEnt;
} RouteEntObj;

// Loaded track file slot gTrkSlots (6 of them): file id and a buffer for each side
// Слот завантаженого файлу траси gTrkSlots (6 штук): id файлу й буфер для кожної зі сторін
typedef struct {
    /* 0x0 */ s32 id; // -1 — free / -1 — вільний
    /* 0x4 */ s32 side; // side that created the entry / сторона, що створила запис
    /* 0x8 */ s32 buf[2]; // file buffer for the side (0 — none) / буфер файлу для сторони (0 — немає)
} TrkSlot;

extern s16 gRaceCfgCount[]; // = gRaceCfg.count; kept for G (splat gives no ld symbol gRaceCfg because G asm does not reference it) / = gRaceCfg.count; лишився для G (splat не дає ld символа gRaceCfg, бо asm G на нього не посилається)

extern s32 gLastTrkSlot; // last used gTrkSlots index / останній зайнятий індекс gTrkSlots
extern s32 gNumTrkSlots; // number of used gTrkSlots entries / кількість зайнятих записів gTrkSlots

extern TrkSlot gTrkSlots[];

void Obj_InitRouteEnt(RouteEntObj* p, Racer* e, u32 k, Racer* x);

extern IdTables* P32 gIdTables;

void Route_ChooseFork(RouteMover* p);

s32 Obj_StepRoute(RouteMover* p);

typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ u8 pad4[0x10];
} TrkItem;

// BSDT block entry (0x28 bytes): two points
// Запис блоку BSDT (0x28 байтів): дві точки
typedef struct Bsdt28 {
    /* 0x00 */ u16 unk0;
    /* 0x02 */ s16 kind; // low 4 bits — kind (Obj_UpdateShade), bit 9 — flag / молодші 4 біти — вид (Obj_UpdateShade), біт 9 — прапорець
    /* 0x04 */ s32 height; // of the wall above p0 / висота стінки над p0
    /* 0x08 */ s32 p0[3];
    /* 0x14 */ s32 p1[3];
    /* 0x20 */ s16 n[3]; // normal (4.12) / нормаль (4.12)
    /* 0x26 */ u16 slope; // the height grows along the segment: 1 — from p1, otherwise from p0 / висота зростає вздовж відрізка: 1 — від p1, інакше від p0
} Bsdt28;

typedef struct RouteList {
    /* 0x00 */ s32 blockId; // group id in gIdTables->list / id групи в gIdTables->list
    /* 0x04 */ u8 pad4[0x8 - 0x4];
    /* 0x08 */ s32 forkId; // RouteEntry entry id / id запису RouteEntry
    /* 0x0C */ s32 isFork; // 1 — neighbor by the edge direction sign / 1 — сусід за знаком напрямку ребра
    /* 0x10 */ s16 keyType; // 0 — a single route entry / 0 — один запис маршруту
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
        s16 blockId;
        s16 node; // node number from the section start / номер вузла від початку ділянки
    }* P32 marks;
    /* 0x48 */ TrkItem* P32 ents;
    /* 0x4C */ u8 pad4C[0x4E - 0x4C];
    /* 0x4E */ s16 numEdges;
    /* 0x50 */ u8 pad50[0x5C - 0x50];
    /* 0x5C */ struct Edge14* P32 edges; // graph edges (Obj_FindRouteEdge) / ребра графа (Obj_FindRouteEdge)
    /* 0x60 */ struct Bsdt28* P32 zoneLines; // BSDT block / блок BSDT
    /* 0x64 */ u8* P32 zoneRefTbl; // BZDT block / блок BZDT
    /* 0x68 */ struct Edge18List* P32 edgeList; // edges between TrkLinks nodes (Route_FindEdge) / ребра між вузлами TrkLinks (Route_FindEdge)
} RouteList;

// XSAI block entry (RouteList.xsai): a zone with two road sections and their TrkLinks nodes
// Запис блоку XSAI (RouteList.xsai): зона з двома ділянками дороги та їхні вузли TrkLinks
typedef struct Xsai14 {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s16 sectA; // index into RouteList.blocks, -1 — none / індекс у RouteList.blocks, -1 — немає
    /* 0x06 */ s16 sectB;
    /* 0x08 */ u8 pad8[2];
    /* 0x0A */ s16 idA; // id of the TrkLink node on the sectA side / id вузла TrkLink на боці sectA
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

// Zone on a route section (0x10 bytes): segment start..end and a block in RouteList.blocks (negative — none)
// Зона на ділянці маршруту (0x10 байтів): відрізок start..end і блок у RouteList.blocks (від'ємний — немає)
typedef struct RouteZone {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ s16 block;
    /* 0x6 */ u8 pad6[2];
    /* 0x8 */ s32 start;
    /* 0xC */ s32 end;
} RouteZone;

typedef struct RouteSeg {
    /* 0x00 */ u8 pad0[8];
    /* 0x08 */ s16 first; // first node in RouteList.nodes / перший вузол у RouteList.nodes
    /* 0x0A */ s16 count; // nodes in the section / вузлів у ділянці
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s16 numZones; // zones in RouteList.zones / зон у RouteList.zones
    /* 0x12 */ s16 firstZone;
    /* 0x14 */ s16 firstMark; // first mark in RouteList.marks / перша позначка в RouteList.marks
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

// Value from the zone block (RouteTrack.ent)
// Значення з блоку зони (RouteTrack.ent)
typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ u8 pad4[4];
    /* 0x8 */ u16 numLanes;
    /* 0xA */ u8 padA[2];
} RoadLanes;

// Object's route motion state (RouteObj + 0x174)
// Стан руху об'єкта маршрутом (RouteObj + 0x174)
typedef struct {
    /* 0x00 */ s32 sect;
    /* 0x04 */ struct RouteZone* P32 zone; // current route zone (Route_UpdateZone) / поточна зона маршруту (Route_UpdateZone)
    /* 0x08 */ s32 seg;
    /* 0x0C */ s32 node;
    /* 0x10 */ s32 flags;
    /* 0x14 */ s16 hit[2]; // RoadSect_Classify result / результат RoadSect_Classify
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ RoadLanes ent[2]; // copy of RoadSide.w/unk4 from the zone block / копія RoadSide.w/unk4 з блоку зони
    /* 0x34 */ s32 laneWidth; // copy of RoadSect.unk4 / копія RoadSect.unk4
} RouteTrack;

// Part of Racer from offset 0xAC
// Частина Racer від зміщення 0xAC
typedef struct {
    /* 0x000 */ u16 id; // low 5 bits — player, upper — type / молодші 5 бітів — гравець, старші — тип
    /* 0x002 */ u8 pad2[2];
    /* 0x004 */ s32 section; // slot by route position (Blk_FindNearObj), -1 — none / слот за позицією на маршруті (Blk_FindNearObj), -1 — немає
    /* 0x008 */ s32 unk8;
    /* 0x00C */ FixVec3 pt; // point on the route (16.16) / точка на маршруті (16.16)
    /* 0x018 */ s32 corner[8][3]; // box corners (16.16) / кути паралелепіпеда (16.16)
    /* 0x078 */ u8 pad78[4];
    /* 0x07C */ s32 headCos; // 0x7C–0x98 — Racer.headCos–trackDist / 0x7C–0x98 — Racer.headCos–trackDist
    /* 0x080 */ s32 headSin;
    /* 0x084 */ s32 halfWidth;
    /* 0x088 */ s32 halfLength;
    /* 0x08C */ s32 height;
    /* 0x090 */ u8 pad90[4];
    /* 0x094 */ s16 active; // visibility flag (Obj_CheckVisible) / ознака видимості (Obj_CheckVisible)
    /* 0x096 */ s16 unk96;
    /* 0x098 */ s32 trackDist; // distance along the track / відстань уздовж траси
    /* 0x09C */ RouteAt at;
    /* 0x0BC */ RoutePos route; // pos — position along the route (22.10) / pos — позиція вздовж маршруту (22.10)
    /* 0x0C8 */ RouteTrack trk; // route motion state (RouteObj.trk); flags bit 7 — write the marked node to Racer.markNode (Route_AdvanceTo) / стан руху маршрутом (RouteObj.trk); у flags біт 7 — записати вузол з позначкою в Racer.markNode (Route_AdvanceTo)
    /* 0x100 */ RouteEntry* P32 routeEnt;
} RacerSub;

// RacerSub part of a racer or object o (from 0xAC)
// Частина RacerSub гонщика чи об'єкта o (з 0xAC)
#define RACER_SUB(o) ((RacerSub*)((u8*)(o) + 0xAC))
// The object that RacerSub part s belongs to
// Об'єкт, до якого належить частина RacerSub s
#define SUB_OWNER(s) ((Racer*)((u8*)(s) - 0xAC))

// Contact with a surface (kind 8), passed to Racer_ResolveHit where objects pass their RacerSub
// Контакт із поверхнею (вид 8): у Racer_ResolveHit передають його там, де для об'єктів — їхній RacerSub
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

typedef struct TrkEnt {
    /* 0x00 */ s32 id;
    /* 0x04 */ s16 kind;
    /* 0x06 */ u8 pad6[6];
    /* 0x0C */ RouteList* P32 list;
    /* 0x10 */ s32 pairA;
    /* 0x14 */ u8 pad14[8];
    /* 0x1C */ s32 pairB;
} TrkEnt;

TrkEnt* TrkEnt_Get(s32 key);

typedef struct {
    /* 0x0 */ u8 pad0[2];
    /* 0x2 */ s16 kind;
    /* 0x4 */ u8 pad4[8];
    /* 0xC */ s32 seg;
} SegLenSrc;

typedef struct {
    /* 0x0 */ u8 pad0[0xC];
    /* 0xC */ s32 unkC;
} SegLenVal;

typedef struct {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ SegLenSrc* P32 src;
    /* 0x8 */ SegLenVal* P32 val;
} SegLenRef;

// Copy of the RouteObj + 0x148 block (object route)
// Копія блоку RouteObj + 0x148 (маршрут об'єкта)
typedef struct {
    /* 0x00 */ s32* P32 unk0;
    /* 0x04 */ s16* P32 unk4;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ u8 pad10[0x10];
} RouteAtRaw;

typedef struct {
    /* 0x000 */ u8 pad0[0x9C];
    /* 0x09C */ s32 ptrs[4];
    /* 0x0AC */ u16 id;
    /* 0x0AE */ u8 padAE[0xB8 - 0xAE];
    /* 0x0B8 */ u8 pos[0x10];
    /* 0x0C8 */ s32 optPtrs[4];
    /* 0x0D8 */ u8 padD8[0x140 - 0xD8];
    /* 0x140 */ s16 active;
    /* 0x142 */ u8 pad142[0x148 - 0x142];
    /* 0x148 */ RouteList* P32 list; // 0x148..0x168 — RouteAt (see RouteObj_Step) / 0x148..0x168 — RouteAt (див. RouteObj_Step)
    /* 0x14C */ s16* P32 unk14C;
    /* 0x150 */ s32 seg;
    /* 0x154 */ struct RouteNode* P32 node; // RouteAt.node
    /* 0x158 */ u8 pad158[0x168 - 0x158];
    /* 0x168 */ u16 route; // start of a 12-byte block (see Route_UpdateZone) / початок 12-байтного блоку (див. Route_UpdateZone)
    /* 0x16A */ u16 keyType; // route type: upper half of RoutePos.key at 0x168 / тип маршруту: старша половина RoutePos.key за 0x168
    /* 0x16C */ u8 pad16C[0x174 - 0x16C];
    /* 0x174 */ RouteTrack trk;
    /* 0x1AC */ struct RouteEntry* P32 routeEnt; // current route entry / поточний запис маршруту
    /* 0x1B0 */ u8 pad1B0[0x1C2 - 0x1B0];
    /* 0x1C2 */ u8 moveDir[0x1EC - 0x1C2];
    /* 0x1EC */ u8* P32 zoneList; // keyType != 1: pairs {first ZoneRef, count} (RouteNode.zoneRefs), -1 — not determined yet; keyType == 1: 0x1EC..0x1F7 is Hit1EC / keyType != 1: пари {перший ZoneRef, кількість} (RouteNode.zoneRefs), -1 — ще не визначено; keyType == 1: 0x1EC..0x1F7 займає Hit1EC
    /* 0x1F0 */ struct ZoneRef* P32 zoneRef; // current ZoneRef (as ShadeObj.zoneRef) or, when the block is read as Hit1EC, &v (0x1F4); 0 — none, -1 — not determined yet / поточний ZoneRef (як ShadeObj.zoneRef) або, якщо блок читати як Hit1EC, &v (0x1F4); 0 — немає, -1 — ще не визначено
    /* 0x1F4 */ u16 unk1F4;
    /* 0x1F6 */ u8 unk1F6;
    /* 0x1F7 */ u8 unk1F7;
} RouteObj;

typedef struct TrkLinks {
    /* 0x00 */ s16 id;
    /* 0x02 */ s16 count; // boundaries in ents / меж у ents
    /* 0x04 */ u8 pad4[2];
    /* 0x06 */ s16 next; // default neighbor: without a boundary — both ways; with one — on the side opposite TrkLink.link (sign of TrkLink.unk2), so fwd/back do not fit here / типовий сусід: без межі — в обидва боки; з межею — з боку, протилежного TrkLink.link (знак TrkLink.unk2), тож fwd/back тут не підходять
    /* 0x08 */ TrkLink ents[4];
} TrkLinks;

TrkLinks* TrkLinks_Get(s32 id);

s32 Route_FindInterval(void* a, struct TrkLinks* b, TrkLink* P32* c, TrkLink* P32* d, s32 e);

// Route entry for a track node (0x78 bytes, element of gRaceCfg.ents): node id (TrackJunction), neighbor nodes links,
// sections ids and directions dirs (Route_FindDir); the racer object's +0x1AC points to it.
// Запис маршруту для вузла траси (0x78 байтів, елемент gRaceCfg.ents): id вузла (TrackJunction), сусідні вузли links,
// ділянки ids і напрямки dirs (Route_FindDir); на нього вказує +0x1AC об'єкта гонщика.
struct RouteEntry {
    /* 0x00 */ s32 id;
    /* 0x04 */ s32 dist;
    /* 0x08 */ s32 junctionPos;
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
    /* 0x00 */ s32* P32 block; // block of [START], [FINISH] and section entries (RaceCfg_Load) / блок записів [START], [FINISH] і ділянок (RaceCfg_Load)
    /* 0x04 */ s32 magic; // «[RMAGIC]»
    /* 0x08 */ s16 unk8; // number of «[NUM_ENTRIES]» entries / кількість записів «[NUM_ENTRIES]»
    /* 0x0A */ s16 unkA; // «[VEHICLE_DEFAULT_DENSITY]»
    /* 0x0C */ s16 unkC; // «[VEHICLE_DEFAULT_RATE]»
    /* 0x0E */ s16 unkE; // «[REACTIVE_DEFAULT_DENSITY]»
    /* 0x10 */ s16 unk10; // «[REACTIVE_DEFAULT_RATE]»
    /* 0x12 */ s16 count; // «[RACEINTS]»
    /* 0x14 */ RaceMark* P32 start;
    /* 0x18 */ RaceMark* P32 finish; // = gFinishMark
    /* 0x1C */ u8* P32 text; // race section text / текст розділу гонки
    /* 0x20 */ s32 textLen;
    /* 0x24 */ RouteEntry* P32 ents;
} RaceCfg;

extern RaceCfg gRaceCfg;

s32 Obj_StepRouteFork(RouteMover* p, s32 on);
RouteLinkEnt* IdTables_Find(s32 id);
RouteGroup* IdTables_FindInList(s32 id);
s32 IdTables_CollectKind(ItemGroup* g, s32 kind, RouteGroup* P32* out, s32 max);
RouteGroup* IdTables_GetRef(RefHolder* p);
RouteFindEnt* RouteList_FindRoute(RouteFinder* h, s32 x);
TrkLink* TrkLinks_FindRoute(TrkLinks* l, s32 id);
s32 Rival_PickDistance(s32 v, SpeedObj* o);
void Obj_SetRouteEnt(RouteEntObj* p, s32 flag, Racer* x);
s32 Racer_DistOrMax(Racer* r);
TrkItem* TrkEnt_FindItem(s32 id, s32 key);
s32 SegRef_Length(SegLenRef* p);
void Obj_RelocateZoneRefs(RouteObj* o, s32 d);
void TrkBlock_Relocate(RouteObj* o, s32 d);
s32 Obj_FindInterval(RouteObj* o);
void RouteObj_Step(RouteObj* o);

void Obj_SetNodeZoneRefs(RouteObj* o);
RouteEntry* Route_Find(s32 id);
s32 Route_HasSeg(RouteEntry* p, s32 id);

RouteEntry* Route_FindLinked(RouteEntry* l, s32 id);

void Obj_FindRouteEdge(RouteObj* o, s32 x);

TrackDirEnt* Route_FindDir(RouteEntry* l, s32 id);

TrkEnt* TrkEnt_FindByPair(s32 a, s32 b);
void Obj_UpdateZones(RouteObj* o, s32 reset, s32 x);
void Obj_StepRouteAll(void);
RouteEntry* Route_FindByDir(s32 id);

s32 Obj_CheckVisible(RacerSub* o);

s32 Racer_HasRouteDir(RacerSub* p);
void Route_PointAhead(void* o, s32 dist, s32 ofs, s32 dir, RouteAt* at, s32* out, RouteAt* res);

RouteNode* Route_AdvanceBy(void* o, RouteAt* at, s32 d);
s32 Route_DirAt(void* o, s32 b, s32 c, RouteAt* at, s16* out);
s32 Route_AtFromPos(RoutePos* p, RouteAt* at);
u8 Route_UpdateMove(RouteObj* o, s32 reset, RouteAtRaw* b, s32 c);
s32 Racer_TrackDist(RacerSub* p);

#endif // ROUTE_H
