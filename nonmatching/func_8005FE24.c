// func_8005FE24 (I): 6 instructions — in the original the gGameState pointer is read before the gHudPrimsOff check (in
// the same block), ours after; the rest matches
// Permuter (900 s, 420 → 290, 2026-10-30): only dead code `e->src++; e->src--;` — not applied
// Did not help: a local GameState* at the start (broke it), the gHudPrimsOff condition as an enclosing if (6)
// 2026-12-13: tried (standalone cc1) an enclosing if, while with i = 0 before the check, the condition gHudPrimsOff &&
// numPlayers > 0 — gGameState is still loaded after the check; a local gs gives the right order but keeps %hi in an
// s-register — 6
// func_8005FE24 (I): 6 інструкцій — в оригіналі вказівник gGameState читається ще до перевірки gHudPrimsOff (у тому
// самому блоці), у нас — після; решта збігається
// Permuter (900 с, 420 → 290, 2026-10-30): лише мертвий код `e->src++; e->src--;` — не застосовано
// Не допомогли: локальний GameState* на початку (зламав), умова gHudPrimsOff як зовнішній if (6)
// 2026-12-13: спробувано (окремий cc1) зовнішній if, while з i = 0 перед перевіркою, умову gHudPrimsOff && numPlayers > 0
// — gGameState однаково завантажується після перевірки; локальний gs дає правильний порядок, але тримає %hi у
// s-регістрі — 6
typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ u32 code;
    /* 0x08 */ u8 pad8[4];
    /* 0x0C */ s32 unkC;
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ s32* src;
    /* 0x18 */ u8 pad18[8];
    /* 0x20 */ s8 type;
    /* 0x21 */ u8 pad21;
    /* 0x22 */ s16 unk22;
} Fx24;
extern s32 gSplitNo;
extern s32 gRaceLength;
extern s32 gHudPrimsOff;
extern s32 gSplitFrames[4];
extern s32 gSplitDists[4];
extern u32* gFrontOt[2];

void func_8005FE24(void) {
    s32 q;
    s32 i;
    s32 j;
    Fx24* e;

    if (gHudOn == 0) {
        return;
    }
    gSplitNo = 0;
    q = gRaceLength / 4;
    gSplitFrames[3] = 0;
    gSplitDists[3] = 0;
    for (j = 0; j < 3; j++) {
        gSplitDists[j] = q + (2 - j) * q;
        gSplitFrames[j] = 0;
    }
    if (gHudPrimsOff == 0) {
        return;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = (Fx24*)((u32)&((Fx24*)gPlayerStrips[i])[109] & 0xFFFFFF);
        for (j = 109; j >= 0; j--) {
            if (e->type == 0) {
                e->tag = *gFrontOt[i] | 0x4000000;
                e->code = (e->unk22 << 25) | 0x64808080;
                e->unkC = e->src[1];
            } else if (e->type == 1) {
                e->tag = *gFrontOt[i] | 0x3000000;
                e->code = (e->unk22 << 25) | 0x60808080;
            } else {
                SetDrawMode(e, 1, 1, 0xF, 0);
                e->tag = *gFrontOt[i] | 0x2000000;
            }
            *gFrontOt[i] = (u32)e;
            e--;
        }
    }
}
