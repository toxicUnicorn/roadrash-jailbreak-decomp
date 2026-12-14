// 4 mismatches: only kept/n (a3/a2) swapped. The form as in Blk_UnloadPassed (first/last from gChanTbl, without the
// local t) removed the i/e pair; kept = n = 0 gives the correct prologue. Declaration order, n = kept = 0, the continue
// form, an inverted condition do not help; permuter (5 min) — only hacks.
// 4 розбіжності: лише kept/n (a3/a2) переставлено. Форма як у Blk_UnloadPassed (first/last з gChanTbl, без локальної t)
// зняла пару i/e; kept = n = 0 дає правильний пролог. Порядок оголошень, n = kept = 0, continue-форма, обернена умова
// не допомагають; permuter (5 хв) — лише хаки.
s32 Chan_CountFree(s32 g) {
    u32 first = gChanTbl->range[g].first;
    u32 last = gChanTbl->range[g].last;
    s32 kept;
    s32 n;
    u32 i;
    Unk24* e;

    kept = n = 0;
    e = &gChanTbl->ent[first];
    for (i = first; i <= last; i++, e++) {
        if (e->flags == 0) {
            if (gGameState->numPlayers == 1 && kept < 2) {
                kept++;
            } else {
                n++;
            }
        }
    }
    return n;
}
