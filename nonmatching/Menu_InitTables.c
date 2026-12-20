// Menu_InitTables (F): menu table initialization. The loops (static inline Tbl_Fill) and all writes match in content,
// the mismatch is only in the write order (23 blocks): the original keeps constants that occur several times (57, 26,
// 8, 42, 24, 4…) in separate registers, and the scheduler moves their writes to the end of the group. The line order
// here is as in the original assembly; the real order in the source code is unknown (sorting by index gives worse
// results)
// 2026-10-31: 49 out of 356, 13 structural (was 210/39) — the write order of each group found with ordperm.py (local
// search in the preprocessed TU); declaring gMenuMappedTarget as s32[] (without casts) changes nothing
// Menu_InitTables (F): ініціалізація таблиць меню. Цикли (static inline Tbl_Fill) і всі записи збігаються за складом,
// розбіжність лише в порядку записів (23 блоки): сталі, що трапляються кілька разів (57, 26, 8, 42, 24, 4…), оригінал
// тримає в окремих регістрах, а їхні записи планувальник зсуває в кінець групи. Порядок рядків тут — як в асемблері
// оригіналу; справжній порядок у вихідному коді невідомий (сортування за індексом дає гірше)
// 2026-10-31: 49 з 356, 13 структурних (було 210/39) — порядок записів кожної групи підібрано ordperm.py (локальний
// пошук у препроцесованому TU); оголошення gMenuMappedTarget як s32[] (без кастів) нічого не змінює
extern s32 gMenuItemTarget[];
extern s32 gMenuItemFocus[];
extern s32 gMenuPadTarget[];
extern s32 gMenuTriangleTarget[];
extern MenuScreenFn gMenuButtonFns[];
extern MenuScreenFn gMenuStepFns[];
s32 Menu_HandleItemButtons(s8* p);
s32 MenuItem_HandleTrioOpts(s8* p);
s32 MenuItem_HandleCourseSel(u8* p);
s32 NameEntry_Step(s8* p);
s32 func_80069A8C(s8* p);
s32 VolumeScreen_Step(u8* p);
s32 MenuItem_HandlePlayerOpts(u8* p);
s32 MenuItem_HandleSplitOpts(u8* p);
s32 Jukebox_Step(u8* p);
s32 MenuItem_GotoMappedBtn(u8* p);
s32 MenuItem_GotoMapped(u8* r);
s32 Menu_ConfirmBack(u8* p);
s32 Screen_StepTimeout(u8* p);
s32 Menu_CheckAnyButton(u8* m);
s32 Menu_CheckSecretCombo(u8* m);
void Screen_StepList(s8* p);
s32 Screen_StepSongs(u8* p);
s32 SaveScreen_Step(u8* p);
s32 SaveScreen_Step2(u8* p);
s32 SaveScreen_Step3(u8* p);
s32 SaveScreen_Step4(u8* p);
s32 Menu_ExitToGame(void);

// Fills t[0..i] with value v, from the end
// Заповнює t[0..i] значенням v, від кінця
static inline void Tbl_Fill(s32* t, s32 v, s32 i) {
    for (; i >= 0; i--) {
        t[i] = v;
    }
}

// Initial filling of the menu tables: gMenuItemTarget, gMenuItemFocus (81 entries), gMenuPadTarget (6), gMenuMappedTarget, gMenuTriangleTarget (59
// entries, one per screen) — with screen numbers, the rest -1; screen handlers gMenuButtonFns (default
// Menu_HandleItemButtons) and item handlers gMenuStepFns (default Screen_StepList)
// Початкове заповнення таблиць меню: gMenuItemTarget, gMenuItemFocus (81 запис), gMenuPadTarget (6), gMenuMappedTarget, gMenuTriangleTarget (59
// записів, по одному на екран) — номерами екранів, решта -1; обробники екранів gMenuButtonFns (типово
// Menu_HandleItemButtons) і пунктів gMenuStepFns (типово Screen_StepList)
void Menu_InitTables(void) {
    s32 i;

    Tbl_Fill(gMenuItemTarget, -1, 0x50);
    gMenuItemTarget[2] = 5;
    gMenuItemTarget[3] = 29;
    gMenuItemTarget[4] = 42;
    gMenuItemTarget[5] = 6;
    gMenuItemTarget[7] = 24;
    gMenuItemTarget[6] = 27;
    gMenuItemTarget[27] = 30;
    gMenuItemTarget[28] = 32;
    gMenuItemTarget[29] = 36;
    gMenuItemTarget[30] = 34;
    gMenuItemTarget[31] = 38;
    gMenuItemTarget[63] = 43;
    gMenuItemTarget[64] = 44;
    gMenuItemTarget[65] = 45;
    gMenuItemTarget[66] = 46;
    gMenuItemTarget[70] = 50;
    gMenuItemTarget[69] = 47;
    gMenuItemTarget[68] = 48;
    gMenuItemTarget[67] = 49;
    gMenuItemTarget[71] = 51;
    gMenuItemTarget[8] = 8;
    gMenuItemTarget[14] = 9;
    gMenuItemTarget[11] = 57;
    gMenuItemTarget[20] = 25;
    gMenuItemTarget[60] = 39;
    gMenuItemTarget[25] = 57;
    gMenuItemTarget[15] = 57;
    gMenuItemTarget[19] = 26;
    gMenuItemTarget[32] = 31;
    gMenuItemTarget[55] = 40;
    gMenuItemTarget[36] = 57;
    gMenuItemTarget[61] = 57;
    gMenuItemTarget[59] = 26;
    gMenuItemTarget[38] = 33;
    gMenuItemTarget[42] = 57;
    gMenuItemTarget[44] = 57;
    gMenuItemTarget[47] = 35;
    gMenuItemTarget[52] = 57;
    Tbl_Fill(gMenuItemFocus, -1, 0x50);
    gMenuItemFocus[9] = 8;
    gMenuItemFocus[10] = 8;
    gMenuItemFocus[12] = 11;
    gMenuItemFocus[13] = 11;
    gMenuItemFocus[26] = 25;
    gMenuItemFocus[16] = 15;
    gMenuItemFocus[17] = 15;
    gMenuItemFocus[18] = 15;
    gMenuItemFocus[33] = 32;
    gMenuItemFocus[34] = 32;
    gMenuItemFocus[35] = 32;
    gMenuItemFocus[37] = 36;
    gMenuItemFocus[39] = 38;
    gMenuItemFocus[40] = 38;
    gMenuItemFocus[41] = 38;
    gMenuItemFocus[43] = 42;
    gMenuItemFocus[45] = 44;
    gMenuItemFocus[46] = 44;
    gMenuItemFocus[48] = 47;
    gMenuItemFocus[49] = 47;
    gMenuItemFocus[50] = 47;
    gMenuItemFocus[51] = 47;
    gMenuItemFocus[53] = 52;
    gMenuItemFocus[54] = 52;
    gMenuItemFocus[56] = 55;
    gMenuItemFocus[57] = 55;
    gMenuItemFocus[58] = 55;
    gMenuItemFocus[62] = 61;
    Tbl_Fill(gMenuPadTarget, -1, 5);
    Tbl_Fill((s32*)gMenuMappedTarget, -1, 0x3A);
    ((s32*)gMenuMappedTarget)[0] = 1;
    ((s32*)gMenuMappedTarget)[1] = 3;
    ((s32*)gMenuMappedTarget)[3] = 2;
    ((s32*)gMenuMappedTarget)[2] = 4;
    ((s32*)gMenuMappedTarget)[6] = 7;
    ((s32*)gMenuMappedTarget)[12] = 13;
    ((s32*)gMenuMappedTarget)[16] = 17;
    ((s32*)gMenuMappedTarget)[20] = 21;
    ((s32*)gMenuMappedTarget)[21] = 22;
    ((s32*)gMenuMappedTarget)[11] = 10;
    ((s32*)gMenuMappedTarget)[15] = 10;
    ((s32*)gMenuMappedTarget)[19] = 10;
    ((s32*)gMenuMappedTarget)[28] = 27;
    ((s32*)gMenuMappedTarget)[37] = 36;
    ((s32*)gMenuMappedTarget)[22] = 4;
    ((s32*)gMenuMappedTarget)[10] = 8;
    ((s32*)gMenuMappedTarget)[13] = 8;
    ((s32*)gMenuMappedTarget)[14] = 8;
    ((s32*)gMenuMappedTarget)[17] = 8;
    ((s32*)gMenuMappedTarget)[18] = 8;
    ((s32*)gMenuMappedTarget)[23] = 8;
    ((s32*)gMenuMappedTarget)[51] = 42;
    ((s32*)gMenuMappedTarget)[50] = 42;
    ((s32*)gMenuMappedTarget)[48] = 42;
    ((s32*)gMenuMappedTarget)[47] = 42;
    ((s32*)gMenuMappedTarget)[49] = 42;
    ((s32*)gMenuMappedTarget)[25] = 24;
    ((s32*)gMenuMappedTarget)[39] = 38;
    ((s32*)gMenuMappedTarget)[26] = 24;
    ((s32*)gMenuMappedTarget)[41] = 40;
    ((s32*)gMenuMappedTarget)[9] = 8;
    ((s32*)gMenuMappedTarget)[56] = 42;
    ((s32*)gMenuMappedTarget)[58] = 4;
    Tbl_Fill(gMenuTriangleTarget, -1, 0x3A);
    gMenuTriangleTarget[5] = 4;
    gMenuTriangleTarget[6] = 5;
    gMenuTriangleTarget[39] = 38;
    gMenuTriangleTarget[36] = 29;
    gMenuTriangleTarget[7] = 5;
    gMenuTriangleTarget[8] = 5;
    gMenuTriangleTarget[24] = 5;
    gMenuTriangleTarget[27] = 5;
    gMenuTriangleTarget[31] = 30;
    gMenuTriangleTarget[35] = 34;
    gMenuTriangleTarget[34] = 29;
    gMenuTriangleTarget[32] = 29;
    gMenuTriangleTarget[38] = 29;
    gMenuTriangleTarget[33] = 32;
    gMenuTriangleTarget[40] = 38;
    gMenuTriangleTarget[29] = 4;
    gMenuTriangleTarget[42] = 4;
    gMenuTriangleTarget[25] = 24;
    gMenuTriangleTarget[30] = 29;
    gMenuTriangleTarget[43] = 42;
    gMenuTriangleTarget[9] = 8;
    gMenuTriangleTarget[44] = 42;
    gMenuTriangleTarget[45] = 42;
    gMenuTriangleTarget[46] = 42;
    gMenuTriangleTarget[51] = 42;
    gMenuTriangleTarget[50] = 42;
    gMenuTriangleTarget[47] = 42;
    gMenuTriangleTarget[48] = 42;
    gMenuTriangleTarget[49] = 42;
    gMenuTriangleTarget[26] = 24;
    gMenuTriangleTarget[41] = 40;
    gMenuTriangleTarget[56] = 42;
    gMenuTriangleTarget[58] = 4;
    Tbl_Fill((s32*)gMenuButtonFns, (s32)Menu_HandleItemButtons, 0x3A);
    gMenuButtonFns[0] = MenuItem_GotoMapped;
    gMenuButtonFns[1] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[3] = Screen_StepTimeout;
    gMenuButtonFns[42] = Menu_CheckSecretCombo;
    gMenuButtonFns[53] = Menu_CheckAnyButton;
    gMenuButtonFns[54] = Menu_ConfirmBack;
    gMenuButtonFns[55] = Menu_ConfirmBack;
    gMenuButtonFns[43] = SaveScreen_Step;
    gMenuButtonFns[44] = SaveScreen_Step2;
    gMenuButtonFns[45] = SaveScreen_Step3;
    gMenuButtonFns[46] = SaveScreen_Step4;
    gMenuButtonFns[49] = MenuItem_HandlePlayerOpts;
    gMenuButtonFns[51] = MenuItem_HandleSplitOpts;
    gMenuButtonFns[48] = VolumeScreen_Step;
    gMenuButtonFns[47] = Jukebox_Step;
    gMenuButtonFns[50] = MenuItem_GotoMappedBtn;
    gMenuButtonFns[21] = MenuItem_GotoMappedBtn;
    gMenuButtonFns[52] = func_80069A8C;
    gMenuButtonFns[56] = (MenuScreenFn)NameEntry_Step;
    gMenuButtonFns[26] = MenuItem_HandleCourseSel;
    gMenuButtonFns[57] = (MenuScreenFn)Menu_ExitToGame;
    gMenuButtonFns[2] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[6] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[12] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[16] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[20] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[22] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[11] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[15] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[19] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[25] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    gMenuButtonFns[39] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    gMenuButtonFns[58] = Menu_CheckAnyKeySfx;
    Tbl_Fill((s32*)gMenuStepFns, (s32)Screen_StepList, 0x24);
    gMenuStepFns[31] = Screen_StepSongs;
}
