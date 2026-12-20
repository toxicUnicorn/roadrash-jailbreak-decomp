// Racers_SetStartOrder (G): 23 instructions — only registers: r in a1, gGameState in a2 (the other way round in the original).
// Compiles (HitHist is already at the top of ovl_g.c). Checked: declaration order, `numPlayers <= unkAC`, v via if,
// without l, caching gGameState, h at the start of the loop; permuter — only hacks (2026-10-28)
// Fields r->hits / r->unk358->hits[numHits - 1] instead of offsets 0x3BC/0x3B2 — worse (33–51), 2026-10-30
// Racers_SetStartOrder (G): 23 інструкції — лише регістри: r у a1, gGameState у a2 (в оригіналі навпаки). Компілюється
// (HitHist уже вгорі ovl_g.c). Перевірено: порядок оголошень, `numPlayers <= unkAC`, v через if, без l, кеш gGameState,
// h на початку циклу; permuter — лише хаки (2026-10-28)
// Поля r->hits / r->unk358->hits[numHits - 1] замість зміщень 0x3BC/0x3B2 — гірше (33–51), 2026-10-30
void Racers_SetStartOrder(void) {
    RacerList* l = gRacerList;
    s32 n = *l->lastIndex;
    Racer* r = l->first;
    s32 c = 0;
    s32 v;
    HitHist* h;

    for (; n >= 0; n--) {
        v = r->unk140 == 0 && r->unkAC >= gGameState->numPlayers && (r->unk43C->unk1 & 0xF) != 2;
        c += v;
        r = (Racer*)((u8*)r + l->stride);
    }
    l = gRacerList;
    n = *l->lastIndex;
    r = l->first;
    for (; n >= 0; n--) {
        if ((r->unk43C->unk1 & 0xF) != 2 || r->unkAC < gGameState->numPlayers) {
            h = (HitHist*)((u8*)r + 0x3BC);
            if (r->unk140 != 0) {
                v = r->unk43C->place - c - 1;
                if (v < 0) {
                    v = 0;
                }
                v /= 2;
                if (v != 0) {
                    h->unk4 = v * 4;
                } else {
                    h->unk4 = 1;
                }
                if (((u8*)r->model)[0x23C] & 0x10) {
                    u8* m = (u8*)r->unk358;

                    ((HitHist*)(m + 0x3BC) + (s8)m[0x3B2] - 1)->unk4 = h->unk4;
                }
            } else {
                h->unk4 = 1;
            }
        }
        r = (Racer*)((u8*)r + l->stride);
    }
}
