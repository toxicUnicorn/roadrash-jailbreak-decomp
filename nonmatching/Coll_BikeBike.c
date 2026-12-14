// Coll_BikeBike (G, 2026-10-28, from Ghidra): 43 structural mismatches out of 559. Main: GCC merges the early exit
// (side normal shorter than 0x11) with the final «miss» into one block, while the original has two (the final one goes
// through a separate `move v0,zero` before the epilogue); the initial `side` (original: slti/xori in s4, here via `side
// ^= 1`), register 1/lengths and the order of adding 0xC4 for the first corner.
// Corner indices, the side and *oq — via SEL01(c, a, b) = a + (-(c) & (b - a)), i.e. «c ? b : a» without a branch (this
// is how the original gets the masks `(-side & -3) + 3`, `~-(hit & 1) & 3`; this GCC does not turn ternary expressions
// into masks).
// Coll_BikeBike (G, 2026-10-28, з Ghidra): 43 структурні розбіжності з 559. Основне: GCC зливає ранній вихід (нормаль
// сторони коротша за 0x11) із кінцевим «провалом» в один блок, а в оригіналі їх два (кінцевий іде через окреме `move
// v0,zero` перед епілогом); початковий `side` (оригінал: slti/xori у s4, тут через `side ^= 1`), регістр 1/довжини і
// порядок додавання 0xC4 для першого кута.
// Індекси кутів, сторона й *oq — через SEL01(c, a, b) = a + (-(c) & (b - a)), тобто «c ? b : a» без розгалуження (так
// оригінал отримує маски `(-side & -3) + 3`, `~-(hit & 1) & 3`; тернарних виразів цей GCC у маски не перетворює).
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a)))) // as in src/ovl_g/ovl_g.c: «c ? b : a» without a branch / як у src/ovl_g/ovl_g.c: «c ? b : a» без розгалуження
// Collision of two bikes o1 and o2 in the plane: the rectangle of one (half-width 0x130, length 0x138) and four corners
// of the other (from frame 0xC4, in the axis system 0x1B0/0x1B6 and point 0xB8 of the first). Two passes: corners of
// the second against sides of the first, then vice versa (side normals from the corners). If a corner got inside,
// writes the corner number (0x100 | c) and side number (0x200 | e) to the output variables, the push-out offset to push
// and returns the object whose corner got inside; otherwise 0
// Зіткнення двох мотоциклів o1 і o2 у площині: прямокутник одного (півширина 0x130, довжина 0x138) і чотири кути іншого
// (з рамки 0xC4, у системі осей 0x1B0/0x1B6 і точки 0xB8 першого). Два проходи: кути другого проти сторін першого,
// потім навпаки (нормалі сторін із кутів). Якщо кут увійшов, пише номери кута (0x100 | c) і сторони (0x200 | e) у
// вихідні змінні, зсув відштовхування в push і повертає об'єкт, чий кут увійшов; інакше 0
u8* Coll_BikeBike(u8* o1, u8* o2, s32 fl, s32 x, s32 y, s32 z, s32* out1, s32* out2, s32* push) {
    s32 a[4][2];
    s32 b[4][2];
    s32 n[4][2];
    s32 va[4];
    s32 vb[4];
    s32 d[4];
    u8* p;
    u8* q;
    u8* me;
    u8* him;
    s32 (*pa)[2];
    s32 (*pb)[2];
    s32* op;
    s32* oq;
    s32* om;
    s32* oh;
    u8* c;
    s32 pass;
    s32 side;
    s32 i;
    s32 j;
    s32 hit;
    s32 len;
    s32 k;
    s32 px;
    s32 py;
    s32 e;
    s32 d2;
    s32 f;
    s32 hx = 0x83;
    s32 hy = 0x83;
    s32 miss = 1;

    pass = 0;
    if (fl & 2) {
        o2 = *(u8**)(o2 + 0x358);
    } else if (fl & 1) {
        o1 = *(u8**)(o1 + 0x358);
    }
    side = z > 0;
    if (x <= 0x800) {
        side ^= 1;
    }
    if (y > 0 ? side != 1 : side != 0) {
        me = o2;
        him = o1;
        om = out2;
        oh = out1;
    } else {
        me = o1;
        him = o2;
        om = out1;
        oh = out2;
    }
    a[0][0] = -*(s32*)(me + 0x130);
    a[0][1] = 0;
    a[1][0] = *(s32*)(me + 0x130);
    a[1][1] = 0;
    a[2][0] = *(s32*)(me + 0x130);
    a[2][1] = -*(s32*)(me + 0x138);
    a[3][0] = -*(s32*)(me + 0x130);
    a[3][1] = -*(s32*)(me + 0x138);
    c = him + (SEL01(side, 3, 0) * 12 + 0xC4);
    b[0][0] = Plane_SignedDist(c, me + 0x1B0, me + 0xB8);
    b[0][1] = Plane_SignedDist(c, me + 0x1B6, me + 0xB8);
    c = him + (SEL01(side, 2, 1) * 12 + 0xC4);
    b[1][0] = Plane_SignedDist(c, me + 0x1B0, me + 0xB8);
    b[1][1] = Plane_SignedDist(c, me + 0x1B6, me + 0xB8);
    c = him + (SEL01(side, 6, 5) * 12 + 0xC4);
    b[2][0] = Plane_SignedDist(c, me + 0x1B0, me + 0xB8);
    b[2][1] = Plane_SignedDist(c, me + 0x1B6, me + 0xB8);
    c = him + (SEL01(side, 7, 4) * 12 + 0xC4);
    b[3][0] = Plane_SignedDist(c, me + 0x1B0, me + 0xB8);
    b[3][1] = Plane_SignedDist(c, me + 0x1B6, me + 0xB8);

    while (1) {
        if (pass > 0) {
            p = him;
            pa = b;
            op = oh;
            q = me;
            pb = a;
            oq = om;
            px = b[3][0];
            py = b[3][1];
            for (i = 0; i < 4; i++) {
                n[i][0] = b[i][1] - py;
                n[i][1] = px - b[i][0];
                len = Fix_Mul64(n[i][0], n[i][0]) + Fix_Mul64(n[i][1], n[i][1]);
                if (len < 0x11) {
                    *out2 = 0;
                    *out1 = 0;
                    return NULL;
                }
                len = RECIP_SIGNED(SquareRoot12(len) << 2);
                n[i][0] = Fix_Mul64(len, n[i][0]);
                n[i][1] = Fix_Mul64(len, n[i][1]);
                px = b[i][0];
                py = b[i][1];
            }
            if (n[0][0] < 0x400) {
                pass |= 0x10;
            }
        } else {
            p = me;
            pa = a;
            op = om;
            q = him;
            pb = b;
            oq = oh;
            n[0][0] = 0x10000;
            n[0][1] = 0;
            n[1][0] = 0;
            n[1][1] = -0x10000;
            n[2][0] = -0x10000;
            n[2][1] = 0;
            n[3][0] = 0;
            n[3][1] = 0x10000;
        }
        hit = 0;
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 4; j++) {
                d[j] = Fix_Mul64(pb[i][0] - pa[j][0], n[j][0]) + Fix_Mul64(pb[i][1] - pa[j][1], n[j][1]);
                if (d[j] + 0x400 < 0) {
                    break;
                }
            }
            if (j >= 4) {
                hit |= 1 << i;
                break;
            }
        }
        if (hit != 0) {
            if (Plane_SignedDist(q + 0x1D4, p + 0x204, p + 0x1D4) < 0) {
                i = 2;
                if (hit & 2) {
                    i = 1;
                }
                e = SEL01((pass & 0x10) != 0, 0, n[0][1] < 0 ? 5 : 4);
                py = pb[i][1];
                px = pb[i][0] - 0x80000;
            } else {
                i = SEL01(hit & 1, 3, 0);
                e = SEL01((pass & 0x10) != 0, 2, n[0][1] < 0 ? 4 : 5);
                py = pb[i][1];
                px = pb[i][0] + 0x80000;
            }
            d2 = Fix_Mul64(px - pa[e][0], n[e][0]) + Fix_Mul64(py - pa[e][1], n[e][1]);
            if (d[e] - d2 < 0x83 && d2 < 0x83) {
                miss = 0;
            } else {
                f = FIX_DIV_SIGNED(-d2, d[e] - d2);
                if (f >= -0xF) {
                    hx = Fix_Mul64(0x10000 - f, px) + Fix_Mul64(f, pb[i][0]);
                    miss = 0;
                    hy = Fix_Mul64(0x10000 - f, py) + Fix_Mul64(f, pb[i][1]);
                }
            }
        }
        pass++;
        if (miss == 0) {
            break;
        }
        if (pass >= 2) {
            *out2 = 0;
            *out1 = 0;
            return NULL;
        }
    }
    if (e == 1) {
        e = 4;
    } else if (e == 3) {
        e = 5;
    }
    *oq = i | 0x100;
    *op = e | 0x200;
    *oq = SEL01(e == 0 || e == 2, *oq, (e ^ 2) | 0x200);
    px = (hx - pb[i][0]) * 5 / 4;
    py = (hy - pb[i][1]) * 5 / 4;
    Vec3_ScaleS(px, (s16*)(me + 0x1B0), va);
    Vec3_ScaleS(py, (s16*)(me + 0x1B6), vb);
    push[0] = va[0] + vb[0];
    push[1] = va[1] + vb[1];
    push[2] = va[2] + vb[2];
    return q;
}
