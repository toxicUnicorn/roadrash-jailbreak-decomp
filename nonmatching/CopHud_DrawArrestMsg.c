#define MAX(a, b) ((a) > (b) ? (a) : (b))

// Hint background rectangle (POLY_F4: tag, color and four vertices)
// Прямокутник фону підказки (POLY_F4: тег, колір і чотири вершини)
typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ u32 rgbc;
    /* 0x08 */ s16 xy[4][2];
} HintRect;

extern HintRect D_800CC674;
extern u32 D_800CCD50[];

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
    if (!(D_8005AD48 & 0x1E)) {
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
        if (D_8005AD48 & 8) {
            id = 0xF;
        }
    }
    if (D_8005B544 == NULL) {
        return;
    }
    w1 = D_800D6120[id - 0xF];
    w0 = D_800D6120[id - 0xE];
    hw1 = w1 >> 1;
    Font_DrawStrIdAt(D_8005AD2C, id, *(u16*)(p + 0x18) - hw1, *(s16*)(p + 0x1A), D_8005B590[i], 0x808080);
    hw0 = w0 >> 1;
    Font_DrawStrIdAt(D_8005AD2C, id + 1, *(u16*)(p + 0x18) - hw0, *(u16*)(p + 0x1A) + gFonts[D_8005AD2C].maxW * 2,
                  D_8005B590[i], 0x808080);
    if (id == 0xF) {
        Font_DrawStrIdAt(D_8005AD2C, 0x11, *(u16*)(p + 0x18) - (D_800D6120[2] >> 1),
                      *(u16*)(p + 0x1A) + gFonts[D_8005AD2C].maxW * 3, D_8005B590[i], 0x808080);
    }
    D_800CC674.tag = *D_8005B590[i] | 0x05000000;
    *D_8005B590[i] = (u32)&D_800CC674 & 0xFFFFFF;
    D_800CC674.xy[0][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1);
    D_800CC674.xy[0][1] = *(u16*)(p + 0x1A) - gFonts[D_8005AD2C].maxW;
    D_800CC674.xy[1][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1) + MAX(w1, w0);
    D_800CC674.xy[1][1] = *(u16*)(p + 0x1A) - gFonts[D_8005AD2C].maxW;
    D_800CC674.xy[2][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1);
    D_800CC674.xy[2][1] = *(s16*)(p + 0x1A) - gFonts[D_8005AD2C].maxW +
                          (id == 0xF ? gFonts[D_8005AD2C].maxW * 6 : gFonts[D_8005AD2C].maxW * 5);
    D_800CC674.xy[3][0] = *(u16*)(p + 0x18) - (MAX(w1, w0) >> 1) + MAX(w1, w0);
    D_800CC674.xy[3][1] = *(s16*)(p + 0x1A) - gFonts[D_8005AD2C].maxW +
                          (id == 0xF ? gFonts[D_8005AD2C].maxW * 6 : gFonts[D_8005AD2C].maxW * 5);
    SetDrawMode(D_800CCD50, 1, 1, 0xF, NULL);
    D_800CCD50[0] = *D_8005B590[i] | 0x02000000;
    *D_8005B590[i] = (u32)D_800CCD50 & 0xFFFFFF;
}

#undef MAX
