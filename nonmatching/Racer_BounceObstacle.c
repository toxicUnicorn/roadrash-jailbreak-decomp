// Racer_BounceObstacle (G): 126 structural differences (2026-10-29, from Ghidra). Remaining: computing x (bit 0x8000000
// from !busy and bit 4 — in the original sltiu/and/or without branches), angles 0x26C/0x270/0x2D8 (order of stores to
// memory), computing same for a hit on racer gRacerTbl, some of the `if (v < C) v = C` clamps (in the original `slt v,
// C; beqz`, ours `slt C-1, v; bnez` — the ternary `v > C ? v : C` gives the original's form).
// Racer_BounceObstacle (G): 126 структурних розбіжностей (2026-10-29, з Ghidra). Лишилось: обчислення x (біт 0x8000000
// з !busy і біта 4 — в оригіналі sltiu/and/or без переходів), кути 0x26C/0x270/0x2D8 (порядок збереження в пам'ять),
// розрахунок same для удару в гонщика gRacerTbl, частина обмежень `if (v < C) v = C` (в оригіналі `slt v, C; beqz`, у
// нас `slt C-1, v; bnez` — тернарний вираз `v > C ? v : C` дає форму оригіналу).
void Vec3S_AddScaled(s16* a, s16* b, s32 k, s32* out);

// GTE cross product: c = a × b
// Векторний добуток GTE: c = a × b
#define Op_Cross(a, b, c)    \
    {                        \
        gte_ldopv1SV(a);     \
        gte_ldopv2SV(b);     \
        gte_op12();          \
        gte_stsv(c);         \
    }

// Passes speed s and direction v to bike p (animClass (0x25C) < 2 — not yet airborne): 0x1E0, 0x1C8..0x1CC and bit
// 0x200000
// Передає швидкість s і напрям v мотоциклу p (animClass (0x25C) < 2 — ще не злетів): 0x1E0, 0x1C8..0x1CC і біт 0x200000
static inline void Bike_SetVel(u8* p, s32 s, s16* v) {
    if (*(u32*)(p + 0x25C) < 2) {
        *(s32*)(p + 0x1E0) = s;
        *(s16*)(p + 0x1C8) = v[0];
        *(s16*)(p + 0x1CA) = v[1];
        *(u32*)(p + 0x228) |= 0x200000;
        *(s16*)(p + 0x1CC) = v[2];
    }
}

// Bounce of racer r off obstacle o (normal n, direction of travel v, speed *spd; a — force along the normal, b — impact
// angle, c — angle limit, d — speed after the hit, e — angle addend, f — hit against a racer): in flight (bit 0x100)
// reflects v off n and halves 0x240; otherwise either "sticks" to the wall (0x1000 in 0x234, returns 0), or turns v
// along the wall (or back — turnaround 0x200), computes the speed, angles 0x26C/0x270/0x2D8 and rotation 0x1E8,
// 0x27C..0x284 for a sliding hit, and from bit 0x4000 — knockback 0x270/0x26C. At the end 0x334 = n
// Відскок гонщика r від перешкоди o (нормаль n, напрям руху v, швидкість *spd; a — сила вздовж нормалі, b — кут удару,
// c — межа кута, d — швидкість після удару, e — додаток до кута, f — удар об гонщика): у польоті (біт 0x100) відбиває v
// від n і зменшує 0x240 удвічі; інакше або «прилипає» до стіни (0x1000 у 0x234, повертає 0), або розвертає v уздовж
// стіни (або назад — розворот 0x200), рахує швидкість, кути 0x26C/0x270/0x2D8 і поворот 0x1E8, 0x27C..0x284 для удару з
// ковзанням, а з біта 0x4000 — відкидання 0x270/0x26C. Наприкінці 0x334 = n
s32 Racer_BounceObstacle(u8* r, s16* v, s32* spd, u8* o, s16* n, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f) {
    s32 w[3];
    s32 hit;
    u32 fl;
    s32 kind;
    u32 busy;
    u32 x;
    s32 s;
    s32 k;
    s32 t;
    s32 q;
    u32 ab;
    s32 res;
    s32 same;
    u8* p;

    if (*(s32*)(r + 0x16C) < 0) {
        fl = *(u32*)(r + 0x238) | 0x400000;
    } else {
        fl = *(u32*)(r + 0x238) & ~0x400000;
    }
    *(u32*)(r + 0x238) = fl;
    fl = *(u32*)(r + 0x238);
    kind = *(u16*)o >> 5;
    if (fl & 0x100) {
        if (*(s32*)(r + 0x240) < 0x4786C) {
            *(s32*)(r + 0x240) = 0;
        } else {
            Vec3S_AddScaled(v, n, Vec3_DotS(v, n) * -2, (s32*)(r + 0x1C8));
            v[0] = *(s32*)(r + 0x1C8) >> 4;
            v[1] = *(s32*)(r + 0x1CC) >> 4;
            v[2] = *(s32*)(r + 0x1D0) >> 4;
            Op_Cross(r + 0x20A, v, r + 0x32E);
            if (Vec3S_Normalize((s16*)(r + 0x32E)) == 0) {
                *(s16*)(r + 0x32E) = *(s16*)(r + 0x1B0);
                *(s16*)(r + 0x330) = *(s16*)(r + 0x1B2);
                *(s16*)(r + 0x332) = *(s16*)(r + 0x1B4);
            }
            Op_Cross(r + 0x32E, r + 0x20A, v);
            *spd = Fix_Mul64(0x8000, *(s32*)(r + 0x240));
            *(s32*)(r + 0x240) = *spd;
            Vec3_ScaleS(*spd, v, (s32*)(r + 0x1C8));
            *(s32*)(r + 0x2A4) = Fix_Atan2(Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x32E)),
                                           Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x1C2))) * 0x6488 >> 8;
        }
        *(u32*)(r + 0x238) &= ~0xF;
        k = 0;
        if (kind == 3 || kind == 5 || kind == 6) {
            k = 1;
        }
        res = 1;
        *(u32*)(r + 0x238) |= k << 13;
        goto end;
    }
    busy = (fl & 0x600) != 0;
    x = ((busy == 0) & (fl >> 4) & 1) << 27;
    s = *spd;
    *(u32*)(r + 0x238) = (fl & ~0x1010) | x;
    s = *(s32*)(r + 0x240) + (-busy & (s - *(s32*)(r + 0x240)));
    if (!busy && s < 0x4786C && ((fl & 2) || ((*(u32*)(r + 0x234) & 0x4000) && *spd > d))) {
        *(u32*)(r + 0x238) &= ~3;
        *(s32*)(r + 0x2D8) = 0;
        if (!(*(u32*)(r + 0x230) & 0x300)) {
            s = 0;
        }
        k = 0;
        *(u32*)(r + 0x234) = (*(u32*)(r + 0x234) & ~0x4000) | 0x1000;
        if ((kind != 0 || !(*(u32*)((u8*)gRacerTbl + *(u16*)o * 0x448 + 0x230) & 0x2000)) &&
            (*(u32*)(r + 0x230) & 0x8002000) == 0x8000000) {
            k = 1;
        }
        res = 0;
        *(u32*)(r + 0x230) |= -k & 0x6000;
    } else {
        if (*(u32*)(r + 0x234) & 0x4000) {
            s = d;
            if (d < 0x10000) {
                s = 0x10000;
            }
            if (busy || *(s32*)(r + 0x268) == 0) {
                if (s > 0xA0000) {
                    t = 0x38000;
                } else {
                    t = Fix_Mul64(-0x28000, s > 0 ? Fix_Div(s, 0xA0000) : -Fix_Div(-s, 0xA0000)) + 0x60000;
                }
                *(s32*)(r + 0x270) = Fix_Mul64(0x40000, t);
                *(s32*)(r + 0x278) = 0;
                *(s32*)(r + 0x26C) = -0x20000;
                *(s32*)(r + 0x274) = *(s32*)(r + 0x268);
                if (*spd < d) {
                    *(s32*)(r + 0x270) = -*(s32*)(r + 0x270);
                    *(s32*)(r + 0x26C) = -*(s32*)(r + 0x26C);
                }
            }
        } else {
            ab = ABS(b);
            Bike_SetVel(*(u8**)(r + 0x354), s, v);
            if (*(u8*)(*(u8**)(r + 0x354) + 0x23C) & 0x10) {
                Bike_SetVel(*(u8**)(*(u8**)(r + 0x358) + 0x354), s, v);
            }
            *(s16*)(r + 0x328) = v[0];
            *(s16*)(r + 0x32A) = v[1];
            *(s16*)(r + 0x32C) = v[2];
            hit = *(u32*)(r + 0x238) & 1;
            if (!busy) {
                if (f == 0 && (*(u32*)(r + 0x238) & 0xC) == 4 &&
                    (*(s32*)(r + 0x268) >= 0x4306 || (b >= 0xDF66 && *(s32*)(r + 0x2A4) < -0x860A) ||
                     (b <= -0xDF66 && *(s32*)(r + 0x2A4) > 0x860A))) {
                    *(s32*)(r + 0x1E8) = -0x80000;
                    s = 0x50000;
                    *(s16*)(r + 0x31E) = 0;
                    *(s32*)(r + 0x2D8) = 0;
                    *(u32*)(r + 0x238) = (*(u32*)(r + 0x238) & 0xFFF00600) | 0x200;
                    *(s16*)(r + 0x320) = -*(s16*)(r + 0x1C2);
                    *(s16*)(r + 0x31C) = *(s16*)(r + 0x1C6);
                    Vec3S_AddScaled(v, n, Vec3_DotS(v, n) * -2, w);
                    *spd = 0x50000;
                    goto setv;
                }
            } else if (*(u32*)(r + 0x238) & 4) {
                w[0] = v[0] * -16;
                w[1] = v[1] * -16;
                w[2] = v[2] * -16;
                goto side;
            }
            if (n[2] * v[0] - n[0] * v[2] > 0) {
                w[0] = n[2] * 16;
                w[2] = n[0] * -16;
            } else {
                w[0] = n[2] * -16;
                w[2] = n[0] << 4;
            }
            k = 0;
            if (busy) {
                k = v[1] > 0;
            }
            w[1] = -k & (v[1] << 4);
        side:
            if (b < 0) {
                *(u32*)(r + 0x238) |= 0x100000;
            } else {
                *(u32*)(r + 0x238) &= ~0x100000;
            }
        setv:
            v[0] = w[0] >> 4;
            v[1] = w[1] >> 4;
            v[2] = w[2] >> 4;
            if (!busy) {
                Op_Cross(r + 0x20A, v, r + 0x32E);
                if (Vec3S_Normalize((s16*)(r + 0x32E)) == 0) {
                    *(s16*)(r + 0x32E) = *(s16*)(r + 0x1B0);
                    *(s16*)(r + 0x330) = *(s16*)(r + 0x1B2);
                    *(s16*)(r + 0x332) = *(s16*)(r + 0x1B4);
                }
                Op_Cross(r + 0x32E, r + 0x20A, v);
            }
            *(u8**)(r + 0x33C) = o;
            if (!(*(u32*)(r + 0x238) & 0x200)) {
                if (hit) {
                    t = Fix_Mul64(-0x51F, FIX_DIV_SIGNED((s32)ab, c));
                    s = Fix_Mul64(t + 0xFEB8, s);
                    t = CLAMP_LOHI(s, 0x20000, 0xA0000);
                    *(s32*)(r + 0x2D8) = RECIP_SIGNED(t);
                    *(s32*)(r + 0x1E8) = Fix_Mul64(b > 0 ? b + e : b - e, t);
                    if (kind == 8 || (kind == 6 && *(s32*)(o + 0x84) > 0x10000 && *(s32*)(o + 0x88) > 0x10000 &&
                                      *(s32*)(o + 0x8C) > 0x10000)) {
                        if ((*(s32*)(r + 0x1E8) ^ *(s32*)(r + 0x27C)) >= 0) {
                            *(s32*)(r + 0x280) = 0;
                        } else {
                            *(s32*)(r + 0x284) = 0;
                            q = Fix_Mul64(ABS(*(s32*)(r + 0x27C)), t);
                            *(s32*)(r + 0x280) = q;
                            q = q > 0x10000 ? q : 0x10000;
                            *(s32*)(r + 0x280) = q;
                            *(s32*)(r + 0x280) = *(s32*)(r + 0x27C) < 0 ? q : -q;
                        }
                    } else {
                        same = 0;
                        if (kind == 0 && (*(u32*)((u8*)gRacerTbl + *(u16*)o * 0x448 + 0x238) & 1) &&
                            (*(s32*)(r + 0x27C) ^ *(s32*)(r + 0x1E8)) < 0) {
                            same = (*(s32*)(r + 0x27C) ^ *(s32*)((u8*)gRacerTbl + *(u16*)o * 0x448 + 0x27C)) < 0;
                        }
                        q = 0x2CAE;
                        if ((s32)ab < 0x4305) {
                            q = 0x1657;
                        }
                        if ((s32)ab > 0x860A) {
                            q += 0x1657;
                        }
                        if (*(s32*)(r + 0x1E8) < 0) {
                            q = -q;
                        }
                        *(s32*)(r + 0x284) = *(s32*)(r + 0x27C) + q;
                        k = 0;
                        if (!same || (*(s32*)(r + 0x284) ^ *(s32*)(r + 0x27C)) < 0) {
                            k = 1;
                        }
                        *(s32*)(r + 0x284) &= -k;
                        q = *(s32*)(*(u8**)(r + 0x22C) + 0xE4);
                        *(s32*)(r + 0x284) = CLAMP_LOHI(*(s32*)(r + 0x284), -q, q);
                        q = Fix_Mul64(ABS(*(s32*)(r + 0x284)) - ABS(*(s32*)(r + 0x27C)), t);
                        *(s32*)(r + 0x280) = q;
                        q = ABS(q);
                        q = q > 0x10000 ? q : 0x10000;
                        *(s32*)(r + 0x280) = q;
                        *(s32*)(r + 0x280) = *(s32*)(r + 0x27C) < *(s32*)(r + 0x284) ? q : -q;
                    }
                } else {
                    t = FIX_DIV_SIGNED(0x1921F - (s32)ab, 0x1921F - c);
                    s = Fix_Mul64(Fix_Mul64(0x1999, t), s);
                    if (busy) {
                        s = s > 0x30000 ? s : 0x30000;
                    }
                    k = *(s32*)(r + 0x268);
                    if (k > 0) {
                        k = 0;
                    }
                    *(s32*)(r + 0x268) = k;
                    k = -*spd / 2;
                    *(s32*)(r + 0x26C) = k;
                    if (*(u32*)(r + 0x238) & 8) {
                        *(s32*)(r + 0x2D8) = -FIX_DIV_SIGNED(ABS(*(s32*)(r + 0x268)) + 0xDF66, k);
                        *(s32*)(r + 0x270) = 0;
                    } else {
                        *(s32*)(r + 0x26C) = CLAMP_LOHI(k, -0x140000, -0x40000);
                        *(s32*)(r + 0x270) = ABS(*(s32*)(r + 0x268)) + 0xB2B8;
                        if (!(*(u32*)(r + 0x238) & 4)) {
                            *(s32*)(r + 0x270) = -Fix_Mul64(CLAMP_LOHI(a, -0x10000, 0), *(s32*)(r + 0x270));
                        }
                        k = *(s32*)(r + 0x270);
                        k = k > 0x2CAE ? k : 0x2CAE;
                        *(s32*)(r + 0x270) = k;
                        *(s32*)(r + 0x2D8) = -FIX_DIV_SIGNED(k * 2, *(s32*)(r + 0x26C));
                        *(s32*)(r + 0x270) = -FIX_DIV_SIGNED(*(s32*)(r + 0x26C), *(s32*)(r + 0x2D8));
                        *(s32*)(r + 0x278) = 0;
                        *(s32*)(r + 0x274) = *(s32*)(r + 0x268);
                        *(s32*)(r + 0x2D8) <<= 1;
                        if (*(u32*)(r + 0x238) & 2) {
                            if (kind == 3) {
                                x = *(u32*)(o + 0x1E0);
                            } else if (kind < 3 || kind > 6) {
                                goto turn;
                            } else {
                                x = kind < 5;
                            }
                            if (x == 0) {
                                s = 0;
                            }
                        }
                    }
                turn:
                    if (*(s32*)(r + 0x2D8) > 0) {
                        k = Fix_Div(0x477, *(s32*)(r + 0x2D8));
                    } else {
                        k = -Fix_Div(0x477, -*(s32*)(r + 0x2D8));
                    }
                    *(s32*)(r + 0x1E8) = k;
                    if (b < 0) {
                        k = -k;
                    }
                    *(s32*)(r + 0x1E8) = k;
                    if (*(u32*)(r + 0x238) & 0xC) {
                        k <<= 2;
                    }
                    *(s32*)(r + 0x1E8) = k;
                }
            }
        }
        res = 1;
    }
    if (busy) {
        *spd = s;
        Vec3_ScaleS(s, v, (s32*)(r + 0x1C8));
    } else {
        *(s32*)(r + 0x240) = s;
    }
end:
    *(s16*)(r + 0x334) = n[0];
    *(s16*)(r + 0x336) = n[1];
    *(s16*)(r + 0x338) = n[2];
    return res;
}
#undef Op_Cross
