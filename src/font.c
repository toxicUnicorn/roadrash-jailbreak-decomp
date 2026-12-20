#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

void* P32 gStrTbl;
void* P32 * P32 gStrings;

// Frees the string table
// Звільняє таблицю рядків
void Font_FreeStrings(void) {
    if (gStrTbl != NULL) {
        Mem_Free(gStrTbl);
        gStrTbl = NULL;
    }
    gStrings = NULL;
}

// Frees font i
// Звільняє шрифт i
void Font_Free(s32 i) {
    if (gFonts[i].used && gFonts[i].file != NULL) {
        Mem_Free(gFonts[i].file);
    }
    gFonts[i].used = 0;
    gFonts[i].unk1 = 0;
    gFonts[i].unk2 = 0;
    gFonts[i].file = NULL;
}

// Empty in the original; called after the HUD of each frame
// В оригіналі порожня; її викликано після HUD кожного кадру
void Hud_FrameStub(void) {
}

u16 gClutIds[4]; // CLUT ids of loaded palettes / CLUT-ідентифікатори завантажених палітр
u16 gClutNext; // next palette slot (0..3) / наступний слот палітри (0..3)

// Uploads a 16-color palette into one of 4 slots of VRAM row y; returns the slot number (calls in F and I write it to
// ->clut).
// Matched (2026-10-30): i is s32 from a u16 counter, indexed into gClutIds as (u16)i — andi after LoadImage, as in the
// original
// Завантажує 16-кольорову палітру в один із 4 слотів рядка y VRAM; повертає номер слота (виклики в F та I пишуть його в
// ->clut).
// Збіглася (2026-10-30): i — s32 з u16-лічильника, у gClutIds індексується як (u16)i — andi після LoadImage, як в
// оригіналі
u16 Clut_Upload(u16* clut, s32 x0, s32 y) {
    Rect16 r;
    s32 i;
    u32 x;

    if (gClutNext >= 4) {
        gClutNext = 0;
    }
    r.w = 16;
    r.y = y;
    r.h = 1;
    i = gClutNext;
    gClutNext = i + 1;
    x = x0 + i * 16;
    r.x = x;
    LoadImage(&r, (u32*)clut);
    gClutIds[(u16)i] = (y << 6) | ((x >> 4) & 0x3F);
    return i;
}

void Text_DrawStrId(s32 font, s32 i, Rect16* r, s32 d, u32* e, s32 f);

// String i from table gStrings in rectangle r (align as in Font_DrawStr);
// align 3 goes through overlay 0x10 if it is loaded
// Рядок i з таблиці gStrings у прямокутнику r (align як у Font_DrawStr);
// align 3 — через оверлей 0x10, якщо він завантажений
void Font_DrawStrId(s32 font, s32 i, Rect16* r, u32* e, s32 f, u32 align) {
    s32 w;

    switch (align) {
        case 0:
            Font_DrawString(font, gStrings[i], r->x, r->y, e, f);
            break;
        case 1:
            w = Font_StrWidth(font, gStrings[i]);
            Font_DrawString(font, gStrings[i], (s16)(r->x + r->w - w), r->y, e, f);
            break;
        case 2:
            w = Font_StrWidth(font, gStrings[i]);
            Font_DrawString(font, gStrings[i], (s16)(r->x + (r->w >> 1) - (w >> 1)), r->y, e, f);
            break;
        case 3:
            if (gLoadedOverlays & 0x10) {
                Text_DrawStrId(font, i, r, 0, e, f);
            }
            break;
    }
}

// String s in rectangle r: align 0 — left, 1 — right, 2 — centered
// Рядок s у прямокутнику r: align 0 — ліворуч, 1 — праворуч, 2 — по центру
void Font_DrawStr(s32 font, char* s, Rect16* r, u32* e, s32 f, u32 align) {
    s32 w;

    switch (align) {
        case 0:
            Font_DrawString(font, s, r->x, r->y, e, f);
            break;
        case 1:
            w = Font_StrWidth(font, s);
            Font_DrawString(font, s, (s16)(r->x + r->w - w), r->y, e, f);
            break;
        case 2:
            w = Font_StrWidth(font, s);
            Font_DrawString(font, s, (s16)(r->x + (r->w >> 1) - (w >> 1)), r->y, e, f);
            break;
    }
}

// Draws string number i at point (x, y)
// Малює рядок номер i у точці (x, y)
void Font_DrawStrIdAt(s32 a, s32 i, s16 x, s16 y, u32* e, s32 f) {
    if (gStrings != NULL) {
        Font_DrawString(a, gStrings[i], x, y, e, f);
    }
}

// Draws string s with font `font` starting at (x, y): each glyph is a semi-transparent POLY_FT4 of color col added to
// table ot
// Малює рядок s шрифтом font, починаючи з точки (x, y): кожен гліф — напівпрозорий POLY_FT4 кольору col, доданий у
// таблицю ot
void Font_DrawString(s32 font, char* s, s16 x, s16 y, u32* ot, u32 col) {
    FontSlot* f;
    u8* g;
    u32* p;
    s32 n;
    s32 i;
    s32 cnt;
    s16 sp;
    u16 clut;
    u16 tpage;
    u8 c;
    s16 w;
    s16 h;
    s16 x0, x1, y0, y1;
    u8 u0, u1, v0, v1;
#ifdef PC_PORT
    s16 sp0;
#endif

    if (font == -1) {
        return;
    }
    f = &gFonts[font];
    clut = gClutIds[f->clut];
    tpage = f->tpage;
    n = strlen(s);
    g = Font_FindGlyph(' ', f->file, f->glyphs);
    if (g != NULL) {
        sp = (s8)g[8];
    } else {
        sp = 8;
    }
    cnt = 0;
    if (gDisp->primNext + n * sizeof(PolyFT4) >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, n * sizeof(PolyFT4));
    }
    p = (u32*)gDisp->primNext;
#ifdef PC_PORT
    sp0 = x;
#endif
    for (i = 0; i < n; i++) {
        c = s[i];
        if (c == ' ') {
            x += sp;
            continue;
        }
        g = Font_FindGlyph(c, f->file, f->glyphs);
        if (g == NULL) {
            continue;
        }
        cnt++;
        w = g[2];
        h = g[3];
        x0 = x + (s8)g[9];
        y0 = y + (s8)g[10];
        u0 = f->u + g[4];
        x1 = x0 + w;
        u1 = w + u0;
        v0 = f->v + g[6];
        v1 = h + v0;
        y1 = y0 + h;
        p[0] = *ot | 0x09000000;
        p[1] = col | 0x2E000000;
        p[2] = x0 | (y0 << 16);
        p[3] = u0 | (v0 << 8) | (clut << 16);
        p[4] = x1 | (y0 << 16);
        p[5] = u1 | (v0 << 8) | (tpage << 16);
        p[6] = x0 | (y1 << 16);
        p[7] = u0 | (v1 << 8);
        p[8] = x1 | (y1 << 16);
        p[9] = u1 | (v1 << 8);
        *ot = (u32)p;
        p += 10;
        x += (s8)g[8];
    }
    gDisp->primNext += cnt * sizeof(PolyFT4);
#ifdef PC_PORT
    Port_HudPrims(gDisp->primNext - cnt * sizeof(PolyFT4), gDisp->primNext, sp0, x); // the HUD text in a wide frame / текст HUD у широкому кадрі
#endif
}

// Width of string number i in pixels
// Ширина рядка номер i в пікселях
s32 Font_StrIdWidth(s32 a, s32 i) {
    return Font_StrWidth(a, gStrings[i]);
}

#ifndef PORT_64 // 64-bit port: size_t is 8 bytes, the C library declares it / 64-бітний порт: size_t має 8 байтів, оголошення дає бібліотека C
unsigned int strlen(const char* s);
#endif

// Width of string s in font font, in pixels
// Ширина рядка s шрифтом font у пікселях
s32 Font_StrWidth(s32 font, char* s) {
    s16 w = 0;
    FontSlot* f;
    s32 n;
    s32 i;
    u8* g;

    if (font != -1) {
        f = &gFonts[font];
        n = strlen(s);
        for (i = 0; i < n; i++) {
            g = Font_FindGlyph(s[i], f->file, f->glyphs);
            if (g != NULL) {
                w += (s8)g[8];
            }
        }
    }
    return w;
}

// Glyph of character c: first the direct address (table starting at space), otherwise binary search
// Гліф символу c: спершу пряма адреса (таблиця від пробілу), інакше двійковий пошук
u8* Font_FindGlyph(u8 c, Font* f, u8* tbl) {
    u8* e = tbl + (c - 0x20) * 11;

    if (*e == c) {
        return e;
    }
    return BSearch_U8Key(c, tbl, f->numGlyphs, 11);
}

// Binary search for an entry of size size whose first byte equals key
// Двійковий пошук запису розміру size, перший байт якого дорівнює key
u8* BSearch_U8Key(u8 key, u8* base, s32 n, s32 size) {
    u8* p;
    s32 d;

    while (n != 0) {
        p = base + (n >> 1) * size;
        d = key - *p;
        if (d == 0) {
            return p;
        }
        if (d > 0) {
            base = p + size;
            n--;
        }
        n >>= 1;
    }
    return NULL;
}

// No courses are won
// Жодної траси не виграно
void Progress_ClearCoursesWon(void) {
    s32 i;

    for (i = 0; i < 65; i++) {
        gSave.coursesWon[i >> 3] &= ~(1 << (i & 7));
    }
}

// No fugitives are caught
// Жодного втікача не спіймано
void Progress_ClearFugitivesCaught(void) {
    s32 i;

    for (i = 0; i < 18; i++) {
        gSave.fugitivesCaught[i >> 3] &= ~(1 << (i & 7));
    }
}
