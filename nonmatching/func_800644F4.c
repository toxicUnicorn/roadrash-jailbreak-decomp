// Pano_Draw (G, drawing the panorama in strips): 334/426. The structure and frame (two separate SVec/p/flg for the two
// projection loops) match; scratchpad goes through a local pointer w (the original re-reads fields after a store to
// another part of the struct). One counter cnt for the loops (everything in s0 in the original). Remaining: the order
// of computations around bits/col/a/e, lh instead of lhu for sin/cos.
// Pano_Draw (G, малювання панорами смугами): 334/426. Структура й кадр (дві окремі SVec/p/flg для двох циклів проєкції)
// збігаються; scratchpad — через локальний вказівник w (оригінал перечитує поля після запису в іншу частину структури).
// Один лічильник cnt для циклів (в оригіналі все в s0). Лишилося: порядок обчислень навколо bits/col/a/e, lh замість
// lhu для sin/cos.
#define gte_stdp(r0) __asm__ volatile("swc2\t$8, 0(%0)" : : "r"(r0) : "memory")
#define gte_stszotz(r0) __asm__ volatile("mfc2\t$12, $19\n\tnop\n\tsra\t$12, $12, 2\n\tsw\t$12, 0(%0)" : : "r"(r0) : "$12", "memory")
#define gte_RotTransPers(r1, r2, r3, r4, r5) \
    {                                        \
        gte_ldv0(r1);                        \
        gte_rtps();                          \
        gte_stsxy(r2);                       \
        gte_stdp(r3);                        \
        gte_stflg(r4);                       \
        gte_stszotz(r5);                     \
    }

// Panorama work area in scratchpad (0x1F800000)
// Робоча область панорами в scratchpad (0x1F800000)
typedef struct {
    /* 0x00 */ s32 row;
    /* 0x04 */ s32 col; // strip 0..109 / смуга 0..109
    /* 0x08 */ s32 lo;
    /* 0x0C */ s32 a; // first row of the current strip / перший рядок поточної смуги
    /* 0x10 */ s32 na; // first row of the next strip / перший рядок наступної смуги
    /* 0x14 */ s32 hi;
    /* 0x18 */ s32 b;
    /* 0x1C */ s32 nb;
    /* 0x20 */ s32 lim;
    /* 0x24 */ u8* bits;
    /* 0x28 */ u32 bufA; // screen coordinates of the current strip / екранні координати поточної смуги
    /* 0x2C */ u32 bufB; // and of the next one / і наступної
    /* 0x30 */ u32 tag;
    /* 0x34 */ s32 otz;
} PanoSpad;
#define PANO_SPAD ((PanoSpad*)0x1F800000)

typedef struct {
    s16 vx, vy, vz, pad;
} SVec;

s32 func_800657A8(void);
void func_8004D7B4(s32 a);

void Pano_Draw(void) {
    PanoSpad* w = PANO_SPAD;
    PanoState* pano;
    u32* prim;
    u32* e;
    u32* sa;
    u32* sb;
    u32 n;
    s32 cnt;
    u32 k;
    s32 j;
    s32 idx;
    s32* out;
    SVec v0;
    SVec v1;
    s32 p0;
    s32 f0;
    s32 p1;
    s32 f1;

    if (gPanoState->prev == -1) {
        return;
    }
    w->bufA = 0x1F800038;
    w->bufB = 0x1F800080;
    n = 0;
    while (gPanoState->unk18 != 0) {
        if (gPanoState->unk18 == 2) {
            func_800657A8();
            n = 0;
        }
        n++;
        if (n >= 10000) {
            gPanoState->unk18 = 0;
            gPanoState->unk1E = 0;
            func_8004D7B4(1);
            return;
        }
    }
    prim = (u32*)gDisp->primNext;
    cnt = gPanoState->ringLo;
    idx = gPanoState->unk24;
    while (cnt != gPanoState->col0) {
        idx += gPanoState->count[cnt];
        cnt++;
        if (cnt >= 110) {
            cnt = 0;
        }
    }
    if (idx >= gPanoState->unk26) {
        idx -= gPanoState->unk26;
    }
    if (gPanoState->unk2E < idx && idx < gPanoState->unk2C) {
        idx = gPanoState->unk2C;
    }
    w->bits = gPanoState->unk3E0 + 8;
    w->col = gPanoState->col0;
    w->a = w->bits[w->col] + gPanoState->first[w->col];
    e = (u32*)((u8*)gPanoState + idx * 12 + 0x2744);
    w->b = w->a + gPanoState->count[w->col];
    out = (s32*)w->bufA + w->a;
    k = ((u32)(w->col * 0x94F) >> 6) & 0xFFF;
    cnt = w->b - (w->a - 1);
    v0.vx = ((s16*)gSinCosTbl)[k * 2];
    v0.vy = w->a * 0x117 - 0x8B8;
    v0.vz = ((s16*)gSinCosTbl)[k * 2 + 1];
    for (; cnt != 0; cnt--) {
        gte_RotTransPers(&v0, out, &p0, &f0, &w->otz);
        out++;
        v0.vy += 0x117;
    }
    if (w->col == 109) {
        w->col = 0;
    } else {
        w->col++;
    }
    if (gPanoState->unk2E < idx) {
        w->lim = gPanoState->nTiles;
    } else {
        w->lim = gPanoState->unk2E + 1;
    }
    w->row = 0;
    w->tag = *D_8005B59C;
    do {
        w->na = w->bits[w->col] + gPanoState->first[w->col];
        w->nb = w->na + gPanoState->count[w->col];
        w->lo = w->na;
        if (w->a < w->na) {
            w->lo = w->a;
        }
        w->hi = w->b;
        if (w->b < w->nb) {
            w->hi = w->nb;
        }
        out = (s32*)w->bufB + w->lo;
        k = ((u32)(w->col * 0x94F) >> 6) & 0xFFF;
        cnt = w->hi - (w->lo - 1);
        v1.vx = ((s16*)gSinCosTbl)[k * 2];
        v1.vy = w->lo * 0x117 - 0x8B8;
        v1.vz = ((s16*)gSinCosTbl)[k * 2 + 1];
        for (; cnt != 0; cnt--) {
            gte_RotTransPers(&v1, out, &p1, &f1, &w->otz);
            out++;
            v1.vy += 0x117;
        }
        cnt = w->b - w->a;
        if (cnt > 0) {
            if ((u32)(prim + cnt * 10) >= gPrimEnd) {
                prim = PrimBuf_Alloc(prim, cnt * 40);
            }
            pano = gPanoState;
            sa = (u32*)w->bufA + w->a;
            sb = (u32*)w->bufB + w->a;
            for (; cnt != 0; cnt--) {
                u32 e0, e1, e2;

                idx++;
                e0 = e[0];
                e1 = e[1];
                e2 = e[2];
                e += 3;
                prim[0] = w->tag | 0x09000000;
                w->tag = (u32)prim;
                prim[1] = gSceneLight.fxCol | 0x2C000000;
                prim[2] = *sa++;
                prim[3] = e0;
                prim[4] = *sb++;
                prim[5] = e1;
                prim[6] = *sa;
                prim[7] = e2 >> 16;
                prim[8] = *sb;
                prim[9] = e2;
                prim += 10;
                if (idx >= w->lim) {
                    j = pano->unk2E + 1;
                    if (idx == j) {
                        idx = pano->unk2C;
                        j = pano->nTiles;
                        e = (u32*)((u8*)pano + idx * 12 + 0x2744);
                    } else if (idx >= pano->nTiles) {
                        idx = 0;
                        e = (u32*)((u8*)pano + 0x2744);
                    } else {
                        continue;
                    }
                    w->lim = j;
                }
            }
        }
        w->bufA ^= w->bufB;
        w->bufB ^= w->bufA;
        w->bufA ^= w->bufB;
        w->a = w->na;
        w->b = w->nb;
        if (w->col == 109) {
            w->col = 0;
        } else {
            w->col++;
        }
        w->row++;
    } while (w->row < 25);
    *D_8005B59C = w->tag;
    gDisp->primNext = (u8*)prim;
}
