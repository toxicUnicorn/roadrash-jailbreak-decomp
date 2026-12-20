#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

s32 gGeomOfsX; // current GTE projection center (Gte_SetCenter) / поточний центр проєкції GTE (Gte_SetCenter)
s32 gGeomOfsY;

s32 gOldestFrame; // oldest occupied frame buffer (freed first) / найстаріший зайнятий буфер кадру (звільниться першим)
s32 gOtNearDepth;
s32 gOtShift; // depth offset for the ordering table / зсув глибини для таблиці впорядкування
extern s32 gOtShifts[10];

// Selects the next frame buffer (waits until it is freed, but no longer than 60 frames), computes the size
// of the ordering table from the depth range [near, far] and clears it
// Вибирає наступний буфер кадру (чекає, поки його звільнять, але не довше за 60 кадрів), рахує розмір
// таблиці впорядкування з діапазону глибин [near, far] і очищує її
void PrimBuf_NextFrame(s32 near, s32 far) {
    s32 i = gPrimFrame + 1;

    if (i >= gDisp->numOts) {
        i = 0;
    }
    while (gSunPixels[i].unk0 != 0) {
        if ((u32)(gVSyncCount - gFrameShownAt[i]) > 60) {
            gSunPixels[i].unk0 = 0;
        }
    }
    if (far < 0) {
        gOtNearDepth = 0;
        far = 0x780;
        gOtShift = gOtShifts[0];
    } else if (near < 0) {
        gOtNearDepth = 0;
        far += 0x780;
        gOtShift = gOtShifts[0];
    } else {
        s32 k;

        far = far - near + 0x780;
        k = near >> 11;
        gOtNearDepth = near - 0x3C0;
        if (k >= 10) {
            k = 9;
        }
        gOtShift = gOtShifts[k];
    }
    gOtSize = (far + (1 << gOtShift)) >> gOtShift;
    if (gOtNearDepth < 0x1000) {
        gOtSize += 0x300;
    }
    gPrimFrame = i;
    gOldestFrame = i + 1;
    gPrimFrameStart[i] = gDisp->primNext - 0x3C;
    if (gOldestFrame >= gDisp->numOts) {
        gOldestFrame = 0;
    }
    while (gSunPixels[gOldestFrame].unk0 == 0 && gOldestFrame != gPrimFrame) {
        if (++gOldestFrame >= gDisp->numOts) {
            gOldestFrame = 0;
        }
    }
    gSunPixels[gPrimFrame].unk0 = 1;
    gFrameShownAt[gPrimFrame] = gVSyncCount;
    gDisp->ot = gDisp->ots[gPrimFrame];
    if (gOtSize >= 0x514) {
        gOtSize = 0x513;
    }
    ClearOTagR(gDisp->ot, gOtSize);
}

s32 gOtSize; // ordering table size / розмір таблиці впорядкування
s32 gPrimFrame;
u8* P32 gPrimEnd;
u8* P32 gPrimLast;

// Primitive buffer overflow (size bytes did not fit after p): draws and clears the ordering table
// Переповнення буфера примітивів (size байт не вмістилися після p): малює й очищує таблицю впорядкування
void PrimBuf_Flush(void* p, s32 size) {
    u32 v;

    printf("ERROR: Patch polygons exceeded maximum %d: attempting to flush\n", size);
    DrawOTag(gDisp->ot + gOtSize - 1);
    DrawSync(0);
    printf("ERROR: recovery full prim list flushed\n");
    ClearOTagR(gDisp->ot, gOtSize);
    DrawSync(0);
    v = PHYS_ADDR(gDisp->primBase);
    gPrimEnd = gPrimLast;
    gPrimFrameStart[gPrimFrame] = (u8*)v;
}

// Frees frame buffers shown more than 60 VSyncs ago and moves on to the next occupied one after cur (gOldestFrame); see
// the second loop of PrimBuf_NextFrame
// Звільняє буфери кадрів, показані понад 60 VSync тому, і переходить до наступного зайнятого після cur (gOldestFrame);
// див. другий цикл PrimBuf_NextFrame
static inline void Frame_Next(void) {
    s32 k = gOldestFrame;

    if ((u32)(gVSyncCount - gFrameShownAt[k]) > 60) {
        gSunPixels[k].unk0 = 0;
    }
    gOldestFrame = gPrimFrame + 1;
    if (gOldestFrame >= gDisp->numOts) {
        gOldestFrame = 0;
    }
    while (gSunPixels[gOldestFrame].unk0 == 0 && gOldestFrame != gPrimFrame) {
        if (++gOldestFrame >= gDisp->numOts) {
            gOldestFrame = 0;
        }
    }
}

// The primitive buffer overflowed: looks for room for size bytes after p (or from the start of the ring), waiting until
// old frames are freed; if there is no room, resets everything (PrimBuf_Flush). Returns the new p
// Буфер примітивів переповнився: шукає місце для size байт після p (або з початку кільця), чекаючи, поки звільняться
// старі кадри; якщо місця немає, скидає все (PrimBuf_Flush). Повертає новий p
void* PrimBuf_Alloc(void* p, s32 size) {
    s32 done = 0;

    if (gPrimEnd == gPrimLast) {
    wrap:
        p = (void*)PHYS_ADDR(gDisp->primBase);
        if ((u8*)p + size < gPrimFrameStart[gOldestFrame]) {
            gPrimEnd = gPrimFrameStart[gOldestFrame];
            return p;
        }
        while (gOldestFrame != gPrimFrame) {
            Frame_Next();
            if ((u8*)p + size < gPrimFrameStart[gOldestFrame]) {
                gPrimEnd = gPrimFrameStart[gOldestFrame];
                done = 1;
                break;
            }
        }
        if (!done) {
            PrimBuf_Flush(p, size);
        }
    } else {
        while (gOldestFrame != gPrimFrame) {
            Frame_Next();
            if (gPrimEnd != gPrimFrameStart[gOldestFrame]) {
                if ((u8*)p < gPrimFrameStart[gOldestFrame]) {
                    gPrimEnd = gPrimFrameStart[gOldestFrame];
                } else {
                    gPrimEnd = gPrimLast;
                    if (!((u8*)p + size < gPrimLast)) {
                        goto wrap;
                    }
                    done = 1;
                    break;
                }
            }
            if ((u8*)p + size < gPrimEnd) {
                done = 1;
                break;
            }
        }
        if (done) {
            return p;
        }
        if (gPrimEnd != gPrimFrameStart[gOldestFrame]) {
            if ((u8*)p < gPrimFrameStart[gOldestFrame]) {
                gPrimEnd = gPrimFrameStart[gOldestFrame];
            } else {
                gPrimEnd = gPrimLast;
                if (!((u8*)p + size < gPrimLast)) {
                    goto wrap;
                }
                done = 1;
            }
        }
        if ((u8*)p + size < gPrimEnd) {
            done = 1;
        }
        if (!done) {
            PrimBuf_Flush(p, size);
        }
    }
    return p;
}

// Sets the GTE projection distance H (SetGeomScreen) and caches it in gGeomScreen; a negative value is ignored
// Задає відстань проєкції H для GTE (SetGeomScreen) і кешує її в gGeomScreen; від'ємне значення ігнорує
void Gte_SetScreenDist(s32 x) {
    if (x >= 0 && x != gGeomScreen) {
        SetGeomScreen(x);
        gGeomScreen = x;
    }
}

// Sets the GTE projection center to half the width and height of a w×h screen (SetGeomOffset) and remembers it in
// gGeomOfsX/Y
// Ставить центр проєкції GTE на половину ширини й висоти екрана w×h (SetGeomOffset) і запам'ятовує його в gGeomOfsX/Y
void Gte_SetCenter(s32 w, s32 h) {
    w >>= 1;
    h >>= 1;
    SetGeomOffset(w, h);
    gGeomOfsX = w;
    gGeomOfsY = h;
}

#include "inline_c.h"

// 1 if a is negative
// 1, якщо a від'ємне
#define SIGN_BIT(a) ((u32)(a) >> 31)

// Projects n vertices v (s16 x, y, z, pad) by matrix m: screen x, y — into xy, the vector in camera space (MAC1–3) —
// into out (4 words per vertex), clip bits — into clip: 0x20 — z < 0x400, 0x10 — z < 0x28, 8 — y > 0xF0, 4 — y < 0,
// 2 — x > 0x180, 1 — x < 0. Tables out, xy and clip are allocated by VertTbl_Alloc (16, 4 and 1 byte per vertex).
// The loop is a pipeline: while the GTE projects a vertex, the CPU computes the clip bits of the previous one, so in
// the first pass z, x and xy[0] are garbage, which the second pass overwrites. The tail does not reread x: bits 1 and 2
// of the last vertex come from the x of the second-to-last one (an error of the original)
// Проєктує n вершин v (s16 x, y, z, pad) матрицею m: екранні x, y — у xy, вектор у просторі камери (MAC1–3) — в out (по
// 4 слова на вершину), біти відсікання — у clip: 0x20 — z < 0x400, 0x10 — z < 0x28, 8 — y > 0xF0, 4 — y < 0, 2 — x >
// 0x180, 1 — x < 0. Таблиці out, xy і clip виділяє VertTbl_Alloc (16, 4 і 1 байт на вершину).
// Цикл — конвеєр: поки GTE проєктує вершину, процесор рахує біти відсікання попередньої, тому в першому проході z, x і
// xy[0] — сміття, яке перезаписує другий прохід. Хвіст не перечитує x: біти 1 і 2 останньої вершини беруться від x
// передостанньої (помилка оригіналу)
void Verts_Project(Mat* m, s32 n, s16* v, s32* out, s16* xy, u8* clip) {
    s16* p = v;
    s16* end;
    s32* o = out;
    u8* k;
    s32 z;
    s32 x;
    s32 c;

    gte_SetTransMatrix(m);
    gte_SetRotMatrix(m);
    end = p + n * 4;
    k = clip;
    while (p < end) {
        gte_ldv0(p);
        gte_stsxy(xy);
        x = xy[0];
        gte_rtps_bare();
        c = (SIGN_BIT(z - 0x400) << 5) | (SIGN_BIT(z - 0x28) << 4) | (SIGN_BIT(0xF0 - xy[1]) << 3)
            | (SIGN_BIT(xy[1]) << 2) | ((SIGN_BIT(0x180 - x) << 1) | SIGN_BIT(x));
        *k = c;
        if (p != v) {
            xy += 2;
            k++;
        }
        gte_stlvnl0(&o[0]);
        gte_stlvnl1(&o[1]);
        gte_stlvnl2(&o[2]);
        z = o[2];
        p += 4;
        o += 4;
    }
    gte_stsxy(xy);
    c = (SIGN_BIT(z - 0x400) << 5) | (SIGN_BIT(z - 0x28) << 4) | (SIGN_BIT(0xF0 - xy[1]) << 3) | (SIGN_BIT(xy[1]) << 2)
        | ((SIGN_BIT(0x180 - x) << 1) | SIGN_BIT(x));
    *k = c;
}

// Finds id in group g of 24 entries; returns the index or -1
// Шукає id у групі g із 24 записів; повертає індекс або -1
s32 TexCache_Find(s32 id, s32 g) {
    s32 i;
    s32 end = g * 24 + 24;

    for (i = g * 24; i < end; i++) {
        if (id == gTexCache[i].id) {
            return i;
        }
    }
    return -1;
}

s32 LoadImage(Rect16* r, u32* p);

// Uploads the image from buf (and buf2 for table 0) into the VRAM area of slot k of texture cache group g and records
// that the slot now holds key; the inverse of TexCache_Save
// Завантажує зображення з buf (і buf2 для таблиці 0) у VRAM-область слота k групи g кешу текстур і записує, що слот
// тепер містить key; дія, обернена до TexCache_Save
void TexCache_Restore(s32 k, u32 key, u32* buf, u32* buf2, s32 g) {
    s32 x;
    Rect16 r;
    u32 n = gGameState->numPlayers;
    u32 kind = key >> 15;
    s32 i;
    TexCacheEnt* e;
    TexCacheEnt* t;
    s32 hi;
    u8* p;

    i = TexCache_Find(key, g);
    if (i == -1) {
        i = TexCache_Find(-1, g);
    }
    t = gTexCache;
    e = &t[i];
    e->id = key;
    switch (kind) {
        case 0:
            x = gVramLayout[n - 1].slot[g].page & 0xF;
            r.x = ((k & 0xF) + x) << 6;
            r.y = 0;
            r.w = 0x40;
            r.h = 0x80;
            LoadImage(&r, buf);
            r.y += 0x80;
            LoadImage(&r, buf2);
            e->vramSlot = k;
            break;
        case 1:
            hi = (k & 1) << 7;
            r.x = ((gVramLayout[n - 1].slot[g + 2].page & 0xF) << 6) + ((k << 5) & 0x3C0);
            r.y = (((gVramLayout[n - 1].slot[g + 2].page & 0x10) << 4) + gVramLayout[n - 1].slot[g + 2].y) + hi;
            r.w = 0x40;
            r.h = 0x80;
            LoadImage(&r, buf);
            p = (u8*)gVram1Slots; // upper bytes of val of entry [g][k]: 0 and the v offset / старші байти val запису [g][k]: 0 і зсув по v
            p[g * 32 + k * 8 + 6] = 0;
            p[g * 32 + k * 8 + 7] = hi;
            e->vramSlot = k;
            break;
    }
}

// Saves the VRAM area of slot k of group g (of the texture cache) into buf (and buf2 for table 0)
// Зберігає область VRAM слота k групи g (кешу текстур) у buf (і buf2 для таблиці 0)
void TexCache_Save(s32 k, u32 key, SunPixels* buf, SunPixels* buf2, s32 g) {
    s32 x;
    Rect16 r;
    u32 n = gGameState->numPlayers;

    switch (key >> 15) {
        case 0:
            x = gVramLayout[n - 1].slot[g].page & 0xF;
            r.x = ((k & 0xF) + x) << 6;
            r.y = 0;
            r.w = 0x40;
            r.h = 0x80;
            StoreImage(&r, buf);
            r.y += 0x80;
            StoreImage(&r, buf2);
            break;
        case 1:
            r.x = ((gVramLayout[n - 1].slot[g + 2].page & 0xF) << 6) + ((k << 5) & 0x3C0);
            r.y = (((gVramLayout[n - 1].slot[g + 2].page & 0x10) << 4) + gVramLayout[n - 1].slot[g + 2].y) + ((k & 1) << 7);
            r.w = 0x40;
            r.h = 0x80;
            StoreImage(&r, buf);
            break;
    }
}

// Frees slot k of group g of the texture cache (by key >> 15: table gVram0Slots or gVram1Slots): marks it
// free (-1) and moves the slot area in VRAM to x = (first group's column) * 64 + 256, y = 0
// Звільняє слот k групи g кешу текстур (за key >> 15: таблиця gVram0Slots або gVram1Slots): позначає його
// вільним (-1) і переносить область слота у VRAM на x = (стовпчик першої групи) * 64 + 256, y = 0
void TexCache_FreeSlot(s32 k, u32 key, s32 g) {
    Rect16 r;
    u32 kind = key >> 15;
    u32 n = gGameState->numPlayers;
    s32 dst = ((gVramLayout[n - 1].slot[0].page & 0xF) << 6) + 0x100;
    s32 x;

    switch (kind) {
        case 0:
            gVram0Slots[g][k].key = -1;
            x = gVramLayout[n - 1].slot[g].page & 0xF;
            r.x = ((k & 0xF) + x) << 6;
            r.y = 0;
            r.w = 0x40;
            r.h = 0x100;
            MoveImage(&r, dst, 0);
            break;
        case 1:
            gVram1Slots[g][k].key = -1;
            r.x = ((gVramLayout[n - 1].slot[g + 2].page & 0xF) << 6) + ((k << 5) & 0x3C0);
            r.y = (((gVramLayout[n - 1].slot[g + 2].page & 0x10) << 4) + gVramLayout[n - 1].slot[g + 2].y) + ((k & 1) << 7);
            r.w = 0x40;
            r.h = 0x80;
            MoveImage(&r, dst, 0);
            break;
    }
}

extern TexGrid gTexLayouts[][22];

// Finds in thr (descending) the threshold for t->key, takes slot *tbl[i] (0 if there is no exact match) and writes into
// t the slot's palette and the coordinates of cell t->cell in the grid of group g
// Знаходить у thr (за спаданням) межу для t->key, бере слот *tbl[i] (0, якщо точного збігу немає) і записує в t палітру
// слота й координати клітинки t->cell у сітці групи g
void PtxTex_SetFromThreshold(PtxTex* t, s32* thr, TexCacheEnt* P32* tbl, s32 g) {
    u32 n = gGameState->numPlayers;
    s32 i = 0;
    s32 k;
    s32 y;
    s32 page;

    while (t->key < thr[i]) {
        i++;
    }
    if (t->key != thr[i]) {
        i = 0;
    }
    k = tbl[i]->vramSlot;
    t->clut = gVram0Slots[g][k].val;
    page = gVramLayout[n - 1].slot[g].page & 0xF;
    i = (((k & 0xF) + page) << 6)
        + (gTexLayouts[n - 1][g].x + t->cell % gTexLayouts[n - 1][g].cols * gTexLayouts[n - 1][g].w);
    y = (gTexLayouts[n - 1][g].y + t->cell / gTexLayouts[n - 1][g].cols) << 6;
    t->uv = y | ((i >> 4) & 0x3F);
}

typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ u16 unk4;
    /* 0x6 */ u8 pad6;
    /* 0x7 */ u8 unk7;
} KeyValB;

// Chooses a level by thresholds lv (descending) and, by table tbl, sets the sprite's palette, v offset and uv (palette
// position in VRAM: page of slot g + 2, cell of slot k); the entry of gVram1Slots is addressed in bytes, as in
// TexCache_Restore
// Обирає рівень за порогами lv (за спаданням) і за таблицею tbl ставить спрайту палітру, зсув v та uv (місце палітри у
// VRAM: сторінка слота g + 2, клітинка слота k); запис gVram1Slots адресовано в байтах, як у TexCache_Restore
void PtxTex_SetFromLevel(PtxTex* p, s32* lv, TexCacheEnt* P32* tbl, s32 g) {
    s32 i;
    s32 k;
    s32 c;

    i = 0;
    while (p->key < lv[i]) {
        i++;
    }
    if (p->key != lv[i]) {
        i = 0;
    }
    k = tbl[i]->vramSlot;
    p->dv = ((KeyValB*)((u8*)gVram1Slots + (g * 32 + k * 8)))->unk7;
    p->clut = ((KeyValB*)((u8*)gVram1Slots + (g * 32 + k * 8)))->unk4;
    c = (k >> 1) + gVramLayout[gGameState->numPlayers - 1].slot[g + 2].page;
    i = (c & 0xF) << 2;
    p->uv = ((((c & 0x10) << 4) + (((k & 1) << 7) + (p->cell + 0x60))) << 6) | (i | 3);
}
