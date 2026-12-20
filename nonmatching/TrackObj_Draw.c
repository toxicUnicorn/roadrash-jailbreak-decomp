// Draft of TrackObj_Draw (trackobj, 832 instructions): control flow and calls reproduced, length 831, but 132
// difference blocks — mostly register allocation in the polygon loop: the original has frame 0x88 (kind and fl on the
// stack at 0x40/0x44, the polygon cursor at 0x5C, part at 0x50), ours 0x78. Fields ModelDef 0x2C/0x30, TrackObj
// 0x34/0x4A/0x228 and the polygon format (0x14 bytes: w0 — uv1 and flags (bit 31 — no culling, bit 29 — quad, bit 23 —
// second texture set), +4 uv0, +6 palette index, +8/+A uv3/uv2, +C..+12 vertices) are still unnamed. Vertex order in
// primitives: 0, 1, 3, 2.
// Put in place of INCLUDE_ASM in trackobj.c (all declarations below are needed because the function is at the start of
// the TU)
// Чернетка TrackObj_Draw (trackobj, 832 інструкції): потік керування й виклики відтворено, довжина 831, але 132 блоки
// розбіжностей — здебільшого розподіл регістрів у циклі полігонів: оригінал має кадр 0x88 (kind і fl на стеку
// 0x40/0x44, курсор полігонів на 0x5C, частина — 0x50), у нас 0x78. Поля ModelDef 0x2C/0x30, TrackObj 0x34/0x4A/0x228 і
// формат полігона (0x14 байт: w0 — uv1 і прапорці (біт 31 — без відсікання, біт 29 — чотирикутник, біт 23 — другий
// набір текстур), +4 uv0, +6 індекс палітри, +8/+A uv3/uv2, +C..+12 вершини) ще без назв. Порядок вершин у примітивах:
// 0, 1, 3, 2.
// Ставити на місце INCLUDE_ASM у trackobj.c (усі оголошення нижче потрібні, бо функція на початку TU)
// Texture placement in the VRAM grid (gTexLayouts, 8 bytes), as in ptx.c
// Розміщення текстури в сітці VRAM (gTexLayouts, 8 байтів), як у ptx.c
typedef struct {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ u8 cols;
    /* 0x5 */ u8 pad5;
    /* 0x6 */ u8 w;
    /* 0x7 */ u8 pad7;
} TexGrid;

extern TexGrid gTexLayouts[][22];
void Model_DrawVertSprite(TrackObj* o);
void ObjNode_UpdatePointAll(TrackObj* o);

// Screen coordinates of three vertices in SXY0..SXY2 (store order 0, 2, 1)
// Екранні координати трьох вершин у SXY0..SXY2 (порядок запису 0, 2, 1)
#define gte_ldsxy3(r0, r1, r2) __asm__ volatile("mtc2\t%0, $12\n\tmtc2\t%2, $14\n\tmtc2\t%1, $13" : : "r"(r0), "r"(r1), "r"(r2))
#define gte_nclip() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B400006")
#define gte_stopz(r0) __asm__ volatile("swc2\t$24, 0(%0)" : : "r"(r0) : "memory")
extern u8* gAnimGrps;
extern u8* gShadowTex;
void TrackObj_DrawShadow(TrackObj* o, s32 k, s32* a, s16* b);
void Obj_DrawShadowQuad(TrackObj* o, s32 b, s32* pos, s16* n);
void Model_DrawMidSprite(TrackObj* o);

// Field at a raw offset (parts of structs not yet named)
// Поле за сирим зміщенням (ділянки структур, що ще не мають назв)
#define FLD(p, T, off) (*(T*)((u8*)(p) + (off)))

// Scratchpad tables for recomputing depth and colours (see Model_DrawVertSprite)
// Таблиці scratchpad для перерахунку глибини й кольорів (див. Model_DrawVertSprite)
#define SPAD_CLUT ((u32*)0x1F8000A0) // palette words for polygon field +6 / слова палітр для поля +6 полігона
#define SPAD_COL ((u32*)0x1F800020) // lighting colours / кольори освітлення
#define SPAD_LIT ((u8*)0x1F800140) // vertex lighting level / рівень освітлення вершини

// Depth z to an ot table cell index (parameters in scratchpad, as in Prim_AddFT4)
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
// palettes in scratchpad (texture set gModelVars[o->0x4A]) and for each bone outputs the mesh polygons: textured
// triangles and quads, with back-face culling (nclip) and culling of vertices behind the screen; with a lighting table
// (def->0x30) — Gouraud variants. At the end — the shadow (TrackObj_DrawShadow for a single player, otherwise
// Obj_DrawShadowQuad)
// Малює модель об'єкта o для гравця k: спершу допоміжні частини за видом (def->unkE біти 3..6), потім готує в
// scratchpad палітри (набір текстур gModelVars[o->0x4A]) і для кожної кістки виводить полігони сітки: трикутники й
// чотирикутники з текстурою, з відсіканням задніх граней (nclip) і вершин за екраном; із таблицею освітлення
// (def->0x30) — гуро-варіанти. Наприкінці — тінь (TrackObj_DrawShadow для одного гравця, інакше Obj_DrawShadowQuad)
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
        ext = (u16*)(FLD(o->def, s32, 0x30) + 4);
    }
    if (kind == 5 && o->unk8 >= 6) {
        r = FLD(o, u8*, 0x34);
        if (*(u16*)(*(u8**)(gAnimGrps + r[0x239] * 12 + 8) + r[0x23E + r[0x23A]] * 12 + 8) != 0 &&
            FLD(FLD(r, u8*, 0x21C), s32, 0x10) >= 9) {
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
            idx = (fl >> 12) & 0x3F;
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
                      (gTexLayouts[gGameState->numPlayers - 1][14].x +
                       idx % gTexLayouts[gGameState->numPlayers - 1][14].cols * gTexLayouts[gGameState->numPlayers - 1][14].w +
                       0x280) >> 4)
                     << 16;
        tpage = *(u16*)(tex + 8) << 16;
        clut = tex[2] | (tex[3] << 8);
        if (kind == 2) {
            tpg[0] = tpage;
            clt[0] = clut;
            clt[1] = 0;
            tpg[1] = *(u16*)(gShadowTex + 8) << 16;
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
    col = SPAD_COL[c];
    bone = o->bones;
    pts = gVertSxy;
    sh = o->def->unkE >> 12;
    p = (u32*)gDisp->primNext;
    ot = gDisp->ot;
    for (part = 0; part < o->def->numBones; part++, bone++) {
        polys = FLD(bone->part, u32*, 0x14);
        n = polys[0];
        if ((u32)p + n * 0x34 >= gPrimEnd) {
            p = PrimBuf_Alloc(p, n * 0x34);
        }
        for (poly = (u16*)(polys + 1); n != 0; n--, poly += 10) {
            w = *(u32*)poly;
            if (kind == 2) {
                tpage = tpg[(w >> 23) & 1];
                clut = clt[(w >> 23) & 1];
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
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[4] = *p1;
                    p[5] = ((w & 0xFFFF) + clut) | tpage;
                    p[6] = *p3;
                    ((u16*)p)[0xE] = poly[5] + clut;
                    p[8] = *p2;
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
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[5] = *p1;
                    p[6] = ((w & 0xFFFF) + clut) | tpage;
                    p[8] = *p3;
                    ((u16*)p)[0x12] = poly[5] + clut;
                    p[11] = *p2;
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
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[4] = *p1;
                    p[5] = ((w & 0xFFFF) + clut) | tpage;
                    p[6] = *p2;
                    ((u16*)p)[0xE] = poly[4] + clut;
                    p += 8;
                } else {
                    p[0] = ot[otz] | 0x09000000;
                    ot[otz] = (u32)p;
                    p[1] = VTX_COL(ext, poly[6]) | 0x34000000;
                    p[4] = VTX_COL(ext, poly[7]);
                    p[7] = VTX_COL(ext, poly[8]);
                    p[2] = *p0;
                    p[3] = (poly[2] + clut) | SPAD_CLUT[poly[3]];
                    p[5] = *p1;
                    p[6] = ((w & 0xFFFF) + clut) | tpage;
                    p[8] = *p2;
                    ((u16*)p)[0x12] = poly[4] + clut;
                    p += 10;
                }
            }
        }
    }
    gDisp->primNext = (u8*)p;
    if ((fl >> 7) & 1) {
        r = FLD(o, u8*, 0x34);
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
