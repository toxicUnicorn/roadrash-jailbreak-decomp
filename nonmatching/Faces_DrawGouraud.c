// Draft (solo, 2026-10-29): 306 structural out of 690. Gouraud variant of Faces_DrawTextured: POLY_GT3/GT4 with a
// per-vertex color (D_800CCE34 + v*8 + 6 → D_800D4CA8) and tpage from table 0x1F800078 by bits 4..7 of the header;
// vertex numbers for the primitive are taken by word shifts 0x1F800048/4C/50, for depth — by u16 fields. Space in the
// primitive buffer is checked before each face; in the quad the original computes the OT cell twice (Otz_FromZ twice).
// The primitive pointer is the symbol D_1F800020 (lui/sw $at, as in the original). Remaining: o in s8 throughout the
// code (ours on the stack), s-register allocation for the tables.
// Чернетка (соло, 2026-10-29): 306 структурних з 690. Гуро-варіант Faces_DrawTextured: POLY_GT3/GT4 з кольором кожної
// вершини (D_800CCE34 + v*8 + 6 → D_800D4CA8) і tpage із таблиці 0x1F800078 за бітами 4..7 заголовка; номери вершин для
// примітиву беруться зсувами слів 0x1F800048/4C/50, для глибини — полями u16. Місце в буфері примітивів перевіряється
// перед кожною гранню; у чотирикутнику комірку OT оригінал рахує вдруге (Otz_FromZ двічі). Покажчик примітивів — символ
// D_1F800020 (lui/sw $at, як в оригіналі). Лишилося: o в s8 через весь код (у нас на стеку), розподіл s-регістрів для
// таблиць.
extern u32* D_800CCE2C;
extern u8* D_800CCE28;
extern u8* D_800CCE34;

#define gte_ldsxy3(r0, r1, r2) __asm__ volatile("mtc2\t%0, $12\n\tmtc2\t%2, $14\n\tmtc2\t%1, $13" : : "r"(r0), "r"(r1), "r"(r2))
#define gte_ldsxy1(r0) __asm__ volatile("mtc2\t%0, $13" : : "r"(r0))
#define gte_nclip() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B400006")
#define gte_stopz(r0) __asm__ volatile("swc2\t$24, 0(%0)" : : "r"(r0) : "memory")


#define SP_FACE ((SpFace*)0x1F80003C)
#define SP_W48 (*(u32*)0x1F800048)
#define SP_W4C (*(u32*)0x1F80004C)
#define SP_W50 (*(u32*)0x1F800050)
extern u32* D_1F800020;
#define SP_PRIM D_1F800020
#define SXY(v) (((u32*)gVertSxy)[v])
#define VCOL(v) D_800D4CA8[*(u8*)(D_800CCE34 + (v) * 8 + 6)]
#define VTX_Z(i) (*(s32*)(gVertCam + (i) * 16 + 8))



// Gouraud variant of Faces_DrawTextured: faces of group i of model o as POLY_GT3 (0x30 bytes) and POLY_GT4 (0x3C) with
// a per-vertex color from the vertex table D_800CCE34 (+6 — index into D_800D4CA8) and tpage from 0x1F800078 by bits
// 4..7 of the header; space in the primitive buffer is checked before each face
// Гуро-варіант Faces_DrawTextured: грані групи i моделі o як POLY_GT3 (0x30 байтів) і POLY_GT4 (0x3C) з кольором кожної
// вершини з таблиці вершин D_800CCE34 (+6 — індекс у D_800D4CA8) і tpage із 0x1F800078 за бітами 4..7 заголовка; місце
// в буфері примітивів перевіряється перед кожною гранню
void Faces_DrawGouraud(u8* o, s32 i) {
    s32 opz;
    u8* m;
    s32* g;
    u32* w;
    s32 n;
    u32* p;
    s32 z;
    s32 a;
    s32 b;
    s32 c;
    s32 d;
    s32 k;

    m = *(u8**)o;
    g = (s32*)(*(u8**)(m + 0x28) + i * 12);
    n = g[1];
    D_800CCE2C = *(u32**)((u8*)gDisp + 0x108);
    SP_PRIM = (u32*)gDisp->primNext;
    D_800CCE28 = *(u8**)(m + 0x34) + 4;
    D_800CCE34 = *(u8**)(m + 0x34) + 4;
    w = (u32*)(*(u8**)(m + 0x3C) + g[0]);
    for (; n != 0; n--, w += 5) {
        SP_FACE->hdr = w[0];
        SP_W48 = w[3];
        SP_W4C = w[4];
        if (!(SP_FACE->hdr & 4)) {
            gte_ldsxy3(SXY(SP_FACE->v[0]), SXY(SP_FACE->v[1]), SXY(SP_FACE->v[2]));
            *(u32*)0x1F800040 = w[1];
            gte_nclip();
            *(u32*)0x1F800044 = w[2];
            gte_stopz(&opz);
            if (opz < 0) {
                continue;
            }
        } else {
            *(u32*)0x1F800040 = w[1];
            *(u32*)0x1F800044 = w[2];
        }
        a = VTX_Z(SP_FACE->v[0]);
        b = VTX_Z(SP_FACE->v[1]);
        c = VTX_Z(SP_FACE->v[2]);
        z = Max_I(Max_I(a, b), c);
        k = Otz_FromZ(z);
        if ((u8*)SP_PRIM + 0x30 >= gPrimEnd) {
            SP_PRIM = PrimBuf_Alloc(SP_PRIM, 0x30);
        }
        *SP_PRIM = D_800CCE2C[k] | 0x0B000000;
        p = SP_PRIM;
        p[1] = ((u32*)0x1F800078)[*(u8*)0x1F80003C >> 4];
        p[2] = VCOL(SP_W48 >> 16) | 0x34000000;
        p[4] = *(u32*)0x1F800040;
        p[3] = SXY(SP_W48 >> 16);
        p[5] = VCOL(SP_W4C & 0xFFFF);
        p[7] = *(u32*)0x1F800044;
        p[6] = SXY(SP_W4C & 0xFFFF);
        p[8] = VCOL(SP_W4C >> 16);
        p[9] = SXY(SP_W4C >> 16);
        p[11] = 0xE2000000;
        SP_PRIM = p + 12;
        p[10] = SP_W48 & 0xFFFF;
        D_800CCE2C[k] = (u32)p;
    }
    n = *(s32*)(*(u8**)(*(u8**)o + 0x28) + i * 12 + 8);
    for (; n != 0; n--, w += 6) {
        SP_FACE->hdr = w[0];
        SP_W4C = w[4];
        SP_W50 = w[5];
        if (!(SP_FACE->hdr & 4)) {
            gte_ldsxy3(SXY(SP_FACE->v[1]), SXY(SP_FACE->v[2]), SXY(SP_FACE->v[3]));
            *(u32*)0x1F800040 = w[1];
            gte_nclip();
            *(u32*)0x1F800044 = w[2];
            gte_stopz(&opz);
            gte_ldsxy1(SXY(SP_FACE->v[4]));
            if (opz < 0) {
                gte_nclip();
                SP_W48 = w[3];
                gte_stopz(&opz);
                if (opz > 0) {
                    continue;
                }
            } else {
                SP_W48 = w[3];
            }
        } else {
            *(u32*)0x1F800040 = w[1];
            *(u32*)0x1F800044 = w[2];
            SP_W48 = w[3];
        }
        a = VTX_Z(SP_FACE->v[1]);
        c = VTX_Z(SP_FACE->v[3]);
        b = VTX_Z(SP_FACE->v[2]);
        d = VTX_Z(SP_FACE->v[4]);
        z = Max_I(Max_I(a, b), Max_I(c, d));
        k = Otz_FromZ(z);
        if ((u8*)SP_PRIM + 0x3C >= gPrimEnd) {
            SP_PRIM = PrimBuf_Alloc(SP_PRIM, 0x3C);
        }
        *SP_PRIM = D_800CCE2C[k] | 0x0E000000;
        p = SP_PRIM;
        p[1] = ((u32*)0x1F800078)[*(u8*)0x1F80003C >> 4];
        p[2] = VCOL(SP_W4C & 0xFFFF) | 0x3C000000;
        p[4] = *(u32*)0x1F800040;
        p[3] = SXY(SP_W4C & 0xFFFF);
        p[5] = VCOL(SP_W4C >> 16);
        p[7] = *(u32*)0x1F800044;
        p[6] = SXY(SP_W4C >> 16);
        p[8] = VCOL(SP_W50 >> 16);
        p[9] = SXY(SP_W50 >> 16);
        p[10] = SP_W48 >> 16;
        p[11] = VCOL(SP_W50 & 0xFFFF);
        p[13] = SP_W48;
        p[14] = 0xE2000000;
        p[12] = SXY(SP_W50 & 0xFFFF);
        D_800CCE2C[Otz_FromZ(z)] = (u32)SP_PRIM;
        SP_PRIM += 15;
    }
    gDisp->primNext = (u8*)SP_PRIM;
}
#undef gte_ldsxy3
#undef gte_ldsxy1
#undef gte_nclip
#undef gte_stopz
#undef SP_FACE
#undef SP_W48
#undef SP_W4C
#undef SP_W50
#undef SP_PRIM
#undef SXY
#undef VCOL
#undef VTX_Z
