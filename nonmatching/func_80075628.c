extern u16 D_800527E0[];

// Inlined Fix_ArcSin: a piecewise linear function over table D_800527E0
// Вбудована Fix_ArcSin: кусково-лінійна функція за таблицею D_800527E0
static inline s32 Fix_TblInl(s32 x) {
    s32 neg;
    s32 lo;
    s32 sh;
    s32 i;
    s32 d;
    s32 r;
    u16* t;
    s32 a;

    neg = 0;
    if (x < 0) {
        neg = 1;
        x = -x;
    }
    if (x > 0xFFFF) {
        r = 0x400;
    } else {
        lo = 0xFFF8;
        i = 0;
        if (x < lo) {
            lo = 0x8000;
            sh = 15;
            while (x >= lo) {
                sh--;
                lo += 1 << sh;
                i += 4;
            }
            lo -= 1 << sh;
            sh -= 2;
        } else {
            i = 0x34;
            sh = 0;
        }
        d = (x - lo) >> sh;
        lo += d << sh;
        i += d;
        t = &D_800527E0[i];
        a = t[0];
        d = x - lo;
        r = ((d * (t[1] - a)) >> sh) + 8;
        r += a;
        r >>= 4;
    }
    if (neg) {
        r = -r;
    }
    return r;
}

static inline void Dir_SetYInl(s16* v, s32 b, s16 y, s32 a) {
    s32 py;
    s32 px;
    s32 pz;
    s32 n;
    s16 t;

    if (a < b) {
        t = (u32)-FIX_DIV_SIGNED(a, b) >> 4;
        y = t < y ? y : t;
    }
    if (y > v[1] || y != v[1]) {
        py = y << 4;
        v[1] = y;
        px = v[0] << 4;
        pz = v[2] << 4;
        n = Fix_Mul64(px, px) + Fix_Mul64(pz, pz);
        if (n < 6) {
            px = 0;
            pz = 0x28F;
            n = 6;
        }
        py = SquareRoot12(FIX_DIV_SIGNED(0x10000 - Fix_Mul64(py, py), n)) << 2;
        v[0] = Fix_Mul64(py, px) >> 4;
        v[2] = Fix_Mul64(py, pz) >> 4;
    }
}

s32 func_80075628(u8* r, s16* n, s32 spd) {
    s32 hit;
    s32 air;
    s32 d;
    s32 base;
    s32 k;
    s32 c;
    s32 h;
    s32 py;
    s32 ang[2];
    s32 e;
    s16* dir;

    hit = 0;
    if (*(u32*)(r + 0x234) & 0x61D800) {
        return hit;
    }
    if (*(u32*)(r + 0x238) & 0x7FF) {
        return hit;
    }
    air = *(u32*)(r + 0x184) & 1;
    if ((spd > 0x8000 && *(s32*)(r + 0x1E0) > 0xB2D0E) || *(s8*)(r + 0x216) == 4) {
        hit = 1;
    }
    if (hit) {
        air = 1;
    } else if (air) {
        dir = (s16*)(r + 0x1C2);
        d = Vec3_DotS(n, dir);
        if (d <= 0) {
            base = (dir[1] - (s16)(Fix_Mul64(d, n[1] << 4) >> 4)) << 4;
            for (k = 0; k < 2; k++) {
                ang[k] = Fix_TblInl(Select01(k, base, dir[1] << 4));
            }
            hit = ang[1] - ang[0] >= *(s32*)(*(u8**)(r + 0x22C) + 0x1B8);
        }
    } else if (*(u8**)(r + 0x33C) != NULL) {
        d = Vec3_DotS((s16*)(*(u8**)(r + 0x154) + 0xE), (s16*)(r + 0x1C2));
        h = *(s16*)(*(u8**)(r + 0x33C) + 0x32);
        if ((h ^ *(s32*)(r + 0x16C)) >= 0 && ABS(h) < *(s16*)(r + 0x1E2)) {
            hit = ABS(d) > 0xB4FD;
        }
    }
    if (hit) {
        *(u32*)(r + 0x238) |= 0xC00;
        if (!air) {
            py = *(s16*)(r + 0x1C4) << 4;
            if (*(s32*)(r + 0x1E0) <= 0x35A510) {
                if (*(s32*)(r + 0x1E0) <= 0x23C360) {
                    c = 0x16;
                } else {
                    c = Fix_Mul64(0x13AF5, 0x35A511 - *(s32*)(r + 0x1E0)) >> 16;
                }
                e = Fix_ArcSin(py);
                py = Trig_CosInl(c + (0x400 - e));
            }
            Dir_SetYInl((s16*)(r + 0x1C2), *(s32*)(r + 0x240), (u32)py >> 4, 0x1BAFFFE);
        }
    }
    return hit;
}
