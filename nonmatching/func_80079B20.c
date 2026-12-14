// Draft (solo, 2026-10-29): 11 structural of 1081 (was 16). Engine and gearbox step for each racer in the list (node
// 0x440): rev limiter (0x800000 in 0x230), revs from speed, gear choice by torque (Eng_TorqueInl inlined three times),
// clutch/wheelie 0x268–0x278, spring 0x2A4–0x2D4, tilt 0x34A (Fix_TblInl). Engine parameters are the Eng struct (arrays
// ratio and tq: array indexing rather than pointer gives (i+1)*4 without folding). Flag cl is one variable for the
// clutch "zero crossing" and the spring mask (register s1 in the original). In Eng_TorqueInl the last condition is
// `if (k < 6) return tq[i + 1];` before the interpolation: this way the second call (with Fix_Mul64) is laid out as in
// the original. Remaining: gr and sw have swapped registers (s4/s5), rp in the rev search loop (s1 instead of s4),
// FIX_DIV_SIGNED in that loop (v and tq[i] − v swapped between a0 and a3).
// Чернетка (соло, 2026-10-29): 11 структурних з 1081 (було 16). Крок двигуна й коробки передач для кожного гонщика зі
// списку (вузол 0x440): обмежувач обертів (0x800000 у 0x230), оберти з швидкості, вибір передачі за крутним моментом
// (Eng_TorqueInl тричі вбудовано), зчеплення/віллі 0x268–0x278, пружина 0x2A4–0x2D4, нахил 0x34A (Fix_TblInl).
// Параметри двигуна — структура Eng (масиви ratio і tq: індексація масиву, а не вказівника, дає (i+1)*4 без згортання).
// Прапорець cl — одна змінна для «перетину нуля» зчеплення й маски пружини (в оригіналі — регістр s1).
// В Eng_TorqueInl остання умова — `if (k < 6) return tq[i + 1];` перед інтерполяцією: так другий виклик (з Fix_Mul64)
// розкладено як в оригіналі. Лишилося: gr і sw помінялися регістрами (s4/s5), rp у циклі пошуку обертів (s1 замість
// s4), FIX_DIV_SIGNED у цьому циклі (v і tq[i] − v помінялися місцями в a0 і a3).
typedef struct {
    /* 0x000 */ u8 pad0[0x14];
    /* 0x014 */ s32 ratio[10];
    /* 0x03C */ s32 tq[29];
    /* 0x0B0 */ s32 rpmMin;
    /* 0x0B4 */ s32 rpmMax;
    /* 0x0B8 */ s32 rpmStep;
    /* 0x0BC */ u8 padBC[0x150 - 0xBC];
    /* 0x150 */ s32 unk150;
    /* 0x154 */ u8 pad154[0x1BC - 0x154];
    /* 0x1BC */ u8 nGears;
} Eng;
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a))))

extern u16 D_800527E0[];

// Engine torque of e at revs rpm: a piecewise linear table e+0x3C with step e+0xB8 from e+0xB0
// Крутний момент двигуна e за обертами rpm: кусково-лінійна таблиця e+0x3C з кроком e+0xB8 від e+0xB0
static inline s32 Eng_TorqueInl(Eng* e, s32 rpm) {
    s32 d;
    s32 i;
    s32 f;
    s32 k;

    if (rpm >= e->rpmMax) {
        return 0;
    }
    d = rpm - e->rpmMin;
    if (d < 0x1999) {
        return e->tq[0];
    }
    i = d / e->rpmStep;
    f = FIX_DIV_SIGNED(d, e->rpmStep) - (i << 16);
    if (f < 0x41) {
        return e->tq[i];
    }
    k = e->tq[i + 1] - e->tq[i];
    if (k < 6) {
        return e->tq[i + 1];
    }
    return e->tq[i] + Fix_Mul64(f, k << 10) / 1024;
}

// Inlined Fix_ArcSin: a piecewise linear function over table D_800527E0
// Вбудована Fix_ArcSin: кусково-лінійна функція за таблицею D_800527E0

// 2026-12-13: the old measurement of 0 was false — the draft itself does not link (Fix_TblInl is defined in a disabled
// block of another draft); with the helper added — 812 differing (branch offsets and registers from the start)
// 2026-12-13 (g7b): 73 → 2 (with alignment). Shared function variables, as in the original: rp (the table and both gear
// attempts), t (v of the table and the lower gear's torque), gr (and gears ±1); `e->rpmMax <= 0x25C`; sw = 1 after the
// stores; i = 0 before rp; `-cl & x` for 0x2A8/0x2AC; the second condition `0x2A4 < tg` (the old draft had `>`, wrong
// semantics); in Fix_TblInl `+ 8` on a separate line. Remaining: in Fix_TblInl (x >> sh) + 8 in the original is a
// separate register (v0), ours a1 with the same pseudo; tried d/r/q variables, the expression on one line, a + … — 2–8
// 2026-12-13: старий результат 0 був хибним — сама чернетка не лінкується (Fix_TblInl визначено у вимкненому блоці
// іншої чернетки); з дописаним помічником — 812 розбіжних (зсуви переходів і регістри з початку)
// 2026-12-13 (g7b): 73 → 2 (з вирівнюванням). Спільні змінні функції, як в оригіналі: rp (таблиця й обидві спроби
// передачі), t (v таблиці й момент нижчої передачі), gr (і передачі ±1); `e->rpmMax <= 0x25C`; sw = 1 після записів;
// i = 0 перед rp; `-cl & x` для 0x2A8/0x2AC; друга умова `0x2A4 < tg` (у старій чернетці було `>`, хибна семантика);
// у Fix_TblInl `+ 8` окремим рядком. Лишилося: у Fix_TblInl (x >> sh) + 8 в оригіналі — окремий регістр (v0), у нас
// a1 тим самим pseudo; перевірено змінні d/r/q, вираз одним рядком, a + … — 2–8
void func_80079B20(u8* head, s32 dt) {
    u8* n;

    for (n = *(u8**)(head + 4); n != head; n = *(u8**)(n + 4)) {
        u8* r = (u8*)RACER_FROM_NODE(n);
        Eng* e = *(Eng**)(r + 0x22C);
        s32 gr = e->ratio[*(s8*)(r + 0x351)];
        s32 tq;
        s32 sw;
        s32 cl;
        s32 sl;
        s32 rp;
        s32 t;

        sl = 0;
        if (*(s32*)(r + 0x26C) != 0 || *(s32*)(r + 0x270) != 0) {
            sl = 1;
        }
        if (*(s32*)(r + 0x240) < 0x3333 && (*(u32*)(r + 0x230) & 0x42) == 0x42 && !(*(u32*)(r + 0x238) & 0x7FF) &&
            *(u32*)(*(u8**)(r + 0x354) + 0x25C) < 2 && !(*(u32*)(r + 0x234) & 0x40000) && !sl &&
            !(*(u32*)(r + 0x230) & 0x8000000)) {
            func_80075BE4(r, dt);
        } else {
            u32 f = *(u32*)(r + 0x234);

            if (f & 0x8000000) {
                f &= ~0x8000000;
                *(u32*)(r + 0x234) = f;
                if (!sl || *(s32*)(r + 0x268) >= 0) {
                    if (*(u32*)(r + 0x230) & 2) {
                        *(u32*)(r + 0x234) = f | 0x10000000;
                    }
                    *(s32*)(r + 0x2BC) = 0;
                    *(s32*)(r + 0x268) = 0;
                }
            } else {
                *(u32*)(r + 0x234) = f & ~0x8000000;
            }
        }
        if (!(*(u32*)(r + 0x234) & 0x8000000)) {
            u32 f = *(u32*)(r + 0x230);

            if (e->rpmMax <= *(s32*)(r + 0x25C)) {
                f |= 0x800000;
            }
            *(u32*)(r + 0x230) = f;
            if (f & 0x800000) {
                s32 st = (*(u32*)(r + 0x238) & 0x600) != 0;
                s32 m = 0;
                s32 a;
                s32 v;

                if (*(u32*)(r + 0x230) & 2) {
                    m = -1;
                }
                a = (*(u32*)(r + 0x230) & 0x40) ? -0x27100000 : -0x640000;
                v = *(s32*)(r + 0x25C) +
                    Fix_Mul64(SEL01(st, -0x27100000, a + (m & ((*(u32*)(r + 0x230) & 0x40) ? 0x4E200000 : 0x27740000))), dt);
                sw = 0;
                *(s32*)(r + 0x25C) = v;
                if (st) {
                    *(s32*)(r + 0x25C) = CLAMP_LOHI(v, e->rpmMin, e->rpmMax);
                } else if (v < e->rpmMax) {
                    *(s32*)(r + 0x25C) = e->rpmMax - 0x1999;
                    *(u32*)(r + 0x230) &= ~0x800000;
                    sw = 1;
                }
                *(s32*)(r + 0x240) = FIX_DIV_SIGNED(*(s32*)(r + 0x25C), gr);
            } else {
                if (*(u32*)(r + 0x230) & 2) {
                    if (*(s32*)(r + 0x240) < 0x3333) {
                        if (*(u32*)(r + 0x234) & 0x10000000) {
                            *(u32*)(r + 0x234) |= 1;
                        } else if (*(s32*)(r + 0x2FC) < 0) {
                            s32 i;

                            t = FIX_DIV_SIGNED(Fix_MulInl(-*(s32*)(r + 0x2FC), 0x11999), gr);
                            i = 0;
                            rp = e->rpmMin;
                            for (; i < 29; i++) {
                                if (t < e->tq[i]) {
                                    break;
                                }
                                rp += e->rpmStep;
                            }
                            if (i < 29) {
                                if (i == 0) {
                                    *(s32*)(r + 0x25C) = rp;
                                } else {
                                    *(s32*)(r + 0x25C) =
                                        rp - Fix_MulInl(FIX_DIV_SIGNED(e->tq[i] - t, e->tq[i] - e->tq[i - 1]),
                                                        e->rpmStep);
                                }
                            } else {
                                *(s32*)(r + 0x25C) = 0;
                            }
                            *(u32*)(r + 0x234) |= 1;
                        }
                    }
                } else {
                    *(u32*)(r + 0x234) &= ~0x10000000;
                }
                if (*(u32*)(r + 0x234) & 1) {
                    s32 sp = *(s32*)(r + 0x240);

                    if (!(sp < FIX_DIV_SIGNED(*(s32*)(r + 0x25C), gr) && (*(u32*)(r + 0x230) & 2))) {
                        *(u32*)(r + 0x234) &= ~0x10000001;
                    }
                } else {
                    *(s32*)(r + 0x25C) = Fix_MulInl(*(s32*)(r + 0x240), gr);
                }
                sw = 1;
            }
        } else {
            sw = 0;
        }
        tq = Fix_MulInl(gr, Eng_TorqueInl(e, *(s32*)(r + 0x25C)));
        if (sw) {
            if (*(s8*)(r + 0x351) > 0) {
                gr = e->ratio[*(s8*)(r + 0x351) - 1];
                rp = Fix_Mul64(*(s32*)(r + 0x240), gr);
                t = Fix_Mul64(gr, Eng_TorqueInl(e, rp));

                if (tq < t) {
                    *(s32*)(r + 0x25C) = rp;
                    *(s8*)(r + 0x351) -= 1;
                    tq = t;
                }
            }
            if (*(s8*)(r + 0x351) < e->nGears - 1) {
                gr = e->ratio[*(s8*)(r + 0x351) + 1];
                rp = Fix_MulInl(*(s32*)(r + 0x240), gr);
                t = Fix_MulInl(gr, Eng_TorqueInl(e, rp));

                if (tq < t && (*(u32*)(r + 0x230) & 2)) {
                    *(s32*)(r + 0x25C) = rp;
                    *(s8*)(r + 0x351) += 1;
                    tq = t;
                }
            }
        }
        *(s32*)(r + 0x250) = tq;
        if (*(u32*)(r + 0x234) & 0x200) {
            *(s32*)(r + 0x250) = Fix_Mul64(e->unk150, tq);
        }
        if (!(*(u32*)(r + 0x238) & 0x600)) {
            if (*(u32*)(r + 0x234) & 0x200000) {
                cl = 0;
                *(s32*)(r + 0x26C) = 0;
                *(s32*)(r + 0x270) = 0;
                *(u32*)(r + 0x234) &= ~0x4860;
                *(u32*)(r + 0x230) &= ~0x800;
            } else {
                if (*(s32*)(r + 0x270) != 0) {
                    s32 v = *(s32*)(r + 0x26C) + Fix_Mul64(*(s32*)(r + 0x270), dt);

                    cl = 0;
                    if ((v <= 0 && *(s32*)(r + 0x26C) > 0) || (v >= 0 && *(s32*)(r + 0x26C) < 0)) {
                        cl = 1;
                    }
                    cl &= *(s32*)(r + 0x268) != 0;
                    *(s32*)(r + 0x26C) = v;
                } else {
                    cl = 0;
                    if (*(s32*)(r + 0x268) != 0) {
                        cl = *(s32*)(r + 0x26C) == 0;
                    }
                }
                if (*(s32*)(r + 0x268) == 0 && *(s32*)(r + 0x26C) == 0) {
                    *(s32*)(r + 0x270) = 0;
                    *(u32*)(r + 0x234) &= ~0x800;
                }
            }
            if (*(s32*)(r + 0x26C) != 0 || *(s32*)(r + 0x270) != 0) {
                s32 v;

                if (*(s32*)(r + 0x270) != 0) {
                    *(s32*)(r + 0x278) += dt;
                    v = *(s32*)(r + 0x274) +
                        Fix_Mul64(*(s32*)(r + 0x278),
                                  *(s32*)(r + 0x26C) - Fix_Mul64(*(s32*)(r + 0x270), *(s32*)(r + 0x278)) / 2);
                } else {
                    v = *(s32*)(r + 0x268) + Fix_Mul64(*(s32*)(r + 0x26C), dt);
                }
                if ((v <= 0 && *(s32*)(r + 0x268) > 0) || (v >= 0 && *(s32*)(r + 0x268) < 0)) {
                    *(s32*)(r + 0x270) = 0;
                    *(s32*)(r + 0x26C) = 0;
                    *(s32*)(r + 0x268) = 0;
                    *(u32*)(r + 0x234) &= ~0x4060;
                    *(u32*)(r + 0x230) &= ~0x800;
                    Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), 0x36, 0);
                } else {
                    *(s32*)(r + 0x268) = v;
                }
                if (*(s32*)(r + 0x268) != 0) {
                    if ((*(s32*)(r + 0x268) ^ *(s32*)(r + 0x26C)) >= 0 && !(*(u32*)(r + 0x238) & 0xC)) {
                        if (*(s32*)(r + 0x270) == 0) {
                            *(s32*)(r + 0x26C) = -*(s32*)(r + 0x26C);
                        } else if ((*(s32*)(r + 0x270) ^ *(s32*)(r + 0x26C)) >= 0) {
                            *(s32*)(r + 0x270) = -*(s32*)(r + 0x270);
                        }
                    }
                }
            }
            if (*(s32*)(r + 0x268) != 0 && *(s32*)(r + 0x26C) < 0) {
                *(s32*)(r + 0x1E0) = *(s32*)(r + 0x240) - Fix_Mul64(*(s32*)(r + 0x26C), *(s32*)(r + 0x134));
            } else {
                *(s32*)(r + 0x1E0) = *(s32*)(r + 0x240);
            }
            if (*(u32*)(r + 0x234) & 0x40) {
                if (cl) {
                    if (*(s32*)(r + 0x240) >= 0xE4E3 && *(s32*)(r + 0x254) > 0) {
                        *(s32*)(r + 0x26C) = 0;
                        *(s32*)(r + 0x270) = 0;
                    } else {
                        s32 v = FIX_DIV_SIGNED(-0x80000, *(s32*)(r + 0x268));

                        *(s32*)(r + 0x270) = CLAMP_LOHI(v, -0x1F40000, 0x1F40000);
                        *(s32*)(r + 0x278) = 0;
                        *(s32*)(r + 0x274) = *(s32*)(r + 0x268);
                    }
                }
            } else if (*(u32*)(r + 0x234) & 0x20) {
                if (cl || (*(s32*)(r + 0x26C) >= 0 && (*(s32*)(r + 0x24C) == 0 || *(s32*)(r + 0x240) < 0x23C36))) {
                    s32 v = FIX_DIV_SIGNED(-0x20000, *(s32*)(r + 0x268));

                    *(s32*)(r + 0x270) = CLAMP_LOHI(v, -0x1F40000, 0x1F40000);
                    *(s32*)(r + 0x278) = 0;
                    *(s32*)(r + 0x26C) = 0;
                    *(s32*)(r + 0x274) = *(s32*)(r + 0x268);
                } else if (*(s32*)(r + 0x254) > 0) {
                    *(s32*)(r + 0x270) = 0;
                    *(s32*)(r + 0x26C) = -0x20000;
                }
            }
            if ((*(u32*)(r + 0x234) & 0x400) || ((*(u32*)(r + 0x238) & 0x7FF) && !(*(u32*)(r + 0x238) & 0x800))) {
                if (*(s32*)(r + 0x2AC) != 0) {
                    *(s32*)(r + 0x2A8) += Fix_Mul64(*(s32*)(r + 0x2AC), dt);
                    *(s32*)(r + 0x2D4) += dt;
                }
                if (*(s32*)(r + 0x2A8) != 0) {
                    s32 v;
                    s32 tg;

                    if (*(s32*)(r + 0x2AC) != 0) {
                        v = *(s32*)(r + 0x2B0) +
                            Fix_Mul64(*(s32*)(r + 0x2D4),
                                      *(s32*)(r + 0x2A8) - Fix_Mul64(*(s32*)(r + 0x2AC), *(s32*)(r + 0x2D4)) / 2);
                        if (*(u32*)(r + 0x238) & 0x20000) {
                            tg = -0x1921F;
                            if (*(s32*)(r + 0x28C) > 0) {
                                tg = 0x1921F;
                            }
                        } else {
                            tg = 0;
                        }
                    } else {
                        v = *(s32*)(r + 0x2A4) + Fix_Mul64(*(s32*)(r + 0x2A8), dt);
                        tg = *(s32*)(r + 0x2B0);
                    }
                    cl = 0;
                    if ((tg <= v && tg < *(s32*)(r + 0x2A4)) || (v <= tg && *(s32*)(r + 0x2A4) < tg)) {
                        cl = 1;
                    }
                    *(s32*)(r + 0x2A4) = SEL01(cl, tg, v);
                    *(s32*)(r + 0x2A8) = -cl & *(s32*)(r + 0x2A8);
                    *(s32*)(r + 0x2AC) = -cl & *(s32*)(r + 0x2AC);
                }
            }
            if (*(s8*)(r + 8) < 2) {
                s32 a = Fix_TblInl(*(s16*)(r + 0x212) << 4);

                *(s16*)(r + 0x34A) += Fix_MulInl(Fix_MulInl((a - *(s16*)(r + 0x34A)) << 16, 0x79999), dt) >> 16;
            }
        }
    }
}
#undef SEL01
