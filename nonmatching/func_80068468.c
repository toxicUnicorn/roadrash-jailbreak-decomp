// Draft (solo, 2026-10-28): 43 structural differences (2026-10-29: the inverted basis r+0x100 via inline Mat_InvBasis —
// the stores go in order; remaining: the original reads from r but writes through a separate pointer, ours the other
// way round). The rest: (1) GCC keeps the address 0x1F8002BC in s0 across the call to ScaleMatrix and uses it for the
// first argument of Verts_Project, the original — in a0 (before the call) and then `lw` from a constant address; (2)
// the transposed matrix r+0x100: the original writes through base v1 = r+0x100 (except [0][0]), ours has GCC fold the
// offsets. Matched: the matrix copies (gte_CopyMatrix/gte_CopyRot), MulMatrix0, the lighting loop (j++ before
// gte_stmac1sr8, offset `(j * 8 + 4)`), the switch by kind, the bit 0x40000 condition (the |= branch first), the box
// corners via s32 (*)[3] from r+0xC4.
// Model tree node r (camera i): pushes onto the scratchpad stack matrix r+0x88 and the rotation (kind 3 — r+0x68 ×
// bone, otherwise the bone) with offset r+0x50, multiplies by the parent, scales by r+0x4C, calls Verts_Project; if the
// model has normals (+0x28) and bit 0x10 in gGameState->raceMode is not off — vertex brightness (0..0x1F) into
// 0x1F800140; draws by kind, pops the matrix and recursively walks child nodes 0x38/0x40
// Чернетка (соло, 2026-10-28): 43 структурні розбіжності (2026-10-29: обернений базис r+0x100 через inline Mat_InvBasis
// — записи йдуть за порядком; лишилося: оригінал читає від r, а пише через окремий покажчик, у нас навпаки). Решта: (1)
// GCC тримає адресу 0x1F8002BC в s0 протягом виклику ScaleMatrix і бере її для першого аргументу Verts_Project,
// оригінал — у a0 (до виклику) і далі `lw` за сталою адресою; (2) транспонована матриця r+0x100: оригінал пише через
// базу v1 = r+0x100 (окрім [0][0]), у нас GCC згортає зміщення. Збіглися: копії матриць (gte_CopyMatrix/gte_CopyRot),
// MulMatrix0, цикл освітлення (j++ перед gte_stmac1sr8, зсув `(j * 8 + 4)`), switch за видом, умова біта 0x40000 (гілка
// |= першою), кути коробки через s32 (*)[3] від r+0xC4.
// Вузол дерева моделі r (камера i): кладе на стек scratchpad матрицю r+0x88 і поворот (вид 3 — r+0x68 × кістка, інакше
// кістка) зі зсувом r+0x50, множить на батьківську, масштабує за r+0x4C, викликає Verts_Project; якщо в моделі є
// нормалі (+0x28) і не вимкнено біт 0x10 у gGameState->raceMode — яскравість вершин (0..0x1F) у 0x1F800140; малює за
// видом, знімає матрицю й рекурсивно обходить дочірні вузли 0x38/0x40
// IR1..IR3 from an SVECTOR (three consecutive s16)
// IR1..IR3 з SVECTOR (три s16 поспіль)
#define gte_ldsv(r0)                                                                              \
    __asm__ volatile("lhu\t$12, 0(%0)\n\tlhu\t$13, 2(%0)\n\tlhu\t$14, 4(%0)\n\t"                     \
                     ".word\t0x488C4800\n\t.word\t0x488D5000\n\t.word\t0x488E5800"                  \
                     :                                                                            \
                     : "r"(r0)                                                                    \
                     : "$12", "$13", "$14")

// Row 0 of the GTE colour matrix (control registers 16, 17) from an SVECTOR
// Рядок 0 колірної матриці GTE (керівні регістри 16, 17) з SVECTOR
#define gte_ldsvlcrow0(r0)                                                                       \
    __asm__ volatile("lhu\t$12, 0(%0)\n\tlhu\t$13, 2(%0)\n\tnop\n\tsll\t$13, $13, 16\n\tor\t$12, $12, $13\n\t" \
                     "lh\t$13, 4(%0)\n\t.word\t0x48CC8000\n\t.word\t0x48CD8800"                     \
                     :                                                                            \
                     : "r"(r0)                                                                    \
                     : "$12", "$13")

// IR × colour matrix (MVMVA sf=0, mx=2, v=IR, cv=none)
// IR × колірна матриця (MVMVA sf=0, mx=2, v=IR, cv=немає)
#define gte_mvlcir() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A45E012")

// MAC1 >> 8 into s32
// MAC1 >> 8 у s32
#define gte_stmac1sr8(r0) \
    __asm__ volatile(".word\t0x480CC800\n\tnop\n\tsra\t$12, $12, 8\n\tsw\t$12, 0(%0)" : : "r"(r0) : "$12", "memory")

static inline void Mat_SetInl2(s16* d, s32 v) {
    *d = v;
}

void ScaleMatrix(Mat* m, s32* v);
void TransposeMatrix(Mat* src, Mat* dst);

// Inverse (transposed) rotation matrix m into d: rows 1 and 2 — from the negated columns 0 and 1, row 0 — column 2
// Обернена (транспонована) матриця повороту m у d: рядки 1 і 2 — з від'ємними стовпцями 0 і 1, рядок 0 — стовпець 2
static inline void Mat_InvBasis(s16 (*m)[3], s16 (*d)[3]) {
    Mat_SetInl2(&d[1][0], -m[0][0]);
    Mat_SetInl2(&d[1][1], -m[1][0]);
    Mat_SetInl2(&d[1][2], -m[2][0]);
    Mat_SetInl2(&d[2][0], -m[0][1]);
    Mat_SetInl2(&d[2][1], -m[1][1]);
    Mat_SetInl2(&d[2][2], -m[2][1]);
    Mat_SetInl2(&d[0][0], m[0][2]);
    Mat_SetInl2(&d[0][1], m[1][2]);
    Mat_SetInl2(&d[0][2], m[2][2]);
}

void func_80068468(u8* r, s32 i) {
    u32 kind;
    s32 n;
    s32 j;
    s32 c;
    u8* h;
    s32 (*c8)[3];
    s16 (*s)[3];
    s32 v[3];
    Mat m;
    s32 lv[3];
    s16 sv[3];
    s32 mac;

    kind = (*(u16*)(*(u8**)r + 0xE) & 0x78) >> 3;
    *(Mat**)0x1F8002BC = (Mat*)0x1F800300;
    gte_CopyMatrix(*(Mat**)0x1F8002BC, r + 0x88);
    ((Mat*)0x1F800320)->t[0] = *(s32*)(r + 0x50);
    ((Mat*)0x1F800320)->t[1] = *(s32*)(r + 0x54);
    ((Mat*)0x1F800320)->t[2] = *(s32*)(r + 0x58);
    *(Mat**)0x1F8002BC = (Mat*)0x1F800320;
    if (*(s8*)(r + 0x48) != 3) {
        gte_CopyRot(*(Mat**)0x1F8002BC, *(u8**)(r + 4) + 4);
    } else {
        gte_MulMatrix0(r + 0x68, *(u8**)(r + 4) + 4, r + 0x68);
        gte_CopyRot(*(Mat**)0x1F8002BC, r + 0x68);
        if ((kind == 1 || kind == 4) && *(s32*)(r + 0x34) == 0 && *(s32*)(r + i * 4 + 0x2C) < 0x500) {
            c8 = (s32(*)[3])(r + 0xC4);
            Obj_GetDrawPos(r, v);
            c8[4][0] = (v[0] << 10) - *(s32*)(r + 0xB8);
            c8[4][1] = (v[1] << 10) - *(s32*)(r + 0xBC);
            c8[4][2] = (v[2] << 10) - *(s32*)(r + 0xC0);

            Mat_InvBasis(((Racer*)r)->m, (s16(*)[3])(r + 0x100));
            *(u8*)(r + 0x223) = 1;
        }
    }
    gte_MulMatrix0(*(Mat**)0x1F8002BC - 1, *(Mat**)0x1F8002BC, *(Mat**)0x1F8002BC);
    if (*(s32*)(r + 0x4C) != 0x10000) {
        v[0] = (*(s32*)(r + 0x4C) << 12) >> 16;
        v[1] = 0x1000;
        v[2] = 0x1000;
        ScaleMatrix(*(Mat**)0x1F8002BC, v);
    }
    h = **(u8***)(r + 4);
    n = *(s32*)(h + 0x10);
    Verts_Project(*(Mat**)0x1F8002BC, *(u16*)(h + 0xE), (s16*)(*(u8**)(*(u8**)r + 0x24) + (n * 8 + 4)),
                  (s32*)(gVertCam + n * 16), (s16*)((u8*)gVertSxy + n * 4), gVertClip + n);
    if (!(gGameState->raceMode & 0x10) && *(u8**)(*(u8**)r + 0x28) != NULL) {
        mac = 0;
        TransposeMatrix(&gCams[i]->view, &m);
        gte_SetRotMatrix(&m);
        gte_ldv0(&gSceneLight.dir);
        gte_rtv0();
        gte_stlvnl(lv);
        sv[0] = lv[0];
        sv[1] = lv[1];
        sv[2] = lv[2];
        gte_ldsv(*(u8**)(*(u8**)r + 0x28) + 4);
        gte_ldsvlcrow0(sv);
        gte_mvlcir();
        gte_stmac1sr8(&mac);
        n = **(s32**)(*(u8**)r + 0x28);
        for (j = 1; j < n;) {
            gte_ldsv(*(u8**)(*(u8**)r + 0x28) + (j * 8 + 4));
            gte_ldsvlcrow0(sv);
            gte_mvlcir();
            if (mac < 0) {
                mac = 0;
            }
            c = mac >> 11;
            if (c > 0x1F) {
                c = 0x1F;
            }
            ((u8*)0x1F800140)[j - 1] = c;
            j++;
            gte_stmac1sr8(&mac);
        }
        if (mac < 0) {
            mac = 0;
        }
        c = mac >> 11;
        if (c > 0x1F) {
            c = 0x1F;
        }
        ((u8*)0x1F800140)[j - 1] = c;
    }
    switch (kind) {
        case 1:
        case 4:
            Model_DrawByBones((u8**)r);
            break;
        case 2:
            if (*(s32*)(r + 0x254) != 0
                && (!(*(u32*)(r + 0x230) & 0x8000000) || *(s32*)(r + 0x258) < *(s32*)(r + 0x254) << 1)) {
                *(u32*)(r + 0x24) |= 0x40000;
            } else {
                *(u32*)(r + 0x24) &= ~0x40000;
            }
            Bike_Draw(r);
            break;
        case 3:
        case 5:
        case 6:
            Model_DrawFar((u8**)r);
            break;
    }
    *(Mat**)0x1F8002BC -= 1;
    TrackObj_Draw(r, i);
    for (j = 0; j < 2; j++) {
        if (*(u8**)(r + j * 8 + 0x38) != NULL
            && ((kind != 1 && kind != 4) || *(u16*)(*(u8**)r + 0x18) == 0x11)) {
            Obj_IsVisible(*(Racer**)(r + j * 8 + 0x38), i);
            func_80068468(*(u8**)(r + j * 8 + 0x38), i);
        }
    }
}
