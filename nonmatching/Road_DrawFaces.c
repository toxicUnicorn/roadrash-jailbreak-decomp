// Road_DrawFaces (G): 370 structural differences (2026-10-29, from Ghidra) — a first sketch; one of the family of
// functions that work through the scratchpad. The far face (z ≥ 0x1000) goes first; in the original it writes through a
// pointer to 0x1F800020 taken from the stack (looks like an inlined function with a u32** parameter — close to
// Prim_AddGT4), while the near one goes through `lui $at` (symbol D_1F800020).
// Stack frame arrays: idx[4] at 0x10, subdivision vertices v[18] (0x20 each) at 0x20; strip counters and masks are on
// the stack at 0x260..0x284.
// Road_DrawFaces (G): 370 структурних розбіжностей (2026-10-29, з Ghidra) — перший нарис; одна із сімейства функцій, що
// працюють через scratchpad. Далека грань (z ≥ 0x1000) іде першою; в оригіналі вона пише через вказівник на 0x1F800020,
// узятий зі стека (схоже на вбудовану функцію з параметром u32** — близьку до Prim_AddGT4), а близька — через `lui $at`
// (символ D_1F800020).
// Масиви в кадрі стека: idx[4] на 0x10, вершини поділу v[18] (по 0x20) на 0x20; лічильники й маски смуг — на стеку за
// зміщеннями 0x260..0x284.
extern u32* gFaceOt;
extern u8* gModelVerts;
extern u8* gFaceVerts;
extern u32* D_1F800020;
extern u32* D_1F800028;
extern u32 D_1F800034;
extern u32 D_1F800038;
extern u32 gLaneTexBits[];
extern u32 gLaneMarkBits[];
extern u8 gRoadRowByDepth[];
extern s32 gLaneCounts[];
extern u16 gRoadUvs[];
extern u16 gPalClutIds[];
extern u16 gRoadTpage;
extern u32 gRoadMarkColors[];

#define gte_llv0bk() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A4A2012")


// Face in scratchpad (0x1F80003C): header (bits 0..3 of word 2 — strip kind), uv and vertex indices
// Грань у scratchpad (0x1F80003C): заголовок (біти 0..3 слова 2 — вид смуг), uv і номери вершин

#define SP_R ((SpRoad*)0x1F80003C)
#define SXY(v) (((u32*)gVertSxy)[v])
#define VCOL(v) gFadeTables[*(u8*)(gFaceVerts + (v) * 8 + 6)]
#define VTX_Z(i) (*(s32*)(gVertCam + (i) * 16 + 8))
// Increment along the strip (0x1F800054, 16 bytes each) and of the shade (0x1F800074)
// Приріст уздовж смуги (0x1F800054, по 16 байтів) і відтінку (0x1F800074)
#define SP_DV ((s32(*)[4])0x1F800054)
#define SP_DS ((s16*)0x1F800074)

// Clip flags of the new subdivision vertex p (depth, screen bounds), as in func_80069784
// Прапорці відсікання нової вершини поділу p (глибина, межі екрана), як у func_80069784

// Road markings (a strip of colour col between subdivision vertices 0x1F800100..): a far strip (z ≥ 0x640) is one
// POLY_F4, a near one is subdivided by Quad_Subdivide
// Розмітка (смуга кольору col між вершинами поділу 0x1F800100..): далека смуга (z ≥ 0x640) — один POLY_F4, близьку
// ділить Quad_Subdivide

// Draws the road surface of face group g of model ob: a far face (z ≥ 0x1000) is a single POLY_GT4, a near one is split
// lengthwise into strips (their count is the top 4 bits of gLaneMarkBits[kind]). Lights the vertices (llv0bk), draws the
// markings (gRoadMarkColors) and the textured strips via func_80069CF0 with uv and clut from gRoadUvs / gPalClutIds
// Малює дорожнє покриття групи граней g моделі ob: далека грань (z ≥ 0x1000) — один POLY_GT4, близьку ділить уздовж на
// смуги (їх кількість — старші 4 біти gLaneMarkBits[вид]). Освітлює вершини (llv0bk), малює розмітку (gRoadMarkColors) і
// текстуровані смуги через func_80069CF0 з uv і clut з gRoadUvs / gPalClutIds
void Road_DrawFaces(u8* ob, s32 g) {
    u8** o = (u8**)ob;
    s32 idx[4];
    SubVtx v[18];
    s32 n;
    u32* w;
    s32 i;
    s32 j;
    s32 z;
    s32 k;
    u32 lanes;
    u32 bits;
    u32 marks;
    s32 tex;
    s32 row;
    s32 otz;
    u32 sh;
    u32 col;
    s32 one;
    SubVtx* p;
    SubVtx* q;
    u16* uv;
    u16 c;

    n = *(s32*)(*(u8**)(*o + 0x28) + g * 12 + 8);
    gFaceOt = *(u32**)((u8*)gDisp + 0x108);
    D_1F800020 = (u32*)gDisp->primNext;
    gFaceVerts = *(u8**)(*o + 0x34) + 4;
    gModelVerts = *(u8**)(*o + 0x34) + 4;
    w = (u32*)(*(u8**)(*o + 0x3C) + *(s32*)(*(u8**)(*o + 0x28) + g * 12));
    one = 1;
    for (; n != 0; n--, w += 6) {
        for (i = 0; i < 6; i++) {
            ((u32*)SP_R)[i] = w[i];
        }
        z = VTX_Z(SP_R->v[0]);
        k = VTX_Z(SP_R->v[2]);
        j = VTX_Z(SP_R->v[1]);
        i = VTX_Z(SP_R->v[3]);
        z = Max_I(Max_I(z, j), Max_I(k, i));
        if (z >= 0x1000) {
            c = *(u16*)((u8*)gPalClutIds + (SP_R->lanes >> 1 & 0x18));
            *(u16*)0x1F800046 = gRoadTpage;
            *(u16*)0x1F800042 = c;
            if (D_1F800020 + 13 >= (u32*)gPrimEnd) {
                D_1F800020 = PrimBuf_Alloc(D_1F800020, 0x34);
            }
            k = Otz_FromZ(z);
            *D_1F800020 = gFaceOt[k] | 0x0C000000;
            p = (SubVtx*)D_1F800020;
            D_1F800020[1] = VCOL(SP_R->v[0]) | 0x3C000000;
            D_1F800020[3] = SP_R->uv0;
            D_1F800020[2] = SXY(SP_R->v[0]);
            D_1F800020[4] = VCOL(SP_R->v[1]);
            D_1F800020[6] = SP_R->uv1;
            D_1F800020[5] = SXY(SP_R->v[1]);
            D_1F800020[7] = VCOL(SP_R->v[3]);
            D_1F800020[8] = SXY(SP_R->v[3]);
            D_1F800020[9] = SP_R->uv3;
            D_1F800020[10] = VCOL(SP_R->v[2]);
            D_1F800020[12] = SP_R->uv2;
            D_1F800020[11] = SXY(SP_R->v[2]);
            gFaceOt[k] = (u32)p;
            D_1F800020 += 13;
        } else {
            memset(idx, 0, 0x10);
            idx[3] = one;
            k = (SP_R->lanes & 0xF) * 4;
            tex = (SP_R->lanes >> 2) & 0xC;
            marks = *(u32*)((u8*)gLaneMarkBits + k);
            lanes = marks >> 28;
            row = gRoadRowByDepth[ABS(z) / 512];
            bits = *(u32*)((u8*)gLaneTexBits + k);
            otz = Otz_FromZ(z);
            idx[1] = lanes * 2;
            idx[2] = lanes * 2 + 1;
            for (i = 0; i < 4; i++) {
                p = &v[idx[i]];
                gte_ldv0(gModelVerts + SP_R->v[i] * 8);
                gte_llv0bk();
                gte_stlvnl(p);
                p->z <<= 8;
                p->x <<= 8;
                p->y <<= 8;
                gte_ldtr(p->x >> 5, p->y >> 5, p->z >> 5);
                gte_rtps_b();
                gte_stsxy(&p->sxy);
                c = *(u8*)(gFaceVerts + SP_R->v[i] * 8 + 6);
                p->shade = c;
                p->c.rgb = (p->c.rgb & 0xFF000000) | (gFadeTables[c] & 0xFFFFFF);
                z = p->z;
                SUB_FLAGS(p) = gVertClip[SP_R->v[i]] | (one << ((z < 0xC800) + (z < 0x32000 ? 6 : 5)));
            }
            k = gLaneCounts[lanes];
            for (i = 0; i < 2; i++) {
                p = &v[lanes * 2 + i];
                q = &v[i];
                SP_DV[i][0] = (p->x - q->x) * k >> 12;
                SP_DV[i][1] = (p->y - q->y) * k >> 12;
                SP_DV[i][2] = (p->z - q->z) * k >> 12;
                SP_DS[i] = (p->shade - q->shade) * k >> 12;
            }
            for (j = 2; j < (s32)(lanes * 2); j += 2) {
                for (i = 0; i < 2; i++) {
                    q = &v[j + i - 2];
                    p = &v[j + i];
                    p->x = q->x + SP_DV[i][0];
                    p->y = q->y + SP_DV[i][1];
                    p->z = q->z + SP_DV[i][2];
                    gte_ldtr(p->x >> 5, p->y >> 5, p->z >> 5);
                    gte_rtps_b();
                    gte_stsxy(&p->sxy);
                    p->shade = q->shade + SP_DS[i];
                    p->c.rgb = (p->c.rgb & 0xFF000000) | (gFadeTables[p->shade & 0xFF] & 0xFFFFFF);
                    Sub_Flags(p, one);
                }
            }
            D_1F800028 = (u32*)gFaceOt[otz];
            sh = 0;
            for (j = 0; j < (s32)(lanes * 2); j += 2, sh += 4) {
                col = (marks >> sh) & 3;
                if (col != 0) {
                    col = gRoadMarkColors[col];
                    for (i = 0; i < 2; i++) {
                        q = &v[j + i];
                        SUB_VTX[i].x = q->x + (SP_DV[i][0] >> 6);
                        SUB_VTX[i].y = q->y + (SP_DV[i][1] >> 6);
                        SUB_VTX[i].z = q->z + (SP_DV[i][2] >> 6);
                        SUB_VTX[i + 2].x = SUB_VTX[i].x + (SP_DV[i][0] >> 5);
                        SUB_VTX[i + 2].y = SUB_VTX[i].y + (SP_DV[i][1] >> 5);
                        SUB_VTX[i + 2].z = SUB_VTX[i].z + (SP_DV[i][2] >> 5);
                    }
                    for (i = 0; i < 4; i++) {
                        p = &SUB_VTX[i];
                        gte_ldtr(p->x >> 5, p->y >> 5, p->z >> 5);
                        gte_rtps_b();
                        gte_stsxy(&p->sxy);
                        Sub_Flags(p, one);
                    }
                    Road_Mark(z, col);
                }
                col = (marks >> (sh + 2)) & 3;
                if (col != 0) {
                    col = gRoadMarkColors[col];
                    for (i = 0; i < 2; i++) {
                        q = &v[j + i + 2];
                        SUB_VTX[i + 2].x = q->x - (SP_DV[i][0] >> 6);
                        SUB_VTX[i + 2].y = q->y - (SP_DV[i][1] >> 6);
                        SUB_VTX[i + 2].z = q->z - (SP_DV[i][2] >> 6);
                        SUB_VTX[i].x = SUB_VTX[i + 2].x - (SP_DV[i][0] >> 5);
                        SUB_VTX[i].y = SUB_VTX[i + 2].y - (SP_DV[i][1] >> 5);
                        SUB_VTX[i].z = SUB_VTX[i + 2].z - (SP_DV[i][2] >> 5);
                    }
                    for (i = 0; i < 4; i++) {
                        p = &SUB_VTX[i];
                        gte_ldtr(p->x >> 5, p->y >> 5, p->z >> 5);
                        gte_rtps_b();
                        gte_stsxy(&p->sxy);
                        Sub_Flags(p, one);
                    }
                    Road_Mark(z, col);
                }
            }
            sh = 0;
            for (j = 0; j < (s32)(lanes * 2); j += 2, sh += 5) {
                c = gPalClutIds[((bits >> (sh + 2)) & 3) + tex + 1];
                uv = &gRoadUvs[(((bits >> sh) & 3) * 2 + row) * 8];
                for (i = 0; i < 4; i++) {
                    SUB_VTX[i] = v[j + i];
                    SUB_VTX[i].uv = *uv;
                    uv += 2;
                }
                D_1F800034 = c << 16;
                D_1F800038 = gRoadTpage << 16;
                func_80069CF0(4, 0x1030200, 5);
            }
            gFaceOt[otz] = (u32)D_1F800028;
        }
    }
    gDisp->primNext = (u8*)D_1F800020;
}
#undef gte_llv0bk
#undef SP_R
#undef SXY
#undef VCOL
#undef VTX_Z
#undef SP_DV
#undef SP_DS
