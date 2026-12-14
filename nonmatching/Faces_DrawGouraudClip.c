// Faces_DrawGouraudClip (G): 655 structural mismatches (2026-10-29) — a rough sketch based on the Faces_DrawGouraud
// draft (the same Gouraud face rendering, plus clipping by gVertClip and subdivision of near faces — flag bit 0x20 —
// via func_8006929C/func_80069784, wrapped in two DR_TPAGE). Quads are walked from the end. Frame 0x48: opz 0x10, two
// separate pointers to 0x1F800100 (0x14 — for triangles, 0x18 — for quads).
// Faces_DrawGouraudClip (G): 655 структурних розбіжностей (2026-10-29) — грубий нарис на основі чернетки
// Faces_DrawGouraud (той самий гуро-рендер граней, плюс відсікання за gVertClip і поділ близьких граней — біт 0x20
// прапорців — через func_8006929C/func_80069784, обгорнутий двома DR_TPAGE). Чотирикутники обходяться з кінця. Кадр
// 0x48: opz 0x10, два окремі вказівники на 0x1F800100 (0x14 — для трикутників, 0x18 — для чотирикутників).
// Gouraud faces of group i of model o with clipping at the screen edges (gVertClip) and subdivision of near (bit 0x20)
// faces: triangles via func_8006929C, quads (in reverse order) via func_80069784, the rest — POLY_GT3/GT4
// Гуро-грані групи i моделі o з відсіканням за краями екрана (gVertClip) і поділом близьких (біт 0x20) граней:
// трикутники через func_8006929C, чотирикутники (у зворотному порядку) через func_80069784, решта — POLY_GT3/GT4
void Faces_DrawGouraudClip(u8* ob, s32 i) {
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
    w = (u32*)(*(u8**)(m + 0x3C) + *(s32*)(*(u8**)(m + 0x28) + i * 12));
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
        fo = fc | fa | fb;
        if (!(SP_FACE->hdr & 4) && !(((fd | fo) >> 4) & 1)) {
            gte_ldsxy3(SXY(SP_FACE->v[1]), SXY(SP_FACE->v[2]), SXY(SP_FACE->v[3]));
            gte_nclip();
            clip = (fd | fo) & 0x20;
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
