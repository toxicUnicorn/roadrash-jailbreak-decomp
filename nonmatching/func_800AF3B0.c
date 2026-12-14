// Draft (solo, 2026-10-29): 248 structural of 1112. Collision of racer r with surface h (type h[0] >> 5: 8 — a point
// plane with normal n, 0..4 — an object from list gRacerList[type], its vertices and normals in h+0x18..0x112): choice
// of check (slow movement, pushing object 4, air), the intersection point via func_800B5EB4 or an inlined test for type
// 8 (side/depth via pointers, as in the original), the hit Racer_Launch, reflection of impulse imp, then
// Racer_CollideRacer/Racer_CollideObstacle with mode SEL01(...KIND...). The original spills most flags to the stack
// (0x88..0xC8), ours has a different allocation: spd in fp in the original (ours on the stack), isPt in s6 in ours.
// Чернетка (соло, 2026-10-29): 248 структурних з 1112. Зіткнення гонщика r із поверхнею h (тип h[0] >> 5: 8 — точкова
// площина з нормаллю n, 0..4 — об'єкт зі списку gRacerList[тип], його вершини й нормалі в h+0x18..0x112): вибір
// перевірки (повільний рух, штовхання об'єкта 4, повітря), точка перетину через func_800B5EB4 або вбудований тест для
// типу 8 (side/depth через вказівники, як в оригіналі), удар Racer_Launch, відбиття імпульсу imp, далі
// Racer_CollideRacer/Racer_CollideObstacle з режимом SEL01(...KIND...). Оригінал тримає більшість прапорців на стеку
// (0x88..0xC8), у нас — інший розподіл: spd у fp в оригіналі (у нас на стеку), isPt у нас у s6.
void Racer_ReorientAfterHit(u8* r, s16* b, s16* c, s16* d, s32 e);
s32 func_800B5EB4(s32* a, s32* b, s16* n, u8* pl, s32 base, s32* c0, u8* c1, u8* c2, u8* c3, s16* u, s16* v, s32 w, s32 h, u32* inside, s32* out);

#define DOT_S4(d, v) (Fix_MulInl((d)[0], (v)[0] << 4) + Fix_MulInl((d)[1], (v)[1] << 4) + Fix_MulInl((d)[2], (v)[2] << 4))
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a))))
#define BIG (isPt && (ptFl & 0x200) != 0)
#define KIND ((fl & 4) ? 5 - BIG - 2 + BIG : 5 - BIG)

void Racer_LandJump(u8* r, u8* a);
s32 func_800AF3B0(u8* r, u8* h, s16* n, s32 a3, s32 fl, s32* imp) {
    s16 nb[3];
    s32 lo[3];
    s32 hi[3];
    s32 d[3];
    u16 nn[3];
    s32 side;
    s32 depth;
    s32 dist;
    u8* obj3;
    u8* obj;
    s32 type;
    s32 wasA;
    s32 held;
    s32 wasB;
    s32 lock;
    s32 crash;
    s32 air;
    s32 isPt;
    s32 ptFl;
    s32 push;
    s32 isT12;
    s32 flip;
    s32 slow;
    s32* ps;
    s32 spd;
    s32 dv;
    u8* obj4;
    s32 tilt;
    s32 hit;
    s32 fast;
    s32 res;

    spd = *(s32*)(r + 0x240);
    dv = 0;
    if (*(u32*)(r + 0x238) & 0x600) {
        spd = *(s32*)(r + 0x1E0);
    }
    type = *(u16*)h >> 5;
    if (type == 8) {
        isPt = 1;
        obj3 = NULL;
        ptFl = *(s16*)(h + 2);
        obj4 = NULL;
        obj = NULL;
        tilt = (ptFl & 0xF) == 1;
        dist = *(s32*)(h + 4);
    } else {
        RacerList* l = &gRacerList[*(u16*)h >> 5];

        tilt = 0;
        ptFl = 0;
        isPt = 0;
        dist = *(s32*)(h + 0x8C);
        obj = (u8*)l->first + l->stride * (*(u16*)h & 0x1F);
        obj4 = NULL;
        if (type == 4) {
            obj4 = obj;
        }
        obj3 = NULL;
        if (type == 3) {
            obj3 = obj;
        }
    }
    isT12 = (u32)(type - 1) < 2;
    lock = 0;
    held = (*(u32*)(r + 0x234) >> 15) & 1;
    wasA = *(u8**)(r + 0x33C) == h;
    wasB = *(u8**)(r + 0x340) == h;
    if (held) {
        lock = wasB != 0;
    }
    slow = 0;
    crash = (*(u32*)(r + 0x238) & 0xE) != 0;
    if (spd < 0x1017E && !lock && (obj3 == NULL || *(s32*)(obj3 + 0x1E0) == 0)) {
        slow = 1;
    }
    push = 0;
    air = (*(u32*)(r + 0x238) >> 10) & 1;
    if (slow) {
        res = 0;
        if (!isT12 && obj4 == NULL && !(*(u32*)(r + 0x230) & 0x300)) {
            *(s32*)(r + 0x240) = 0;
        }
        flip = obj4 != NULL;
        goto end;
    }
    hit = lock;
    flip = 0;
    if (obj4 != NULL && (u32)(((*(u16*)(*(u8**)obj4 + 0xE) & 0xF80) >> 7) - 3) < 3 && !(*(u32*)(obj4 + 0x250) & 4) &&
        spd < 0xB2D0E) {
        if (*(u32*)(obj4 + 0x250) & 0x800) {
            hit = 1;
        } else {
            push = -1;
            if (!(*(u32*)(obj4 + 0x250) & 0x200)) {
                Racer_ReorientAfterHit(obj4, (s16*)(r + 0x1C2), (s16*)(r + 0x32E), (s16*)(r + 0x20A), spd);
                push = 1;
                Sfx_PlayWorld(*(s32*)(h + 0xC), *(s32*)(h + 0x14), func_80017B30(*(s32*)(h + 8)), 0);
            }
            *(u32*)(obj4 + 0x250) |= 0x400;
        }
    }
    res = push > 0;
    if (push != 0) {
        goto none;
    }
    if (obj4 != NULL) {
        s32 k = Vec3_DotS((s16*)(obj4 + 0x1B6), (s16*)(obj4 + 0x20A));

        if (hit || (!held && !(*(u32*)(r + 0x238) & 0x7FF) && !(*(u32*)(obj4 + 0x250) & 2) &&
                    ((*(s32*)(obj4 + 0xB4) == 0x1E && ABS(k) < 0x1999) ||
                     ((u32)(((*(u16*)(*(u8**)obj4 + 0xE) & 0xF80) >> 7) - 3) < 3 && (*(u32*)(obj4 + 0x250) & 4))))) {
            hit = 1;
        } else {
            hit = 0;
        }
    } else if (!hit && !held) {
        if (air) {
            if ((u32)(type - 5) < 2 && !wasA) {
                hit = dist < gEnvTuning.hitDistMax;
            }
        } else {
            hit = 0;
            if (!(*(u32*)(r + 0x238) & 0x7FF)) {
                if (type != 0) {
                    if (isPt) {
                        if (fl & 8) {
                            goto set;
                        }
                        if (!tilt) {
                            goto skip;
                        }
                    }
                    if (dist >= gEnvTuning.hitDistMin +
                                    Fix_Mul64(*(s32*)(r + 0x268) < 0 ? 0 : *(s32*)(r + 0x268),
                                              gEnvTuning.hitDistMax - gEnvTuning.hitDistMin)) {
                        goto skip;
                    }
                }
            set:
                hit = 1;
            }
        }
    }
skip:
    fast = 0;
    if (gEnvTuning.slideSpdMin < spd && !(*(u32*)(r + 0x238) & 0x7FF) && !(*(u32*)(r + 0x234) & 0x4000)) {
        fast = wasB == 0;
    }
    if (lock) {
        fast |= (*(u32*)(r + 0x234) >> 17) & 1;
    } else if (obj3 != NULL) {
        dv = spd - Fix_Mul64(*(s32*)(obj3 + 0x1E0), Vec3_DotS((s16*)(obj3 + 0x1C2), (s16*)(r + 0x1C2)));
        fast = gEnvTuning.slideSpdMin * 2 < dv;
    }
    if (hit) {
        hit = 0;
        if (tilt) {
            held = 1;
        } else {
            s32* pd;

            if (air) {
                Racer_LandJump(r, r + 0x240);
                fast = 0;
                *(u32*)(r + 0x234) &= ~0x20000;
            }
            Vec3_ScaleS(*(s32*)(r + 0x134), (s16*)(r + 0x210), hi);
            lo[0] = *(s32*)(r + 0x1F8) + hi[0];
            lo[1] = *(s32*)(r + 0x1FC) + hi[1];
            lo[2] = *(s32*)(r + 0x200) + hi[2];
            hi[0] = *(s32*)(r + 0x1F8) - hi[0];
            hi[1] = *(s32*)(r + 0x1FC) - hi[1];
            ps = &side;
            hi[2] = *(s32*)(r + 0x200) - hi[2];
            pd = &depth;
            if (*(u16*)h >> 5 == 8) {
                s32 a;
                s32 b;

                d[0] = lo[0] - *(s32*)(h + 8);
                d[1] = lo[1] - *(s32*)(h + 0xC);
                d[2] = lo[2] - *(s32*)(h + 0x10);
                a = DOT_S4(d, n);
                d[0] = hi[0] - *(s32*)(h + 8);
                d[1] = hi[1] - *(s32*)(h + 0xC);
                d[2] = hi[2] - *(s32*)(h + 0x10);
                b = DOT_S4(d, n);
                if (a <= 0 && b <= 0) {
                    hit = -1;
                    depth = 0x10000;
                    side = 0;
                } else if (a >= 0 && b >= 0) {
                    hit = -1;
                    *pd = 0;
                    *ps = 1;
                } else {
                    s32 k = Vec3_DotS((s16*)(r + 0x210), n);

                    if (a > 0) {
                        *pd = Fix_Mul64(k, b);
                        *ps = 0;
                    } else {
                        *pd = Fix_Mul64(k, a);
                        *ps = 1;
                    }
                    hit = 1;
                    *pd = ABS(*pd);
                }
            } else {
                u8* v0;
                u8* v1;
                u8* v2;
                u8* v3;
                u16* n0;
                u16* n1;
                s32 w;
                u32 t = *(u16*)h >> 5;
                u32 c = t - 1 < 2;

                n1 = (u16*)(h + 0x110);
                if (t == 4 || c) {
                    n1 = (u16*)(h + 0x10A);
                    n0 = (u16*)(h + 0x104);
                    w = SEL01(c, *(s32*)(h + 0x8C), *(s32*)(h + 0x88));
                    dist = SEL01(c, *(s32*)(h + 0x88) * 2, *(s32*)(h + 0x8C));
                    if (*(s16*)(h + 0x112) < 0) {
                        v0 = h + 0x60;
                        v1 = h + 0x6C;
                        v2 = h + 0x3C;
                        v3 = h + 0x30;
                        nn[0] = n1[0];
                        nn[1] = n1[1];
                        nn[2] = n1[2];
                        n1 = nn;
                        nn[0] = -nn[0];
                        nn[1] = -nn[1];
                        nn[2] = -nn[2];
                    } else {
                        v0 = h + 0x24;
                        v1 = h + 0x18;
                        v2 = h + 0x48;
                        v3 = h + 0x54;
                    }
                } else {
                    w = *(s32*)(h + 0x88) * 2;
                    if (t == 0) {
                        dist = *(s32*)(h + 0x84);
                        n0 = (u16*)(h + 0x10A);
                        if (*(s16*)(h + 0x106) > 0) {
                            v0 = h + 0x60;
                            v1 = h + 0x30;
                            v2 = h + 0x24;
                            v3 = h + 0x54;
                            nn[0] = n0[0];
                            nn[1] = n0[1];
                            nn[2] = n0[2];
                            n0 = nn;
                            nn[0] = -nn[0];
                            nn[1] = -nn[1];
                            nn[2] = -nn[2];
                        } else {
                            v0 = h + 0x3C;
                            v1 = h + 0x6C;
                            v2 = h + 0x48;
                            v3 = h + 0x18;
                        }
                    } else {
                        n0 = (u16*)(h + 0x104);
                        v0 = h + 0x30;
                        v1 = h + 0x3C;
                        v2 = h + 0x18;
                        v3 = h + 0x24;
                        dist = *(s32*)(h + 0x8C);
                    }
                }
                hit = func_800B5EB4(lo, hi, (s16*)(r + 0x210), r + 0x204, *(s32*)(r + 0x134) * 2, v0, v1, v2, v3, n0, n1,
                                    *(s32*)(h + 0x84) * 2, w, ps, pd);
            }
            if (hit < 0 && (fast || (fl & 1))) {
                if (fl & 1) {
                    side = 1;
                    depth = 0;
                } else {
                    side = 0;
                    depth = *(s32*)(h + 0x88);
                }
                hit = 1;
            }
        }
        if (hit > 0) {
            *(u8**)(r + 0x340) = h;
            if (type == 0) {
                *(u32*)(obj + 0x230) |= 0x2000000;
            }
            if (!held && obj3 != NULL) {
                if (dv < 0) {
                    dv = 0;
                }
                if (fast) {
                    dv -= gEnvTuning.slideSpdMin * 2;
                    dv = FIX_DIV_SIGNED(dv, gEnvTuning.slideSpdMin * 4);
                    spd = Fix_Mul64(Fix_Mul64((dv & ~(dv >> 31)) + (((0x10000 - dv) >> 31) & (0x10000 - dv)), -0x2666) + 0xE666, *(s32*)(r + 0x240));
                } else {
                    spd -= dv >> 1;
                }
                *(s32*)(r + 0x1E0) = spd;
                *(s32*)(r + 0x240) = spd;
            }
            Racer_Launch(r, dist, side, fast, depth);
            if (*(u32*)(r + 0x238) & 0x400) {
                *(s32*)(r + 0x33C) = *(s32*)(r + 0x340);
            }
            imp = NULL;
            res = 0;
            goto end;
        }
        if (hit != 0) {
            goto none;
        }
    }
    res = 0;
    if (type != 0 || !air || !wasA) {
        res = 1;
    }
    if (obj4 != NULL) {
        flip = 1;
    }
    goto end;
none:
    imp = NULL;
end:
    if (flip) {
        imp[0] = (s16)-imp[0];
        imp[1] = (s16)-imp[1];
        imp[2] = (s16)-imp[2];
        Obj_Translate(obj4, (u8*)imp, 1);
        res = 0;
        imp = NULL;
        if (*(s32*)(obj4 + 0x1E0) == 0 || Racer_ContactSide(r, obj4, nb)) {
            res = 1;
        }
        if (res) {
            res = 0;
            if (Racer_Bounce(obj4, r, nb)) {
                res = slow == 0;
            }
        }
    }
    if (air && ABS(n[1]) < 0x800 && (type == 0 || dist <= 0x7FFF)) {
        nb[0] = *(s16*)(r + 0x20A);
        nb[1] = *(s16*)(r + 0x20C);
        nb[2] = *(s16*)(r + 0x20E);
        n = nb;
        nb[0] = -nb[0];
        nb[1] = -nb[1];
        nb[2] = -nb[2];
    } else if (imp != NULL) {
        Obj_Translate(r, (u8*)imp, 1);
    }
    if (res && !crash) {
        if (obj3 != NULL) {
            hit = Racer_CollideRacer(r, obj3, n);
        } else {
            hit = Racer_CollideObstacle(r, h, n, SEL01(isT12 || obj4 != NULL, SEL01((fl & 2) && !(a3 & 5), KIND, a3 != 2), 2));
        }
    } else {
        hit = 0;
        if (!lock && (*(u32*)(r + 0x234) & 0x8000)) {
            hit = *(u8**)(r + 0x340) == h;
        }
    }
    if (isPt) {
        return hit;
    }
    if (isT12 || push < 0) {
        return 1;
    }
    if (!hit) {
        return 0;
    }
    if (obj3 != NULL || slow) {
        return 1;
    }
    if (!flip) {
        Sfx_PlayWorld(*(s32*)(h + 0xC), *(s32*)(h + 0x14), *(s16*)(h + 0x96), 0);
    }
    if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
        if (*(u32*)(*(u8**)(r + 0x354) + 0x25C) < 2) {
            if (D_8005B220 != 0) {
                return 1;
            }
            Racer_HitRumble(r, NULL, spd, (-(s32)obj4 & 0xD6945) + 0x165A1C, obj4 != NULL ? 2 : 1);
        }
    }
    return 1;
}
#undef DOT_S4
#undef BIG
#undef KIND
#undef SEL01
