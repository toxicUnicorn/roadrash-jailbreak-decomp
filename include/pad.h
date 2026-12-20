#ifndef PAD_H
#define PAD_H

// Controllers: button state, layouts and vibration (views.c), PsyQ libpad
// Контролери: стан кнопок, розкладки й вібрація (views.c), libpad з PsyQ
#include "common.h"
#include "game.h"
#include "main.h"

// PadCtl.ent indices by gPadKeyMasks masks (PsyQ layout). Pad_Poll counts the analog controller axes
// as 4 more buttons: the extreme positions of axis[1] and axis[0]
// Індекси PadCtl.ent за масками gPadKeyMasks (розкладка PsyQ). Осі аналогового контролера
// Pad_Poll рахує як ще 4 кнопки: крайні положення axis[1] і axis[0]
enum {
    PADK_LEFT, PADK_RIGHT, PADK_UP, PADK_DOWN,
    PADK_SQUARE, PADK_CIRCLE, PADK_TRIANGLE, PADK_CROSS,
    PADK_L1, PADK_L2, PADK_R1, PADK_R2,
    PADK_START, PADK_SELECT, PADK_L3,
    PADK_NUM_BUTTONS, // 15 digital controller buttons / 15 кнопок цифрового контролера
    PADK_AX1_MIN = PADK_NUM_BUTTONS, // axis[1] == 0
    PADK_AX1_MAX, // axis[1] == 0xFF
    PADK_AX0_MIN, // axis[0] == 0
    PADK_AX0_MAX, // axis[0] == 0xFF
    PADK_NUM // 19
};

// Controller button (PadCtl.ent), indices — PADK_*
// Кнопка контролера (PadCtl.ent), індекси — PADK_*
typedef struct {
    s32 timer; // > 0 — press time, < 0 — minus the duration of the last press / > 0 — час натискання, < 0 — мінус тривалість останнього натискання
    s8 firstRep; // 1 — before the first repeat (31 frames), 0 — after (every 3 frames), −1 — repeat disabled / 1 — до першого повтору (31 кадр), 0 — далі (кожні 3 кадри), −1 — повтор вимкнено
    u8 since; // frames since the previous press (up to 31) / кадрів від попереднього натискання (до 31)
    s8 pressed; // > 0 — button pressed (2 — soon after the previous one), -1 — repeat / > 0 — кнопку натиснуто (2 — швидко після попереднього), -1 — повтор
    u8 held; // frames in the current state / кадрів у поточному стані
} PadKey;

// Controller state (Pad_Poll)
// Стан контролера (Pad_Poll)
typedef struct {
    /* 0x00 */ s32 time; // gGameState->time at the time of polling / gGameState->time на момент опитування
    /* 0x04 */ u32 buttons; // pressed buttons (bit = 1) / натиснуті кнопки (біт = 1)
    /* 0x08 */ u8 axis[3]; // analog axes (bytes 7, 5, 6 of the response) / аналогові осі (байти 7, 5, 6 відповіді)
    /* 0x0B */ u8 padB;
    /* 0x0C */ s32 type; // 0x41 — digital, 0x73 — analog, 0 — other / 0x41 — цифровий, 0x73 — аналоговий, 0 — інший
    /* 0x10 */ s32 analog; // 1 — analog: axes as 4 more buttons / 1 — аналоговий: осі як ще 4 кнопки
    /* 0x14 */ PadKey ent[PADK_NUM];
    /* 0xAC */ u8 padAC[8];
    /* 0xB4 */ s32 layoutId; // layout number + 1 (Pad_SetLayout) / номер розкладки + 1 (Pad_SetLayout)
    /* 0xB8 */ s32* P32 layout; // gPadLayouts row: logical action → ent index / рядок gPadLayouts: логічна дія → індекс ent
    /* 0xBC */ s32 noPad; // 1 — controller did not respond / 1 — контролер не відповів
} PadCtl;

extern PadCtl gPadsLive[4]; // state updated by Pad_Poll / стан, який оновлює Pad_Poll
extern PadCtl gPads[4]; // per-frame snapshot of gPadsLive (Pad_Frame) / знімок gPadsLive на кадр (Pad_Frame)

extern s32 gPadLayouts[5][15]; // permutation tables / таблиці перестановок

typedef struct {
    /* 0x00 */ s32 port;
    /* 0x04 */ s32 status;
    /* 0x08 */ s32 enabled; // channel enabled / канал увімкнено
    /* 0x0C */ u8 act[2]; // vibration motor strength / сила моторів вібрації
    /* 0x0E */ u8 padE[2];
    /* 0x10 */ s32 until[2]; // frame until which act[i] applies; 0 — no limit / кадр, до якого діє act[i]; 0 — без обмеження
} PadActuators;

extern PadActuators gPadActuators[4];

extern volatile u8 gPadBufs[]; // two controller state buffers of 0x24 bytes each; the PsyQ library registers and fills them (PadInitDirect) / два буфери стану контролерів по 0x24 байти; їх реєструє й заповнює бібліотека PsyQ (PadInitDirect)

void PadInitDirect(void*, void*);

void PadStartCom(void);

void Pad_Init(void);

void Pad_SetLayout(PadCtl* p, s32 i);
void Pad_Start(void);
void Pad_SetVibrationA(s32 i, s32 t, s32 arg2);
void Pad_SetVibrationB(s32 i, s32 t, s32 flag);
void Pad_SetVibration(s32 i, s32 t1, s32 t2, s32 flag);

#endif // PAD_H
