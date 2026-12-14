// 21 differences: different s0/s1 allocation and the order of computing D_8005B520 (the original loads it after srl).
// Did not help (2026-10-30): declaration order, a separate variable for the difference (20), after = st->pos (21),
// u32/s32 casts, volatile probes of pos and D_8005B520 (19–21); permuter (5 min, 580 → 90) — only with do {} while (0)
// and new_var
// 21 розбіжність: інший розподіл s0/s1 і порядок обчислення D_8005B520 (оригінал завантажує його після srl).
// Не допомогли (2026-10-30): порядок оголошень, окрема змінна для різниці (20), after = st->pos (21), касти u32/s32,
// volatile-проби pos і D_8005B520 (19–21); permuter (5 хв, 580 → 90) — лише з do {} while (0) і new_var
void MusStrm_Feed(s32 n) {
    Strm* st = &D_800D7F90;
    u32 before;

    if (D_800D7F90.unk0 < 0 || (gGameState->raceMode & 1)) {
        st = (Strm*)&D_800CD670;
    }
    before = st->pos;
    Strm_QueueBlocks(st, n, 0, 0);
    D_8005B520 -= (st->pos - before) >> 14;
}
