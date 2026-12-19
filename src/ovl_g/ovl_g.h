#ifndef OVL_G_H
#define OVL_G_H

// Overlay G declarations: types, data and prototypes for ovl_g.c (included only by it)
// Оголошення оверлея G: типи, дані й прототипи для ovl_g.c (підключає їх лише цей файл)
#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "modelvar.h"
#include "vlc.h"
#include "trackobj.h"
#include "trkload.h"
#include "gamestate.h"
#include "inline_c.h"
#include "heap.h"
#include "prim2d.h"

// Prototypes of functions called before they are defined (otherwise an implicit declaration with int)
// Прототипи функцій, які викликано раніше, ніж означено (інакше — неявне оголошення з int)
struct Ev12;
struct PoseOut;
void Model_BuildPosePair(u8* p, struct Ev12* e, struct PoseOut* out);
void Hud_DrawItemCount(u32* ot, u8* p, u8* st, u8* r, s32 i, s32 skip);
void Hud_DrawArrestQuota(u32* ot, u8* h, s32 player, s32 flag);
void CopHud_DrawArrestMsg(u8* h, u8* r, u8* b, s32 i);
void Vec3S_AddScaled(s16* a, s16* b, s32 k, s32* out);
void Vec3_NormalizeFix(s32* v);
void Map_DrawForViewport(Racer* r, s32 i);

extern u8 D_800D43C0[];
extern u8 D_800CCFA8[];
extern s32 D_800CCF78[2];
extern s32 D_800CC68C[];
extern s32 D_8005B318;
extern s32 gNumRacers;
extern s32 D_8005B2A8;
extern s32 D_80053138[];
extern u8 D_80052EEC[];
extern s32 D_80052F60;
extern u16 D_800541D4[][4];
extern u8 D_800D5CF8[];
extern s16 D_800CE592;
extern s32 D_800CCF90;
extern u8 D_800CCF88[];
extern u8 D_8005ADC4[];
extern s32 D_80052F70;
extern u32* P32 D_8005B590[];
extern u32 D_8005AD50;
extern u8 D_800CF018[];
extern s32 D_8005B288[];
extern s32 D_8005AD18[];
extern s32 D_800CCA80;
extern s32 D_80052F50[];
extern u16 D_800CCB6C[];
extern s32 D_800CCB70[];
extern s32 D_8005AD2C;
extern s32 D_8005AD48;
extern s16 gSkyGridCols[];
extern s32 gPanoDisabled;
extern s32 gHazardsActive;
// Pair of indices (2 bytes each) into table r->unkB8; b == 15 means there is no second index
// Пара індексів (по 2 байти) у таблиці r->unkB8; b == 15 означає, що другого індексу немає
typedef struct {
    u16 a;
    u16 b;
} PairCB78;
extern PairCB78 D_800CCB78[];
extern char D_8005BCEC[];
extern u32* P32 D_8005B598;
extern s32 D_8005B2E8;
extern u16 D_8005317A;

typedef struct {
    u32 tag;
    u8 pad4[0x1C];
    s8 z;
    u8 pad21[3];
} Prim24;


typedef struct {
    Racer* P32 a;
    s32 b;
    s32 t;
} UnkD548b;
extern UnkD548b D_800CD548[];

void func_8001005C(s32 a, s32* t);
u8* func_8005C39C(u8* p, u8 k);
void Model_Reset(u8* o);
s32 ModelEv_SkipJumps(u8* p);
s32 func_8005C58C(u8* p, s32 dt);
void func_8005C8F4(u8* p);
void Model_DrawParts(s32 k, u8* P32* p);
void Racers_UpdatePhysics(s32 dt);
void Racers_UpdateMotion(s32 dt);
void func_8008F068(s32 dt);
void func_80093ED4(Racer* r, s32 a);
void Racer_Retire(Racer* p);
void Racer_PlaceOnRoute(Racer* p);
void func_80095AEC(Racer* r);
void Traffic_Step(s32 dt);
void func_8009AB60(void);
void func_8009ACA4(void);
void func_8009B474(s32 k, s32 a);
void Rivals_SpawnNearPlayers(s32 a);
void CopTimer_Step(s32 dt);
void Hazard_UpdateAll(s32 dt);
void Props_Move(s32 dt);
void Props_Step(s32 dt);
void Obj_Translate(Racer* r, s32* d, s32 c);
void* Coll_BoxOverlap(u8* p, u8* q, s32* c, s32* d, u8* e);
void func_800C1014(Racer* p);
void Results_DrawTimes(void);
void Results_DrawVersus(void);
void func_800CB304(s32 dt);
void RacerList2_Step(s32 dt);
void func_800CB84C(u8* p);
void AnimTrack_Init(u8* p, u8* q);
void Model_LerpKeyframe(u8* p);
void AnimTrack_Unpack(u8* p, u8* q);
void Model_ApplyAnimFrame(u8* p);
s32 Racer_PadSteerInput(Racer* r, s32 dt);
void Racer_UpdateTurn(Racer* r, s32 att, s32 dv, s32 dt);
void Model_Step(Racer* m, s32 dt);
void Racer_SnapToModel(Racer* r, s32* out);
void Rider_PoseOnBike(Racer* r);
s32 HitHist_Push(s16* q, s32 a, Racer* e);
void Racer_UpdateMountState(Racer* m, s32 a);
s32 TrkSlot_ListActive(s32* buf, s32 n);
u8 func_8009F11C(s32 id, s32* q);
u8* func_80013204(s32 id, s32 row);
u8* Hazard_Spawn(s32 kind, s32 b, s32* pos, u16* basis, Path138* e);
void Vec3S_Combine(s16* a, s16* b, s32* out, s32 ka, s32 kb);
s32 Obj_InFrontOfPlayers(s32 a, s32 b, s32 c);
void func_800B9340(u8* p);
s32 Racer_CanInteractRival(Racer* r, u8* o, s32 d);
void func_800C1370(Racer* r, Racer* o);
void Racer_BumpRival(Racer* r, u16 id);
void func_800C12D8(u8* r, s32 k);
void Results_DrawTable(s32* ids, Rect16 r);
void Results_Draw2P(s32* ids, Rect16 r);
void Hud_PrintInt(s32 v, s32 align, Rect16 r);
void Results_SavePlayer(Racer* p, s32 i);
void func_800BCD10(u8* p);
void func_800C4500(u16 a, Racer* p, s32 d);
void func_8008C000(u8* p, s32 a);
void HudFade_Update(s32 a, s32* s, s32 f);
void Bike_LoseRider(Racer* m);
void Racer_UpdateKnockdown(Racer* r);
void Vec3S_RotatePair(s16* v, s16* w, s32 ang);
void func_8009246C(u8* r);
void Racer_StepAirborne(Racer* r, s32 dt);
void Racer_HitWall(Racer* r, s32 dt);
s32 Vec3_DotDirXZ(s32* a, s16* d, s32* b);
s32 Vec3S_Normalize(s16* v); // normalizes an s16 vector (4.12) in place, returns the squared length before normalization / нормує вектор s16 (4.12) на місці, повертає квадрат довжини до нормування
s32 Bot_UpdateSpeed(u8* r, s32 k);
void Route_Advance(u8* r, s32 v);
void func_80068D20(u8* r, u8* e, s32 c);
s32 Racer_IsInReach(u8* a, u8* b);
s32 func_8009DB58(u8* p, u8* q, u16 type);
void func_80096F30(u8* a, u8* b, s32 k);
s32 Racer_HitObjectSide(Racer* r, u8* b, s32 c, s32 d, s32* e);
s32 Racer_ApplyCrashDamage(Racer* r, s32 a, s32 b, s32 c, u32 k);
s32 Coll_FindPointInside(u8* a, u8* b, u8* c, s32 d, s32* e, s32* g);
void func_800B675C(u8* a, u8* b, s32 c, s16* d, s32* e);
s32 Racer_Bounce(Racer* r, u8* o, s16* v);
void HitHist_Pop(u8* m);
s32 Plane_SignedDist(u8* a, u8* b, u8* c);
s32 func_800C47CC(u8* r);
s32 Model_ReactToRider(Racer* m);
s32 Model_UpdatePose1(Racer* m);
s32 Model_ReactToHit(Racer* m);
s32 ModelEv_IsDone(u8* p);
u16 Model_NextAnimCode(Racer* r, s32* k);
void Pano_UpdateForCamera(void);
u8 func_800BF978(u8* r);
s32 func_800C3E9C(u16 id, Racer* r, s32* c);
void Racer_Event(u16 id, Racer* r, s32 c);
void Racer_SetAnim(u16 id, Racer* r, s32 c);
void RopeObj_Step(); // called both with one and with two arguments / викликають і з одним, і з двома аргументами
struct RopeObj;
void RopeObj_StepTracked(struct RopeObj* r, s32 dt);
s32 func_8009F288(u8* o, s32* keys, s32 n);
s32 Racer_HitObstacle(Racer* r, s16* n, s32 force, s16* dir, u8* hit, s32 mode);
void Racer_FireEvent(u8* r, u16 id, u16 c, u32 fl);
extern Racer* P32 D_8005AD0C[];
extern s32 D_80052F5C;
extern s32 D_800530A8[];

// Three queues in group D_800D5CF8 (32 bytes each): length and head of each queue; items holds nodes of 8 bytes each
// (+2 — next node, -1 marks the end; +4 — value)
// Три черги в групі D_800D5CF8 (по 32 байти): довжина й голова кожної черги; items містить вузли по 8 байтів
// (+2 — наступний вузол, -1 позначає кінець; +4 — значення)
typedef struct {
    s32 count;
    u8* P32 items;
    s32 len[3];
    s32 head[3];
} Grp5CF8;

// Event entry (12 bytes) in a model's event list (the list pointer is at o+4)
// Запис події (12 байтів) у списку подій моделі (вказівник на список — o+4)
typedef struct Ev12 {
    u8 id;
    u8 kind;
    u8 flags;
    u8 arg;
    s16 c;
    s16 d;
    s32 f;
} Ev12;

// Prototypes the 64-bit port needs: without them a P32 argument would be passed as 4 bytes to a callee that
// reads 8 (calls with no prototype in scope)
// Прототипи, потрібні 64-бітному порту: без них аргумент P32 передавався б 4 байтами функції, що читає 8
// (виклики без прототипу в області видимості)
#include "font.h"

#endif // OVL_G_H
