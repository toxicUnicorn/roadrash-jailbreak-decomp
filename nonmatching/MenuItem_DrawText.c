// MenuItem_DrawText (ovl_f): 205 mismatches, but all due to one register: in the original m moves to a2 (and fs to a0)
// and there is move a0,a2 before each call; here m stays in a0. Without the fs variable m goes to a2, but then the
// gMenuFontSlots[0] base differs
// MenuItem_DrawText (ovl_f): 205 розбіжностей, але все через один регістр: в оригіналі m переходить у a2 (а fs — в a0)
// і перед кожним викликом є move a0,a2; тут m лишається в a0. Без змінної fs m іде в a2, але тоді база
// gMenuFontSlots[0] інша
s32 MenuItem_DrawRank(u8* m, u8* p);
s32 MenuItem_DrawRankWide(u8* m, u8* p);
s32 MenuItem_DrawQualify(u8* m, u8* p);
s32 MenuItem_DrawCourse(u8* m, u8* p);
s32 MenuItem_DrawBike(u8* m, u8* p, s32 c);
s32 MenuItem_DrawMonkey(u8* m, u8* p, s32 c);
s32 Controls_Draw(u16* a, u8* b);
s32 MenuItem_DrawPlayerName(u8* p, u8* q);
s32 MenuItem_DrawPlayers(u8* m, u8* p);
s32 MenuItem_DrawFugitive(u8* m, u8* p);
s32 MenuItem_DrawTime(u8* m, u8* p);
s32 MenuItem_DrawQuota(u8* m, u8* p);
s32 MenuItem_DrawGang(u8* m, u8* p);
s32 MenuItem_DrawAlias(u8* m, u8* p);
s32 Results_DrawBonus(u8* m, u8* p);
s32 Results_DrawCombatStats(u8* m, u8* p);
s32 Career_DrawRank(u8* m, u8* p);
s32 Profile_Draw(u16* a, u8* b);
s32 MenuItem_DrawNothing(s32 a, u8* b);
s32 Jukebox_Draw(u16* m, u8* e);
s32 MemCard_DrawMessage(u8* a, u8* b, u32 k);
s32 SaveSlot_Draw(u8* p, s32 type);
s32 Credits_Draw(u16* m, u8* p);
s32 Records_Draw(u8* m, u8* p);
s32 NameEntry_DrawKeys(u8* m, u8* e);
s32 MenuItem_DrawTextBox(s32 a, u8* b);

// Text item e: with bit 0x20 in +0xA and without bit 1 in m[0] — 1; likewise if fonts fs[2] and fs[1] are not loaded.
// With bit 0x2000 in +0xA, kind s+8 (1–56) selects the line handler (rank, players, time etc.; 26 — the MS->msg
// string), otherwise prints the string Menu_LabelForId(s+8) with font gMenuFontSlots[0]. Always returns 1
// Текстовий пункт e: з бітом 0x20 у +0xA і без біта 1 у m[0] — 1; так само, якщо шрифти fs[2] і fs[1] не завантажено. З
// бітом 0x2000 у +0xA вид s+8 (1–56) вибирає обробник рядка (звання, гравці, час тощо; 26 — рядок MS->msg), інакше
// виводить рядок Menu_LabelForId(s+8) шрифтом gMenuFontSlots[0]. Завжди повертає 1
s32 MenuItem_DrawText(u16* m, u8* e) {
    u8* s;
    FontSlot* tbl;
    s32* fs;

    if ((*(u16*)(e + 0xA) & 0x20) && !(m[0] & 2)) {
        return 1;
    }
    tbl = gFonts;
    fs = gMenuFontSlots;
    if (tbl[fs[2]].unk0 == 0) {
        return 1;
    }
    if (tbl[fs[1]].unk0 == 0) {
        return 1;
    }
    s = e + 0x10;
    if (*(u16*)(e + 0xA) & 0x2000) {
        switch (*(u16*)(s + 8)) {
        case 45:
            MemCard_DrawMessage(m, s, gSaveFile->state);
            return 1;
        case 46:
            SaveSlot_Draw(s, gSaveFile->state);
            return 1;
        case 47:
            Credits_Draw(m, e + 0x10);
            return 1;
        case 1:
            MenuItem_DrawRank((u8*)m, e);
            return 1;
        case 2:
            MenuItem_DrawRankWide((u8*)m, e);
            return 1;
        case 3:
            MenuItem_DrawQualify((u8*)m, e);
            return 1;
        case 4:
            MenuItem_DrawCourse((u8*)m, e);
            return 1;
        case 5:
        case 6:
        case 7:
            MenuItem_DrawBike((u8*)m, e, *(u16*)(s + 8));
            return 1;
        case 8:
        case 9:
            MenuItem_DrawMonkey((u8*)m, e, *(u16*)(s + 8));
            return 1;
        case 15:
            MenuItem_DrawPlayerName((u8*)m, e);
            return 1;
        case 16:
            MenuItem_DrawPlayers((u8*)m, e);
            return 1;
        case 17:
            MenuItem_DrawFugitive((u8*)m, e);
            return 1;
        case 18:
            MenuItem_DrawTime((u8*)m, e);
            return 1;
        case 19:
            MenuItem_DrawQuota((u8*)m, e);
            return 1;
        case 20:
            MenuItem_DrawGang((u8*)m, e);
            return 1;
        case 21:
            MenuItem_DrawAlias((u8*)m, e);
            return 1;
        case 26: {
            MenuState* g = MS;

            if (g->msg != 0) {
                gFonts[gMenuFontSlots[0]].clut = 0;
                Font_DrawStrId(gMenuFontSlots[0], g->msg, (Rect16*)s, (u32*)(gMenuOt + (g->otLayer * 4 + 4)),
                              *(s32*)(s + 0xC), *(u16*)(s + 0xA));
            }
            break;
        }
        case 27:
            Results_DrawBonus((u8*)m, e);
            return 1;
        case 28:
            Results_DrawCombatStats((u8*)m, e);
            return 1;
        case 29:
            Career_DrawRank((u8*)m, e);
            return 1;
        case 30:
            Profile_Draw((u8*)m, e);
            return 1;
        case 31:
            MenuItem_DrawNothing((s32)m, e);
            return 1;
        case 10:
            Controls_Draw(m, e);
            return 1;
        case 54:
            Records_Draw((u8*)m, e);
            return 1;
        case 55:
            NameEntry_DrawKeys((u8*)m, e);
            return 1;
        case 56:
            MenuItem_DrawTextBox((s32)m, e);
            return 1;
        case 40:
            Jukebox_Draw((u8*)m, e);
            return 1;
        }
    } else {
        s16* t = Menu_LabelForId(*(u16*)(s + 8));

        if (t != NULL) {
            tbl[gMenuFontSlots[0]].clut = 0;
            Font_DrawStrId(gMenuFontSlots[0], t[0], (Rect16*)s, (u32*)(gMenuOt + (MS->otLayer * 4 + 4)), *(s32*)(t + 2),
                          ((s8*)t)[2]);
        }
    }
    return 1;
}
