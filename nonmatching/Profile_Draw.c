// Profile_Draw (F, 2026-10-28, from Ghidra): 66 structural mismatches out of 466 — register allocation: in the original
// gPlayerRecs is in s0 (ours recomputes it), and in the icon loop gap, dx, dy and &f are in s-registers, while ours has
// the jump table address; tried line order, variables for 0xAA and gSave, pointers to the frame, permuter 15 min
// Profile_Draw (F, 2026-10-28, з Ghidra): 66 структурних розбіжностей з 466 — розподіл регістрів: в оригіналі
// gPlayerRecs у s0 (у нас перераховується), а в циклі значків у s-регістрах gap, dx, dy і &f, тоді як у нас адреса
// таблиці переходів; випробувано порядок рядків, змінні для 0xAA і gSave, покажчики на рамку, permuter 15 хв
// Icon frame — FrameF4 (defined above, in MemCard_DrawMessage)
// Рамка значка — FrameF4 (визначено вище, у MemCard_DrawMessage)

// Weapon level i (nibble i of the first player's rec.d field; outside 0–7 — 0)
// Рівень зброї i (тетрада i поля rec.d першого гравця; поза 0–7 — 0)
#define WEAPON_LV(i) ((i) < 8 ? ((u32)gPlayerRecs[0].rec.d >> ((i) * 4)) & 0xF : 0)

// Player profile screen: alias, gang, rank, bike, qualifications (gSave.qualified, out of 9), value
// gPlayerRecs[0].nitroStock (0x631 / 0x632 — singular or plural) and weapons with level; below — a row of icons of 9
// weapon kinds (bits of rec.a) in frames, for the first six with a level — also a second «HALO» picture and the level
// digit. Returns 1
// Екран профілю гравця: прізвисько, банда, звання, мотоцикл, кваліфікації (gSave.qualified, з 9), значення
// gPlayerRecs[0].nitroStock (0x631 / 0x632 — однина чи множина) і зброї з рівнем; нижче — рядок значків 9 видів зброї
// (біти rec.a) у рамках, для перших шести з рівнем — ще друга картинка «HALO» і цифра рівня. Повертає 1
s32 Profile_Draw(u16* a, u8* b) {
    char buf[0x80];
    Rect16 r[4];
    ImgDesc ic;
    ImgDesc ic2;
    FrameF4 f;
    PlayerRec* p;
    u8* s;
    u8* ot;
    s32 id;
    u8 n;
    s32 i;
    s32 gap;
    s32 dx;
    s32 dy;
    LineRect* in;
    LineRect* out;

    ot = D_8009CFC8 + (MS->otLayer * 4 + 4);
    p = gPlayerRecs;
    gFonts[gMenuFontSlots[0]].clut = 0;
    s = b + 0x10;
    r[0].x = *(u16*)s + 0x5F;
    r[0].y = *(u16*)(s + 2);
    r[0].w = *(u16*)(s + 4);
    r[0].h = *(u16*)(s + 6);
    *(u32*)(s + 0xC) = 0xFF00FF;
    r[1].x = 0x92;
    r[1].y = 0x37;
    r[1].w = 0xDC;
    r[1].h = 0x82;
    r[2].x = 0x1E;
    r[2].y = 0x37;
    r[2].w = 0x6B;
    r[2].h = 0x82;
    r[3].x = 0xAA;
    r[3].y = 0x37;
    r[3].w = 0x6E;
    r[3].h = 0x82;
    id = (s16)Alias_NameStrId(p->gang, p->alias);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDA, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    id = (s16)Gang_NameStrId(p->gang);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDB, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDC, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], Rank_NameStrId(gSave.rank, gSave.mode), &r[3], ot, 0xB9A096, 0);
    id = func_80071FDC(p->unk7);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDD, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    sprintf(buf, "%1d/9", gSave.qualified);
    Font_DrawStrId(gMenuFontSlots[0], 0xDE, &r[2], ot, 0x286EB4, 0);
    Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0x630, &r[2], ot, 0x286EB4, 0);
    r[2].x = 200;
    r[3].x = 0xAA;
    sprintf(buf, "%1d", p->nitroStock);
    Font_DrawStrId(gMenuFontSlots[0], p->nitroStock == 1 ? 0x631 : 0x632, &r[2], ot, 0xB9A096, 0);
    Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    n = 0;
    r[2].x = 0x127;
    r[3].x = 0x109;
    for (i = 5; i >= 0; i--) {
        if (WEAPON_LV(i) != 0) {
            n++;
        }
    }
    sprintf(buf, "%1d", n);
    Font_DrawStrId(gMenuFontSlots[0], n == 1 ? 0x633 : 0x634, &r[2], ot, 0xB9A096, 0);
    Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    gap = 0xB;
    dx = 0;
    dy = 0;
    r[2].w = 0x200;
    r[2].x = 0;
    r[3].y += 0x14;
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDF, &r[2], ot, 0x286EB4, 2);
    ic.col = 0x1808080;
    ic2.col = 0x3808080;
    ic2.id = 0x4F4C4148; // "HALO"
    for (i = 0; i < 9; i++) {
        ic.x = (gap + 0x2E) * i + gap;
        ic.y = r[2].y + 0x14;
        if ((gPlayerRecs[0].rec.a >> i) & 1) {
            switch (i) {
                case 0:
                    ic.id = 0x4E414843; // "CHAN"
                    break;
                case 1:
                    ic.id = 0x42554C43; // "CLUB"
                    break;
                case 2:
                    ic.id = 0x45504950; // "PIPE"
                    break;
                case 3:
                    ic.id = 0x444F4F57; // "WOOD"
                    break;
                case 4:
                    ic.id = 0x4B48434E; // "NCHK"
                    break;
                case 5:
                    ic.id = 0x52414243; // "CBAR"
                    break;
                case 6:
                    ic.id = 0x444F5250; // "PROD"
                    break;
                case 7:
                    ic.id = 0x4E555453; // "STUN"
                    break;
                case 8:
                    ic.id = 0x59525053; // "SPRY"
                    break;
            }
            if (i < 6 && WEAPON_LV(i) != 0) {
                ic2.x = ic.x - dx;
                ic2.y = ic.y - dy;
                r[3].x = ic2.x + 0x24;
                r[3].y = ic2.y + 0x18;
                sprintf(buf, "%1d", WEAPON_LV(i));
                Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
                Img_DrawToOt(a, &ic, ot);
                Img_DrawToOt(a, &ic2, ot);
            } else {
                Img_DrawToOt(a, &ic, ot);
            }
        }
        f.flags = 1;
        in = &f.inner;
        out = &f.outer;
        in->f0 = 0;
        in->f2 = 1;
        in->f4 = 0x1E1414;
        in->f8 = ic.x - dx;
        in->fC = ic.x + 0x2E;
        in->fA = ic.y - dy;
        in->fE = ic.y + 0x20;
        out->f0 = 0;
        out->f2 = 0;
        out->f4 = 0x1E1414;
        out->f8 = ic.x - dx - 4;
        out->fA = ic.y - dy - 2;
        out->fC = ic.x + 0x32;
        out->fE = ic.y + 0x22;
        Prim_AddFrameF4((s32)a, (u8*)out, (u32*)ot);
    }
    return 1;
}

#undef WEAPON_LV
