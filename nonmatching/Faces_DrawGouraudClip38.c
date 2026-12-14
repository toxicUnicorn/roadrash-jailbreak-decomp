// Faces_DrawGouraudClip38 (G): 661 structural mismatches (2026-10-29) — a rough sketch made from the
// Faces_DrawGouraudClip draft: faces from m+0x38, bytes 2–3 of the face header are zeroed before computing the ot cell,
// quads have no check of flag bit 4. The rest is the same as in Faces_DrawGouraudClip.
// Faces_DrawGouraudClip38 (G): 661 структурна розбіжність (2026-10-29) — грубий нарис, зроблений з чернетки
// Faces_DrawGouraudClip: грані з m+0x38, байти 2–3 заголовка грані обнуляються перед розрахунком комірки ot, у
// чотирикутниках немає перевірки біта 4 прапорців. Лишилося те саме, що й у Faces_DrawGouraudClip.
extern u32* D_800CCE2C;
extern u8* D_800CCE28;
extern u8* D_800CCE34;

#define gte_ldsxy3(r0, r1, r2) __asm__ volatile("mtc2\t%0, $12\n\tmtc2\t%2, $14\n\tmtc2\t%1, $13" : : "r"(r0), "r"(r1), "r"(r2))
#define gte_ldsxy1(r0) __asm__ volatile("mtc2\t%0, $13" : : "r"(r0))
#define gte_nclip() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B400006")
#define gte_stopz(r0) __asm__ volatile("swc2\t$24, 0(%0)" : : "r"(r0) : "memory")
#define gte_llv0bk() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A4A2012")

#define SP_FACE ((SpFace*)0x1F80003C)
#define SP_W48 (*(u32*)0x1F800048)
#define SP_W4C (*(u32*)0x1F80004C)
#define SP_W50 (*(u32*)0x1F800050)
#define SP_PRIM (*(u32**)0x1F800020)
#define SP_LAST (*(u32**)0x1F800028)
#define SXY(v) (((u32*)gVertSxy)[v])
#define VCOL(v) D_800D4CA8[*(u8*)(D_800CCE34 + (v) * 8 + 6)]
#define VTX_Z(i) (*(s32*)(gVertCam + (i) * 16 + 8))
#define CLIP(v) gVertClip[v]

// Wraps a subdivided face in two DR_TPAGE (tpage 0x1F8000B4 before and from table 0x1F800078 after) in cell otz
// Обгортає поділену грань двома DR_TPAGE (tpage 0x1F8000B4 перед і з таблиці 0x1F800078 після) у комірці otz
#define SUB_BEGIN(otz)                                                                         \
    {                                                                                          \
        *SP_PRIM = (*SP_PRIM & 0xFF000000) | (D_800CCE2C[otz] & 0xFFFFFF);                     \
        ((u8*)SP_PRIM)[3] = 2;                                                                 \
        SP_LAST = SP_PRIM;                                                                     \
        SP_PRIM[1] = *(u32*)0x1F8000B4;                                                        \
        SP_LAST[2] = 0;                                                                        \
        if (SP_LAST + 3 >= (u32*)gPrimEnd) {                                                 \
            SP_PRIM = PrimBuf_Alloc(SP_LAST, 0xC);                                             \
        }                                                                                      \
        SP_PRIM += 3;                                                                          \
    }
#define SUB_END(otz)                                                                           \
    {                                                                                          \
        *SP_PRIM = (*SP_PRIM & 0xFF000000) | ((u32)SP_LAST & 0xFFFFFF);                        \
        ((u8*)SP_PRIM)[3] = 2;                                                                 \
        c = ((u32*)0x1F800078)[*(u8*)0x1F80003C >> 4];                                          \
        SP_PRIM[2] = 0;                                                                        \
        SP_LAST = SP_PRIM;                                                                     \
        SP_LAST[1] = c;                                                                        \
        if (SP_LAST + 3 >= (u32*)gPrimEnd) {                                                 \
            SP_PRIM = PrimBuf_Alloc(SP_LAST, 0xC);                                             \
        }                                                                                      \
        SP_PRIM += 3;                                                                          \
        D_800CCE2C[otz] = (u32)SP_LAST;                                                        \
    }

// No callers (neither in code nor in data). A variant of Faces_DrawGouraudClip for faces from m+0x38 (no bit 4 in the
// check, with zeroing of bytes 2–3 of the face header). Gouraud faces of group i of model o with clipping at the screen
// edges (gVertClip) and subdivision of near (bit 0x20) faces: triangles via func_8006929C, quads (in reverse order) via
// func_80069784, the rest — POLY_GT3/GT4
// Викликів немає (ні в коді, ні в даних). Варіант Faces_DrawGouraudClip для граней із m+0x38 (без біта 4 у перевірці, з
// обнуленням байтів 2–3 заголовка грані). Гуро-грані групи i моделі o з відсіканням за краями екрана (gVertClip) і
// поділом близьких (біт 0x20) граней: трикутники через func_8006929C, чотирикутники (у зворотному порядку) через
// func_80069784, решта — POLY_GT3/GT4
void Faces_DrawGouraudClip38(u8* ob, s32 i) {
    s32 opz;
    SubVtx* sub;
    SubVtx* sub4;
    u8* m;
    u32* w;
    s32 n;
    u32* p;
    s32 z;
    s32 a;
    s32 b;
    s32 cz;
    s32 d;
    s32 k;
    s32 j;
    u32 clip;
    u32 c;
    u8 fa;
    u8 fb;
    u8 fc;
    u8 fd;
    u8 fo;

    m = *(u8**)ob;
    n = *(s32*)(*(u8**)(m + 0x28) + i * 12 + 4);
    D_800CCE2C = *(u32**)((u8*)gDisp + 0x108);
    SP_PRIM = (u32*)gDisp->primNext;
    D_800CCE28 = *(u8**)(m + 0x34) + 4;
    w = (u32*)(*(u8**)(m + 0x38) + *(s32*)(*(u8**)(m + 0x28) + i * 12));
    D_800CCE34 = *(u8**)(m + 0x34) + 4;
    sub = (SubVtx*)0x1F800100;
    for (; n != 0; n--, w += 5) {
        SP_W48 = w[3];
        SP_W4C = w[4];
        SP_FACE->hdr = w[0];
        fa = CLIP(SP_FACE->v[0]);
        fb = CLIP(SP_FACE->v[1]);
        fc = CLIP(SP_FACE->v[2]);
        if ((fc & fa & fb & 0x1F) != 0) {
            continue;
        }
        if (!(*(u8*)0x1F80003C & 4)) {
            gte_ldsxy3(SXY(SP_FACE->v[0]), SXY(SP_FACE->v[1]), SXY(SP_FACE->v[2]));
            clip = (u8)(fc | fa | fb) & 0x20;
            gte_nclip();
            *(u32*)0x1F800040 = w[1];
            *(u32*)0x1F800044 = w[2];
            gte_stopz(&opz);
            if (opz < 0) {
                continue;
            }
        } else {
            *(u32*)0x1F800040 = w[1];
            *(u32*)0x1F800044 = w[2];
            clip = (u8)(fc | fa | fb) & 0x20;
        }
        z = Max_I(Max_I(VTX_Z(SP_FACE->v[0]), VTX_Z(SP_FACE->v[1])), VTX_Z(SP_FACE->v[2]));
        ((u8*)0x1F80003E)[0] = 0;
        ((u8*)0x1F80003E)[1] = 0;
        k = Otz_FromZ(z);
        if (clip != 0) {
            for (j = 0; j < 3; j++) {
                Sub_Light(&sub[j], SP_FACE->v[j], 1);
                sub[j].uv = (u16)((u32*)0x1F800040)[j];
            }
            *(u32*)0x1F800034 = *(u32*)0x1F800040 & 0xFFFF0000;
            *(u32*)0x1F800038 = *(u32*)0x1F800044 & 0xFFFF0000;
            SUB_BEGIN(k);
            func_8006929C(3, 0x20100, 5 - (((u16*)0x1F80003C)[1] & 0xF));
            SUB_END(k);
        } else {
            if (SP_PRIM + 12 >= (u32*)gPrimEnd) {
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
    }
    n = *(s32*)(*(u8**)(*(u8**)ob + 0x28) + i * 12 + 8);
    w += (n - 1) * 6;
    sub4 = (SubVtx*)0x1F800100;
    for (; n != 0; n--, w -= 6) {
        SP_W4C = w[4];
        SP_W50 = w[5];
        SP_FACE->hdr = w[0];
        fa = CLIP(SP_FACE->v[1]);
        fb = CLIP(SP_FACE->v[2]);
        fc = CLIP(SP_FACE->v[3]);
        fd = CLIP(SP_FACE->v[4]);
        if ((fd & fc & fa & fb & 0x1F) != 0) {
            continue;
        }
        if (!(SP_FACE->hdr & 4)) {
            gte_ldsxy3(SXY(SP_FACE->v[1]), SXY(SP_FACE->v[2]), SXY(SP_FACE->v[3]));
            gte_nclip();
            clip = (u8)(fd | fc | fa | fb) & 0x20;
            *(u32*)0x1F800040 = w[1];
            gte_stopz(&opz);
            gte_ldsxy1(SXY(SP_FACE->v[4]));
            if (opz < 0) {
                gte_nclip();
                *(u32*)0x1F800044 = w[2];
                SP_W48 = w[3];
                gte_stopz(&opz);
                if (opz > 0) {
                    continue;
                }
            } else {
                *(u32*)0x1F800044 = w[2];
                SP_W48 = w[3];
            }
        } else {
            *(u32*)0x1F800040 = w[1];
            *(u32*)0x1F800044 = w[2];
            SP_W48 = w[3];
            clip = (u8)(fd | fc | fa | fb) & 0x20;
        }
        a = VTX_Z(SP_FACE->v[1]);
        cz = VTX_Z(SP_FACE->v[3]);
        b = VTX_Z(SP_FACE->v[2]);
        d = VTX_Z(SP_FACE->v[4]);
        z = Max_I(Max_I(a, b), Max_I(cz, d));
        ((u8*)0x1F80003E)[0] = 0;
        ((u8*)0x1F80003E)[1] = 0;
        k = Otz_FromZ(z);
        if (clip != 0) {
            for (j = 0; j < 4; j++) {
                Sub_Light(&sub4[j], SP_FACE->v[j + 1], 1);
                sub4[j].uv = (u16)((u32*)0x1F800040)[j];
            }
            *(u32*)0x1F800170 = SP_W48 >> 16;
            *(u32*)0x1F800034 = *(u32*)0x1F800040 & 0xFFFF0000;
            *(u32*)0x1F800038 = *(u32*)0x1F800044 & 0xFFFF0000;
            SUB_BEGIN(k);
            func_80069784(4, 0x3020100, 5 - (((u16*)0x1F80003C)[1] & 0xF));
            SUB_END(k);
        } else {
            if (SP_PRIM + 15 >= (u32*)gPrimEnd) {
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
            SP_PRIM = p + 15;
            p[14] = 0xE2000000;
            p[12] = SXY(SP_W50 & 0xFFFF);
            D_800CCE2C[k] = (u32)p;
        }
    }
    gDisp->primNext = (u8*)SP_PRIM;
}
#undef gte_ldsxy3
#undef gte_ldsxy1
#undef gte_nclip
#undef gte_stopz
#undef gte_llv0bk
#undef SP_FACE
#undef SP_W48
#undef SP_W4C
#undef SP_W50
#undef SP_PRIM
#undef SP_LAST
#undef SXY
#undef VCOL
#undef VTX_Z
#undef CLIP
#undef SUB_BEGIN
#undef SUB_END
