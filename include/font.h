#ifndef FONT_H
#define FONT_H

// Fonts and their state (font.c)
// Шрифти та їхній стан (font.c)
#include "common.h"
#include "game.h"
#include "main.h"

typedef struct {
    /* 0x00 */ s8 used;
    /* 0x01 */ u8 unk1;
    /* 0x02 */ u8 unk2;
    /* 0x03 */ s8 clut; // index into gClutIds / індекс у gClutIds
    /* 0x04 */ void* P32 file;
    /* 0x08 */ u8* P32 glyphs;
    /* 0x0C */ u8* P32 hdr; // font header: +6 — width in VRAM, +0xC — word with VRAM coordinates / заголовок шрифту: +6 — ширина у VRAM, +0xC — слово з координатами у VRAM
    /* 0x10 */ u16 tpage;
    /* 0x12 */ u8 u; // top-left corner of the font in the texture page (u, v) / лівий верхній кут шрифту в текстурній сторінці (u, v)
    /* 0x13 */ u8 v;
    /* 0x14 */ s16 maxW; // maximum glyph width and height (Font_Load) / найбільші ширина й висота гліфа (Font_Load)
    /* 0x16 */ s16 maxH;
} FontSlot;

typedef struct {
    /* 0x00 */ u8 pad0[0xA];
    /* 0x0A */ u16 numGlyphs;
} Font;

extern FontSlot gFonts[];

extern s16 gPauseListSel[];

void Font_DrawString(s32 font, char* s, s16 x, s16 y, u32* ot, u32 col);

s32 Font_StrWidth(s32 font, char* s);

u8* BSearch_U8Key(u8 key, u8* base, s32 n, s32 size);

void Font_FreeStrings(void);
// Font state (font.c); overlays F and I reset it the same way
// Стан шрифтів (font.c); оверлеї F та I скидають його однаково
extern s32 gFontsLoaded;
extern FontSlot* P32 gCurFont; // current font / поточний шрифт
extern s32 gLastFontSlot;
extern void* P32 * P32 gStrings;
extern u16 gClutNext;
extern u16 gFontClut[16]; // 16-color palette (Clut_Upload in F and I) / 16-кольорова палітра (Clut_Upload у F та I)
u16 Clut_Upload(u16* clut, s32 x0, s32 y);
void Font_Free(s32 i);
void Hud_FrameStub(void);
void Font_DrawStrIdAt(s32 a, s32 i, s16 x, s16 y, u32* e, s32 f);
void Font_DrawStrId(s32 font, s32 i, Rect16* r, u32* e, s32 f, u32 align);
void Font_DrawStr(s32 font, char* s, Rect16* r, u32* e, s32 f, u32 align);
s32 Font_StrIdWidth(s32 a, s32 i);
u8* Font_FindGlyph(u8 c, Font* f, u8* tbl);

void Cheat_Reset(void);

#endif // FONT_H
