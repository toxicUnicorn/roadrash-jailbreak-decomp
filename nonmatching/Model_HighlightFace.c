// Draft (solo, 2026-10-29): 223 structural out of 574. Highlight of the selected face (gActiveMark: +0x14 part, +0x18
// face) with a 32×32 square of the player texture (VRAM row — gVramLayout[np − 1].slot[21], as in primbuf.c).
// A far face (z of the first vertex ≥ 0x1000) — one POLY_GT4 (13 words, OT directly from gDisp+0x108), a near one —
// vertex lighting llv0bk (0x4A4A2012) from D_800CCE28, projection into the subdivision vertices 0x1F800100 and
// func_80069784(4, 0x03020100, 4).
// Remaining: the frame (0x28 in the original: s2 holds D_800D4CA8), GCC folds the −1 in the gVramLayout index (in the
// original addiu −1 before the multiplication), load order at the start.
// Чернетка (соло, 2026-10-29): 223 структурних з 574. Підсвічування вибраної грані (gActiveMark: +0x14 частина, +0x18
// грань) квадратом 32×32 текстури гравця (рядок VRAM — gVramLayout[np − 1].slot[21], як у primbuf.c). Далека грань (z
// першої вершини ≥ 0x1000) — один POLY_GT4 (13 слів, OT напряму з gDisp+0x108), близька — освітлення вершин llv0bk
// (0x4A4A2012) із D_800CCE28, проєкція у вершини поділу 0x1F800100 і func_80069784(4, 0x03020100, 4).
// Лишилися: кадр (в оригіналі 0x28: s2 тримає D_800D4CA8), GCC згортає −1 в індексі gVramLayout (в оригіналі addiu −1
// перед множенням), порядок завантажень на початку.
extern u32* D_800CCE2C;
extern u8* D_800CCE28;
extern u8* D_800CCE34;
extern u32* D_1F800020;
extern u32* D_1F800028;
extern u32 D_1F800034;
extern u32 D_1F800038;

#define gte_llv0bk() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A4A2012")


// Face in scratchpad (0x1F80003C) in POLY_FT4 layout (uv, clut, tpage) and vertex numbers
// Грань у scratchpad (0x1F80003C) у розкладці POLY_FT4 (uv, clut, tpage) і номери вершин
typedef struct {
    /* 0x00 */ u8 fl;
    /* 0x01 */ u8 pad1;
    /* 0x02 */ u16 col;
    /* 0x04 */ u8 u0;
    /* 0x05 */ u8 v0;
    /* 0x06 */ u16 clut;
    /* 0x08 */ u8 u1;
    /* 0x09 */ u8 v1;
    /* 0x0A */ u16 tpage;
    /* 0x0C */ u8 u2;
    /* 0x0D */ u8 v2;
    /* 0x0E */ u8 u3;
    /* 0x0F */ u8 v3;
    /* 0x10 */ u16 v[4];
} SpQuad;

#define SP_Q ((SpQuad*)0x1F80003C)
#define SXY(v) (((u32*)gVertSxy)[v])
#define VCOL(v) D_800D4CA8[*(u8*)(D_800CCE34 + (v) * 8 + 6)]
#define VTX_Z(i) (*(s32*)(gVertCam + (i) * 16 + 8))
// Texture VRAM row for the current player count
// Рядок текстури в VRAM для поточної кількості гравців
#define TEX_Y (rec[0x55] + ((rec[0x56] & 0x10) << 4))

// Highlights the selected face (gActiveMark: +0x14 — part, +0x18 — face) of model o with a 32×32 square from the player
// texture (VRAM row from gVramLayout for the current player count): if not all vertices are clipped, draws a far face
// (z of the first vertex ≥ 0x1000) as one POLY_GT4, a near one — lights the vertices (llv0bk), projects into scratchpad
// and subdivides with func_80069784
// Підсвічує вибрану грань (gActiveMark: +0x14 — частина, +0x18 — грань) моделі o квадратом 32×32 з текстури гравця
// (рядок VRAM із gVramLayout для поточної кількості гравців): якщо не всі вершини відсічено, далеку грань (z першої
// вершини ≥ 0x1000) малює одним POLY_GT4, близьку — освітлює вершини (llv0bk), проєктує в scratchpad і ділить
// func_80069784
void Model_HighlightFace(u8* o) {
    s32 np;
    s32 g;
    s32 n;
    u32* w;
    u32 f;
    s32 i;
    s32 z;
    s32 k;
    u8* rec;
    u32* p;

    np = gGameState->numPlayers;
    if (*(u16*)(*(u8**)o + 6) <= gActiveMark->chkPart) {
        gActiveMark->chkPart = *(u16*)(*(u8**)o + 6) - 1;
    }
    g = (gActiveMark->chkPart + *(u16*)(*(u8**)o + 6) * 2 + *(u16*)(*(u8**)o + 4)) * 12;
    n = *(s32*)(*(u8**)(*(u8**)o + 0x28) + g + 8);
    f = 0xF;
    if (n <= gActiveMark->chkFace) {
        gActiveMark->chkFace = n - 1;
    }
    D_800CCE2C = *(u32**)((u8*)gDisp + 0x108);
    D_1F800020 = (u32*)gDisp->primNext;
    D_800CCE34 = *(u8**)(*(u8**)o + 0x34) + 4;
    w = (u32*)(*(u8**)(*(u8**)o + 0x3C) + *(s32*)(*(u8**)(*(u8**)o + 0x28) + g) + gActiveMark->chkFace * 0x18);
    *(u32*)0x1F80004C = w[4];
    *(u32*)0x1F800050 = w[5];
    D_800CCE28 = *(u8**)(*(u8**)o + 0x34) + 4;
    for (i = 0; i < 4; i++) {
        f &= gVertClip[SP_Q->v[i]];
    }
    if (f != 0) {
        return;
    }
    for (i = 0; i < 4; i++) {
        ((u32*)0x1F80003C)[i] = w[i];
    }
    rec = (u8*)&gVramLayout[np - 1];
    SP_Q->clut = (TEX_Y << 6) | ((rec[0x56] & 0xF) << 2) | 1;
    SP_Q->u0 = 0x20;
    SP_Q->tpage = ((TEX_Y & 0x100) >> 4) | (rec[0x56] & 0xF);
    SP_Q->u1 = 0x3F;
    SP_Q->v0 = TEX_Y + 2;
    SP_Q->u2 = 0x3F;
    SP_Q->v1 = TEX_Y + 2;
    SP_Q->u3 = 0x20;
    SP_Q->v2 = TEX_Y + 0x22;
    SP_Q->col = 3;
    SP_Q->v3 = TEX_Y + 0x22;
    z = VTX_Z(SP_Q->v[0]);
    if (z >= 0x1000) {
        if ((u8*)D_1F800020 + 0x34 >= gPrimEnd) {
            D_1F800020 = PrimBuf_Alloc(D_1F800020, 0x34);
        }
        k = Otz_FromZ(z);
        *D_1F800020 = (*(u32**)((u8*)gDisp + 0x108))[k] | 0x0C000000;
        p = D_1F800020;
        p[1] = VCOL(SP_Q->v[0]) | 0x3C000000;
        p[3] = *(u32*)0x1F800040;
        p[2] = SXY(SP_Q->v[0]);
        p[4] = VCOL(SP_Q->v[1]);
        p[6] = *(u32*)0x1F800044;
        p[5] = SXY(SP_Q->v[1]);
        p[7] = VCOL(SP_Q->v[3]);
        p[8] = SXY(SP_Q->v[3]);
        p[9] = *(u16*)0x1F80004A;
        p[10] = VCOL(SP_Q->v[2]);
        p[12] = *(u16*)0x1F800048;
        p[11] = SXY(SP_Q->v[2]);
        D_1F800020 = p + 13;
        (*(u32**)((u8*)gDisp + 0x108))[k] = (u32)p;
    } else {
        SubVtx* v;
        u16* vi;

        z = Max_I(Max_I(z, VTX_Z(SP_Q->v[1])), Max_I(VTX_Z(SP_Q->v[2]), VTX_Z(SP_Q->v[3])));
        k = Otz_FromZ(z);
        vi = SP_Q->v;
        v = SUB_VTX;
        for (i = 0; i < 4; i++, vi++, v++) {
            u32 c = *(u8*)(D_800CCE34 + *vi * 8 + 6);
            s32 m;

            v->shade = c;
            v->c.rgb = (v->c.rgb & 0xFF000000) | (D_800D4CA8[c] & 0xFFFFFF);
            gte_ldv0(D_800CCE28 + *vi * 8);
            gte_llv0bk();
            gte_stlvnl(&v->x);
            v->z <<= 8;
            v->x <<= 8;
            v->y <<= 8;
            gte_ldtr(v->x >> 5, v->y >> 5, v->z >> 5);
            gte_rtps_b();
            gte_stsxy(&v->sxy);
            z = v->z;
            m = 1 << ((z < 0xC800) + (z < 0x32000 ? 6 : 5));
            SUB_FLAGS(v) = gVertClip[*vi] | m;
            v->uv = ((u16*)0x1F800040)[i * 2];
        }
        SUB_VTX[3].uv = *(u16*)0x1F80004A;
        D_1F800034 = *(u16*)0x1F800042 << 16;
        D_1F800028 = (u32*)D_800CCE2C[k];
        D_1F800038 = *(u16*)0x1F800046 << 16;
        func_80069784(4, 0x03020100, 4);
        D_800CCE2C[k] = (u32)D_1F800028;
    }
    gDisp->primNext = (u8*)D_1F800020;
}
#undef gte_llv0bk
#undef SP_Q
#undef SXY
#undef VCOL
#undef VTX_Z
#undef TEX_Y
