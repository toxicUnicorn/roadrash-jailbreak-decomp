extern char D_8005BD04[];
extern u8 gResultsNoPlace;
extern u8 gVersusLineSet;
extern s32 gVersusLine;

void Results_DrawVersus(void) {
    static const char fmt2p[] = "%s %d  %s %d %s %02d:%02d.%02d";
    static const char fmtS[] = "%s";
    Rect16 r;
    char buf[0x80];
    char buf2[0x80];
    u8* p;
    u8 place;
    s32 t;
    s32 min;
    s32 sec;
    s32 cs;
    char* a;
    char* b;
    char* c;
    char* msg;

    r.x = 0x43;
    r.y = 0x29;
    r.w = 0xF8;
    r.h = 0x94;
    p = (u8*)gRacerTbl;
    r.y = 0x38;
    Results_SavePlayer(p, 0);
    r.y = 0x65;
    place = (*(u8**)(p + 0x43C))[0x27];
    if (place == 0xFE || place == 0xFF) {
        Results_DrawPlayerRow(r, p);
        return;
    }
    if (gResultsNoPlace) {
        gResultsNoPlace = 0;
        (*(u8**)(p + 0x43C))[0x27] = 0xFF;
        Results_SavePlayer(p, 0);
        Results_DrawPlayerRow(r, p);
        return;
    }
    t = *(s32*)(*(u8**)(p + 0x43C) + 0x28);
    sec = t / 300;
    cs = t / 3 - sec * 100;
    min = t / 18000;
    sec -= min * 60;
    if (place == 0xFC) {
        a = gStrings[0x95];
        b = gStrings[0x8E];
        if (!gVersusLineSet) {
            gVersusLineSet = 1;
            gVersusLine = Rand_Next() % 6;
        }
        msg = gStrings[0x96 + gVersusLine];
        sprintf(buf, D_8005BD04, a, b, min, sec, cs);
        r.y = 0x65;
        Font_DrawStr(gGameFont, buf, &r, gHudOt, 0x14506E, 2);
        r.y = 0x74;
        Font_DrawStr(gGameFont, msg, &r, gHudOt, 0x6E5050, 2);
    } else if (place == 0xFD) {
        a = gStrings[0x8C];
        c = gStrings[0x8D];
        b = gStrings[0x8E];
        sprintf(buf, fmt2p, a, gGameState->arrestQuota, c, gGameState->arrestQuota, b, min, sec, cs);
        if (!gVersusLineSet) {
            gVersusLineSet = 1;
            gVersusLine = Rand_Next() % 6;
        }
        sprintf(buf2, fmtS, gStrings[0x8F + gVersusLine]);
        r.y = 0x65;
        Font_DrawStr(gGameFont, buf, &r, gHudOt, 0x14506E, 2);
        r.y = 0x74;
        Font_DrawStr(gGameFont, buf2, &r, gHudOt, 0x6E5050, 2);
    } else {
        a = gStrings[0x86];
        if (!gVersusLineSet) {
            gVersusLineSet = 1;
            gVersusLine = Rand_Next() % 5;
        }
        msg = gStrings[0x87 + gVersusLine];
        r.y = 0x65;
        Font_DrawStr(gGameFont, a, &r, gHudOt, 0x14506E, 2);
        r.y = 0x74;
        Font_DrawStr(gGameFont, msg, &r, gHudOt, 0x6E5050, 2);
    }
}
