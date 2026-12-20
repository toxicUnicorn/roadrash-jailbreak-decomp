#ifndef TRACKOBJ_H
#define TRACKOBJ_H

// trackobj.c types needed by other TUs
// Типи trackobj.c, потрібні іншим TU
#include "common.h"
#include "game.h"
#include "cddir.h"

// trackobj.c functions called by other TUs
// Функції trackobj.c, які викликають інші TU
void ObjNode_AddKind2(TrackObj* o, s32* pos, s32 a);

// Rectangle in a texture page (0x1C bytes)
// Прямокутник у текстурній сторінці (0x1C байтів)
typedef struct {
    /* 0x00 */ s32 u;
    /* 0x04 */ s32 v;
    /* 0x08 */ s32 w;
    /* 0x0C */ s32 h;
    /* 0x10 */ u16 tpage;
    /* 0x12 */ u16 nclut; // palette count / кількість палітр
    /* 0x14 */ u16 clut[4];
} TexRect;

extern TexRect gTexRects[]; // shared texture rectangles (shadows, glare, markers) / прямокутники спільних текстур (тіні, відблиски, маркери)

// gAnimGrps group entry (12 bytes each), see AnimSeq_GetHit
// Запис групи gAnimGrps (по 12 байтів), див. AnimSeq_GetHit
typedef struct {
    /* 0x0 */ u16 anim; // animation code (Racer_PlayAnim) / код анімації (Racer_PlayAnim)
    /* 0x2 */ u16 alt; // code after completion; 0xE0 — first code of the group, see RacerModel_StepAnimQueue / код після завершення; 0xE0 — перший код групи, див. RacerModel_StepAnimQueue
    /* 0x4 */ u16 b;
    /* 0x6 */ u16 a;
    /* 0x8 */ u16 c;
    /* 0xA */ u8 d; // extra offset (×0x1000), see Racer_AttackReaches / додатковий зсув (×0x1000), див. Racer_AttackReaches
    /* 0xB */ u8 len; // animation time threshold, see RacerModel_StepAnimQueue / поріг часу анімації, див. RacerModel_StepAnimQueue
} Rec12;

// Animation event step (12 bytes) in a gAnimGrps group
// Крок анімаційної події (12 байтів) у групі gAnimGrps
typedef struct {
    /* 0x0 */ s32 t0; // window start (from 0x234) / початок вікна (від 0x234)
    /* 0x4 */ s32 t1; // window end / кінець вікна
    /* 0x8 */ u32 k : 4; // gPadPairs pair / пара gPadPairs
    u32 kind : 4;
    u32 slot : 6; // phase (index into 0x23E) / фаза (індекс у 0x23E)
    u32 need : 6; // required value of 0x23D + slot / потрібне значення 0x23D + slot
    u32 next : 6; // new value of 0x23E + slot / нове значення 0x23E + slot
    u32 alt : 6; // value per PadPair_IsHeld / значення за PadPair_IsHeld
} AnimStep;

// Group entry in gAnimGrps (12 bytes)
// Запис групи в gAnimGrps (12 байтів)
typedef struct {
    /* 0x0 */ u16 code; // first animation code of the group (Racer_PlayAnim) / перший код анімації групи (Racer_PlayAnim)
    /* 0x2 */ u8 nsteps;
    /* 0x3 */ u8 pad3;
    /* 0x4 */ AnimStep* P32 steps;
    /* 0x8 */ Rec12* P32 recs; // animation codes by phase, see AnimSeq_GetHit / коди анімацій за фазою, див. AnimSeq_GetHit
} AnimGrp;

extern AnimGrp* P32 gAnimGrps; // animation group table (loaded by overlay I) / таблиця груп анімацій (завантажує оверлей I)

#endif // TRACKOBJ_H
