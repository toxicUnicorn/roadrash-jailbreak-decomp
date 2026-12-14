// Draft (solo, 2026-10-29): 7 structural of 712 (the first version per Ghidra — 121). Collision of point p with the
// octagon of bike r (corners 0xC4, step 12, idx order by side/nf): distances to 8 faces, the deepest face or division
// along e; returns side 2/3, 0 or 6 (no contact). Found: i0/i1/i2 as locals; 0x2666 via slack (register); dot and the
// division result are one variable t; sel = (c0 + (2 - res) + 8) % 8; dist[sel] clamped with a ternary. Remaining:
// s4/s5 (best and k), copies t0/t1 before the pts loop, returning res via v1.
// Чернетка (соло, 2026-10-29): 7 структурних з 712 (перша версія за Ghidra — 121). Зіткнення точки p з восьмикутником
// мотоцикла r (кути 0xC4, крок 12, порядок idx за side/nf): відстані до 8 граней, найглибша грань або ділення уздовж e;
// повертає бік 2/3, 0 або 6 (немає дотику). Знайдено: i0/i1/i2 як локальні; 0x2666 через slack (регістр); dot і
// результат ділення — одна змінна t; sel = (c0 + (2 - res) + 8) % 8; dist[sel] обмежено тернарним виразом. Лишилося:
// s4/s5 (best і k), копії t0/t1 перед циклом pts, повернення res через v1.
s32 Vec2_Normalize(s32* v);

s32 func_800ADC74(u8* r, u8* p, s32 rad, s32* out, s32* dep) {
    s32 pts[8][2];
    s32 nrm[8][2];
    s32 off[3];
    s32 dist[8];
    s8 idx[6];
    s32 a[2];
    s32 b[2];
    s32 c[2];
    s32 e[2];
    s32 res;
    s32 side;
    s32 m;
    s32 i0;
    s32 i1;
    s32 i2;
    s32 yaw;
    s32 nf;
    s32 ang;
    s32 k;
    s32 c0;
    s32 code;
    s32 i;
    s32 n;
    s32 j;
    s32 d;
    s32 t;
    s32 best;
    s32 bi;
    s32 sel;
    s32 pen;
    s32 slack;
    s16 roll;

    best = 0;
    ang = 0;
    side = *(s32*)(r + 0xC8) < *(s32*)(r + 0xEC);
    m = -side;
    i2 = (m & 1) + 1;
    m &= 4;
    i0 = m + 3;
    i1 = m + 2;
    yaw = *(s32*)(r + 0x2A4) * 652 >> 16;
    nf = *(s32*)(r + 0x27C) >= 0;
    idx[0] = i0;
    idx[1] = i1;
    if (nf) {
        i2 ^= 7;
    }
    idx[3] = i0 ^ 6;
    idx[4] = i1 ^ 6;
    idx[2] = i2;
    idx[5] = i2 ^ 6;
    roll = *(s16*)(r + 0x20C);
    if (ABS(roll) > 0xFC0) {
        a[0] = *(s16*)(r + 0x204) << 4;
        a[1] = *(s16*)(r + 0x208) << 4;
        b[0] = *(s16*)(r + 0x210) << 4;
        b[1] = *(s16*)(r + 0x214) << 4;
    } else {
        a[0] = *(s16*)(r + 0x1B0) << 4;
        a[1] = *(s16*)(r + 0x1B4) << 4;
        b[0] = *(s16*)(r + 0x1BC) << 4;
        b[1] = *(s16*)(r + 0x1C0) << 4;
        Vec2_Normalize(a);
        Vec2_Normalize(b);
    }
    c[0] = *(s16*)(r + 0x1B6) << 4;
    c[1] = *(s16*)(r + 0x1BA) << 4;
    e[0] = *(s16*)(r + 0x1C2) << 4;
    e[1] = *(s16*)(r + 0x1C6) << 4;
    Vec2_Normalize(e);
    if (Vec2_Normalize(c) != 0) {
        ang = 0x400 - Fix_ArcSin(Vec2_Dot(a, c));
    }
    ang = ang - 0x400 + (-side & (0x800 - ang - ang));
    if (side == nf) {
        c0 = 7;
        if (yaw >= 0) {
            k = 1;
            res = 3;
            code = 0x132;
        } else {
            c0 = 1;
            res = 2;
            if (yaw >= ang) {
                k = 2;
                code = 0x231;
            } else {
                k = 3;
                code = 0x321;
            }
        }
    } else {
        c0 = 0;
        if (yaw > 0) {
            res = 3;
            if (yaw >= ang) {
                k = 1;
                code = 0x123;
            } else {
                k = 2;
                code = 0x213;
            }
        } else {
            k = 3;
            c0 = 2;
            res = 2;
            code = 0x312;
        }
    }
    Vec3_ScaleS(-Fix_Mul64(D_800CCE38, *(s32*)(r + 0x1E0)), (s16*)(r + 0x1C2), off);
    j = k;
    pts[k][0] = ((Vec3i*)(r + 0xC4))[idx[k]].unk0;
    pts[k][1] = ((Vec3i*)(r + 0xC4))[idx[k]].unk8;
    for (; j < k + 3; j++) {
        pts[j + 1][0] = ((Vec3i*)(r + 0xC4))[idx[j]].unk0 + off[0];
        pts[j + 1][1] = ((Vec3i*)(r + 0xC4))[idx[j]].unk8 + off[2];
    }
    j %= 6;
    pts[k + 4][0] = ((Vec3i*)(r + 0xC4))[idx[j]].unk0 + off[0];
    pts[k + 4][1] = ((Vec3i*)(r + 0xC4))[idx[j]].unk8 + off[2];
    pts[(k + 5) % 8][0] = ((Vec3i*)(r + 0xC4))[idx[j]].unk0;
    pts[(k + 5) % 8][1] = ((Vec3i*)(r + 0xC4))[idx[j]].unk8;
    j = (j + 1) % 6;
    pts[(k + 6) % 8][0] = ((Vec3i*)(r + 0xC4))[idx[j]].unk0;
    pts[(k + 6) % 8][1] = ((Vec3i*)(r + 0xC4))[idx[j]].unk8;
    j = (j + 1) % 6;
    pts[(k + 7) % 8][0] = ((Vec3i*)(r + 0xC4))[idx[j]].unk0;
    pts[(k + 7) % 8][1] = ((Vec3i*)(r + 0xC4))[idx[j]].unk8;
    nrm[0][0] = -b[0];
    nrm[0][1] = -b[1];
    nrm[4][0] = b[0];
    nrm[4][1] = b[1];
    nrm[code & 0xF][0] = -a[0];
    nrm[code & 0xF][1] = -a[1];
    nrm[(code & 0xF) + 4][0] = a[0];
    nrm[(code & 0xF) + 4][1] = a[1];
    if (side) {
        nrm[(code & 0xF0) >> 4][0] = c[1];
        nrm[(code & 0xF0) >> 4][1] = -c[0];
        nrm[((code & 0xF0) >> 4) + 4][0] = -c[1];
        nrm[((code & 0xF0) >> 4) + 4][1] = c[0];
    } else {
        nrm[(code & 0xF0) >> 4][0] = -c[1];
        nrm[(code & 0xF0) >> 4][1] = c[0];
        nrm[((code & 0xF0) >> 4) + 4][0] = c[1];
        nrm[((code & 0xF0) >> 4) + 4][1] = -c[0];
    }
    nrm[(u32)code >> 8][0] = -e[1];
    nrm[(u32)code >> 8][1] = e[0];
    nrm[((u32)code >> 8) + 4][0] = e[1];
    nrm[((u32)code >> 8) + 4][1] = -e[0];
    for (i = 0; i < 8; i++) {
        dist[i] = Fix_Mul64(nrm[i][0], *(s32*)(p + 0xC) - pts[i][0]) + Fix_Mul64(nrm[i][1], *(s32*)(p + 0x14) - pts[i][1]);
        if (dist[i] < -rad) {
            return 6;
        }
    }
    for (j = (k + 5) % 8; j != k; j = (j + 1) % 8) {
        if (dist[j] < best) {
            best = dist[j];
            bi = j;
        }
    }
    if (best < 0) {
        pen = rad + best;
        out[0] = Fix_Mul64(nrm[bi][0], pen);
        out[2] = Fix_Mul64(nrm[bi][1], pen);
    } else {
        best = 0x140000;
        sel = (c0 + (2 - res) + 8) % 8;
        slack = 0x2666;
        dist[sel] -= slack;
        dist[sel] = dist[sel] < 0 ? 0 : dist[sel];
        for (j = (k + 5) % 8; j != k; j = (j + 1) % 8) {
            t = Vec2_Dot(nrm[j], e);
            if (ABS(t) >= 0x84) {
                t = FIX_DIV_SIGNED(dist[j], -t);
            } else {
                t = 0x140000;
            }
            if (t < best && -rad < t) {
                best = t;
                bi = j;
            }
        }
        if (best == 0x140000) {
            return 6;
        }
        if (bi == sel) {
            best = FIX_DIV_SIGNED(dist[bi] + slack, -Vec2_Dot(nrm[bi], e));
        }
        pen = rad + best;
        out[0] = Fix_Mul64(e[0], -pen);
        out[2] = Fix_Mul64(e[1], -pen);
    }
    out[1] = 0;
    *dep = ABS(pen);
    if (bi == c0 || bi == (c0 + 1) % 8) {
        return res;
    }
    return res == 3 ? 0 : 3;
}
