// Ptx_SortByDepth (ptx, restored 2026-10-29 from the old wip): 21 structural — the prologue (base registers of
// gPlayers[g]); permuter: the alias pl = gPlayers with pl[g] gives 17, merging a with t is variable reuse, not taken
// Bubble-sorts n indices of gPtxSlots entries in list by depth (close ones by unk40), skipping -1; puts D_8005AEE0
// first
// Ptx_SortByDepth (ptx, відновлено 2026-10-29 зі старої wip): 21 структурна — пролог (регістри бази gPlayers[g]);
// permuter: псевдонім pl = gPlayers з pl[g] дає 17, злиття a з t — повторне використання змінної, не взято
// Сортує бульбашкою n індексів записів gPtxSlots у list за depth (близькі — за unk40),
// пропускаючи -1; D_8005AEE0 ставить на початок
void Ptx_SortByDepth(s32 n, s32* list, s32 g) {
    s16 v[3];
    s32 swapped;
    s32 lim;
    s32 i;
    s32 j;
    s32 a;
    s32 b;
    s32 t;
    s32 k;
    s32* q;
    Unk87E8* e;
    Player* pl = &gPlayers[g];

    v[0] = pl->rot[2][0];
    v[1] = pl->rot[2][1];
    v[2] = pl->rot[2][2];
    Vec3_DotS(((RouteAt*)pl->unk148)->node->r1, pl->rot[2]);
    swapped = 1;
    if (D_8005AEE0 != -1) {
        *list++ = D_8005AEE0;
        lim = 2;
    } else {
        lim = 1;
    }
    lim = n - lim;
    while (swapped > 0) {
        swapped = 0;
        for (i = 0; i < lim; i++) {
            if (list[i] == -1) {
                continue;
            }
            j = i + 1;
            a = gPtxSlots[list[i]].depth;
            q = &list[j];
            if (*q == -1) {
                while (j < lim) {
                    s32 x;
                    q++;
                    j++;
                    x = *q;
                    if (x != -1) {
                        break;
                    }
                }
                if (list[j] == -1) {
                    continue;
                }
            }
            k = list[j];
            e = &gPtxSlots[k];
            b = e->depth;
            if (ABS(a - b) < 0x280) {
                b = e->unk40;
                a = gPtxSlots[list[i]].unk40;
            }
            if (b < a) {
                t = list[i];
                swapped++;
                list[i] = k;
                list[j] = t;
            }
        }
    }
}
