// Props_Step (G): 115 structural differences (2026-10-29, from Ghidra). Prototype `void Props_Step(s32 dt);`. Local
// arrays in the frame are aligned to 8 bytes (d 0x18, m 0x28, w 0x40, ang 0x50, q 0x58), so m is `s16[3][3]`, not Mat.
// Remaining: the sign check of angle 0x21C, the order of the bit 0x20 checks after Vec3_DotS, linear quaternion
// interpolation (in the original `>> 14` is separate from the clamp to s16), the basis addresses 0x230/0x1B0 for
// gte_ldclmv.
// Props_Step (G): 115 структурних розбіжностей (2026-10-29, з Ghidra). Прототип `void Props_Step(s32 dt);`. Локальні
// масиви в кадрі вирівняно на 8 байтів (d 0x18, m 0x28, w 0x40, ang 0x50, q 0x58), тому m — `s16[3][3]`, а не Mat.
// Лишилось: перевірка знака кута 0x21C, порядок перевірок біта 0x20 після Vec3_DotS, лінійна інтерполяція кватерніона
// (в оригіналі `>> 14` окремо від обрізання до s16), адреси базисів 0x230/0x1B0 для gte_ldclmv.
void Prop_BasisFromFrame(u8* r);

// GTE cross product: c = a × b (OP with the first vector as the "matrix")
// Векторний добуток GTE: c = a × b (OP з першим вектором як «матрицею»)
#define Op_Cross(a, b, c)    \
    {                        \
        gte_ldopv1SV(a);     \
        gte_ldopv2SV(b);     \
        gte_op12();          \
        gte_stsv(c);         \
    }

// Quaternion component i between 0x230 (current) and 0x23C (target) with weight h / 0x4000 (bit 0x40 — opposite way)
// Компонента i кватерніона між 0x230 (поточний) і 0x23C (цільовий) з вагою h / 0x4000 (біт 0x40 — у протилежний бік)
#define Q_LERP(e, h, i)                                                                     \
    ((s16)((0x4000 - (h)) * *(s16*)((e) + 0x230 + (i) * 2) >> 14) +                         \
     (s16)(((*(u32*)((e) + 0x250) & 0x40) ? -(h) : (h)) * *(s16*)((e) + 0x23C + (i) * 2) >> 14))

// Rotation and movement step for the gRacerList[4] list (crates, barrels, etc.): after a collision (bit 0x100) — point
// 0x244 and Prop_SnapToGround; at start (bit 1) — basis 0x230/0x236/0x23C from direction 0x1BC and normal 0x1B6, angles
// 0x21C/0x224.
// Without bit 2: either braking and sliding along the normal (Vec3S_Combine / Vec3_Combine, Prop_BasisFromFrame), or
// (bit 0x200) quaternion rotation towards 0x23C by 0x1E4. With bit 2 — free rotation: angles 0x21C/0x224 with speeds
// 0x220/0x228, tipping onto normal 0x20A (bit 0x20), angle 0x22C; basis 0x1B0 = RotMatrix(angles) × 0x230, gravity
// 0x9D087. At the end, heading 0x124 and its cosine/sine 0x128/0x12C
// Крок обертання й руху для списку gRacerList[4] (ящики, бочки тощо): після зіткнення (біт 0x100) — точка 0x244 і
// Prop_SnapToGround; на старті (біт 1) — базис 0x230/0x236/0x23C з напрямку 0x1BC і нормалі 0x1B6, кути 0x21C/0x224.
// Без біта 2: або гальмування й ковзання по нормалі (Vec3S_Combine / Vec3_Combine, Prop_BasisFromFrame), або (біт
// 0x200) поворот кватерніоном до 0x23C за 0x1E4. З бітом 2 — вільне обертання: кути 0x21C/0x224 зі швидкостями
// 0x220/0x228, перекидання на нормаль 0x20A (біт 0x20), кут 0x22C; базис 0x1B0 = RotMatrix(кутів) × 0x230, гравітація
// 0x9D087. Наприкінці курс 0x124 і його косинус/синус 0x128/0x12C
void Props_Step(s32 dt) {
    s32 d[3];
    s16 m[3][3];
    s32 w[3];
    s16 ang[3];
    s16 q[4];
    RacerList* l = &gRacerList[4];
    s32 n = *l->lastIndex;
    u8* e = (u8*)l->first;
    s16* tbl = (s16*)gSinCosTbl;
    s32 k;
    s32 t;
    s32 a;
    u32 f;
    u32 msk;
    u32 neg;
    s32 z;
    s32 u;
    s16 h;

    for (; n >= 0; n--) {
        if (*(u16*)(e + 0xAC) != 0) {
            if (*(u32*)(e + 0x250) & 0x100) {
                Vec3_AddScaledS((s32*)(e + 0xB8), (s16*)(e + 0x1B6), -(*(s32*)(e + 0x138) >> 1), (s32*)(e + 0x244));
                func_80037450((Unk36614*)e);
                Prop_SnapToGround(e);
                if (!(*(u32*)(e + 0x250) & 2)) {
                    if (*(u32*)(e + 0x250) & 4) {
                        Vec3_AddScaledS((s32*)(e + 0x1F8), (s16*)(e + 0x20A), -*(s32*)(e + 0x134), (s32*)(e + 0xB8));
                    } else {
                        *(s32*)(e + 0xB8) = *(s32*)(e + 0x1F8);
                        *(s32*)(e + 0xBC) = *(s32*)(e + 0x1FC);
                        *(s32*)(e + 0xC0) = *(s32*)(e + 0x200);
                    }
                }
                *(u32*)(e + 0x250) &= ~0x100;
            }
            if (*(u32*)(e + 0x250) & 1) {
                k = Vec3_DotS((s16*)(e + 0x1BC), (s16*)(e + 0x230));
                if (ABS(k) >= 0xF0A4) {
                    *(s16*)(e + 0x236) = *(s16*)(e + 0x1B6);
                    *(s16*)(e + 0x238) = *(s16*)(e + 0x1B8);
                    *(s16*)(e + 0x23A) = *(s16*)(e + 0x1BA);
                } else {
                    Op_Cross(e + 0x1BC, e + 0x230, e + 0x236);
                    Vec3S_Normalize((s16*)(e + 0x236));
                }
                Op_Cross(e + 0x230, e + 0x236, e + 0x23C);
                *(s32*)(e + 0x21C) = Fix_ArcSin(k) * 0x6488 >> 8;
                *(s32*)(e + 0x22C) = 0;
                *(s16*)(e + 0x210) = *(s16*)(e + 0x23C);
                *(s16*)(e + 0x212) = *(s16*)(e + 0x23E);
                *(s16*)(e + 0x214) = *(s16*)(e + 0x240);
                *(s16*)(e + 0x204) = *(s16*)(e + 0x236);
                *(s16*)(e + 0x206) = *(s16*)(e + 0x238);
                *(s16*)(e + 0x208) = *(s16*)(e + 0x23A);
                *(s32*)(e + 0x224) = (0x400 - Fix_ArcSin(Vec3_DotS((s16*)(e + 0x1B6), (s16*)(e + 0x236)))) * 0x6488 >> 8;
                Vec3_ScaleS(*(s32*)(e + 0x1E0), (s16*)(e + 0x1C2), (s32*)(e + 0x1C8));
                Vec3_AddScaledS((s32*)(e + 0xB8), (s16*)(e + 0x1B6), -(*(s32*)(e + 0x138) >> 1), (s32*)(e + 0x244));
                *(u32*)(e + 0x250) = (*(u32*)(e + 0x250) & ~0x21) | 4;
            }
            f = *(u32*)(e + 0x250);
            if (f & 2) {
                if (f & 8) {
                    if (*(s32*)(e + 0x220) != 0) {
                        a = *(s32*)(e + 0x21C);
                        t = a + Fix_Mul64(*(s32*)(e + 0x220), dt);
                        if ((t > 0 && a > 0) || (t < 0 && a < 0)) {
                            *(s32*)(e + 0x21C) = t;
                        } else {
                            *(s32*)(e + 0x21C) = 0;
                            *(s32*)(e + 0x220) = 0;
                        }
                    }
                    z = 1;
                    k = Vec3_DotS((s16*)(e + 0x236), (s16*)(e + 0x20A));
                    if ((*(u32*)(e + 0x250) & 0x40) ? k >= 0 : k <= 0) {
                        if (!(*(u32*)(e + 0x250) & 0x20)) {
                            *(u32*)(e + 0x250) |= 0x20;
                            if (*(s32*)(e + 0xB4) != 2) {
                                *(s32*)(e + 0x1E8) = 0;
                            }
                            *(s32*)(e + 0x22C) = 0;
                        }
                    }
                    if (*(u32*)(e + 0x250) & 0x20) {
                        k = Vec3_DotS((s16*)(e + 0x230), (s16*)(e + 0x20A));
                        neg = (u32)Vec3_DotS((s16*)(e + 0x23C), (s16*)(e + 0x20A)) >> 31;
                        if (ABS(k) >= 0x199A) {
                            Vec3S_AddScaled((s16*)(e + 0x230), (s16*)(e + 0x20A), -k, w);
                            *(s16*)(e + 0x230) = w[0] >> 4;
                            *(s16*)(e + 0x232) = w[1] >> 4;
                            z = 0;
                            *(s16*)(e + 0x234) = w[2] >> 4;
                        } else {
                            Op_Cross(e + 0x236, e + 0x20A, e + 0x230);
                            if (neg) {
                                *(s16*)(e + 0x230) = -*(s16*)(e + 0x230);
                                *(s16*)(e + 0x232) = -*(s16*)(e + 0x232);
                                *(s16*)(e + 0x234) = -*(s16*)(e + 0x234);
                            }
                        }
                        Vec3S_Normalize((s16*)(e + 0x230));
                        Op_Cross(e + 0x20A, e + 0x230, e + 0x236);
                        if (z == 0) {
                            Vec3S_Normalize((s16*)(e + 0x236));
                        }
                        Op_Cross(e + 0x230, e + 0x236, e + 0x23C);
                        if (neg) {
                            *(s16*)(e + 0x23C) = -*(s16*)(e + 0x23C);
                            *(s16*)(e + 0x23E) = -*(s16*)(e + 0x23E);
                            *(s16*)(e + 0x240) = -*(s16*)(e + 0x240);
                            *(s16*)(e + 0x236) = -*(s16*)(e + 0x236);
                            *(s16*)(e + 0x238) = -*(s16*)(e + 0x238);
                            *(s16*)(e + 0x23A) = -*(s16*)(e + 0x23A);
                        }
                    }
                    k = 0;
                    if (*(s32*)(e + 0x1E8) == 0 && *(s32*)(e + 0x220) == 0 && z != 0) {
                        *(u32*)(e + 0x250) |= 0x10;
                    }
                } else {
                    u = *(u16*)(e + 0x242);
                    if (u != 0) {
                        if (dt < u) {
                            *(u16*)(e + 0x242) -= dt;
                            u = dt;
                        } else {
                            *(u16*)(e + 0x242) = 0;
                        }
                        if (*(s32*)(e + 0x220) != 0) {
                            *(s32*)(e + 0x21C) += Fix_Mul64(*(s32*)(e + 0x220), u);
                        }
                        if (*(s32*)(e + 0x228) != 0) {
                            *(s32*)(e + 0x224) += Fix_Mul64(*(s32*)(e + 0x228), u);
                        }
                    }
                    *(s32*)(e + 0x1E8) = Fix_Mul64(0xFEB8, *(s32*)(e + 0x1E8));
                    k = Fix_Mul64(gEnvTuning.brakeDrag, dt);
                }
                if (*(s32*)(e + 0x1E8) != 0) {
                    t = *(s32*)(e + 0x22C) + Fix_Mul64(*(s32*)(e + 0x1E8), dt);
                    *(s32*)(e + 0x22C) = t;
                    if (t >= 0x6487E) {
                        *(s32*)(e + 0x22C) = t - 0x6487E;
                    } else if (t <= -0x6487E) {
                        *(s32*)(e + 0x22C) = t + 0x6487E;
                    }
                    if (*(u32*)(e + 0x250) & 0x20) {
                        if (*(s32*)(e + 0x22C) >= 0x595C) {
                            *(s32*)(e + 0x22C) = 0x595C;
                            *(s32*)(e + 0x1E8) = 0;
                        }
                    } else {
                        u = (u32)(*(s32*)(e + 0x22C) * 0xA3) >> 14 & 0xFFF;
                        h = tbl[u * 2];
                        a = tbl[(u << 1) | 1] << 4;
                        Vec3S_CombineToS((s16*)(e + 0x210), (s16*)(e + 0x204), (s16*)(e + 0x23C), a, h * 16);
                        Vec3S_CombineToS((s16*)(e + 0x210), (s16*)(e + 0x204), (s16*)(e + 0x236), h * -16, a);
                    }
                }
                if ((*(u32*)(e + 0x250) & 0x20) && *(s32*)(e + 0x22C) != 0) {
                    h = *(s32*)(e + 0x22C) * 0x28C >> 16;
                } else {
                    h = 0;
                }
                ang[0] = -h;
                ang[1] = -(s16)(*(s32*)(e + 0x21C) * 0x28C >> 16);
                ang[2] = -(s16)(*(s32*)(e + 0x224) * 0x28C >> 16);
                RotMatrix(ang, (Mat*)m);
                gte_SetRotMatrix(m);
                gte_ldclmv(e + 0x230);
                gte_rtir();
                gte_stclmv(e + 0x1B0);
                gte_ldclmv(e + 0x232);
                gte_rtir();
                gte_stclmv(e + 0x1B2);
                gte_ldclmv(e + 0x234);
                gte_rtir();
                gte_stclmv(e + 0x1B4);
                *(s32*)(e + 0x1C8) -= Fix_Mul64(k, *(s32*)(e + 0x1C8));
                *(s32*)(e + 0x1CC) -= Fix_Mul64(k, *(s32*)(e + 0x1CC)) - Fix_Mul64(0x9D087, dt);
                *(s32*)(e + 0x1D0) -= Fix_Mul64(k, *(s32*)(e + 0x1D0));
                *(s32*)(e + 0x1E0) = Vec3_Len((s32*)(e + 0x1C8));
                if (*(s32*)(e + 0x1E0) != 0) {
                    Vec3_ScaleToS(RECIP_SIGNED(*(s32*)(e + 0x1E0)), (s32*)(e + 0x1C8), (s16*)(e + 0x1C2));
                }
                *(s32*)(e + 0x1E4) += dt;
            } else {
                if (f & 0x200) {
                    if (*(s32*)(e + 0x1E8) != 0) {
                        t = *(s32*)(e + 0x22C) + Fix_Mul64(*(s32*)(e + 0x1E8), dt);
                        *(s32*)(e + 0x22C) = t;
                        if (t < 0x10000) {
                            h = t >> 2;
                            q[0] = Q_LERP(e, h, 0);
                            q[1] = Q_LERP(e, h, 1);
                            q[2] = Q_LERP(e, h, 2);
                            q[3] = Q_LERP(e, h, 3);
                            Quat_Normalize(q);
                            if (*(s32*)(e + 0x1E4) <= *(s32*)(e + 0x22C)) {
                                *(s32*)(e + 0x1E8) = 0;
                                *(u32*)(e + 0x250) |= 0x1000;
                            }
                        } else {
                            q[0] = *(s16*)(e + 0x23C);
                            q[1] = *(s16*)(e + 0x23E);
                            q[2] = *(s16*)(e + 0x240);
                            q[3] = *(s16*)(e + 0x242);
                            *(s32*)(e + 0x1E8) = 0;
                            *(u32*)(e + 0x250) |= 0x1800;
                        }
                        func_8007198C(q, (Mat*)(e + 0x1B0));
                        func_8008BA18((Racer*)e);
                    }
                    if (*(u32*)(e + 0x250) & 0x400) {
                        *(u32*)(e + 0x250) &= ~0x400;
                    } else if (*(s32*)(e + 0x1E8) == 0) {
                        *(u32*)(e + 0x250) &= ~0x200;
                    }
                } else {
                    if (*(s32*)(e + 0x1E0) < 0x3334) {
                        *(s32*)(e + 0x1E8) = 0;
                        *(s32*)(e + 0x1E0) = 0;
                        *(s32*)(e + 0x1D0) = 0;
                        *(s32*)(e + 0x1CC) = 0;
                        *(s32*)(e + 0x1C8) = 0;
                    } else {
                        t = *(s32*)(e + 0x1E4) - dt;
                        *(s32*)(e + 0x1E4) = t;
                        if (t < 0) {
                            t = 0;
                        }
                        *(s32*)(e + 0x1E4) = t;
                        msk = -(*(s16*)(e + 0x20C) >= 0xDDC);
                        *(s32*)(e + 0x1E4) = (msk & (t - 0x10000)) + 0x10000;
                        Vec3S_Combine(e + 0x210, e + 0x204, (u8*)d, Fix_Mul64(*(s16*)(e + 0x212) << 4, 0x9D087),
                                      Fix_Mul64(*(s16*)(e + 0x206) << 4, 0x9D087));
                        Vec3_Combine(d, (s32*)(e + 0x1C8), d, Fix_Mul64(*(s32*)(e + 0x1E4), dt), Fix_Mul64(msk & 0xFFFF0000, dt));
                        *(s32*)(e + 0x1C8) += d[0];
                        *(s32*)(e + 0x1CC) += d[1];
                        *(s32*)(e + 0x1D0) += d[2];
                        *(s32*)(e + 0x1E0) = Vec3_Len((s32*)(e + 0x1C8));
                        t = 0;
                        if (*(s32*)(e + 0x1E4) > 0) {
                            t = *(s32*)(e + 0x1E4) - dt;
                        }
                        *(s32*)(e + 0x1E4) = t;
                        Vec3_ScaleToS(RECIP_SIGNED(*(s32*)(e + 0x1E0)), (s32*)(e + 0x1C8), (s16*)(e + 0x1C2));
                        if (*(u32*)(e + 0x250) & 0x80) {
                            Op_Cross(e + 0x204, e + 0x20A, e + 0x210);
                            Vec3S_Normalize((s16*)(e + 0x210));
                            Op_Cross(e + 0x20A, e + 0x210, e + 0x204);
                            *(u32*)(e + 0x250) &= ~0x80;
                        }
                        Prop_BasisFromFrame(e);
                    }
                }
            }
            *(s32*)(e + 0x124) = Fix_Atan2(*(s16*)(e + 0x1C2) << 4, *(s16*)(e + 0x1C6) << 4);
            *(s32*)(e + 0x128) = tbl[((*(s32*)(e + 0x124) & 0xFFF) << 1) | 1] << 4;
            *(s32*)(e + 0x12C) = tbl[(*(s32*)(e + 0x124) & 0xFFF) << 1] << 4;
        }
        e += l->stride;
    }
}
#undef Op_Cross
#undef Q_LERP
