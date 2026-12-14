// func_80069A8C (F): name entry for the records table. 18 instructions remain — only registers in the block after the
// row shift (case 7/8): in the original the address of row n is in a0, the gPlayerRecs base in v1, ours v1 and t0/a0.
// Variable n is shared for the grid cell number and the table place (both in s2 in the original); t at function level
// gets no register, so GCC recomputes &gSave into t0 every time, as in the original
// Name entry for the records table: the same character grid as in NameEntry_Step, but "done" (7–8) inserts the result
// of player gSave.curPlayer (time gPlayerRecs, bike, opponents/traffic/cops marks) into the track table D_80053A88 and,
// if it is first place, copies it to the table header D_800D9C40. Returns 1 to exit, otherwise 2
// func_80069A8C (F): введення імені для таблиці рекордів. Лишається 18 інструкцій — лише регістри в блоці після зсуву
// рядків (case 7/8): в оригіналі адреса рядка n у a0, база gPlayerRecs у v1, у нас v1 і t0/a0. Змінна n спільна для
// номера клітинки сітки й місця в таблиці (в оригіналі обидва в s2); t на рівні функції не дістає регістра, тому GCC
// щоразу заново рахує &gSave у t0, як в оригіналі
// Введення імені для таблиці рекордів: та сама сітка символів, що й у NameEntry_Step, але «готово» (7–8) вставляє
// результат гравця gSave.curPlayer (час gPlayerRecs, мотоцикл, позначки opponents/traffic/cops) у таблицю траси
// D_80053A88 і, якщо це перше місце, копіює в заголовок таблиці D_800D9C40. Повертає 1 для виходу, інакше 2
s32 func_80069A8C(s8* p) {
    s32 r = 0;
    s32 i;
    s32 k;
    s32 n;
    s8* t = (s8*)&gSave;

    if (*(s16*)(p + 2) == 0x7FFF) {
        D_8005ACAC = 0;
        D_8009CCD4 = 0;
        D_8009CCD8 = 0;
        D_80088DF0 = 0;
    }
    for (i = p[0xE]; i < p[0xE] + p[0xF] && r == 0; i++) {
        if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
            MenuSfx_Play(3);
            MS->next = 0x1A;
            r = 1;
        } else if (gPads[i].ent[PADK_CROSS].pressed > 0) {
            r = 2;
            if (D_8009CCD8 == 4) {
                switch (D_8009CCD4) {
                case 3:
                case 4:
                    if ((u32)D_80088DF0 < 8) {
                        D_80088C84[D_80088DF0] = ' ';
                        if (D_80088DF0 < 7) {
                            D_80088DF0++;
                        }
                    }
                    break;
                case 5:
                case 6:
                    D_80088C84[D_80088DF0] = '_';
                case 0:
                case 1:
                    if (D_80088DF0 > 0) {
                        D_80088DF0--;
                    }
                    break;
                case 7:
                case 8: {
                    BestTbl* tb;
                    s32 pl;
                    s32 trk;

                    D_80088C84[8] = 0;
                    n = 0;
                    pl = (u8)t[0x13];
                    trk = ((SaveData*)t)->course - 0x38;
                    tb = (BestTbl*)D_80053A88 + trk;
                    for (k = 7; k >= 0; k--) {
                        if (tb->rows[k].time >= gPlayerRecs[pl].unk0) {
                            n = k;
                        }
                    }
                    for (k = 7; n < k; k--) {
                        tb->rows[k].flagE6 = tb->rows[k - 1].flagE6;
                        tb->rows[k].flagE7 = tb->rows[k - 1].flagE7;
                        tb->rows[k].flagE8 = tb->rows[k - 1].flagE8;
                        tb->rows[k].time = tb->rows[k - 1].time;
                        tb->rows[k].bike = tb->rows[k - 1].bike;
                        strcpy(tb->rows[k].name, tb->rows[k - 1].name);
                    }
                    tb->rows[n].bike = gPlayerRecs[pl].unk7;
                    tb->rows[n].time = gPlayerRecs[pl].unk0;
                    tb->rows[n].flagE6 = ((SaveData*)t)->cops;
                    tb->rows[n].flagE7 = ((SaveData*)t)->opponents;
                    tb->rows[n].flagE8 = ((SaveData*)t)->traffic;
                    for (k = 0; k < 8; k++) {
                        if (D_80088C84[k] == '_') {
                            D_80088C84[k] = ' ';
                        }
                    }
                    strcpy(tb->rows[n].name, D_80088C84);
                    if (n == 0) {
                        for (k = 0; k < 4; k++) {
                            ((s32*)tb->pad0)[k] = D_800D9C40[k];
                        }
                    }
                    MS->next = 0x1A;
                    r = 1;
                    break;
                }
                case 2:
                    if (D_80088DF0 < 7) {
                        D_80088DF0++;
                    }
                    break;
                }
            } else {
                n = D_8009CCD8 * 9 + D_8009CCD4;
                D_80088C84[D_80088DF0] = D_80088C9C[n];
                if (D_80088DF0 < 7) {
                    D_80088DF0++;
                }
            }
        } else if (gPads[i].ent[PADK_RIGHT].pressed != 0) {
            r = 2;
            switch (D_8009CCD4) {
            case 0:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                if (D_8009CCD8 == 4) {
                    D_8009CCD4 += 2;
                } else {
                    D_8009CCD4 += 1;
                }
                break;
            default:
                D_8009CCD4++;
                break;
            }
            if (D_8009CCD4 >= 9) {
                D_8009CCD4 = 0;
            }
        } else if (gPads[i].ent[PADK_LEFT].pressed != 0) {
            r = 2;
            switch (D_8009CCD4) {
            case 1:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
                if (D_8009CCD8 == 4) {
                    D_8009CCD4 -= 2;
                } else {
                    D_8009CCD4 -= 1;
                }
                break;
            default:
                D_8009CCD4--;
                break;
            }
            if (D_8009CCD4 < 0) {
                D_8009CCD4 = 8;
            }
        } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
            r = 2;
            if (++D_8009CCD8 >= 5) {
                D_8009CCD8 = 0;
            }
        } else if (gPads[i].ent[PADK_UP].pressed != 0) {
            r = 2;
            if (--D_8009CCD8 < 0) {
                D_8009CCD8 = 4;
            }
        }
    }
    if (r == 0) {
        r = 2;
    }
    RODATA_PAD(); // in the original TU the next function's jump table is aligned to 8 / у TU оригіналу таблиця переходів наступної функції вирівняна на 8
    return r;
}
