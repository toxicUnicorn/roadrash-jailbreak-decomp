// 21 differences: different s0/s1 allocation and the order of computing gMusicBlocksLeft (the original loads it after srl).
// Did not help (2026-10-30): declaration order, a separate variable for the difference (20), after = st->pos (21),
// u32/s32 casts, volatile probes of pos and gMusicBlocksLeft (19–21); permuter (5 min, 580 → 90) — only with do {} while (0)
// and new_var
// 21 розбіжність: інший розподіл s0/s1 і порядок обчислення gMusicBlocksLeft (оригінал завантажує його після srl).
// Не допомогли (2026-10-30): порядок оголошень, окрема змінна для різниці (20), after = st->pos (21), касти u32/s32,
// volatile-проби pos і gMusicBlocksLeft (19–21); permuter (5 хв, 580 → 90) — лише з do {} while (0) і new_var
void MusStrm_Feed(s32 n) {
    Strm* st = &gIntroStrm;
    u32 before;

    if (gIntroStrm.unk0 < 0 || (gGameState->raceMode & 1)) {
        st = (Strm*)&gMusicStrm;
    }
    before = st->pos;
    Strm_QueueBlocks(st, n, 0, 0);
    gMusicBlocksLeft -= (st->pos - before) >> 14;
}
