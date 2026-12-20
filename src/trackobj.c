#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "modelvar.h"
#include "inline_c.h"
#include "trackobj.h"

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
    z = CLAMP0(z, *(s32*)0x1F80001C);
    return z;
}

// Field at a raw offset (parts of structures that are not named yet)
// Поле за сирим зміщенням (ділянки структур, що ще не мають назв)
#define FLD(p, T, off) (*(T*)((u8*)(p) + (off)))
#define FLDP(p, T, off) (*(T P32*)((u8*)(p) + (off))) // a pointer field (T is a pointer type) / поле-покажчик (T — тип покажчика)

extern TexGrid gTexLayouts[][22];
void Model_DrawVertSprite(TrackObj* o);
void ObjNode_UpdatePointAll(TrackObj* o);

// Screen coordinates of three vertices in SXY0..SXY2 (store order 0, 2, 1)
// Екранні координати трьох вершин у SXY0..SXY2 (порядок запису 0, 2, 1)
#ifndef PC_PORT
#define gte_ldsxy3(r0, r1, r2) __asm__ volatile("mtc2\t%0, $12\n\tmtc2\t%2, $14\n\tmtc2\t%1, $13" : : "r"(r0), "r"(r1), "r"(r2))
#define gte_nclip() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B400006")
#define gte_stopz(r0) __asm__ volatile("swc2\t$24, 0(%0)" : : "r"(r0) : "memory")
#endif // PC_PORT
extern ModelVar* P32 gShadowTex;
void TrackObj_DrawShadow(TrackObj* o, s32 k, s32* a, s16* b);
void Obj_DrawShadowQuad(TrackObj* o, s32 b, s32* pos, s16* n);
void Model_DrawMidSprite(TrackObj* o);

// Scratchpad tables for recomputing depth and colours (see Model_DrawVertSprite)
// Таблиці scratchpad для перерахунку глибини й кольорів (див. Model_DrawVertSprite)
#define SPAD_CLUT ((u32*)0x1F8000A0) // palette words for the polygon's +6 field / слова палітр для поля +6 полігона
#define SPAD_COL ((u32*)0x1F800020) // lighting colours / кольори освітлення
#define SPAD_LIT ((u8*)0x1F800140) // vertex lighting level / рівень освітлення вершини

// Flags of a model object (Racer.flags0…)
// Прапорці об'єкта-моделі (Racer.flags0…)
typedef struct {
    u32 b0 : 5;
    u32 shadeMode : 2; // not 0 — shade levels are halved / не 0 — рівні затінення діляться навпіл
    u32 shadow : 1; // draw the shadow / малювати тінь
    u32 b8 : 2;
    u32 rowPal : 1; // the palette is taken from the shared VRAM rows / палітру взято зі спільних рядків VRAM
    u32 flat : 1; // no lighting; the palette is chosen by the rider's animation state / без освітлення; палітру вибирає стан
    u32 palIdx : 6;
    u32 midSprite : 1;
    u32 b19 : 13;
} TrackObjFlags;

// Mesh polygon (0x14 bytes)
// Полігон сітки (0x14 байтів)
typedef struct {
    /* 0x00 */ u32 w; // low 16 bits — uv1; bit 31 — no culling, bit 29 — quad, bit 23 — second texture set / молодші 16 бітів — uv1; біт 31 — без відсікання, біт 29 — чотирикутник, біт 23 — другий набір текстур
    /* 0x04 */ u16 uv0;
    /* 0x06 */ u16 pal; // index into SPAD_CLUT / індекс у SPAD_CLUT
    /* 0x08 */ u16 uv2;
    /* 0x0A */ u16 uv3;
    /* 0x0C */ u16 v[4]; // vertices / вершини
} MeshPoly;

#define SPAD_SHADE_SHIFT (*(s32*)0x1F80020C) // shift of the shade levels / зсув рівнів затінення

// Lighting colour of polygon vertex i for Gouraud primitives
// Колір освітлення вершини i полігона для гуро-примітивів
#ifdef PC_PORT
#define POLY_VTX_COL(i) (sShadeCol[SPAD_LIT[ext[poly->v[i]]] & 31])
#else
#define POLY_VTX_COL(i) (SPAD_COL[SPAD_LIT[ext[poly->v[i]]] >> SPAD_SHADE_SHIFT])
#endif
#define POLY_UV0_CLUT ((poly->uv0 + clut) | SPAD_CLUT[poly->pal])
// Depth of the vertex whose screen coordinates are at address sxy (a gVertSxy entry is 4 bytes, a gVertCam one is 16)
// Глибина вершини, чиї екранні координати лежать за адресою sxy (запис gVertSxy має 4 байти, gVertCam — 16)
#define SXY_DEPTH(sxy) (*(s32*)((sxy) * 4 + zBase))

// Puts the CLUT word of shared palette idx (layout 14 of the current player count) into the first scratchpad entry
// Кладе слово CLUT спільної палітри idx (розміщення 14 для поточної кількості гравців) у перший запис scratchpad
static inline void Spad_SetSharedClut(s32 idx) {
    *SPAD_CLUT = ((0x1FF - idx / 3) << 6 |
                  (gTexLayouts[gGameState->numPlayers - 1][14].x +
                   idx % gTexLayouts[gGameState->numPlayers - 1][14].cols * gTexLayouts[gGameState->numPlayers - 1][14].w +
                   0x280) >> 4)
                 << 16;
}

// Shadow of object obj (TrackObj or Racer): on the plane of its owner, or at its own position
// Тінь об'єкта obj (TrackObj або Racer): на площині власника або за власною позицією
static inline void Obj_DrawShadow(void* obj, s32 k, s32 kind) {
    TrackObj* o = obj;
    Racer* owner = o->owner;
    s32* pos;
    s16* up;

    if (owner != NULL) {
        pos = owner->basePos;
        up = owner->baseRot[1];
    } else {
        up = o->unk204[1];
        if (kind == 3 || ((kind == 1 || kind == 4) && !(o->moveFlags & 0x40000000))) {
            pos = o->pos;
        } else {
            pos = o->basePos;
        }
    }
    if (gGameState->numPlayers == 1) {
        TrackObj_DrawShadow(o, k, pos, up);
    } else {
        Obj_DrawShadowQuad(o, k, pos, up);
    }
}

#ifdef PC_PORT
// The game darkens a whole model in the zones it marks under trees and in tunnels, and under trees it does so at random
// (Obj_UpdateShade), so riders and cars flickered, and were dark or light regardless of the road under them. Here a
// model takes its shade from the light baked into the road below it (Port_RoadLight), so it darkens where the shade is
// seen. CLASSIC lighting in the settings keeps the game's way
// Гра затемнює всю модель у позначених зонах під деревами й у тунелях, причому під деревами — навмання
// (Obj_UpdateShade), тож гонщики й машини мерехтіли і були темними чи світлими незалежно від дороги під ними. Тут
// модель бере тінь зі світла, записаного в дорогу під нею (Port_RoadLight), тому темнішає там, де тінь видно.
// Освітлення CLASSIC у налаштуваннях лишає спосіб гри
#define SHADE_FULL 0.5f // the road this much darker than in full light puts the model in full shade / дорога, темніша на стільки за повне світло, дає моделі повну тінь
#define SHADE_FADE 0.4 // seconds from light to shade at most / секунд від світла до тіні, не швидше
#define SHADE_FORGET 0.5 // an object not drawn for so long starts with its shade at once / об'єкт, якого стільки не малювали, починає одразу зі своєю тінню

static u32 sShadeCol[32]; // SPAD_COL for the object being drawn / SPAD_COL для об'єкта, який малюємо

// Shade of object o: 0 — light, 1 — full shade; mode — the game's own shadeMode
// Тінь об'єкта o: 0 — світло, 1 — повна тінь; mode — shadeMode самої гри
static float Shade_Get(TrackObj* o, s32 mode) {
    static struct {
        TrackObj* obj;
        float shade;
        float want;
        double time;
    } sObj[128];
    const double now = PortClock_Seconds();
    s32 slot = -1;
    s32 oldest = 0;
    s32 fresh;
    s32 i;

    if (!Port_SmoothLighting()) {
        return mode != 0;
    }
    if (o->owner != NULL) { // a rider has the shade of the bike / гонщик має тінь мотоцикла
        o = (TrackObj*)o->owner;
    }
    for (i = 0; i < 128; i++) {
        if (sObj[i].obj == o) {
            slot = i;
            break;
        }
        if (sObj[i].time < sObj[oldest].time) {
            oldest = i;
        }
    }
    fresh = slot < 0 || now - sObj[slot].time > SHADE_FORGET;
    if (slot < 0) {
        slot = oldest;
        sObj[slot].obj = o;
    }
    if (fresh || now - sObj[slot].time > 0.008) { // once a frame / раз на кадр
        float light = Port_RoadLight(o->pos);
        float step = (float)((now - sObj[slot].time) / SHADE_FADE);
        float d;

        if (light >= 0.0f) {
            float s = (1.0f - light) / SHADE_FULL;

            sObj[slot].want = s > 1.0f ? 1.0f : s;
        } else if (fresh) {
            sObj[slot].want = mode == 1; // no road below: a tunnel by the game's mark / дороги внизу немає: тунель за позначкою гри
        } // otherwise as it was: off the road, in a jump / інакше як було: поза дорогою, у стрибку
        d = sObj[slot].want - sObj[slot].shade;
        if (fresh || (d <= step && d >= -step)) {
            sObj[slot].shade = sObj[slot].want;
        } else {
            sObj[slot].shade += d > 0.0f ? step : -step;
        }
        sObj[slot].time = now;
    }
    return sObj[slot].shade;
}

// Fills sShadeCol for object o; a flat one has no lighting and no shade
// Заповнює sShadeCol для об'єкта o; плаский не має ні освітлення, ні тіні
static void Shade_Update(TrackObj* o, s32 mode, s32 flat) {
    const s32 t = flat ? 0 : (s32)(Shade_Get(o, mode) * 256.0f);
    s32 i;

    for (i = 0; i < 32; i++) {
        u32 a = SPAD_COL[i];
        u32 b = SPAD_COL[i >> 1];
        u32 rb = ((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t) >> 8;
        u32 g = ((a & 0xFF00) * (256 - t) + (b & 0xFF00) * t) >> 8;

        sShadeCol[i] = (rb & 0xFF00FF) | (g & 0xFF00);
    }
}
#endif

#ifdef PC_PORT
// Faces of the model being drawn, with their exact depth. The ordering table has one entry for a range of depths, and
// in it the faces came in the order of the model: the near and the far side of a rider's neck changed places from frame
// to frame, and the neck flickered. Here the faces of one entry are drawn from the farthest to the nearest
// Грані моделі, яку малюємо, з точною глибиною. Таблиця впорядкування має один запис на діапазон глибин, і в ньому
// грані йшли в порядку моделі: ближній і дальній боки шиї гонщика щокадру мінялися місцями, і шия мерехтіла. Тут грані
// одного запису малюємо від найдальшої до найближчої
static struct {
    s32 key;
    s32 z;
    u32* prim;
} sSort[1024];
static s32 sSortNum;

// Adds the collected faces to ot: the last one added to an entry is drawn first, so the nearest are added first
// Додає зібрані грані в ot: останню додану до запису малюємо першою, тож першими додаємо найближчі
static void ModelSort_Link(u32* ot) {
    s32 gap;
    s32 i;

    for (gap = sSortNum / 2; gap > 0; gap /= 2) {
        for (i = gap; i < sSortNum; i++) {
            s32 key = sSort[i].key;
            s32 z = sSort[i].z;
            u32* prim = sSort[i].prim;
            s32 j = i;

            // equal depths keep the original order / однакові глибини зберігають початковий порядок
            while (j >= gap && (sSort[j - gap].key > key || (sSort[j - gap].key == key && sSort[j - gap].prim > prim))) {
                sSort[j] = sSort[j - gap];
                j -= gap;
            }
            sSort[j].key = key;
            sSort[j].z = z;
            sSort[j].prim = prim;
        }
    }
    for (i = 0; i < sSortNum; i++) {
        sSort[i].prim[0] |= ot[sSort[i].z];
        ot[sSort[i].z] = (u32)sSort[i].prim;
    }
    sSortNum = 0;
}

// Face p of len words for ordering table entry z / Грань p з len слів для запису z таблиці впорядкування
#define MODEL_LINK(len)                                                      \
    {                                                                        \
        p[0] = len;                                                          \
        sSort[sSortNum].key = key;                                           \
        sSort[sSortNum].z = z;                                               \
        sSort[sSortNum].prim = p;                                            \
        if (++sSortNum == (s32)(sizeof(sSort) / sizeof(sSort[0]))) {         \
            ModelSort_Link(ot);                                              \
        }                                                                    \
    }
#else
#define MODEL_LINK(len)     \
    {                       \
        p[0] = ot[z] | len; \
        ot[z] = (u32)p;     \
    }
#endif

// Draws the model of object o for player k: first the auxiliary parts by kind (def->unkE bits 3..6), then prepares
// palettes in the scratchpad (texture set gModelVars[o->var]) and for each bone outputs the mesh polygons: textured
// triangles and quads, with back-face culling (nclip) and culling of vertices behind the screen; with a lighting table
// (def->unk30) — the Gouraud variants. At the end — the shadow. Vertex order in the quads: 0, 1, 3, 2
// Малює модель об'єкта o для гравця k: спершу допоміжні частини за видом (def->unkE біти 3..6), потім готує в
// scratchpad палітри (набір текстур gModelVars[o->var]) і для кожної кістки виводить полігони сітки: трикутники й
// чотирикутники з текстурою, з відсіканням задніх граней (nclip) і вершин за екраном; із таблицею освітлення
// (def->unk30) — гуро-варіанти. Наприкінці — тінь. Порядок вершин у чотирикутниках: 0, 1, 3, 2
void TrackObj_Draw(TrackObj* o, s32 k) {
    // Texture sets of the object (only two of the four are used)
    // Набори текстур об'єкта (з чотирьох використано лише два)
    s32 cluts[4];
    s32 tpages[4];
    s32 nclip;
    s32 sh;
    u32 zBase;
    Bone* bone;
    s32 kind;
    TrackObjFlags fl;
    s32 lit;
    u32 col;
    s32 part;
    s32 tpage;
    s32 clut;
    u16* ext;
    Point16* pts;
    u32* p;
    u32* ot;
    ModelVar* var;
    s32 n;
    s32 i;

    kind = (o->def->info & 0x78) >> 3;
    fl = *(TrackObjFlags*)&o->flags;
    ext = NULL;
    if (o->def->unk30 != NULL) {
        ext = (u16*)(o->def->unk30 + 4);
    }
    if (kind == 5 && o->variant >= 6) {
        Racer* r = o->owner;

        if (gAnimGrps[r->u238.anim.grp].recs[r->animQueue[r->u238.anim.step]].c != 0 && (s32)r->inst->time >= 9) {
            Model_DrawVertSprite(o);
        }
    }
    if (o->firstNode != -1 && (o->variant < 2 || gTrackObjNodes[o->firstNode].kind == 5 || gTrackObjNodes[o->firstNode].kind == 6)) {
        ObjNode_UpdatePointAll(o);
    }
    if (kind == 2 && fl.midSprite && o->variant == 0) {
        Model_DrawMidSprite(o);
    }
    var = &gModelVars[o->var];
    if (fl.rowPal) {
        if (!fl.flat) {
            Spad_SetSharedClut(fl.palIdx);
        } else {
            s32 d = 0;
            s32 first;
            s32 idx;

            if (kind == 2) {
                d = -1;
            }
            first = (u32)(o->state - 9) < 9 ? 0x2D : 0x2C;
            if ((u32)(o->state - 9) < 9) {
                idx = d * 2 + first;
            } else {
                idx = first + d;
            }
            Spad_SetSharedClut(idx);
        }
        tpage = var->tpage << 16;
        clut = var->clutX | (var->clutY << 8);
        if (kind == 2) {
            tpages[0] = tpage;
            cluts[0] = clut;
            tpages[1] = gShadowTex->tpage << 16;
            cluts[1] = 0;
        }
    } else {
        u16 wd = var->page.val;
        u16 base = var->texX;

        for (i = 0; i < 40; i++) {
            s32 x = base + ((i & ((wd >> 2) & 3)) << 4);
            s32 y = i >> (wd & 3);

            SPAD_CLUT[i] = ((((wd >> 4) & 0x1FF) - y) << 6 | x >> 4) << 16;
        }
        tpage = var->tpage << 16;
        clut = var->clutX | (var->clutY << 8);
    }
    SPAD_SHADE_SHIFT = fl.shadeMode && !fl.flat;
    lit = !(gGameState->raceMode & 0x10) && ext != NULL && !fl.flat;
    i = (gSceneLight.shade + (kind == 3) * 8) >> SPAD_SHADE_SHIFT;
#ifdef PC_PORT
    Shade_Update(o, fl.shadeMode, fl.flat);
    col = sShadeCol[(gSceneLight.shade + (kind == 3) * 8) & 31];
#else
    col = SPAD_COL[i];
#endif
    bone = o->bones;
    pts = gVertSxy;
    p = (u32*)gDisp->primNext;
    sh = o->def->info >> 12;
    zBase = (u32)gVertCam + (2 - (u32)pts) * 4;
    ot = gDisp->ot;
    for (part = 0; part < o->def->numBones; part++, bone++) {
        u8* mesh = bone->part;
        MeshPoly* poly;

        n = *FLDP(mesh, u32*, 0x14);
        if ((u8*)(p + n * 13) >= (u8*)gPrimEnd) {
            p = PrimBuf_Alloc(p, n * 0x34);
        }
        for (poly = (MeshPoly*)(FLDP(mesh, u32*, 0x14) + 1); n != 0; n--, poly++) {
            u32 w;
            s32 z;
#ifdef PC_PORT
            s32 key;
#endif
            u8 c0;
            u8 c1;
            u8 c2;
            // First two vertex numbers in one word, then the address of the screen coordinates, then the coordinates
            // Спершу два номери вершин в одному слові, потім адреса екранних координат, потім самі координати
            u32 p0;
            u32 p1;
            u32 p2;
            u32 p3;

            w = poly->w;
            if (kind == 2) {
                tpage = tpages[(w >> 23) & 1];
                clut = cluts[(w >> 23) & 1];
            }
            p0 = *(u32*)&poly->v[0];
            p2 = *(u32*)&poly->v[2];
            p1 = (p0 >> 16) * 4 + (u32)pts;
            p0 = (p0 & 0xFFFF) * 4 + (u32)pts;
            p3 = p2 >> 16;
            p2 = (p2 & 0xFFFF) * 4 + (u32)pts;
            p3 = p3 * 4 + (u32)pts;
#ifdef PC_PORT
            // the original counts the third vertex twice and leaves out the fourth: the middle of the face is elsewhere
            // оригінал рахує третю вершину двічі й пропускає четверту: середина грані насправді не там
            key = SXY_DEPTH(p0) + SXY_DEPTH(p1) + SXY_DEPTH(p2);
            key = (w & 0x20000000) ? key + SXY_DEPTH(p3) : key + key / 3;
            z = key >> (sh + 2);
#else
            z = (SXY_DEPTH(p0) + SXY_DEPTH(p1) + SXY_DEPTH(p2) + SXY_DEPTH(p2)) >> (sh + 2);
#endif
            z = Otz_FromZ(z);
            p0 = *(u32*)p0;
            p1 = *(u32*)p1;
            p2 = *(u32*)p2;
            if ((s32)w >= 0) {
                gte_ldsxy3(p0, p1, p2);
                gte_nclip();
                gte_stopz(&nclip);
                if (nclip < 0) {
                    continue;
                }
            }
            c0 = gVertClip[poly->v[0]];
            c1 = gVertClip[poly->v[1]];
            c2 = gVertClip[poly->v[2]];
            if (w & 0x20000000) {
                if (c0 & c1 & c2 & gVertClip[poly->v[3]] & 0xF) {
                    continue;
                }
                p3 = *(u32*)p3;
                if (!lit) {
                    MODEL_LINK(0x09000000);
                    p[1] = col | 0x2C000000;
                    p[2] = p0;
                    PREC_COPY(&p[2], &pts[poly->v[0]]);
                    p[3] = POLY_UV0_CLUT;
                    p[4] = p1;
                    PREC_COPY(&p[4], &pts[poly->v[1]]);
                    p[5] = ((w & 0xFFFF) + clut) | tpage;
                    p[6] = p3;
                    PREC_COPY(&p[6], &pts[poly->v[3]]);
                    w = *(u32*)&poly->uv2;
                    ((u16*)p)[0xE] = (w >> 16) + clut;
                    p[8] = p2;
                    PREC_COPY(&p[8], &pts[poly->v[2]]);
                    ((u16*)p)[0x12] = w + clut;
                    p += 10;
                } else {
                    MODEL_LINK(0x0C000000);
                    p[1] = POLY_VTX_COL(0) | 0x3C000000;
                    p[4] = POLY_VTX_COL(1);
                    p[7] = POLY_VTX_COL(3);
                    p[10] = POLY_VTX_COL(2);
                    p[2] = p0;
                    PREC_COPY(&p[2], &pts[poly->v[0]]);
                    p[3] = POLY_UV0_CLUT;
                    p[5] = p1;
                    PREC_COPY(&p[5], &pts[poly->v[1]]);
                    p[6] = ((w & 0xFFFF) + clut) | tpage;
                    p[8] = p3;
                    PREC_COPY(&p[8], &pts[poly->v[3]]);
                    w = *(u32*)&poly->uv2;
                    ((u16*)p)[0x12] = (w >> 16) + clut;
                    p[11] = p2;
                    PREC_COPY(&p[11], &pts[poly->v[2]]);
                    ((u16*)p)[0x18] = w + clut;
                    p += 13;
                }
            } else {
                if (c0 & c1 & c2 & 0xF) {
                    continue;
                }
                if (!lit) {
                    MODEL_LINK(0x07000000);
                    p[1] = col | 0x24000000;
                    p[2] = p0;
                    PREC_COPY(&p[2], &pts[poly->v[0]]);
                    p[3] = POLY_UV0_CLUT;
                    p[4] = p1;
                    PREC_COPY(&p[4], &pts[poly->v[1]]);
                    p[5] = ((w & 0xFFFF) + clut) | tpage;
                    p[6] = p2;
                    PREC_COPY(&p[6], &pts[poly->v[2]]);
                    ((u16*)p)[0xE] = poly->uv2 + clut;
                    p += 8;
                } else {
                    MODEL_LINK(0x09000000);
                    p[1] = POLY_VTX_COL(0) | 0x34000000;
                    p[4] = POLY_VTX_COL(1);
                    p[7] = POLY_VTX_COL(2);
                    p[2] = p0;
                    PREC_COPY(&p[2], &pts[poly->v[0]]);
                    p[3] = POLY_UV0_CLUT;
                    p[5] = p1;
                    PREC_COPY(&p[5], &pts[poly->v[1]]);
                    p[6] = ((w & 0xFFFF) + clut) | tpage;
                    p[8] = p2;
                    PREC_COPY(&p[8], &pts[poly->v[2]]);
                    ((u16*)p)[0x12] = poly->uv2 + clut;
                    p += 10;
                }
            }
        }
    }
#ifdef PC_PORT
    ModelSort_Link(ot);
#endif
    gDisp->primNext = (u8*)p;
    if (fl.shadow) {
        Obj_DrawShadow(o, k, kind);
    }
}

// Vertex after the transformation (an entry of gVertCam)
// Вершина після перетворення (запис gVertCam)
typedef struct {
    /* 0x0 */ s32 x;
    /* 0x4 */ s32 y;
    /* 0x8 */ s32 z;
    /* 0xC */ s32 w;
} Vec4;

// Screen coordinates in the scratchpad as one word
// Екранні координати в scratchpad одним словом
typedef struct {
    /* 0x0 */ u32 v;
} SxyWord;

extern s32 gListDepthMax;
extern s32 gListDepth; // frame for which gShadowMat has already been computed / кадр, для якого вже пораховано gShadowMat
extern Mat gShadowMat; // shadow projection onto the plane (in camera space) / проєкція тіні на площину (у просторі камери)
s32 gShadowScale; // 2^31 / (n·l) — shadow scale / 2^31 / (n·l) — масштаб тіні
s32 Vec3S_Normalize(s16* v);

// Dot product of an s32 vector and an s16 normal (4.12)
// Скалярний добуток вектора s32 на нормаль s16 (4.12)
static inline s32 Dot16(s32* d, s16* n) {
    s32 r = Fix_MulInl(d[0], n[0] << 4);

    r += Fix_MulInl(d[1], n[1] << 4);
    r += Fix_MulInl(d[2], n[2] << 4);
    return r;
}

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

// Shadow of object o for one player (camera k) on the plane with normal n through point pos: once per frame builds in
// gShadowMat the projection matrix along the light gSceneLight.dir (deflected from n if they are nearly parallel), then
// scales each quad of the shadow mesh (def->0x2C) by gShadowScale, transforms it with the GTE and adds it as a
// semi-transparent POLY_F4 (code 0x2A, B-F blending) with colour gSceneLight.shadowCol
// Тінь об'єкта o для одного гравця (камера k) на площині з нормаллю n через точку pos: раз за кадр будує в gShadowMat
// матрицю проєкції вздовж світла gSceneLight.dir (відхиленого від n, якщо вони майже паралельні), далі кожен
// чотирикутник сітки тіні (def->0x2C) масштабує на gShadowScale, перетворює через GTE і додає як напівпрозорий POLY_F4
// (код 0x2A, змішування B-F) з кольором gSceneLight.shadowCol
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
    s32 val[3]; // GTE results: the cosine to the light (before and after the correction), the depth / результати GTE: косинус до світла (до й після поправки), глибина
    u32* list;
    s32 sh;
    s32 cnt;
    Vec4* vtx;
    u16* q;
    u32* p;
    u32* e; // ordering table cell / комірка таблиці впорядкування
    s32 r;
    s32 xx;
    s32 yy;
    s32 zz;
    s32 sc;
    s32 j;

    list = FLDP(o->def, u32*, 0x2C);
    sh = o->def->info >> 12;
    vtx = (Vec4*)gVertCam;
    cnt = list[0];
    if (gDisp->primNext + cnt * 0x24 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, cnt * 0x24);
    }
    if (gListDepthMax == gListDepth) {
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
        gte_DotLR(&a, &l, &val[0]);
        gShadowScale = val[0];
        if (ABS(gShadowScale) <= 0xB503) {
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
            gte_DotLR(&a, &l, &val[1]);
            gShadowScale = val[1];
        }
        r = RECIP_SIGNED(gShadowScale);
        xx = (a.x * l.x << 4) >> 16;
        yy = (a.y * l.y << 4) >> 16;
        zz = (a.z * l.z << 4) >> 16;
        sc = Fix_MulInl(Dot16(d, &a.x), r);
        gShadowScale = r;
        Vec3_ScaleS(sc, &l.x, gShadowMat.t);
        gShadowMat.m[0][0] = yy + zz;
        gShadowMat.m[0][1] = -((l.x * a.y) >> 12);
        gShadowMat.m[0][2] = -((l.x * a.z) >> 12);
        gShadowMat.m[1][0] = -((l.y * a.x) >> 12);
        gShadowMat.m[1][1] = xx + zz;
        gShadowMat.m[1][2] = -((l.y * a.z) >> 12);
        gShadowMat.m[2][0] = -((l.z * a.x) >> 12);
        gShadowMat.m[2][1] = -((l.z * a.y) >> 12);
        gShadowMat.m[2][2] = xx + yy;
    }
    gListDepth--;
    gte_SetRotMatrix(&gShadowMat);
    gte_SetTransMatrix(&gShadowMat);
    for (q = (u16*)(FLDP(o->def, u32*, 0x2C) + 1); cnt != 0; cnt--, q += 4) {
        for (j = 0; j < 4; j++) {
            ((SVec16*)0x1F800210)[j].x = Fix_MulInl(vtx[q[j]].x >> sh, gShadowScale);
            ((SVec16*)0x1F800210)[j].y = Fix_MulInl(vtx[q[j]].y >> sh, gShadowScale);
            ((SVec16*)0x1F800210)[j].z = Fix_MulInl(vtx[q[j]].z >> sh, gShadowScale);
        }
        gte_ldv3((SVec16*)0x1F800210, (SVec16*)0x1F800218, (SVec16*)0x1F800220);
        gte_rtpt();
        gte_stsxy3((u32*)0x1F800230, (u32*)0x1F800234, (u32*)0x1F800238);
        gte_ldv0((SVec16*)0x1F800228);
        gte_rtps();
        gte_stsxy((u32*)0x1F80023C);
        gte_avsz4();
        gte_stotz(&val[2]);
        val[2] <<= 2;
        if (val[2] < 0) {
            continue;
        }
        val[2] = Otz_FromZ(val[2]);
        p = (u32*)gDisp->primNext;
        e = (u32*)((val[2] << 2) + (u32)gDisp->ot);
        gDisp->primNext = (u8*)(p + 9);
        p[1] = 0xE1000740;
        p[2] = 0xE6000003;
        p[0] = 0x08000000;
        p[3] = gSceneLight.shadowCol | 0x2A000000;
        p[4] = ((SxyWord*)0x1F800230)->v;
        PREC_COPY(&p[4], 0x1F800230);
        p[5] = ((SxyWord*)0x1F800234)->v;
        PREC_COPY(&p[5], 0x1F800234);
        p[6] = ((SxyWord*)0x1F80023C)->v;
        PREC_COPY(&p[6], 0x1F80023C);
        p[7] = ((SxyWord*)0x1F800238)->v;
        PREC_COPY(&p[7], 0x1F800238);
        p[8] = 0xE6000000;
        ((PTag*)p)->addr = ((PTag*)e)->addr;
        ((PTag*)e)->addr = (u32)p;
    }
}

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

// Flat sprite (POLY_FT4) from screen-space vertices in winding order (0, 1, 3, 2) and corner UVs; flags & 1: texture is
// multiplied by colour col (code 0x2E), otherwise no colour change (0x2F); recomputes the otz depth from the parameters
// in the scratchpad (like Quad_DrawFT4) and moves it dz closer if it is not less than dz;
// abr — blending bits in tpage (1 — B+F)
// Плоский спрайт (POLY_FT4) за екранними вершинами в порядку обходу (0, 1, 3, 2) і UV кутів; flags & 1 — текстуру
// множать на колір col (код 0x2E), інакше без зміни кольору (0x2F); глибину otz перераховує за параметрами в scratchpad
// (як Quad_DrawFT4) і зсуває на dz ближче, якщо вона не менша за dz; abr — біти змішування в tpage (1 — B+F)
static inline void Prim_AddFT4(s32 x0, s32 y0, s32 x1, s32 y1, s32 x3, s32 y3, s32 x2, s32 y2,
                               s32 u0, s32 v0, s32 u1, s32 v1, s32 u3, s32 v3, s32 u2, s32 v2,
                               u16 tpage, u16 clut, s32 flags, u32 col, s32 dz, s32 abr, s32 otz) {
    u32* p = (u32*)gDisp->primNext;
    u32* ot = gDisp->ot;
    u32* q;
    s32 sh;
    s32 i;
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

// Approximate 0x80000000 / (x / 2)
// Наближено 0x80000000 / (x / 2)
static inline s32 Recip31(s32 x) {
    return 0x80000000u / ((x >> 1) + ((x - 2) >> 31));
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
    s32 dot;
    s32 i;
    s32 j;
    s32 otz;
    s32 c;

    v.v[0] = gSceneLight.dir.x;
    v.v[1] = gSceneLight.dir.y;
    v.v[2] = gSceneLight.dir.z;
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
        Vec3S_Normalize(v.v);
        Vec3S_CombineToS(n, v.v, v.v, 0xB504, 0xB504);
        dot = Vec3_DotS(n, v.v);
    }
    dot = InvHalf(dot);
    for (i = 0; i < 4; i++) {
        j = 3 - i;
        d[0] = pos[0] - o->corner[j][0];
        d[1] = pos[1] - o->corner[j][1];
        d[2] = pos[2] - o->corner[j][2];
        Vec3_AddScaledS(o->corner[j], v.v, Fix_MulInl(Dot16(d, n), dot), out[i]);
    }
    t = gTexRects;
    m = &gCams[b]->view;
    for (c = 0; c < 4; c++) {
        SVec16* s;

        q.w[c][0] = out[c][0] >> 10;
        q.w[c][1] = out[c][1] >> 10;
        q.w[c][2] = out[c][2] >> 10;
        s = (SVec16*)&q + c + 12; // &q.sv[c]
        s->x = q.w[c][0] - gCams[b]->posK[0];
        s->y = q.w[c][1] - gCams[b]->posK[1];
        s->z = q.w[c][2] - gCams[b]->posK[2];
    }
    gte_SetRotMatrixTransZero(m);
    otz = RotAverage4(&q.sv[0], &q.sv[1], &q.sv[3], &q.sv[2], &sxy[0], &sxy[1], &sxy[3], &sxy[2], &pp, &flag) << 2;
    if (otz < 0) {
        return;
    }
    Prim_AddFT4(((s16*)&sxy[0])[0], ((s16*)&sxy[0])[1], ((s16*)&sxy[1])[0], ((s16*)&sxy[1])[1],
                ((s16*)&sxy[2])[0], ((s16*)&sxy[2])[1], ((s16*)&sxy[3])[0], ((s16*)&sxy[3])[1],
                t->u, t->v, t->u + t->w - 1, t->v, t->u + t->w - 1, t->v + t->h - 1, t->u, t->v + t->h - 1,
                t->tpage, t->clut[0], 0, 0, 0, 0, otz);
}

// Whether the object's model has nitro flame point j
// Чи має модель об'єкта точку j для полум'я нітро
s32 TrackObj_HasNitroNode(TrackObj* o, s32 j) {
    return gNodePoints[o->state].ent[j].ent != -1;
}

// Random start angle and rotation speed for object type n
// Випадковий початковий кут і швидкість обертання для типу об'єкта n
void TrackObj_RandomSpin(TrackObj* o, s32 n) {
    o->angle = (GetRCnt(0xF2000002) & 0xFF) << 4;
    if (n == 0) {
        o->spin = 50;
    } else if (n < 18) {
        o->spin = 120;
    } else {
        o->spin = (s8)((((GetRCnt(0xF2000002) & 0xFF) * 255) >> 8) - 127);
    }
}

// Random start angle and rotation speed up to ±50
// Випадковий початковий кут і швидкість обертання до ±50
void TrackObj_RandomSpinSlow(TrackObj* o) {
    o->angle = (GetRCnt(0xF2000002) & 0xFF) << 4;
    o->spin = (s8)(((GetRCnt(0xF2000002) & 0xFF) * 101) >> 8);
    if (o->spin > 50) {
        o->spin = 50 - o->spin;
    }
}

// Free object node, -1 — none of the 20
// Вільний вузол об'єкта, -1 — жодного з 20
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

    if (o->firstNode == -1) {
        o->firstNode = v;
        return;
    }
    e = &gTrackObjNodes[o->firstNode];
    while ((e->next & 0x3F) != 0x3F) {
        e = &gTrackObjNodes[e->next];
    }
    e->next = v;
}

extern s32 gNodeOffsets[][3];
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

    if (o->id >= gGameState->numPlayers || (s32)((o->flags >> 25) & 3) >= 2) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    e = &gTrackObjNodes[i];
    e->kind = 1;
    e->point = a;
    o->flags = (o->flags & ~0x06000000) | (((((o->flags >> 25) & 3) + 1) & 3) << 25);
    TrackObj_ToWorld(o, gNodeOffsets[a], e->unk14v);
    dur = 150;
    t = dur - n * 2;
    e->frame = gGameState->frame;
    e->life = CLAMP0(t, 0x960000);
    TrackObj_RandomSpin((TrackObj*)e, n);
    e->dx = 0;
    e->dz = 0;
    e->dy = 0;
    e->unk3D = 0;
    e->size = 30;
    TrackObj_ListAppend(o, i);
}

// Adds a new node of kind kind to object o; with flag 2 — only for players that are on screen
// Додає до об'єкта o новий вузол виду kind; з прапорцем 2 — лише для гравців, що є на екрані
void ObjNode_Add(TrackObj* o, s32 a, s32 b, s32 kind, u8 flags) {
    s32 i;
    ObjNode* e;

    if ((flags & 2) && (((o->id >> 5) >= 2) | ((o->id & 0x1F) >= (s32)gGameState->numPlayers))) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    e = &gTrackObjNodes[i];
    e->kind = kind;
    e->flags = flags;
    e->point = a;
    e->state = 1;
    e->frame = gGameState->frame;
    e->life = b;
    TrackObj_RandomSpin((TrackObj*)e, 0x78);
    e->dx = 0;
    e->dz = 0;
    e->dy = 0;
    e->unk3D = 0;
    e->size = 30;
    TrackObj_ListAppend(o, i);
}

typedef struct {
    /* 0x0 */ u8 pad0[0xC];
    /* 0xC */ u16 v[4]; // point indices / індекси точок
} BoneVerts;

// Table pointed to by the first word of the model's last bone: a header word and 20-byte entries
// Таблиця, на яку вказує перше слово останньої кістки моделі: слово-заголовок і записи по 20 байтів
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ BoneVerts ent[1];
} BoneVertTbl;

typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ u16 unk10; // index into gVertCam / індекс у gVertCam
    /* 0x12 */ u8 pad12[2];
    /* 0x14 */ BoneVertTbl* P32 tbl;
} BoneData;

extern s8 gNodeAxes[][4];

// For an on-screen player (at most two at a time, bits 30-31 of flags) adds a node of kind 4 with parameters a, b and
// values from the table of the model's last bone
// Для гравця на екрані (не більше двох одночасно, біти 30-31 flags) додає вузол виду 4 з параметрами a, b і значеннями
// з таблиці останньої кістки моделі
void TrackObj_AddNitroNode(TrackObj* o, s32 a, s32 b) {
    s32 k;
    s32 i;
    ObjNode* e;
    s32 j;
    NodePoint* p;
    BoneVerts* t;
    s8* m;

    if (o->id >= gGameState->numPlayers || o->variant > 0 || (s32)(o->flags >> 30) >= 2) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    o->flags = (o->flags & 0x3FFFFFFF) | (((o->flags >> 30) + 1) << 30);
    e = &gTrackObjNodes[i];
    e->kind = 4;
    e->flags = 0;
    e->point = a;
    e->state = 1;
    e->frame = gGameState->frame;
    e->life = 900;
    e->size = 30;
    e->unk3D = 0;
    e->frameTime = 9;
    e->dx = 0;
    e->dz = 0;
    e->dy = 0;
    e->frameStart = gGameState->frame;
    e->curFrame = b;
    e->numFrames = 4;
    for (k = 1, j = 0; k < 5; k++, j++) {
        e->frames[j] = k;
    }
    p = &gNodePoints[o->state].ent[e->point];
    m = gNodeAxes[p->axes];
    t = &((BoneData*)o->bones[o->def->numBones - 1].part)->tbl->ent[p->ent];
    e->vertIdx = t->v[m[2]];
    e->unk4E = t->v[m[3]];
    TrackObj_ListAppend(o, i);
}

extern s32 gObjNodeFrame; // frame when a node of kind 2 or 7 was last added / кадр, коли востаннє додано вузол виду 2 або 7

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
    if (gGameState->frame == gObjNodeFrame) {
        return;
    }
    e->life = b;
    gObjNodeFrame = gGameState->frame;
    e->state = 1;
    e->kind = 7;
    e->point = a;
    e->flags = flags;
    o->flags = (o->flags & ~0x00780000) | (((((o->flags >> 19) & 0xF) + 1) & 0xF) << 19);
    TrackObj_ToWorld(o, gNodeOffsets[a], e->unk14v);
    e->frame = gObjNodeFrame;
    e->curFrame = 0;
    e->frameTime = 300 >> half;
    e->frameStart = gObjNodeFrame;
    e->numFrames = 1;
    for (j = 0, k = 7; k < 11; k++, j++) {
        e->frames[j] = k;
    }
    TrackObj_RandomSpinSlow((TrackObj*)e);
    e->unk3D = a != 1;
    e->driftSpeed = 3;
    e->dx = 0;
    e->dz = 0;
    e->dy = 0;
    e->size = 30;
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

    if (o->id >= gGameState->numPlayers || ((o->flags >> 5) & 3)) {
        return;
    }
    if (a == 0 && ((s32)((o->flags >> 19) & 0xF) >= 4 || (s32)((o->flags >> 23) & 3) > 0)) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    if (gGameState->frame == gObjNodeFrame) {
        return;
    }
    gObjNodeFrame = gGameState->frame;
    e = &gTrackObjNodes[i];
    e->kind = 2;
    e->point = a;
    e->state = 1;
    if (a == 0) {
        o->flags = (o->flags & ~0x00780000) | (((((o->flags >> 19) & 0xF) + 1) & 0xF) << 19);
        e->size = 30;
    } else {
        o->flags = (o->flags & ~0x01800000) | (((((o->flags >> 23) & 3) + 1) & 3) << 23);
        e->size = 35;
    }
    e->frame = gGameState->frame;
    dur = 150;
    t = dur - n * 2;
    e->life = CLAMP0(t, 0x960000);
    TrackObj_RandomSpin((TrackObj*)e, n);
    e->unk3D = 1;
    e->dx = 0;
    e->dz = 0;
    e->dy = 0;
    e->driftSpeed = 9;
    TrackObj_ListAppend(o, i);
}

// a · b, 4.12
// a · b, 4.12
static inline s32 Fix12_MulInl(s32 a, s32 b) {
    return ((s64)a * b) >> 12;
}

extern u32 gSpriteColors[]; // sprite colours / кольори спрайтів

s32 gSpriteDepthVert; // index of the vertex from which Model_DrawVertSprite takes the depth / індекс вершини, за якою Model_DrawVertSprite бере глибину

// Rectangular sprite near a model vertex on screen by kind o->unk8 (6, 7, 8 — vertices 14, 4, 1, textures 3, 10, 4):
// width — the product of coordinate differences of neighbouring vertices (at most 200, with perspective by the vertex
// depth, otherwise within ±200), height ±10; without colour and depth offset
// Прямокутний спрайт біля вершини моделі на екрані за видом o->unk8 (6, 7, 8 — вершини 14, 4, 1, текстури 3, 10, 4):
// ширина — добуток різниць координат сусідніх вершин (не більше 200, з перспективою за глибиною вершини, інакше в межах
// ±200), висота ±10; без кольору й зсуву глибини
void Model_DrawVertSprite(TrackObj* o) {
    s32 lim = gGeomScreen;
    s32 sh = o->def->info >> 12;
    Point16* pts = gVertSxy;
    TexRect* t;
    s16 x;
    s16 y;
    s32 h;
    s32 size;
    s32 z;

    switch (o->variant) {
        case 6:
            t = &gTexRects[3];
            y = pts[14].y + 6;
            gSpriteDepthVert = 14;
            size = (pts[14].x - pts[8].x) * ABS(pts[13].y - pts[14].y);
            x = pts[14].x;
            h = -10;
            break;
        case 7:
            size = (pts[4].x - pts[1].x) * ABS(pts[3].y - pts[4].y) * 2;
            h = -10;
            x = pts[4].x;
            t = &gTexRects[10];
            gSpriteDepthVert = 4;
            y = pts[4].y + 4;
            break;
        case 8:
            t = &gTexRects[4];
            h = 10;
            x = pts[1].x;
            y = pts[1].y - 4;
            gSpriteDepthVert = 1;
            size = (pts[1].x - pts[4].x) * (ABS(pts[2].y - pts[1].y) + 3);
            break;
        default:
            return;
    }
    z = *(s32*)(gVertCam + gSpriteDepthVert * 16 + 8);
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
                t->tpage, t->clut[0], 0, 0, 0, 1, z);
}

typedef struct {
    /* 0x0 */ s8 base;
    /* 0x1 */ u8 unk1;
} NodeVariant;

extern NodeVariant gNodeVariants[10]; // [0..5] — for models of variety 2, [6..9] — for the rest / [0..5] — для моделей різновиду 2, [6..9] — для решти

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
    NodeVariant* q;
    ObjNode* e;

    if (((o->def->info & 0x78) >> 3) == 2) {
        x = o->state;
        if ((u32)x < 18) {
            return;
        }
        n = 6;
        k = x + (((x - 18) >> 31) & (18 - x)) + (((20 - x) >> 31) & (20 - x)) - 18;
        q = gNodeVariants;
    } else {
        n = 4;
        q = &gNodeVariants[6];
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
        e->dx = 0;
        e->dz = 0;
        e->dy = 0;
        e->unk3D = 0;
        e->point = q[j].base + n * k;
        ((u8*)&e->frameTime)[0] = 5;
        ((u8*)&e->frameTime)[1] = q[j].unk1;
        e->state = 2;
        TrackObj_ListAppend(o, i);
    }
    o->flags |= 0x08000000;
    o->flags |= 0x10000000;
    o->flags |= 0x20000000;
}

// The object no longer has any nodes
// В об'єкта більше немає вузлів
void TrackObj_ClearNodeFlags(TrackObj* o) {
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
typedef struct SpriteNode {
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
} SpriteNode;

void ObjNode_DrawSprite(TrackObj* o, SpriteNode* e);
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
    s32 head = o->firstNode;

    res = 0;
    if (head != -1 && !(o->variant > 0 && gTrackObjNodes[head].kind < 5)) {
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
            if (e->state == 4) {
                ObjNode_Remove(o, prev, e, next);
            } else if (e->kind == 5) {
                ObjNode_DrawSprite(o, (SpriteNode*)e);
                prev = e;
            } else {
                Cam_WorldToView((s32*)e->unk14v, (SVec16*)e->viewPos, a);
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
    ObjNode* e = &gTrackObjNodes[o->firstNode];

    if (o->firstNode == -1) {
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

void Quad_RotatedVerts(s16* out, s16* c, s32 ang, s32 size);
// Sprite (texture 5, colour 0x60) midway between two model vertices on screen; size — twice the larger of the
// coordinate differences (abs() from the C library), with perspective by depth
// Спрайт (текстура 5, колір 0x60) посередині між двома вершинами моделі на екрані; розмір — подвоєна більша з різниць
// координат (abs() із бібліотеки C), з перспективою за глибиною
void Model_DrawMidSprite(TrackObj* o) {
    NodePointRow* r = &gNodePoints[o->state];
    BoneVerts* s = &((BoneData*)o->bones[o->def->numBones - 1].part)->tbl->ent[r->hdr.ent];
    s8* q = gNodeAxes[r->hdr.axes];
    s32 lim = gGeomScreen;
    s32 z = *(s32*)(gVertCam + s->v[0] * 16 + 8);
    Point16* pts = gVertSxy;
    Point16* a;
    Point16* b;
    SVec16 v[4];
    s16 c[3];
    TexRect* t;
    s32 size;

    z >>= o->def->info >> 12;
    if (z > 0) {
        a = &pts[s->v[q[2]]];
        b = &pts[s->v[q[3]]];
        c[0] = (a->x + b->x) / 2;
        c[1] = (a->y + b->y) / 2;
        size = (abs(a->y - b->y) < abs(a->x - b->x) ? abs(a->x - b->x) : abs(a->y - b->y)) << 1;
        if (lim >> 2 < z) {
            size = (size << 12) / z;
            size = Fix12_MulInl(size, lim << 12) >> 12;
        }
        c[2] = 0;
        Quad_RotatedVerts((s16*)v, c, ((c[0] + c[1]) << 19) >> 16, size);
        t = &gTexRects[5];
        Prim_AddFT4(v[0].x, v[0].y, v[1].x, v[1].y, v[3].x, v[3].y, v[2].x, v[2].y,
                    t->u, t->v, t->u + t->w - 1, t->v, t->u + t->w - 1, t->v + t->h - 1, t->u, t->v + t->h - 1,
                    t->tpage, t->clut[0], 1, 0x60, 3, 1, z);
    }
}

// Converts point v of object o's model to world coordinates (scale, rotation rot, translation pos), in 1/1024
// Переводить точку v моделі об'єкта o у світові координати (масштаб, поворот rot, зсув pos), у 1/1024
void TrackObj_ToWorld(TrackObj* o, s32* v, s32* out) {
    s32 t[3];
    s32 x = Fix_MulInl(o->halfWidth, v[0]);
    s32 y = Fix_MulInl(o->height, v[1]);
    s32 z = Fix_MulInl(o->halfLength, v[2]);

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

// Turns the object by its rotation speed
// Повертає об'єкт на його швидкість обертання
void TrackObj_Spin(TrackObj* o) {
    o->angle += o->spin;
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
    } else if (z > gOtSize - 1) {
        otz = gOtSize - 1;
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

extern u8 gQuadUvOfs[][8]; // UV offsets of the four vertices / зміщення UV чотирьох вершин

// Like Quad_DrawFT4, but with colour 0 instead of col, palette 0 and UVs at offsets gQuadUvOfs[uv]
// from the corner of texture tex
// Як Quad_DrawFT4, але з кольором 0 замість col, палітрою 0 і UV зі зміщеннями gQuadUvOfs[uv]
// від кута текстури tex
void Quad_DrawFT4Black(s32 unused, SVec16* v, s32 flags, s32 tex, s32 uv) {
    TexRect* t = &gTexRects[tex];
    u8* d = gQuadUvOfs[uv];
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
    } else if (z > gOtSize - 1) {
        otz = gOtSize - 1;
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

extern s8 gNodePointSel[][4][2];

// Point in camera space (gVertCam entries)
// Точка в просторі камери (записи gVertCam)
typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
} Vec4i;

// Fills the point of node e of object o by node kind: 3 and 6 — a bone point, 4 — the midpoint of two points,
// 5 — a point from table gNodePointSel by state o->unk8 (unk5C — scale, unk58 — size)
// Заповнює точку вузла e об'єкта o за видом вузла: 3 і 6 — точка кістки, 4 — середина двох точок,
// 5 — точка з таблиці gNodePointSel за станом o->unk8 (unk5C — масштаб, unk58 — розмір)
void ObjNode_UpdatePoint(TrackObj* o, ObjNode* e) {
    s8* t;
    s8* r;
    BoneVerts* x;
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
            sh = o->def->info >> 12;
            t = gNodePointSel[e->point][o->variant];
            pt = gVertSxy;
            if (t[0] == -1) {
                e->vert[3] = -1;
                return;
            }
            r = gNodeAxes[t[1]];
            b = o->def->numBones - 1;
            if (r[0] != -1) {
                b = r[0];
            }
            x = &((BoneData*)o->bones[b].part)->tbl->ent[t[0]];
            v = ((Vec4i*)gVertCam)[x->v[0]].z >> sh;
            e->vert[3] = v;
            if (v <= 0) {
                return;
            }
            if (r[1] == 1) {
                pa = &pt[x->v[r[2]]];
                ((s16*)e->vert)[0] = pa->x;
                ((s16*)e->vert)[1] = pa->y;
            } else {
                pa = &pt[x->v[r[2]]];
                pb = &pt[x->v[r[3]]];
                ((s16*)e->vert)[0] = (pa->x + pb->x) / 2;
                ((s16*)e->vert)[1] = (pa->y + pb->y) / 2;
            }
            if (o->variant >= 2) {
                e->vert[2] = (o->variant == 2) ? 6 : 4;
                return;
            }
            pa = &pt[x->v[0]];
            {
                Point16* q = &pt[x->v[2]]; // a separate block variable: with pb the register allocation differs / окрема змінна блоку: з pb інший розподіл регістрів

                dx = abs(pa->x - q->x) >> 1;
                dy = abs(pa->y - q->y) >> 1;
            }
            e->vert[2] = (dy < dx) ? dx : dy;
            return;
        case 6:
            e->vertIdx = ((BoneData*)o->bones[o->def->numBones - 1].part)->unk10;
            *(Vec4i*)e->vert = ((Vec4i*)gVertCam)[e->vertIdx];
            return;
        case 3:
            e->vertIdx = ((BoneData*)o->bones[e->point].part)->unk10 + 1;
            *(Vec4i*)e->vert = ((Vec4i*)gVertCam)[e->vertIdx];
            return;
        case 4:
            va = &((Vec4i*)gVertCam)[e->vertIdx];
            vb = &((Vec4i*)gVertCam)[e->unk4E];
            e->vert[0] = (va->x + vb->x) / 2;
            e->vert[1] = (va->y + vb->y) / 2;
            e->vert[2] = (va->z + vb->z) / 2;
            return;
    }
}

void ObjNode_UpdatePoint(TrackObj* o, ObjNode* e);

// Processes all nodes of the object (if unk8 > 0 — only when the list head has kind >= 5)
// Обробляє всі вузли об'єкта (якщо unk8 > 0 — лише коли голова списку має kind >= 5)
void ObjNode_UpdatePointAll(TrackObj* o) {
    s32 next;
    ObjNode* e;

    if (o->firstNode == -1) {
        return;
    }
    if (o->variant > 0 && gTrackObjNodes[o->firstNode].kind < 5) {
        return;
    }
    e = &gTrackObjNodes[o->firstNode];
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

    if (e->kind != 5 && e->life < dt) {
        e->state = 4;
        return;
    }
    if (e->numFrames != 0 && e->kind != 5 && (u32)e->frameTime < gGameState->frame - e->frameStart) {
        e->curFrame = e->curFrame == e->numFrames - 1 ? 0 : e->curFrame + 1;
        e->frameStart = gGameState->frame;
    }
    switch (e->kind) {
        case 6:
            Cam_ViewToWorld((u8* P32*)o, e->unk14v, e->vert, a);
            TrackObj_Spin((TrackObj*)e);
            break;
        case 3:
            Cam_ViewToWorld((u8* P32*)o, e->pos, e->vert, a);
            if (e->state == 1) {
                e->unk14v[0] = e->pos[0];
                e->unk14v[1] = e->pos[1];
                e->unk14v[2] = e->pos[2];
                e->state = 2;
            }
            k = 0x8000;
            goto scale;
        case 4:
            t = ((gGameState->frame - e->frame) << 17) / e->life;
            Cam_ViewToWorld((u8* P32*)o, e->pos, e->vert, a);
            if (e->state == 1) {
                e->state = 2;
            }
            if (t > 0x10000) {
                t = 0x20000 - t;
            }
            Vec3_ScaleS(t, o->moveDir, &e->dx);
            e->dx >>= 10;
            e->dy >>= 10;
            e->dz >>= 10;
            break;
        case 1:
            if (e->point == 3 && o->partner != NULL && o->unk440 != 0) {
                TrackObj_ToWorld((TrackObj*)o->partner, gNodeOffsets[6], e->pos);
            } else {
                TrackObj_ToWorld(o, gNodeOffsets[e->point], e->pos);
            }
            k = 0x3333;
        scale:
            e->dx = e->pos[0] - e->unk14v[0];
            e->dy = e->pos[1] - e->unk14v[1];
            e->dz = e->pos[2] - e->unk14v[2];
            Vec3_Scale(k, &e->dx, &e->dx);
            done = (o->unk238 & 0x600) != 0;
            break;
        case 7:
            e->dx = 0;
            e->dz = 0;
            e->state = 2;
            break;
        case 2:
            TrackObj_ToWorld(o, gNodeOffsets[e->point], e->pos);
            if (e->state == 1) {
                e->unk14v[0] = e->pos[0];
                e->unk14v[1] = e->pos[1];
                e->unk14v[2] = e->pos[2];
                e->state = 2;
            }
            e->dx = e->pos[0] - e->unk14v[0];
            e->dy = e->pos[1] - e->unk14v[1];
            e->dz = e->pos[2] - e->unk14v[2];
            Vec3_Scale(0x4CCC, &e->dx, &e->dx);
            done = (o->unk238 & 0x600) != 0;
            TrackObj_Spin((TrackObj*)e);
            break;
        case 5:
            TrackObj_StepNodeKind2(o, (StageNode*)e, dt, a);
            break;
    }
    if (e->kind != 5) {
        if (e->unk3D != 0) {
            tbl = (s16*)gSinCosTbl;
            e->dx += Fix_MulInl(tbl[((gTrackObjList.unkC & 0xFFF) << 1) | 1] << 4, e->driftSpeed);
            e->dz += Fix_MulInl(tbl[(gTrackObjList.unkC & 0xFFF) << 1] << 4, e->driftSpeed);
        }
        e->unk14v[0] += e->dx;
        e->unk14v[1] += e->dy;
        e->unk14v[2] += e->dz;
    }
    if (done) {
        e->state = 4;
    }
}

extern u16 gNodeTexNos[]; // texture numbers / номери текстур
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
            Quad_RotatedVerts((s16*)v, e->viewPos, e->angle, e->size + 0x19);
            Quad_DrawFT4(v, 0, 9, dt & 1, 0x6432);
            break;
        case 3:
            k = gNodeTexNos[o->unk216];
            Cam_WorldToView(e->pos, &q, a);
            d[0] = e->unk14v[0] - e->dx;
            d[1] = e->unk14v[1] - e->dy;
            d[2] = e->unk14v[2] - e->dz;
            if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                Quad_DrawFT4(v, 0, 2, k, 0);
            }
            break;
        case 1:
            Cam_WorldToView(e->pos, &q, a);
            d[0] = e->unk14v[0] - e->dx;
            d[1] = e->unk14v[1] - e->dy;
            d[2] = e->unk14v[2] - e->dz;
            if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                Quad_DrawFT4(v, 2, 3, 0, 0x6464);
            }
            break;
        case 4:
            Cam_WorldToView(e->pos, &q, a);
            d[0] = e->pos[0] - e->dx;
            d[1] = e->pos[1] - e->dy;
            d[2] = e->pos[2] - e->dz;
            if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                Quad_DrawFT4Black((s32)e, v, 2, 8, e->frames[e->curFrame]);
            }
            break;
        case 7:
            if (e->flags & 1) {
                k = gNodeTexNos[o->unk216];
                k += o->unk1E0.w <= 0x7FFFF;
            } else {
                k = dt > (e->life >> 1);
            }
            if (e->viewPos[2] < 0) {
                e->state = 4;
            }
            Quad_RotatedVerts((s16*)v, e->viewPos, e->angle, e->size + (dt >> 1));
            Quad_DrawFT4(v, 0, 2, k, 0);
            break;
        case 2:
            k = gNodeTexNos[o->unk216];
            m = e->point == 2 ? 4 : 8;
            if ((o->rideFlags & m) && !(*res & 4)) {
                Vec3_ScaleS(((gGameState->frame - e->frame) << 17) / e->life, o->moveDir, &e->dx);
                d[0] = e->pos[0] - (e->dx >> 10);
                d[1] = e->pos[1] - (e->dy >> 10);
                d[2] = e->pos[2] - (e->dz >> 10);
                *res |= 4;
                Cam_WorldToView(e->pos, &q, a);
                if (Quad_SegmentVerts(v, d, &q, a) == 0) {
                    Quad_DrawFT4(v, 0, 1, k == 2, 0x6432);
                }
            }
            if (e->point == 0) {
                k += dt >= 0x4C;
                Quad_RotatedVerts((s16*)v, e->viewPos, e->angle, e->size + dt);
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
            if (e->point == 2) {
                o->flags = (o->flags & ~0x01800000) | (((((o->flags >> 23) & 3) - 1) & 3) << 23);
            } else {
                o->flags = (o->flags & ~0x00780000) | (((((o->flags >> 19) & 0xF) - 1) & 0xF) << 19);
            }
            break;
        case 5:
            TrackObj_ClearNodeFlags(o);
            break;
        case 4:
            o->flags = (o->flags & 0x3FFFFFFF) | (((o->flags >> 30) - 1) << 30);
            break;
        case 6:
            break;
    }
    e->flags = 0;
    e->kind = 0;
    e->state = 0;
    e->next = -1;
    if (prev != NULL) {
        prev->next = next;
    } else {
        o->firstNode = next;
    }
}

// When the time t of the current stage is over, goes to the next one; stages 2 and 1 alternate
// Коли час t поточної стадії минув, переходить до наступної; стадії 2 і 1 чергуються
void ObjNode_NextStage(u32 t, StageNode* o) {
    if (gNodeStageTimes[o->stage] < t) {
        o->stageStart = gGameState->frame;
        if (o->stage == 0) {
            o->flags = (o->flags & ~0x3C00) | 0x800;
        } else {
            o->flags = (o->flags & ~0x3C00) | 0x800;
            if (--o->stage == 0) {
                o->stage = 2;
            }
        }
    }
}

extern u16 gAnimDefs[][4];
void NearSnd_StopOwn(s32 i);
void NearSnd_StartOwn(s32 i);

// Step of node e of a variety 2 object: resets the node state if the model has no pair or the angle of the k-th axis is
// too large; while the state is non-zero — holds bits 28–29 of flags and the player's sound. 0 — the node has finished
// Крок вузла e об'єкта різновиду 2: скидає стан вузла, якщо модель не має пари або кут k-ї осі завеликий; поки стан не
// нуль — тримає біти 28–29 flags і звук гравця. 0 — вузол завершився
s32 TrackObj_StepNodeKind2(TrackObj* o, StageNode* e, u32 t, s32 k) {
    u32 kind = (o->def->info & 0x78) >> 3;
    TrackObj* p;
    struct Racer* m;

    ObjNode_NextStage(t, e);
    if (kind != 2) {
        return 1;
    }
    p = o; // in the original, probably a cast to another type: a separate register / в оригіналі, мабуть, приведення до іншого типу: окремий регістр
    m = p->model;
    if (m->u25C.animClass >= 3 || (gAnimDefs[m->anim][1] == 0 && m->anim == 0)) {
        e->flags &= ~0x3C00;
        p->flags &= ~0x10000000;
        p->flags &= ~0x20000000;
        if (p->id < gGameState->numPlayers) {
            NearSnd_StopOwn(p->id);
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
    if (p->id < gGameState->numPlayers) {
        NearSnd_StartOwn(p->id);
    }
    return 1;
}

// Draws the sprite node e of object o: for o->unk8 < 2 recomputes size unk58 with perspective by depth z
// (at least 12), for col != 0 doubles it; the square is rotated by angle (c[0] + c[1]) << 3, texture tex,
// colour from gSpriteColors[col]
// Малює вузол-спрайт e об'єкта o: для o->unk8 < 2 перераховує розмір unk58 з перспективою за глибиною z
// (не менше 12), для col != 0 подвоює його; квадрат повернуто на кут (c[0] + c[1]) << 3, текстура tex,
// колір із gSpriteColors[col]
void ObjNode_DrawSprite(TrackObj* o, SpriteNode* e) {
    s32 lim = gGeomScreen;
    SVec16 v[4];
    TexRect* t;

    if (e->state == 0 || e->z <= 0) {
        return;
    }
    if (o->variant < 2) {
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
                t->tpage, t->clut[0], 1, gSpriteColors[e->col], 3, 1, e->z);
}
