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
struct AnimEv;
struct PoseOut;
void Model_BuildPosePair(u8* p, struct AnimEv* e, struct PoseOut* out);
void Hud_DrawItemCount(u32* ot, u8* p, u8* st, u8* r, s32 i, s32 skip);
void Hud_DrawArrestQuota(u32* ot, u8* h, s32 player, s32 flag);
void CopHud_DrawArrestMsg(Strip24* h, Racer* r, u8* b, s32 i);
void Vec3S_AddScaled(s16* a, s16* b, s32 k, s32* out);
void Vec3_NormalizeFix(s32* v);
void Map_DrawForViewport(Racer* r, s32 i);

extern u8 gResElemStates[];
extern u8 gGridNodes[];
extern s32 gCollMasks[2];
extern s32 gPrimLenTbl[];
extern s32 gSpawnTimer;
extern s32 gNumRacers;
extern s32 gRaceStage;
extern s32 gCopSpeeds[];
extern u8 gWeaponPrefs[];
extern s32 gCatchDist;
extern u16 gAnimDefs[][4];
extern u8 gSlotQueues[];
extern s16 gPropModelSet;
extern s32 gNumCollObjs;
extern u8 gCollObjs[];
extern u8 gAttackWeights[];
extern s32 gRivalReactDist;
extern u32* P32 gPlayerHudOt[];
extern u32 gWeaponSlotMask;
extern u8 gWeaponModels[];
extern s32 gHudHidden[];
extern s32 gHudChanged[];
extern s32 gBotStepInited;
extern s32 gPassTuning[];
extern u16 gLastAttacker[];
extern s32 gLastAttackFrame[];
extern s32 gGameFont;
extern s32 gCopStartFlags;
extern s16 gSkyGridCols[];
extern s32 gPanoDisabled;
extern s32 gHazardsActive;
// Pair of indices (2 bytes each) into table r->unkB8; b == 15 means there is no second index
// Пара індексів (по 2 байти) у таблиці r->unkB8; b == 15 означає, що другого індексу немає
typedef struct {
    u16 a;
    u16 b;
} PairCB78;
extern PairCB78 gPadPairs[];
extern char gFmtInt[];
extern u32* P32 gHudOt;
extern s32 gRaceDir;
extern u16 gCheckpoint1Pos;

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
} HitLogEnt;
extern HitLogEnt gLastHits[];

void Quat_ToMatFix(s32 a, s32* t);
u8* ModelInst_SelectClip(ModelInst* p, u8 k);
void Model_Reset(ModelInst* o);
s32 ModelEv_SkipJumps(ModelInst* p);
s32 ModelEv_Step(u8* p, s32 dt);
void ModelEv_Begin(ModelInst* p);
void Model_DrawParts(s32 k, u8* P32* p);
void Racers_UpdatePhysics(s32 dt);
void Racers_UpdateMotion(s32 dt);
void Models_StepAll(s32 dt);
void Racer_UpdateVisible(Racer* r, s32 a);
void Racer_Retire(Racer* p);
void Racer_PlaceOnRoute(Racer* p);
void Racer_DropWeapon(Racer* r);
void Traffic_Step(s32 dt);
void Pool118_UpdateVisible(void);
void Pool1C4_UpdateVisible(void);
void Spawn_Run(s32 k, s32 a);
void Rivals_SpawnNearPlayers(s32 a);
void CopTimer_Step(s32 dt);
void Hazard_UpdateAll(s32 dt);
void Props_Move(s32 dt);
void Props_Step(s32 dt);
void Obj_Translate(Racer* r, s32* d, s32 c);
void* Coll_BoxOverlap(Racer* p, Racer* q, s32* c, s32* d, u8* e);
void Model_EndAttack(Racer* p);
void Results_DrawTimes(void);
void Results_DrawVersus(void);
void Kind2_StepAll(s32 dt);
void RacerList2_Step(s32 dt);
void Kind2_DropWeapon(Racer* p);
void AnimTrack_Init(ModelInst* p, u8* q);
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
u8 TrkEnt_InRanges(s32 id, s32* q);
u8* PtxSlot_FindByKey(s32 id, s32 row);
u8* Hazard_Spawn(s32 kind, s32 b, s32* pos, u16* basis, Path138* e);
void Vec3S_Combine(s16* a, s16* b, s32* out, s32 ka, s32 kb);
s32 Obj_InFrontOfPlayers(s32 a, s32 b, s32 c);
void Rival_PickWeapon(ObjSlotInfo* p);
s32 Racer_CanInteractRival(Racer* r, Racer* o, s32 d);
void Racer_Attack(Racer* r, Racer* o);
void Racer_BumpRival(Racer* r, u16 id);
void Racer_PlayAttack(Racer* r, s32 k);
void Results_DrawTable(s32* ids, Rect16 r);
void Results_Draw2P(s32* ids, Rect16 r);
void Hud_PrintInt(s32 v, s32 align, Rect16 r);
void Results_SavePlayer(Racer* p, s32 i);
void HitHist_Clear(Racer* p);
void Racer_LeaveAnim(u16 a, Racer* p, s32 d);
void ObjPool_Free(u8* p, s32 a);
void HudFade_Update(s32 a, s32* s, s32 f);
void Bike_LoseRider(Racer* m);
void Racer_UpdateKnockdown(Racer* r);
void Vec3S_RotatePair(s16* v, s16* w, s32 ang);
void Model_SnapToGround(Racer* r);
void Racer_StepAirborne(Racer* r, s32 dt);
void Racer_HitWall(Racer* r, s32 dt);
s32 Vec3_DotDirXZ(s32* a, s16* d, s32* b);
s32 Vec3S_Normalize(s16* v); // normalizes an s16 vector (4.12) in place, returns the squared length before normalization / нормує вектор s16 (4.12) на місці, повертає квадрат довжини до нормування
s32 Bot_UpdateSpeed(Racer* r, s32 k);
void Route_Advance(Racer* r, s32 v);
void Obj_DetachPart(u8* r, u8* e, s32 c);
s32 Racer_IsInReach(Racer* a, Racer* b);
s32 Racer_CanReactTo(Racer* p, Racer* q, u16 type);
void Cop_Arrest(Racer* a, Racer* b, s32 k);
s32 Racer_HitObjectSide(Racer* r, RacerSub* b, s32 c, s32 d, s32* e);
s32 Racer_ApplyCrashDamage(Racer* r, s32 a, s32 b, s32 c, u32 k);
s32 Coll_FindPointInside(u8* a, u8* b, u8* c, s32 d, s32* e, s32* g);
void Box_FaceNormal(u8* a, u8* b, s32 c, s16* d, s32* e);
s32 Racer_Bounce(Racer* r, Racer* o, s16* v);
void HitHist_Pop(Racer* m);
s32 Plane_SignedDist(u8* a, u8* b, u8* c);
s32 Model_PlayPath(Racer* r);
s32 Model_ReactToRider(Racer* m);
s32 Model_UpdatePose1(Racer* m);
s32 Model_ReactToHit(Racer* m);
s32 ModelEv_IsDone(ModelInst* p);
u16 Model_NextAnimCode(Racer* r, s32* k);
void Pano_UpdateForCamera(void);
u8 Model_SetAttackSeq(Racer* r);
s32 Racer_TryAnim(u16 id, Racer* r, s32* c);
void Racer_Event(u16 id, Racer* r, s32 c);
void Racer_SetAnim(u16 id, Racer* r, s32 c);
void RopeObj_Step(); // called both with one and with two arguments / викликають і з одним, і з двома аргументами
struct RopeObj;
void RopeObj_StepTracked(struct RopeObj* r, s32 dt);
s32 RouteObj_FindSegment(u8* o, s32* keys, s32 n);
s32 Racer_HitObstacle(Racer* r, s16* n, s32 force, s16* dir, u8* hit, s32 mode);
void Racer_FireEvent(Racer* r, u16 id, u16 c, u32 fl);
extern Racer* P32 gHudRivals[];
extern s32 gHitRange;
extern s32 gHitRanges[];

// Three queues in group gSlotQueues (32 bytes each): length and head of each queue; items holds nodes of 8 bytes each
// (+2 — next node, -1 marks the end; +4 — value)
// Три черги в групі gSlotQueues (по 32 байти): довжина й голова кожної черги; items містить вузли по 8 байтів
// (+2 — наступний вузол, -1 позначає кінець; +4 — значення)
typedef struct {
    s32 count;
    u8* P32 items;
    s32 len[3];
    s32 head[3];
} SlotQueueGrp;

// Prototypes the 64-bit port needs: without them a P32 argument would be passed as 4 bytes to a callee that
// reads 8 (calls with no prototype in scope)
// Прототипи, потрібні 64-бітному порту: без них аргумент P32 передавався б 4 байтами функції, що читає 8
// (виклики без прототипу в області видимості)
#include "font.h"

#endif // OVL_G_H
