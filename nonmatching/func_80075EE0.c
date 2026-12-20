// func_80075EE0 (G): 1818 structural differences (2026-10-29, a sketch from Ghidra). The frame (136) and most of the
// call sequence match; the order diverges in the slope block (sl) and in branch 0xE98 (Racer_PlayAnim, Fix_ScaleAbove).
// Tables D_800D3920..D_800D39A8 are addressed in the original from the gEnvTuning base — here via the EnvTuning struct.
// The prototype in ovl_g.c is (void*), so dt = (s32)a_; RECIP2 — as in Ghidra (x >> 1 with correction).
// func_80075EE0 (G): 1818 структурних розбіжностей (2026-10-29, нарис з Ghidra). Кадр (136) і більшість послідовності
// викликів збігаються; розходиться порядок у блоці схилу (sl) та в гілці 0xE98 (Racer_PlayAnim, Fix_ScaleAbove). Таблиці
// D_800D3920..D_800D39A8 в оригіналі адресуються від бази gEnvTuning — тут через структуру EnvTuning. Прототип у
// ovl_g.c — (void*), тому dt = (s32)a_; RECIP2 — як у Ghidra (x >> 1 з поправкою).
extern u16 gAttackerMasks[];
extern s32 gOdometer[];
extern s32 gAnalogAxes[][2];
s32 Racer_GripReserve(u8* r, s32 b, s32 c, s32 d);
void func_8007F0BC(u8* r, s32 dt);
void Obj_UpdateRouteFlags(void);
void Obj_StepRouteAll(void);
void Obj_UpdateRoutePosAll(void);
void Track_UpdateDists(void);
void Racer_Lean(u8* r, s32 dt);
void Racers_UpdateVisible(void);
void Racers_StepMounting(void);
void Racer_Finish(u8* r, s32 k);

#define R32(o) (*(s32*)(r + (o)))
#define RU32(o) (*(u32*)(r + (o)))
#define RS16(o) (*(s16*)(r + (o)))
#define P32(o) (*(s32*)(p + (o)))
// Walking the racers of list gRacersStopped from the end (node at r+0x440: next, prev)
// Обхід гонщиків списку gRacersStopped з кінця (вузол у r+0x440: next, prev)
#define FOR_RACERS(n) for (n = *(u8**)(gRacersStopped + 4); n != gRacersStopped; n = *(u8**)(n + 4))
// 16.16 reciprocal of x: 2^32 / x, computed in 32 bits as 0x80000000 / (x / 2)
// Обернене до x у форматі 16.16: 2^32 / x, обчислене в 32 бітах як 0x80000000 / (x / 2)
#define RECIP2(x) (0x80000000u / (u32)((x) / 2))
// Sine (c = 0) or cosine (c = 1) of angle a from gSinCosTbl, 16.16 (like Trig_SinCosInl, declared below)
// Синус (c = 0) чи косинус (c = 1) кута a з gSinCosTbl, 16.16 (як Trig_SinCosInl, що оголошена нижче)
#define SINCOS(a, c) (((s16*)gSinCosTbl)[(((a) & 0xFFF) << 1) + (c)] << 4)

// Racer physics frame (dt): impulses 0x37C (0x3B0 — counter), transitions between lists, throttle/brake and grip
// (0x24C/0x254), skid and slide (0x2A4/0x2B0), speed 0x240, steering 0x27C; then movement of all racers, collisions
// (scratchpad 0x1F800000 — list of moving ones), Racer_MoveOnPlane and player counters
// Кадр фізики гонщиків (dt): імпульси 0x37C (0x3B0 — лічильник), переходи між списками, газ/гальмо й зчеплення
// (0x24C/0x254), занос і ковзання (0x2A4/0x2B0), швидкість 0x240, кермо 0x27C; далі рух усіх гонщиків, зіткнення
// (scratchpad 0x1F800000 — список рухомих), Racer_MoveOnPlane і лічильники гравців

void Racer_MoveOnPlane(u8* r);
void func_80075EE0(s32 dt) {
    u8* r;
    u8* n;
    u8* p;
    u8* o;
    s32 i;
    s32 k;
    s32 v;
    s32 d;
    s32 m;
    u32 f;
    u32 g;
    s32 hv;
    s32 a;
    s32 lim;
    u32 brk;
    u32 x;
    s32 acc;
    s32 thr;
    s32 brkv;
    u32 gas;
    u32 ai;
    u32 up;
    u32 bk;
    u32 c;
    s32 gr;
    s32 inv;
    s32 sl;
    s32 drv;
    s32 fr;
    s32 small;
    s32 air;
    s32 lean;
    s32 gv;
    u32 tq;
    s32 ang;
    s32 t;
    s32 neg;
    s32 sp;
    u32 sk;
    u32 st2;
    s32 lo;
    u8** pp;
    s32 vv[3];

    // Impulses and transitions between lists
    // Імпульси й переходи між списками
    r = (u8*)gRacerList[0].first;
    for (i = *gRacerList[0].lastIndex; i >= 0; i--) {
        if (RU32(0x230) & 0x8000000) {
            f = RU32(0x234);
            RU32(0x234) = f & ~0x8000000;
            if (f & 0x200) {
                R32(0x39C) = *(s32*)(*(u8**)(r + 0x22C) + 0xE0) << 1;
            }
        }
        if (RS16(0x3B0) != 0) {
            k = Fix_Mul64(dt, R32(0x388));
            if (RS16(0x3B0) < 0) {
                k = -k;
            }
            k = CLAMP_LOHI(R32(0x38C) + k, 0, 0x10000);
            R32(0x38C) = k;
            R32(0x370) += Fix_MulInl(R32(0x37C), k);
            R32(0x374) += Fix_MulInl(R32(0x380), k);
            R32(0x378) += Fix_MulInl(R32(0x384), k);
            k = RS16(0x3B0);
            d = (dt * 0x100 + 0x8000) >> 16;
            if (k < 0) {
                v = k + d;
                if (v > 0) {
                    v = 0;
                }
            } else {
                v = *(u16*)(r + 0x3B0) - d;
                if (k - d < 1) {
                    c = *(u16*)(r + (*(s8*)(r + 0x3B2) - 1) * 8 + 0x3BC);
                    if (c == 3 || (c == 4 && k == 1) || c - 5 < 0xD) {
                        v = 1;
                    } else {
                        d = Vec3_Len((s32*)(r + 0x37C));
                        if (d < 0x10) {
                            R32(0x38C) = 0;
                            RS16(0x3B0) = 0;
                            goto list;
                        }
                        R32(0x388) = FIX_DIV_SIGNED(0x28000, d);
                        v = -((FIX_DIV_SIGNED(d, 0x28000) << 8) + 0x8000) >> 16;
                    }
                }
            }
            RS16(0x3B0) = v;
        }
    list:
        if (RU32(0x238) & 0x8001800) {
            Racer_MoveToListEnd(r, dt);
        }
        r += gRacerList[0].stride;
    }
    func_80073874(gRacersStopped, dt);
    func_80073874(gRacersFalling, dt);
    Racers_TurnList(gRacersStopped, dt);
    Racers_TurnList(gRacersFalling, dt);

    // Steering limits, wheel braking and drag
    // Межі керма, гальмування колесом і опір
    FOR_RACERS(n) {
        r = (u8*)RACER_FROM_NODE(n);
        brk = 0;
        k = R32(0x2A4);
        p = *(u8**)(r + 0x22C);
        hv = R32(0x358) != 0;
        a = ABS(k);
        if (RU32(0x234) & 4) {
            brk = RU32(0x2CC) >> 31;
        }
        if (hv && k > 0) {
            lim = P32(0xCC) / 2;
        } else {
            lim = P32(0xCC);
        }
        f = RU32(0x230);
        x = 0;
        if (f & 0x8000000) {
            x = P32(0xD0) < a;
        }
        RU32(0x230) = f | (x << 4);
        if (!(RU32(0x234) & 0x400) && (f & 0x300) && (lim <= a || brk) && !(f & 0x20000000)) {
            if (R32(0x16C) < 0) {
                RU32(0x238) |= 0x400000;
            } else {
                RU32(0x238) &= ~0x400000;
            }
            R32(0x2CC) = 0;
            if (hv && R32(0x2A4) > 0) {
                x = RU32(0x238) | 0x820;
            } else {
                k = 0;
                if ((RU32(0x234) & 0x400) || (brk && R32(0x254) == 0) ||
                    (lim <= a && ((R32(0x2A4) < 0 && (RU32(0x230) & 0x100)) || (R32(0x2A4) > 0 && (RU32(0x230) & 0x200))))) {
                    k = 0x20;
                }
                x = RU32(0x238) | 0x800 | (k + 0x20);
            }
            RU32(0x238) = x;
            k = R32(0x240);
            if (k < 0x10000) {
                k = 0x10000;
            }
            R32(0x240) = k;
        }
        if (R32(0x268) == 0 && R32(0x26C) == 0 && R32(0x270) == 0 && !(RU32(0x238) & 0x7FF) &&
            *(u32*)(*(u8**)(r + 0x354) + 0x25C) > 1) {
            RU32(0x238) |= 0x880;
        }
        k = gEnvTuning.drag[*(s8*)(r + 0x216)];
        R32(0x2F4) = 0;
        R32(0x2F0) = 0;
        if (!(RU32(0x234) & 0x400)) {
            m = 0;
            if (!(RU32(0x230) & 0x8000000)) {
                m = 0x1C9C4;
            }
            k = -Fix_MulInl(k, R32(0x244));
            if (R32(0x240) <= m) {
                k = 0;
            }
            v = P32(0x140);
            if (*(u16*)(r + 0xAC) < gGameState->numPlayers && gSave.catchUp != 0) {
                if (*(s32*)((u8*)gRacers[*(u16*)(r + 0xAC) == 0] + 0x144) + 0xC000 < R32(0x144)) {
                    v -= P32(0x14C);
                }
            }
            R32(0x2F0) = Fix_MulInl(k, v);
            R32(0x2F4) = Fix_MulInl(k, P32(0x144));
            if (R32(0x2A4) != 0) {
                k = Fix_MulInl(P32(0x148), ABS(R32(0x2A4))) + 0x10000;
                R32(0x2F0) = Fix_MulInl(R32(0x2F0), k);
                R32(0x2F4) = Fix_MulInl(R32(0x2F4), k);
            }
        }
        R32(0x2FC) = R32(0x2F8) + R32(0x2F0);
        R32(0x2EC) = Fix_MulInl(P32(0xC), R32(0x2E0));
        if (!(RU32(0x230) & 0x20)) {
            f = RU32(0x234);
            if (!(RU32(0x230) & 0x40)) {
                f &= ~0x80;
            }
            RU32(0x234) = f;
        } else {
            k = RS16(0x212);
            if (k < 0) {
                k = 0x23C361;
            } else if (k < 0xF0B) {
                k = Fix_MulInl(((k * 0x1000) / 0xF0A) * 0x10, -0x8F0D9) + 0x23C361;
            } else {
                k = 0x1AD288;
            }
            if (R32(0x240) <= k || hv) {
                RU32(0x234) &= ~0x80;
            } else {
                RU32(0x234) |= 0x80;
            }
        }
        x = Fix_MulInl(R32(0x2EC), RECIP2(P32(0x10)));
        brk = 0;
        R32(0x258) = x;
        if (RU32(0x234) & 0x80) {
            brk = R32(0x240) < P32(0x130);
        }
        k = x + ((-brk & 0x3332) - 0x1999);
        R32(0x258) = k;
        if (k < 0) {
            k = 0;
        }
        R32(0x258) = k;
    }

    // Throttle and brake
    // Газ і гальмо
    FOR_RACERS(n) {
        r = (u8*)RACER_FROM_NODE(n);
        k = R32(0x2D0);
        if (k == 0) {
            gas = (RU32(0x230) >> 27) & 1;
            ai = (RU32(0x230) >> 20) & 1;
            p = *(u8**)(r + 0x22C);
            if (gas == 0) {
                if (ai == 0) {
                    acc = 0;
                } else {
                    acc = gAnalogAxes[*(u16*)(r + 0xAC)][0];
                    if (acc < 0) {
                        acc = -Fix_MulInl(R32(0x250), acc);
                    } else {
                        acc = -Fix_MulInl(R32(0x258), acc);
                    }
                }
            } else if (!(RU32(0x234) & 0x80000)) {
                acc = R32(0x394);
                m = 0x7FFF0000;
                if (acc > 0) {
                    m = acc + FIX_DIV_SIGNED(R32(0x398) - R32(0x244), (R32(0x258) - R32(0x2F8)) * 2);
                }
                if (m < 0x20001) {
                    acc = 0;
                    if (m < 1) {
                        RU32(0x234) |= 0x80000;
                        acc = -R32(0x258);
                    }
                } else {
                    v = R32(0x2FC);
                    d = SDivInl(R32(0x39C) - R32(0x240), dt) - v;
                    if (d < 0) {
                        acc = d + R32(0x2F0);
                        if (acc <= -R32(0x258)) {
                            acc = -R32(0x258);
                        }
                    } else {
                        acc = P32(0xBC);
                        if (d < acc) {
                            acc = d;
                        }
                    }
                }
            } else {
                acc = -R32(0x258);
            }
            brkv = 0;
            thr = 0;
            if (gas == 0) {
                if (ai != 0) {
                    if (acc > 0) {
                        R32(0x254) = 0;
                        RU32(0x230) = (RU32(0x230) & ~0x40) | 2;
                        thr = acc;
                    } else if (acc == 0) {
                        RU32(0x230) &= ~0x42;
                    } else {
                        brkv = -acc;
                        R32(0x24C) = 0;
                        RU32(0x230) = (RU32(0x230) & ~2) | 0x40;
                    }
                }
            } else if (acc < 0) {
                brkv = -acc;
                R32(0x24C) = 0;
                if (brkv < R32(0x254)) {
                    RU32(0x230) &= ~0x40;
                } else if (RU32(0x230) & 0x40) {
                    RU32(0x230) |= 0x40;
                } else {
                    RU32(0x230) |= 0x60;
                }
                RU32(0x230) &= ~2;
            } else if (acc == 0) {
                RU32(0x230) &= ~0x42;
            } else {
                f = RU32(0x230);
                R32(0x254) = 0;
                RU32(0x230) = f & ~0x40;
                thr = acc;
                if (f & 0x10) {
                    thr = Racer_GripReserve(p, R32(0x2E0), R32(0x28C), gEnvTuning.grip[*(s8*)(r + 0x216)]);
                    if (acc < thr) {
                        thr = acc;
                    }
                    RU32(0x230) &= ~0x10;
                }
                if (thr < R32(0x24C)) {
                    RU32(0x230) &= ~2;
                } else if (RU32(0x230) & 2) {
                    RU32(0x230) |= 2;
                } else {
                    RU32(0x230) |= 3;
                }
            }
            up = (RU32(0x230) >> 1) & 1;
            bk = (RU32(0x230) >> 6) & 1;
            if (gas == 0) {
                if (R32(0x358) != 0 && R32(0x440) != 0) {
                    Racer_ThrowPassenger(r);
                }
                Racer_StepNitro((Racer*)r, dt);
                if (gPlayer2Racer != NULL) {
                    // Slipstream behind opponent o (overtaking)
                    // Їзда в повітряному потоці за суперником o (обгін)
                    o = (u8*)gRacers[*(s16*)(r + 0xAC) == 0];
                    if (!(*(u32*)(o + 0x238) & 0x10000000)) {
                        k = ABS((R32(0xB8) - *(s32*)(o + 0xB8)) >> 16);
                        v = ABS((R32(0xC0) - *(s32*)(o + 0xC0)) >> 16);
                        m = v;
                        if (k < v) {
                            m = k;
                            k = v;
                        }
                        m += m >> 1;
                        d = k - (k >> 5) - (k >> 7) + (m >> 2) + (m >> 6);
                        lim = gEnvTuning.draftDist + (-(s32)gSave.catchUp & (gEnvTuning.draftDist2 - gEnvTuning.draftDist));
                        if (RU32(0x238) & 0x10000000) {
                            if (lim < d || !up || bk || R32(0x1E0) < Fix_Mul64(gEnvTuning.draftSpd, P32(0xE0)) ||
                                *(s32*)(o + 0x1E0) < Fix_Mul64(gEnvTuning.draftOppSpd, *(s32*)(*(u8**)(o + 0x22C) + 0xE0)) ||
                                (*(u32*)(o + 0x238) & 0x7EC) || (d < 5 && (*(u32*)(o + 0x230) & 0x40))) {
                                RU32(0x238) &= ~0x10000000;
                            }
                        } else {
                            if (d < lim && Vec3_DotS((s16*)(r + 0x1C2), (s16*)(o + 0x1C2)) > 0xB333) {
                                vv[0] = *(s32*)(o + 0x1F8) - R32(0x1F8);
                                vv[1] = *(s32*)(o + 0x1FC) - R32(0x1FC);
                                vv[2] = *(s32*)(o + 0x200) - R32(0x200);
                                hv = Fix_MulInl(vv[0], RS16(0x1C2) << 4) + Fix_MulInl(vv[1], RS16(0x1C4) << 4) +
                                     Fix_MulInl(vv[2], RS16(0x1C6) << 4) > 0;
                            } else {
                                hv = 0;
                            }
                            if (hv && up && !bk && !(RU32(0x184) & 1) && gAttackerMasks[*(u16*)(r + 0xAC)] == 0 &&
                                R32(0x1E0) < *(s32*)(o + 0x1E0) + 0x8F0D8 && Fix_Mul64(gEnvTuning.draftSpd, P32(0xE0)) < R32(0x1E0) &&
                                Fix_Mul64(gEnvTuning.draftOppSpd, *(s32*)(*(u8**)(o + 0x22C) + 0xE0)) < *(s32*)(o + 0x1E0)) {
                                RU32(0x238) |= 0x10000000;
                            }
                        }
                        if (R32(0x144) < 0x12C000 || *(s32*)(o + 0x144) < 0x12C000) {
                            RU32(0x238) &= ~0x10000000;
                        }
                    }
                    if (RU32(0x238) & 0x10000000) {
                        vv[0] = *(s32*)(o + 0x1F8) - R32(0x1F8);
                        vv[1] = *(s32*)(o + 0x1FC) - R32(0x1FC);
                        vv[2] = *(s32*)(o + 0x200) - R32(0x200);
                        v = Fix_Mul64(gEnvTuning.draftK, Fix_MulInl(vv[0], RS16(0x1C2) << 4) + Fix_MulInl(vv[1], RS16(0x1C4) << 4) +
                                                      Fix_MulInl(vv[2], RS16(0x1C6) << 4));
                        v -= Fix_Mul64(gEnvTuning.draftDamp, R32(0x240) - *(s32*)(o + 0x240));
                        v = R32(0x240) + Fix_Mul64(CLAMP_LOHI(v, -R32(0x258), R32(0x250)), dt);
                        R32(0x39C) = v;
                        RU32(0x230) |= 0x1000000;
                        R32(0x39C) = CLAMP_LOHI(v, 0, *(s32*)(*(u8**)(r + 0x22C) + 0xE0) + 0x8F0D8);
                    }
                }
            }
            if (ai == 0) {
                c = 0;
                if (up == 0) {
                    v = R32(0x24C) - Fix_MulInl(Fix_MulInl(P32(0x158), R32(0x250)), dt);
                    if (gas && v < thr) {
                        c = !(R32(0x24C) < thr);
                    }
                    v += -c & (thr - v);
                    R32(0x24C) = v;
                    if (v < 0) {
                        v = 0;
                    }
                } else {
                    v = Fix_MulInl(Fix_MulInl(P32(0x154), R32(0x250)), dt) + R32(0x24C);
                    if (gas && R32(0x24C) <= thr) {
                        c = thr < v;
                    }
                    v += -c & (thr - v);
                }
                R32(0x24C) = v;
                c = 0;
                if (bk == 0) {
                    v = R32(0x254) - Fix_MulInl(Fix_MulInl(P32(0x160), R32(0x258)), dt);
                    if (gas && v < brkv) {
                        c = !(R32(0x254) < brkv);
                    }
                    v += -c & (brkv - v);
                    R32(0x254) = v;
                    if (v < 0) {
                        v = 0;
                    }
                } else {
                    v = Fix_MulInl(Fix_MulInl(P32(0x15C), R32(0x258)), dt) + R32(0x254);
                    if (gas && R32(0x254) <= brkv) {
                        c = brkv < v;
                    }
                    v += -c & (brkv - v);
                }
                R32(0x254) = v;
            } else {
                R32(0x24C) = thr;
                R32(0x254) = brkv;
            }
            R32(0x2B8) = R32(0x1E0) == 0 ? 0 : -bk & 0xFFFF0000;
            R32(0x2BC) = R32(0x1E0) == 0 ? 0 : -up & 0xFFFF0000;
            if (up == 0 && (gas == 0 || R32(0x24C) == 0)) {
                v = R32(0x2F0);
                R32(0x2F0) = R32(0x2F4);
                R32(0x2FC) += R32(0x2F4) - v;
            }
            if (-R32(0x2F0) < R32(0x254)) {
                R32(0x2F0) = 0;
                R32(0x2FC) = R32(0x2F8);
            } else {
                R32(0x254) = 0;
            }
        } else {
            if (k > 0) {
                k -= dt;
                R32(0x2D0) = k;
                if (k < 0) {
                    k = 0;
                }
                R32(0x2D0) = k;
            }
            R32(0x254) = 0;
            R32(0x24C) = 0;
        }
    }

    // Grip, slope tilt, skid and acceleration
    // Зчеплення, нахил схилу, занос і прискорення
    FOR_RACERS(n) {
        r = (u8*)RACER_FROM_NODE(n);
        air = 0;
        p = *(u8**)(r + 0x22C);
        o = *(u8**)(r + 0x354);
        if (!(RU32(0x184) & 1) || (s32)(Vec3_DotS((s16*)(r + 0x1C2), (s16*)(*(u8**)(r + 0x154) + 2)) ^ R32(0x158)) < 0) {
            air = 1;
        }
        k = R32(0x250);
        if (R32(0x24C) < k) {
            k = R32(0x24C);
        }
        R32(0x24C) = k;
        v = R32(0x258);
        if (R32(0x254) < v) {
            v = R32(0x254);
        }
        R32(0x254) = v;
        gr = gEnvTuning.grip[*(s8*)(r + 0x216)];
        if (R32(0x2B8) != 0 || R32(0x2BC) != 0) {
            m = Fix_Mul64(gr, R32(0x2E0));
            m = Fix_Mul64(m, m);
            if (m < 0) {
                inv = -RECIP2(-m);
            } else {
                inv = RECIP2(m);
            }
            m = Fix_Mul64(R32(0x28C), P32(0xC0));
            m = Fix_Mul64(m, m);
            if (R32(0x2BC) == 0) {
                d = Fix_Mul64(v, P32(0xC4));
                R32(0x2B8) = Fix_Mul64(m + Fix_Mul64(d, d), inv);
            } else {
                d = Fix_Mul64(k, P32(0xC8));
                R32(0x2BC) = Fix_Mul64(m + Fix_Mul64(d, d), inv);
            }
        }
        x = ABS(R32(0x28C));
        acc = FIX_DIV_SIGNED(Fix_Mul64(gr, R32(0x2E0)), P32(0xC0)) - x;
        if (R32(0x268) < 0x2CAF) {
            sl = 0xFFFF0000;
            if (R32(0x268) > -0x2CAF) {
                if (R32(0x240) == 0) {
                    sl = 0;
                } else {
                    sl = Fix_MulInl(R32(0x24C) - R32(0x254) + R32(0x2F0),
                                    Fix_MulInl(SINCOS((u32)(R32(0x27C) * 0xA3) >> 14, 1), P32(0x10)));
                    if (sl < 1) {
                        if (sl < 0) {
                            if (R32(0x2EC) < 1) {
                                sl = Fix_Div(-sl, -R32(0x2EC));
                            } else {
                                sl = -Fix_Div(-sl, R32(0x2EC));
                            }
                        }
                    } else {
                        d = Fix_MulInl(P32(0x8), R32(0x2E0));
                        if (d < 1) {
                            sl = -Fix_Div(sl, -d);
                        } else {
                            sl = Fix_Div(sl, d);
                        }
                        if (sl < 0x10000) {
                            RU32(0x234) &= ~0x100;
                        }
                    }
                }
            }
        } else {
            sl = 0x10000;
        }
        k = 0;
        if (R32(0x268) >= 0 || (RU32(0x234) & 0x200000)) {
            k = 1;
        }
        lean = 0;
        fr = R32(0x254);
        drv = -k & R32(0x24C);
        small = ABS(R32(0x27C)) < 0x595C;
        gv = 0;
        if (small && acc < 1) {
            // Skid
            // Занос
            ang = (Fix_Atan2(-R32(0x2DC), R32(0x2E4)) * 0x6488) >> 8;
            if (ang - R32(0x2A4) >= 0x32440) {
                ang -= 0x6487E;
            } else if (ang - R32(0x2A4) < -0x3243F) {
                ang += 0x6487E;
            }
            neg = !(ang < R32(0x2A4));
            t = ang + (neg ? -0x16571 : 0x16571);
            sp = R32(0x240);
            if (sp > 0x50000) {
                t = FIX_DIV_SIGNED(Fix_Mul64(t, sp - 0x50000) + ang, sp - 0x4FFFF);
            }
            R32(0x2C4) = ABS(ang - t);
            R32(0x2B0) = t;
            R32(0x2AC) = 0;
            if (neg ? R32(0x2A4) < t : R32(0x2A4) > t) {
                v = 0x9D087 - R32(0x2E0);
                R32(0x2A8) = (-neg & (v << 1)) - v;
            } else {
                R32(0x2A8) = 0;
            }
            if (R32(0x240) == 0 || ABS(ang) < 0x16572) {
                R32(0x2E8) = 0;
            } else {
                R32(0x2E8) = Fix_MulInl(0x9D087 - R32(0x2E0), 0x8000);
            }
            v = R32(0x2E8);
            m = 0;
            if (ABS(R32(0x1E8)) < v) {
                m = -1;
            }
            R32(0x2E8) = m & (R32(0x2B0) < 0 ? v : -v);
            R32(0x2BC) = 0x10000;
            R32(0x2B8) = 0x10000;
            RU32(0x234) = (RU32(0x234) & ~0x41C) | 0x400;
        } else if (!(RU32(0x234) & 0x400)) {
            R32(0x2E8) = 0;
            if (R32(0x24C) < 1 || R32(0x254) != 0) {
                if (R32(0x2B8) < 0x10001) {
                    RU32(0x234) &= ~0xC;
                } else {
                    f = RU32(0x234);
                    RU32(0x234) = f & ~8;
                    if (f & 4) {
                        RU32(0x234) = (f & ~8) | 4;
                    } else {
                        RU32(0x234) = (f & ~8) | 0x14;
                    }
                    if (!(RU32(0x230) & 0x8000000)) {
                        fr = FIX_DIV_SIGNED(R32(0x254), R32(0x2B8));
                    }
                }
            } else if (R32(0x2BC) < 0x10001) {
                RU32(0x234) &= ~0xC;
            } else {
                f = RU32(0x234);
                RU32(0x234) = f & ~4;
                if (!(f & 8)) {
                    RU32(0x234) = (f & ~4) | 0x10;
                    Vec3_AddScaledS((s32*)(r + 0x1F8), (s16*)(r + 0x210), R32(0x134), (s32*)(r + 0x310));
                }
                d = FIX_DIV_SIGNED(R32(0x24C), R32(0x2BC));
                RU32(0x234) |= 8;
                c = 0;
                if (R32(0x2FC) < -d && air) {
                    c = -small;
                }
                drv = d + (c & ((0x8000 - d) - R32(0x2FC)));
            }
            tq = (RU32(0x230) >> 11) & 1;
            if (R32(0x268) < 0 ||
                ((sl < 0x10000 || R32(0x268) != 0 || (RU32(0x234) & 0x920)) &&
                 (tq == 0 || !(RU32(0x230) & 0x1000) || R32(0x240) < 0x23C37) &&
                 (!(RU32(0x234) & 0x20) || !(RU32(0x230) & 1) || (RU32(0x230) & 0x8000000)))) {
                if (sl > -0x10000 || R32(0x268) != 0 || (RU32(0x234) & 0x40) || x > 0x4304 || P32(0x130) <= R32(0x240)) {
                    goto speed;
                }
                k = RS16(0x212);
                if (k < 0xDDC) {
                    gv = 0;
                    if (k > -0x800) {
                        gv = -P32(0x110) - Fix_MulInl(0xD67 - P32(0x110), Fix_MulInl(k * -0x10 + 0xDDB2, 0xBB68));
                    }
                } else {
                    gv = -P32(0x110);
                }
                if (gv == 0) {
                    goto speed;
                }
                lean = 1;
                drv = 0;
                RU32(0x234) |= 0x40;
            } else {
                k = RS16(0x212);
                gv = P32(0x108) + (-tq & (P32(0x10C) - P32(0x108)));
                if (k < 0xDDC) {
                    if (k > -0x800) {
                        gv = Fix_MulInl(gv, Fix_MulInl(k * -0x10 + 0xDDB2, 0xBB68));
                    }
                } else {
                    gv = 0;
                }
                if (gv != 0) {
                    lean = 1;
                    RU32(0x234) |= 0x100;
                    if (tq == 0) {
                        drv = FIX_DIV_SIGNED(drv, sl);
                    }
                    fr = 0;
                    RU32(0x234) = (RU32(0x234) & ~0x800) | 0x20;
                }
                if (R32(0x268) == 0 && gv > 0) {
                    Racer_PlayAnim(0x16, (Racer*)o, 8);
                }
                RU32(0x230) &= ~0x1001;
            }
        } else {
            R32(0x2E8) = 0;
            if (R32(0x2A8) == 0 || R32(0x240) == 0 || ABS(R32(0x2A4)) < R32(0x2C4)) {
                R32(0x2A8) = 0;
                R32(0x2A4) = 0;
                R32(0x2BC) = 0;
                R32(0x2B8) = 0;
                RS16(0x1C2) = R32(0x210);
                RS16(0x1C4) = RS16(0x212);
                RS16(0x1C6) = R32(0x214);
                RS16(0x32E) = R32(0x204);
                RS16(0x330) = RS16(0x206);
                RS16(0x332) = R32(0x208);
                R32(0x2FC) = -Fix_MulInl(acc, 0xA0000);
            }
        }
    speed:
        R32(0x260) = CLAMP_LOHI(sl, -0x10000, 0x10000);
        m = 0;
        if (R32(0x240) > 0 || drv > 0 || (RU32(0x234) & 0x400)) {
            m = -1;
        }
        a = m & (drv - fr + R32(0x2FC));
        R32(0x1E4) = a;
        if ((RU32(0x230) & 0x42) == 0x42 && a > -0x70000) {
            R32(0x1E4) = -0x70000;
        }
        sp = R32(0x240);
        sk = (RU32(0x234) >> 10) & 1;
        st2 = (RU32(0x234) >> 12) & 1;
        if (!(RU32(0x230) & 0x1000000)) {
            v = Fix_MulInl(R32(0x1E4), dt) + sp;
            R32(0x240) = v;
            if (v < 0) {
                v = 0;
            }
            R32(0x240) = v;
            if (v == 0 || st2) {
                if (!(RU32(0x230) & 0x300) || (RU32(0x230) & 0x40)) {
                    if (st2 && !sk) {
                        R32(0x1E4) = 0;
                        R32(0x240) = 0;
                        r[0x351] = 0;
                    }
                } else {
                    R32(0x240) = sp;
                }
            }
        } else {
            R32(0x240) = R32(0x39C);
            RU32(0x230) &= ~0x1000000;
        }
        RU32(0x234) &= ~0x3000;
        if ((RU32(0x184) & 1) && RS16(0x1C4) < -0x800) {
            R32(0x240) = Fix_ScaleAbove(R32(0x240), *(s32*)(*(u8**)(r + 0x22C) + 0xE0) >> 1,
                                       Fix_Mul64(0x3C267, RS16(0x1C4) << 4) + 0x2E133);
        }
        c = 0;
        if (!sk && !st2 && sp > 0) {
            c = R32(0x240) == 0;
        }
        f = RU32(0x234);
        RU32(0x234) = f | (c << 13);
        if (!(f & 0x200000) && lean) {
            d = R32(0x268) - gv;
            if (d < 0) {
                if (d > -0x290) {
                    goto settle;
                }
                R32(0x270) = FIX_DIV_SIGNED(0x20000, d);
                R32(0x278) = 0;
                R32(0x26C) = 0x20000;
                k = R32(0x268);
                R32(0x274) = k;
                if (k == 0) {
                    k = 0x10;
                }
            } else {
                if (d < 0x290) {
                settle:
                    R32(0x268) = gv;
                    R32(0x270) = 0;
                    R32(0x26C) = 0;
                    continue;
                }
                R32(0x270) = FIX_DIV_SIGNED(0x20000, d);
                R32(0x278) = 0;
                R32(0x26C) = -0x20000;
                k = R32(0x268);
                R32(0x274) = k;
                if (k == 0) {
                    k = -0x10;
                }
            }
            R32(0x268) = k;
        }
    }

    // Steering: return to centre, countersteer in a skid, steering jerk 0x290..0x2D4
    // Кермо: повернення до центру, підрулювання на заносі, ривок керма 0x290..0x2D4
    FOR_RACERS(n) {
        r = (u8*)RACER_FROM_NODE(n);
        p = *(u8**)(r + 0x22C);
        if (R32(0x240) < 1 || (RU32(0x234) & 0x400)) {
            RU32(0x234) &= ~0x80000;
        } else {
            if (!(RU32(0x234) & 8) ||
                (R32(0x2A4) < 0 ? -P32(0xF4) <= R32(0x27C)
                                : R32(0x27C) <= P32(0xF4) && (R32(0x2A4) > 0 || -P32(0xF4) <= R32(0x27C)))) {
                k = R32(0x2A4) - Fix_MulInl(Fix_MulInl(R32(0x2A4), 0x50000), dt);
                R32(0x2AC) = 0;
                R32(0x2A8) = 0;
                if (ABS(k) < 0x28F) {
                    R32(0x2A4) = 0;
                } else {
                    R32(0x2A4) = k;
                }
                f = RU32(0x230);
                if (!(f & 0x8000000)) {
                    g = RU32(0x234);
                    if ((g & 0xC) == 4) {
                        if (!(g & 0x10) && (f & 0x40) && (f & 0x300) && !(g & 2)) {
                            R32(0x2CC) -= dt;
                        } else {
                            k = R32(0x240);
                            if (k < P32(0x164)) {
                                R32(0x2CC) = P32(0x190);
                            } else if (P32(0x168) < k) {
                                R32(0x2CC) = P32(0x194);
                            } else {
                                R32(0x2CC) = P32(0x190) + Fix_Mul64(k - P32(0x164), P32(0x198));
                            }
                            if (RU32(0x184) & 1) {
                                R32(0x2CC) = Fix_Mul64(P32(0x19C), R32(0x2CC));
                            }
                        }
                    }
                }
            } else {
                if (R32(0x358) == 0 || R32(0x28C) < 1) {
                    a = P32(0xD4);
                    lim = P32(0xCC);
                } else {
                    a = P32(0xD4) / 2;
                    lim = P32(0xCC) / 2;
                }
                if (RU32(0x234) & 0x10) {
                    x = Fix_Mul64(a, Fix_Mul64(R32(0x240), R32(0x28C)));
                    R32(0x2AC) = x;
                    R32(0x2A8) = 0;
                    v = 0;
                    if ((s32)(R32(0x2A4) ^ x) >= 0) {
                        v = R32(0x2A4);
                    }
                    R32(0x2A4) = v;
                }
                c = 0;
                if ((R32(0x2A4) <= -(lim >> 1) && R32(0x2AC) < 0) || (R32(0x2A4) >= lim >> 1 && R32(0x2AC) > 0)) {
                    c = 1;
                }
                R32(0x2AC) += -c & (R32(0x2AC) * -2);
                R32(0x2A8) += Fix_MulInl(R32(0x2AC), dt);
                if ((R32(0x2A4) > 0 && R32(0x2A8) < 0) || (R32(0x2A4) < 0 && R32(0x2A8) > 0)) {
                    R32(0x2A8) = 0;
                    R32(0x2A4) = R32(0x2A4) > 0 ? lim : -lim;
                }
                R32(0x2A4) += Fix_MulInl(R32(0x2A8), dt);
            }
            k = P32(0xDC);
            a = ABS(R32(0x2A4));
            if (a < k) {
                x = Fix_MulInl(P32(0xD8), FIX_DIV_SIGNED(a, k));
            } else {
                x = P32(0xD8);
            }
            R32(0x2E8) = Fix_MulInl(R32(0x1E8), x);
        }
        f = RU32(0x234);
        RU32(0x234) = f & ~0x10;
        if (f & 0x1000000) {
            k = R32(0x2D0);
            if (k < 0x41) {
                R32(0x290) = 0;
                R32(0x294) = 0;
                R32(0x2D0) = 0;
            } else {
                R32(0x294) = -FIX_DIV_SIGNED(R32(0x290), k);
                R32(0x2D4) = 0;
                R32(0x298) = R32(0x27C);
                R32(0x284) = R32(0x27C) + (Fix_Mul64(R32(0x290), R32(0x2D0)) >> 1);
            }
            RU32(0x234) &= ~0x1000000;
        }
        x = R32(0x294);
        if (x != 0) {
            if ((s32)(R32(0x290) ^ x) < 0 && ABS(R32(0x27C)) < P32(0xE4)) {
                R32(0x290) += Fix_Mul64(x, dt);
                R32(0x2D4) += dt;
                R32(0x27C) = R32(0x298) + Fix_Mul64(R32(0x2D4), R32(0x290) - Fix_Mul64(R32(0x294), R32(0x2D4)) / 2);
            } else {
                R32(0x2D0) = 0;
                R32(0x294) = 0;
                R32(0x290) = 0;
                R32(0x27C) = R32(0x284);
            }
            R32(0x27C) = CLAMP_LOHI(R32(0x27C), -P32(0xE4), P32(0xE4));
        }
    }

    // Movement, collisions and effects
    // Рух, зіткнення й ефекти
    *(u8***)0x1F800000 = (u8**)0x1F800004;
    r = (u8*)gRacerList[0].first;
    for (i = *gRacerList[0].lastIndex; i >= 0; i--) {
        if (RS16(0x140) != 0) {
            o = *(u8**)(r + 0x358);
            R32(0x1D4) = R32(0xB8);
            R32(0x1D8) = R32(0xBC);
            R32(0x1DC) = R32(0xC0);
            if (o != NULL) {
                *(s32*)(o + 0x1D4) = *(s32*)(o + 0xB8);
                *(s32*)(*(u8**)(r + 0x358) + 0x1D8) = *(s32*)(*(u8**)(r + 0x358) + 0xBC);
                *(s32*)(*(u8**)(r + 0x358) + 0x1DC) = *(s32*)(*(u8**)(r + 0x358) + 0xC0);
            }
            func_8007F0BC(r, dt);
        }
        r += gRacerList[0].stride;
    }
    Obj_UpdateRouteFlags();
    Obj_StepRouteAll();
    Obj_UpdateRoutePosAll();
    Track_UpdateDists();
    for (pp = (u8**)0x1F800004; pp < *(u8***)0x1F800000; pp++) {
        r = *pp;
        Racer_ContactPoints(r, (RU32(0x238) & 0x600) ? (s32*)(r + 0xB8) : (s32*)(r + 0x1F8));
    }
    for (pp = (u8**)0x1F800004; pp < *(u8***)0x1F800000; pp++) {
        Racer_MoveOnPlane(*pp);
    }
    r = (u8*)gRacerList[0].first;
    for (i = *gRacerList[0].lastIndex; i >= 0; i--) {
        if (RS16(0x140) != 0) {
            Racer_Lean(r, dt);
        }
        r += gRacerList[0].stride;
    }
    Racers_UpdateVisible();
    Racers_StepMounting();
    for (i = 0; (u32)i < gGameState->numPlayers; i++) {
        r = (u8*)gRacers[i];
        lo = *(u32*)(*(u8**)(r + 0x354) + 0x25C) < 3;
        if (lo) {
            gOdometer[i] += Fix_Mul64(R32(0x1E0), dt) >> 8;
        }
        if ((*(u32*)(*(u8**)(r + 0x354) + 0x228) & 0x80000) && *(s32*)((u8*)&gPlayers[i] + 0x21C) != 6) {
            if (*(s32*)((u8*)&gPlayers[i] + 0x314) > 0x30000 || (lo && *(s32*)(r + i * 4 + 0x2C) > 0x12C0)) {
                Racer_Finish(r, 10);
            } else {
                *(s32*)((u8*)&gPlayers[i] + 0x314) += dt;
            }
        }
    }
}
#undef R32
#undef RU32
#undef RS16
#undef P32
#undef FOR_RACERS
#undef RECIP2
#undef SINCOS
