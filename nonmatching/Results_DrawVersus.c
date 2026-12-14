extern char D_8005BD04[];
extern u8 D_8005AF4C;
extern u8 D_800CCC10;
extern s32 D_800CCC14;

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
    if (D_8005AF4C) {
        D_8005AF4C = 0;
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
        a = D_8005B544[0x95];
        b = D_8005B544[0x8E];
        if (!D_800CCC10) {
            D_800CCC10 = 1;
            D_800CCC14 = Rand_Next() % 6;
        }
        msg = D_8005B544[0x96 + D_800CCC14];
        sprintf(buf, D_8005BD04, a, b, min, sec, cs);
        r.y = 0x65;
        Font_DrawStr(D_8005AD2C, buf, &r, D_8005B598, 0x14506E, 2);
        r.y = 0x74;
        Font_DrawStr(D_8005AD2C, msg, &r, D_8005B598, 0x6E5050, 2);
    } else if (place == 0xFD) {
        a = D_8005B544[0x8C];
        c = D_8005B544[0x8D];
        b = D_8005B544[0x8E];
        sprintf(buf, fmt2p, a, gGameState->arrestQuota, c, gGameState->arrestQuota, b, min, sec, cs);
        if (!D_800CCC10) {
            D_800CCC10 = 1;
            D_800CCC14 = Rand_Next() % 6;
        }
        sprintf(buf2, fmtS, D_8005B544[0x8F + D_800CCC14]);
        r.y = 0x65;
        Font_DrawStr(D_8005AD2C, buf, &r, D_8005B598, 0x14506E, 2);
        r.y = 0x74;
        Font_DrawStr(D_8005AD2C, buf2, &r, D_8005B598, 0x6E5050, 2);
    } else {
        a = D_8005B544[0x86];
        if (!D_800CCC10) {
            D_800CCC10 = 1;
            D_800CCC14 = Rand_Next() % 5;
        }
        msg = D_8005B544[0x87 + D_800CCC14];
        r.y = 0x65;
        Font_DrawStr(D_8005AD2C, a, &r, D_8005B598, 0x14506E, 2);
        r.y = 0x74;
        Font_DrawStr(D_8005AD2C, msg, &r, D_8005B598, 0x6E5050, 2);
    }
}
