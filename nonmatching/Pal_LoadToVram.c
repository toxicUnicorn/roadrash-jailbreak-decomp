// Pal_LoadToVram (I): 50 structural mismatches (2026-10-29, from Ghidra; was 67). The second loop — with pointers over
// gVramClears and off, two-dimensional arrays [n][...] (the original computes n·11 in the loop), the new off[8] goes
// straight into LoadImage (pal). Remaining: register allocation and order in the body of the second loop; the first
// loop with a pointer is worse; the slot for r.y is read separately into slot (like sVar1 in Ghidra), so sel++ is in
// the body after it
// Pal_LoadToVram (I): 50 структурних розбіжностей (2026-10-29, з Ghidra; було 67). Другий цикл — вказівниками по
// gVramClears і off, двовимірні масиви [n][...] (оригінал рахує n·11 у циклі), нове off[8] одразу йде в LoadImage (pal).
// Лишилося: розподіл регістрів і порядок у тілі другого циклу; перший цикл із вказівником гірший; слот для r.y
// читається окремо в slot (як sVar1 у Ghidra), тому sel++ — у тілі після нього
// VRAM page in a gVramLayout entry (an entry is 22 such elements, 0x58 bytes)
// Сторінка VRAM у записі gVramLayout (запис — 22 такі елементи, 0x58 байтів)
typedef struct {
    /* 0x0 */ u8 unk0;
    /* 0x1 */ u8 y;
    /* 0x2 */ u8 page;
    /* 0x3 */ u8 unk3;
} VramPage;

// Palette slot in gTexLayouts (8 bytes): VRAM start, column count and stride
// Слот палітр у gTexLayouts (8 байтів): початок у VRAM, кількість стовпців і крок
typedef struct {
    /* 0x0 */ u16 x;
    /* 0x2 */ u16 y;
    /* 0x4 */ u8 cols;
    /* 0x5 */ u8 pad5;
    /* 0x6 */ u8 step;
    /* 0x7 */ u8 pad7;
} PalSlot;

typedef struct {
    /* 0x0 */ s16 slot;
    /* 0x2 */ s16 unk2;
} PalSel;

extern s16 gRoadTpage;
extern PalSel gVramClears[12];
extern u16 gPalClutIds[12];

void Pal_LoadToVram(u16* p, u8* src) {
    Rect16 r;
    TIM_IMAGE img;
    s32* off = (s32*)src;
    s32 n = gGameState->numPlayers;
    s32 i;
    s32 k;
    u8* t = (u8*)gVramLayout;
    VramPage* e;
    PalSel* sel;
    PalSlot* ps;
    s32* o;
    u32* pal;
    s32 slot;

    for (i = 0, k = 7; i < 4; i++, k--) {
        off[i] += (s32)src;
        Tim_Load(&img, (u32*)off[i]);
        if (i != 3) {
            e = (VramPage*)&t[(n - 1) * 0x58 + k * 4];
            r.x = (e->page & 0xF) << 6;
            r.y = e->y + ((e->page & 0x10) << 4);
            r.w = img.prect->w;
            r.h = img.prect->h;
            LoadImage(&r, img.paddr);
            if (i == 0) {
                gRoadTpage = (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
            }
        }
    }
    n--;
    for (i = 0, sel = gVramClears, o = off; i < 12; i++) {
        pal = (u32*)(o[8] += (s32)src);
        r.x = ((gVramLayout[n].slot[sel->slot].page & 0xF) << 6) + ((PalSlot(*)[22])gTexLayouts)[n][sel->slot].x +
              (s16)(i % ((PalSlot(*)[22])gTexLayouts)[n][sel->slot].cols) * ((PalSlot(*)[22])gTexLayouts)[n][sel->slot].step;
        slot = sel->slot;
        o++;
        sel++;
        r.w = 16;
        r.h = 1;
        r.y = ((gVramLayout[n].slot[slot].page & 0x10) << 4) + ((PalSlot(*)[22])gTexLayouts)[n][slot].y +
              (s16)(i / ((PalSlot(*)[22])gTexLayouts)[n][slot].cols);
        LoadImage(&r, pal);
        gPalClutIds[i] = (r.y << 6) | ((r.x >> 4) & 0x3F);
    }
}
