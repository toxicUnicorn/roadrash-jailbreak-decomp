extern char D_8005BCF0[];
extern char D_8005BD04[];

void Results_DrawTimes(void) {
    Rect16 rc;
    char buf[0x80];
    u8* a;
    u8* b;
    s32 y;
    s32 t;
    char* s1;
    char* s2;
    char* s3;
    s32 min;
    s32 sec;
    s32 cs;

    rc.x = 0x43;
    rc.y = 0x29;
    rc.w = 0xF8;
    rc.h = 0x94;
    rc.y += 15;
    y = rc.y;
    if (*(u32*)((u8*)gRacerTbl + 0xB4) >= 0x12) {
        a = (u8*)gRacerTbl;
        b = a + 0x448;
    } else {
        a = (u8*)gRacerTbl + 0x448;
        b = (u8*)gRacerTbl;
    }
    Results_SavePlayer((u8*)gRacerTbl, 0);
    Results_SavePlayer((u8*)gRacerTbl + 0x448, 1);
    rc.y = y + 0x2D;
    switch ((*(u8**)(a + 0x43C))[0x27]) {
        case 0xFC:
            t = *(s32*)(*(u8**)(a + 0x43C) + 0x28);
            min = t / 18000;
            sec = t / 300 - min * 60;
            cs = t / 3 - t / 300 * 100;
            s1 = D_8005B544[0x9C];
            s2 = D_8005B544[0x9D];
            s3 = D_8005B544[0x8E];
            sprintf(buf, D_8005BD04, s2, s3, min, sec, cs);
            rc.y = y + 0x2D;
            Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
            rc.y = y + 0x3C;
            Font_DrawStr(D_8005AD2C, buf, &rc, D_8005B598, 0x14506E, 2);
            break;
        case 0xFD:
            t = *(s32*)(*(u8**)(a + 0x43C) + 0x28);
            min = t / 18000;
            sec = t / 300 - min * 60;
            cs = t / 3 - t / 300 * 100;
            s1 = D_8005B544[0x9E];
            s3 = D_8005B544[0x8E];
            sprintf(buf, D_8005BCF0, s3, min, sec, cs);
            rc.y = y + 0x2D;
            Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
            rc.y = y + 0x3C;
            Font_DrawStr(D_8005AD2C, buf, &rc, D_8005B598, 0x14506E, 2);
            break;
        case 0xFA:
            if ((*(u8**)(b + 0x43C))[0x27] == 0xFA || (*(u8**)(b + 0x43C))[0x27] == 0xFF) {
                s1 = D_8005B544[0xA1];
                rc.y = y + 0x2D;
                Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
            } else {
                s1 = D_8005B544[0x9F];
                s2 = D_8005B544[0xA0];
                rc.y = y + 0x2D;
                Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
                rc.y = y + 0x3C;
                Font_DrawStr(D_8005AD2C, s2, &rc, D_8005B598, 0x14506E, 2);
            }
            break;
        case 0xFF:
            if ((*(u8**)(b + 0x43C))[0x27] == 0xFA || (*(u8**)(b + 0x43C))[0x27] == 0xFF) {
                s1 = D_8005B544[0xA1];
                rc.y = y + 0x2D;
                Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
            } else {
                s1 = D_8005B544[0x9F];
                s2 = D_8005B544[0xA0];
                rc.y = y + 0x2D;
                Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
                rc.y = y + 0x3C;
                Font_DrawStr(D_8005AD2C, s2, &rc, D_8005B598, 0x14506E, 2);
            }
            break;
        default:
            if ((*(u8**)(b + 0x43C))[0x27] == 0xFA || (*(u8**)(b + 0x43C))[0x27] == 0xFF) {
                s1 = D_8005B544[0xA1];
                rc.y = y + 0x2D;
                Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
            } else {
                s1 = D_8005B544[0x9F];
                s2 = D_8005B544[0xA0];
                rc.y = y + 0x2D;
                Font_DrawStr(D_8005AD2C, s1, &rc, D_8005B598, 0x14506E, 2);
                rc.y = y + 0x3C;
                Font_DrawStr(D_8005AD2C, s2, &rc, D_8005B598, 0x14506E, 2);
            }
            break;
    }
}
