// Ai_Steer (ovl_g): 436/560, 37 structural — branches, inlined Fix_Atan2 and direction choice as in the original.
// Remaining: register allocation and spills: the original keeps active in s8 (and uses it as offset 1 for dist), rev in
// s7, lim and slow on the stack. Permuter (20 min) — only hacks (new_var for r+0x1E0, active = on).
// Ai_Steer (ovl_g): 436/560, 37 структурних — гілки, вбудована Fix_Atan2 і вибір напрямку як в оригіналі. Лишився
// розподіл регістрів і спілів: оригінал тримає active у s8 (і бере його як зсув 1 для dist), rev у s7, lim і slow — на
// стеку. Permuter (20 хв) — лише хаки (new_var для r+0x1E0, active = on).
extern s32 D_800CE540[][2];
extern s32 D_8005285C[];


// Angle of vector (b, a) in units of 0x1000 per turn — inlined copy of Fix_Atan2
// Кут вектора (b, a) у одиницях 0x1000 на коло — вбудована копія Fix_Atan2
static inline s32 Fix_Atan2Inl(s32 a, s32 b) {
    s32 oct;
    s32 t;
    s32 i;

    if (b == 0 && a == 0) {
        return 0;
    }
    oct = (b >> 31) & 2;
    if (a < 0) {
        oct |= 4;
    }
    b = ABS(b);
    a = ABS(a);
    if (b < a) {
        oct |= 1;
        t = Fix_SDivInl(b, a);
    } else {
        t = Fix_SDivInl(a, b);
    }
    i = t >> 12;
    t = (Fix_MulInl(t & 0xFFF, ((D_8005285C[i + 1] - D_8005285C[i]) << 4) + 8) + D_8005285C[i]) >> 20;
    switch (oct) {
        case 0:
            return t;
        case 1:
            return 0x400 - t;
        case 2:
            return 0x800 - t;
        case 3:
            return t + 0x400;
        case 4:
            return -t;
        case 5:
            return t - 0x400;
        case 6:
            return t - 0x800;
        case 7:
            return -0x400 - t;
    }
    return 0;
}

// Squared length of vector v (16.16)
// Квадрат довжини вектора v (16.16)
static inline s32 Vec3_SqInl(s32* v) {
    return Fix_MulInl(v[0], v[0]) + Fix_MulInl(v[1], v[1]) + Fix_MulInl(v[2], v[2]);
}

#define F230 (*(u32*)(r + 0x230))
#define F234 (*(u32*)(r + 0x234))
#define M32(o) (*(s32*)(m + (o)))

// AI steering of racer r (model parameters m = r+0x22C): in chase mode (bit 27 of r+0x230) — toward the target r+0x370
// relative to r+0x1F8: side offset side along 0x32E, divided by half the squared distance, × speed (within ±m+0xE8);
// the target angle from Fix_Atan2(side, fwd) decides whether to keep bit 0x400000 (turn in place); otherwise — steering
// from table D_800CE540 (controller axis) by speed (bit 20). Comparing steering with the limit (r+0x358 or r itself,
// field 0x1E8) sets direction bits 0x100/0x200 and 0x80, r+0xC4 gets the steering, r+0x248 the turn strength by speed
// Кермо ШІ гонщика r (параметри моделі m = r+0x22C): у режимі погоні (біт 27 r+0x230) — до цілі r+0x370 відносно
// r+0x1F8: бічне зміщення side уздовж 0x32E, ділене на половину квадрата відстані, × швидкість (у межах ±m+0xE8); кут
// цілі з Fix_Atan2(side, fwd) вирішує, чи тримати біт 0x400000 (поворот на місці); інакше — кермо з таблиці D_800CE540
// (вісь контролера) за швидкістю (біт 20). Порівняння кермування з межею (r+0x358 або сам r, поле 0x1E8) ставить біти
// напрямку 0x100/0x200 і 0x80, у r+0xC4 — кермо, у r+0x248 — сила повороту за швидкістю
void Ai_Steer(u8* r) {
    u8* m;
    u32 rev;
    u32 b20;
    s32 spd;
    s32 lim;
    s32 active;
    s32 steer;
    s32 k;
    s32 d[3];
    s32 side;
    s32 dist;
    s32 fwd;
    s32 slow;
    s32 ang;
    u32 dir;
    u32 on;
    u32 nw;
    u32 clr;
    s32 lat;

    m = *(u8**)(r + 0x22C);
    rev = (F230 >> 27) & 1;
    b20 = (F230 >> 20) & 1;
    spd = Select01((*(u32*)(r + 0x238) & 0x600) != 0, *(s32*)(r + 0x1E0), *(s32*)(r + 0x240));
    if (*(s32*)(r + 0x358) != 0) {
        lim = *(s32*)(*(u8**)(r + 0x358) + 0x1E8);
    } else {
        lim = *(s32*)(r + 0x1E8);
    }
    active = 1;
    if (rev != 0) {
        d[0] = *(s32*)(r + 0x370) - *(s32*)(r + 0x1F8);
        d[1] = *(s32*)(r + 0x374) - *(s32*)(r + 0x1FC);
        d[2] = *(s32*)(r + 0x378) - *(s32*)(r + 0x200);
        side = Fix_MulInl(d[0], *(s16*)(r + 0x32E) << 4) + Fix_MulInl(d[1], *(s16*)(r + 0x330) << 4) +
               Fix_MulInl(d[2], *(s16*)(r + 0x332) << 4);
        dist = Vec3_SqInl(d) >> 1;
        if (!(F230 & 0x40000)) {
            steer = 0;
            if (dist > 0x10) {
                if (dist < 0x1FFF8000) {
                    steer = Fix_MulInl(Fix_SDivInl(side, dist), spd);
                    steer = CLAMP_LOHI(steer, -M32(0xE8), M32(0xE8));
                }
            }
        } else {
            steer = 0;
        }
        fwd = Fix_MulInl(d[0], *(s16*)(r + 0x1C2) << 4) + Fix_MulInl(d[1], *(s16*)(r + 0x1C4) << 4) +
              Fix_MulInl(d[2], *(s16*)(r + 0x1C6) << 4);
        slow = *(s32*)(r + 0x1E0) < M32(0xE0) >> 1;
        ang = Fix_Atan2Inl(side, fwd);
        ang = ABS(ang);
        if (fwd <= 0 || ((F230 & 0x400000) && ang >= 0xAB)) {
            if (slow) {
                steer = M32(0xE8);
                if (side < 0) {
                    steer = -steer;
                }
            }
            F230 |= 0x400000;
        } else if (F230 & 0x400000) {
            F230 = (F230 | 0x1000000) & ~0x400000;
        }
    } else {
        if (b20) {
            k = D_800CE540[*(u16*)(r + 0xAC)][1];
            active = 1;
            if (spd < M32(0x164)) {
                steer = Fix_MulInl(M32(0x184), k);
            } else if (spd > M32(0x168)) {
                steer = Fix_MulInl(M32(0x188), k);
            } else {
                steer = Fix_MulInl(Fix_MulInl(spd - M32(0x164), M32(0x18C)) + M32(0x184), k);
            }
        } else {
            steer = active = 0;
        }
    }
    if (active) {
        dir = (steer < lim) << 8;
        if (steer > lim) {
            dir += 0x200;
        }
        on = dir == 0;
        dir = Select01(rev & on, 0x100, dir);
        nw = 0;
        if (!on) {
            nw = (F230 & dir) == 0;
        }
        clr = 0x300;
        F230 |= dir | (nw << 7);
        if (dir == 0x200) {
            clr = 0x100;
        }
        F230 &= ~(dir == 0x100 ? clr - 0x100 : clr);
        F230 |= 0x200000;
    } else {
        F230 &= ~0x200000;
    }
    *(s32*)(r + 0xC4) = steer;
    lat = 0x7FFFFFFF;
    if (F230 & 0x100) {
        if (!(F230 & 0x200)) {
            lat = *(s32*)(r + 0x27C);
        }
    } else if (F230 & 0x200) {
        lat = -*(s32*)(r + 0x27C);
    }
    if (lat == 0x7FFFFFFF) {
        F230 |= 0x8000;
    } else {
        if (F230 & 0x80) {
            if (lat > 0) {
                F234 |= 2;
            } else {
                F234 &= ~2;
            }
            F230 &= ~0x80;
        }
        if (spd < M32(0x164)) {
            *(s32*)(r + 0x248) = -M32(0x178);
        } else if (spd > M32(0x168)) {
            *(s32*)(r + 0x248) = -M32(0x17C);
        } else {
            *(s32*)(r + 0x248) = -M32(0x178) - Fix_MulInl(spd - M32(0x164), M32(0x180));
        }
        if (F230 & 0x200) {
            *(s32*)(r + 0x248) = -*(s32*)(r + 0x248);
        }
        if ((F234 & 2) && lat > -M32(0x124)) {
            *(s32*)(r + 0x248) =
                Fix_MulInl(Fix_MulInl(lat + M32(0x124), M32(0x120)) + 0x10000, *(s32*)(r + 0x248));
        }
        F230 &= ~0x8000;
    }
}

#undef F230
#undef F234
#undef M32
