// Obj_DrawShadowQuad draft (trackobj, 434 instructions): control flow, calls and GTE match, 150 mismatches remain —
// mostly temporary register names: in the first loop the original puts the products in t2/t3 and t0/t1, so the spare
// reload registers are t8/t9 (ours t2/t3); in the second loop a different givs allocation; the frame is 8 bytes smaller
// (in the original 0x148..0x14F is unused). Needs TexRect and SVec16 at the start of trackobj.c
// Чернетка Obj_DrawShadowQuad (trackobj, 434 інструкції): керування, виклики й GTE збігаються, лишилось 150
// розбіжностей — здебільшого імена тимчасових регістрів: у першому циклі оригінал кладе добутки в t2/t3 і t0/t1, тож
// запасні регістри перезавантаження — t8/t9 (у нас t2/t3); у другому циклі інший розподіл givs; кадр на 8 байтів менший
// (в оригіналі 0x148..0x14F не використано). Потребує TexRect і SVec16 на початку trackobj.c

// s16 vector without padding (6 bytes)
// Вектор s16 без доповнення (6 байтів)
typedef struct {
    /* 0x0 */ s16 v[3];
} SVec3;


s32 RotAverage4(SVec16* v0, SVec16* v1, SVec16* v2, SVec16* v3, s32* sxy0, s32* sxy1, s32* sxy2, s32* sxy3,
                s32* p, s32* flag);

// GTE rotation matrix from a MATRIX in memory and zero translation
// Матриця обертання GTE з MATRIX у пам'яті і нульовий зсув
#define gte_SetRotMatrixTransZero(r0)                                                            \
    __asm__ volatile("lw\t$12, 0(%0)\n\tlw\t$13, 4(%0)\n\t.word\t0x48CC0000\n\t.word\t0x48CD0800\n\t" \
                     "lw\t$12, 8(%0)\n\tlw\t$13, 12(%0)\n\tlw\t$14, 16(%0)\n\t.word\t0x48CC1000\n\t"   \
                     ".word\t0x48CD1800\n\tsubu\t$12, $12, $12\n\t.word\t0x48CE2000\n\t"              \
                     ".word\t0x48CC2800\n\t.word\t0x48CC3000\n\t.word\t0x48CC3800"                    \
                     :                                                                            \
                     : "r"(r0)                                                                    \
                     : "$12", "$13", "$14")

// Like Prim_AddFT4, but without color, depth offset and blend bits in tpage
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

// Dot product of an s32 vector with an s16 normal (4.12)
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
// gSceneLight.dir (tilted away from n if they are nearly parallel) to the plane through pos and draws with texture
// gTexRects[0] in camera b
// Імовірно, тінь-чотирикутник під об'єктом o на площині з нормаллю n: кути o->corner зсуває вздовж напрямку
// gSceneLight.dir (відхиленого від n, якщо вони майже паралельні) до площини через pos і малює текстурою gTexRects[0] у
// камері b
void Obj_DrawShadowQuad(TrackObj* o, s32 b, s32* pos, s16* n) {
    SVec3 v;
    s32 out[4][3];
    SVec3 tmp;
    s32 d[3];
    struct {
        s32 w[6][4]; // world-space corners (1/1024), the fourth word is unused / кути у світі (1/1024), четверте слово не використовується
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
    v.v[0] = src[0];
    v.v[1] = src[1];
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
        d[0] = pos[0] - o->corner[j][0];
        d[1] = pos[1] - o->corner[j][1];
        d[2] = pos[2] - o->corner[j][2];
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
