// HitHist_Push (G): 36 differences. Control flow almost matches; remaining: 1) a swap of registers r/q/n (original: n
// s0, r s1, q s3); 2) the exit from the search loop (--i <= 0) in the original goes straight to default, while ours
// goes to a repeated check of i > 0. The function returns 1 — for this draft the prototype in ovl_g.c must be s32, not
// void. An empty case 0 gives the tree beq 1 / slti 2 / bne 2, and goto append is a shared p++ for case 1 and default.
// Did not help (2026-10-30): the "found" code in the loop (155) or via goto found (154), if (i <= 0) break; (36), for
// instead of do (155)
// HitHist_Push (G): 36 розбіжностей. Потік керування майже збігається; лишились: 1) обмін регістрів r/q/n (оригінал:
// n s0, r s1, q s3); 2) вихід із циклу пошуку (--i <= 0) в оригіналі йде одразу на default, а в нас — на повторну
// перевірку i > 0. Функція повертає 1 — для цієї чернетки прототип у ovl_g.c має бути s32, а не void. Порожній
// case 0 дає дерево beq 1 / slti 2 / bne 2, а goto append — спільне p++ для case 1 і default.
// Не допомогли (2026-10-30): код «знайдено» в циклі (155) чи за goto found (154), if (i <= 0) break; (36), for замість
// do (155)
s32 HitHist_Push(s16* q, s32 mode, Racer* e) {
    u8* r = (u8*)e;
    s8* n = (s8*)(r + 0x3B2);
    HitHist* p;
    s8 i;

    if (*n >= 16) {
        *n = 1;
        Mem_Set32(r + 0x3C4, 0, 0x78);
    }
    if (*n == 0) {
        p = (HitHist*)(r + 0x3BC);
    } else {
        switch (mode) {
            case 0:
                break;
            case 2:
                i = *n;
                do {
                    p = (HitHist*)(r + 0x3BC) + i - 1;
                    if (p->type == ((HitHist*)q)->type && p->id == ((HitHist*)q)->id) {
                        break;
                    }
                } while (--i > 0);
                if (i > 0) {
                    if (i == *n) {
                        return 1;
                    }
                    ((HitHist*)q)->unk6 = p->unk6;
                    do {
                        i++;
                        p[0] = p[1];
                        p++;
                    } while (i < *n);
                    *p = *(HitHist*)q;
                    return 1;
                }
                break;
            case 1:
                p = (HitHist*)(r + 0x3BC) + *n - 1;
                if (p->type == ((HitHist*)q)->type && p->id == ((HitHist*)q)->id) {
                    return 1;
                }
                goto append;
        }
        p = (HitHist*)(r + 0x3BC) + *n - 1;
    append:
        p++;
    }
    (*n)++;
    *p = *(HitHist*)q;
    p->unk4 = 0;
    p->unk6 = 0;
    p->unk6 = ((u32)(gGameState->frame * 0x884 + 0x8000) >> 16) | 0xC000;
    if ((*(u32*)(r + 0x230) & 0x8000000) && D_800541D4[*(u16*)(*(u8**)(r + 0x354) + 0x220)][1] == 3) {
        func_800C4550(*(u16*)(D_8005AD4C + (*(u8**)(r + 0x354))[0x239] * 12), *(Racer**)(r + 0x354), 2);
    }
    return 1;
}
