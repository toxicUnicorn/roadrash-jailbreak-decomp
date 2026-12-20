// Draft (solo, 2026-10-29): 1246 structural of 1992 — most due to a different frame size (ours 288, the original 296)
// and stack slot shifts. Collision of r with track edges: segments trk+0x64 (4 bytes each: edge index, count), edges
// trk+0x60 of 0x28 bytes each (kind +2, parameter +4, ends +8/+0x14, normal +0x20, +0x26). For each edge — the
// traversal direction, flags f (0x10/8 — flat or side edge of the segment, 0x400/0x10000/0x20000 — joints for the
// vehicle), the approximate distance DIST2D, depth: iterating over the 8 corners r+0xC4 by table gEdgeOrder
// (Ray_PlaneDist), or Plane_FindDeepestOf8, then a push Obj_Translate / a handler by kind / a HitRec entry in
// gCollHits. Racer_HitObstacleSfx is called here with three arguments (the function does not read the third, pk; the
// call through a cast reproduces the a2 store).
// Чернетка (соло, 2026-10-29): 1246 структурних з 1992 — більшість через інший розмір кадру (у нас 288, в оригіналі
// 296) і зсуви стекових слотів. Зіткнення r з ребрами доріжки: сегменти trk+0x64 (по 4 байти: індекс ребра, кількість),
// ребра trk+0x60 по 0x28 байтів (вид +2, параметр +4, кінці +8/+0x14, нормаль +0x20, +0x26). Для кожного ребра — напрям
// обходу, прапорці f (0x10/8 — плаский чи бічний край сегмента, 0x400/0x10000/0x20000 — стики для машини), наближена
// відстань DIST2D, глибина: перебір 8 кутів r+0xC4 за таблицею gEdgeOrder (Ray_PlaneDist), або Plane_FindDeepestOf8,
// далі поштовх Obj_Translate / обробник за видом / запис HitRec у gCollHits. Racer_HitObstacleSfx тут викликано з
// трьома аргументами (третій, pk, функція не читає; виклик через приведення відтворює запис a2).
extern u32 gEdgeOrder[];
s32 Ray_PlaneDist(s32* p, s16* dir, s16* n, s32* q);

// Approximate length of (x, z): max − max/32 − max/128 + 3/8·min + 3/128·min
// Наближена довжина (x, z): max − max/32 − max/128 + 3/8·min + 3/128·min
#define DIST2D(dx, dz, out)                                                                                            \
    {                                                                                                                  \
        s32 hi_ = ABS(dx);                                                                                             \
        s32 lo_ = ABS(dz);                                                                                             \
        s32 t_;                                                                                                        \
        if (hi_ < lo_) {                                                                                               \
            t_ = hi_;                                                                                                  \
            hi_ = lo_;                                                                                                 \
            lo_ = t_;                                                                                                  \
        }                                                                                                              \
        lo_ += lo_ >> 1;                                                                                               \
        (out) = hi_ - (hi_ >> 5) - (hi_ >> 7) + (lo_ >> 2) + (lo_ >> 6);                                               \
    }
#define NEG3(v)                                                                                                        \
    {                                                                                                                  \
        (v)[0] = -(v)[0];                                                                                              \
        (v)[1] = -(v)[1];                                                                                              \
        (v)[2] = -(v)[2];                                                                                              \
    }


s32 func_800B3AD0(u8* r, s32 a) {
    s16 nrm[3];
    s32 pt[3];
    s32 q[3];
    s32 hp[3];
    s32 pa[4];
    s32 pc[3];
    s32 tx;
    s32 tz;
    s32 dd;
    s32 cnt8;
    s32 side;
    u8* trk;
    s32 i;
    s32 j;
    s32 idx;
    u32 seg;
    u32 prev;
    u32 nEdge;
    u32 cnt;
    u32 human;
    u32 isCar;
    s32 step;
    u32 corner;
    s32 dep;
    u32 lim2;
    u8* rider;
    u8* car;
    s32 best;
    u32 imp;
    u8* near;
    u32 res;
    u16 pk;
    s16* dir;
    s32* pp;
    u32* tab;
    u32 w;
    u8* cn;
    u8* cur;
    u8* nx;
    s32 stp;
    u8* e;
    u32 f;
    u32 g;
    u32 m2;
    u32 hit;

    side = 1;
    corner = 0;
    lim2 = 0x800;
    rider = NULL;
    car = NULL;
    best = 0x7FFF0000;
    imp = 0;
    near = NULL;
    res = 0;
    prev = *(s32*)(r + 0x184) >> 20;
    *(u32*)(r + 0x184) &= 0xFFFEF;
    f = 0;
    isCar = *(u16*)(r + 0xAC) >> 5 == 4 && (*(u16*)(r + 0xAC) & 0x1F) > 0x1D;
    if (isCar) {
        *(s32*)(r + 0x300) = 0;
        car = r;
    }
    trk = *(u8**)(r + 0x148);
    if (*(u8**)(r + 0x1F0) != NULL) {
        nEdge = (*(u8**)(r + 0x1F0))[3];
        if (nEdge == 0) {
            return 0;
        }
        if (!(*(u32*)(r + 0x184) & 1)) {
            if (*(s32*)(r + 0x174) == 0) {
                return 0;
            }
            if (*(s16*)(r + 0x188) == 4) {
                return 0;
            }
        }
        cnt = 1;
        seg = 0;
        idx = **(s16**)(r + 0x1F0);
        f = 0x100;
    } else {
        u8* p = *(u8**)(r + 0x1EC);
        s16* ps;

        if (p == NULL) {
            return 0;
        }
        if (*(s32*)(r + 0x174) == 0) {
            return 0;
        }
        if (*(s32*)(r + 0x158) < 0) {
            cnt = p[1];
            if (cnt == 0) {
                return 0;
            }
            seg = p[0];
            if (*(s32*)(r + 0x1A8) * *(s16*)(r + 0x198) - 0x8000 < -*(s32*)(r + 0x158)) {
                f = 0x40;
            }
        } else {
            cnt = p[3];
            if (cnt == 0) {
                return 0;
            }
            seg = p[2];
            if (*(s32*)(r + 0x1A8) * *(s16*)(r + 0x1A4) - 0x8000 < *(s32*)(r + 0x158)) {
                f = 0x80;
            }
        }
        ps = (s16*)(*(u8**)(trk + 0x64) + seg * 4);
        nEdge = ((u8*)ps)[3];
        idx = ps[0];
        if (a == 0 && !isCar && f == 0) {
            return 0;
        }
    }
    human = *(u16*)(r + 0xAC) >> 5 == 0;
    if (human) {
        human += *(s32*)(r + 0x440) == 0;
        rider = r;
        if (*(s32*)(r + 0x440) != 0) {
            Racer_HeadingFromMove(r);
        }
        if (ABS(*(s32*)(r + 0x2A4)) > 0x851) {
            side = 2;
        }
        if (*(s32*)(r + 0x358) != 0 && *(s32*)(r + 0x440) != 0 && !(*(u16*)(r + 0x140) & 8)) {
            func_800A8C78((s32)r, 0x140000, 0x1C0000);
            *(u16*)(*(u8**)(r + 0x358) + 0x140) = *(u16*)(r + 0x140);
        }
        if (*(s32*)(rider + 0x27C) < 0) {
            corner |= 2;
        }
    }
    i = 0;
    if (cnt == 0) {
        goto done;
    }
    dir = (s16*)(r + 0x1C2);
    pp = pt;
    do {
        u8* e0;
        s32 k1;
        s32 k2;

        if (i > 0) {
            s16* ps = (s16*)(*(u8**)(trk + 0x64) + seg * 4);

            nEdge = ((u8*)ps)[3];
            idx = ps[0];
            if (isCar && *(s32*)(car + 0x300) != 0) {
                return 1;
            }
        }
        step = 1;
        e0 = *(u8**)(trk + 0x60) + idx * 0x50;
        nx = e0 + nEdge * 0x28 - 0x28;
        cur = e0;
        k1 = Plane_SignedDist(e0 + 8, *(u8**)(r + 0x154) + 2, *(u8**)(r + 0x154) + 0x14);
        k2 = Plane_SignedDist(e0 + nEdge * 0x28 - 0x14, *(u8**)(r + 0x154) + 2, *(u8**)(r + 0x154) + 0x14);
        Vec3_AddScaledS((s32*)(e0 + nEdge * 0x28 - 0x14), (s16*)(*(u8**)(r + 0x154) + 2), k1 - k2, q);
        k1 = Plane_SignedDist(e0 + 8, (u8*)dir, r + 0xB8);
        k2 = Plane_SignedDist((u8*)q, (u8*)dir, r + 0xB8);
        if (k2 < k1) {
            step = -1;
            cur = nx;
        }
        f &= ~0x10C00;
        pk = 0;
        nx = NULL;
        j = 0;
        if ((s32)nEdge > 0) {
            stp = step * 0x28;
            cn = cur + 0x20;
            do {
                if ((*(u16*)(cur + 2) & 0xF) == 0 || (*(u16*)(cur + 2) & 0xF) > 8) {
                    *(u16*)(cur + 2) = 0x402;
                }
                e = NULL;
                if (isCar) {
                    if (!(*(u16*)(cur + 2) & 0x100)) {
                        goto next;
                    }
                    g = f;
                    if (*(s32*)(car + 0x300) != 0) {
                        if ((f & 0x10800) != 0x10000) {
                            return 1;
                        }
                        Camera_HeadingFromMove(car, 1);
                        g = f | 0x800;
                    }
                    f = g & ~0x20000;
                    if (!(g & 0x18)) {
                        if (!(g & 0x800)) {
                            f = g & ~0x30000;
                        }
                        if (g & 0x400) {
                            e = nx - stp;
                            f &= ~0x400;
                        } else if (j < (s32)(nEdge - 1)) {
                            u8* e2 = cur + stp;

                            if (*(u16*)(e2 + 2) & 0x100) {
                                s32 k5;
                                s32 k6;

                                pt[0] = (*(s32*)(e2 + 8) + *(s32*)(e2 + 0x14)) / 2;
                                pt[1] = (*(s32*)(e2 + 0xC) + *(s32*)(e2 + 0x18)) / 2;
                                pt[2] = (*(s32*)(e2 + 0x10) + *(s32*)(e2 + 0x1C)) / 2;
                                nx = e2;
                                dd = Plane_SignedDist((u8*)pt, cn, cur + 0x14);
                                k5 = Vec3_DotS((s16*)cn, dir);
                                k6 = Vec3_DotS((s16*)(nx + 0x20), dir);
                                if (dd < 0x8001) {
                                    m2 = 0;
                                    if (!(f & 0x10000)) {
                                        m2 = k5 < -0xB4FD;
                                    }
                                    m2 <<= 10;
                                } else {
                                    if (ABS(k6) <= ABS(k5)) {
                                        f |= 0x10000;
                                        goto prevc;
                                    }
                                    m2 = 0x10400;
                                }
                                f |= m2;
                            }
                        }
                    prevc:
                        if (!(f & 0x400)) {
                            m2 = f & 0x400;
                            if (j > 0 && (*(u16*)(cur - stp + 2) & 0x100)) {
                                s32 k5 = Vec3_DotS((s16*)cn, (s16*)(cur - stp + 0x20));
                                s32 k6 = Vec3_DotS((s16*)cn, (s16*)(r + 0x1C2));
                                u32 b = 0;

                                if (k5 < 0xB4FD) {
                                    b = k6 > 0xDDB2;
                                }
                                g = f;
                                if (b) {
                                    g = f & ~0x10000;
                                }
                                f = g | b << 17;
                                m2 = g & 0x400;
                            }
                            if (m2 == 0) {
                                goto use;
                            }
                        }
                        e = nx;
                    }
                }
            use:
                if (e == NULL) {
                    e = cur;
                }
                g = f & ~0x200;
                if (*(s16*)(e + 2) != pk) {
                    g |= 0x200;
                }
                nrm[0] = *(s16*)(e + 0x20);
                nrm[1] = *(s16*)(e + 0x22);
                nrm[2] = *(s16*)(e + 0x24);
                pt[0] = *(s32*)(e + 8);
                pt[1] = *(s32*)(e + 0xC);
                pt[2] = *(s32*)(e + 0x10);
                q[0] = *(s32*)(e + 0x14);
                q[1] = *(s32*)(e + 0x18);
                q[2] = *(s32*)(e + 0x1C);
                pk = *(u16*)(e + 2);
                w = *(u32*)(e + 4);
                if (ABS(nrm[1]) > 0x40) {
                    nrm[1] = 0;
                    Vec3S_Normalize(nrm);
                }
                f = g & ~0x1F;
                if ((g & 0x200) && (pk & 0xF) == 5) {
                    m2 = g & 0x1C0;
                    if (a != 0 || isCar) {
                        s32* src;
                        s32* dst;
                        s16* sv;
                        s32 k;

                        if ((prev & 0xF) == 5) {
                        fix:
                            m2 = g & 0x1C0;
                            if (!isCar && *(s16*)(r + 0x1C4) >= 0) {
                                goto chk;
                            }
                        flat:
                            f |= 0x10;
                            nrm[0] = 0;
                            nrm[1] = 0x1000;
                            nrm[2] = 0;
                            nEdge++;
                            Vec3_AddScaledS((s32*)(*(u8**)(r + 0x154) + 0x14), (s16*)(*(u8**)(r + 0x154) + 8), w, pp);
                            Vec3_AddScaledS(pp, (s16*)(*(u8**)(r + 0x154) + 2), *(s32*)(*(u8**)(r + 0x174) + 0x90), q);
                            k = *(s32*)(*(u8**)(r + 0x174) + 0x10);
                            sv = (s16*)(*(u8**)(r + 0x154) + 2);
                            src = pp;
                            dst = pp;
                        } else {
                            if (isCar) {
                                goto flat;
                            }
                            if (*(s32*)(*(u8**)(r + 0x154) + 0x18) - w + 0x10000 <= *(s32*)(r + 0xBC)) {
                                goto fix;
                            }
                            nrm[0] = *(s16*)(*(u8**)(r + 0x154) + 0xE);
                            nrm[1] = *(s16*)(*(u8**)(r + 0x154) + 0x10);
                            nrm[2] = *(s16*)(*(u8**)(r + 0x154) + 0x12);
                            f |= 8;
                            nEdge++;
                            if (*(s32*)(r + 0x16C) > 0) {
                                nrm[0] = -nrm[0];
                                nrm[1] = -nrm[1];
                                nrm[2] = -nrm[2];
                            }
                            if (step < 0) {
                                pt[0] = *(s32*)(e + 0x14);
                                pt[1] = *(s32*)(e + 0x18);
                                pt[2] = *(s32*)(e + 0x1C);
                            }
                            src = pt;
                            if (*(s32*)(r + 0x158) < 0) {
                                sv = (s16*)(*(u8**)(r + 0x154) + 2);
                                k = -*(s32*)(*(u8**)(r + 0x174) + 0x10);
                                dst = q;
                            } else {
                                sv = (s16*)(*(u8**)(r + 0x154) + 2);
                                k = -*(s32*)(*(u8**)(r + 0x174) + 0x90);
                                dst = q;
                            }
                        }
                        Vec3_AddScaledS(src, sv, k, dst);
                        m2 = f & 0x1D8;
                    }
                } else {
                    m2 = f & 0x1D8;
                }
            chk:
                if (m2 == 0) {
                    break;
                }
                {
                    s32 d1;
                    s32 d2;

                    DIST2D(*(s32*)(r + 0xB8) - pt[0], *(s32*)(r + 0xC0) - pt[2], d1);
                    DIST2D(*(s32*)(r + 0xB8) - q[0], *(s32*)(r + 0xC0) - q[2], d2);
                    if (d1 > 0xBF0000 || d2 > 0xBF0000) {
                        goto next;
                    }
                }
                g = f;
                if (pk & 0x400) {
                    s32 k;

                    if (*(u16*)(r + 0xAC) >> 5 == 1 && !(pk & 0xA00) && *(s32*)(r + 0x25C) == 4) {
                        goto next;
                    }
                    k = Plane_SignedDist(r + 0x1D4, (u8*)nrm, (u8*)pt);
                    f |= (u32)k >> 31;
                    g = f;
                    if ((pk & 0xF) == 1 && k < 0) {
                        goto next;
                    }
                }
                dep = Fix_Mul64(gCollDt, *(s32*)(r + 0x1E0));
                corner &= ~0xD;
                f = g;
                if (isCar) {
                    goto pick;
                }
                m2 = 0;
                if (!(g & 0x18) && !(pk & 0x800)) {
                    if ((*(u16*)(r + 0xAC) >> 5 < 2 && (*(u16*)(r + 0xAC) & 0x1F) < gGameState->numPlayers) ||
                        func_800A8C78((s32)r, 0x140000, 0x1C0000) != 0) {
                        s32 k = Vec3_DotS((s16*)(r + 0x1C2), nrm);
                        s32 ak = ABS(k);

                        if ((prev & 0xF) == 0 || (dep > 0x83 && ak > 0x1645)) {
                            f = g | 4;
                            if (dep < 0x20000) {
                                dep = 0x20000;
                            }
                            m2 = 4;
                            if (human) {
                                corner |= (((*(s16*)(r + 0x1C6) * nrm[0] < *(s16*)(r + 0x1C2) * nrm[2]) ^ 1 ^ (g & 1)) << 2) |
                                          ((ak > 0x926D) ^ 1);
                                goto pick;
                            }
                        }
                    } else if ((prev & 0xF) == 0 || ABS(dep) > 0x82) {
                        s32 k = Vec3_DotS(dir, nrm);

                        m2 = 0;
                        if (ABS(k) > 0x2CCC) {
                            f = g | 2;
                            m2 = 0;
                            if (!(g & 0x20)) {
                                Vec3_AddScaledS((s32*)(r + 0xB8), dir, -dep, pa);
                                Vec3_AddScaledS((s32*)(r + 0xB8), dir, Fix_Mul64(0xB4FD, *(s32*)(r + 0x130) + *(s32*)(r + 0x134)),
                                                pc);
                                if (side == 1 && Vec3_DotS(dir, (s16*)(r + 0x1BC)) < 0) {
                                    side = 0;
                                }
                                f = g | 0x22;
                                goto pick;
                            }
                        }
                    }
                }
                goto test;
            pick:
                m2 = f & 4;
            test:
                if (m2 != 0) {
                    hit = 0;
                    tab = &gEdgeOrder[corner];
                    do {
                        u32 c = 7 - hit;
                        u8* cp;
                        s32 k;

                        if (human) {
                            c = c + ((*tab >> ((hit & 7) << 2)) - 7) + hit;
                        }
                        c &= 7;
                        cp = r + c * 12 + 0xC4;
                        Vec3_AddScaledS((s32*)cp, dir, -dep, pa);
                        k = Ray_PlaneDist(pa, dir, nrm, pp);
                        if (k > -0x1001 && k <= dep + 0x1000) {
                            Vec3_AddScaledS(pa, dir, k, hp);
                            k = Plane_SignedDist(cp, (u8*)nrm, (u8*)pp);
                            dd = 0x1000;
                            if (-k > 0x1000) {
                                dd = -k;
                            }
                            hit = c;
                            m2 = imp;
                            if (human) {
                                k = Vec3_DotS(nrm, dir);
                                if (-k > 0x83 && dep > 0x83) {
                                    imp = SDivInl(Fix_Mul64(gCollDt, dd), Fix_Mul64(-k, dep));
                                }
                                m2 = gCollDt;
                                if ((s32)imp < gCollDt) {
                                    m2 = imp;
                                }
                            }
                            break;
                        }
                        hit++;
                        m2 = imp;
                    } while (hit < 8);
                } else if (!(f & 2)) {
                    s32 lim;
                    s32 ok;

                    if (f & 1) {
                        NEG3(nrm);
                    }
                    lim = 0x80000;
                    if (!isCar) {
                        lim = (*(s32*)(r + 0x134) + *(s32*)(r + 0x130) + *(s32*)(r + 0x138) / 2) * 3 / 4;
                    }
                    hit = Plane_FindDeepestOf8(r + 0xC4, (u8*)nrm, (u8*)pt, &dd, &cnt8);
                    ok = hit < 8;
                    if (cnt8 == 8) {
                        if (!(pk & 0x800)) {
                        deep:
                            if (dd <= lim) {
                                if ((pk & 0xF) != 2) {
                                    goto chk8;
                                }
                                ok = hit < 8;
                                if ((s32)cnt < 2) {
                                    goto use8;
                                }
                            }
                            hit = 8;
                        } else {
                            u16 ac = *(u16*)(r + 0xAC);

                            if (ac < gGameState->numPlayers && (*(u32*)(*(u8**)(r + 0x354) + 0x228) & 0x80000)) {
                                goto deep;
                            }
                            if (ac >> 5 == 1 && (ac & 0x1F) < gGameState->numPlayers) {
                                ok = hit < 8;
                                if (!(*(u32*)(r + 0x228) & 0x80000)) {
                                    goto use8;
                                }
                                goto deep;
                            }
                        }
                    chk8:
                        ok = hit < 8;
                    }
                use8:
                    m2 = imp;
                    if (ok) {
                        Vec3_AddScaledS((s32*)(r + hit * 12 + 0xC4), nrm, dd, hp);
                        m2 = imp;
                    }
                } else {
                    s32 k1 = Plane_SignedDist((u8*)pa, (u8*)nrm, (u8*)pp);
                    s32 k2 = Plane_SignedDist((u8*)pc, (u8*)nrm, (u8*)pp);

                    hit = 8;
                    m2 = imp;
                    if ((k1 ^ k2) < 0) {
                        u32 ci;

                        dd = (-(f & 1) & 0x80020000) + 0x3FFF0000;
                        for (ci = 0; ci < 8; ci++) {
                            if (side == 2 || ((ci >> 1) & 1) == side) {
                                s32 k = Ray_PlaneDist((s32*)(r + ci * 12 + 0xC4), (s16*)(r + 0x1C2), nrm, pt);

                                if ((f & 1) ? dd < k : k < dd) {
                                    hit = ci;
                                    dd = k;
                                }
                            }
                        }
                        m2 = imp;
                        if (hit < 8) {
                            Vec3_AddScaledS((s32*)(r + hit * 12 + 0xC4), (s16*)(r + 0x1C2), dd, hp);
                            m2 = imp;
                        }
                    }
                }
                imp = m2;
                *(u32*)(r + 0x184) = (pk << 20) | (*(u32*)(r + 0x184) & 0xFFFEF);
                if (f & 1) {
                    s32 dx = pt[0] - *(s32*)(r + 0xB8);
                    s32 dz = pt[2] - *(s32*)(r + 0xC0);
                    s32 d2 = Fix_Mul64(dx, dx) + Fix_Mul64(dz, dz);

                    if (d2 < best) {
                        best = d2;
                        near = e;
                    }
                }
                if (hit != 8) {
                    s32 lim1;
                    s32 s1;
                    s32 s2;

                    if (!(f & 0x10)) {
                        tx = nrm[2] << 4;
                        tz = nrm[0] * -16;
                        if (ABS(nrm[1]) > 0x40) {
                            s32 l = Fix_Mul64(tx, tx) + Fix_Mul64(tz, tz);
                            u32 inv = RECIP_SIGNED(SquareRoot12(l) << 2);

                            tx = Fix_Mul64(tx, inv);
                            tz = Fix_Mul64(tz, inv);
                        }
                    } else {
                        tx = *(s16*)(e + 0x20) << 4;
                        tz = *(s16*)(e + 0x24) << 4;
                    }
                    lim1 = 0x800;
                    s1 = Fix_Mul64(tx, hp[0] - pt[0]) + Fix_Mul64(tz, hp[2] - pt[2]);
                    s2 = Fix_Mul64(tx, q[0] - hp[0]) + Fix_Mul64(tz, q[2] - hp[2]);
                    if (pk & 0x400) {
                        lim1 = (*(s16*)(r + 0x1E2) / 16) * *(s32*)(r + 0x130) + 0x800;
                    } else if (isCar && (f & 0x10000)) {
                        u8* nn = cn;
                        u8* ee = cur;
                        s32 k;

                        if (!(f & 0x400)) {
                            nn = nx + 0x20;
                            ee = nx;
                        }
                        k = Plane_SignedDist((u8*)q, nn, ee + 8);
                        if (ABS(k) < 0x8001) {
                            lim2 = *(s32*)(r + 0x134) * 3 / 2 + 0x800 + *(s32*)(r + 0x130) * 2;
                        } else {
                            lim2 = 0x800;
                            lim1 = *(s32*)(r + 0x134) * 3 / 2 + *(s32*)(r + 0x130) * 2 + 0x800;
                        }
                    }
                    if (!(f & 0x10000)) {
                        lim2 = lim1;
                    }
                    if (ABS(s1) <= lim1 || ABS(s2) <= (s32)lim2 || (s1 ^ s2) >= 0) {
                        u32 m8;

                        if ((pk & 0xF) == 1 || (a != 0 && (pk & 0x400))) {
                            u32 ci;

                            if (*(u16*)(r + 0xAC) >> 5 < 3) {
                                pt[1] = *(s32*)(r + 0x1FC);
                            }
                            if ((pk & 0xF) == 1 && *(u16*)(e + 0x26) != 0) {
                                s32 a1 = ABS(s1);
                                s32 a2 = ABS(s2);

                                w = FIX_DIV_SIGNED(a1, a1 + a2);
                                if (*(u16*)(e + 0x26) == 1) {
                                    w = 0x10000 - w;
                                }
                            }
                            for (ci = 0; ci < 8; ci++) {
                                if ((s32)(pt[1] - w) < *(s32*)(r + ci * 12 + 0xC8)) {
                                    break;
                                }
                            }
                            m8 = f & 2;
                            if (ci > 7) {
                                s32 ok = 1;

                                if (*(u16*)(r + 0xAC) >> 5 < 2 && (*(u16*)(r + 0xAC) & 0x1F) < gGameState->numPlayers &&
                                    (pk & 0x200)) {
                                    if (Plane_FindDeepestOf8(r + 0xC4, (u8*)nrm, (u8*)pt, NULL, &cnt8) != 8) {
                                        s32 k = Vec3_DotS((s16*)(r + 0x1C2), nrm);

                                        if (ABS(k) < 0x578D) {
                                            ok = 0;
                                            if (k > 0) {
                                                NEG3(nrm);
                                            }
                                            f &= ~1;
                                        } else if (cnt8 == 8) {
                                            u8* pl;
                                            u8* ob;

                                            if (!human) {
                                                pl = (u8*)&gPlayers[*(u16*)(*(u8**)(r + 0x254) + 0xAC)];
                                                ob = r;
                                            } else {
                                                pl = (u8*)&gPlayers[*(u16*)(r + 0xAC)];
                                                ob = *(u8**)(r + 0x354);
                                            }
                                            *(s32*)(pl + 0x314) = 0xFFFF0000;
                                            *(u32*)(pl + 0x224) |= 0x40000;
                                            *(u32*)(ob + 0x228) |= 0x80000;
                                        }
                                    }
                                }
                                m8 = f & 2;
                                if (ok) {
                                    goto next;
                                }
                            }
                        } else {
                            m8 = f & 2;
                        }
                        if (m8 == 0) {
                            if ((f & 5) == 5) {
                                NEG3(nrm);
                            }
                            if (*(u16*)(r + 0xAC) >> 5 != 1 && !(f & 4)) {
                                dd += 0x2000;
                            }
                            if ((pk & 0x400) && !(f & 1)) {
                                dd += (*(s16*)(r + 0x1E2) / 16) * 0x2000;
                            }
                            Vec3_ScaleS(dd, nrm, pc);
                        } else {
                            Vec3S_Combine(r + 0x1C2, (u8*)nrm, (u8*)pc, dd - dep - 0x1000, (-(f & 1) & 0xFFFFC000) + 0x2000);
                            if (f & 1) {
                                NEG3(nrm);
                            }
                        }
                        if (!human) {
                            if (!isCar) {
                                u32 ac;
                                u32 t;

                                Obj_Translate(r, (u8*)pc, 1);
                                ac = *(u16*)(r + 0xAC);
                                t = *(u16*)(r + 0xAC) >> 5;
                                if (t == 2) {
                                    u8* o = (u8*)gPoolObj23C.items + (ac & 0x1F) * 0x23C;

                                    Racer_HitObstacle(o, nrm, 0, nrm, o + 0xAC, 0);
                                } else if (t < 3) {
                                    if (t == 1) {
                                        ((void (*)(u8*, s16*, s32))Racer_HitObstacleSfx)((u8*)&gPassengers[ac & 0x1F], nrm, pk);
                                    }
                                } else if (t == 4) {
                                    Prop_BounceOffPlane((u8*)gPoolObj254.items + (ac & 0x1F) * 0x254, NULL, nrm, -1);
                                }
                            } else {
                                if (f & 0x20000) {
                                    s32 c;
                                    s32 k;

                                    corner = *(s16*)(cur + 0x20 - stp) * ((tx << 12) >> 16) / 4 +
                                             *(s16*)(cur + 0x24 - stp) * ((tz << 12) >> 16) / 4;
                                    lim2 = Fix_Mul64(q[0] - pt[0], tx) + Fix_Mul64(q[2] - pt[2], tz);
                                    if ((s32)(corner ^ lim2) >= 0) {
                                        s1 = s2;
                                    }
                                    k = ABS(s1) + 0x4000;
                                    if ((s32)corner < 0) {
                                        k = -k;
                                    }
                                    c = Fix_Mul64(tx, k);
                                    pc[0] += c;
                                    pc[2] += Fix_Mul64(tz, k);
                                }
                                Obj_Translate(r, (u8*)pc, 0);
                                if (*(s32*)(car + 0x300) == 0) {
                                    *(u8**)(car + 0x300) = e;
                                }
                            }
                        } else {
                            if (*(s32*)(rider + 0x440) == 0) {
                                rider = *(u8**)(rider + 0x358);
                            }
                            if (imp < *(u32*)(rider + 0x228)) {
                                *(u32*)(rider + 0x228) = *(u32*)(rider + 0x228);
                            } else {
                                *(u32*)(rider + 0x228) = imp;
                            }
                            if (!(*(u16*)(r + 0x140) & 4) || gNumCollHits > 7) {
                                func_800B12A0(rider, nrm, pk, w, e, pc);
                            } else {
                                HitRec* h = &gCollHits[gNumCollHits];

                                h->a = *(u16*)(rider + 0xAC);
                                h->unkC = (s32)e;
                                h->b = *(u16*)e;
                                h->dir[0] = nrm[0];
                                h->dir[1] = nrm[1];
                                h->flags = pk;
                                h->dir[2] = nrm[2];
                                h->v[0] = pc[0];
                                h->v[1] = pc[1];
                                h->unk1C = w;
                                h->t = dd;
                                h->v[2] = pc[2];
                                if ((s32)human > 1) {
                                    gNumCollHits += Coll_AddPair(h);
                                } else {
                                    gNumCollHits++;
                                }
                            }
                        }
                        res = hit | 0x100;
                        if (!isCar) {
                            *(u32*)(r + 0x184) |= (f & 1) << 4;
                            return res;
                        }
                    }
                }
            next:
                j++;
                if (!(f & 0x18)) {
                    cn += stp;
                    cur += stp;
                }
            } while (j < (s32)nEdge);
        }
        seg++;
        i++;
    } while (i < (s32)cnt);
done:
    if (res != 0) {
        return res;
    }
    if (near != NULL) {
        s32 k1;
        s32 k2;

        *(u32*)(r + 0x184) |= 0x10;
        k1 = Plane_SignedDist(near + 8, *(u8**)(r + 0x154) + 2, *(u8**)(r + 0x154) + 0x14);
        k2 = Plane_SignedDist(near + 0x14, *(u8**)(r + 0x154) + 2, *(u8**)(r + 0x154) + 0x14);
        dd = ABS(k1);
        if (dd <= ABS(k2)) {
            dd = ABS(k2);
        }
        *(u32*)(r + 0x184) = (((dd << 3) >> 16) << 8) | (*(u32*)(r + 0x184) & 0xFFF000FF);
        return res;
    }
    return 0;
}
#undef DIST2D
#undef NEG3
