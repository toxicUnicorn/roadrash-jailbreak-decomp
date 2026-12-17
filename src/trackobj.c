#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "modelvar.h"
#include "inline_c.h"
#include "trackobj.h"

#ifdef NON_MATCHING
// Draft of TrackObj_Draw (trackobj, 832 instructions): control flow and calls are reproduced, length 831, but 132
// mismatch blocks — mostly register allocation in the polygon loop: the original has a frame of 0x88 (kind and fl on
// the stack at 0x40/0x44, the polygon cursor at 0x5C, part at 0x50), ours is 0x78. Fields ModelDef 0x2C/0x30, TrackObj
// 0x34/0x4A/0x228 and the polygon format (0x14 bytes: w0 — uv1 and flags (bit 31 — no culling, bit 29 — quad, bit 23 —
// second texture set), +4 uv0, +6 palette index, +8/+A uv3/uv2, +C..+12 vertices) are still unnamed. Vertex order in
// the primitives: 0, 1, 3, 2. The function comes first in the TU, so the prototypes of the functions it calls are
// declared right below
// Чернетка TrackObj_Draw (trackobj, 832 інструкції): потік керування й виклики відтворено, довжина 831, але 132 блоки
// розбіжностей — здебільшого розподіл регістрів у циклі полігонів: оригінал має кадр 0x88 (kind і fl на стеку
// 0x40/0x44, курсор полігонів на 0x5C, part — на 0x50), у нас 0x78. Поля ModelDef 0x2C/0x30, TrackObj 0x34/0x4A/0x228 і
// формат полігона (0x14 байт: w0 — uv1 і прапорці (біт 31 — без відсікання, біт 29 — чотирикутник, біт 23 — другий
// набір текстур), +4 uv0, +6 індекс палітри, +8/+A uv3/uv2, +C..+12 вершини) ще без назв. Порядок вершин у примітивах:
// 0, 1, 3, 2. Функція стоїть на початку TU, тож прототипи функцій, які вона викликає, оголошено одразу нижче
extern TexGrid D_80053254[][22];
void Model_DrawVertSprite(TrackObj* o);
void ObjNode_UpdatePointAll(TrackObj* o);

// Screen coordinates of three vertices in SXY0..SXY2 (store order 0, 2, 1)
// Екранні координати трьох вершин у SXY0..SXY2 (порядок запису 0, 2, 1)
#ifndef PC_PORT
#define gte_ldsxy3(r0, r1, r2) __asm__ volatile("mtc2\t%0, $12\n\tmtc2\t%2, $14\n\tmtc2\t%1, $13" : : "r"(r0), "r"(r1), "r"(r2))
#define gte_nclip() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B400006")
#define gte_stopz(r0) __asm__ volatile("swc2\t$24, 0(%0)" : : "r"(r0) : "memory")
#endif // PC_PORT
extern u8* P32 D_8005B348;
void TrackObj_DrawShadow(TrackObj* o, s32 k, s32* a, s16* b);
void Obj_DrawShadowQuad(TrackObj* o, s32 b, s32* pos, s16* n);
void Model_DrawMidSprite(TrackObj* o);

// Field at a raw offset (parts of structures that are not named yet)
// Поле за сирим зміщенням (ділянки структур, що ще не мають назв)
#define FLD(p, T, off) (*(T*)((u8*)(p) + (off)))
#define FLDP(p, T, off) (*(T P32*)((u8*)(p) + (off))) // a pointer field (T is a pointer type) / поле-покажчик (T — тип покажчика)

// Scratchpad tables for recomputing depth and colours (see Model_DrawVertSprite)
// Таблиці scratchpad для перерахунку глибини й кольорів (див. Model_DrawVertSprite)
#define SPAD_CLUT ((u32*)0x1F8000A0) // palette words for the polygon's +6 field / слова палітр для поля +6 полігона
#define SPAD_COL ((u32*)0x1F800020) // lighting colours / кольори освітлення
#define SPAD_LIT ((u8*)0x1F800140) // vertex lighting level / рівень освітлення вершини

// Depth z to a cell index of the ot table (parameters in the scratchpad, as in Prim_AddFT4)
// Глибина z у номер комірки таблиці ot (параметри в scratchpad, як у Prim_AddFT4)
static inline s32 Otz_FromZ(s32 z) {
    s32 sh;
    s32 i;

    if (*(s32*)0x1F800004 < 0x1000) {
        sh = *(s32*)0x1F800000 + ((s8*)0x1F800018)[(z >> 11 > 0) + (z >> 12 > 0)];
        i = CLAMP0(sh, 3);
        z -= ((u16*)0x1F800006)[i] + *(s32*)0x1F800004;
        z = ((u16*)0x1F80000E)[i] + (z >> sh);
    } else {
        z -= *(s32*)0x1F800004;
        z >>= *(s32*)0x1F800000;
    }
    return CLAMP0(z, *(s32*)0x1F80001C);
}

// Lighting colour of vertex v for Gouraud primitives
// Колір освітлення вершини v для гуро-примітивів
#define VTX_COL(lit, v) (SPAD_COL[SPAD_LIT[(lit)[v]] >> *(s32*)0x1F80020C])

// Draws the model of object o for player k: first the auxiliary parts by kind (def->unkE bits 3..6), then prepares
// palettes in the scratchpad (texture set gModelVars[o->0x4A]) and for each bone outputs the mesh polygons: textured
// triangles and quads, with back-face culling (nclip) and culling of vertices behind the screen; with a lighting table
// (def->0x30) — the Gouraud variants. At the end — the shadow (TrackObj_DrawShadow for one player, otherwise
// Obj_DrawShadowQuad)
// Checked against asm 2026-12-14: the logic matches (block by block, including the polygon loop: vertex indices, z and
// otz, nclip, culling, all four primitive kinds — FT4/GT4/FT3/GT3 — word by word, palettes in the scratchpad).
// Малює модель об'єкта o для гравця k: спершу допоміжні частини за видом (def->unkE біти 3..6), потім готує в
// scratchpad палітри (набір текстур gModelVars[o->0x4A]) і для кожної кістки виводить полігони сітки: трикутники й
// чотирикутники з текстурою, з відсіканням задніх граней (nclip) і вершин за екраном; із таблицею освітлення
// (def->0x30) — гуро-варіанти. Наприкінці — тінь (TrackObj_DrawShadow для одного гравця, інакше Obj_DrawShadowQuad)
// Звірено з asm 2026-12-14: логіка збігається (поблоково, разом із циклом полігонів: індекси вершин, z і otz, nclip,
// відсікання, усі чотири види примітивів — FT4/GT4/FT3/GT3 — слово за словом, палітри в scratchpad).
void TrackObj_Draw(TrackObj* o, s32 k) {
    u32 clt[2];
    u32 tpg[2];
    s32 depth;
    s32 sh;
    u8* zt;
    Bone* bone;
    s32 kind;
    u32 fl;
    s32 lit;
    u32 col;
    s32 part;
    u32* polys;
    u16* ext;
    Point16* pts;
    u32* p;
    u32* ot;
    u8* tex;
    u8* r;
    u16* poly;
    u32 tpage;
    u32 clut;
    u32 w;
    u32 a;
    u32 b;
    u32* p0;
    u32* p1;
    u32* p2;
    u32* p3;
    s32 n;
    s32 i;
    s32 idx;
    s32 d;
    s32 z;
    s32 otz;
    u32 base;
    u32 wd;
    s32 c;
    s32 res;
    s32* posA;
    s16* posB;

    kind = (o->def->unkE & 0x78) >> 3;
    fl = o->flags;
    ext = NULL;
    if (FLD(o->def, s32, 0x30) != 0) {
        ext = (u16*)(u32)(FLD(o->def, s32, 0x30) + 4);
    }
    if (kind == 5 && o->unk8 >= 6) {
        r = FLDP(o, u8*, 0x34);
        if (D_8005AD4C[r[0x239]].recs[r[0x23E + r[0x23A]]].c != 0 &&
            FLD(FLDP(r, u8*, 0x21C), s32, 0x10) >= 9) {
            Model_DrawVertSprite(o);
        }
    }
    if (o->unk49 != -1 &&
        (o->unk8 < 2 || gTrackObjNodes[o->unk49].kind == 5 || gTrackObjNodes[o->unk49].kind == 6)) {
        ObjNode_UpdatePointAll(o);
    }
    if (kind == 2 && ((fl >> 18) & 1) && o->unk8 == 0) {
        Model_DrawMidSprite(o);
    }
    tex = (u8*)&gModelVars[FLD(o, s16, 0x4A)];
    if ((fl >> 10) & 1) {
        if (!((fl >> 11) & 1)) {
            idx = fl >> 12;
            idx &= 0x3F;
        } else {
            d = 0;
            if (kind == 2) {
                d = -1;
            }
            if ((u32)(o->unkB4 - 9) < 9) {
                idx = d * 2 + 0x2D;
            } else {
                idx = 0x2C + d;
            }
        }
        *SPAD_CLUT = ((0x1FF - idx / 3) << 6 |
                      (D_80053254[gGameState->numPlayers - 1][14].x +
                       idx % D_80053254[gGameState->numPlayers - 1][14].cols * D_80053254[gGameState->numPlayers - 1][14].w +
                       0x280) >> 4)
                     << 16;
        tpage = *(u16*)(tex + 8) << 16;
        clut = tex[2] | (tex[3] << 8);
        if (kind == 2) {
            tpg[0] = tpage;
            clt[0] = clut;
            clt[1] = 0;
            tpg[1] = *(u16*)(D_8005B348 + 8) << 16;
        }
    } else {
        wd = *(u16*)(tex + 4);
        base = *(u16*)(tex + 6);
        for (i = 0; i < 40; i++) {
            SPAD_CLUT[i] = (((wd >> 4) & 0x1FF) - (i >> (wd & 3))) << 6 | (base + ((i & ((wd >> 2) & 3)) << 4)) >> 4;
            SPAD_CLUT[i] <<= 16;
        }
        tpage = *(u16*)(tex + 8) << 16;
        clut = tex[2] | (tex[3] << 8);
    }
    *(s32*)0x1F80020C = ((fl >> 5) & 3) ? !((fl >> 11) & 1) : 0;
    lit = 0;
    if (!(gGameState->raceMode & 0x10) && ext != NULL) {
        lit = !((fl >> 11) & 1);
    }
    if (kind == 3) {
        c = (gSceneLight.shade + 8) >> *(s32*)0x1F80020C;
    } else {
        c = gSceneLight.shade >> *(s32*)0x1F80020C;
    }
    sh = o->def->unkE >> 12;
    col = SPAD_COL[c];
    bone = o->bones;
    pts = gVertSxy;
    p = (u32*)gDisp->primNext;
    ot = gDisp->ot;
    for (part = 0; part < o->def->numBones; part++, bone++) {
        polys = FLDP(bone->part, u32*, 0x14);
        n = polys[0];
        if ((u32)p + n * 0x34 >= gPrimEnd) {
            p = PrimBuf_Alloc(p, n * 0x34);
        }
        for (poly = (u16*)(polys + 1); n != 0; n--, poly += 10) {
            w = *(u32*)poly;
            if (kind == 2) {
                clut = clt[(w >> 23) & 1];
                tpage = tpg[(w >> 23) & 1];
            }
            a = *(u32*)(poly + 6);
            b = *(u32*)(poly + 8);
            p0 = (u32*)&pts[a & 0xFFFF];
            p1 = (u32*)&pts[a >> 16];
            p2 = (u32*)&pts[b & 0xFFFF];
            p3 = (u32*)&pts[b >> 16];
            z = (*(s32*)(gVertCam + (a & 0xFFFF) * 16 + 8) + *(s32*)(gVertCam + (a >> 16) * 16 + 8) +
                 *(s32*)(gVertCam + (b & 0xFFFF) * 16 + 8) * 2) >> (sh + 2);
            otz = Otz_FromZ(z);
            if ((s32)w >= 0) {
                gte_ldsxy3(*p0, *p1, *p2);
                gte_nclip();
                gte_stopz(&res);
                if (res < 0) {
                    continue;
                }
            }
            if (w & 0x20000000) {
                if (gVertClip[poly[6]] & gVertClip[poly[7]] & gVertClip[poly[8]] & gVertClip[poly[9]] & 0xF) {
                    continue;
                }
                if (!lit) {
                    p[0] = ot[otz] | 0x09000000;
                    ot[otz] = (u32)p;
                    p[1] = col | 0x2C000000;
                    p[2] = *p0;
                    PREC_COPY(&p[2], p0);
                    p[4] = *p1;
                    PREC_COPY(&p[4], p1);
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[5] = ((w & 0xFFFF) + clut) | tpage;
                    p[6] = *p3;
                    PREC_COPY(&p[6], p3);
                    ((u16*)p)[0xE] = poly[5] + clut;
                    p[8] = *p2;
                    PREC_COPY(&p[8], p2);
                    ((u16*)p)[0x12] = poly[4] + clut;
                    p += 10;
                } else {
                    p[0] = ot[otz] | 0x0C000000;
                    ot[otz] = (u32)p;
                    p[1] = VTX_COL(ext, poly[6]) | 0x3C000000;
                    p[4] = VTX_COL(ext, poly[7]);
                    p[7] = VTX_COL(ext, poly[9]);
                    p[10] = VTX_COL(ext, poly[8]);
                    p[2] = *p0;
                    PREC_COPY(&p[2], p0);
                    p[5] = *p1;
                    PREC_COPY(&p[5], p1);
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[6] = ((w & 0xFFFF) + clut) | tpage;
                    p[8] = *p3;
                    PREC_COPY(&p[8], p3);
                    ((u16*)p)[0x12] = poly[5] + clut;
                    p[11] = *p2;
                    PREC_COPY(&p[11], p2);
                    ((u16*)p)[0x18] = poly[4] + clut;
                    p += 13;
                }
            } else {
                if (gVertClip[poly[6]] & gVertClip[poly[7]] & gVertClip[poly[8]] & 0xF) {
                    continue;
                }
                if (!lit) {
                    p[0] = ot[otz] | 0x07000000;
                    ot[otz] = (u32)p;
                    p[1] = col | 0x24000000;
                    p[2] = *p0;
                    PREC_COPY(&p[2], p0);
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[4] = *p1;
                    PREC_COPY(&p[4], p1);
                    p[5] = ((w & 0xFFFF) + clut) | tpage;
                    p[6] = *p2;
                    PREC_COPY(&p[6], p2);
                    ((u16*)p)[0xE] = poly[4] + clut;
                    p += 8;
                } else {
                    p[0] = ot[otz] | 0x09000000;
                    ot[otz] = (u32)p;
                    p[1] = VTX_COL(ext, poly[6]) | 0x34000000;
                    p[4] = VTX_COL(ext, poly[7]);
                    p[7] = VTX_COL(ext, poly[8]);
                    p[2] = *p0;
                    PREC_COPY(&p[2], p0);
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[5] = *p1;
                    PREC_COPY(&p[5], p1);
                    p[6] = ((w & 0xFFFF) + clut) | tpage;
                    p[8] = *p2;
                    PREC_COPY(&p[8], p2);
                    ((u16*)p)[0x12] = poly[4] + clut;
                    p += 10;
                }
            }
        }
    }
    gDisp->primNext = (u8*)p;
    if ((fl >> 7) & 1) {
        r = FLDP(o, u8*, 0x34);
        if (r != NULL) {
            posA = (s32*)(r + 0x1F8);
            posB = (s16*)(r + 0x20A);
        } else {
            posB = (s16*)((u8*)o + 0x20A);
            if (kind == 3 || ((kind == 1 || kind == 4) && !(FLD(o, u32, 0x228) & 0x40000000))) {
                posA = o->pos;
            } else {
                posA = (s32*)((u8*)o + 0x1F8);
            }
        }
        if (gGameState->numPlayers == 1) {
            TrackObj_DrawShadow(o, k, posA, posB);
        } else {
            Obj_DrawShadowQuad(o, k, posA, posB);
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/trackobj", TrackObj_Draw);
#endif

#ifdef NON_MATCHING
// Draft of TrackObj_DrawShadow (trackobj, 673 instructions): control flow, calls and GTE are reproduced, length 672, 54
// mismatch blocks. D_8005B528 is defined here (like D_8005B530 in trackobj.c), so it is addressed via $gp, as in the
// original. Remaining: frame 0xC8 versus our 0xD0 and the allocation of s registers (pos is in s2 in the original); the
// intermediate products a·l are computed in a different order in the original (s2/s3/s1).
// gte_DotLR — a row of the GTE colour matrix (control registers 16, 17) and MVMVA (0x4A45E012) for the dot product
// Field at a raw offset (parts of structures that are not named yet)
// Чернетка TrackObj_DrawShadow (trackobj, 673 інструкції): потік керування, виклики й GTE відтворено, довжина 672, 54
// блоки розбіжностей. D_8005B528 визначено тут (як D_8005B530 у trackobj.c), тож адресовано її через $gp, як в
// оригіналі.
// Лишилося: кадр 0xC8 проти нашого 0xD0 і розподіл s-регістрів (pos в оригіналі в s2); проміжні добутки a·l в оригіналі
// рахуються в іншому порядку (s2/s3/s1).
// gte_DotLR — рядок матриці кольорів GTE (керівні регістри 16, 17) і MVMVA (0x4A45E012) для скалярного добутку
// Поле за сирим зміщенням (ділянки структур, що ще не мають назв)
#define FLD(p, T, off) (*(T*)((u8*)(p) + (off)))
#define FLDP(p, T, off) (*(T P32*)((u8*)(p) + (off))) // a pointer field (T is a pointer type) / поле-покажчик (T — тип покажчика)

extern s32 D_800CCDA0;
extern s32 D_800CCD78; // frame for which D_800D7FA8 has already been computed / кадр, для якого вже пораховано D_800D7FA8
extern Mat D_800D7FA8; // shadow projection onto the plane (in camera space) / проєкція тіні на площину (у просторі камери)
s32 D_8005B528; // 2^31 / (n·l) — shadow scale / 2^31 / (n·l) — масштаб тіні
s32 Vec3S_Normalize(s16* v);

// Dot product b·a through the GTE colour matrix (row L1 = b, IR = a), >> 8
// Скалярний добуток b·a через матрицю кольорів GTE (рядок L1 = b, IR = a), >> 8
#ifndef PC_PORT
#define gte_DotLR(a, b, out)                                                                          \
    __asm__ volatile("lh\t$12, 0(%0)\n\tlh\t$13, 2(%0)\n\tlh\t$14, 4(%0)\n\tmtc2\t$12, $9\n\t"            \
                     "mtc2\t$13, $10\n\tmtc2\t$14, $11\n\tlhu\t$12, 0(%1)\n\tlhu\t$13, 2(%1)\n\t"           \
                     "lh\t$14, 4(%1)\n\tsll\t$13, $13, 16\n\tor\t$12, $12, $13\n\t.word\t0x48CC8000\n\t"   \
                     ".word\t0x48CE8800\n\tnop\n\tnop\n\t.word\t0x4A45E012\n\tmfc2\t$12, $25\n\tnop\n\t" \
                     "sra\t$12, $12, 8\n\tsw\t$12, 0(%2)"                                                   \
                     :                                                                               \
                     : "r"(a), "r"(b), "r"(out)                                                      \
                     : "$12", "$13", "$14", "memory")
#endif // PC_PORT

static inline s32 Fix16_MulInl(s32 a, s32 b) {
    return ((s64)a * b) >> 16;
}

// Shadow of object o for one player (camera k) on the plane with normal n through point pos: once per frame builds in
// D_800D7FA8 the projection matrix along the light gSceneLight.dir (deflected from n if they are nearly parallel), then
// scales each quad of the shadow mesh (def->0x2C) by D_8005B528, transforms it with the GTE and adds it as a
// semi-transparent POLY_F4 (code 0x2A, B-F blending) with colour gSceneLight.shadowCol
// Checked against asm 2026-12-14: the logic matches.
// Тінь об'єкта o для одного гравця (камера k) на площині з нормаллю n через точку pos: раз за кадр будує в D_800D7FA8
// матрицю проєкції вздовж світла gSceneLight.dir (відхиленого від n, якщо вони майже паралельні), далі кожен
// чотирикутник сітки тіні (def->0x2C) масштабує на D_8005B528, перетворює через GTE і додає як напівпрозорий POLY_F4
// (код 0x2A, змішування B-F) з кольором gSceneLight.shadowCol
// Звірено з asm 2026-12-14: логіка збігається.
void TrackObj_DrawShadow(TrackObj* o, s32 k, s32* pos, s16* n) {
    SVec16 l;
    SVec16 a;
    SVec16 c;
    s32 d[3];
    s32 t0[4];
    s32 t1[4];
    SVec16 rel;
    s32 w[3];
    s32 t2[3];
    s32 dot;
    s32 dot2;
    s32 otz;
    u32* list;
    s32 sh;
    s32 cnt;
    u8* vtx;
    u16* q;
    SVec16* sv;
    s32* v;
    u32* p;
    u32* ot;
    s32 i;
    s32 r;
    s32 xx;
    s32 yy;
    s32 zz;
    s32 sc;
    s32 z;
    s32 s;
    s32 j;

    list = FLDP(o->def, u32*, 0x2C);
    sh = o->def->unkE >> 12;
    vtx = gVertCam;
    cnt = list[0];
    if (gDisp->primNext + cnt * 0x24 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, cnt * 0x24);
    }
    if (D_800CCDA0 == D_800CCD78) {
        a.x = n[0];
        a.y = n[1];
        a.z = n[2];
        gte_SetRotMatrix(&gCams[k]->view);
        gte_ldv0(&a);
        gte_rtv0();
        gte_stlvnl(t0);
        a.x = t0[0];
        a.y = t0[1];
        a.z = t0[2];
        gte_SetRotMatrix(&gCams[k]->view);
        gte_ldv0(&gSceneLight.dir);
        gte_rtv0();
        gte_stlvnl(t1);
        l.x = t1[0];
        l.y = t1[1];
        l.z = t1[2];
        w[0] = pos[0] >> 10;
        w[1] = pos[1] >> 10;
        w[2] = pos[2] >> 10;
        rel.x = w[0] - gCams[k]->posK[0];
        rel.y = w[1] - gCams[k]->posK[1];
        rel.z = w[2] - gCams[k]->posK[2];
        gte_SetRotMatrix(&gCams[k]->view);
        gte_ldv0(&rel);
        gte_rtv0();
        gte_stlvnl(t2);
        d[0] = t2[0];
        d[1] = t2[1];
        d[2] = t2[2];
        gte_DotLR(&a, &l, &dot);
        D_8005B528 = dot;
        if (ABS(dot) <= 0xB503) {
            gte_ldopv1SV(&a);
            gte_ldopv2SV(&l);
            gte_op12();
            gte_stsv(&c);
            gte_ldopv1SV(&c);
            gte_ldopv2SV(&a);
            gte_op12();
            gte_stsv(&l);
            Vec3S_Normalize(&l.x);
            Vec3S_CombineToS(&a.x, &l.x, &l.x, 0xB504, 0xB504);
            gte_DotLR(&a, &l, &dot2);
            D_8005B528 = dot2;
        }
        r = RECIP_SIGNED(D_8005B528);
        yy = a.y * l.y;
        zz = a.z * l.z;
        sc = Fix16_MulInl(Fix16_MulInl(d[2], a.z << 4) + (Fix16_MulInl(d[1], a.y << 4) + Fix16_MulInl(d[0], a.x << 4)), r);
        D_8005B528 = r;
        Vec3_ScaleS(sc, &l.x, D_800D7FA8.t);
        D_800D7FA8.m[0][0] = ((yy << 4) >> 16) + ((zz << 4) >> 16);
        D_800D7FA8.m[0][1] = -((l.x * a.y) >> 12);
        D_800D7FA8.m[0][2] = -((l.x * a.z) >> 12);
        xx = a.x * l.x;
        D_800D7FA8.m[1][0] = -((l.y * a.x) >> 12);
        D_800D7FA8.m[1][2] = -((l.y * a.z) >> 12);
        D_800D7FA8.m[2][0] = -((l.z * a.x) >> 12);
        D_800D7FA8.m[1][1] = ((xx << 4) >> 16) + ((zz << 4) >> 16);
        D_800D7FA8.m[2][1] = -((l.z * a.y) >> 12);
        D_800D7FA8.m[2][2] = ((xx << 4) >> 16) + ((yy << 4) >> 16);
    }
    D_800CCD78--;
    gte_SetRotMatrix(&D_800D7FA8);
    gte_SetTransMatrix(&D_800D7FA8);
    for (q = (u16*)(FLDP(o->def, u32*, 0x2C) + 1); cnt != 0; cnt--, q += 4) {
        sv = (SVec16*)0x1F800210;
        for (j = 0; j < 4; j++, sv++) {
            v = (s32*)(vtx + q[j] * 16);
            sv->x = Fix16_MulInl(v[0] >> sh, D_8005B528);
            sv->y = Fix16_MulInl(v[1] >> sh, D_8005B528);
            sv->z = Fix16_MulInl(v[2] >> sh, D_8005B528);
        }
        gte_ldv3((SVec16*)0x1F800210, (SVec16*)0x1F800218, (SVec16*)0x1F800220);
        gte_rtpt();
        gte_stsxy3((u32*)0x1F800230, (u32*)0x1F800234, (u32*)0x1F800238);
        gte_ldv0((SVec16*)0x1F800228);
        gte_rtps();
        gte_stsxy((u32*)0x1F80023C);
        gte_avsz4();
        gte_stotz(&otz);
        otz <<= 2;
        if (otz < 0) {
            continue;
        }
        z = otz;
        if (*(s32*)0x1F800004 < 0x1000) {
            s = *(s32*)0x1F800000 + ((s8*)0x1F800018)[(z >> 11 > 0) + (z >> 12 > 0)];
            i = CLAMP0(s, 3);
            z -= ((u16*)0x1F800006)[i] + *(s32*)0x1F800004;
            z = ((u16*)0x1F80000E)[i] + (z >> s);
        } else {
            z -= *(s32*)0x1F800004;
            z >>= *(s32*)0x1F800000;
        }
        otz = CLAMP0(z, *(s32*)0x1F80001C);
        p = (u32*)gDisp->primNext;
        ot = gDisp->ot;
        p[0] = 0x08000000;
        p[1] = 0xE1000740;
        p[2] = 0xE6000003;
        gDisp->primNext = (u8*)(p + 9);
        p[4] = *(u32*)0x1F800230;
        PREC_COPY(&p[4], 0x1F800230);
        p[3] = gSceneLight.shadowCol | 0x2A000000;
        p[5] = *(u32*)0x1F800234;
        PREC_COPY(&p[5], 0x1F800234);
        p[6] = *(u32*)0x1F80023C;
        PREC_COPY(&p[6], 0x1F80023C);
        p[8] = 0xE6000000;
        p[7] = *(u32*)0x1F800238;
        PREC_COPY(&p[7], 0x1F800238);
        p[0] = (p[0] & 0xFF000000) | (ot[otz] & 0xFFFFFF);
        ot[otz] = (ot[otz] & 0xFF000000) | ((u32)p & 0xFFFFFF);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/trackobj", TrackObj_DrawShadow);
#endif

#ifdef NON_MATCHING
// Draft of Obj_DrawShadowQuad (trackobj, 434 instructions): control flow, calls and GTE match, 150 mismatches remain —
// mostly temporary register names: in the first loop the original puts the products in t2/t3 and t0/t1, so the spare
// reload registers are t8/t9 (ours are t2/t3); in the second loop a different givs allocation; the frame is 8 bytes
// smaller (0x148..0x14F is unused in the original)
// Чернетка Obj_DrawShadowQuad (trackobj, 434 інструкції): потік керування, виклики й GTE збігаються, лишилося 150
// розбіжностей — здебільшого номери тимчасових регістрів: у першому циклі оригінал кладе добутки в t2/t3 і t0/t1, тож
// запасні регістри перезавантаження — t8/t9 (у нас t2/t3); у другому циклі інший розподіл givs; кадр на 8 байт менший
// (в оригіналі 0x148..0x14F не використано)

// s16 vector without padding (6 bytes)
// Вектор s16 без доповнення (6 байт)
typedef struct {
    /* 0x0 */ s16 v[3];
} SVec3;


s32 RotAverage4(SVec16* v0, SVec16* v1, SVec16* v2, SVec16* v3, s32* sxy0, s32* sxy1, s32* sxy2, s32* sxy3,
                s32* p, s32* flag);

// GTE rotation matrix from a MATRIX in memory and zero translation
// Матриця обертання GTE з MATRIX у пам'яті і нульовий зсув
#ifndef PC_PORT
#define gte_SetRotMatrixTransZero(r0)                                                            \
    __asm__ volatile("lw\t$12, 0(%0)\n\tlw\t$13, 4(%0)\n\t.word\t0x48CC0000\n\t.word\t0x48CD0800\n\t" \
                     "lw\t$12, 8(%0)\n\tlw\t$13, 12(%0)\n\tlw\t$14, 16(%0)\n\t.word\t0x48CC1000\n\t"   \
                     ".word\t0x48CD1800\n\tsubu\t$12, $12, $12\n\t.word\t0x48CE2000\n\t"              \
                     ".word\t0x48CC2800\n\t.word\t0x48CC3000\n\t.word\t0x48CC3800"                    \
                     :                                                                            \
                     : "r"(r0)                                                                    \
                     : "$12", "$13", "$14")
#endif // PC_PORT

// Like Prim_AddFT4, but without colour, depth offset and blending bits in tpage
// Як Prim_AddFT4, але без кольору, зсуву глибини й бітів змішування в tpage
static inline void Prim_AddFT4Raw(s32 x0, s32 y0, s32 x1, s32 y1, s32 x3, s32 y3, s32 x2, s32 y2,
                                  s32 u0, s32 v0, s32 u1, s32 v1, s32 u3, s32 v3, s32 u2, s32 v2,
                                  u16 tpage, u16 clut, s32 otz) {
    u32* p = (u32*)gDisp->primNext;
    u32* ot = gDisp->ot;
    u32* q;
    s32 sh;
    s32 i;
    s32 z;

    if ((u8*)p + 0x28 >= gPrimEnd) {
        p = PrimBuf_Alloc(p, 0x28);
    }
    z = otz;
    if (*(s32*)0x1F800004 < 0x1000) {
        sh = *(s32*)0x1F800000 + ((s8*)0x1F800018)[(z >> 11 > 0) + (z >> 12 > 0)];
        i = CLAMP0(sh, 3);
        z -= ((u16*)0x1F800006)[i] + *(s32*)0x1F800004;
        z = ((u16*)0x1F80000E)[i] + (z >> sh);
    } else {
        z -= *(s32*)0x1F800004;
        z >>= *(s32*)0x1F800000;
    }
    otz = CLAMP0(z, *(s32*)0x1F80001C);
    q = (u32*)((otz << 2) + (u32)ot);
    p[0] = *q | 0x09000000;
    p[1] = 0x2F000000;
    *q = (u32)p;
    ((s16*)p)[4] = x0;
    ((s16*)p)[5] = y0;
    ((s16*)p)[8] = x1;
    ((s16*)p)[9] = y1;
    ((s16*)p)[0xC] = x2;
    ((s16*)p)[0xD] = y2;
    ((s16*)p)[0x10] = x3;
    ((s16*)p)[0x11] = y3;
    ((u8*)p)[0xC] = u0;
    ((u8*)p)[0xD] = v0;
    ((u8*)p)[0x14] = u1;
    ((u8*)p)[0x15] = v1;
    ((u8*)p)[0x1C] = u2;
    ((u8*)p)[0x1D] = v2;
    ((u8*)p)[0x24] = u3;
    ((u8*)p)[0x25] = v3;
    ((u16*)p)[0xB] = tpage;
    ((u16*)p)[7] = clut;
    p += 10;
    gDisp->primNext = (u8*)p;
}

static inline s32 Recip31(s32 x) {
    return 0x80000000u / ((x >> 1) + ((x - 2) >> 31));
}

// Dot product of an s32 vector and an s16 normal (4.12)
// Скалярний добуток вектора s32 на нормаль s16 (4.12)
static inline s32 Dot16(s32* d, s16* n) {
    s32 x = Fix16_MulInl(d[0], n[0] << 4);
    s32 y = Fix16_MulInl(d[1], n[1] << 4);
    s32 z = Fix16_MulInl(d[2], n[2] << 4);

    return z + (y + x);
}

// 2^31 / (|d| / 2) with the sign of d
// 2^31 / (|d| / 2) зі знаком d
static inline s32 InvHalf(s32 d) {
    s32 r;

    if (d < 0) {
        r = -Recip31(-d);
    } else {
        r = Recip31(d);
    }
    return r;
}

// Probably a shadow quad under object o on the plane with normal n: shifts the corners o->corner along the direction
// gSceneLight.dir (deflected from n if they are nearly parallel) to the plane through pos and draws them with the
// texture gTexRects[0] in camera b
// Checked against asm 2026-12-14: the logic matches.
// Імовірно, тінь-чотирикутник під об'єктом o на площині з нормаллю n: кути o->corner зсуває вздовж напрямку
// gSceneLight.dir (відхиленого від n, якщо вони майже паралельні) до площини через pos і малює текстурою gTexRects[0] у
// камері b
// Звірено з asm 2026-12-14: логіка збігається.
void Obj_DrawShadowQuad(TrackObj* o, s32 b, s32* pos, s16* n) {
    SVec3 v;
    s32 out[4][3];
    SVec3 tmp;
    s32 d[3];
    struct {
        s32 w[6][4]; // corners in the world (1/1024), the fourth word is unused / кути у світі (1/1024), четверте слово не використовується
        SVec16 sv[6]; // the same corners relative to the camera / ті самі кути відносно камери
    } q;
    s32 sxy[4];
    s32 pp;
    s32 flag;
    Mat* m;
    TexRect* t;
    s16* src;
    s32 dot;
    s32 i;
    s32 j;
    s32 c;
    s32 otz;

    src = &gSceneLight.dir.x;
    v.v[1] = src[1];
    v.v[0] = src[0];
    v.v[2] = src[2];
    dot = Vec3_DotS(n, v.v);
    if (ABS(dot) <= 0xB503) {
        gte_ldopv1SV(n);
        gte_ldopv2SV(&v);
        gte_op12();
        gte_stsv(&tmp);
        gte_ldopv1SV(&tmp);
        gte_ldopv2SV(n);
        gte_op12();
        gte_stsv(&v);
        Vec3S_CombineToS(n, v.v, v.v, Vec3S_Normalize(v.v), 0xB504);
        dot = Vec3_DotS(n, v.v);
    }
    dot = InvHalf(dot);
    for (i = 0; i < 4; i++) {
        j = 3 - i;
        d[2] = pos[2] - o->corner[j][2];
        d[1] = pos[1] - o->corner[j][1];
        d[0] = pos[0] - o->corner[j][0];
        Vec3_AddScaledS(o->corner[j], v.v, Fix16_MulInl(Dot16(d, n), dot), out[i]);
    }
    t = gTexRects;
    m = &gCams[b]->view;
    for (c = 0; c < 4; c++) {
        q.w[c][0] = out[c][0] >> 10;
        q.w[c][1] = out[c][1] >> 10;
        q.w[c][2] = out[c][2] >> 10;
        q.sv[c].x = q.w[c][0] - gCams[b]->posK[0];
        q.sv[c].y = q.w[c][1] - gCams[b]->posK[1];
        q.sv[c].z = q.w[c][2] - gCams[b]->posK[2];
    }
    gte_SetRotMatrixTransZero(m);
    otz = RotAverage4(&q.sv[0], &q.sv[1], &q.sv[3], &q.sv[2], &sxy[0], &sxy[1], &sxy[3], &sxy[2], &pp, &flag) << 2;
    if (otz < 0) {
        return;
    }
    Prim_AddFT4Raw(((s16*)&sxy[0])[0], ((s16*)&sxy[0])[1], ((s16*)&sxy[1])[0], ((s16*)&sxy[1])[1],
                   ((s16*)&sxy[2])[0], ((s16*)&sxy[2])[1], ((s16*)&sxy[3])[0], ((s16*)&sxy[3])[1],
                   t->u, t->v, t->u + t->w - 1, t->v, t->u + t->w - 1, t->v + t->h - 1, t->u, t->v + t->h - 1,
                   t->tpage, t->clut[0], otz);
}
#else
INCLUDE_ASM("asm/nonmatchings/trackobj", Obj_DrawShadowQuad);
#endif

s32 func_80027028(TrackObj* o, s32 j) {
    return D_800537D8[o->unkB4].ent[j].unk0 != -1;
}

void func_8002705C(TrackObj* o, s32 n) {
    o->unk38 = (GetRCnt(0xF2000002) & 0xFF) << 4;
    if (n == 0) {
        o->unk3A = 50;
    } else if (n < 18) {
        o->unk3A = 120;
    } else {
        o->unk3A = (s8)((((GetRCnt(0xF2000002) & 0xFF) * 255) >> 8) - 127);
    }
}

void func_800270F0(TrackObj* o) {
    o->unk38 = (GetRCnt(0xF2000002) & 0xFF) << 4;
    o->unk3A = (s8)(((GetRCnt(0xF2000002) & 0xFF) * 101) >> 8);
    if (o->unk3A > 50) {
        o->unk3A = 50 - o->unk3A;
    }
}

s32 TrackObj_FindFree(void) {
    s32 i;
    ObjNode* e;

    for (i = 0, e = gTrackObjList.ent; i < 20; i++, e++) {
        if (e->kind == 0) {
            break;
        }
    }
    if (i < 20) {
        return i;
    }
    return -1;
}

// Appends v to the end of the object's list; 0x3F (-1 in a 6-bit field) — end of the list
// Додає v у кінець списку об'єкта; 0x3F (-1 у 6-бітному полі) — кінець списку
void TrackObj_ListAppend(TrackObj* o, s32 v) {
    ObjNode* e;

    if (o->unk49 == -1) {
        o->unk49 = v;
        return;
    }
    e = &gTrackObjNodes[o->unk49];
    while ((e->next & 0x3F) != 0x3F) {
        e = &gTrackObjNodes[e->next];
    }
    e->next = v;
}

extern s32 D_80053670[][3];
void TrackObj_ToWorld(TrackObj* o, s32* a, s32* out);

// For an on-screen player's object adds a node of kind 1 with parameter a (at most two at a time:
// the counter is in bits 25–26 of flags)
// Для об'єкта гравця на екрані додає вузол виду 1 із параметром a (одночасно не більше двох:
// лічильник у бітах 25–26 flags)
void ObjNode_AddKind1(TrackObj* o, s32 a) {
    s32 n = o->unk1E0.f.i;
    s32 i;
    ObjNode* e;
    s32 t;
    s32 dur;

    if (o->unkAC >= gGameState->numPlayers || (s32)((o->flags >> 25) & 3) >= 2) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    e = &gTrackObjNodes[i];
    e->kind = 1;
    e->unk14 = a;
    o->flags = (o->flags & ~0x06000000) | (((((o->flags >> 25) & 3) + 1) & 3) << 25);
    TrackObj_ToWorld(o, D_80053670[a], e->unk14v);
    dur = 150;
    t = dur - n * 2;
    e->frame = gGameState->frame;
    e->unk34 = CLAMP0(t, 0x960000);
    func_8002705C((TrackObj*)e, n);
    e->unk24 = 0;
    e->unk2C = 0;
    e->unk28 = 0;
    e->unk3D = 0;
    e->unk3E = 30;
    TrackObj_ListAppend(o, i);
}

// Adds a new node of kind kind to object o; with flag 2 — only for players that are on screen
// Додає до об'єкта o новий вузол виду kind; з прапорцем 2 — лише для гравців, що є на екрані
void ObjNode_Add(TrackObj* o, s32 a, s32 b, s32 kind, u8 flags) {
    s32 i;
    ObjNode* e;

    if ((flags & 2) && (((o->unkAC >> 5) >= 2) | ((o->unkAC & 0x1F) >= (s32)gGameState->numPlayers))) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    e = &gTrackObjNodes[i];
    e->kind = kind;
    e->flags = flags;
    e->unk14 = a;
    e->unk10 = 1;
    e->frame = gGameState->frame;
    e->unk34 = b;
    func_8002705C((TrackObj*)e, 0x78);
    e->unk24 = 0;
    e->unk2C = 0;
    e->unk28 = 0;
    e->unk3D = 0;
    e->unk3E = 30;
    TrackObj_ListAppend(o, i);
}

typedef struct {
    /* 0x0 */ u8 pad0[0xC];
    /* 0xC */ u16 v[4]; // point indices / індекси точок
} Ent14s;

// Table pointed to by the first word of the model's last bone: a header word and 20-byte entries
// Таблиця, на яку вказує перше слово останньої кістки моделі: слово-заголовок і записи по 20 байтів
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ Ent14s ent[1];
} Ent14;

typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ u16 unk10; // index into gVertCam / індекс у gVertCam
    /* 0x12 */ u8 pad12[2];
    /* 0x14 */ Ent14* P32 tbl;
} BoneData;

extern s8 D_800536F0[][4];

// For an on-screen player (at most two at a time, bits 30–31 of flags) adds a node of kind 4
// with parameters a, b and values from the table of the model's last bone
// Для гравця на екрані (не більше двох одночасно, біти 30–31 flags) додає вузол виду 4
// з параметрами a, b і значеннями з таблиці останньої кістки моделі
#ifdef NON_MATCHING
// func_80027540 (trackobj, 2026-10-29, from Ghidra): 6 structural, 52 instructions (2026-10-30, ordperm: unk64 before
// unk6D; was 16/57) — the order of stores into the node (original: the loop counter and unk3D right after the bit
// fields) and separate index and value in the unk68 loop. Found: kind before flags, row D_800536F0 in the local m, b —
// s32, bones[n-1].part — a pointer to BoneData
// 2026-12-13: greg dump — j (a2) sets sched1 early and conflicts with a0; in the original j = 0 comes after sw unk30 (a
// scheduler barrier?). for (j=0;j<4;j++) =j+1, unk68[k-1], init order — 8–11; an empty do{}while(0) before j = 0 gives
// 7 (a hack, not accepted)
// For an on-screen player (at most two at a time, bits 30–31 of flags) adds a node of kind 4 with parameters a, b and
// values from the table of the model's last bone
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, sizes and offsets of
// stores).
// func_80027540 (trackobj, 2026-10-29, з Ghidra): 6 структурних, 52 інструкції (2026-10-30, ordperm: unk64 перед unk6D;
// було 16/57) — порядок записів у вузол (оригінал: лічильник циклу й unk3D одразу після бітових полів) і окремі індекс
// і значення в циклі unk68. Знайдено: kind перед flags, рядок D_800536F0 у локальній m, b — s32, bones[n-1].part —
// вказівник на BoneData
// 2026-12-13: дамп greg — j (a2) рано ставить sched1 і він конфліктує з a0; в оригіналі j = 0 після sw unk30 (бар'єр
// планувальника?). for (j=0;j<4;j++) =j+1, unk68[k-1], порядок init — 8–11; порожній do{}while(0) перед j = 0 дає 7
// (хак, не прийнято)
// Для гравця на екрані (не більше двох одночасно, біти 30–31 flags) додає вузол виду 4
// з параметрами a, b і значеннями з таблиці останньої кістки моделі
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
void func_80027540(TrackObj* o, s32 a, s32 b) {
    s32 i;
    ObjNode* e;
    s32 j;
    s32 k;
    Unk37D8* p;
    Ent14s* t;
    s8* m;

    if (o->unkAC >= gGameState->numPlayers || o->unk8 > 0 || (s32)(o->flags >> 30) >= 2) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    j = 0;
    o->flags = (o->flags & 0x3FFFFFFF) | (((o->flags >> 30) + 1) << 30);
    e = &gTrackObjNodes[i];
    e->kind = 4;
    e->flags = 0;
    e->unk14 = a;
    e->unk10 = 1;
    e->frame = gGameState->frame;
    e->unk3D = 0;
    e->unk34 = 900;
    e->unk3E = 30;
    e->unk60 = 9;
    e->unk24 = 0;
    e->unk2C = 0;
    e->unk28 = 0;
    e->unk6C = b;
    e->unk64 = gGameState->frame;
    e->unk6D = 4;
    for (k = 1; k < 5; k++) {
        e->unk68[j] = k;
        j++;
    }
    p = &D_800537D8[o->unkB4].ent[e->unk14];
    m = D_800536F0[p->unk1];
    t = &((BoneData*)o->bones[o->def->numBones - 1].part)->tbl->ent[p->unk0];
    e->unk4C = t->v[m[2]];
    e->unk4E = t->v[m[3]];
    TrackObj_ListAppend(o, i);
}
#else
INCLUDE_ASM("asm/nonmatchings/trackobj", func_80027540);
#endif

extern s32 D_8005B360; // frame when a node of kind 2 or 7 was last added / кадр, коли востаннє додано вузол виду 2 або 7

// Adds to the object a node of kind 7 with parameter a (at most once per frame, at most 20 or 10
// depending on the game flag): duration 300 (150), codes 7..10
// Додає об'єкту вузол виду 7 з параметром a (не частіше раза за кадр, не більше 20 або 10
// за прапорцем гри): тривалість 300 (150), коди 7..10
void ObjNode_AddKind7(TrackObj* o, s32 a, s32 b, s32 flags) {
    s32 half = (gGameState->raceMode >> 4) & 1;
    s32 i;
    ObjNode* e;
    s32 k;
    s32 j;

    if ((s32)((o->flags >> 19) & 0xF) >= (20 >> half)) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    e = &gTrackObjNodes[i];
    if (gGameState->frame == D_8005B360) {
        return;
    }
    e->unk34 = b;
    D_8005B360 = gGameState->frame;
    e->unk10 = 1;
    e->kind = 7;
    e->unk14 = a;
    e->flags = flags;
    o->flags = (o->flags & ~0x00780000) | (((((o->flags >> 19) & 0xF) + 1) & 0xF) << 19);
    TrackObj_ToWorld(o, D_80053670[a], e->unk14v);
    e->frame = D_8005B360;
    e->unk6C = 0;
    e->unk60 = 300 >> half;
    e->unk64 = D_8005B360;
    e->unk6D = 1;
    for (j = 0, k = 7; k < 11; k++, j++) {
        e->unk68[j] = k;
    }
    func_800270F0((TrackObj*)e);
    e->unk3D = a != 1;
    e->unk40 = 3;
    e->unk24 = 0;
    e->unk2C = 0;
    e->unk28 = 0;
    e->unk3E = 30;
    TrackObj_ListAppend(o, i);
}

// For an on-screen player adds a node of kind 2 with parameter a (once per frame): with a == 0 — at most
// four at a time (bits 19–22 of flags), otherwise the counter is in bits 23–24
// The function does not read pos (the racer's position)
// Для гравця на екрані додає вузол виду 2 з параметром a (раз за кадр): з a == 0 — не більше
// чотирьох одночасно (біти 19–22 flags), інакше лічильник у бітах 23–24
// pos (позицію гонщика) функція не читає
void ObjNode_AddKind2(TrackObj* o, s32* pos, s32 a) {
    s32 n = o->unk1E0.f.i;
    s32 i;
    ObjNode* e;
    s32 t;
    s32 dur;

    if (o->unkAC >= gGameState->numPlayers || ((o->flags >> 5) & 3)) {
        return;
    }
    if (a == 0 && ((s32)((o->flags >> 19) & 0xF) >= 4 || (s32)((o->flags >> 23) & 3) > 0)) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    if (gGameState->frame == D_8005B360) {
        return;
    }
    D_8005B360 = gGameState->frame;
    e = &gTrackObjNodes[i];
    e->kind = 2;
    e->unk14 = a;
    e->unk10 = 1;
    if (a == 0) {
        o->flags = (o->flags & ~0x00780000) | (((((o->flags >> 19) & 0xF) + 1) & 0xF) << 19);
        e->unk3E = 30;
    } else {
        o->flags = (o->flags & ~0x01800000) | (((((o->flags >> 23) & 3) + 1) & 3) << 23);
        e->unk3E = 35;
    }
    e->frame = gGameState->frame;
    dur = 150;
    t = dur - n * 2;
    e->unk34 = CLAMP0(t, 0x960000);
    func_8002705C((TrackObj*)e, n);
    e->unk3D = 1;
    e->unk24 = 0;
    e->unk2C = 0;
    e->unk28 = 0;
    e->unk40 = 9;
    TrackObj_ListAppend(o, i);
}


static inline s32 Fix12_MulInl(s32 a, s32 b) {
    return ((s64)a * b) >> 12;
}

extern u32 D_800536C4[]; // sprite colours / кольори спрайтів

// Flat sprite (POLY_FT4) from screen-space vertices in winding order (0, 1, 3, 2) and corner UVs; flags & 1: texture is
// multiplied by colour col (code 0x2E), otherwise no colour change (0x2F); recomputes the otz depth from the parameters
// in the scratchpad (like Quad_DrawFT4) and moves it dz closer if it is not less than dz;
// B+F blending (abr 1)
// Плоский спрайт (POLY_FT4) за екранними вершинами в порядку обходу (0, 1, 3, 2) і UV кутів; flags & 1 — текстуру
// множать на колір col (код 0x2E), інакше без зміни кольору (0x2F); глибину otz перераховує за параметрами в scratchpad
// (як Quad_DrawFT4) і зсуває на dz ближче, якщо вона не менша за dz; змішування B+F (abr 1)
static inline void Prim_AddFT4(s32 x0, s32 y0, s32 x1, s32 y1, s32 x3, s32 y3, s32 x2, s32 y2,
                               s32 u0, s32 v0, s32 u1, s32 v1, s32 u3, s32 v3, s32 u2, s32 v2,
                               u16 tpage, u16 clut, s32 flags, u32 col, s32 dz, s32 otz) {
    u32* p = (u32*)gDisp->primNext;
    u32* ot = gDisp->ot;
    u32* q;
    s32 sh;
    s32 i;
    s32 abr = 1;
    s32 near;
    s32 z;

    if ((u8*)p + 0x28 >= gPrimEnd) {
        p = PrimBuf_Alloc(p, 0x28);
    }
    z = otz;
    if (*(s32*)0x1F800004 < 0x1000) {
        sh = *(s32*)0x1F800000 + ((s8*)0x1F800018)[(z >> 11 > 0) + (z >> 12 > 0)];
        i = CLAMP0(sh, 3);
        z -= ((u16*)0x1F800006)[i] + *(s32*)0x1F800004;
        z = ((u16*)0x1F80000E)[i] + (z >> sh);
    } else {
        z -= *(s32*)0x1F800004;
        z >>= *(s32*)0x1F800000;
    }
    otz = CLAMP0(z, *(s32*)0x1F80001C);
    near = otz >= dz;
    otz -= -near & dz;
    q = (u32*)((otz << 2) + (u32)ot);
    p[0] = *q | 0x09000000;
    if (flags & 1) {
        p[1] = col | 0x2E000000;
    } else {
        p[1] = 0x2F000000;
    }
    *q = (u32)p;
    ((PolyFT4*)p)->x0 = x0;
    ((PolyFT4*)p)->y0 = y0;
    ((PolyFT4*)p)->x1 = x1;
    ((PolyFT4*)p)->y1 = y1;
    ((PolyFT4*)p)->x2 = x2;
    ((PolyFT4*)p)->y2 = y2;
    ((PolyFT4*)p)->x3 = x3;
    ((PolyFT4*)p)->y3 = y3;
    ((PolyFT4*)p)->u0 = u0;
    ((PolyFT4*)p)->v0 = v0;
    ((PolyFT4*)p)->u1 = u1;
    ((PolyFT4*)p)->v1 = v1;
    ((PolyFT4*)p)->u2 = u2;
    ((PolyFT4*)p)->v2 = v2;
    ((PolyFT4*)p)->u3 = u3;
    ((PolyFT4*)p)->v3 = v3;
    ((PolyFT4*)p)->tpage = tpage | (abr << 5);
    ((PolyFT4*)p)->clut = clut;
    p += 10;
    gDisp->primNext = (u8*)p;
}

s32 D_8005B530; // index of the vertex from which Model_DrawVertSprite takes the depth / індекс вершини, за якою Model_DrawVertSprite бере глибину

// Rectangular sprite near a model vertex on screen by kind o->unk8 (6, 7, 8 — vertices 14, 4, 1, textures 3, 10, 4):
// width — the product of coordinate differences of neighbouring vertices (at most 200, with perspective by the vertex
// depth, otherwise within ±200), height ±10; without colour and depth offset
// Прямокутний спрайт біля вершини моделі на екрані за видом o->unk8 (6, 7, 8 — вершини 14, 4, 1, текстури 3, 10, 4):
// ширина — добуток різниць координат сусідніх вершин (не більше 200, з перспективою за глибиною вершини, інакше в межах
// ±200), висота ±10; без кольору й зсуву глибини
void Model_DrawVertSprite(TrackObj* o) {
    s32 lim = gGeomScreen;
    s32 sh = o->def->unkE >> 12;
    Point16* pts = gVertSxy;
    TexRect* t;
    s16 x;
    s16 y;
    s32 h;
    s32 size;
    s32 z;

    switch (o->unk8) {
        case 6:
            t = &gTexRects[3];
            y = pts[14].y + 6;
            D_8005B530 = 14;
            size = (pts[14].x - pts[8].x) * ABS(pts[13].y - pts[14].y);
            x = pts[14].x;
            h = -10;
            break;
        case 7:
            size = (pts[4].x - pts[1].x) * ABS(pts[3].y - pts[4].y) * 2;
            h = -10;
            x = pts[4].x;
            t = &gTexRects[10];
            D_8005B530 = 4;
            y = pts[4].y + 4;
            break;
        case 8:
            t = &gTexRects[4];
            h = 10;
            x = pts[1].x;
            y = pts[1].y - 4;
            D_8005B530 = 1;
            size = (pts[1].x - pts[4].x) * (ABS(pts[2].y - pts[1].y) + 3);
            break;
        default:
            return;
    }
    z = *(s32*)(gVertCam + D_8005B530 * 16 + 8);
    z >>= sh;
    if (z <= 0) {
        return;
    }
    if (size > 200) {
        size = 200;
    }
    if (lim >> 2 < z) {
        size = (size << 12) / z;
        size = Fix12_MulInl(size, lim << 12) >> 12;
    } else {
        size = (size < -200 ? -200 : size) - (size > 200 ? size - 200 : 0);
    }
    Prim_AddFT4(x, y, x + size, y, x + size, y + h, x, y + h,
                t->u, t->v, t->u + t->w - 1, t->v, t->u + t->w - 1, t->v + t->h - 1, t->u, t->v + t->h - 1,
                t->tpage, t->clut[0], 0, 0, 0, z);
}

typedef struct {
    /* 0x0 */ s8 base;
    /* 0x1 */ u8 unk1;
} Unk36DC;

extern Unk36DC D_800536DC[10]; // [0..5] — for models of variety 2, [6..9] — for the rest / [0..5] — для моделей різновиду 2, [6..9] — для решти

// Adds kind 5 nodes to the object once, from a table: 6 for models of variety 2
// (with an offset by unkB4 18..20), otherwise 4; then sets bits 27-29 of flags
// Один раз додає об'єкту вузли виду 5 за таблицею: 6 для моделей різновиду 2
// (зі зсувом за unkB4 18..20), інакше 4; потім ставить біти 27-29 flags
void ObjNode_AddKind5(TrackObj* o) {
    s32 k = 0;
    s32 n;
    s32 j;
    s32 i;
    s32 x;
    Unk36DC* q;
    ObjNode* e;

    if (((o->def->unkE & 0x78) >> 3) == 2) {
        x = o->unkB4;
        if ((u32)x < 18) {
            return;
        }
        n = 6;
        k = x + (((x - 18) >> 31) & (18 - x)) + (((20 - x) >> 31) & (20 - x)) - 18;
        q = D_800536DC;
    } else {
        n = 4;
        q = &D_800536DC[6];
    }
    if ((o->flags >> 27) & 1) {
        return;
    }
    for (j = 0; j < n; j++) {
        i = TrackObj_FindFree();
        if (i == -1) {
            continue;
        }
        e = &gTrackObjNodes[i];
        e->kind = 5;
        e->frame = gGameState->frame;
        e->unk24 = 0;
        e->unk2C = 0;
        e->unk28 = 0;
        e->unk3D = 0;
        e->unk14 = q[j].base + n * k;
        ((u8*)&e->unk60)[0] = 5;
        ((u8*)&e->unk60)[1] = q[j].unk1;
        e->unk10 = 2;
        TrackObj_ListAppend(o, i);
    }
    o->flags |= 0x08000000;
    o->flags |= 0x10000000;
    o->flags |= 0x20000000;
}

void func_8002820C(TrackObj* o) {
    o->flags &= ~0x08000000;
    o->flags &= ~0x20000000;
    o->flags &= ~0x10000000;
}

void Cam_WorldToView(s32* a, SVec16* out, s32 b);

// The object's children in the tree (over fields 0x38–0x47)
// Нащадки об'єкта в дереві (поверх полів 0x38–0x47)
typedef struct {
    /* 0x00 */ u8 pad0[0x38];
    /* 0x38 */ struct {
        TrackObj* P32 obj;
        s32 unk4;
    } child[2];
} TrackObjTree;

void TrackObjNode_Step(TrackObj* o, ObjNode* e, s32 a, u32 dt);
void ObjNode_Remove(TrackObj* o, ObjNode* prev, ObjNode* e, s32 next);
// Alternative layout of an ObjNode (sprite node): state in bits 10..13, size, centre, depth, texture and colour
// Інша розкладка вузла ObjNode (вузол-спрайт): стан у бітах 10..13, розмір, центр, глибина, текстура й колір
typedef struct Unk2AB14 {
    /* 0x00 */ u32 next : 6;
    /* 0x00 */ u32 kind : 4;
    /* 0x00 */ u32 state : 4;
    /* 0x00 */ u32 rest : 18;
    /* 0x04 */ u8 pad4[0x3E - 0x4];
    /* 0x3E */ u16 size;
    /* 0x40 */ u8 pad40[0x50 - 0x40];
    /* 0x50 */ s16 c[3];
    /* 0x56 */ u8 pad56[2];
    /* 0x58 */ s32 unk58;
    /* 0x5C */ s32 z;
    /* 0x60 */ s8 tex;
    /* 0x61 */ s8 col;
} Unk2AB14;


void ObjNode_DrawSprite(TrackObj* o, Unk2AB14* e);
void TrackObjNode_Draw(TrackObj* o, ObjNode* e, u32 dt, s32 a, s32* res);

// Steps all nodes of object o (once per frame for each new object) and recursively its children
// Крок усіх вузлів об'єкта o (раз за кадр для кожного нового об'єкта) і рекурсивно його нащадків
void ObjNode_StepAll(TrackObj* o, s32 a) {
    s32 res;
    ObjNode* prev = NULL;
    ObjNode* e;
    s32 next;
    s32 dt;
    u32 i;
    s32 head = o->unk49;

    res = 0;
    if (head != -1 && !(o->unk8 > 0 && gTrackObjNodes[head].kind < 5)) {
        e = &gTrackObjNodes[head];
        if (++gTrackObjList.unkC > 0x1000) {
            gTrackObjList.unkC = 0;
        }
        while (e != NULL) {
            next = e->next;
            dt = gGameState->frame - e->frame;
            if (!(o->unk9 & 8) || e->kind == 5 || e->kind == 6) {
                TrackObjNode_Step(o, e, a, dt);
            }
            if (e->unk10 == 4) {
                ObjNode_Remove(o, prev, e, next);
            } else if (e->kind == 5) {
                ObjNode_DrawSprite(o, (Unk2AB14*)e);
                prev = e;
            } else {
                Cam_WorldToView((s32*)e->unk14v, (SVec16*)e->unk44, a);
                TrackObjNode_Draw(o, e, dt, a, &res);
                prev = e;
            }
            if (next != -1) {
                e = &gTrackObjNodes[next];
            } else {
                e = NULL;
            }
        }
        o->unk9 |= 8;
    }
    for (i = 0; i < 2; i++) {
        if (((TrackObjTree*)o)->child[i].obj != NULL) {
            ObjNode_StepAll(((TrackObjTree*)o)->child[i].obj, a);
        }
    }
}

// Removes all nodes of the object, walking its node list
// Вилучає всі вузли об'єкта, обходячи список його вузлів
void ObjNode_RemoveAll(TrackObj* o) {
    ObjNode* prev = NULL;
    s32 next;
    ObjNode* e = &gTrackObjNodes[o->unk49];

    if (o->unk49 == -1) {
        return;
    }
    while (e != NULL) {
        next = e->next;
        ObjNode_Remove(o, prev, e, next);
        if (next != -1) {
            e = &gTrackObjNodes[next];
        } else {
            e = NULL;
        }
    }
}

#ifdef NON_MATCHING
// 2026-12-13: literally following Ghidra (|dy|, |dx| via if, max via if, gGeomScreen without lim) — 250; ABS via if in
// the current form — 264–273 (c[0] stays in a register)
// 2026-12-13: дослівно за Ghidra (|dy|, |dx| через if, max через if, gGeomScreen без lim) — 250; ABS через if у
// поточній формі — 264–273 (c[0] лишається в регістрі)
void Quad_RotatedVerts(s16* out, s16* c, s32 ang, s32 size);
// Model_DrawMidSprite (trackobj): 35 instructions — the original computes |dy| with a branch (bgez + move in the delay
// slot), and puts the reads of a->x, b->x before the branch; with ABS (xor) the rest matches, the load position of
// gGeomScreen remains
// A branching ABS (`(x) < 0 ? -(x) : (x)`, GCC folds it into ABS_EXPR) gives move+negu, but the dx differences are
// computed before the first branch, while in the original — after it; the mismatches increase
// Sprite (texture 5, colour 0x60) midway between two model vertices on screen; size — twice the larger of the
// coordinate differences, with perspective by depth
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, sizes and offsets of
// stores).
// Model_DrawMidSprite (trackobj): 35 інструкцій — оригінал рахує |dy| із розгалуженням (bgez + move у слоті), а читання
// a->x, b->x ставить ще до розгалуження; з ABS (xor) решта збігається, лишається місце завантаження gGeomScreen
// Розгалужене ABS (`(x) < 0 ? -(x) : (x)`, GCC згортає в ABS_EXPR) дає move+negu, але різниці dx обчислюються до
// першого розгалуження, а в оригіналі — після нього; розбіжностей стає більше
// Спрайт (текстура 5, колір 0x60) посередині між двома вершинами моделі на екрані; розмір — подвоєна більша з різниць
// координат, з перспективою за глибиною
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
void Model_DrawMidSprite(TrackObj* o) {
    Unk37D8Row* r = &D_800537D8[o->unkB4];
    Ent14s* s = &((BoneData*)o->bones[o->def->numBones - 1].part)->tbl->ent[r->hdr.unk0];
    s8* q = D_800536F0[r->hdr.unk1];
    s32 lim = gGeomScreen;
    s32 z = *(s32*)(gVertCam + s->v[0] * 16 + 8);
    Point16* pts = gVertSxy;
    Point16* a;
    Point16* b;
    SVec16 v[4];
    s16 c[3];
    TexRect* t;
    s32 d;
    s32 dx;
    s32 dy;
    s32 size;

    z >>= o->def->unkE >> 12;
    if (z > 0) {
        a = &pts[s->v[q[2]]];
        b = &pts[s->v[q[3]]];
        c[0] = (a->x + b->x) / 2;
        c[1] = (a->y + b->y) / 2;
        dy = a->y - b->y;
        dx = a->x - b->x;
        size = (ABS(dy) < ABS(dx) ? ABS(dx) : ABS(dy)) << 1;
        if (lim >> 2 < z) {
            size = (size << 12) / z;
            size = Fix12_MulInl(size, lim << 12) >> 12;
        }
        c[2] = 0;
        Quad_RotatedVerts((s16*)v, c, ((c[0] + c[1]) << 19) >> 16, size);
        t = &gTexRects[5];
        Prim_AddFT4(v[0].x, v[0].y, v[1].x, v[1].y, v[3].x, v[3].y, v[2].x, v[2].y,
                    t->u, t->v, t->u + t->w - 1, t->v, t->u + t->w - 1, t->v + t->h - 1, t->u, t->v + t->h - 1,
                    t->tpage, t->clut[0], 1, 0x60, 3, z);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/trackobj", Model_DrawMidSprite);
#endif

// Converts point v of object o's model to world coordinates (scale, rotation rot, translation pos), in 1/1024
// Переводить точку v моделі об'єкта o у світові координати (масштаб, поворот rot, зсув pos), у 1/1024
void TrackObj_ToWorld(TrackObj* o, s32* v, s32* out) {
    s32 t[3];
    s32 x = Fix_MulInl(o->unk130, v[0]);
    s32 y = Fix_MulInl(o->unk138, v[1]);
    s32 z = Fix_MulInl(o->unk134, v[2]);

    t[0] = o->pos[0] + Fix_MulInl(o->rot[0][0] << 4, x) + Fix_MulInl(o->rot[1][0] << 4, y) + Fix_MulInl(o->rot[2][0] << 4, z);
    t[1] = o->pos[1] + Fix_MulInl(o->rot[0][1] << 4, x) + Fix_MulInl(o->rot[1][1] << 4, y) + Fix_MulInl(o->rot[2][1] << 4, z);
    t[2] = o->pos[2] + Fix_MulInl(o->rot[0][2] << 4, x) + Fix_MulInl(o->rot[1][2] << 4, y) + Fix_MulInl(o->rot[2][2] << 4, z);
    out[0] = t[0] >> 10;
    out[1] = t[1] >> 10;
    out[2] = t[2] >> 10;
}

void TransposeMatrix(Mat* src, Mat* dst);

// Inverse of Cam_WorldToView: rotates point in (shifted right by (*p)->unkE >> 12) out of the space of camera b with
// the transposed view matrix (the y components are rescaled: × 0x1000 / 0xD55) and adds the camera's posK; the result
// goes to out
// Обернене до Cam_WorldToView: точку in (зсунуту вправо на (*p)->unkE >> 12) виводить із простору камери b, обертаючи
// транспонованою матрицею view (компоненти y перемасштабовано: × 0x1000 / 0xD55), і додає posK камери; результат
// пише в out
void Cam_ViewToWorld(u8* P32* p, s32* out, s32* in, s32 b) {
    s32 tr[4];
    Mat m;
    SVec16 v;
    s32 sh;

    memset(tr, 0, sizeof(tr));
    sh = *(u16*)(*p + 0xE) >> 12;
    v.x = in[0] >> sh;
    v.y = in[1] >> sh;
    v.z = in[2] >> sh;
    v.y = (v.y << 12) / 0xD55;
    TransposeMatrix(&gCams[b]->view, &m);
    m.m[0][1] = (m.m[0][1] << 12) / 0xD55;
    m.m[1][1] = (m.m[1][1] << 12) / 0xD55;
    m.m[2][1] = (m.m[2][1] << 12) / 0xD55;
    gte_SetRotMatrix(&m);
    gte_SetTransVector(tr);
    gte_ldv0(&v);
    gte_rtv0tr();
    gte_stlvnl(out);
    out[0] += gCams[b]->posK[0];
    out[1] += gCams[b]->posK[1];
    out[2] += gCams[b]->posK[2];
}

void func_80028E74(TrackObj* o) {
    o->unk38 += o->unk3A;
}

// Converts point a (an s32 vector in the same units as Cam.posK) into the space of camera b: the difference with posK,
// rotation by the view matrix through the GTE (zero translation) into out; then sets the identity matrix with zero
// translation in the GTE
// Точку a (s32-вектор у тих самих одиницях, що Cam.posK) переводить у простір камери b: різниця з posK, поворот
// матрицею view через GTE (зсув нульовий) у out; потім ставить у GTE одиничну матрицю з нульовим зсувом
void Cam_WorldToView(s32* a, SVec16* out, s32 b) {
    SVec16 v;
    s32 r[3];
    s32 tr[4];
    Mat m;

    memset(tr, 0, sizeof(tr));
#ifdef PC_PORT
    // the draw distance (port's settings menu) shows objects farther than an s16 offset holds: a far point moves
    // along its own ray from the camera until it fits, so it stays at the same place on the screen
    // дальність промальовування (меню налаштувань порту) показує об'єкти далі, ніж вміщує зсув s16: далека точка
    // посувається вздовж свого променя від камери, доки не влізе, тож лишається на тому самому місці екрана
    {
        s32 d[3];

        d[0] = a[0] - gCams[b]->posK[0];
        d[1] = a[1] - gCams[b]->posK[1];
        d[2] = a[2] - gCams[b]->posK[2];
        while (d[0] > 0x7FFF || d[0] < -0x8000 || d[1] > 0x7FFF || d[1] < -0x8000 || d[2] > 0x7FFF || d[2] < -0x8000) {
            d[0] >>= 1;
            d[1] >>= 1;
            d[2] >>= 1;
        }
        v.x = d[0];
        v.y = d[1];
        v.z = d[2];
    }
#else
    v.x = a[0] - gCams[b]->posK[0];
    v.y = a[1] - gCams[b]->posK[1];
    v.z = a[2] - gCams[b]->posK[2];
#endif
    gte_SetRotMatrix(&gCams[b]->view);
    gte_SetTransVector(tr);
    gte_ldv0(&v);
    gte_rtv0tr();
    gte_stlvnl(r);
    out->x = r[0];
    out->y = r[1];
    out->z = r[2];
    m.m[0][0] = 0x1000;
    m.m[0][1] = 0;
    m.m[0][2] = 0;
    m.m[1][0] = 0;
    m.m[1][1] = 0x1000;
    m.m[1][2] = 0;
    m.m[2][0] = 0;
    m.m[2][1] = 0;
    m.m[2][2] = 0x1000;
    m.t[0] = 0;
    m.t[1] = 0;
    m.t[2] = 0;
    gte_SetRotMatrix(&m);
    gte_SetTransMatrix(&m);
}

// Four vertices of a square (SVECTOR, 4 s16 each) around c, rotated by ang; size — the half-diagonal
// Чотири вершини квадрата (SVECTOR, по 4 s16) навколо c, повернутого на ang; size — півдіагональ
void Quad_RotatedVerts(s16* out, s16* c, s32 ang, s32 size) {
    s16* t = (s16*)gSinCosTbl;
    s32 i = ang & 0xFFF;
    s32 s;
    s32 co;

    size <<= 11;
    s = Fix12_MulInl(t[i << 1], size) >> 12;
    co = Fix12_MulInl(t[(i << 1) | 1], size) >> 12;
    out[0] = c[0] - s;
    out[1] = c[1] + co;
    out[2] = c[2];
    out[4] = c[0] + co;
    out[5] = c[1] + s;
    out[6] = c[2];
    out[12] = c[0] + s;
    out[13] = c[1] - co;
    out[14] = c[2];
    out[8] = c[0] - co;
    out[9] = c[1] - s;
    out[10] = c[2];
}


// Four vertices of a segment: p and the point from Cam_WorldToView (height at least 0x40), each offset by ±13 in x
// Чотири вершини відрізка: p і точка з Cam_WorldToView (висота не менша за 0x40), кожна зі зсувом ±13 за віссю x
s32 Quad_SegmentVerts(SVec16* out, s32* a, SVec16* p, s32 b) {
    SVec16 q;

    Cam_WorldToView(a, &q, b);
    if (q.z < 0x40) {
        q.z = 0x40;
    }
    out[1].x = p->x + 13;
    out[1].y = p->y;
    out[1].z = p->z;
    out[0].x = p->x - 13;
    out[0].y = p->y;
    out[0].z = p->z;
    out[3].x = q.x + 13;
    out[3].y = q.y;
    out[3].z = q.z;
    out[2].x = q.x - 13;
    out[2].y = q.y;
    out[2].z = q.z;
    return 0;
}

// Semi-transparent textured quad POLY_FT4 with vertices v[4] (transformed by the GTE) into the depth ordering table
// (depth recompute parameters in the scratchpad); flags & 1 — the texture is multiplied by colour col (code 0x2E),
// otherwise no colour change (0x2F); flags & 2 — B+F blending (tpage bits 0x20) instead of B+F/4 (0x60); tex — index
// into gTexRects, k — palette number
// Напівпрозорий текстурований чотирикутник POLY_FT4 з вершинами v[4] (їх перетворює GTE) у таблицю впорядкування за
// глибиною (параметри перерахунку глибини в scratchpad); flags & 1 — текстуру множать на колір col (код 0x2E), інакше
// без зміни кольору (0x2F); flags & 2 — змішування B+F (біти tpage 0x20) замість B+F/4 (0x60); tex — індекс у
// gTexRects, k — номер палітри
void Quad_DrawFT4(SVec16* v, s32 flags, s32 tex, s32 k, u32 col) {
    TexRect* t = &gTexRects[tex];
    u32* p = (u32*)gDisp->primNext;
    u32* ot = gDisp->ot;
    s32 otz;
    s32 z;
    s32 i;
    u32* o;
    s32 sh;

    if ((u8*)p + 0x28 >= gPrimEnd) {
        p = PrimBuf_Alloc(p, 0x28);
    }
    gte_ldv0(&v[0]);
    gte_rtps();
    gte_stsxy(&p[2]);
    gte_ldv3(&v[1], &v[2], &v[3]);
    gte_rtpt();
    gte_stsxy3(&p[4], &p[6], &p[8]);
    gte_avsz4();
    gte_stotz(&otz);
    // Depth recompute (scratchpad): +0 shift, +4 offset, +6/+E tables for near objects,
    // +18 shift correction, +1C maximum depth
    // Перерахунок глибини (scratchpad): +0 зсув, +4 зміщення, +6/+E таблиці для близьких об'єктів,
    // +18 поправка зсуву, +1C найбільша глибина
    otz <<= 2;
    z = otz;
    if (*(s32*)0x1F800004 < 0x1000) {
        sh = *(s32*)0x1F800000 + ((s8*)0x1F800018)[(z >> 11 > 0) + (z >> 12 > 0)];
        i = CLAMP0(sh, 3);
        z -= ((u16*)0x1F800006)[i] + *(s32*)0x1F800004;
        z = ((u16*)0x1F80000E)[i] + (z >> sh);
    } else {
        z -= *(s32*)0x1F800004;
        z >>= *(s32*)0x1F800000;
    }
    z = CLAMP0(z, *(s32*)0x1F80001C);
    otz = z;
    if (z < 0) {
        otz = 0;
    } else if (z > D_8005ADFC - 1) {
        otz = D_8005ADFC - 1;
    }
    o = (u32*)((otz << 2) + (u32)ot);
    p[0] = *o | 0x09000000;
    *o = (u32)p;
    if (flags & 1) {
        p[1] = col | 0x2E000000;
    } else {
        p[1] = 0x2F000000;
    }
    ((PolyFT4*)p)->u0 = t->u;
    ((PolyFT4*)p)->v0 = t->v + (t->h - 1);
    ((PolyFT4*)p)->u1 = t->u;
    ((PolyFT4*)p)->v1 = t->v;
    ((PolyFT4*)p)->u2 = t->u + (t->w - 1);
    ((PolyFT4*)p)->v2 = t->v + (t->h - 1);
    ((PolyFT4*)p)->u3 = t->u + (t->w - 1);
    ((PolyFT4*)p)->v3 = t->v;
    if (flags & 2) {
        ((PolyFT4*)p)->tpage = (t->tpage & ~0x60) | 0x20;
    } else {
        ((PolyFT4*)p)->tpage = t->tpage | 0x60;
    }
    ((PolyFT4*)p)->clut = t->clut[k];
    p += 10;
    gDisp->primNext = (u8*)p;
}

extern u8 D_80053858[][8]; // UV offsets of the four vertices / зміщення UV чотирьох вершин

// Like Quad_DrawFT4, but with colour 0 instead of col, palette 0 and UVs at offsets D_80053858[uv]
// from the corner of texture tex
// Як Quad_DrawFT4, але з кольором 0 замість col, палітрою 0 і UV зі зміщеннями D_80053858[uv]
// від кута текстури tex
void Quad_DrawFT4Black(s32 unused, SVec16* v, s32 flags, s32 tex, s32 uv) {
    TexRect* t = &gTexRects[tex];
    u8* d = D_80053858[uv];
    u32* p = (u32*)gDisp->primNext;
    u32* ot = gDisp->ot;
    s32 otz;
    s32 z;
    s32 i;
    u32* o;
    s32 sh;

    if ((u8*)p + 0x28 >= gPrimEnd) {
        p = PrimBuf_Alloc(p, 0x28);
    }
    gte_ldv0(&v[0]);
    gte_rtps();
    gte_stsxy(&p[2]);
    gte_ldv3(&v[1], &v[2], &v[3]);
    gte_rtpt();
    gte_stsxy3(&p[4], &p[6], &p[8]);
    gte_avsz4();
    gte_stotz(&otz);
    otz <<= 2;
    z = otz;
    if (*(s32*)0x1F800004 < 0x1000) {
        sh = *(s32*)0x1F800000 + ((s8*)0x1F800018)[(z >> 11 > 0) + (z >> 12 > 0)];
        i = CLAMP0(sh, 3);
        z -= ((u16*)0x1F800006)[i] + *(s32*)0x1F800004;
        z = ((u16*)0x1F80000E)[i] + (z >> sh);
    } else {
        z -= *(s32*)0x1F800004;
        z >>= *(s32*)0x1F800000;
    }
    z = CLAMP0(z, *(s32*)0x1F80001C);
    otz = z;
    if (z < 0) {
        otz = 0;
    } else if (z > D_8005ADFC - 1) {
        otz = D_8005ADFC - 1;
    }
    o = (u32*)((otz << 2) + (u32)ot);
    p[0] = *o | 0x09000000;
    *o = (u32)p;
    if (flags & 1) {
        p[1] = 0x2E000000;
    } else {
        p[1] = 0x2F000000;
    }
    ((PolyFT4*)p)->u0 = t->u + d[0];
    ((PolyFT4*)p)->v0 = t->v + d[1];
    ((PolyFT4*)p)->u1 = t->u + d[2];
    ((PolyFT4*)p)->v1 = t->v + d[3];
    ((PolyFT4*)p)->u2 = t->u + d[4];
    ((PolyFT4*)p)->v2 = t->v + d[5];
    ((PolyFT4*)p)->u3 = t->u + d[6];
    ((PolyFT4*)p)->v3 = t->v + d[7];
    if (flags & 2) {
        ((PolyFT4*)p)->tpage = (t->tpage & ~0x60) | 0x20;
    } else {
        ((PolyFT4*)p)->tpage = t->tpage | 0x60;
    }
    ((PolyFT4*)p)->clut = t->clut[0];
    p += 10;
    gDisp->primNext = (u8*)p;
}

extern s8 D_80053728[][4][2];

// Point in camera space (gVertCam entries)
// Точка в просторі камери (записи gVertCam)
typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} Vec4i;

// Fills the point of node e of object o by node kind: 3 and 6 — a bone point, 4 — the midpoint of two points,
// 5 — a point from table D_80053728 by state o->unk8 (unk5C — scale, unk58 — size)
// Заповнює точку вузла e об'єкта o за видом вузла: 3 і 6 — точка кістки, 4 — середина двох точок,
// 5 — точка з таблиці D_80053728 за станом o->unk8 (unk5C — масштаб, unk58 — розмір)
void ObjNode_UpdatePoint(TrackObj* o, ObjNode* e) {
    s8* t;
    s8* r;
    Ent14s* x;
    Point16* pt;
    Point16* pa;
    Point16* pb;
    s32 sh;
    s32 b;
    s32 v;
    s32 dx;
    s32 dy;
    Vec4i* va;
    Vec4i* vb;

    switch (e->kind) {
        case 5:
            sh = o->def->unkE >> 12;
            t = D_80053728[e->unk14][o->unk8];
            pt = gVertSxy;
            if (t[0] == -1) {
                e->unk50[3] = -1;
                return;
            }
            r = D_800536F0[t[1]];
            b = o->def->numBones - 1;
            if (r[0] != -1) {
                b = r[0];
            }
            x = &((BoneData*)o->bones[b].part)->tbl->ent[t[0]];
            v = ((Vec4i*)gVertCam)[x->v[0]].z >> sh;
            e->unk50[3] = v;
            if (v <= 0) {
                return;
            }
            if (r[1] == 1) {
                pa = &pt[x->v[r[2]]];
                ((s16*)e->unk50)[0] = pa->x;
                ((s16*)e->unk50)[1] = pa->y;
            } else {
                pa = &pt[x->v[r[2]]];
                pb = &pt[x->v[r[3]]];
                ((s16*)e->unk50)[0] = (pa->x + pb->x) / 2;
                ((s16*)e->unk50)[1] = (pa->y + pb->y) / 2;
            }
            if (o->unk8 >= 2) {
                e->unk50[2] = (o->unk8 == 2) ? 6 : 4;
                return;
            }
            pa = &pt[x->v[0]];
            {
                Point16* q = &pt[x->v[2]]; // a separate block variable: with pb the register allocation differs / окрема змінна блоку: з pb інший розподіл регістрів

                dx = abs(pa->x - q->x) >> 1;
                dy = abs(pa->y - q->y) >> 1;
            }
            e->unk50[2] = (dy < dx) ? dx : dy;
            return;
        case 6:
            e->unk4C = ((BoneData*)o->bones[o->def->numBones - 1].part)->unk10;
            *(Vec4i*)e->unk50 = ((Vec4i*)gVertCam)[e->unk4C];
            return;
        case 3:
            e->unk4C = ((BoneData*)o->bones[e->unk14].part)->unk10 + 1;
            *(Vec4i*)e->unk50 = ((Vec4i*)gVertCam)[e->unk4C];
            return;
        case 4:
            va = &((Vec4i*)gVertCam)[e->unk4C];
            vb = &((Vec4i*)gVertCam)[e->unk4E];
            e->unk50[0] = (va->x + vb->x) / 2;
            e->unk50[1] = (va->y + vb->y) / 2;
            e->unk50[2] = (va->z + vb->z) / 2;
            return;
    }
}

void ObjNode_UpdatePoint(TrackObj* o, ObjNode* e);

// Processes all nodes of the object (if unk8 > 0 — only when the list head has kind >= 5)
// Обробляє всі вузли об'єкта (якщо unk8 > 0 — лише коли голова списку має kind >= 5)
void ObjNode_UpdatePointAll(TrackObj* o) {
    s32 next;
    ObjNode* e;

    if (o->unk49 == -1) {
        return;
    }
    if (o->unk8 > 0 && gTrackObjNodes[o->unk49].kind < 5) {
        return;
    }
    e = &gTrackObjNodes[o->unk49];
    while (e != NULL) {
        next = e->next;
        ObjNode_UpdatePoint(o, e);
        if (next != -1) {
            e = &gTrackObjNodes[next];
        } else {
            e = NULL;
        }
    }
}

// Steps node e of object o for one frame (dt — frames since creation, a — camera): removal by duration, animation frame
// change, movement by kind (6, 3, 4, 1, 7, 2, 5) and wobble; bits 9–10 of the object's unk238 finish the node (unk10 =
// 4)
// Крок вузла e об'єкта o за кадр (dt — кадрів від створення, a — камера): видалення за тривалістю, зміна кадру
// анімації, рух за видом (6, 3, 4, 1, 7, 2, 5) і хитання; біти 9–10 unk238 об'єкта завершують вузол (unk10 = 4)
void TrackObjNode_Step(TrackObj* o, ObjNode* e, s32 a, u32 dt) {
    s32 done = 0;
    s32 t;
    s16* tbl;
    s32 k;

    if (e->kind != 5 && e->unk34 < dt) {
        e->unk10 = 4;
        return;
    }
    if (e->unk6D != 0 && e->kind != 5 && (u32)e->unk60 < gGameState->frame - e->unk64) {
        e->unk6C = e->unk6C == e->unk6D - 1 ? 0 : e->unk6C + 1;
        e->unk64 = gGameState->frame;
    }
    switch (e->kind) {
        case 6:
            Cam_ViewToWorld((u8* P32*)o, e->unk14v, e->unk50, a);
            func_80028E74((TrackObj*)e);
            break;
        case 3:
            Cam_ViewToWorld((u8* P32*)o, e->unk4, e->unk50, a);
            if (e->unk10 == 1) {
                e->unk14v[0] = e->unk4[0];
                e->unk14v[1] = e->unk4[1];
                e->unk14v[2] = e->unk4[2];
                e->unk10 = 2;
            }
            k = 0x8000;
            goto scale;
        case 4:
            t = ((gGameState->frame - e->frame) << 17) / e->unk34;
            Cam_ViewToWorld((u8* P32*)o, e->unk4, e->unk50, a);
            if (e->unk10 == 1) {
                e->unk10 = 2;
            }
            if (t > 0x10000) {
                t = 0x20000 - t;
            }
            Vec3_ScaleS(t, o->unk1C2, &e->unk24);
            e->unk24 >>= 10;
            e->unk28 >>= 10;
            e->unk2C >>= 10;
            break;
        case 1:
            if (e->unk14 == 3 && o->unk358 != NULL && o->unk440 != 0) {
                TrackObj_ToWorld((TrackObj*)o->unk358, D_80053670[6], e->unk4);
            } else {
                TrackObj_ToWorld(o, D_80053670[e->unk14], e->unk4);
            }
            k = 0x3333;
        scale:
            e->unk24 = e->unk4[0] - e->unk14v[0];
            e->unk28 = e->unk4[1] - e->unk14v[1];
            e->unk2C = e->unk4[2] - e->unk14v[2];
            Vec3_Scale(k, &e->unk24, &e->unk24);
            done = (o->unk238 & 0x600) != 0;
            break;
        case 7:
            e->unk24 = 0;
            e->unk2C = 0;
            e->unk10 = 2;
            break;
        case 2:
            TrackObj_ToWorld(o, D_80053670[e->unk14], e->unk4);
            if (e->unk10 == 1) {
                e->unk14v[0] = e->unk4[0];
                e->unk14v[1] = e->unk4[1];
                e->unk14v[2] = e->unk4[2];
                e->unk10 = 2;
            }
            e->unk24 = e->unk4[0] - e->unk14v[0];
            e->unk28 = e->unk4[1] - e->unk14v[1];
            e->unk2C = e->unk4[2] - e->unk14v[2];
            Vec3_Scale(0x4CCC, &e->unk24, &e->unk24);
            done = (o->unk238 & 0x600) != 0;
            func_80028E74((TrackObj*)e);
            break;
        case 5:
            TrackObj_StepNodeKind2(o, (Unk2A8E4*)e, dt, a);
            break;
    }
    if (e->kind != 5) {
        if (e->unk3D != 0) {
            tbl = (s16*)gSinCosTbl;
            e->unk24 += Fix_MulInl(tbl[((gTrackObjList.unkC & 0xFFF) << 1) | 1] << 4, e->unk40);
            e->unk2C += Fix_MulInl(tbl[(gTrackObjList.unkC & 0xFFF) << 1] << 4, e->unk40);
        }
        e->unk14v[0] += e->unk24;
        e->unk14v[1] += e->unk28;
        e->unk14v[2] += e->unk2C;
    }
    if (done) {
        e->unk10 = 4;
    }
}

extern u16 D_800538B0[]; // texture numbers / номери текстур
// Draws node e of object o for camera a by kind: 6 — a square with the regular texture 9 (blinks with dt),
// 3, 1, 4 — a segment from point unk4 (trails, rays), 7 — a square growing with dt, 2 — a trail
// by the object's speed (only once per frame: bit 2 in *res) and a square
// Малює вузол e об'єкта o для камери a за видом: 6 — квадрат зі звичайною текстурою 9 (блимає за dt),
// 3, 1, 4 — відрізок від точки unk4 (сліди, промені), 7 — квадрат, що зростає з dt, 2 — слід
// за швидкістю об'єкта (лише раз на кадр: біт 2 у *res) і квадрат
void TrackObjNode_Draw(TrackObj* o, ObjNode* e, u32 dt, s32 a, s32* res) {
    SVec16 q;
    SVec16 v[4];
    s32 d[3];
    s32 k;
    s32 m;

    switch (e->kind) {
        case 6:
            Quad_RotatedVerts((s16*)v, e->unk44, e->unk38, e->unk3E + 0x19);
            Quad_DrawFT4(v, 0, 9, dt & 1, 0x6432);
            break;
        case 3:
            k = D_800538B0[o->unk216];
            Cam_WorldToView(e->unk4, &q, a);
            d[0] = e->unk14v[0] - e->unk24;
            d[1] = e->unk14v[1] - e->unk28;
            d[2] = e->unk14v[2] - e->unk2C;
            if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                Quad_DrawFT4(v, 0, 2, k, 0);
            }
            break;
        case 1:
            Cam_WorldToView(e->unk4, &q, a);
            d[0] = e->unk14v[0] - e->unk24;
            d[1] = e->unk14v[1] - e->unk28;
            d[2] = e->unk14v[2] - e->unk2C;
            if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                Quad_DrawFT4(v, 2, 3, 0, 0x6464);
            }
            break;
        case 4:
            Cam_WorldToView(e->unk4, &q, a);
            d[0] = e->unk4[0] - e->unk24;
            d[1] = e->unk4[1] - e->unk28;
            d[2] = e->unk4[2] - e->unk2C;
            if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                Quad_DrawFT4Black((s32)e, v, 2, 8, e->unk68[e->unk6C]);
            }
            break;
        case 7:
            if (e->flags & 1) {
                k = D_800538B0[o->unk216];
                k += o->unk1E0.w <= 0x7FFFF;
            } else {
                k = dt > (e->unk34 >> 1);
            }
            if (e->unk44[2] < 0) {
                e->unk10 = 4;
            }
            Quad_RotatedVerts((s16*)v, e->unk44, e->unk38, e->unk3E + (dt >> 1));
            Quad_DrawFT4(v, 0, 2, k, 0);
            break;
        case 2:
            k = D_800538B0[o->unk216];
            m = e->unk14 == 2 ? 4 : 8;
            if ((o->unk234 & m) && !(*res & 4)) {
                Vec3_ScaleS(((gGameState->frame - e->frame) << 17) / e->unk34, o->unk1C2, &e->unk24);
                d[0] = e->unk4[0] - (e->unk24 >> 10);
                d[1] = e->unk4[1] - (e->unk28 >> 10);
                d[2] = e->unk4[2] - (e->unk2C >> 10);
                *res |= 4;
                Cam_WorldToView(e->unk4, &q, a);
                if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                    Quad_DrawFT4(v, 0, 1, k == 2, 0x6432);
                }
            }
            if (e->unk14 == 0) {
                k += dt >= 0x4C;
                Quad_RotatedVerts((s16*)v, e->unk44, e->unk38, e->unk3E + dt);
                Quad_DrawFT4(v, 0, 2, k, 0x6432);
            }
            break;
    }
}

// Removes node e from the list of object o (prev — the previous one or NULL) and decrements its kind counter in flags
// Вилучає вузол e зі списку об'єкта o (prev — попередній або NULL) і зменшує лічильник його виду у flags
void ObjNode_Remove(TrackObj* o, ObjNode* prev, ObjNode* e, s32 next) {
    switch (e->kind) {
        case 1:
        case 3:
            o->flags = (o->flags & ~0x06000000) | (((((o->flags >> 25) & 3) - 1) & 3) << 25);
            break;
        case 7:
            o->flags = (o->flags & ~0x00780000) | (((((o->flags >> 19) & 0xF) - 1) & 0xF) << 19);
            break;
        case 2:
            if (e->unk14 == 2) {
                o->flags = (o->flags & ~0x01800000) | (((((o->flags >> 23) & 3) - 1) & 3) << 23);
            } else {
                o->flags = (o->flags & ~0x00780000) | (((((o->flags >> 19) & 0xF) - 1) & 0xF) << 19);
            }
            break;
        case 5:
            func_8002820C(o);
            break;
        case 4:
            o->flags = (o->flags & 0x3FFFFFFF) | (((o->flags >> 30) - 1) << 30);
            break;
        case 6:
            break;
    }
    e->flags = 0;
    e->kind = 0;
    e->unk10 = 0;
    e->next = -1;
    if (prev != NULL) {
        prev->next = next;
    } else {
        o->unk49 = next;
    }
}

void func_8002A8E4(u32 t, Unk2A8E4* o) {
    if (D_800536D0[o->unk61] < t) {
        o->unk30 = gGameState->frame;
        if (o->unk61 == 0) {
            o->flags = (o->flags & ~0x3C00) | 0x800;
        } else {
            o->flags = (o->flags & ~0x3C00) | 0x800;
            if (--o->unk61 == 0) {
                o->unk61 = 2;
            }
        }
    }
}

extern u16 D_800541D4[][4];
void func_8001836C(s32 i);
void func_800182B0(s32 i);

// Step of node e of a variety 2 object: resets the node state if the model has no pair or the angle of the k-th axis is
// too large; while the state is non-zero — holds bits 28–29 of flags and the player's sound. 0 — the node has finished
// Крок вузла e об'єкта різновиду 2: скидає стан вузла, якщо модель не має пари або кут k-ї осі завеликий; поки стан не
// нуль — тримає біти 28–29 flags і звук гравця. 0 — вузол завершився
s32 TrackObj_StepNodeKind2(TrackObj* o, Unk2A8E4* e, u32 t, s32 k) {
    u32 kind = (o->def->unkE & 0x78) >> 3;
    TrackObj* p;
    struct Racer* m;

    func_8002A8E4(t, e);
    if (kind != 2) {
        return 1;
    }
    p = o; // in the original, probably a cast to another type: a separate register / в оригіналі, мабуть, приведення до іншого типу: окремий регістр
    m = p->model;
    if (m->u25C.animClass >= 3 || (D_800541D4[m->anim][1] == 0 && m->anim == 0)) {
        e->flags &= ~0x3C00;
        p->flags &= ~0x10000000;
        p->flags &= ~0x20000000;
        if (p->unkAC < gGameState->numPlayers) {
            func_8001836C(p->unkAC);
        }
    }
    if ((p->unk2C[k] << 10) >> 16 >= 0x24) {
        e->flags &= ~0x3C00;
    }
    if (((e->flags >> 10) & 0xF) == 0) {
        return 0;
    }
    o->flags |= 0x10000000;
    o->flags |= 0x20000000;
    if (p->unkAC < gGameState->numPlayers) {
        func_800182B0(p->unkAC);
    }
    return 1;
}

// Draws the sprite node e of object o: for o->unk8 < 2 recomputes size unk58 with perspective by depth z
// (at least 12), for col != 0 doubles it; the square is rotated by angle (c[0] + c[1]) << 3, texture tex,
// colour from D_800536C4[col]
// Малює вузол-спрайт e об'єкта o: для o->unk8 < 2 перераховує розмір unk58 з перспективою за глибиною z
// (не менше 12), для col != 0 подвоює його; квадрат повернуто на кут (c[0] + c[1]) << 3, текстура tex,
// колір із D_800536C4[col]
void ObjNode_DrawSprite(TrackObj* o, Unk2AB14* e) {
    s32 lim = gGeomScreen;
    SVec16 v[4];
    TexRect* t;

    if (e->state == 0 || e->z <= 0) {
        return;
    }
    if (o->unk8 < 2) {
        e->size = e->unk58 << 1;
        if (lim >> 2 < e->z) {
            e->unk58 = Fix12_MulInl((e->unk58 << 12) / e->z, lim << 12) >> 12;
        }
        if ((e->size < e->unk58 ? e->unk58 : e->size) >= 6) {
            e->unk58 = (e->size < e->unk58 ? e->unk58 : e->size) << 1;
        } else {
            e->unk58 = 12;
        }
    }
    if (e->col != 0) {
        e->unk58 <<= 1;
    }
    e->c[2] = 0;
    Quad_RotatedVerts((s16*)v, e->c, ((e->c[0] + e->c[1]) << 19) >> 16, e->unk58);
    t = &gTexRects[e->tex];
    Prim_AddFT4(v[0].x, v[0].y, v[1].x, v[1].y, v[3].x, v[3].y, v[2].x, v[2].y,
                t->u, t->v, t->u + t->w - 1, t->v, t->u + t->w - 1, t->v + t->h - 1, t->u, t->v + t->h - 1,
                t->tpage, t->clut[0], 1, D_800536C4[e->col], 3, e->z);
}
