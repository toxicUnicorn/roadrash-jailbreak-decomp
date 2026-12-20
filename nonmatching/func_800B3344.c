// Draft of Prop_BounceOffPlane (G): 2 scheduling differences, the rest matches. (1) After clamping d (MaxInl) the original
// keeps d in a0 and stores it to the stack only after reading 0x250 (in the beqz slot), while GCC takes v1 and stores
// immediately. (2) The bltz delay slot after Vec_ReflectPlane is empty in the original (nop), while GCC puts li 0x8000
// there. The prototype in ovl_g.c is already updated: s32 Prop_BounceOffPlane(u8* r, u8* p, s16* n, s32 mode). Did not help
// (2026-10-30): if instead of MaxInl (< or <=, -0xE666 > d), MaxInl(Vec3_DotS(...), -0xE666) as one expression — 6–10
// structural
//
// Bounce of r off a plane (point p, normal n). If p is given, checks whether at least one of the 8 points 0xC4 is below
// the plane (Plane_FindDeepestOf8) — if not, returns 0; mode ≠ 0 — pushes r out by depth d along n (Obj_Translate). For
// mode 1 at speed 0x1E4 ≤ 0x7FFF or with bit 3 in 0x250 — sliding: d = speed·n (at least -0xE666); with bit 4 — clears
// bits 1 and 3, aligns the basis (Basis_OrthoFromX) and 0x1E4 = 3.0; otherwise the first time (bit 3) — flag 0x40 if
// 0x236 faces against 0x20A, angular speed 0x220 = ±max(|0x1E8|/4, 2.0) (sign by 0x21C) and |0x1E8| at least 5.0, then
// d /= 2; 0x1C2 is reflected off n (Vec3S_AddScaled) and normalized. Otherwise (no sliding) — bounce Vec_ReflectPlane:
// if successful, 0x242 = 0x8000, random 0x220/0x228, 0x1E8 is multiplied by a random 0.8..0.95 (at most 10.0) and
// clamped between ±1.5 and ±(0x1E0/3, at most 10.0); the sign of 0x1E8 is matched to 0x230 × 0x1C2; hit sound. Returns
// 1
// Чернетка Prop_BounceOffPlane (G): 2 розбіжності планування, решта збігається. (1) Після обмеження d (MaxInl) оригінал
// тримає d у a0 і пише його на стек уже після читання 0x250 (у слоті beqz), а GCC бере v1 і пише одразу. (2) Слот
// затримки bltz після Vec_ReflectPlane в оригіналі порожній (nop), а GCC кладе туди li 0x8000. Прототип у ovl_g.c уже
// оновлено: s32 Prop_BounceOffPlane(u8* r, u8* p, s16* n, s32 mode). Не допомогли (2026-10-30): if замість MaxInl (< чи <=,
// -0xE666 > d), MaxInl(Vec3_DotS(...), -0xE666) одним виразом — 6–10 структурних
//
// Відскок r від площини (точка p, нормаль n). Якщо p задано, перевіряє, чи хоч одна з 8 точок 0xC4 під площиною
// (Plane_FindDeepestOf8), — ні: повертає 0; mode ≠ 0 — виштовхує r на глибину d уздовж n (Obj_Translate). Для mode 1 за
// швидкості 0x1E4 ≤ 0x7FFF або біта 3 у 0x250 — ковзання: d = швидкість·n (не менше -0xE666); за біта 4 — скидає біти 1
// і 3, вирівнює базис (Basis_OrthoFromX) і 0x1E4 = 3.0; інакше вперше (біт 3) — прапорець 0x40, якщо 0x236 дивиться
// проти 0x20A, кутова швидкість 0x220 = ±max(|0x1E8|/4, 2.0) (знак за 0x21C) і |0x1E8| не менше 5.0, далі d /= 2; 0x1C2
// відбивається від n (Vec3S_AddScaled) і нормується. Інакше (без ковзання) — відскок Vec_ReflectPlane: якщо вдалий,
// 0x242 = 0x8000, випадкові 0x220/0x228, 0x1E8 множиться на випадкове 0.8..0.95 (не більше 10.0) і обмежується між ±1.5
// і ±(0x1E0/3, не більше 10.0); знак 0x1E8 узгоджується з 0x230 × 0x1C2; звук удару. Повертає 1
// v, but not less than lo
// v, але не менше за lo
static inline s32 MaxInl(s32 v, s32 lo) {
    if (v < lo) {
        v = lo;
    }
    return v;
}

// v, but not more than hi
// v, але не більше за hi
static inline s32 MinInl(s32 v, s32 hi) {
    if (v > hi) {
        v = hi;
    }
    return v;
}

s32 Prop_BounceOffPlane(u8* r, u8* p, s16* n, s32 mode) {
    s32 d;
    s32 hit;
    s32 slide;
    u32 fl;
    s32 t;
    s32 lim;
    s32 lo;
    s32 v[4];
    s32 a;
    s32 b;
    s32 k;

    if (p != NULL) {
        hit = (u32)Plane_FindDeepestOf8(r + 0xC4, (u8*)n, p, &d, NULL) < 8;
    } else {
        hit = 1;
    }
    if (!hit) {
        return 0;
    }
    if (mode != 0) {
        Vec3_ScaleS(d, n, v);
        Obj_Translate(r, (u8*)v, 1);
    }
    slide = 1;
    if (mode == 1) {
        if (*(s32*)(r + 0x1E4) <= 0x7FFF || (*(u32*)(r + 0x250) & 8)) {
            d = Vec3_DotS((s16*)(r + 0x1C2), n);
            d = MaxInl(d, -0xE666);
            fl = *(u32*)(r + 0x250);
            if (fl & 0x10) {
                *(u32*)(r + 0x250) = fl & ~0xA;
                Basis_OrthoFromX(r);
                *(s32*)(r + 0x1E4) = 0x30000;
            } else {
                if (!(fl & 8)) {
                    if (Vec3_DotS((s16*)(r + 0x236), (s16*)(r + 0x20A)) < 0) {
                        *(u32*)(r + 0x250) |= 0x40;
                    }
                    if (*(s32*)(r + 0x21C) == 0) {
                        *(s32*)(r + 0x220) = 0;
                    } else {
                        *(s32*)(r + 0x220) = ABS(*(s32*)(r + 0x1E8)) / 4;
                        *(s32*)(r + 0x220) = MaxInl(*(s32*)(r + 0x220), 0x20000);
                        if (*(s32*)(r + 0x21C) > 0) {
                            *(s32*)(r + 0x220) = -*(s32*)(r + 0x220);
                        }
                        t = *(s32*)(r + 0x1E8);
                        *(s32*)(r + 0x1E8) = t > 0 ? MaxInl(t, 0x50000) : MinInl(t, -0x50000);
                    }
                    *(u32*)(r + 0x250) |= 8;
                }
                d /= 2;
            }
            Vec3S_AddScaled((s16*)(r + 0x1C2), n, -d, (s32*)(r + 0x1C8));
            *(s16*)(r + 0x1C2) = *(s32*)(r + 0x1C8) >> 4;
            *(s16*)(r + 0x1C4) = *(s32*)(r + 0x1CC) >> 4;
            *(s16*)(r + 0x1C6) = *(s32*)(r + 0x1D0) >> 4;
            Vec3S_Normalize((s16*)(r + 0x1C2));
            Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
            slide = 0;
        } else {
            *(s32*)(r + 0x1E4) = 0;
        }
    }
    if (slide) {
        if (Vec_ReflectPlane(n, (s16*)(r + 0x1C2), r + 0x1E0, r + 0x1C8, 5, mode == 1 ? 0 : 0x60000, 0) >= 0) {
            *(u16*)(r + 0x242) = 0x8000;
            a = Rand_Next() % 45752 - 22876;
            b = Rand_Next() % 45752 - 22876;
            k = Rand_Next() % 9831 + 0xCCCC;
            *(s32*)(r + 0x220) = a * 2;
            *(s32*)(r + 0x228) = b * 2;
            *(s32*)(r + 0x1E8) = Fix_Mul64(*(s32*)(r + 0x1E8), k);
            t = *(s32*)(r + 0x1E8);
            if (t > 0xA0000) {
                t = 0xA0000;
            }
            *(s32*)(r + 0x1E8) = t;
            lim = *(s32*)(r + 0x1E0) > 0x9FFFF ? 0xA0000 : *(s32*)(r + 0x1E0) / 3;
            lo = 0x18000;
            t = *(s32*)(r + 0x1E8);
            if (t < 0) {
                lo = -0x18000;
                lim = -lim;
            }
            *(s32*)(r + 0x1E8) = t + (((t - lo) >> 31) & (lo - t)) + (((lim - t) >> 31) & (lim - t));
            t = *(s16*)(r + 0x230) * *(s16*)(r + 0x1C6) - *(s16*)(r + 0x234) * *(s16*)(r + 0x1C2);
            if ((t < 0 && *(s32*)(r + 0x1E8) > 0) || (t > 0 && *(s32*)(r + 0x1E8) < 0)) {
                *(s32*)(r + 0x1E8) = -*(s32*)(r + 0x1E8);
            }
        }
        Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), HitSfx_ByForce(*(s32*)(r + 0xB4)) + 0xE, 0);
    }
    return 1;
}
