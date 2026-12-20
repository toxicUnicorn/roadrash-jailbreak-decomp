// Texture placement in the VRAM grid (gTexLayouts, 8 bytes): start, step in cells and their count per row
// Розміщення текстури в сітці VRAM (gTexLayouts, 8 байтів): початок, крок по клітинках і їх кількість у рядку
typedef struct {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ u8 cols;
    /* 0x5 */ u8 pad5;
    /* 0x6 */ u8 w;
    /* 0x7 */ u8 pad7;
} TexGrid;

extern TexGrid gTexLayouts[][22];

// Finds in thr (descending) the bound for t->key, takes slot *tbl[i] (0 if there is no exact match) and
// writes to t the slot's palette and the coordinates of cell t->cell in the grid of group g
// Знаходить у thr (за спаданням) межу для t->key, бере слот *tbl[i] (0, якщо точного збігу немає) і
// записує в t палітру слота й координати клітинки t->cell у сітці групи g
void PtxTex_SetFromThreshold(PtxTex* t, s32* thr, Unk9268** tbl, s32 g) {
    u32 n = gGameState->numPlayers;
    s32 i = 0;
    s32 k;
    TexGrid* c;
    s32 x;

    while (t->key < thr[i]) {
        i++;
    }
    if (t->key != thr[i]) {
        i = 0;
    }
    k = tbl[i]->unk0;
    t->clut = gVram0Slots[g][k].val;
    n--;
    c = &gTexLayouts[n][g];
    x = (((k & 0xF) + (gVramLayout[n].slot[g].page & 0xF)) << 6) + (c->x + t->cell % c->cols * c->w);
    t->uv = ((c->y + t->cell / c->cols) << 6) | ((x >> 4) & 0x3F);
}
