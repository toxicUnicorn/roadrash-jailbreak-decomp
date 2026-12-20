// func_800C0BE8 (G): 12 instructions — r and b in s1/s0 the other way round; the Ghidra form (pointer e, branch order
// of flags & 2) — 22–25, nested ifs and a local m (2026-10-30) — 12; permuter (600 s) matches only with do{}while(0)
// around the tail; 2026-10-28: the prototype in src fixed to Racer*, compiles; a pointer to unk43C instead of k — 22,
// the flags & 1 branch first — 60
// func_800C0BE8 (G): 12 інструкцій — r і b у s1/s0 навпаки; Ghidra-форма (вказівник e, порядок гілок flags & 2) —
// 22–25, вкладені if і локальна m (2026-10-30) — 12; permuter (600 с) збігається лише з do{}while(0) довкола хвоста;
// 2026-10-28: прототип у src виправлено на Racer*, компілюється; покажчик на unk43C замість k — 22, гілка flags & 1
// першою — 60
s32 func_800C0BE8(Racer* r, Racer* b, s32 c, s32 flags) {
    if (!(flags & 1)) {
        if (r->unk440 != 0 && Racer_CanBumpFrom((u8*)r, (u8*)b, -c) != 0) {
            s16 q[2];

            q[0] = 6;
            q[1] = b->unkAC;
            HitHist_Push(q, 2, r);
            return 0;
        }
    } else {
        u8 k;
        u8 v;

        if (flags & 2) {
            k = ((u8*)b->unk358->unk43C)[0xF];
        } else {
            k = ((u8*)b->unk43C)[0xF];
        }
        v = ((u8*)r->unk43C)[0x3D];
        if ((v & 0xF) < (v >> 4) && k != 0) {
            return 1;
        }
    }
    if (r->model->unk23C & 0x40) {
        Racer_PlayAnim(0x4D, r->model, 1);
    }
    HitHist_Pop((u8*)r);
    return 0;
}
