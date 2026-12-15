#include "common.h"
#include "game.h"
#include "cddir.h"


// Semi-transparent border of color (r, g, b), 4 thick in x and 3 in y, around the rectangle
// (x0, y0)–(x1, y1): four POLY_F4 into table ot
// Напівпрозора рамка кольору (r, g, b) товщиною 4 по x і 3 по y навколо прямокутника
// (x0, y0)–(x1, y1): чотири POLY_F4 у таблицю ot
void Frame_Draw(u8 r, u8 g, u8 b, void* ot, s32 x0, s32 y0, s32 x1, s32 y1) {
    PolyF4* p;

    if (gDisp->primNext + 0x60 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x60);
    }
    p = (PolyF4*)gDisp->primNext;
    gDisp->primNext = (u8*)(p + 4);
#ifdef PC_PORT
    Port_HudPrims(p, p + 4, x0, x1); // a HUD panel in a wide frame / панель HUD у широкому кадрі
#endif

    p->tag.len = 5;
    p->code = 0x28;
    setXY4(p, x0 - 4, y0 - 3, x1 + 4, y0 - 3, x0 - 4, y0, x1 + 4, y0);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    SetSemiTrans(p, 1);
    AddPrim(ot, p);
    p++;

    p->tag.len = 5;
    p->code = 0x28;
    setXY4(p, x0 - 4, y1 + 3, x1 + 4, y1 + 3, x0 - 4, y1, x1 + 4, y1);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    SetSemiTrans(p, 1);
    AddPrim(ot, p);
    p++;

    p->tag.len = 5;
    p->code = 0x28;
    setXY4(p, x0 - 4, y0, x0, y0, x0 - 4, y1, x0, y1);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    SetSemiTrans(p, 1);
    AddPrim(ot, p);
    p++;

    p->tag.len = 5;
    p->code = 0x28;
    setXY4(p, x1, y0, x1 + 4, y0, x1, y1, x1 + 4, y1);
    p->r0 = r;
    p->g0 = g;
    p->b0 = b;
    SetSemiTrans(p, 1);
    AddPrim(ot, p);
}
