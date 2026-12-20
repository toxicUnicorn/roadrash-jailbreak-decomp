// Draft (solo, 2026-10-29): 81 structural of 859 (was 120; the fl1 branch from Racer_Steer first; 0x294 and 0x2A8 via
// inline Fix_SDivInl). Walking the racer list via node 0x440, the bike state machine (flags 0x238): landing, turnaround
// 0x294/0x2A4, crash with a random direction. The second direction adjustment is the inlined func_8007E868 (Dir_SetYInl
// from Racer_CheckTakeoff). The loop via goto: with for/while GCC hoists the constant 0x10000 out of the loop into s8, while
// the original loads it afresh for every use (t1/t2). Remaining: the lower clamp (original — slt t, C; beqz; ours —
// combine gives C-1 < t), w ± 0x8E, the load order in the first adjustment, the FIX_DIV_SIGNED divisors in the
// turnaround.
// Чернетка (соло, 2026-10-29): 81 структурна з 859 (було 120; гілка fl1 з Racer_Steer — перша; 0x294 і 0x2A8 — через
// inline Fix_SDivInl). Обхід списку гонщиків через вузол 0x440, автомат стану мотоцикла (прапорці 0x238): приземлення,
// розворот 0x294/0x2A4, аварія з випадковим напрямком. Друга підгонка напрямку — вбудована func_8007E868 (Dir_SetYInl з
// Racer_CheckTakeoff). Цикл через goto: з for/while GCC виносить константу 0x10000 з циклу в s8, а в оригіналі її беруть
// заново на кожне використання (t1/t2). Лишилося: обмеження знизу (оригінал — slt t, C; beqz; у нас combine дає C-1 <
// t), w ± 0x8E, порядок завантажень у першій підгонці, дільники FIX_DIV_SIGNED у розвороті.
// b if c (0 or 1), otherwise a — branchless (a is computed twice)
// b, якщо c (0 чи 1), інакше a — без розгалужень (a обчислюється двічі)
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a))))


// Sets v[1] = y, at least -a/b when a < b, and rescales v[0], v[2] to unit length (inlined func_8007E868)
// Задає v[1] = y, не менше за -a/b при a < b, і перемасштабовує v[0], v[2] до одиничної довжини (вбудована
// func_8007E868)


void Racers_StepAirList(u8* head) {
    u8* n;

    n = *(u8**)(head + 4);
    if (n == head) {
        return;
    }
top: {
        u8* r = (u8*)RACER_FROM_NODE(n);
        u8* m = *(u8**)(r + 0x354);
        u32 f = *(u32*)(r + 0x238);
        s32 sel;
        s32 fl1;
        s32 e;
        s16* v;

        if (ABS(*(s32*)(r + 0x16C)) >= 3) {
            f ^= 0x400000;
        }
        *(u32*)(r + 0x238) = f;
        if (f & 0x10) {
            if (*(s32*)(r + 0x2A4) == 0) {
                s32 c;

                *(u32*)(r + 0x238) = f & ~0x10;
                c = 0;
                if (*(u32*)(m + 0x25C) < 2 || (*(s32*)(r + 0x358) != 0 && *(s32*)(r + 0x440) != 0)) {
                    c = 1;
                }
                *(u32*)(r + 0x238) |= (-c & 0x7FFF780) + 0x880;
            }
            goto next;
        }
        if (!(f & 0xF)) {
            goto next;
        }
        e = 0;
        *(s32*)(r + 0x254) = 0;
        *(s32*)(r + 0x24C) = 0;
        sel = (*(u32*)(r + 0x238) & 0x600) != 0;
        *(u32*)(r + 0x230) &= 0xF8000000;
        fl1 = *(u32*)(r + 0x238) & 1;
        if (*(s32*)(r + 0x2D4) < *(s32*)(r + 0x2D8)) {
            e = *(s32*)(r + 0x1E8);
        }
        *(s32*)(r + 0x1E8) = e;
        v = (s16*)SEL01(sel, (s32)(r + 0x210), (s32)(r + 0x1BC));
        if (fl1 && ((*(u32*)(r + 0x238) & 0x2000) || Vec3_DotS((s16*)(r + 0x334), v) >= 0)) {
            if (sel) {
                s32 px = v[0] << 4;
                s32 pz = v[2] << 4;
                s32 py = *(s16*)(r + 0x1C4) << 4;
                s32 q = Fix_Mul64(px, px) + Fix_Mul64(pz, pz);

                if (q < 6) {
                    px = 0;
                    pz = 0x28F;
                    q = 6;
                }
                py = SquareRoot12(FIX_DIV_SIGNED(0x10000 - Fix_Mul64(py, py), q)) << 2;
                *(s16*)(r + 0x1C2) = Fix_Mul64(py, px) >> 4;
                *(s16*)(r + 0x1C6) = Fix_Mul64(py, pz) >> 4;
                Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
            } else {
                *(s16*)(r + 0x1C2) = v[0];
                *(s16*)(r + 0x1C4) = v[1];
                *(s16*)(r + 0x1C6) = v[2];
                *(s16*)(r + 0x32E) = *(s16*)(r + 0x204);
                *(s16*)(r + 0x330) = *(s16*)(r + 0x206);
                *(s16*)(r + 0x332) = *(s16*)(r + 0x208);
            }
            *(u32*)(r + 0x238) |= 0x2000;
        }
        if ((*(u32*)(r + 0x238) & 8) || ((*(u32*)(r + 0x238) & 4) && *(u32*)(m + 0x25C) < 2)) {
            if (*(u32*)(m + 0x25C) < 2) {
                s32 t = *(s32*)(r + 0x268);

                if (t < -0xB2B8) {
                    t = -0xB2B8;
                }
                *(s32*)(r + 0x268) = t;
                if ((!sel && t < 0) || *(s32*)(r + 0x2D8) < *(s32*)(r + 0x2D4)) {
                    u32 u = *(u32*)(m + 0x228);

                    if (*(u32*)(m + 0x25C) < 2) {
                        u |= 0x8000;
                    }
                    *(u32*)(m + 0x228) = u;
                    if ((*(u8**)(r + 0x354))[0x23C] & 0x10) {
                        u8* b = *(u8**)(*(u8**)(r + 0x358) + 0x354);

                        if (*(u32*)(b + 0x25C) < 2) {
                            *(u32*)(b + 0x228) |= 0x8000;
                        }
                    }
                }
            }
            if ((!(*(u32*)(r + 0x238) & 8) && (!sel || !(*(u32*)(r + 0x238) & 4)))
                || ((sel || *(s32*)(r + 0x268) >= -0xDF66) && *(s32*)(r + 0x2D4) <= *(s32*)(r + 0x2D8))) {
                goto next;
            }
            if (sel) {
                if (*(u32*)(r + 0x238) & 4) {
                    s32 t = *(s32*)(r + 0x1E0);

                    t = t < 0x20000 ? 0x20000 : t;
                    *(s32*)(r + 0x1E8) = t;
                    *(s16*)(r + 0x31C) = *(s16*)(r + 0x204);
                    *(s16*)(r + 0x31E) = *(s16*)(r + 0x206);
                    *(s16*)(r + 0x320) = *(s16*)(r + 0x208);
                    goto done;
                }
            } else {
                Vec3_AddScaledS((s32*)(r + 0x1F8), (s16*)(r + 0x20A), *(s32*)(r + 0x134) * -2, (s32*)(r + 0xB8));
                Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x210), *(s32*)(r + 0x134), (s32*)(r + 0xB8));
            }
            {
                s32 t;
                s16 w;
                s16 a;
                s32 k;

                t = Fix_Mul64(0xE666, *(s32*)(m + 0x1E0));
                *(s32*)(r + 0x1E0) = t;
                t = t < 0xA0000 ? 0xA0000 : t;
                *(s32*)(r + 0x1E0) = t;
                w = Rand_Next() % 0x11C - 0x8E;
                a = w > 0 ? w + 0x8E : w - 0x8E;
                *(s16*)(r + 0x1C4) = *(s16*)(r + 0x32A);
                *(s16*)(r + 0x1C2) = *(s16*)(r + 0x328) + (a * *(s16*)(r + 0x32C) >> 12);
                *(s16*)(r + 0x1C6) = *(s16*)(r + 0x32C) - (a * *(s16*)(r + 0x328) >> 12);
                t = Fix_ArcSin(*(s16*)(r + 0x1C4) << 4);
                k = *(s32*)(r + 0x1E0);
                Dir_SetYInl((s16*)(r + 0x1C2), k, ((u16*)gSinCosTbl)[((0x4E3 - t) & 0xFFF) * 2 + 1], 0x8DC28);
                t = *(s32*)(r + 0x1E0);
                if (t > 0xA0000) {
                    t = 0xA0000;
                }
                *(s32*)(r + 0x1E8) = t;
                w = Rand_Next() % 0x2CA - 0x165;
                *(s16*)(r + 0x31C) = *(s16*)(r + 0x1C6) + (w * *(s16*)(r + 0x1C2) >> 12);
                t = Rand_Next();
                *(s32*)(r + 0x2D8) = 0;
                *(s16*)(r + 0x31E) = (u32)t % 0x2CA - 0x165;
                *(s16*)(r + 0x320) = (w * *(s16*)(r + 0x1C6) >> 12) - *(s16*)(r + 0x1C2);
                Vec3S_Normalize((s16*)(r + 0x31C));
            }
        done:
            *(u32*)(r + 0x238) = (*(u32*)(r + 0x238) & 0xFFF00200) | 0x40A00;
            if (*(u8**)(r + 0x358) != NULL && *(s32*)(r + 0x440) != 0) {
                *(u32*)(*(u8**)(r + 0x358) + 0x238) |= 0x40000;
            }
            {
                s32 t = *(s32*)(r + 0x268);

                if (t < -0xDF66) {
                    t = -0xDF66;
                }
                *(s32*)(r + 0x268) = t;
            }
        } else {
            if (!fl1) {
                if (!sel && *(s32*)(r + 0x26C) < 0 && *(s32*)(r + 0x268) <= 0) {
                    goto next;
                }
                if (!sel && *(u32*)(m + 0x25C) >= 2 && ABS(*(s32*)(r + 0x28C)) != 0x1921F) {
                    s32 t;
                    s32 k;
                    s32 d;
                    s32 q;

                    if (*(s32*)(r + 0x294) != 0 || (*(u32*)(r + 0x238) & 0x4000)) {
                        goto next;
                    }
                    t = *(s32*)(r + 0x26C);
                    k = 0x8000;
                    if (t > 0x41) {
                        k = -FIX_DIV_SIGNED(*(s32*)(r + 0x270), t);
                    }
                    if (k < 0x8000) {
                        k = 0x8000;
                    }
                    t = -0x1921F;
                    if (*(s32*)(r + 0x28C) > 0) {
                        t = 0x1921F;
                    }
                    *(s32*)(r + 0x294) = t;
                    if (*(s32*)(r + 0x358) != 0 && *(s32*)(r + 0x440) != 0) {
                        *(s32*)(r + 0x294) = -0x1921F;
                    }
                    d = *(s32*)(r + 0x294) - *(s32*)(r + 0x28C);
                    *(s32*)(r + 0x294) = Fix_SDivInl(d * 2, k);
                    *(s32*)(r + 0x290) = 0;
                    *(s32*)(r + 0x240) = 0;
                    *(s32*)(r + 0x1E8) = 0;
                    t = *(s32*)(r + 0x2D8) - *(s32*)(r + 0x2D4);
                    *(s32*)(r + 0x2D8) = t;
                    *(s32*)(r + 0x298) = *(s32*)(r + 0x28C);
                    if (t < 0) {
                        t = 0;
                    }
                    *(s32*)(r + 0x2D8) = t;
                    *(s32*)(r + 0x2D4) = 0;
                    *(s32*)(r + 0x2B0) = 0;
                    q = Fix_Atan2(Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x32E)),
                                  Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x1C2)));
                    q = q * 0x6488 >> 8;
                    *(s32*)(r + 0x2A4) = q;
                    *(s32*)(r + 0x2A8) = -Fix_SDivInl(q, k);
                    *(u32*)(r + 0x238) |= 0x4000;
                    goto next;
                }
            }
            if (*(s32*)(r + 0x2D8) <= *(s32*)(r + 0x2D4) && (fl1 || sel || *(s32*)(r + 0x268) >= 0)) {
                u32 mk = -fl1;
                u32 u;

                *(s32*)(r + 0x26C) &= mk;
                *(s32*)(r + 0x2B0) = 0;
                *(s32*)(r + 0x2A4) = 0;
                *(s32*)(r + 0x270) &= mk;
                *(s32*)(r + 0x268) &= mk;
                if (fl1) {
                    s32 c;

                    Racer_Steer(r);
                    c = 0;
                    if (*(u32*)(m + 0x25C) >= 2) {
                        c = *(s32*)(r + 0x358) == 0;
                    }
                    *(u32*)(r + 0x238) |= -c & 0x880;
                } else {
                    s32 g = 0;

                    *(s32*)(r + 0x1E8) = 0;
                    if (*(u32*)(r + 0x230) & 0x300) {
                        g = 0x1C9C4;
                    }
                    *(s32*)(r + 0x240) = g;
                    *(s16*)(r + 0x1C2) = *(s16*)(r + 0x210);
                    *(s16*)(r + 0x1C4) = *(s16*)(r + 0x212);
                    *(s16*)(r + 0x1C6) = *(s16*)(r + 0x214);
                    *(s16*)(r + 0x32E) = *(s16*)(r + 0x204);
                    *(s16*)(r + 0x330) = *(s16*)(r + 0x206);
                    *(s16*)(r + 0x332) = *(s16*)(r + 0x208);
                    if (*(u32*)(m + 0x25C) < 2) {
                        u = *(u32*)(r + 0x230);
                        if ((u & 0x8002000) == 0x8000000) {
                            u |= 0x6000;
                        }
                        *(u32*)(r + 0x230) = u;
                    } else {
                        u = GetRCnt(0xF2000002);
                        Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), ((s32)((u & 0xFF) * 5) >> 8) + 0x32, 0);
                        *(u32*)(r + 0x238) |= 0x900;
                    }
                }
                u = *(u32*)(r + 0x230);
                if (*(u32*)(m + 0x25C) < 2) {
                    u |= 0x10080;
                }
                *(u32*)(r + 0x230) = u;
                u = *(u32*)(r + 0x238);
                *(u32*)(r + 0x238) = u & 0xFFFF9FF0;
                if (!(u & 0x600)) {
                    *(u32*)(r + 0x238) = (u & 0xFFFF9FF0) | 0x8000000;
                }
                *(s32*)(r + 0x33C) = 0;
            }
        }
    }
next:
    n = *(u8**)(n + 4);
    if (n != head) {
        goto top;
    }
}
#undef SEL01
