// MemCard_DrawMessage (F): 80 structural mismatches (2026-10-28, from Ghidra) — memory card message in a frame. Found:
// the frame via pointer p to inner/outer (126→84), `case 26:` (27 entries in the table), RODATA_PAD before switch.
// Remaining: in the original, before each line shift gMenuFontSlots[0] is loaded into a0 (the argument of the next
// call) and copied to v1 for the gFonts index — an inline function with a pointer to r gives 71, but keeps &r in s0; k
// is copied to t1 at the very start.
// MemCard_DrawMessage (F): 80 структурних розбіжностей (2026-10-28, з Ghidra) — повідомлення карти пам'яті в рамці.
// Знайдено: рамка через покажчик p на inner/outer (126→84), `case 26:` (у таблиці 27 записів), RODATA_PAD перед switch.
// Лишилося: в оригіналі перед кожним зсувом рядка gMenuFontSlots[0] завантажується в a0 (аргумент наступного виклику) і
// копіюється в v1 для індексу gFonts — вбудована функція з покажчиком на r дає 71, але тримає &r у s0; k копіюється в
// t1 на самому початку.
// Frame for MemCard_DrawMessage: outer and inner rectangles and flags (as Prim_AddFrameF4 expects)
// Рамка для MemCard_DrawMessage: зовнішній і внутрішній прямокутники та прапорці (як очікує Prim_AddFrameF4)
typedef struct {
    /* 0x00 */ LineRect outer;
    /* 0x10 */ LineRect inner;
    /* 0x20 */ u16 flags;
} FrameF4;

#define MC_TEXT(id) \
    Font_DrawStrId(gMenuFontSlots[0], id, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(b + 0xC), *(u16*)(b + 0xA))
#define MC_STR(s) \
    Font_DrawStr(gMenuFontSlots[0], s, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(b + 0xC), *(u16*)(b + 0xA))
#define MC_NEXT() (r.y += gFonts[gMenuFontSlots[0]].maxW * 2)

// Memory card message k in a frame around the rectangle of item b (lines — glyphs 0x93–0xA9, 0x62E–0x62F, for k = 20 —
// text): each next line is lower by twice the font height; for 0x2D / 0x2E (screen a+6) some lines are different. k = 0
// and 21 repeat the gSaveFile+0xA message. Returns the result of Prim_AddFrameF4 (1)
// Повідомлення карти пам'яті k у рамці навколо прямокутника пункту b (рядки — гліфи 0x93–0xA9, 0x62E–0x62F, для k = 20
// — текстові): кожен наступний рядок нижче на подвійну висоту шрифту; для 0x2D / 0x2E (екран a+6) частина рядків своя.
// k = 0 і 21 повторюють повідомлення gSaveFile+0xA. Повертає результат Prim_AddFrameF4 (1)
s32 MemCard_DrawMessage(u8* a, u8* b, u32 k) {
    Rect16 r;
    FrameF4 f;
    u32* ot;
    s32 ret = 1;
    LineRect* p;

    r = *(Rect16*)b;
    f.flags = 0;
    p = &f.inner;
    p->f0 = 0;
    p->f2 = 1;
    p->f4 = 0x1E1414;
    p->f8 = r.x;
    p->fC = r.x + r.w;
    p->fA = r.y - 0x14;
    p->fE = r.y + (r.h - 0x14);
    p = &f.outer;
    p->f0 = 0;
    p->fA = r.y - 0x1A;
    p->f2 = 0;
    p->f4 = 0x1E1414;
    p->f8 = r.x - 10;
    p->fC = r.x + r.w + 10;
    p->fE = r.y + (r.h - 0x14) + 6;
    gFonts[gMenuFontSlots[0]].clut = 0;
    ot = (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 0x14));
    RODATA_PAD(); // in the original TU there are 4 more zero bytes after the strings / у TU оригіналу після рядків ще 4 нульові байти
    switch (k) {
        case 0:
            if (gSaveFile->prevState != 0) {
                MemCard_DrawMessage(a, b, gSaveFile->prevState);
            }
            break;
        case 1:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x95);
            MC_NEXT();
            MC_TEXT(0x96);
            MC_NEXT();
            MC_TEXT(0x97);
            break;
        case 10:
        case 16:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x98);
            break;
        case 2:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x99);
            MC_NEXT();
            MC_TEXT(0x9A);
            break;
        case 11:
        case 17:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x9B);
            break;
        case 13:
        case 19:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(s16*)(a + 6) == 0x2D) {
                MC_TEXT(0xA3);
            } else if (*(s16*)(a + 6) == 0x2E) {
                MC_TEXT(0xA7);
            }
            break;
        case 12:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0xA0);
            break;
        case 3:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(s16*)(a + 6) == 0x2D) {
                MC_TEXT(0xA5);
            } else if (*(s16*)(a + 6) == 0x2E) {
                MC_TEXT(0xA9);
            }
            MC_NEXT();
            MC_TEXT(0xA6);
            MC_NEXT();
            MC_TEXT(0x97);
            break;
        case 7:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0xA2);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 8:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(s16*)(a + 6) == 0x2D) {
                MC_TEXT(0xA4);
            } else if (*(s16*)(a + 6) == 0x2E) {
                MC_TEXT(0xA8);
            }
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 9:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x9C);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 18:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0xA0);
            break;
        case 20:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(u16*)gMenuState == 0x2B || *(u16*)gMenuState == 0x2C) {
                MC_STR("No Road Rash Jailbreak");
                r.y += gFonts[gMenuFontSlots[0]].maxW;
                MC_STR("Saved Data Detected");
            } else {
                MC_STR("Memory Card Full");
            }
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 25:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x62E);
            MC_NEXT();
            MC_TEXT(0x62F);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 21:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (gSaveFile->prevState != 0x15) {
                MemCard_DrawMessage(a, b, gSaveFile->prevState);
            } else {
                MC_TEXT(0x93);
            }
            break;
        case 22:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x94);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 4:
        case 5:
        case 6:
        case 23:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x9F);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 26:
            break;
    }
    return ret;
}

#undef MC_TEXT
#undef MC_STR
#undef MC_NEXT
