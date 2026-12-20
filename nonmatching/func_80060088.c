// func_80060088 (ovl_i, player HUD initialization: resetting gDashRects/gPlayerGauges/gHudState, sprite images
// Sprite_SetImage, record time Hud_DrawTime (·256/300), digit colours): first draft, 365/385.
// The original keeps gTimerDigitUv and gTimerDigitUv + 0xA0 in fp/s7, and the offsets i·0xE0/0x48/0x58 on the stack (frame
// 0x50).
// func_80060088 (ovl_i, ініціалізація HUD гравців: скидання gDashRects/gPlayerGauges/gHudState, зображення спрайтів
// Sprite_SetImage, час рекорду Hud_DrawTime (·256/300), кольори цифр): перша чернетка, 365/385. Оригінал тримає
// gTimerDigitUv і gTimerDigitUv + 0xA0 у fp/s7, а зсуви i·0xE0/0x48/0x58 — на стеку (кадр 0x50).
extern s32 gRaceTimeLimit;
extern s32 gHudState[][0x16];
extern s32 gOdometer[];
extern u8 gTimerDigitUv[];
extern u8 D_800D46E0[];
extern s32 gTrackRecords[][0x2C];
extern s32 gHudFlags[];

#define SPR(o) ((HudSpr*)(h + (o)))

void func_80060088(void) {
    u8 c[4] = { 0x63, 0x84, 0x94, 0x00 };
    s32 i;
    s32 j;
    u8* h;
    u8* img = gTimerDigitUv;
    u8* mini = img + 0xA0;
    s32 v;
    s32* dr;
    s32* pr;

    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (u8*)gPlayerStrips[i];
        dr = (s32*)gDashRects[i]; // 7 DashRect rectangles of 8 words each / 7 прямокутників DashRect по 8 слів
        pr = (s32*)&gPlayerGauges[i]; // Dash48 word by word / Dash48 по словах
        dr[0] = 0;
        dr[4] = 0;
        dr[3] = 0;
        dr[0x18] = 0;
        dr[0x1C] = 0;
        dr[0x1B] = 0;
        dr[0x20] = 0;
        dr[0x24] = 0;
        dr[0x23] = 0;
        dr[8] = 0;
        dr[0xC] = 0;
        dr[0xB] = 0;
        pr[7] = 0x11;
        pr[8] = 0x1E;
        pr[0x10] = 0x1F;
        pr[0] = 0;
        pr[1] = 0;
        pr[9] = 0;
        pr[0xA] = 0;
        pr[0x11] = 0x2C;
        gHudState[i][0] = 0;
        gHudState[i][1] = 0;
        gHudState[i][2] = 0;
        gHudState[i][3] = 0;
        gOdometer[i] = 0;
        gHudState[i][4] = 0;
        gHudState[i][5] = 0;
        gHudState[i][0xC] = 0;
        gHudState[i][8] = 0;
        gHudState[i][0xD] = 0;
        gHudState[i][6] = 0;
        gHudState[i][0xF] = 0;
        gHudState[i][9] = 0;
        gHudState[i][0xE] = 0;
        gHudState[i][7] = 0;
        gHudState[i][0xA] = 0;
        gHudState[i][0xB] = 0;
        gHudState[i][0x15] = -1;
        gHudState[i][0x10] = 0;
        gHudState[i][0x11] = -1;
        gHudState[i][0x12] = -1;
        gHudState[i][0x13] = -1;
        gHudState[i][0x14] = -1;
        for (j = 0; j < 5; j++) {
            Sprite_SetImage(SPR(0x774 + j * 0x24), img);
            Sprite_SetImage(SPR(0x870 + j * 0x24), img);
            Sprite_SetImage(SPR(0x96C + j * 0x24), img);
            Sprite_SetImage(SPR(0xA68 + j * 0x24), img);
        }
        Sprite_SetImage(SPR(0x828), mini);
        Sprite_SetImage(SPR(0x84C), mini);
        Sprite_SetImage(SPR(0x924), mini);
        Sprite_SetImage(SPR(0x948), mini);
        Sprite_SetImage(SPR(0xA20), mini);
        Sprite_SetImage(SPR(0xA44), mini);
        Sprite_SetImage(SPR(0x384), mini + 0x2E0);
        Sprite_SetImage(SPR(0x438), mini + 0x2E0);
        Sprite_SetImage(SPR(0x57C), mini + 0x2E0);
        Sprite_SetImage(SPR(0x630), mini + 0x2E0);
        Sprite_SetImage(SPR(0xEA0), mini + 0x30);
        Sprite_SetImage(SPR(0x2AC), D_800D46E0);
        Sprite_SetImage(SPR(0x318), D_800D46E0);
        Sprite_SetImage(SPR(0x3CC), D_800D46E0);
        Sprite_SetImage(SPR(0x4A4), D_800D46E0);
        Sprite_SetImage(SPR(0x510), D_800D46E0);
        Sprite_SetImage(SPR(0x5C4), D_800D46E0);
    }
    func_8005FE24();
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (u8*)gPlayerStrips[i];
        Prim_MakeTile((TileRect*)(h + 0x2AC), c);
        Prim_MakeTile((TileRect*)(h + 0x318), c);
        Prim_MakeTile((TileRect*)(h + 0x3CC), c);
        Prim_MakeTile((TileRect*)(h + 0x4A4), c);
        Prim_MakeTile((TileRect*)(h + 0x510), c);
        Prim_MakeTile((TileRect*)(h + 0x5C4), c);
        v = *(u16*)(h + 0x2CA);
        *(u16*)(h + 0x40E) = v;
        *(u16*)(h + 0x35A) = v;
        *(u16*)(h + 0x2EE) = v;
        *(u16*)(h + 0x606) = v;
        *(u16*)(h + 0x552) = v;
        *(u16*)(h + 0x4E6) = v;
        if ((gGameState->raceMode & 4) && gGameState->raceMode != 0x24) {
            Hud_DrawTime((gTrackRecords[gGameState->course - 0x38][3] << 8) / 300, h + 0x870, gTimerDigitUv);
            Hud_DrawTime((gTrackRecords[gGameState->course - 0x38][0] << 8) / 300, h + 0x96C, gTimerDigitUv);
            Hud_DrawTime((gTrackRecords[gGameState->course - 0x38][0] << 8) / 300, h + 0xA68, gTimerDigitUv);
        }
        if (gGameState->raceMode == 0x2C || gGameState->raceMode == 0x24) {
            Hud_DrawTime((gRaceTimeLimit << 8) / 300, h + 0x774, gTimerDigitUv);
        }
        for (j = 0; j < 5; j++) {
            h[0x96C + j * 0x24 + 4] = 0x80;
            h[0x96C + j * 0x24 + 5] = 0x80;
            h[0x96C + j * 0x24 + 6] = 0;
            h[0xA68 + j * 0x24 + 4] = 0x81;
            h[0xA68 + j * 0x24 + 5] = 0x80;
            h[0xA68 + j * 0x24 + 6] = 0;
        }
        h[0xA24] = 0x80;
        h[0xA25] = 0x80;
        h[0xA26] = 0;
        h[0xA48] = 0x80;
        h[0xA49] = 0x80;
        h[0xA4A] = 0;
        h[0xB20] = 0x80;
        h[0xB21] = 0x80;
        h[0xB22] = 0;
        h[0xB44] = 0x80;
        h[0xB45] = 0x80;
        h[0xB46] = 0;
        gHudFlags[i] = 0;
    }
    Hud_InitViewBoxes();
}

#undef SPR
