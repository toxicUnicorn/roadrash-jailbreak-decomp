// func_8005F030 (G): draft, 452/513 instructions differ (mostly a register and address shift; opdiff does not fit here
// — two identical copies of the digit block throw off the alignment). The digit block is in the original twice
// (Hud_DrawCount), but GCC in ours merges the two copies by their tails (cross-jump), the original does not.
// Prim_SetDigitUVT/Ot_AddChainAtT are copies of inline functions that are defined further down in ovl_g.c (move them up
// before inserting).
// func_8005F030 (G): чернетка, 452/513 інструкцій із розбіжностями (переважно зсув регістрів і адрес; opdiff тут не
// годиться — дві однакові копії блоку цифр збивають вирівнювання). Блок цифр в оригіналі двічі (Hud_DrawCount), але GCC
// у нас зливає дві копії хвостами (cross-jump), в оригіналі — ні. Prim_SetDigitUVT/Ot_AddChainAtT — копії
// inline-функцій, які в ovl_g.c визначено нижче (перед вставкою перенести вище).
static inline void Prim_SetDigitUVT(u8* q, u8* e) {
    s32 u;
    s32 v;

    if (*(s8*)(q + 0x20) == 0) {
        *(u32*)(q + 0xC) = *(u32*)(e + 4);
        u = e[2];
        v = e[3];
        *(u32*)(q + 8) = *(u32*)(q + 0x18);
        if (*(s8*)(q + 0x20) == 0) {
            *(u32*)(q + 0x10) = (v << 16) | u;
        } else {
            *(u32*)(q + 0xC) = (v << 16) | u;
        }
        *(u32*)(q + 0x1C) = (v << 16) | u;
    }
}

static inline void Ot_AddChainAtT(u32* ot, u8* last, u8* p, s32 i) {
    *(u32*)last = (gPrimLenTbl[*(s8*)(last + 0x20)] << 24) | *ot;
    *ot = (u32)(p + i * 0x24) & 0xFFFFFF;
}

extern u8 gPlaceDigitUv[];
extern s32 gHudSplitMode;

// Player entry in gItemCounters (0x24 bytes)
// Запис гравця в gItemCounters (0x24 байти)
typedef struct {
    /* 0x00 */ u8 unk0;
    /* 0x01 */ u8 unk1; // count (counter on the HUD) / кількість (лічильник на HUD)
    /* 0x02 */ u8 pad2[0x24 - 2];
} Unk81F0;

extern Unk81F0 gItemCounters[];

// Number n (up to 29) as digits: tens (if any) in primitive p+0xD8, units in p+0xFC; together with frame p+0xB4 into ot
// Число n (до 29) цифрами: десятки (якщо є) у примітиві p+0xD8, одиниці в p+0xFC; разом із рамкою p+0xB4 до ot
static inline void Hud_DrawCount(u32* ot, u8* p, s32 n) {
    s32 tens;
    s32 ones;

    Ot_AddChainAtT(ot, p + 0xB4, p, 5);
    if (n >= 20) {
        tens = 2;
        ones = n - 20;
    } else {
        tens = 0;
        ones = n;
        if (n >= 10) {
            ones = n - 10;
            tens = 1;
        }
    }
    if (tens != 0) {
        Prim_SetDigitUVT(p + 0xD8, gPlaceDigitUv + tens * 16);
    }
    Prim_SetDigitUVT(p + 0xFC, gPlaceDigitUv + ones * 16);
    Ot_AddChainAtT(ot, p + 0xFC, p, n < 10 ? 7 : 6);
}

// A grey LINE_F2 line from a to b (packed xy) into ot
// Лінія LINE_F2 сірого кольору від a до b (упаковані xy) у ot
static inline void Prim_LineGrey(u32* ot, u32 a, u32 b) {
    u32* q;

    if (gDisp->primNext + 0x10 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x10);
    }
    q = (u32*)gDisp->primNext;
    gDisp->primNext = (u8*)(q + 4);
    q[1] = 0x40808080;
    q[2] = a;
    q[3] = b;
    q[0] = *ot | 0x3000000;
    *ot = (u32)q & 0xFFFFFF;
}

void func_8005F030(u32* ot, u8* p, u8* st, u8* r, s32 i, s32 skip) {
    Unk81F0* e;
    s32 n;
    u32 w;
    s32 half;
    u32 x;
    u32 x0;
    u32 x1;
    u16 y;
    s32 k;
    u32* q;
    s32 a;
    s32 y1;
    s32 y2;
    u8* b;
    u16 bx;

    e = NULL;
    if (*(s32*)(r + 0x358) != 0 && *(s32*)(r + 0x440) != 0) {
        e = &gItemCounters[*(u16*)(r + 0xAC) + 2];
    }
    n = gItemCounters[i].unk1;
    if (e != NULL) {
        n += e->unk1;
    }
    if ((gGameState->raceMode & 0x10) && gHudSplitMode == 2) {
        Hud_DrawCount(ot, p, n);
    } else {
        if (skip != 0 || *(s32*)(st + 0x8C) > 0 || n == 0) {
            return;
        }
        if (n < 6) {
            w = *(u16*)(p + 0x88);
            half = (n >> 1) * w;
            x = *(u16*)(p + 0xCC) - half;
            x0 = *(u16*)(p + 0x84) - half;
            x1 = x0 + w * n - 1;
            y = *(u16*)(p + 0xCE);
            for (k = 0; k < n; k++) {
                if (gDisp->primNext + 0x14 >= gPrimEnd) {
                    gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x14);
                }
                q = (u32*)gDisp->primNext;
                gDisp->primNext = (u8*)(q + 5);
                q[1] = (*(s16*)(p + 0xD6) << 25) | (*(s16*)(p + 0xD6) != 0 ? 0x64000000 : 0x65000000);
                q[2] = x | (y << 16);
                x += w;
                q[0] = *ot | 0x4000000;
                q[4] = *(s16*)(p + 0xC4) | (*(s16*)(p + 0xC6) << 16);
                q[3] = *(u32*)(p + 0xC0);
                *ot = (u32)q & 0xFFFFFF;
            }
            a = *(u16*)(p + 0x15C) + *(u16*)(p + 0x160);
            y1 = *(u16*)(p + 0x15E) + 1;
            y2 = *(u16*)(p + 0x15E) + 4;
            Prim_LineGrey(ot, (a - 3) | (y1 << 16), x0 | (y1 << 16));
            Prim_LineGrey(ot, x0 | (y2 << 16), (a - 1) | (y2 << 16));
            b = p + 0x120;
            if (gGameState->raceMode == 0x21) {
                b = p + 0x708;
            }
            bx = *(u16*)(b + 0x18);
            Prim_LineGrey(ot, (bx + 2) | (y1 << 16), x1 | (y1 << 16));
            Prim_LineGrey(ot, x1 | (y2 << 16), bx | (y2 << 16));
        } else {
            Hud_DrawCount(ot, p, n);
        }
    }
}
