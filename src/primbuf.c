#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

s32 gGeomOfsX; // current GTE projection center (Gte_SetCenter) / поточний центр проєкції GTE (Gte_SetCenter)
s32 gGeomOfsY;

s32 D_8005AE04; // oldest occupied frame buffer (freed first) / найстаріший зайнятий буфер кадру (звільниться першим)
s32 D_8005B4D4;
s32 D_8005B4D8; // depth offset for the ordering table / зсув глибини для таблиці впорядкування
extern s32 D_80053224[10];

// Selects the next frame buffer (waits until it is freed, but no longer than 60 frames), computes the size
// of the ordering table from the depth range [near, far] and clears it
// Вибирає наступний буфер кадру (чекає, поки його звільнять, але не довше за 60 кадрів), рахує розмір
// таблиці впорядкування з діапазону глибин [near, far] і очищує її
void PrimBuf_NextFrame(s32 near, s32 far) {
    s32 i = D_8005AE00 + 1;

    if (i >= gDisp->unkF4) {
        i = 0;
    }
    while (D_800D75D0[i].unk0 != 0) {
        if ((u32)(D_8005B46C - D_800D75C0[i]) > 60) {
            D_800D75D0[i].unk0 = 0;
        }
    }
    if (far < 0) {
        D_8005B4D4 = 0;
        far = 0x780;
        D_8005B4D8 = D_80053224[0];
    } else if (near < 0) {
        D_8005B4D4 = 0;
        far += 0x780;
        D_8005B4D8 = D_80053224[0];
    } else {
        s32 k;

        far = far - near + 0x780;
        k = near >> 11;
        D_8005B4D4 = near - 0x3C0;
        if (k >= 10) {
            k = 9;
        }
        D_8005B4D8 = D_80053224[k];
    }
    D_8005ADFC = (far + (1 << D_8005B4D8)) >> D_8005B4D8;
    if (D_8005B4D4 < 0x1000) {
        D_8005ADFC += 0x300;
    }
    D_8005AE00 = i;
    D_8005AE04 = i + 1;
    gPrimFrameStart[i] = gDisp->primNext - 0x3C;
    if (D_8005AE04 >= gDisp->unkF4) {
        D_8005AE04 = 0;
    }
    while (D_800D75D0[D_8005AE04].unk0 == 0 && D_8005AE04 != D_8005AE00) {
        if (++D_8005AE04 >= gDisp->unkF4) {
            D_8005AE04 = 0;
        }
    }
    D_800D75D0[D_8005AE00].unk0 = 1;
    D_800D75C0[D_8005AE00] = D_8005B46C;
    gDisp->ot = gDisp->unkF8[D_8005AE00];
    if (D_8005ADFC >= 0x514) {
        D_8005ADFC = 0x513;
    }
    ClearOTagR(gDisp->ot, D_8005ADFC);
}

s32 D_8005ADFC; // ordering table size / розмір таблиці впорядкування
s32 D_8005AE00;
u8* P32 gPrimEnd;
u8* P32 gPrimLast;

// Primitive buffer overflow: draws and clears the ordering table
// Переповнення буфера примітивів: малює й очищує таблицю впорядкування
void PrimBuf_Flush(void) {
    u32 v;

    printf("ERROR: Patch polygons exceeded maximum %d: attempting to flush\n");
    DrawOTag(gDisp->ot + D_8005ADFC - 1);
    DrawSync(0);
    printf("ERROR: recovery full prim list flushed\n");
    ClearOTagR(gDisp->ot, D_8005ADFC);
    DrawSync(0);
    v = PHYS_ADDR(gDisp->unkF0);
    gPrimEnd = gPrimLast;
    gPrimFrameStart[D_8005AE00] = (u8*)v;
}

#ifdef NON_MATCHING
// PrimBuf_Alloc (primbuf, restored 2026-10-29 from an old draft): 8 differences.
// What remains is block layout: in the original the loop exit "gPrimEnd = …; done = 1" comes right after the first if
// (before the loop check). Permuter (10 min) — only hacks
// Frees frame buffers shown more than 60 VSyncs ago and moves on to the next occupied one after cur (D_8005AE04); see
// the second loop of PrimBuf_NextFrame
// PrimBuf_Alloc (primbuf, відновлено 2026-10-29 зі старої чернетки): 8 розбіжностей.
// Лишилося розташування блоків: в оригіналі вихід із циклу «gPrimEnd = …; done = 1» стоїть одразу після першого if
// (перед перевіркою циклу). Permuter (10 хв) — лише хаки
// Звільняє буфери кадрів, показані понад 60 VSync тому, і переходить до наступного зайнятого після cur (D_8005AE04);
// див. другий цикл PrimBuf_NextFrame
static inline void Frame_Next(void) {
    s32 k = D_8005AE04;

    if ((u32)(D_8005B46C - D_800D75C0[k]) > 60) {
        D_800D75D0[k].unk0 = 0;
    }
    D_8005AE04 = D_8005AE00 + 1;
    if (D_8005AE04 >= gDisp->unkF4) {
        D_8005AE04 = 0;
    }
    while (D_800D75D0[D_8005AE04].unk0 == 0 && D_8005AE04 != D_8005AE00) {
        if (++D_8005AE04 >= gDisp->unkF4) {
            D_8005AE04 = 0;
        }
    }
}
// The primitive buffer overflowed: looks for room for size bytes after p (or from the start of the ring), waiting until
// old frames are freed; if there is no room, resets everything (PrimBuf_Flush). Returns the new p
// Checked against asm 2026-12-14: logic matches (block by block: operand order, signedness, entry sizes and offsets).
// Буфер примітивів переповнився: шукає місце для size байт після p (або з початку кільця), чекаючи, поки звільняться
// старі кадри; якщо місця немає, скидає все (PrimBuf_Flush). Повертає новий p
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
void* PrimBuf_Alloc(void* p, s32 size) {
    s32 done = 0;
    u8* end;

    if (gPrimEnd == gPrimLast) {
    wrap:
        p = (void*)PHYS_ADDR(gDisp->unkF0);
        end = (u8*)p + size;
        if (end < gPrimFrameStart[D_8005AE04]) {
            gPrimEnd = gPrimFrameStart[D_8005AE04];
            return p;
        }
        while (D_8005AE04 != D_8005AE00) {
            Frame_Next();
            if (end < gPrimFrameStart[D_8005AE04]) {
                gPrimEnd = gPrimFrameStart[D_8005AE04];
                done = 1;
                break;
            }
        }
    } else {
        end = (u8*)p + size;
        while (D_8005AE04 != D_8005AE00) {
            Frame_Next();
            if (gPrimEnd != gPrimFrameStart[D_8005AE04]) {
                if ((u8*)p < gPrimFrameStart[D_8005AE04]) {
                    gPrimEnd = gPrimFrameStart[D_8005AE04];
                } else {
                    gPrimEnd = gPrimLast;
                    if (!(end < gPrimLast)) {
                        goto wrap;
                    }
                    done = 1;
                    break;
                }
            }
            if (end < gPrimEnd) {
                done = 1;
                break;
            }
        }
        if (done) {
            return p;
        }
        if (gPrimEnd != gPrimFrameStart[D_8005AE04]) {
            if ((u8*)p < gPrimFrameStart[D_8005AE04]) {
                gPrimEnd = gPrimFrameStart[D_8005AE04];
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
    }
    if (!done) {
        ((void (*)(void*))PrimBuf_Flush)(p);
    }
    return p;
}
#else
INCLUDE_ASM("asm/nonmatchings/primbuf", PrimBuf_Alloc);
#endif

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

#ifdef NON_MATCHING
// Verts_Project is handwritten assembly (marked "Handwritten function" in the .s): a loop with software-pipelined GTE,
// where the clip bits of a vertex are computed during the rtps of the next one, and v1 is uninitialized on entry; it
// will not match from C.
// Here is an equivalent for the port. Projects n vertices v (s16 x, y, z, pad) by matrix m: screen x, y — into xy, the
// vector in camera space (MAC1–3) — into out (4 words per vertex), clip bits — into clip: 0x20 — z < 0x400, 0x10 — z <
// 0x28, 8 — y > 0xF0, 4 — y < 0, 2 — x > 0x180, 1 — x < 0. Tables out, xy and clip are allocated by VertTbl_Alloc (16,
// 4 and 1 byte per vertex)
// Differences from the original (deliberate): in the pipeline tail the original does not reread x, so bits 1 and 2 of
// the last vertex come from the x of the second-to-last one (with n = 1 — from the old SXY2); with n = 0 the original
// still writes garbage into xy[0] and clip[0].
// Verts_Project — рукописний асемблер (у .s позначено «Handwritten function»): цикл із програмною конвеєризацією GTE,
// де біти відсікання вершини рахуються під час rtps наступної, а v1 на вході не ініціалізований; з C не збіжеться.
// Тут — еквівалент для порту. Проєктує n вершин v (s16 x, y, z, pad) матрицею m: екранні x, y — у xy, вектор у просторі
// камери (MAC1–3) — в out (по 4 слова на вершину), біти відсікання — у clip: 0x20 — z < 0x400, 0x10 — z < 0x28, 8 — y >
// 0xF0, 4 — y < 0, 2 — x > 0x180, 1 — x < 0. Таблиці out, xy і clip виділяє VertTbl_Alloc (16, 4 і 1 байт на вершину)
// Відмінності від оригіналу (свідомі): у хвості конвеєра оригінал не перечитує x, тож біти 1 і 2 останньої вершини
// беруться від x передостанньої (коли n = 1 — від старого SXY2); коли n = 0, оригінал однаково записує сміття в xy[0]
// і clip[0].
#include "inline_c.h"

// Checked against asm 2026-12-14: logic matches.
// Звірено з asm 2026-12-14: логіка збігається.
void Verts_Project(Mat* m, u16 n, s16* v, s32* out, s16* xy, u8* clip) {
    s16* end = v + n * 4;
    s32 z;

    gte_SetTransMatrix(m);
    gte_SetRotMatrix(m);
    for (; v < end; v += 4, out += 4, xy += 2, clip++) {
        gte_ldv0(v);
        gte_rtps();
        gte_stsxy(xy);
        gte_stlvnl(out);
        z = out[2];
        *clip = ((z < 0x400) << 5) | ((z < 0x28) << 4) | ((xy[1] > 0xF0) << 3) | ((xy[1] < 0) << 2) |
                ((xy[0] > 0x180) << 1) | (xy[0] < 0);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/primbuf", Verts_Project);
#endif

// Finds id in group g of 24 entries; returns the index or -1
// Шукає id у групі g із 24 записів; повертає індекс або -1
s32 TexCache_Find(s32 id, s32 g) {
    s32 i;
    s32 end = g * 24 + 24;

    for (i = g * 24; i < end; i++) {
        if (id == D_800D9268[i].id) {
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
    Unk9268* e;
    Unk9268* t;
    s32 hi;
    u8* p;

    i = TexCache_Find(key, g);
    if (i == -1) {
        i = TexCache_Find(-1, g);
    }
    t = D_800D9268;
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
            e->unk0 = k;
            break;
        case 1:
            hi = (k & 1) << 7;
            r.x = ((gVramLayout[n - 1].slot[g + 2].page & 0xF) << 6) + ((k << 5) & 0x3C0);
            r.y = (((gVramLayout[n - 1].slot[g + 2].page & 0x10) << 4) + gVramLayout[n - 1].slot[g + 2].y) + hi;
            r.w = 0x40;
            r.h = 0x80;
            LoadImage(&r, buf);
            p = (u8*)D_800D76D0; // upper bytes of val of entry [g][k]: 0 and the v offset / старші байти val запису [g][k]: 0 і зсув по v
            p[g * 32 + k * 8 + 6] = 0;
            p[g * 32 + k * 8 + 7] = hi;
            e->unk0 = k;
            break;
    }
}

// Saves the VRAM area of slot k of group g (of the texture cache) into buf (and buf2 for table 0)
// Зберігає область VRAM слота k групи g (кешу текстур) у buf (і buf2 для таблиці 0)
void TexCache_Save(s32 k, u32 key, Unk34* buf, Unk34* buf2, s32 g) {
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

// Frees slot k of group g of the texture cache (by key >> 15: table D_800D7710 or D_800D76D0): marks it
// free (-1) and moves the slot area in VRAM to x = (first group's column) * 64 + 256, y = 0
// Звільняє слот k групи g кешу текстур (за key >> 15: таблиця D_800D7710 або D_800D76D0): позначає його
// вільним (-1) і переносить область слота у VRAM на x = (стовпчик першої групи) * 64 + 256, y = 0
void TexCache_FreeSlot(s32 k, u32 key, s32 g) {
    Rect16 r;
    u32 kind = key >> 15;
    u32 n = gGameState->numPlayers;
    s32 dst = ((gVramLayout[n - 1].slot[0].page & 0xF) << 6) + 0x100;
    s32 x;

    switch (kind) {
        case 0:
            D_800D7710[g][k].key = -1;
            x = gVramLayout[n - 1].slot[g].page & 0xF;
            r.x = ((k & 0xF) + x) << 6;
            r.y = 0;
            r.w = 0x40;
            r.h = 0x100;
            MoveImage(&r, dst, 0);
            break;
        case 1:
            D_800D76D0[g][k].key = -1;
            r.x = ((gVramLayout[n - 1].slot[g + 2].page & 0xF) << 6) + ((k << 5) & 0x3C0);
            r.y = (((gVramLayout[n - 1].slot[g + 2].page & 0x10) << 4) + gVramLayout[n - 1].slot[g + 2].y) + ((k & 1) << 7);
            r.w = 0x40;
            r.h = 0x80;
            MoveImage(&r, dst, 0);
            break;
    }
}

#ifdef NON_MATCHING
extern TexGrid D_80053254[][22];

// Finds in thr (descending) the threshold for t->key, takes slot *tbl[i] (0 if there is no exact match) and writes into
// t the slot's palette and the coordinates of cell t->cell in the grid of group g
// Checked against asm 2026-12-14: logic matches.
// 2026-12-16: uv as one expression without the x variable: vt 75 -> 47; remaining: n - 1 and the cell division are
// scheduled differently, c->y is read with lhu (the original keeps lh), tbl is not copied to t0
// Знаходить у thr (за спаданням) межу для t->key, бере слот *tbl[i] (0, якщо точного збігу немає) і записує в t палітру
// слота й координати клітинки t->cell у сітці групи g
// Звірено з asm 2026-12-14: логіка збігається.
// 2026-12-16: uv одним виразом без змінної x: vt 75 -> 47; лишилось: n - 1 і ділення клітинки сплановано інакше,
// c->y читається через lhu (оригінал лишає lh), tbl не копіюється в t0
void PtxTex_SetFromThreshold(PtxTex* t, s32* thr, Unk9268* P32* tbl, s32 g) {
    u32 n = gGameState->numPlayers;
    s32 i = 0;
    s32 k;
    TexGrid* c;

    while (t->key < thr[i]) {
        i++;
    }
    if (t->key != thr[i]) {
        i = 0;
    }
    k = tbl[i]->unk0;
    t->clut = D_800D7710[g][k].val;
    n--;
    c = &D_80053254[n][g];
    // u of the cell: (clut page + VRAM page) * 64 + x of the column, in 16-pixel units
    // u клітинки: (сторінка палітри + сторінка VRAM) * 64 + x стовпця, в одиницях по 16 пікселів
    t->uv = ((c->y + t->cell / c->cols) << 6) |
            ((((((k & 0xF) + (gVramLayout[n].slot[g].page & 0xF)) << 6) +
               (c->x + t->cell % c->cols * c->w)) >> 4) & 0x3F);
}
#else
INCLUDE_ASM("asm/nonmatchings/primbuf", PtxTex_SetFromThreshold);
#endif

#ifdef NON_MATCHING
// 6 mismatches (2026-12-13; was 18 before c for the sum and u for (c & 0xF) << 2 became separate variables instead of
// reusing i). What remains: `| 3` — the original applies ori to (c & 0xF) << 2 and then ors it with the rest (here or
// comes first, then ori); for c & 0xF the original takes a separate temporary register; in the address
// D_800D76D0[g][k] the registers for g*32 and k*8 are swapped (the forms D_800D76D0[g] + k and
// ((KeyValB*)D_800D76D0[g])[k] give the same code). The D_800D76D0 entry address is written out twice in the expression
// on purpose (with a local pointer GCC puts lui after reading k).
// 2026-12-13 (wave 2), tried: `X | (u | 3)` — 12, `u | 3` as a separate line — 14; u = c & 0xF separately, (u16)/u8
// intermediates, `* 4`/`+ 3`, w = X as a separate variable, c or k for X — 6…12.
// Entry of table D_800D76D0 as PtxTex_SetFromLevel sees it
// 6 розбіжностей (2026-12-13; було 18, доки c для суми й u для (c & 0xF) << 2 не стали окремими змінними замість
// повторного i). Лишилося: `| 3` — оригінал застосовує ori до (c & 0xF) << 2, а потім робить or із рештою (тут спершу
// or, потім ori); для c & 0xF оригінал бере окремий тимчасовий регістр; в адресі D_800D76D0[g][k] регістри для g*32 і
// k*8 переставлено (форми D_800D76D0[g] + k і ((KeyValB*)D_800D76D0[g])[k] дають той самий код). Адресу запису
// D_800D76D0 навмисно виписано двічі в самому виразі (з локальним покажчиком GCC ставить lui після читання k).
// 2026-12-13 (хвиля 2), спробовано: `X | (u | 3)` — 12, `u | 3` окремим рядком — 14; u = c & 0xF окремо,
// (u16)/u8-проміжні, `* 4`/`+ 3`, w = X окремою змінною, c чи k для X — 6…12.
// Запис таблиці D_800D76D0, як її бачить PtxTex_SetFromLevel
typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ u16 unk4;
    /* 0x6 */ u8 pad6;
    /* 0x7 */ u8 unk7;
} KeyValB;


// Chooses a level by thresholds lv (descending) and, by table tbl, sets the sprite's palette and dimensions
// 2026-12-13 (wave 6): u = ((c & 0xF) << 2) | 3, X | (u | 3), u = c & 0xF with ((u << 2) | 3) — 12…13 (combine still
// pulls | 3 outward)
// 2026-12-13 (wave 7): X + (u | 3), (u | 3) + X, (u | 3) | X, u = (c & 0xF) * 4 + 3, X ^ (u | 3) — 7…8 (qd); with + the
// ori stays, but sched1 puts it earlier and addu instead of or
// Checked against asm 2026-12-14: logic matches (block by block: operand order, signedness, entry sizes and offsets).
// Обирає рівень за порогами lv (за спаданням) і за таблицею tbl ставить спрайту палітру й розміри
// 2026-12-13 (хвиля 6): u = ((c & 0xF) << 2) | 3, X | (u | 3), u = c & 0xF з ((u << 2) | 3) — 12…13 (combine однаково
// виносить | 3 назовні)
// 2026-12-13 (хвиля 7): X + (u | 3), (u | 3) + X, (u | 3) | X, u = (c & 0xF) * 4 + 3, X ^ (u | 3) — 7…8 (qd); з +
// лишається ori, але sched1 ставить його раніше й addu замість or
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
void PtxTex_SetFromLevel(PtxTex* p, s32* lv, Unk9268* P32* tbl, s32 g) {
    s32 i;
    s32 k;
    s32 c;
    s32 u;

    i = 0;
    while (p->key < lv[i]) {
        i++;
    }
    if (p->key != lv[i]) {
        i = 0;
    }
    k = tbl[i]->unk0;
    p->dv = ((KeyValB*)&D_800D76D0[g][k])->unk7;
    p->clut = ((KeyValB*)&D_800D76D0[g][k])->unk4;
    c = (k >> 1) + gVramLayout[gGameState->numPlayers - 1].slot[g + 2].page;
    u = (c & 0xF) << 2;
    p->uv = ((((c & 0x10) << 4) + (((k & 1) << 7) + (p->cell + 0x60))) << 6) | u | 3;
}
#else
INCLUDE_ASM("asm/nonmatchings/primbuf", PtxTex_SetFromLevel);
#endif
