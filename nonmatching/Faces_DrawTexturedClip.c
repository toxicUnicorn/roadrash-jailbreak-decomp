// Draft (solo, 2026-10-29): 139 structural out of 564. Twin of Faces_DrawTextured with an extra vertex clip check: a
// face is skipped if all its vertices share a bit in gVertClip[v] & 0x1F. The model description m = *o is read once.
// Remaining: the frame (0x40 in the original, one more saved register), the load order at the start, the rest — as in
// Faces_DrawTextured.
// Чернетка (соло, 2026-10-29): 139 структурних з 564. Близнюк Faces_DrawTextured з додатковою перевіркою відсікання
// вершин: грань пропускається, якщо всі її вершини мають спільний біт у gVertClip[v] & 0x1F. Опис моделі m = *o
// читається один раз. Лишилися: кадр (в оригіналі 0x40, на один збережений регістр більше), порядок завантажень на
// початку, решта — як у Faces_DrawTextured.
extern u32* D_800CCE2C;
extern u8* D_800CCE34;
extern u32 D_800CC994[];

#define gte_ldsxy3(r0, r1, r2) __asm__ volatile("mtc2\t%0, $12\n\tmtc2\t%2, $14\n\tmtc2\t%1, $13" : : "r"(r0), "r"(r1), "r"(r2))
#define gte_ldsxy1(r0) __asm__ volatile("mtc2\t%0, $13" : : "r"(r0))
#define gte_nclip() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B400006")
#define gte_stopz(r0) __asm__ volatile("swc2\t$24, 0(%0)" : : "r"(r0) : "memory")

#define SP_FACE ((SpFace*)0x1F80003C)

#define VTX_Z(i) (*(s32*)(gVertCam + (i) * 16 + 8))

// Like Faces_DrawTextured, but skips faces whose vertices all share a bit in gVertClip & 0x1F. Draws face group i of
// model o (def+0x28 — groups of 12 bytes): textured triangles (POLY_FT3 + DR_TPAGE) and quads (POLY_FT4), with backface
// culling via nclip
// Як Faces_DrawTextured, але пропускає грані, усі вершини яких мають спільний біт у gVertClip & 0x1F. Малює групу
// граней i моделі o (def+0x28 — групи по 12 байтів): текстуровані трикутники (POLY_FT3 + DR_TPAGE) і чотирикутники
// (POLY_FT4), із відсіканням задніх граней через nclip
void Faces_DrawTexturedClip(u8* o, s32 i) {
    s32 opz;
    u32* w;
    s32 n;
    u32* p;
    s32 z;
    s32 a;
    s32 b;
    s32 c;
    s32 d;
    s32 k;
    u8* m;

    m = *(u8**)o;
    n = *(s32*)(*(u8**)(m + 0x28) + i * 12 + 4);
    D_800CCE2C = *(u32**)((u8*)gDisp + 0x108);
    *(u32**)0x1F800020 = (u32*)gDisp->primNext;
    w = (u32*)(*(u8**)(m + 0x38) + *(s32*)(*(u8**)(m + 0x28) + i * 12));
    D_800CCE34 = *(u8**)(m + 0x34) + 4;
    if ((u32)*(u32**)0x1F800020 + n * 0x28 >= gPrimEnd) {
        *(u32**)0x1F800020 = PrimBuf_Alloc(*(u32**)0x1F800020, n * 0x28);
    }
    for (; n != 0; n--, w += 5) {
        *(u32*)0x1F800048 = w[3];
        *(u32*)0x1F80004C = w[4];
        *(u32*)SP_FACE = w[0];
        if (gVertClip[SP_FACE->v[0]] & gVertClip[SP_FACE->v[1]] & gVertClip[SP_FACE->v[2]] & 0x1F) {
            continue;
        }
        if (!(SP_FACE->hdr & 4)) {
            gte_ldsxy3(((u32*)gVertSxy)[SP_FACE->v[0]], ((u32*)gVertSxy)[SP_FACE->v[1]], ((u32*)gVertSxy)[SP_FACE->v[2]]);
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
        **(u32**)0x1F800020 = D_800CCE2C[k] | 0x09000000;
        p = *(u32**)0x1F800020;
        p[1] = D_800CC994[(SP_FACE->hdr & 0xFF) >> 3];
        p[2] = D_800D4CA8[*(u8*)0x1F80003E] | 0x24000000;
        p[4] = *(u32*)0x1F800040;
        p[3] = ((u32*)gVertSxy)[SP_FACE->v[0]];
        p[6] = *(u32*)0x1F800044;
        p[5] = ((u32*)gVertSxy)[SP_FACE->v[1]];
        *(u32**)0x1F800020 = p + 10;
        p[8] = *(u16*)0x1F800048;
        p[9] = 0xE2000000;
        p[7] = ((u32*)gVertSxy)[SP_FACE->v[2]];
        D_800CCE2C[k] = (u32)p;
    }
    n = *(s32*)(*(u8**)(*(u8**)o + 0x28) + i * 12 + 8);
    if ((u32)*(u32**)0x1F800020 + n * 0x30 >= gPrimEnd) {
        *(u32**)0x1F800020 = PrimBuf_Alloc(*(u32**)0x1F800020, n * 0x30);
    }
    for (; n != 0; n--, w += 6) {
        *(u32*)0x1F80004C = w[4];
        *(u32*)0x1F800050 = w[5];
        *(u32*)SP_FACE = w[0];
        if (gVertClip[SP_FACE->v[1]] & gVertClip[SP_FACE->v[2]] & gVertClip[SP_FACE->v[3]] & gVertClip[SP_FACE->v[4]] &
            0x1F) {
            continue;
        }
        if (!(SP_FACE->hdr & 4)) {
            gte_ldsxy3(((u32*)gVertSxy)[SP_FACE->v[1]], ((u32*)gVertSxy)[SP_FACE->v[2]], ((u32*)gVertSxy)[SP_FACE->v[3]]);
            *(u32*)0x1F800040 = w[1];
            gte_nclip();
            *(u32*)0x1F800044 = w[2];
            gte_stopz(&opz);
            gte_ldsxy1(((u32*)gVertSxy)[SP_FACE->v[4]]);
            if (opz < 0) {
                gte_nclip();
                *(u32*)0x1F800048 = w[3];
                gte_stopz(&opz);
                if (opz > 0) {
                    continue;
                }
            } else {
                *(u32*)0x1F800048 = w[3];
            }
        } else {
            *(u32*)0x1F800040 = w[1];
            *(u32*)0x1F800044 = w[2];
            *(u32*)0x1F800048 = w[3];
        }
        a = VTX_Z(SP_FACE->v[1]);
        c = VTX_Z(SP_FACE->v[3]);
        b = VTX_Z(SP_FACE->v[2]);
        d = VTX_Z(SP_FACE->v[4]);
        z = Max_I(Max_I(a, b), Max_I(c, d));
        k = Otz_FromZ(z);
        **(u32**)0x1F800020 = D_800CCE2C[k] | 0x0B000000;
        p = *(u32**)0x1F800020;
        p[1] = D_800CC994[(SP_FACE->hdr & 0xFF) >> 3];
        p[2] = D_800D4CA8[*(u8*)0x1F80003E] | 0x2C000000;
        p[4] = *(u32*)0x1F800040;
        p[3] = ((u32*)gVertSxy)[SP_FACE->v[1]];
        p[6] = *(u32*)0x1F800044;
        p[5] = ((u32*)gVertSxy)[SP_FACE->v[2]];
        p[8] = *(u16*)0x1F80004A;
        p[7] = ((u32*)gVertSxy)[SP_FACE->v[4]];
        p[10] = *(u16*)0x1F800048;
        p[9] = ((u32*)gVertSxy)[SP_FACE->v[3]];
        p[11] = 0xE2000000;
        *(u32**)0x1F800020 = p + 12;
        D_800CCE2C[k] = (u32)p;
    }
    gDisp->primNext = (u8*)*(u32**)0x1F800020;
}
#undef gte_ldsxy3
#undef gte_ldsxy1
#undef gte_nclip
#undef gte_stopz
#undef VTX_Z
