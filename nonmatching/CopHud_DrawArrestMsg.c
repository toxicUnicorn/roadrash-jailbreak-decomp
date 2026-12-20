#define MAX(a, b) ((a) > (b) ? (a) : (b))

// Hint background rectangle (POLY_F4: tag, color and four vertices)
// Прямокутник фону підказки (POLY_F4: тег, колір і чотири вершини)
typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ u32 rgbc;
    /* 0x08 */ s16 xy[4][2];
} HintRect;

extern HintRect gHintBox;
extern u32 gCopMsgMode[];

// Cop mode: two-line arrest message (GAMESTRG 0x12 «Suspect Apprehended.», 0x14 «Arrest Quota Fulfilled.», 0x16
// «Apprehension in progress.», 0xF «Arrest Quota Reduced.», 0x18 «Petrovich Down!»); blinking is driven by b+0x60
// Поліцейський режим: дворядкове повідомлення про арешт (GAMESTRG 0x12 «Suspect Apprehended.», 0x14 «Arrest Quota
// Fulfilled.», 0x16 «Apprehension in progress.», 0xF «Arrest Quota Reduced.», 0x18 «Petrovich Down!»); миготінням
// керує b+0x60
void CopHud_DrawArrestMsg(u8* h, u8* r, u8* b, s32 i) {
    s32 id;
    s32 w0;
    s32 w1;
    s32 hw0;
    s32 hw1;
    u8* p;

    if (((*(u8**)(r + 0x43C))[1] & 0xF) != 2) {
        return;
    }
    if (!(gCopStartFlags & 0x1E)) {
        return;
    }
    Blink_Update(b + 0x60);
    if (*(s32*)(b + 0x70) == 0) {
        return;
    }
    p = h + 0xE7C;
    if ((*(u8**)(r + 0x43C))[0x27] == 0xFC || (*(u8**)(r + 0x43C))[0x27] == 0xF8) {
        id = 0x12;
        if (gGameState->raceMode == 0x21) {
            id = 0x18;
        }
    } else if ((*(u8**)(r + 0x43C))[0x27] == 0xFD) {
        id = 0x14;
    } else {
        id = 0x16;
        if (gCopStartFlags & 8) {
            id = 0xF;
        }
    }
    if (gStrings == NULL) {
        return;
    }
    w1 = gCopMsgWidths[id - 0xF];
    w0 = gCopMsgWidths[id - 0xE];
    hw1 = w1 >> 1;
    Font_DrawStrIdAt(gGameFont, id, *(u16*)(p + 0x18) - hw1, *(s16*)(p + 0x1A), gPlayerHudOt[i], 0x808080);
    hw0 = w0 >> 1;
    Font_DrawStrIdAt(gGameFont, id + 1, *(u16*)(p + 0x18) - hw0, *(u16*)(p + 0x1A) + gFonts[gGameFont].maxW * 2,
                  gPlayerHudOt[i], 0x808080);
    if (id == 0xF) {
        Font_DrawStrIdAt(gGameFont, 0x11, *(u16*)(p + 0x18) - (gCopMsgWidths[2] >> 1),
                      *(u16*)(p + 0x1A) + gFonts[gGameFont].maxW * 3, gPlayerHudOt[i], 0x808080);
    }
    gHintBox.tag = *gPlayerHudOt[i] | 0x05000000;
    *gPlayerHudOt[i] = (u32)&gHintBox & 0xFFFFFF;
    gHintBox.xy[0][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1);
    gHintBox.xy[0][1] = *(u16*)(p + 0x1A) - gFonts[gGameFont].maxW;
    gHintBox.xy[1][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1) + MAX(w1, w0);
    gHintBox.xy[1][1] = *(u16*)(p + 0x1A) - gFonts[gGameFont].maxW;
    gHintBox.xy[2][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1);
    gHintBox.xy[2][1] = *(s16*)(p + 0x1A) - gFonts[gGameFont].maxW +
                          (id == 0xF ? gFonts[gGameFont].maxW * 6 : gFonts[gGameFont].maxW * 5);
    gHintBox.xy[3][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1) + MAX(w1, w0);
    gHintBox.xy[3][1] = *(s16*)(p + 0x1A) - gFonts[gGameFont].maxW +
                          (id == 0xF ? gFonts[gGameFont].maxW * 6 : gFonts[gGameFont].maxW * 5);
    SetDrawMode(gCopMsgMode, 1, 1, 0xF, NULL);
    gCopMsgMode[0] = *gPlayerHudOt[i] | 0x02000000;
    *gPlayerHudOt[i] = (u32)gCopMsgMode & 0xFFFFFF;
}

#undef MAX
