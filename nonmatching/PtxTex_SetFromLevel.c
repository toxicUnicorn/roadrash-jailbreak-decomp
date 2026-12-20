// 2 structural differences: the original computes (i & 0xF) << 2 at the start and adds | 3 at the end (ori, then or);
// the entry address gVram1Slots appears twice in the expression itself (with a local pointer GCC places lui after
// reading k)
// 2 структурні розбіжності: оригінал рахує (i & 0xF) << 2 на початку, а | 3 додає наприкінці (ori, потім or); адреса
// запису gVram1Slots — двічі в самому виразі (з локальним покажчиком GCC ставить lui після читання k)
// An entry of the gVram1Slots table as PtxTex_SetFromLevel sees it
// Запис таблиці gVram1Slots, яким його бачить PtxTex_SetFromLevel
typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ u16 unk4;
    /* 0x6 */ u8 pad6;
    /* 0x7 */ u8 unk7;
} KeyValB;


// Picks a level by the thresholds lv (descending) and, from table tbl, sets the sprite's palette and size
// Обирає рівень за порогами lv (за спаданням) і за таблицею tbl ставить спрайту палітру й розміри
void PtxTex_SetFromLevel(PtxTex* p, s32* lv, Unk9268** tbl, s32 g) {
    s32 i;
    s32 k;

    i = 0;
    while (p->key < lv[i]) {
        i++;
    }
    if (p->key != lv[i]) {
        i = 0;
    }
    k = tbl[i]->unk0;
    p->dv = ((KeyValB*)&gVram1Slots[g][k])->unk7;
    p->clut = ((KeyValB*)&gVram1Slots[g][k])->unk4;
    i = (k >> 1) + gVramLayout[gGameState->numPlayers - 1].slot[g + 2].page;
    p->uv = ((i & 0xF) << 2) | ((((i & 0x10) << 4) + (((k & 1) << 7) + (p->cell + 0x60))) << 6) | 3;
}
