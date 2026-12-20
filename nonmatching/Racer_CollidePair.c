// Racer_CollidePair (G): 1313 structural differences (2026-10-29) — a rough sketch of the logic from Ghidra. Most
// differences are a frame shift: in the original the frame is 0x118 (ours 0xF8), arrays rr[2] 0x30, dv 0x38, rel 0x48,
// dp 0x58, ang 0x68, lim 0x70, vn 0x78, sp2 0x80, e 0x88, n[2][3] 0x90, dir 0xA0, spd 0xA8, ord 0xB0, res 0xB8; kind
// flags 0xC0..0xD4, sw 0xD8, go 0xDC, hit 0xE0, s64 0xE8, the other racer 0x11C. The original reads the racers from
// array rr, not from the parameters.
// Racer_CollidePair (G): 1313 структурних розбіжностей (2026-10-29) — грубий нарис логіки з Ghidra. Більшість
// розбіжностей — зсув кадру: в оригіналі кадр 0x118 (у нас 0xF8), масиви rr[2] 0x30, dv 0x38, rel 0x48, dp 0x58, ang
// 0x68, lim 0x70, vn 0x78, sp2 0x80, e 0x88, n[2][3] 0x90, dir 0xA0, spd 0xA8, ord 0xB0, res 0xB8; прапорці видів
// 0xC0..0xD4, sw 0xD8, go 0xDC, hit 0xE0, s64 0xE8, інший гонщик 0x11C. Оригінал читає гонщиків із масиву rr, а не з
// параметрів.
s32 Racer_BounceObstacle(u8* r, s16* v, s32* spd, u8* o, s16* n, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f);
s32 Vec_ReflectPlane(s16* n, s16* v, s32* spd, s32* out, s32 k, s32 min, s32 flat);
s32 Racer_CollideObstacle(u8* r, u8* o, s16* n, s32 mode);
void Racer_RandomizeLean(u8* r);

// Dot product of a 16.16 vector and a 4.12 direction (s16)
// Скалярний добуток вектора 16.16 і напрямку 4.12 (s16)
#define DOT_S(d, v) (Fix_MulInl((d)[0], (v)[0] << 4) + Fix_MulInl((d)[1], (v)[1] << 4) + Fix_MulInl((d)[2], (v)[2] << 4))

// Flips normal n (s16[3]) to the opposite direction
// Розвертає нормаль n (s16[3]) у протилежний бік
#define NEG3(n)          \
    {                    \
        (n)[0] = -(n)[0]; \
        (n)[1] = -(n)[1]; \
        (n)[2] = -(n)[2]; \
    }

void Coll_PushSpeeds(s32 a, s32 b, s32 c, s32 d, s32* o1, s32* o2);
// Collision of racers a and b with normal n and hit kinds ka/kb (low byte — side; 0x200 — kind with a number):
// remembers direction and speed before the hit (0x360/0x35C, bit 0x2000000). If either of them is knocked back (0x200)
// — bounce Vec_ReflectPlane off the wall normal and Racer_RandomizeLean; a lying one (0x400) — push via Racer_CollideObstacle
// or "run-over" (0xA00). Otherwise computes impact angles 0x1921F − atan(n), classifies hits (side, rear, head-on) into
// res[i] and for each — Racer_BounceObstacle (bounce, res < 0x10) or Obj_Push (push), with new speeds Coll_PushSpeeds
// Зіткнення гонщиків a і b з нормаллю n і видами удару ka/kb (молодший байт — бік; 0x200 — вид із номером):
// запам'ятовує напрям і швидкість до удару (0x360/0x35C, біт 0x2000000). Якщо хтось із них відкинутий (0x200) — відскок
// Vec_ReflectPlane від нормалі стіни й Racer_RandomizeLean; лежачого (0x400) — проштовхування Racer_CollideObstacle або
// «переїзд» (0xA00). Інакше рахує кути удару 0x1921F − atan(n), класифікує удари (бічний, ззаду, лоб у лоб) у res[i] і
// для кожного — Racer_BounceObstacle (відскок, res < 0x10) або Obj_Push (поштовх), з новими швидкостями Coll_PushSpeeds
s32 Racer_CollidePair(u8* a, u8* b, s32 ka, s32 kb, s16* n_) {
    u8* rr[2];
    s32 dv[3];
    s32 rel[3];
    s32 dp[3];
    s32 ang[2];
    s32 lim[2];
    s32 vn[2];
    s32 sp2[2];
    s32 e[2];
    s16 n[2][3];
    s16* dir[2];
    s32* spd[2];
    s32 ord[2];
    s32 res[2];
    s32 a1;
    s32 a2;
    s32 a3;
    s32 b1;
    s32 b2;
    s32 b3;
    s32 sw;
    s32 go;
    s32 hit;
    s32 both;
    s32 big;
    s32 i;
    s32 j;
    s32 k;
    s32 t;
    s32 d;
    s32 m;
    s32 cnt;
    s32 more;
    u32 f;
    u32 x;
    u8* o;
    u8* p;
    s16* ts;
    s32* tp;

    sw = 0;
    rr[0] = a;
    rr[1] = b;
    for (i = 0; i < 2; i++) {
        *(u32*)(rr[i] + 0x234) &= ~0x4000;
        if (!(*(u32*)(rr[i] + 0x238) & 0x2000000)) {
            *(s16*)(rr[i] + 0x360) = *(s16*)(rr[i] + 0x1C2);
            *(s16*)(rr[i] + 0x362) = *(s16*)(rr[i] + 0x1C4);
            *(s16*)(rr[i] + 0x364) = *(s16*)(rr[i] + 0x1C6);
            *(s32*)(rr[i] + 0x35C) = *(s32*)(rr[i] + 0x1E0);
            *(u32*)(rr[i] + 0x238) |= 0x2000000;
        }
        dir[i] = (s16*)(rr[i] + 0x360);
        spd[i] = (s32*)(rr[i] + 0x35C);
    }
    go = 1;
    both = 0;
    if (*(u16*)(a + 0xAC) < gGameState->numPlayers) {
        both = *(u16*)(b + 0xAC) < gGameState->numPlayers;
    }
    x = *(u32*)(a + 0x238) & 0x200;
    hit = -1;
    if (x == 0) {
        if (*(u32*)(b + 0x238) & 0x200) {
            goto knock;
        }
        if ((*(u32*)(a + 0x238) & 0x400) || (*(u32*)(b + 0x238) & 0x400)) {
            dp[0] = *(s32*)(b + 0xB8) - *(s32*)(a + 0xB8);
            dp[1] = *(s32*)(b + 0xBC) - *(s32*)(a + 0xBC);
            dp[2] = *(s32*)(b + 0xC0) - *(s32*)(a + 0xC0);
            d = DOT_S(dp, (s16*)(a + 0x1B6));
            if (*(s32*)(a + 0x138) / 2 < ABS(d)) {
                k = d > 0;
                o = rr[k];
                f = *(u32*)(o + 0x238);
                if (!(f & 0x400)) {
                    if (!(f & 0x7FF) && (both || gGameState->numPlayers <= *(u16*)(o + 0xAC)) &&
                        !(*(u32*)(o + 0x230) & 0x20000000)) {
                        hit = k;
                        *(u32*)(o + 0x238) = f | 0x200840;
                        *(u8**)(rr[d <= 0] + 0x33C) = rr[k] + 0xAC;
                    }
                    go = 0;
                } else {
                    Vec_ReflectPlane((s16*)(rr[d <= 0] + 0x20A), dir[k], spd[k], (s32*)(rr[k] + 0x1C8), 0,
                                  Fix_Mul64(0xCCCC, *spd[k]), 0);
                    go = 0;
                }
            }
        }
    } else {
    knock:
        go = 0;
        if (x == 0) {
            i = 1;
            j = 0;
            NEG3(n_);
        } else {
            if (*(u32*)(b + 0x238) & 0x200) {
                if (Vec_ReflectPlane(n_, dir[0], spd[0], (s32*)(rr[0] + 0x1C8), 5, Fix_Mul64(0xCCCC, *spd[0]), 0) >= 0) {
                    Racer_RandomizeLean(rr[0]);
                }
                NEG3(n_);
                if (Vec_ReflectPlane(n_, dir[1], spd[1], (s32*)(rr[1] + 0x1C8), 5, Fix_Mul64(0xCCCC, *spd[1]), 0) >= 0) {
                    Racer_RandomizeLean(rr[1]);
                }
                goto out;
            }
            i = 0;
            j = 1;
        }
        if (Vec_ReflectPlane(n_, dir[i], spd[i], (s32*)(rr[i] + 0x1C8), 5, Fix_Mul64(0xCCCC, *spd[i]), 0) >= 0) {
            Racer_RandomizeLean(rr[i]);
        }
        o = rr[j];
        f = *(u32*)(o + 0x238);
        if (!(f & 0x400)) {
            if (!(f & 0x7FF) && (both || gGameState->numPlayers <= *(u16*)(o + 0xAC)) &&
                !(*(u32*)(o + 0x230) & 0x20000000)) {
                *(u32*)(o + 0x238) = f | 0x200840;
                hit = j;
            }
        } else {
            p = rr[i];
            dp[0] = *(s32*)(p + 0xB8) - *(s32*)(o + 0xB8);
            dp[1] = *(s32*)(p + 0xBC) - *(s32*)(o + 0xBC);
            dp[2] = *(s32*)(p + 0xC0) - *(s32*)(o + 0xC0);
            if (DOT_S(dp, (s16*)(p + 0x1C2)) < 0 && !(*(u32*)(p + 0x230) & 0x20000000)) {
                *(u32*)(o + 0x238) &= ~0x400;
                *(u32*)(o + 0x238) |= 0xA00;
                *(s16*)(o + 0x1C2) = *(s16*)(p + 0x1C2);
                *(s16*)(o + 0x1C4) = *(s16*)(p + 0x1C4);
                *(s16*)(o + 0x1C6) = *(s16*)(p + 0x1C6);
                sp2[0] = Fix_Mul64(0xCCCC, *(s32*)(p + 0x1E0));
                *(s32*)(o + 0x1E0) = sp2[0] > 0x190000 ? sp2[0] : 0x190000;
                *(s16*)(o + 0x31C) = *(s16*)(o + 0x1C6);
                *(s16*)(o + 0x31E) = 0;
                *(s16*)(o + 0x320) = -*(s16*)(o + 0x1C2);
                *(s32*)(o + 0x1E8) = 0x50000;
                *(s32*)(o + 0x2D8) = 0;
            } else {
                NEG3(n_);
                Racer_CollideObstacle(rr[j], rr[i] + 0xAC, n_, 5);
            }
        }
    }
out:
    if (go == 0) {
        res[0] = 1;
        if (hit >= 0) {
            Sfx_PlayVoice(*(u16*)(rr[hit] + 0xAC), 1);
        }
        return res[0];
    }
    e[1] = 0x477;
    e[0] = 0x477;
    Vec3_ScaleS(*spd[0], dir[0], (s32*)(rr[0] + 0x1C8));
    Vec3_ScaleS(*spd[1], dir[1], (s32*)(rr[1] + 0x1C8));
    rel[0] = *(s32*)(rr[0] + 0x1C8) - *(s32*)(rr[1] + 0x1C8);
    rel[1] = *(s32*)(rr[0] + 0x1CC) - *(s32*)(rr[1] + 0x1CC);
    rel[2] = *(s32*)(rr[0] + 0x1D0) - *(s32*)(rr[1] + 0x1D0);
    t = Vec3_DotS(dir[0], n_);
    t = Fix_Atan2(Vec3_DotS((s16*)(rr[0] + 0x32E), n_), -t) * 0x6488 >> 8;
    ang[0] = (t > 0 ? 0x1921F : -0x1921F) - t;
    lim[0] = 0x1226C;
    if ((ang[0] ^ *(s32*)(rr[0] + 0x1E8)) >= 0) {
        lim[0] = 0xF5BE;
    }
    if (!(ka & 0x200)) {
        a2 = ((ka & 0xFF) >> 1) & 1;
        a3 = 0;
        if ((ka & 0xFF) < 8) {
            a3 = !(ka & 2);
        }
        k = 0;
        a1 = (ka & 1) ^ ((ka & 2) >> 1);
    } else {
        k = 1;
        ka &= 0xFF;
        a2 = ka == 3;
        a3 = ka == 1;
        a1 = ka == 2;
    }
    m = 1;
    if (!(kb & 0x200)) {
        b2 = ((kb & 0xFF) >> 1) & 1;
        b3 = 0;
        if ((kb & 0xFF) < 8) {
            b3 = !(kb & 2);
        }
        m = 0;
        b1 = (kb & 1) ^ ((kb & 2) >> 1);
    } else {
        kb &= 0xFF;
        b2 = kb == 3;
        b3 = kb == 1;
        b1 = kb == 2;
    }
    res[1] = 0;
    res[0] = 0;
    if (((a2 | a3) & (b2 | b3) & ~(b3 & a3)) == 0) {
        if (lim[0] < ABS(ang[0])) {
            n[0][0] = n_[0];
            n[0][1] = n_[1];
            n[0][2] = n_[2];
            n[1][0] = -n_[0];
            n[1][1] = -n_[1];
            n[1][2] = -n_[2];
            vn[0] = DOT_S(rel, n_);
            vn[1] = -vn[0];
            if (vn[0] <= 0 && *spd[1] - *spd[0] < 0xD6945) {
                i = 0;
                k = 1;
            } else {
                i = 1;
                k = 0;
            }
            res[k] = vn[i] < -0x165A1C ? 0x20 : 0x10;
            if (*(u32*)(rr[k] + 0x230) & 0x20000000) {
                res[k] = 0x10;
            }
            big = ang[i] < -lim[i] || lim[i] < ang[i];
            t = vn[i];
            res[i] = ((big && t < -0x1AD288) ? t < -0x312CA5 : 0) * 8 + ((big && t < -0x1AD288) ? t >= -0x312CA5 : 0) * 4 + !big;
            if ((*(u32*)(rr[i] + 0x230) & 0x20000000) && res[i] != 1) {
                res[i] = 0;
            }
            if (res[i] == 0) {
                res[i] = -1;
            }
        } else if (*(u8**)(a + 0x33C) != b + 0xAC && *(u8**)(b + 0x33C) != a + 0xAC) {
            if (*spd[0] <= 0x10000 && *spd[1] <= 0x10000) {
                n[0][0] = *(s16*)(rr[0] + 0x32E);
                n[0][1] = *(s16*)(rr[0] + 0x330);
                n[0][2] = *(s16*)(rr[0] + 0x332);
                if (a1) {
                    n[0][0] = -*(s16*)(rr[0] + 0x32E);
                    n[0][1] = -*(s16*)(rr[0] + 0x330);
                    n[0][2] = -*(s16*)(rr[0] + 0x332);
                }
                n[1][0] = *(s16*)(rr[1] + 0x32E);
                n[1][1] = *(s16*)(rr[1] + 0x330);
                n[1][2] = *(s16*)(rr[1] + 0x332);
                if (b1) {
                    n[1][0] = -*(s16*)(rr[1] + 0x32E);
                    n[1][1] = -*(s16*)(rr[1] + 0x330);
                    n[1][2] = -*(s16*)(rr[1] + 0x332);
                }
            } else {
                Vec3_AddScaled((s32*)(rr[0] + 0x1C8), (s32*)(rr[1] + 0x1C8),
                              FIX_DIV_SIGNED(*(s32*)(rr[1] + 0x13C), *(s32*)(rr[0] + 0x13C)), dv);
                while (ABS(dv[0]) > 0x5A8000 || ABS(dv[1]) > 0x5A8000 || ABS(dv[2]) > 0x5A8000) {
                    dv[0] >>= 1;
                    dv[1] >>= 1;
                    dv[2] >>= 1;
                }
                Vec3_ScaleToS(RECIP_SIGNED(Vec3_Len(dv)), dv, n[0]);
                gte_ldopv1SV(n[0]);
                gte_ldopv2SV(rr[0] + 0x20A);
                gte_op12();
                gte_stsv(n[1]);
                n[0][0] = n[1][0];
                n[0][1] = n[1][1];
                n[0][2] = n[1][2];
                if (Vec3_DotS(n[0], dir[0]) <= 0) {
                    NEG3(n[1]);
                } else {
                    NEG3(n[0]);
                }
            }
            vn[0] = DOT_S(rel, n[0]);
            vn[1] = -DOT_S(rel, n[1]);
            res[1] = 1;
            res[0] = 1;
            if (k && m) {
                e[1] = 0;
                e[0] = 0;
            }
        }
    } else {
        if (a2 & b3) {
            o = rr[0];
            rr[0] = rr[1];
            rr[1] = o;
            ts = dir[0];
            dir[0] = dir[1];
            dir[1] = ts;
            tp = spd[0];
            spd[0] = spd[1];
            spd[1] = tp;
        } else if (!(a3 & b2)) {
            vn[0] = DOT_S(rel, dir[1]);
            vn[1] = -DOT_S(rel, dir[0]);
            cnt = 0;
            if (*spd[1] - *spd[0] < -0xA0000) {
                cnt = 1;
                ts = dir[0];
                dir[0] = dir[1];
                dir[1] = ts;
                tp = spd[0];
                spd[0] = spd[1];
                spd[1] = tp;
                t = vn[0];
                vn[0] = vn[1];
                vn[1] = t;
                o = rr[0];
                rr[0] = rr[1];
                rr[1] = o;
            } else if (*spd[1] - *spd[0] > 0xA0000) {
                cnt = 1;
            }
            n[1][0] = dir[0][0];
            n[1][1] = dir[0][1];
            n[1][2] = dir[0][2];
            n[0][0] = dir[1][0];
            n[0][1] = dir[1][1];
            i = 0;
            n[0][2] = dir[1][2];
            more = 1;
            if (cnt) {
                for (; i < cnt; i++) {
                    t = 0;
                    if (vn[i] < -0x165A1C) {
                        t = !(*(u32*)(rr[i] + 0x230) & 0x20000000);
                    }
                    res[i] = t * 16 + 16;
                }
                more = i < 2;
            }
            if (more) {
                for (; i < 2; i++) {
                    t = vn[i];
                    res[i] = ((t < -0x1AD288) ? t >= -0x312CA5 : 0) * 2 + (-(t < -0x312CA5) & 6) + 2;
                    if (*(u32*)(rr[i] + 0x230) & 0x20000000) {
                        res[i] = 2;
                    }
                }
            }
            goto kind;
        }
        if (*spd[0] < *spd[1]) {
            sw = 1;
            n[0][0] = -dir[1][0];
            n[0][1] = -dir[1][1];
            n[1][0] = -dir[0][0];
            n[1][1] = -dir[0][1];
            n[1][2] = -dir[0][2];
            res[1] = -1;
            res[0] = -1;
            n[0][2] = -dir[1][2];
        }
    }
kind:
    if (res[0] != 0 || res[1] != 0) {
        for (i = 0; i < 2; i++) {
            t = Vec3_DotS(dir[i], n[i]);
            t = Fix_Atan2(Vec3_DotS((s16*)(rr[i] + 0x32E), n[i]), -t) * 0x6488 >> 8;
            ang[i] = t;
            ang[i] = (t > 0 ? 0x1921F : -0x1921F) - t;
            lim[i] = (ang[i] ^ *(s32*)(rr[i] + 0x1E8)) >= 0 ? 0xF5BE : 0x1226C;
            if (*(u32*)(rr[i] + 0x238) & 0x100) {
                res[i] = 0x10;
            }
        }
        if (res[0] < 0x10 && res[1] < 0x10 && sw == 0) {
            ord[0] = 0;
            ord[1] = 1;
            sp2[0] = *spd[0];
            sp2[1] = *spd[1];
        } else {
            ord[0] = (res[1] < 0x10) ^ 1;
            ord[1] = ((res[1] < 0x10) ^ 1) == 0;
            t = RECIP(*(s32*)(rr[0] + 0x13C) + *(s32*)(rr[1] + 0x13C));
            d = Fix_Mul64(*spd[ord[0]], Vec3_DotS(dir[0], dir[1]));
            k = Fix_Mul64(*(s32*)(rr[ord[0]] + 0x13C), t);
            m = Fix_Mul64(*(s32*)(rr[ord[1]] + 0x13C), t);
            if (d < 0) {
                d = 0;
            }
            Coll_PushSpeeds(k, m, d, *spd[ord[1]], &sp2[ord[0]], &sp2[ord[1]]);
        }
        for (j = 0; j < 2; j++) {
            i = ord[j];
            o = rr[i];
            p = rr[i == 0];
            if (*(u32*)(o + 0x238) & 0x80) {
                e[i] = 0x2CAE;
                *(u32*)(o + 0x230) |= 0x4000000;
            }
            if (res[i] != 0) {
                if (*(u32*)(o + 0x238) & 0xF) {
                    f = *(u32*)(o + 0x238) & 0xFFF007F0;
                    *(u32*)(o + 0x238) = f;
                    *(u8**)(o + 0x33C) = NULL;
                    *(u32*)(o + 0x238) = f | 0x8000000;
                }
                if (res[i] == -1) {
                    *(u32*)(o + 0x234) |= 0x4000;
                } else {
                    *(u32*)(o + 0x238) |= res[i];
                }
                if (res[i] < 0x10) {
                    res[i] = Racer_BounceObstacle(o, dir[i], spd[i], p + 0xAC, n[i], Fix_Mul64(vn[i], 0x98B), ang[i], lim[i],
                                           sp2[i], e[i], 0);
                } else {
                    res[i] = Obj_Push(o, dir[i], spd[i], dir[i == 0], sp2[i]);
                }
                if (*(u32*)(o + 0x238) & 0x1F) {
                    f = 0x1000;
                } else {
                    f = ((*(u32*)(o + 0x238) & 0x220) != 0) << 11;
                }
                *(u32*)(o + 0x238) |= f;
            }
        }
        res[0] |= res[1];
    }
    return res[0];
}
#undef DOT_S
#undef NEG3
