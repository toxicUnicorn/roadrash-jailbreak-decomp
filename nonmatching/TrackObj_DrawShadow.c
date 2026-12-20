// Draft of TrackObj_DrawShadow (trackobj, 673 instructions): control flow, calls and GTE reproduced, length 672, 54
// difference blocks. gShadowScale is defined here (like gSpriteDepthVert in trackobj.c), so it is addressed via $gp, as in the
// original. Remaining: frame 0xC8 versus our 0xD0 and s-register allocation (pos is in s2 in the original); the
// intermediate products a·l are computed in a different order in the original (s2/s3/s1).
// gte_DotLR — a row of the GTE colour matrix (control registers 16, 17) and MVMVA (0x4A45E012) for the dot product
// Чернетка TrackObj_DrawShadow (trackobj, 673 інструкції): потік керування, виклики й GTE відтворено, довжина 672, 54
// блоки розбіжностей. gShadowScale визначено тут (як gSpriteDepthVert у trackobj.c), тож вона адресується через $gp, як в
// оригіналі. Лишилося: кадр 0xC8 проти нашого 0xD0 і розподіл s-регістрів (pos в оригіналі в s2); проміжні добутки a·l
// в оригіналі рахуються в іншому порядку (s2/s3/s1).
// gte_DotLR — рядок матриці кольорів GTE (керівні регістри 16, 17) і MVMVA (0x4A45E012) для скалярного добутку
// Field at a raw offset (parts of structs not yet named)
// Поле за сирим зміщенням (ділянки структур, що ще не мають назв)
#define FLD(p, T, off) (*(T*)((u8*)(p) + (off)))

extern s32 gListDepthMax;
extern s32 gListDepth; // frame for which gShadowMat has already been computed / кадр, для якого вже пораховано gShadowMat
extern Mat gShadowMat; // shadow projection onto the plane (in camera space) / проєкція тіні на площину (у просторі камери)
s32 gShadowScale; // 2^31 / (n·l) — shadow scale / 2^31 / (n·l) — масштаб тіні
s32 Vec3S_Normalize(s16* v);

// Dot product b·a via the GTE colour matrix (row L1 = b, IR = a), >> 8
// Скалярний добуток b·a через матрицю кольорів GTE (рядок L1 = b, IR = a), >> 8
#define gte_DotLR(a, b, out)                                                                          \
    __asm__ volatile("lh\t$12, 0(%0)\n\tlh\t$13, 2(%0)\n\tlh\t$14, 4(%0)\n\tmtc2\t$12, $9\n\t"            \
                     "mtc2\t$13, $10\n\tmtc2\t$14, $11\n\tlhu\t$12, 0(%1)\n\tlhu\t$13, 2(%1)\n\t"           \
                     "lh\t$14, 4(%1)\n\tsll\t$13, $13, 16\n\tor\t$12, $12, $13\n\t.word\t0x48CC8000\n\t"   \
                     ".word\t0x48CE8800\n\tnop\n\tnop\n\t.word\t0x4A45E012\n\tmfc2\t$12, $25\n\tnop\n\t" \
                     "sra\t$12, $12, 8\n\tsw\t$12, 0(%2)"                                                   \
                     :                                                                               \
                     : "r"(a), "r"(b), "r"(out)                                                      \
                     : "$12", "$13", "$14", "memory")

static inline s32 Fix16_MulInl(s32 a, s32 b) {
    return ((s64)a * b) >> 16;
}

// Shadow of object o for a single player (camera k) on the plane with normal n through point pos: once per frame builds
// in gShadowMat the projection matrix along the light gSceneLight.dir (deflected from n if they are nearly parallel),
// then scales each quad of the shadow mesh (def->0x2C) by gShadowScale, transforms it with GTE and adds it as a
// semi-transparent POLY_F4 (code 0x2A, B-F blending) with colour gSceneLight.shadowCol
// Тінь об'єкта o для одного гравця (камера k) на площині з нормаллю n через точку pos: раз за кадр будує в gShadowMat
// матрицю проєкції вздовж світла gSceneLight.dir (відхиленого від n, якщо вони майже паралельні), далі кожен
// чотирикутник сітки тіні (def->0x2C) масштабує на gShadowScale, переводить GTE і додає напівпрозорим POLY_F4 (код 0x2A,
// змішування B-F) з кольором gSceneLight.shadowCol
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

    list = FLD(o->def, u32*, 0x2C);
    sh = o->def->unkE >> 12;
    vtx = gVertCam;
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
        gte_DotLR(&a, &l, &dot);
        gShadowScale = dot;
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
            gShadowScale = dot2;
        }
        r = RECIP_SIGNED(gShadowScale);
        xx = a.x * l.x;
        yy = a.y * l.y;
        zz = a.z * l.z;
        sc = Fix16_MulInl(Fix16_MulInl(d[2], a.z << 4) + (Fix16_MulInl(d[1], a.y << 4) + Fix16_MulInl(d[0], a.x << 4)), r);
        gShadowScale = r;
        Vec3_ScaleS(sc, &l.x, gShadowMat.t);
        gShadowMat.m[0][0] = ((yy << 4) >> 16) + ((zz << 4) >> 16);
        gShadowMat.m[0][1] = -((l.x * a.y) >> 12);
        gShadowMat.m[0][2] = -((l.x * a.z) >> 12);
        gShadowMat.m[1][0] = -((l.y * a.x) >> 12);
        gShadowMat.m[1][1] = ((xx << 4) >> 16) + ((zz << 4) >> 16);
        gShadowMat.m[1][2] = -((l.y * a.z) >> 12);
        gShadowMat.m[2][0] = -((l.z * a.x) >> 12);
        gShadowMat.m[2][1] = -((l.z * a.y) >> 12);
        gShadowMat.m[2][2] = ((xx << 4) >> 16) + ((yy << 4) >> 16);
    }
    gListDepth--;
    gte_SetRotMatrix(&gShadowMat);
    gte_SetTransMatrix(&gShadowMat);
    for (q = (u16*)(FLD(o->def, u32*, 0x2C) + 1); cnt != 0; cnt--, q += 4) {
        sv = (SVec16*)0x1F800210;
        for (j = 0; j < 4; j++, sv++) {
            v = (s32*)(vtx + q[j] * 16);
            sv->x = Fix16_MulInl(v[0] >> sh, gShadowScale);
            sv->y = Fix16_MulInl(v[1] >> sh, gShadowScale);
            sv->z = Fix16_MulInl(v[2] >> sh, gShadowScale);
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
        gDisp->primNext = (u8*)(p + 9);
        p[0] = 0x08000000;
        p[1] = 0xE1000740;
        p[2] = 0xE6000003;
        p[3] = gSceneLight.shadowCol | 0x2A000000;
        p[4] = *(u32*)0x1F800230;
        p[5] = *(u32*)0x1F800234;
        p[6] = *(u32*)0x1F80023C;
        p[8] = 0xE6000000;
        p[7] = *(u32*)0x1F800238;
        p[0] = (p[0] & 0xFF000000) | (ot[otz] & 0xFFFFFF);
        ot[otz] = (ot[otz] & 0xFF000000) | ((u32)p & 0xFFFFFF);
    }
}
