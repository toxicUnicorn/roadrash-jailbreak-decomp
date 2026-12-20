#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "inline_c.h"
#include "prim2d.h"

// Screen primitives: F4/G4/FT4 quads, hexagons and octagons, sun glare, marker
// Екранні примітиви: чотирикутники F4/G4/FT4, шести- і восьмикутники, відблиск сонця, маркер

// Sets the rotation part of m to identity (translation t is left untouched). Pairs of s16 are written as 32-bit words,
// which relies on little-endian byte order
// Робить поворот у m одиничним (зсуву t не чіпає). Пари s16 записує 32-бітними словами, а це розраховано на порядок
// байтів little-endian
void Mat3_SetIdentity(Mat* m) {
    ((s32*)m->m)[0] = 0x1000;
    ((s32*)m->m)[1] = 0;
    ((s32*)m->m)[2] = 0x1000;
    ((s32*)m->m)[3] = 0;
    ((s32*)m->m)[4] = 0x1000;
}

// Semi-transparent quad (POLY_F4, code 0x2A) into table ot
// Напівпрозорий чотирикутник (POLY_F4, код 0x2A) у таблицю ot
void Prim_AddF4Semi(Point16* pts, u32* col, u32* ot) {
    u32* p;

    if (gDisp->primNext + 0x18 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x18);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext += 0x18;
    p[0] = *ot;
    *ot = (u32)p;
    p[1] = *col;
    ((u8*)p)[3] = 5;
    ((u8*)p)[7] = 0x2A;
    p[2] = ((u32*)pts)[0];
    p[3] = ((u32*)pts)[1];
    p[4] = ((u32*)pts)[2];
    p[5] = ((u32*)pts)[3];
}

// Opaque quad (POLY_F4, code 0x28) into table ot
// Непрозорий чотирикутник (POLY_F4, код 0x28) у таблицю ot
void Prim_AddF4(Point16* pts, u32* col, u32* ot) {
    u32* p;

    if (gDisp->primNext + 0x18 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x18);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext += 0x18;
    p[0] = *ot;
    *ot = (u32)p;
    p[1] = *col;
    ((u8*)p)[3] = 5;
    ((u8*)p)[7] = 0x28;
    p[2] = ((u32*)pts)[0];
    p[3] = ((u32*)pts)[1];
    p[4] = ((u32*)pts)[2];
    p[5] = ((u32*)pts)[3];
}

// Semi-transparent gradient quad (POLY_G4, code 0x3A): colors col, 0, col, 0
// Напівпрозорий чотирикутник із градієнтом (POLY_G4, код 0x3A): кольори col, 0, col, 0
void Prim_AddG4Semi(Point16* pts, u32* col, u32* ot) {
    u32* p;

    if (gDisp->primNext + 0x24 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x24);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext += 0x24;
    p[0] = *ot;
    *ot = (u32)p;
    p[1] = *col;
    p[3] = 0;
    p[5] = *col;
    p[7] = 0;
    ((u8*)p)[3] = 8;
    ((u8*)p)[7] = 0x3A;
    p[2] = ((u32*)pts)[0];
    p[4] = ((u32*)pts)[1];
    p[6] = ((u32*)pts)[2];
    p[8] = ((u32*)pts)[3];
}

// Semi-transparent textured quad (POLY_FT4, code 0x2E) with texture tex
// Напівпрозорий текстурований чотирикутник (POLY_FT4, код 0x2E) з текстурою tex
void Prim_AddFT4Semi(Point16* pts, u32* col, s32 tex, u32* ot) {
    TexRect* t = &gTexRects[tex];
    u32* p;

    if (gDisp->primNext + 0x28 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x28);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext += 0x28;
    p[0] = *ot;
    *ot = (u32)p;
    p[1] = *col;
    ((u8*)p)[3] = 9;
    ((u8*)p)[7] = 0x2E;
    p[2] = ((u32*)pts)[0];
    p[4] = ((u32*)pts)[1];
    p[6] = ((u32*)pts)[2];
    p[8] = ((u32*)pts)[3];
    ((PolyFT4*)p)->u0 = t->u;
    ((PolyFT4*)p)->v0 = t->v + (t->h - 1);
    ((PolyFT4*)p)->u1 = t->u;
    ((PolyFT4*)p)->v1 = t->v;
    ((PolyFT4*)p)->u2 = t->u + (t->w - 1);
    ((PolyFT4*)p)->v2 = t->v + (t->h - 1);
    ((PolyFT4*)p)->u3 = t->u + (t->w - 1);
    ((PolyFT4*)p)->v3 = t->v;
    ((PolyFT4*)p)->tpage = (t->tpage & ~0x60) | 0x20;
    ((PolyFT4*)p)->clut = t->clut[0];
}

// Textured quad (Prim_AddFT4Semi) with center c and half-sides dx, dy; tex — index into gTexRects
// Текстурований чотирикутник (Prim_AddFT4Semi) із центром c і півсторонами dx, dy; tex — індекс у gTexRects
void Prim_AddFT4Centered(Point16* c, u32* col, s32 dx, s32 dy, u8 tex, u32* ot) {
    Point16 pts[4];

    pts[0].x = c->x - dx;
    pts[0].y = c->y + dy;
    pts[1].x = c->x + dx;
    pts[1].y = c->y + dy;
    pts[2].x = c->x - dx;
    pts[2].y = c->y - dy;
    pts[3].x = c->x + dx;
    pts[3].y = c->y - dy;
    Prim_AddFT4Semi(pts, col, tex, ot);
}

// Hexagon with center c, width w and height h: two trapezoids with a shared edge (pts[2], pts[3])
// Шестикутник із центром c, шириною w і висотою h: дві трапеції зі спільним ребром (pts[2], pts[3])
void Prim_AddHexagon(Point16* c, u32* col, s32 w, s32 h, u32* ot) {
    Point16 pts[6];

    pts[0].x = c->x - w / 4;
    pts[0].y = c->y + h / 2;
    pts[1].x = c->x + w / 4;
    pts[1].y = c->y + h / 2;
    pts[2].x = c->x - w / 2;
    pts[2].y = c->y;
    pts[3].x = c->x + w / 2;
    pts[3].y = c->y;
    pts[4].x = c->x - w / 4;
    pts[4].y = c->y - h / 2;
    pts[5].x = c->x + w / 4;
    pts[5].y = c->y - h / 2;
    Prim_AddF4Semi(&pts[0], col, ot);
    Prim_AddF4Semi(&pts[2], col, ot);
}

extern SVec16 gOctagonVerts[8];

// Octagon around c (vertices from gOctagonVerts, scale dx/dy in 1/256): three strips of 4 vertices
// Восьмикутник навколо c (вершини з gOctagonVerts, масштаб dx/dy у 1/256): три смуги по 4 вершини
void Prim_AddOctagon(Point16* c, u32* col, s32 dx, s32 dy, u32* ot) {
    Point16 pts[8];
    s32 i;

    for (i = 0; i < 8; i++) {
        pts[i].x = c->x + dx * gOctagonVerts[i].x / 256;
        pts[i].y = c->y + dy * gOctagonVerts[i].y / 256;
    }
    Prim_AddF4Semi(&pts[0], col, ot);
    Prim_AddF4Semi(&pts[2], col, ot);
    Prim_AddF4Semi(&pts[4], col, ot);
}

extern SVec16 gGlowOctVerts[8];

// Octagonal ring of thickness 5 around c: eight POLY_G4 strips
// Восьмикутне кільце товщиною 5 навколо c: вісім смуг POLY_G4
void Prim_AddOctRing(Point16* c, u32* col, s32 dx, s32 dy, u32* ot) {
    s32 dx2 = dx - 5;
    s32 dy2 = dy - 5;
    Point16 pts[18];
    s32 i;

    for (i = 0; i < 9; i++) {
        pts[i * 2].x = c->x + dx * gGlowOctVerts[i % 8].x / 256;
        pts[i * 2].y = c->y + dy * gGlowOctVerts[i % 8].y / 256;
        pts[i * 2 + 1].x = c->x + dx2 * gGlowOctVerts[i % 8].x / 256;
        pts[i * 2 + 1].y = c->y + dy2 * gGlowOctVerts[i % 8].y / 256;
    }
    Prim_AddG4Semi(&pts[0], col, ot);
    Prim_AddG4Semi(&pts[2], col, ot);
    Prim_AddG4Semi(&pts[4], col, ot);
    Prim_AddG4Semi(&pts[6], col, ot);
    Prim_AddG4Semi(&pts[8], col, ot);
    Prim_AddG4Semi(&pts[10], col, ot);
    Prim_AddG4Semi(&pts[12], col, ot);
    Prim_AddG4Semi(&pts[14], col, ot);
}

// Spot scale and list; no glare is visible yet
// Масштаб і список плям; відблиску ще не видно
void SunFlare_Init(void) {
    gSunFlare.spotScale = 0x50;
    gSunFlare.spots = gGlowSpots;
    gSunFlare.visible[1] = 0;
    gSunFlare.visible[0] = 0;
    gSunFlare.pos[0].y = 2;
    gSunFlare.pos[0].x = 2;
    gSunFlare.pos[1].y = 2;
    gSunFlare.pos[1].x = 2;
}

extern s16 gOctEdgeB[8]; // octagon edge ends (indices into sxy) for triangles from the center / кінці ребер восьмикутника (індекси в sxy) для трикутників від центру
extern s16 gOctEdgeA[8];

// Eight semi-transparent POLY_G3 triangles (code 0x32) from center xy to the edges of the octagon
// gGlowOctVerts (the GTE transforms the vertices); color col at the center, black at the edge
// Вісім напівпрозорих трикутників POLY_G3 (код 0x32) від центру xy до ребер восьмикутника
// gGlowOctVerts (вершини переводить GTE); колір col у центрі, чорний на краю
void Octagon_DrawG3(u32* xy, u32* col, u32* ot) {
    u32 sxy[14];
    u32* p;
    s32 i;

    gte_ldv0(&gGlowOctVerts[0]);
    gte_rtps();
    gte_stsxy(&sxy[4]);
    gte_ldv0(&gGlowOctVerts[1]);
    gte_rtps();
    gte_stsxy(&sxy[5]);
    gte_ldv0(&gGlowOctVerts[2]);
    gte_rtps();
    gte_stsxy(&sxy[6]);
    gte_ldv0(&gGlowOctVerts[3]);
    gte_rtps();
    gte_stsxy(&sxy[7]);
    gte_ldv0(&gGlowOctVerts[4]);
    gte_rtps();
    gte_stsxy(&sxy[8]);
    gte_ldv0(&gGlowOctVerts[5]);
    gte_rtps();
    gte_stsxy(&sxy[9]);
    gte_ldv0(&gGlowOctVerts[6]);
    gte_rtps();
    gte_stsxy(&sxy[10]);
    gte_ldv0(&gGlowOctVerts[7]);
    gte_rtps();
    gte_stsxy(&sxy[11]);
    for (i = 7; i != -1; i--) {
        if (gDisp->primNext + 0x1C >= gPrimEnd) {
            gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x1C);
        }
        p = (u32*)gDisp->primNext;
        gDisp->primNext += 0x1C;
        p[0] = *ot;
        *ot = (u32)p;
        p[1] = 0x32000000;
        p[3] = *col;
        p[5] = 0;
        ((u8*)p)[3] = 6;
        p[2] = sxy[gOctEdgeA[i]];
        p[4] = *xy;
        p[6] = sxy[gOctEdgeB[i]];
    }
}

extern SVec16 gGlowVerts[12]; // rhombus (0..3) and octagon (4..11, also gGlowOctVerts) / ромб (0..3) і восьмикутник (4..11, він же gGlowOctVerts)
extern s16 gGlowEdgeA[8]; // first rhombus vertex for the i-th quad / перша вершина ромба для i-го чотирикутника
extern s16 gGlowEdgeB[8]; // second rhombus vertex / друга вершина ромба
extern s16 gGlowOctIdx[8]; // octagon vertices (4..11) / вершини восьмикутника (4..11)

// Eight semi-transparent POLY_G4 quads (code 0x3A): center xy, two rhombus vertices and an octagon
// vertex from gGlowVerts (transformed by the GTE); color col at the center, black at the other vertices
// Вісім напівпрозорих чотирикутників POLY_G4 (код 0x3A): центр xy, дві вершини ромба й вершина
// восьмикутника з gGlowVerts (переводить GTE); колір col у центрі, чорний на інших вершинах
void Octagon_DrawG4(u32* xy, u32* col, u32* ot) {
    u32 sxy[14];
    u32* p;
    s32 i;

    gte_ldv0(&gGlowVerts[0]);
    gte_rtps();
    gte_stsxy(&sxy[0]);
    gte_ldv0(&gGlowVerts[1]);
    gte_rtps();
    gte_stsxy(&sxy[1]);
    gte_ldv0(&gGlowVerts[2]);
    gte_rtps();
    gte_stsxy(&sxy[2]);
    gte_ldv0(&gGlowVerts[3]);
    gte_rtps();
    gte_stsxy(&sxy[3]);
    gte_ldv0(&gGlowVerts[4]);
    gte_rtps();
    gte_stsxy(&sxy[4]);
    gte_ldv0(&gGlowVerts[5]);
    gte_rtps();
    gte_stsxy(&sxy[5]);
    gte_ldv0(&gGlowVerts[6]);
    gte_rtps();
    gte_stsxy(&sxy[6]);
    gte_ldv0(&gGlowVerts[7]);
    gte_rtps();
    gte_stsxy(&sxy[7]);
    gte_ldv0(&gGlowVerts[8]);
    gte_rtps();
    gte_stsxy(&sxy[8]);
    gte_ldv0(&gGlowVerts[9]);
    gte_rtps();
    gte_stsxy(&sxy[9]);
    gte_ldv0(&gGlowVerts[10]);
    gte_rtps();
    gte_stsxy(&sxy[10]);
    gte_ldv0(&gGlowVerts[11]);
    gte_rtps();
    gte_stsxy(&sxy[11]);
    for (i = 7; i != -1; i--) {
        if (gDisp->primNext + 0x24 >= gPrimEnd) {
            gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x24);
        }
        p = (u32*)gDisp->primNext;
        gDisp->primNext += 0x24;
        p[0] = *ot;
        *ot = (u32)p;
        p[1] = 0x3A000000;
        p[3] = *col;
        p[5] = 0;
        p[7] = 0;
        ((u8*)p)[3] = 8;
        p[2] = sxy[gGlowEdgeA[i]];
        p[4] = *xy;
        p[6] = sxy[gGlowOctIdx[i]];
        p[8] = sxy[gGlowEdgeB[i]];
    }
}

void RotMatrixZ(s32 ang, Mat* m);

// Sun glare at marker a on the screen of player k. Brightness n is the number of white (0x7FFF) pixels
// of the 5x5 square around the marker that SunFlare_ReadVram reads from VRAM into gSunFlare.vram[k], i.e.
// the visible part of the sun. Draws two glow octagons Octagon_DrawG4 (scale n, rotation by
// (x + y) * 8 and (x + y) * 6) and nine GlowSpot spots from gSunFlare.spots (the first — only with flag 2
// in gSceneLight.flags, then with color gSceneLight.col[2])
// Відблиск сонця в позначці a на екрані гравця k. Яскравість n — кількість білих (0x7FFF) пікселів
// квадрата 5x5 навколо позначки, який SunFlare_ReadVram зчитує з VRAM у gSunFlare.vram[k], тобто
// видима частина сонця. Малює два восьмикутники сяйва Octagon_DrawG4 (масштаб n, поворот на
// (x + y) * 8 і (x + y) * 6) і дев'ять плям GlowSpot із gSunFlare.spots (першу — лише з прапорцем 2
// у gSceneLight.flags, тоді з кольором gSceneLight.col[2])
void Sun_DrawFlare(Point16* a, u32* ot, s32 k) {
    Point16 xy;
    Mat s;
    Mat m;
    u8 col[4];
    s32 mx;
    s32 my;
    s32 start;
    s32 ax;
    s32 ay;
    s32 ang6;
    s32 i;
    s32 w;
    s32 h;
    s32 ang8;
    u8 n;
    u32* p;
    GlowSpot* e;

    n = 0;
    start = 1;
    ang6 = (a->x + a->y) * 6;
    ang8 = (a->x + a->y) * 8;
    ax = a->x;
    ay = a->y;
    if (gGameState->numPlayers >= 2) {
        mx = gCurLayout->viewport[k].x * 2 + gCurLayout->viewport[k].w - ax;
        my = gCurLayout->viewport[k].y * 2 + gCurLayout->viewport[k].h - ay;
    } else {
        mx = 0x180 - ax;
        my = 0xF0 - ay;
    }
    for (i = 0; i < 25; i++) {
        if ((gSunFlare.vram[k].px[i] & 0x7FFF) == 0x7FFF) {
            n++;
        }
    }
    if (n == 0) {
        return;
    }
    gte_SetTransVector(gSunFlare.dir[k]);
    ((s32*)&s)[0] = n << 7;
    ((s32*)&s)[2] = n << 6;
    ((s32*)&s)[4] = 0;
    ((s32*)&s)[1] = 0;
    ((s32*)&s)[3] = 0;
    Mat3_SetIdentity(&m);
    RotMatrixZ(ang8, &m);
    gte_MulMatrix0(&s, &m, &m);
    gte_SetRotMatrix(&m);
    Octagon_DrawG4((u32*)a, &gSceneLight.col[1], ot);
    ((s32*)&s)[0] = n << 6;
    Mat3_SetIdentity(&m);
    RotMatrixZ(ang6, &m);
    gte_MulMatrix0(&s, &m, &m);
    gte_SetRotMatrix(&m);
    Octagon_DrawG4((u32*)a, &gSceneLight.col[1], ot);
    if (gSceneLight.flags & 2) {
        *(u32*)gSunFlare.spots[0].col = gSceneLight.col[2];
        start = 0;
    }
    for (i = start; i < 9; i++) {
        e = &gSunFlare.spots[i];
        xy.x = ((0x10000 - e->t) * ax + e->t * mx) / 0x10000;
        xy.y = ((0x10000 - e->t) * ay + e->t * my) / 0x10000;
        w = gSunFlare.spotScale * e->size / 0x10000;
        h = w * 3413 >> 12;
        if (w >= 4) {
            col[0] = e->col[0] * n / 25;
            col[1] = e->col[1] * n / 25;
            col[2] = e->col[2] * n / 25;
            switch (e->kind) {
            case 0:
                Prim_AddFT4Centered(&xy, (u32*)col, w, h, 7, ot);
                break;
            case 1:
                Prim_AddFT4Centered(&xy, (u32*)col, w, h, 6, ot);
                break;
            case 2:
                Prim_AddHexagon(&xy, (u32*)col, w, h, ot);
                break;
            case 3:
                Prim_AddOctagon(&xy, (u32*)col, w, h, ot);
                break;
            case 4:
                Prim_AddOctRing(&xy, (u32*)col, w, h, ot);
                break;
            }
        }
    }
    if (gDisp->primNext + 0xC >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0xC);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext += 0xC;
    p[0] = *ot;
    *ot = (u32)p;
    SetDrawMode(p, 0, 0, 0x120, NULL);
}

// Marker of point v on the screen of player k: if the point is in view, remembers its screen coordinates and direction
// in gSunFlare, draws a 5x5 square (except at the right edge) and the glow around it
// Позначка точки v на екрані гравця k: якщо точка в полі зору, запам'ятовує її екранні координати й напрямок у
// gSunFlare, малює квадрат 5x5 (крім правого краю) і сяйво навколо
void Marker_Draw(SVec16* v, u32* ot, s32 k) {
    s32 r[4];
    s32 tr[4];
    Point16 xy;
    struct {
        Point16 v[4];
        u32 col;
    } q;
    Mat m;
    s32 cx;
    s32 cy;
    s32 h;
    u32* off;
    u32* on;

    memset(tr, 0, sizeof(tr));
    gSunFlare.visible[k] = 0;
    gte_SetTransVector(tr);
    gte_SetRotMatrix(&gCams[k]->view);
    gte_ldv0(v);
    gte_rtps();
    gte_stlvnl(r);
    if (r[0] > r[2] || -r[0] > r[2]) {
        return;
    }
    gte_stsxy(&xy);
    if (gGameState->numPlayers >= 2) {
        cx = gCurLayout->viewport[k].x + gCurLayout->viewport[k].w / 2;
        cy = gCurLayout->viewport[k].y + gCurLayout->viewport[k].h / 2;
    } else {
        cx = 0xC0;
        cy = 0x78;
    }
    r[1] = (xy.y - cy) * 4;
    r[0] = (xy.x - cx) * 4;
    h = gCams[k]->projH * 4;
    if (h > 0xB50) {
        h = 0xB50;
    }
    r[2] = h;
    gSunFlare.pos[k].x = xy.x;
    gSunFlare.pos[k].y = xy.y;
    gSunFlare.dir[k][0] = r[0];
    gSunFlare.dir[k][1] = r[1];
    gSunFlare.dir[k][2] = r[2];
    if (xy.x < 0x17D && !(gSceneLight.flags & 4)) {
        q.col = 0xFFFFFF;
        q.v[0].x = xy.x - 2;
        q.v[1].x = xy.x + 3;
        q.v[2].x = xy.x - 2;
        q.v[3].x = xy.x + 3;
        q.v[0].y = xy.y - 2;
        q.v[1].y = xy.y - 2;
        q.v[2].y = xy.y + 3;
        q.v[3].y = xy.y + 3;
        Prim_AddF4(q.v, &q.col, ot);
        gSunFlare.visible[k] = 1;
    }
    if (gDisp->primNext + 0xC >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0xC);
    }
    on = (u32*)gDisp->primNext;
    gDisp->primNext += 0xC;
    on[0] = *ot;
    *ot = (u32)on;
    SetDrawMode(on, 0, 1, 0x120, NULL);
    if (gSceneLight.flags & 1) {
        Prim_AddFT4Centered(&xy, gSceneLight.col, 0x10, 0xD, 7, ot);
    } else {
        // diag(1/4, 1/4, 0): written as 32-bit words, two s16 elements each
        // diag(1/4, 1/4, 0): записано 32-бітними словами, по два елементи s16 у кожному
        ((s32*)&m)[0] = 0x400;
        ((s32*)&m)[2] = 0x400;
        ((s32*)&m)[4] = 0;
        ((s32*)&m)[1] = 0;
        ((s32*)&m)[3] = 0;
        gte_SetTransVector(r);
        gte_SetRotMatrix(&m);
        Octagon_DrawG3((u32*)&xy, gSceneLight.col, ot);
    }
    if (gDisp->primNext + 0xC >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0xC);
    }
    off = (u32*)gDisp->primNext;
    gDisp->primNext += 0xC;
    off[0] = *ot;
    *ot = (u32)off;
    SetDrawMode(off, 0, 0, 0x120, NULL);
}

// Reads the 5×5 pixels around player i's sun marker; they show whether the sun is covered
// Читає 5×5 пікселів навколо позначки сонця гравця i; вони показують, чи сонце закрите
void SunFlare_ReadVram(s32 i, Point16* p) {
    Rect16 r;

    r.x = p->x + gSunFlare.pos[i].x - 2;
    r.y = p->y + gSunFlare.pos[i].y - 2;
    r.w = 5;
    r.h = 5;
    StoreImage(&r, &gSunFlare.vram[i]);
}
