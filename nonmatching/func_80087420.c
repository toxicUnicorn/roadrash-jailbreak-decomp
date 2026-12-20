// Draft (solo, 2026-10-29): 182 structural of 840 (the first version per Ghidra — 355). The camera behind racer
// c+0x238: target, smoothing 0x248, angles 0x260/0x264 and matrix 0x24C. Found: the main body is in the `(AC >> 5) ==
// 0` branch, branches ride != 0, near != 0, fl & 0x400000 and m+0x228 & 0x40000000 first; busy is 0/1 with the mask
// `-busy & 0x4E`; the target copy via pointer tgt. Remaining: ours has GCC fold `k + (-b25 & k)` into `k << b25`, the
// original uses a mask.
// Чернетка (соло, 2026-10-29): 182 структурні з 840 (перша версія за Ghidra — 355). Камера за гонщиком c+0x238: ціль,
// згладжування 0x248, кути 0x260/0x264 і матриця 0x24C. Знайдено: основне тіло — у гілці `(AC >> 5) == 0`, гілки ride
// != 0, near != 0, fl & 0x400000 і m+0x228 & 0x40000000 перші; busy — 0/1 з маскою `-busy & 0x4E`; копія цілі — через
// вказівник tgt. Лишилося: у нас GCC згортає `k + (-b25 & k)` у `k << b25`, в оригіналі — маска.

// Signed division with arguments computed once: then GCC merges the Fix_Div calls in pairs, as in the original
// Знакове ділення з аргументами, обчисленими один раз: тоді GCC зливає виклики Fix_Div попарно, як в оригіналі

void func_80087420(u8* c, s32 dt) {
    u8* r;
    u8* m;
    s32* tgt;
    s32* from;
    s32* p;
    s16* dir;
    s32 crash;
    s32 ride;
    s32 near;
    u32 rev;
    u32 b17;
    u32 b25;
    u32 sgn;
    u32 keep;
    s32 busy;
    s32 hold;
    s32 up;
    s32 oth;
    s32 kind;
    s32 k;
    s32 k2;
    s32 t;
    s32 len;
    s32 yaw;
    s32 pitch;
    s32 old;
    u32 fl;
    u32 inv;
    s32 alt[4];
    s32 pt[3];
    s32 d[3];
    s16 v[3];
    s16 a[4];

    r = *(u8**)(c + 0x238);
    if ((*(u16*)(r + 0xAC) >> 5) == 0) {
        crash = 0;
        m = *(u8**)(r + 0x354);
        if ((*(u32*)(r + 0x238) & 0x400) || (*(u32*)(r + 0x234) & 0x8800)) {
            crash = 1;
        }
        ride = 0;
        *(u32*)(c + 0x224) &= ~(crash << 25);
        b25 = (*(u32*)(c + 0x224) >> 25) & 1;
        if ((*(u32*)(r + 0x238) & 0x100) && ((*(u32*)(m + 0x228) & 0x18) || *(s16*)(m + 0x220) == 0)) {
            ride = 1;
        }
        if (ride != 0) {
            *(s32*)(c + 0x26C) = *(s32*)(c + 0x1C8);
            *(u32*)(c + 0x224) |= 0x20000000;
        } else {
            if (*(u32*)(m + 0x25C) < 2 && (*(u32*)(c + 0x224) & 0x20000000)) {
                *(s32*)(c + 0x13C) = 0;
                *(s32*)(c + 0x1E4) = 0;
                *(s32*)(c + 0x1C8) = *(s32*)gCamSprings[*(s32*)(c + 0x220)].pad0;
            }
            *(u32*)(c + 0x224) &= ~0x20000000;
        }
        near = 0;
        rev = (*(u32*)(c + 0x224) >> 15) & 1;
        keep = (*(u32*)(c + 0x224) >> 17) & 1;
        if (*(u32*)(m + 0x25C) < 3 || ride != 0 || rev != 0) {
            near = 1;
        }
        k = 0x20000;
        if (*(u32*)(c + 0x224) & 2) {
            k = 0x3E80000;
        }
        dir = (s16*)(m + 0x1C2);
        if (near != 0) {
            busy = 0;
            if ((*(u32*)(r + 0x238) & 0x1F) || (*(u32*)(r + 0x234) & 0x3400)) {
                busy = 1;
            }
            dir = (s16*)(r + (-busy & 0x4E) + 0x1C2);
            sgn = 0;
            if (*(u32*)(r + 0x238) & 0x400) {
                sgn = (u32)Vec3_DotS((s16*)(r + 0x1C2), (s16*)(r + 0x1BC)) >> 31;
            }
            b17 = 0;
            k = -k;
        } else {
            sgn = 0;
            b17 = keep;
        }
        k += -b25 & k;
        hold = 0;
        if (*(u32*)(c + 0x224) & 0x10000000) {
            hold = (*(u32*)(r + 0x238) & 0x200) != 0;
        }
        if (*(s32*)(c + 0x460) == 0 && (crash || (*(u32*)(m + 0x228) & 0x40000000) || rev)) {
            t = 0xCCCC;
            if (!hold && !crash) {
                t = 0x3333;
                if (!((*(u32*)(c + 0x24) >> 8) & 1)) {
                    t = Rand_Next() % 0x9999 + 0x3333;
                }
            }
            *(s32*)(c + 0x460) = t;
        }
        fl = *(u32*)(c + 0x224);
        if (fl & 0x400000) {
            tgt = (s32*)(c + 0x324);
            if (fl & 0x200000) {
                *(s32*)(c + 0x248) = 0;
                *(u32*)(c + 0x224) &= ~0x200000;
            }
            k = 0x20000;
            if (*(s32*)(c + 0x248) == 0x10000) {
                *(u32*)(c + 0x224) &= ~0x400000;
            }
            *(u32*)(c + 0x224) &= ~0x10000000;
        } else {
            tgt = pt;
            k2 = 0;
            if (crash || hold) {
                k2 = *(s32*)(c + 0x460);
                fl |= 0x10000000;
            } else {
                if (rev == 0) {
                    if (dir == (s16*)(r + 0x1C2) && *(s32*)(r + 0x2A4) != 0) {
                        Vec3_AddScaledS((s32*)(r + 0x1F8), (s16*)(r + 0x32E),
                                        Fix_Mul64(Trig_SinCosInl((u32)(*(s32*)(r + 0x2A4) * 0xA3) >> 14, 0),
                                                  *(s32*)(r + 0x134)),
                                        tgt);
                    } else {
                        tgt[0] = *(s32*)(r + 0x1F8);
                        tgt[1] = *(s32*)(r + 0x1FC);
                        tgt[2] = *(s32*)(r + 0x200);
                    }
                } else {
                    k2 = *(s32*)(c + 0x460);
                }
                fl = *(u32*)(c + 0x224) & ~0x10000000;
            }
            *(u32*)(c + 0x224) = fl;
            if (k2 != 0) {
                Camera_ShiftPoint((s32*)(r + 0xB8), (s32*)(r + 0x1F8), k2, c, tgt);
            }
            if (*(u32*)(r + 0xB4) - 6 < 3 || *(u32*)(r + 0xB4) - 0xF < 3) {
                Vec3_AddScaledS(tgt, (s16*)(r + 0x204), 0x4666, tgt);
            }
        }
        if (*(u32*)(m + 0x228) & 0x40000000) {
            from = alt;
            Camera_ShiftPoint((s32*)(m + 0xB8), (s32*)(m + 0x1F8), *(s32*)(c + 0x460), c, alt);
        } else {
            from = (s32*)(m + 0xB8);
            if (rev == 0 && crash == 0) {
                *(s32*)(c + 0x468) = 0;
                *(s32*)(c + 0x464) = 0;
                *(s32*)(c + 0x460) = 0;
            }
        }
        t = *(s32*)(c + 0x248) + Fix_Mul64(k, dt);
        *(s32*)(c + 0x248) = CLAMP0(t, 0x10000);
        fl = *(u32*)(c + 0x224);
        if ((fl & 0x110000) != 0x100000) {
            if (fl & 0x10000) {
                *(u32*)(c + 0x224) = fl & ~0x18000;
                if (near == 0) {
                    *(s32*)(c + 0x248) = 0x10000;
                } else {
                    *(s32*)(c + 0x248) = 0;
                }
            }
            Vec3_Combine(tgt, from, (s32*)(c + 0x23C), 0x10000 - *(s32*)(c + 0x248), *(s32*)(c + 0x248));
        }
        hold = 0;
        if ((*(u32*)(r + 0x238) & 0x400) || ((*(u32*)(m + 0x228) & 0x40000000) && b25 == 0)) {
            hold = 1;
        }
        if (rev != 0
            || (near == 0 && !(*(u32*)(m + 0x228) & 0x800)
                && ((u32)(*(u16*)(m + 0x220) - 0x48) >= 2 || !(*(u32*)(m + 0x228) & 0x1000000)) && !hold)) {
            p = (s32*)(m + 0xB8);
            if (*(u32*)(m + 0x228) & 0x40000000) {
                p = (s32*)(m + 0x1F8);
            }
            d[0] = *(s32*)(r + 0x1F8) - *p;
            if (!(*(u32*)(m + 0x228) & 0x40000000)) {
                p = (s32*)(m + 0xBC);
            } else {
                p = (s32*)(m + 0x1FC);
            }
            d[1] = *(s32*)(r + 0x1FC) - *p;
            if (!(*(u32*)(m + 0x228) & 0x40000000)) {
                p = (s32*)(m + 0xC0);
            } else {
                p = (s32*)(m + 0x200);
            }
            hold = 1;
            d[2] = *(s32*)(r + 0x200) - *p;
            while (ABS(d[0]) > 0x5A8000 || ABS(d[1]) > 0x5A8000 || ABS(d[2]) > 0x5A8000) {
                hold = 0;
                d[0] >>= 1;
                d[1] >>= 1;
                d[2] >>= 1;
            }
            len = Vec3_Len(d);
            kind = (s16)gAnimDefs[*(u16*)(m + 0x220)][1];
            oth = (u32)(*(u16*)(m + 0x220) - 0x45) >= 2;
            up = 1;
            if (hold && len < 0x28F) {
                if (!(*(u32*)(c + 0x224) & 0x8000000)) {
                    if (rev == 0) {
                        v[0] = *(s16*)(r + 0x210);
                        v[1] = *(s16*)(r + 0x212);
                        v[2] = *(s16*)(r + 0x214);
                    } else {
                        v[0] = *(s16*)(m + 0x210);
                        v[1] = *(s16*)(m + 0x212);
                        v[2] = *(s16*)(m + 0x214);
                    }
                } else {
                    v[0] = *(s16*)(r + 0x334);
                    v[1] = *(s16*)(r + 0x336);
                    v[2] = *(s16*)(r + 0x338);
                    up = 0;
                }
                v[0] = -v[0];
                v[1] = -v[1];
                v[2] = -v[2];
            } else {
                if (len < 0) {
                    inv = -(0x80000000U / ((-len >> 1) + ((-len - 2) >> 31)));
                } else {
                    inv = 0x80000000U / ((len >> 1) + ((len - 2) >> 31));
                }
                Vec3_ScaleToS(inv, d, v);
                if (*(u32*)(c + 0x224) & 0x8000000) {
                    if (kind != 8 && oth && (len < 0x20000 || Vec3_DotS((s16*)(r + 0x334), v) > 0)) {
                        v[0] = -*(s16*)(r + 0x334);
                        v[1] = -*(s16*)(r + 0x336);
                        v[2] = -*(s16*)(r + 0x338);
                    }
                    up = 0;
                }
            }
            dir = v;
            if (rev != 0) {
                v[0] = -v[0];
                v[1] = -v[1];
                v[2] = -v[2];
            }
            hold = 0;
            if (kind != 8 && oth && up && keep == 0) {
                *(u32*)(c + 0x224) |= 0x4000;
            }
        }
        if (sgn == 0 && (ABS(dir[0]) > 0x198 || ABS(dir[2]) > 0x198)) {
            if (b17 == 0) {
                yaw = Fix_Atan2(dir[0], dir[2]);
            } else {
                yaw = *(s32*)(c + 0x260);
            }
            pitch = 0;
            t = Fix_ArcSin(dir[1] << 4);
            if (!hold) {
                pitch = -t;
            }
        } else {
            yaw = *(s32*)(c + 0x260);
            pitch = *(s32*)(c + 0x264);
        }
        old = *(s32*)(c + 0x260);
        if ((*(u32*)(c + 0x224) & 6) == 6) {
            *(s32*)(c + 0x260) = yaw;
            *(s32*)(c + 0x264) = pitch;
            *(s32*)(c + 0x268) = 0;
            *(s32*)(c + 0x26C) = *(s32*)gCamSprings[*(s32*)(c + 0x220)].pad0;
        } else {
            if (ride != 0) {
                if ((yaw <= old && *(s32*)(c + 0x26C) > 0) || (old <= yaw && *(s32*)(c + 0x26C) < 0)) {
                    *(s32*)(c + 0x26C) = 0;
                }
                Angle_SpringTo((s32*)(c + 0x260), yaw, dt, (s32*)(c + 0x26C), 0x186A7, 0x753F);
            } else {
                *(s32*)(c + 0x26C) = *(s32*)gCamSprings[*(s32*)(c + 0x220)].pad0;
                Angle_Approach((s32*)(c + 0x260), yaw, dt, *(s32*)gCamSprings[*(s32*)(c + 0x220)].pad0);
            }
            Angle_SpringTo((s32*)(c + 0x264), pitch, dt, (s32*)(c + 0x268), 0x186A7, 0x753F);
        }
        if (*(u32*)(m + 0x25C) >= 2 && ride == 0) {
            *(s32*)(c + 0x13C) += dt;
            t = *(s32*)(c + 0x13C);
            k = *(s32*)(c + 0x1E4) + (*(s32*)(c + 0x260) - old);
            *(s32*)(c + 0x1E4) = k;
            if (t > 0x10000) {
                *(s32*)(c + 0x1C8) = SDivInl(k << 16, t);
                *(s32*)(c + 0x13C) = 0;
                *(s32*)(c + 0x1E4) = 0;
            }
        }
        a[0] = -*(s16*)(c + 0x264);
        a[1] = -*(s16*)(c + 0x260);
        a[2] = 0;
        RotMatrix(a, (Mat*)(c + 0x24C));
    } else {
        *(s32*)(c + 0x23C) = *(s32*)(*(u8**)(c + 0x238) + 0xB8);
        *(s32*)(c + 0x240) = *(s32*)(*(u8**)(c + 0x238) + 0xBC);
        *(s32*)(c + 0x244) = *(s32*)(*(u8**)(c + 0x238) + 0xC0);
        Mat3_CopyS(9, (u16*)(*(u8**)(c + 0x238) + 0x1B0), (u16*)(c + 0x24C));
        *(u32*)(c + 0x224) &= ~0x10000000;
    }
}
