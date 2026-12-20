// Hud_DrawArrestQuota (ovl_g, arrest quota of player player: in the mode with bit 0x10 in gGameState->raceMode and
// gHudSplitMode == 2 — two digits (Prim_SetDigitUV) in primitives 2 and 7; otherwise arrestQuota frames (sprite 0x64/0x65
// for arrests made, arrestQuota − gArrestsLeft, and polyline 0x4C) and two bars): first draft, 365/396. Found: the
// original writes the frame branch via pointers to primitives 2 and 3 (h + 0x48, h + 0x6C), then h stays in t3.
// Remaining: in the digit branch a copy of k (`move t0,a0`), a larger stack frame.
// Hud_DrawArrestQuota (ovl_g, норма арештів гравця player: у режимі з бітом 0x10 у gGameState->raceMode і gHudSplitMode ==
// 2 — дві цифри (Prim_SetDigitUV) у примітивах 2 і 7; інакше arrestQuota рамок (спрайт 0x64/0x65 для зроблених арештів,
// arrestQuota − gArrestsLeft, і ламана 0x4C) і дві смуги): перша чернетка, 365/396. Знайдено: гілку з рамками оригінал
// пише через вказівники на примітиви 2 і 3 (h + 0x48, h + 0x6C), тоді h лишається в t3. Лишилось: у гілці цифр копія k
// (`move t0,a0`), більший кадр стеку.
extern s32 gHudSplitMode;

void Hud_DrawArrestQuota(u32* ot, u8* h, s32 player, s32 flag) {
    u32* p;
    Prim24* q;
    u8* a;
    u8* sp;
    s32 w;
    s32 x0;
    s32 x1;
    s32 sx;
    s32 x;
    s32 y;
    s32 sy;
    s32 yb;
    s32 i;
    s32 k;
    s32 b;
    s32 e;

    if ((gGameState->raceMode & 0x10) && gHudSplitMode == 2) {
        q = &((Prim24*)h)[2];
        q->tag = (gPrimLenTbl[q->z] << 24) | *ot;
        *ot = (u32)q & 0xFFFFFF;
        k = gGameState->arrestQuota - gArrestsLeft;
        if (k >= 10) {
            k -= 10;
            b = 1;
        } else {
            b = 0;
        }
        if (b) {
            Prim_SetDigitUV(h + 0xD8, gPlaceDigitUv + b * 16);
        }
        Prim_SetDigitUV(h + 0xFC, gPlaceDigitUv + k * 16);
        p = (u32*)&((Prim24*)h)[gGameState->arrestQuota - gArrestsLeft < 10 ? 7 : 6];
        ((Prim24*)h)[7].tag = (gPrimLenTbl[((Prim24*)h)[7].z] << 24) | *ot;
    } else {
        if (flag != 0) {
            return;
        }
        a = (u8*)&((Prim24*)h)[3];
        sp = (u8*)&((Prim24*)h)[2];
        w = *(u16*)(a + 0x1C);
        x0 = *(u16*)(a + 0x18) - (gGameState->arrestQuota >> 1) * w;
        sx = *(u16*)(sp + 0x18) - (gGameState->arrestQuota >> 1) * w;
        x1 = x0 + w * gGameState->arrestQuota - 1;
        y = *(u16*)(a + 0x1A);
        sy = *(u16*)(sp + 0x1A);
        x = x0;
        for (i = 0; i < gGameState->arrestQuota; i++) {
            if (i < gGameState->arrestQuota - gArrestsLeft) {
                if (gDisp->primNext + 0x14 >= gPrimEnd) {
                    gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x14);
                }
                p = (u32*)gDisp->primNext;
                gDisp->primNext = (u8*)(p + 5);
                p[1] = (*(s16*)(sp + 0x22) << 25) | (*(s16*)(sp + 0x22) == 0 ? 0x65000000 : 0x64000000);
                p[2] = sx | (sy << 16);
                p[0] = *ot | 0x4000000;
                p[4] = *(s16*)(sp + 0x10) | (*(s16*)(sp + 0x12) << 16);
                p[3] = *(u32*)(sp + 0xC);
                *ot = (u32)p & 0xFFFFFF;
            }
            if (gDisp->primNext + 0x20 >= gPrimEnd) {
                gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x20);
            }
            yb = (y + *(u16*)(a + 0x1E) - 1) << 16;
            p = (u32*)gDisp->primNext;
            gDisp->primNext = (u8*)(p + 8);
            p[1] = 0x4C808080;
            p[4] = (x + w - 1) | yb;
            p[2] = x | (y << 16);
            p[3] = (x + w - 1) | (y << 16);
            p[5] = x | yb;
            p[6] = x | (y << 16);
            p[7] = 0x55555555;
            p[0] = *ot | 0x7000000;
            *ot = (u32)p & 0xFFFFFF;
            sx += w;
            x += w;
        }
        e = *(u16*)(h + 0x744) + *(u16*)(h + 0x748);
        y = *(u16*)(h + 0x746);
        if (gDisp->primNext + 0x1C >= gPrimEnd) {
            gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x1C);
        }
        p = (u32*)gDisp->primNext;
        gDisp->primNext = (u8*)(p + 7);
        p[1] = 0x4C808080;
        p[2] = (e - 3) | ((y + 1) << 16);
        p[3] = x0 | ((y + 1) << 16);
        p[4] = x0 | ((y + 4) << 16);
        p[5] = (e - 1) | ((y + 4) << 16);
        p[6] = 0x55555555;
        p[0] = *ot | 0x6000000;
        *ot = (u32)p & 0xFFFFFF;
        e = *(u16*)(h + 0x720);
        if (gDisp->primNext + 0x1C >= gPrimEnd) {
            gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x1C);
        }
        p = (u32*)gDisp->primNext;
        gDisp->primNext = (u8*)(p + 7);
        p[1] = 0x4C808080;
        p[2] = (e + 2) | ((y + 1) << 16);
        p[3] = x1 | ((y + 1) << 16);
        p[4] = x1 | ((y + 4) << 16);
        p[5] = e | ((y + 4) << 16);
        p[6] = 0x55555555;
        p[0] = *ot | 0x6000000;
    }
    *ot = (u32)p & 0xFFFFFF;
}
