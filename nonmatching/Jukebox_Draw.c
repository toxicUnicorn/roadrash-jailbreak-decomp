// Jukebox_Draw (F): table of five menu rows gMenuDescs[31] (headers 0x616–0x618, rows 0x27/0x39/0x3A, note 0x3B).
// The structure matches, but our code is 8 instructions shorter (302 mismatched due to the shift, 56 blocks): GCC
// hoists &d2 out of the loop into s8, and m goes to the stack instead of fp; the colors 0xA08C8C/0x286EB4 are in each
// branch in the original
// Jukebox_Draw (F): таблиця з п'яти рядків меню gMenuDescs[31] (заголовки 0x616–0x618, рядки 0x27/0x39/0x3A, примітка
// 0x3B). Структура збігається, але наш код на 8 інструкцій коротший (302 розбіжних через зсув, 56 блоків): GCC
// виносить &d2 із циклу в s8, і m іде на стек замість fp; кольори 0xA08C8C/0x286EB4 в оригіналі в кожній гілці
extern u8* D_8009C52C;

s32 Jukebox_Draw(u16* m, u8* e) {
    Rect16 r;
    ImgDesc d2;
    ImgDesc d1;
    u8* s;
    MenuState* g;
    u32* ot;
    u8* ot3;
    u8* ot4;
    MenuDesc** menus;
    s32* fs;
    s32 sel;
    s32 saved;
    s32 i;
    s16* str;
    s32 col;

    d1.col = d2.col = 0x808080;
    d1.x = 0x1B;
    g = MS;
    s = e + 0x10;
    gFonts[gMenuFontSlots[1]].clut = 0;
    r.y = *(s16*)(s + 2);
    ot = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4));
    r.h = *(s16*)(s + 6);
    r.w = 0x28;
    ot3 = D_8009CFC8 + (g->otLayer * 4 + 0xC);
    ot4 = D_8009CFC8 + (g->otLayer * 4 + 0x10);
    r.x = *(s16*)(e + 0x10);
    Font_DrawStrId(1, 0x616, &r, ot, 0xB9A096, 2);
    r.w = 0xA0;
    r.x = *(s16*)(e + 0x10) + 0x5F;
    Font_DrawStrId(1, 0x617, &r, ot, 0xB9A096, 2);
    r.w = 0xDC;
    r.x = *(s16*)(e + 0x10) + 0xFF;
    Font_DrawStrId(1, 0x618, &r, ot, 0xB9A096, 2);
    r.y += 0x14;
    sel = gMenuDescs[31]->sel;
    saved = g->song;
    for (i = 0; i < g->songSelPos; i++) {
        gMenuDescs[31]->sel = Menu_PrevItem(gMenuDescs[31]);
    }
    menus = gMenuDescs;
    fs = gMenuFontSlots;
    gFonts[fs[2]].clut = 0;
    MS->menus[0] = menus[31];
    for (i = 0; i < 5; i++) {
        MS->song = menus[31]->items[menus[31]->sel].id;
        r.w = 0x28;
        r.x = *(s16*)s;
        str = Menu_LabelForId(0x27);
        if (str != NULL) {
            d1.y = r.y - 3;
            if (sel == menus[31]->sel) {
                Font_DrawStrId(fs[2], *str, &r, ot, 0xA08C8C, 2);
                d1.id = 0x48544253;
                Img_DrawToOt(m, (u8*)&d1, ot4);
                d2.id = 0x5752414C;
                d2.x = 0xD;
                d2.y = r.y - 3;
                Img_DrawToOt(m, (u8*)&d2, ot3);
                d2.id = 0x57524152;
                d2.x = 0x44;
                d2.y = r.y - 3;
                Img_DrawToOt(m, (u8*)&d2, ot3);
            } else {
                d1.id = 0x4E544253;
                Img_DrawToOt(m, (u8*)&d1, ot4);
                Font_DrawStrId(fs[2], *str, &r, ot, 0x286EB4, 2);
            }
        }
        r.w = 0xA0;
        r.x = *(s16*)s + 0x5F;
        str = Menu_LabelForId(0x39);
        if (str != NULL) {
            if (sel == menus[31]->sel) {
                col = 0xA08C8C;
            } else {
                col = 0x286EB4;
            }
            Font_DrawStrId(fs[2], *str, &r, ot, col, 2);
        }
        r.w = 0xDC;
        r.x = *(s16*)s + 0xFF;
        str = Menu_LabelForId(0x3A);
        if (str != NULL) {
            if (sel == menus[31]->sel) {
                col = 0xA08C8C;
            } else {
                col = 0x286EB4;
            }
            Font_DrawStrId(fs[2], *str, &r, ot, col, 2);
        }
        menus[31]->sel = Menu_NextItem(menus[31]);
        r.y += 0xE;
    }
    D_8009C52C[3] = sel;
    MS->song = saved;
    str = Menu_LabelForId(0x3B);
    if (str != NULL) {
        r.x = 0x2D;
        r.y = 0x96;
        r.w = 0x1AC;
        r.h = 0x50;
        Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0xA08C8C, 3);
    }
    MS->menus[0] = NULL;
    return 1;
}
