// Menu_InitTables (F): menu table initialization. The loops (static inline Tbl_Fill) and all writes match in content,
// the mismatch is only in the write order (23 blocks): the original keeps constants that occur several times (57, 26,
// 8, 42, 24, 4…) in separate registers, and the scheduler moves their writes to the end of the group. The line order
// here is as in the original assembly; the real order in the source code is unknown (sorting by index gives worse
// results)
// 2026-10-31: 49 out of 356, 13 structural (was 210/39) — the write order of each group found with ordperm.py (local
// search in the preprocessed TU); declaring D_8009C6C8 as s32[] (without casts) changes nothing
// Menu_InitTables (F): ініціалізація таблиць меню. Цикли (static inline Tbl_Fill) і всі записи збігаються за складом,
// розбіжність лише в порядку записів (23 блоки): сталі, що трапляються кілька разів (57, 26, 8, 42, 24, 4…), оригінал
// тримає в окремих регістрах, а їхні записи планувальник зсуває в кінець групи. Порядок рядків тут — як в асемблері
// оригіналу; справжній порядок у вихідному коді невідомий (сортування за індексом дає гірше)
// 2026-10-31: 49 з 356, 13 структурних (було 210/39) — порядок записів кожної групи підібрано ordperm.py (локальний
// пошук у препроцесованому TU); оголошення D_8009C6C8 як s32[] (без кастів) нічого не змінює
extern s32 D_8009CAF8[];
extern s32 D_8009C9B0[];
extern s32 D_8009C8A8[];
extern s32 D_8009C7B8[];
extern MenuScreenFn D_8009C8C0[];
extern MenuScreenFn D_8009CC40[];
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
s32 func_8006AC80(u8* p);
s32 Menu_CheckAnyButton(u8* m);
s32 Menu_CheckSecretCombo(u8* m);
void func_8006B7BC(s8* p);
s32 func_8006BE84(u8* p);
s32 func_8006C06C(u8* p);
s32 func_8006C124(u8* p);
s32 func_8006C1DC(u8* p);
s32 func_8006C290(u8* p);
s32 Menu_ExitToGame(void);

// Fills t[0..i] with value v, from the end
// Заповнює t[0..i] значенням v, від кінця
static inline void Tbl_Fill(s32* t, s32 v, s32 i) {
    for (; i >= 0; i--) {
        t[i] = v;
    }
}

// Initial filling of the menu tables: D_8009CAF8, D_8009C9B0 (81 entries), D_8009C8A8 (6), D_8009C6C8, D_8009C7B8 (59
// entries, one per screen) — with screen numbers, the rest -1; screen handlers D_8009C8C0 (default
// Menu_HandleItemButtons) and item handlers D_8009CC40 (default func_8006B7BC)
// Початкове заповнення таблиць меню: D_8009CAF8, D_8009C9B0 (81 запис), D_8009C8A8 (6), D_8009C6C8, D_8009C7B8 (59
// записів, по одному на екран) — номерами екранів, решта -1; обробники екранів D_8009C8C0 (типово
// Menu_HandleItemButtons) і пунктів D_8009CC40 (типово func_8006B7BC)
void Menu_InitTables(void) {
    s32 i;

    Tbl_Fill(D_8009CAF8, -1, 0x50);
    D_8009CAF8[2] = 5;
    D_8009CAF8[3] = 29;
    D_8009CAF8[4] = 42;
    D_8009CAF8[5] = 6;
    D_8009CAF8[7] = 24;
    D_8009CAF8[6] = 27;
    D_8009CAF8[27] = 30;
    D_8009CAF8[28] = 32;
    D_8009CAF8[29] = 36;
    D_8009CAF8[30] = 34;
    D_8009CAF8[31] = 38;
    D_8009CAF8[63] = 43;
    D_8009CAF8[64] = 44;
    D_8009CAF8[65] = 45;
    D_8009CAF8[66] = 46;
    D_8009CAF8[70] = 50;
    D_8009CAF8[69] = 47;
    D_8009CAF8[68] = 48;
    D_8009CAF8[67] = 49;
    D_8009CAF8[71] = 51;
    D_8009CAF8[8] = 8;
    D_8009CAF8[14] = 9;
    D_8009CAF8[11] = 57;
    D_8009CAF8[20] = 25;
    D_8009CAF8[60] = 39;
    D_8009CAF8[25] = 57;
    D_8009CAF8[15] = 57;
    D_8009CAF8[19] = 26;
    D_8009CAF8[32] = 31;
    D_8009CAF8[55] = 40;
    D_8009CAF8[36] = 57;
    D_8009CAF8[61] = 57;
    D_8009CAF8[59] = 26;
    D_8009CAF8[38] = 33;
    D_8009CAF8[42] = 57;
    D_8009CAF8[44] = 57;
    D_8009CAF8[47] = 35;
    D_8009CAF8[52] = 57;
    Tbl_Fill(D_8009C9B0, -1, 0x50);
    D_8009C9B0[9] = 8;
    D_8009C9B0[10] = 8;
    D_8009C9B0[12] = 11;
    D_8009C9B0[13] = 11;
    D_8009C9B0[26] = 25;
    D_8009C9B0[16] = 15;
    D_8009C9B0[17] = 15;
    D_8009C9B0[18] = 15;
    D_8009C9B0[33] = 32;
    D_8009C9B0[34] = 32;
    D_8009C9B0[35] = 32;
    D_8009C9B0[37] = 36;
    D_8009C9B0[39] = 38;
    D_8009C9B0[40] = 38;
    D_8009C9B0[41] = 38;
    D_8009C9B0[43] = 42;
    D_8009C9B0[45] = 44;
    D_8009C9B0[46] = 44;
    D_8009C9B0[48] = 47;
    D_8009C9B0[49] = 47;
    D_8009C9B0[50] = 47;
    D_8009C9B0[51] = 47;
    D_8009C9B0[53] = 52;
    D_8009C9B0[54] = 52;
    D_8009C9B0[56] = 55;
    D_8009C9B0[57] = 55;
    D_8009C9B0[58] = 55;
    D_8009C9B0[62] = 61;
    Tbl_Fill(D_8009C8A8, -1, 5);
    Tbl_Fill((s32*)D_8009C6C8, -1, 0x3A);
    ((s32*)D_8009C6C8)[0] = 1;
    ((s32*)D_8009C6C8)[1] = 3;
    ((s32*)D_8009C6C8)[3] = 2;
    ((s32*)D_8009C6C8)[2] = 4;
    ((s32*)D_8009C6C8)[6] = 7;
    ((s32*)D_8009C6C8)[12] = 13;
    ((s32*)D_8009C6C8)[16] = 17;
    ((s32*)D_8009C6C8)[20] = 21;
    ((s32*)D_8009C6C8)[21] = 22;
    ((s32*)D_8009C6C8)[11] = 10;
    ((s32*)D_8009C6C8)[15] = 10;
    ((s32*)D_8009C6C8)[19] = 10;
    ((s32*)D_8009C6C8)[28] = 27;
    ((s32*)D_8009C6C8)[37] = 36;
    ((s32*)D_8009C6C8)[22] = 4;
    ((s32*)D_8009C6C8)[10] = 8;
    ((s32*)D_8009C6C8)[13] = 8;
    ((s32*)D_8009C6C8)[14] = 8;
    ((s32*)D_8009C6C8)[17] = 8;
    ((s32*)D_8009C6C8)[18] = 8;
    ((s32*)D_8009C6C8)[23] = 8;
    ((s32*)D_8009C6C8)[51] = 42;
    ((s32*)D_8009C6C8)[50] = 42;
    ((s32*)D_8009C6C8)[48] = 42;
    ((s32*)D_8009C6C8)[47] = 42;
    ((s32*)D_8009C6C8)[49] = 42;
    ((s32*)D_8009C6C8)[25] = 24;
    ((s32*)D_8009C6C8)[39] = 38;
    ((s32*)D_8009C6C8)[26] = 24;
    ((s32*)D_8009C6C8)[41] = 40;
    ((s32*)D_8009C6C8)[9] = 8;
    ((s32*)D_8009C6C8)[56] = 42;
    ((s32*)D_8009C6C8)[58] = 4;
    Tbl_Fill(D_8009C7B8, -1, 0x3A);
    D_8009C7B8[5] = 4;
    D_8009C7B8[6] = 5;
    D_8009C7B8[39] = 38;
    D_8009C7B8[36] = 29;
    D_8009C7B8[7] = 5;
    D_8009C7B8[8] = 5;
    D_8009C7B8[24] = 5;
    D_8009C7B8[27] = 5;
    D_8009C7B8[31] = 30;
    D_8009C7B8[35] = 34;
    D_8009C7B8[34] = 29;
    D_8009C7B8[32] = 29;
    D_8009C7B8[38] = 29;
    D_8009C7B8[33] = 32;
    D_8009C7B8[40] = 38;
    D_8009C7B8[29] = 4;
    D_8009C7B8[42] = 4;
    D_8009C7B8[25] = 24;
    D_8009C7B8[30] = 29;
    D_8009C7B8[43] = 42;
    D_8009C7B8[9] = 8;
    D_8009C7B8[44] = 42;
    D_8009C7B8[45] = 42;
    D_8009C7B8[46] = 42;
    D_8009C7B8[51] = 42;
    D_8009C7B8[50] = 42;
    D_8009C7B8[47] = 42;
    D_8009C7B8[48] = 42;
    D_8009C7B8[49] = 42;
    D_8009C7B8[26] = 24;
    D_8009C7B8[41] = 40;
    D_8009C7B8[56] = 42;
    D_8009C7B8[58] = 4;
    Tbl_Fill((s32*)D_8009C8C0, (s32)Menu_HandleItemButtons, 0x3A);
    D_8009C8C0[0] = MenuItem_GotoMapped;
    D_8009C8C0[1] = Menu_CheckAnyKeySfx;
    D_8009C8C0[3] = func_8006AC80;
    D_8009C8C0[42] = Menu_CheckSecretCombo;
    D_8009C8C0[53] = Menu_CheckAnyButton;
    D_8009C8C0[54] = Menu_ConfirmBack;
    D_8009C8C0[55] = Menu_ConfirmBack;
    D_8009C8C0[43] = func_8006C06C;
    D_8009C8C0[44] = func_8006C124;
    D_8009C8C0[45] = func_8006C1DC;
    D_8009C8C0[46] = func_8006C290;
    D_8009C8C0[49] = MenuItem_HandlePlayerOpts;
    D_8009C8C0[51] = MenuItem_HandleSplitOpts;
    D_8009C8C0[48] = VolumeScreen_Step;
    D_8009C8C0[47] = Jukebox_Step;
    D_8009C8C0[50] = MenuItem_GotoMappedBtn;
    D_8009C8C0[21] = MenuItem_GotoMappedBtn;
    D_8009C8C0[52] = func_80069A8C;
    D_8009C8C0[56] = (MenuScreenFn)NameEntry_Step;
    D_8009C8C0[26] = MenuItem_HandleCourseSel;
    D_8009C8C0[57] = (MenuScreenFn)Menu_ExitToGame;
    D_8009C8C0[2] = Menu_CheckAnyKeySfx;
    D_8009C8C0[6] = Menu_CheckAnyKeySfx;
    D_8009C8C0[12] = Menu_CheckAnyKeySfx;
    D_8009C8C0[16] = Menu_CheckAnyKeySfx;
    D_8009C8C0[20] = Menu_CheckAnyKeySfx;
    D_8009C8C0[22] = Menu_CheckAnyKeySfx;
    D_8009C8C0[11] = Menu_CheckAnyKeySfx;
    D_8009C8C0[15] = Menu_CheckAnyKeySfx;
    D_8009C8C0[19] = Menu_CheckAnyKeySfx;
    D_8009C8C0[25] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    D_8009C8C0[39] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    D_8009C8C0[58] = Menu_CheckAnyKeySfx;
    Tbl_Fill((s32*)D_8009CC40, (s32)func_8006B7BC, 0x24);
    D_8009CC40[31] = func_8006BE84;
}
