#ifndef MODELVAR_H
#define MODELVAR_H

// modelvar.c types needed by other TUs
// Типи modelvar.c, потрібні іншим TU
#include "common.h"
#include "game.h"
#include "cddir.h"

// Bits of ModelObj.flags / Біти ModelObj.flags
typedef struct {
    u32 bit0 : 1;
    u32 unk1 : 9;
    u32 hasAnim : 1;
    u32 unk11 : 1;
    u32 pal : 6; // palette number / номер палітри
    u32 flag18 : 1; // like Racer.flag18 / як Racer.flag18
    u32 unk19 : 4;
    u32 unk23 : 4;
    u32 bit27 : 1;
    u32 bit28 : 1;
    u32 bit29 : 1;
    u32 unk30 : 2;
} ModelFlags;
#define MODEL_FLAGS(o) ((ModelFlags*)&(o)->flags)

// Model with a variant set: the header of Racer and other objects up to 0x68. A separate type because modelvar.c writes
// flags with masks, while G code (Racer) uses bit fields; both variants match the original
// Модель з набором варіантів: заголовок Racer та інших об'єктів до 0x68. Окремий тип, бо modelvar.c пише flags масками,
// а код G (Racer) — бітовими полями; обидва варіанти збігаються з оригіналом
typedef struct ModelObj {
    /* 0x00 */ ModelDef* P32 def;
    /* 0x04 */ Bone* P32 bones;
    /* 0x08 */ s8 setIdx;
    /* 0x09 */ u8 unk9;
    /* 0x0A */ s8 unkA;
    /* 0x0B */ s8 unkB;
    /* 0x0C */ s32 pos[3];
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ s16 unk1C[3];
    /* 0x22 */ u8 pad22[2];
    /* 0x24 */ u32 flags; // ModelFlags
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 dist[2];
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38[2][2];
    /* 0x48 */ s8 kind;
    /* 0x49 */ s8 unk49;
    /* 0x4A */ s16 var;
    /* 0x4C */ s32 unk4C;
    /* 0x50 */ u8 pad50[0x60 - 0x50];
    /* 0x60 */ ModelSet* P32 sets;
    /* 0x64 */ u8* P32 anim;
} ModelObj;

// Model variant (34 entries of 0xC in gModelVarTbl)
// Варіант моделі (34 записи по 0xC у gModelVarTbl)
typedef struct {
    /* 0x0 */ u8 key;
    /* 0x1 */ u8 unk1;
    /* 0x2 */ u8 unk2;
    /* 0x3 */ u8 unk3;
    /* 0x4 */ union {
        u16 val;
        struct {
            u16 lo : 4;
            u16 row : 9; // last VRAM row / останній рядок у VRAM
            u16 hi : 3;
        } b;
    } unk4;
    /* 0x6 */ u16 unk6;
    /* 0x8 */ u16 tpage;
    /* 0xA */ u16 pal; // 6 bits — x, the rest — y (CLUT row) / 6 бітів — x, решта — y (рядок CLUT)
} ModelVar;

// Model variant table gModelVarTbl (pointed to by gModelVars) and counters; cnt[4] — next VramRow_Upload slot
// Таблиця варіантів моделей gModelVarTbl (на неї вказує gModelVars) і лічильники; cnt[4] — наступний слот
// VramRow_Upload
typedef struct {
    /* 0x000 */ ModelVar fixed[2]; // [0] — kind 5, [1] — kind 6 (ModelVar_LoadTim) / [0] — вид 5, [1] — вид 6 (ModelVar_LoadTim)
    /* 0x018 */ ModelVar v[24]; // kinds 1–3, counter cnt[0] / види 1–3, лічильник cnt[0]
    /* 0x138 */ ModelVar w[8]; // kind 4, counter cnt[1] / вид 4, лічильник cnt[1]
    /* 0x198 */ s32 cnt[5];
} ModelVarTbl;

// Model texture file for ModelVar_LoadTim: kind 1–3 → v, 4 → w, 5 and 6 → fixed
// Файл текстури моделі для ModelVar_LoadTim: вид 1–3 → v, 4 → w, 5 і 6 → fixed
typedef struct {
    /* 0x00 */ u8 pad0[0xC];
    /* 0x0C */ u8 kind;
    /* 0x0D */ u8 padD[3];
    /* 0x10 */ u16 key;
    /* 0x12 */ u8 pad12[6];
    /* 0x18 */ u32 tim[1]; // TIM data / дані TIM
} ModelVarFile;

extern ModelVar* P32 gModelVars; // = gModelVarTbl.fixed: all 34 entries in a row / = gModelVarTbl.fixed: усі 34 записи підряд

// modelvar.c functions called by other TUs
// Функції modelvar.c, які викликають інші TU
s32 ModelVar_Select(ModelObj* o, s32 key);
s32 Model_ApplyVariant(void* o, s32 kind, u32 idx, s32 a);

#endif // MODELVAR_H
