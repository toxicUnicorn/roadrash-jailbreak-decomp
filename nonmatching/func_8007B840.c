// func_8007B840 (G): 1083 structural differences (2026-10-29, a sketch from Ghidra). The branch order is aligned to the
// call sequence (support, fall gRacersFalling, controlled gRacersSliding, wrecked gRacersWrecked). Frame 224 instead of 248: the
// original has more locals (matrices and vectors on the stack separately for each block). The matrix from angles is the
// macro EULER_MAT, the speed from vector 0x1C8 — SPEED_FROM_VEL. The prototype in ovl_g.c is (void*), so dt = (s32)a_.
// func_8007B840 (G): 1083 структурні розбіжності (2026-10-29, нарис з Ghidra). Порядок гілок вирівняно за послідовністю
// викликів (опора, падіння gRacersFalling, керовані gRacersSliding, розбиті gRacersWrecked). Кадр 224 замість 248: в оригіналі
// більше локальних (матриці й вектори на стеку окремо для кожного блоку). Матриця з кутів — макрос EULER_MAT, швидкість
// із вектора 0x1C8 — SPEED_FROM_VEL. Прототип у ovl_g.c — (void*), тому dt = (s32)a_.
extern u8 gRacersOnTrack[];
extern u8 gRacersSliding[];
extern u8 gRacersWrecked[];
extern u8 gResElemStates[];
void Model_StepOffBike(u8* r, s32 dt);
void Bot_StepFar(Racer* r, s32 k);

#define R32(o) (*(s32*)(r + (o)))
#define RU32(o) (*(u32*)(r + (o)))
#define RS16(o) (*(s16*)(r + (o)))
#define FOR_LIST(n, l) for (n = *(u8**)((l) + 4); n != (l); n = *(u8**)(n + 4))
#define RECIP2(x) (0x80000000u / (u32)((x) / 2))
#define SINCOS(a, c) (((s16*)gSinCosTbl)[(((a) & 0xFFF) << 1) + (c)] << 4)
#define ANG(x) (((u32)((x) * 0xA3) >> 14) & 0xFFF)
// Speed 0x1E0/0x240 and direction 0x1C2 from vector 0x1C8 (0x244 — squared length)
// Швидкість 0x1E0/0x240 і напрямок 0x1C2 з вектора 0x1C8 (0x244 — квадрат довжини)
#define SPEED_FROM_VEL()                                                                                         \
    {                                                                                                            \
        R32(0x244) = Fix_MulInl(R32(0x1C8), R32(0x1C8)) + Fix_MulInl(R32(0x1CC), R32(0x1CC)) +                   \
                     Fix_MulInl(R32(0x1D0), R32(0x1D0));                                                         \
        sq = SquareRoot12(R32(0x244));                                                                           \
        R32(0x1E0) = sq * 4;                                                                                     \
        R32(0x240) = sq * 4;                                                                                     \
        if (sq * 4 != 0) {                                                                                       \
            Vec3_ScaleToS(sq * 4 < 0 ? -RECIP2(-sq * 4) : RECIP2(sq * 4), (s32*)(r + 0x1C8), (s16*)(r + 0x1C2)); \
        }                                                                                                        \
    }
// Rotation matrix m (s16 4.12) from roll a, heading b and pitch c (16.16)
// Матриця обертання m (s16 4.12) з кутів крену a, курсу b і тангажу c (16.16)
#define EULER_MAT(m, sa, ca, sb, cb, sc, cc)          \
    {                                                 \
        t0 = Fix_Mul64(sc, sb);                       \
        t1 = Fix_Mul64(sb, cc);                       \
        e[0] = Fix_Mul64(cc, cb) + Fix_Mul64(t0, sa); \
        e[1] = Fix_Mul64(sc, ca);                     \
        e[2] = Fix_Mul64(t0, cb) - Fix_Mul64(cc, sa); \
        e[3] = Fix_Mul64(t1, sa) - Fix_Mul64(sc, cb); \
        e[4] = Fix_Mul64(cc, ca);                     \
        e[5] = Fix_Mul64(sc, sa) + Fix_Mul64(t1, cb); \
        e[6] = Fix_Mul64(ca, sa);                     \
        e[7] = -sb;                                   \
        e[8] = Fix_Mul64(ca, cb);                     \
        for (k = 0; k < 9; k++) {                     \
            (m)[k] = e[k] >> 4;                       \
        }                                             \
    }

// Racer movement: kinematics (0x1C8) and the support check (wheels on the ground, jumps, wall hits); then per list:
// falling racers gRacersFalling (gravity gEnvTuning.gravity, orientation from angles 0x268/0x27C/0x2B4), controlled and
// sliding ones gRacersSliding, wrecked ones gRacersWrecked (rotation by matrix 0x31C via GTE, braking gEnvTuning.brakeDrag)
// Рух гонщиків: кінематика (0x1C8) і перевірка опори (колеса на землі, стрибки, удари об стіну); далі за списками:
// ті, що падають, gRacersFalling (гравітація gEnvTuning.gravity, орієнтація з кутів 0x268/0x27C/0x2B4), керовані й ті,
// що ковзають, gRacersSliding, розбиті gRacersWrecked (обертання матрицею 0x31C через GTE, гальмування gEnvTuning.brakeDrag)

void Basis_OrthoFromZ(u8* r);
void Racer_ArcPoint(u8* r, s32 a);
void Racer_JumpOffRamp(u8* r, s32 b);
void func_8007B840(s32 dt) {
    u8* r;
    u8* n;
    u8* p;
    u8* o;
    s32 i;
    s32 k;
    s32 v;
    s32 d;
    s32 ground;
    s32 hit;
    s32 lo;
    s32 hi;
    u32 sk;
    s32 sl;
    s32* pos[2];
    s16* nrm[2];
    s32 pen;
    s32 jump;
    u32 f;
    s32 sq;
    s32 sa;
    s32 ca;
    s32 sb;
    s32 cb;
    s32 sc;
    s32 cc;
    s32 t0;
    s32 t1;
    s32 e[9];
    s16 m[9];
    s32 w[3];
    s32 q[3];
    s32 ff;
    s32 twin;
    s32 drag;
    s16 lim;

    // Support and wall collisions for all racers
    // Опора й зіткнення зі стінами для всіх гонщиків
    r = (u8*)gRacerList[0].first;
    for (i = *gRacerList[0].lastIndex; i >= 0; i--) {
        if (RU32(0x238) & 0x2000000) {
            RS16(0x1C2) = RS16(0x360);
            RS16(0x1C4) = RS16(0x362);
            RS16(0x1C6) = RS16(0x364);
            R32(0x1E0) = R32(0x35C);
        }
        if (RU32(0x238) & 0x8001800) {
            Racer_MoveToListEnd(r, dt);
        }
        if (RS16(0x140) != 0) {
            ground = !(RU32(0x238) & 0x600);
            if (!(*(u32*)(*(u8**)(r + 0x354) + 0x228) & 0x80000)) {
                lo = 0;
                hi = 0;
                pos[1] = NULL;
                pos[0] = NULL;
                nrm[1] = NULL;
                nrm[0] = NULL;
                sk = (RU32(0x238) & 0x1FF) != 0;
                if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
                    p = gResElemStates + *(u16*)(r + 0xAC) * 0x1C;
                    if (*(s16*)(p + 0x16) != 0 && *(s32*)p == R32(0x168)) {
                        if (ground) {
                            lo = sk * -0x20000;
                            hi = -0x50000;
                        }
                        pos[1] = (s32*)(p + 4);
                        nrm[1] = (s16*)(p + 0x10);
                    }
                }
                sl = R32(0x158);
                hit = 0;
                if (*(u8*)(r + 0x3A0) & 0x40) {
                    RU32(0x24) |= 0x200;
                }
                k = 0;
                if ((RU32(0x184) & 1) && R32(0x174) != 0 && !((RU32(0x24) >> 9) & 1)) {
                    o = *(u8**)(r + 0x154);
                    v = sl > 0 ? o[0x30] : o[0x31];
                    if (v != 0) {
                        d = Vec3_DotS((s16*)(r + 0x1C2), (s16*)(o + 2));
                        if (ground) {
                            hi = v * 0x8000 - 0x50000;
                            lo = v * 0x8000 + sk * -0x20000;
                        } else {
                            hi = v << 15;
                        }
                        pen = ABS(sl);
                        if ((sl > (*(u8**)(r + 0x154))[0x30] << 15 && d > 0) ||
                            (sl < (*(u8**)(r + 0x154))[0x31] * -0x8000 && d < 0)) {
                            hit = 1;
                        }
                    } else {
                        o = (u8*)Route_FindEdge(r);
                        if (o != NULL) {
                            if (ground) {
                                lo = sk * -0x20000;
                                hi = -0x30000;
                            }
                            pos[0] = (s32*)(o + 4);
                            nrm[0] = (s16*)(o + 0x10);
                        }
                    }
                }
                for (k = 0; k < 2; k++) {
                    if (pos[k] != NULL && !hit) {
                        if (Vec3_DotS((s16*)(r + 0x1C2), nrm[k]) < 1) {
                            pen = Fix_Mul64(nrm[k][0] << 4, pos[k][0] - R32(0xB8)) +
                                  Fix_Mul64(nrm[k][2] << 4, pos[k][2] - R32(0xC0));
                            hit = hi < pen;
                        } else {
                            pen = 0;
                        }
                    }
                }
                if (hit && (ground || !(RU32(0x238) & 0xF))) {
                    if (nrm[0] != NULL) {
                        RS16(0x334) = nrm[0][0];
                        RS16(0x336) = nrm[0][1];
                        RS16(0x338) = nrm[0][2];
                    } else if (nrm[1] != NULL) {
                        RS16(0x334) = nrm[1][0];
                        RS16(0x336) = nrm[1][1];
                        RS16(0x338) = nrm[1][2];
                    } else {
                        RS16(0x334) = *(s16*)(*(u8**)(r + 0x154) + 2);
                        RS16(0x336) = *(s16*)(*(u8**)(r + 0x154) + 4);
                        RS16(0x338) = *(s16*)(*(u8**)(r + 0x154) + 6);
                        if (sl > 0) {
                            RS16(0x334) = -RS16(0x334);
                            RS16(0x338) = -RS16(0x338);
                            RS16(0x336) = -RS16(0x336);
                        }
                    }
                    if (!ground) {
                        if (Racer_CollideObstacle(r, r + 0xAC, (s16*)(r + 0x334), 3) != 0) {
                            Sfx_PlayWorld(R32(0xB8), R32(0xC0), RS16(0x142), 0);
                            if (RU32(0x238) & 0x1000) {
                                Racer_Reset(r, dt);
                            }
                        }
                    } else {
                        if (lo < pen) {
                            R32(0x240) = 0;
                            RU32(0x230) |= 0x2000;
                        } else {
                            k = FIX_DIV_SIGNED(lo - pen, lo - hi);
                            R32(0x240) = Fix_ScaleAbove(R32(0x240), *(s32*)(*(u8**)(r + 0x22C) + 0xE0) >> 1, k);
                            R32(0x2A4) = Fix_Mul64(R32(0x2A4), k);
                            R32(0x2B8) = R32(0x2B8) < 0x10000 ? R32(0x2B8) : 0xF333;
                            R32(0x2BC) = R32(0x2BC) < 0x10000 ? R32(0x2BC) : 0xF333;
                        }
                        f = RU32(0x230);
                        if ((f & 0x8000000) || R32(0x1E0) == 0) {
                            if (!(f & 0x2000)) {
                                f |= 0x6000;
                            }
                            RU32(0x230) = f;
                        }
                    }
                }
            }
            if ((RU32(0x234) & 0x18000) == 0x8000) {
                sk = (RU32(0x238) >> 10) & 1;
                if (R32(0x340) != 0) {
                    if ((RU32(0x234) & 0x20000) && sk == 0) {
                        Racer_JumpOffRamp(r, 1);
                    }
                    Vlc_Follow(r);
                    if (sk == 0) {
                        R32(0x340) = 0;
                    } else {
                        R32(0x33C) = R32(0x340);
                    }
                }
                R32(0x2E8) = 0;
                R32(0x304) = 0;
                R32(0x268) = 0;
                RU32(0x234) &= ~0x268000;
            }
            if (RU32(0x238) & 0x800000) {
                Obj_StepRouteFork((Unk36614*)r, ((RU32(0x230) >> 27) ^ 1) & 1);
                Racer_ContactPoints(r, (s32*)(r + 0xB8));
                if (RU32(0x238) & 0x4000000) {
                    R32(0x28C) = (Fix_ArcSin(Vec3_DotS((s16*)(r + 0x20A), (s16*)(r + 0x1B0))) * 0x6488) >> 8;
                    R32(0x2A4) = 0;
                    RS16(0x1C2) = RS16(0x210);
                    RS16(0x1C4) = RS16(0x212);
                    RS16(0x1C6) = RS16(0x214);
                    RS16(0x32E) = RS16(0x204);
                    RS16(0x330) = RS16(0x206);
                    RS16(0x332) = RS16(0x208);
                    R32(0x268) = (Fix_ArcSin(Vec3_DotS((s16*)(r + 0x1B6), (s16*)(r + 0x210))) * 0x6488) >> 8;
                    R32(0x2DC) = RS16(0x206) * 0x9D;
                    R32(0x2E0) = RS16(0x20C) * 0x9D;
                    R32(0x2E4) = RS16(0x212) * 0x9D;
                    R32(0x29C) = -((Fix_Atan2(R32(0x2DC), R32(0x2E0)) * 0x6488) >> 8);
                    Racer_Steer(r);
                    k = 0;
                    RU32(0x234) |= 0x800;
                    if (R32(0x268) > 0) {
                        k = -0x40000;
                    }
                    if (R32(0x268) < 0) {
                        k += 0x40000;
                    }
                    R32(0x26C) = k;
                    R32(0x270) = 0;
                }
                if (ground) {
                    if (!(RU32(0x238) & 0x100)) {
                        if (R32(0x268) == 0) {
                            R32(0xB8) = R32(0x1F8);
                            R32(0xBC) = R32(0x1FC);
                            R32(0xC0) = R32(0x200);
                        } else {
                            Racer_ArcPoint(r, (R32(0x268) * 0x28C) >> 16);
                        }
                    }
                    Vec3_AddScaledS((s32*)(r + 0x1F8), (s16*)(r + 0x210), R32(0x134), (s32*)(r + 0x310));
                    o = *(u8**)(r + 0x358);
                    if (o != NULL) {
                        Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x1B0), R32(0x130) + *(s32*)(o + 0x130),
                                        (s32*)(o + 0xB8));
                    }
                } else {
                    R32(0x310) = Fix_MulInl(RS16(0x1B6) << 4, -0x570A) + R32(0xB8);
                    R32(0x314) = Fix_MulInl(RS16(0x1B8) << 4, -0x570A) + R32(0xBC);
                    R32(0x318) = Fix_MulInl(RS16(0x1BA) << 4, -0x570A) + R32(0xC0);
                    o = *(u8**)(r + 0x358);
                    if (o != NULL) {
                        if (R32(0x440) != 0) {
                            Vec3_AddScaledS((s32*)(r + 0x310), (s16*)(r + 0x1B0), R32(0x130) << 1, (s32*)(r + 0x310));
                        }
                        o = *(u8**)(r + 0x358);
                        if (o != NULL) {
                            Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x1B0), R32(0x130) + *(s32*)(o + 0x130),
                                            (s32*)(o + 0xB8));
                        }
                    }
                }
                if (*(s8*)(r + 8) < 2) {
                    RS16(0x34A) = Fix_ArcSin(RS16(0x212) << 4);
                }
                RU32(0x238) &= ~0x5800000;
            }
            RU32(0x234) &= ~0x10000;
        }
        r += gRacerList[0].stride;
    }

    // Fall (gRacersFalling): gravity, orientation from angles
    // Падіння (gRacersFalling): гравітація, орієнтація з кутів
    FOR_LIST(n, gRacersFalling) {
        r = (u8*)RACER_FROM_NODE(n);
        v = Fix_MulInl(gEnvTuning.gravity, dt);
        if (!(RU32(0x234) & 0x100000)) {
            R32(0x1C8) -= Fix_MulInl(v, R32(0x1C8));
            R32(0x1CC) -= Fix_MulInl(v, R32(0x1CC)) - Fix_MulInl(R32(0x1E4), dt);
            R32(0x1D0) -= Fix_MulInl(v, R32(0x1D0));
        }
        SPEED_FROM_VEL();
        if (R32(0x270) == 0) {
            R32(0x26C) = *(s32*)(*(u8**)(r + 0x22C) + 0x1A8);
        } else {
            v = Fix_MulInl(R32(0x270), dt) + R32(0x26C);
            R32(0x26C) = v;
            k = -(((s32)(v ^ R32(0x270)) >> 31) != 0); // this way GCC gives slti, as in the original (instruction 8007C49C) / так GCC дає slti, як в оригіналі (інструкція 8007C49C)
            R32(0x26C) = k & v;
            R32(0x270) = k & R32(0x270);
        }
        v = Fix_MulInl(R32(0x26C), dt) + R32(0x268);
        R32(0x268) = CLAMP_LOHI(v, -0x138C3, 0x138C3);
        if ((RU32(0x238) & 0xF) && !(RU32(0x238) & 0x4000)) {
            R32(0x2D4) += dt;
            v = dt;
            if (R32(0x2D8) < R32(0x2D4)) {
                v = dt + (R32(0x2D8) - R32(0x2D4));
            }
            R32(0x2B4) += Fix_MulInl(R32(0x2E8), v);
        }
        if (R32(0x280) != 0) {
            v = Fix_MulInl(R32(0x280), dt) + R32(0x27C);
            R32(0x2A0) = 0;
            R32(0x27C) = v;
            k = -((s32)(v ^ R32(0x280)) < 0);
            R32(0x27C) = k & v;
            R32(0x280) = k & R32(0x280);
        }
        v = R32(0x27C);
        if (R32(0x358) != 0) {
            k = 0;
            if (v < 0) {
                k = (u32)R32(0x28C) >> 31;
            }
            if (v < R32(0x28C)) {
                v = R32(0x28C);
            }
            v &= -k;
        }
        sa = SINCOS(((v * 0x28C) >> 16) & 0xFFF, 0);
        ca = SINCOS(((v * 0x28C) >> 16) & 0xFFF, 1);
        sb = SINCOS(ANG(R32(0x268)), 0);
        cb = SINCOS(ANG(R32(0x268)), 1);
        sc = SINCOS(ANG(R32(0x2B4)), 0);
        cc = SINCOS(ANG(R32(0x2B4)), 1);
        EULER_MAT((s16*)(r + 0x1B0), sa, ca, sb, cb, sc, cc);
        Basis_OrthoFromZ(r);
        f = RU32(0x230);
        if (R32(0x300) > 0x30000) {
            f |= 0x800000;
        }
        RU32(0x230) = f;
        if (R32(0x300) > 0x30000) {
            o = *(u8**)(r + 0x354);
            if (!(*(u32*)(o + 0x228) & 0x2000)) {
                *(u32*)(o + 0x228) |= 0x2000;
                Racer_PlayAnim(2, (Racer*)o, 10);
            }
        }
        if (!(RU32(0x230) & 0x8000000)) {
            if (R32(0x358) != 0 && R32(0x440) != 0) {
                Racer_ThrowPassenger(r);
            }
            Racer_StepNitro((Racer*)r, dt);
        }
    }
    func_80079B20(gRacersFalling, dt);
    func_80079B20(gRacersStopped, dt);
    func_80079B20(gRacersSliding, dt);

    // Controlled and sliding (gRacersSliding)
    // Керовані й ті, що ковзають (gRacersSliding)
    FOR_LIST(n, gRacersSliding) {
        r = (u8*)RACER_FROM_NODE(n);
        o = *(u8**)(r + 0x354);
        twin = (*(u8*)(o + 0x23C) >> 4) & 1;
        if (RU32(0x238) & 0x100) {
            if (*(s16*)(o + 0x220) == 0 && ModelEv_IsDone(*(u8**)(o + 0x21C)) == 0) {
                // Animation of falling off the bike: angle by animation frame
                // Анімація падіння з мотоцикла: кут за кадром анімації
                R32(0x304) = 0;
                R32(0x240) = 0;
                r[0x351] = 0;
                p = *(u8**)(o + 0x21C);
                v = *(s32*)(p + 0x10) * 0x10000;
                k = (s16)(*(u16*)(*(u8**)(*(u8**)(*(u8**)(p + 0x28) + 4) +
                                          *(u8*)(*(u8**)(p + 4) + *(s32*)(p + 0xC) * 0xC) * 4) +
                                  0x10) -
                          1);
                v = FIX_DIV_SIGNED(v, k * 0x10000);
                v = CLAMP_LOHI(v, 0, 0x10000);
                R32(0x28C) = Fix_Mul64(v, R32(0x29C));
                R32(0x304) = Fix_Mul64(0x10000 - v, -(R32(0x130) / 2));
                RU32(0x238) &= ~0x2000;
            } else if (*(u32*)(o + 0x25C) > 1) {
                // Body fall: vertical offset and sliding along the ground
                // Падіння тіла: вертикальний зсув і ковзання по землі
                v = R32(0x304) + 0x1999;
                R32(0x304) = v;
                k = -(R32(0x130) / 2);
                if (v < k) {
                    k = v;
                }
                R32(0x304) = k;
                ff = RS16(0x20C) > 0xDDA;
                Vec3S_Combine(r + 0x210, r + 0x204, (u8*)q, R32(0x2E4), R32(0x2DC));
                if (R32(0x240) == 0 && !ff) {
                    if (Fix_MulInl(q[0], RS16(0x334) << 4) + Fix_MulInl(q[1], RS16(0x336) << 4) +
                            Fix_MulInl(q[2], RS16(0x338) << 4) >
                        0) {
                        R32(0x240) = 0x10000;
                    }
                }
                f = RU32(0x238);
                if (f & 0x2000) {
                    if (Fix_MulInl(q[0], RS16(0x334) << 4) + Fix_MulInl(q[1], RS16(0x336) << 4) +
                            Fix_MulInl(q[2], RS16(0x338) << 4) >
                        0) {
                        RU32(0x238) = f & ~0x2000;
                    }
                    if (RU32(0x238) & 0x2000) {
                        R32(0x240) = 0;
                        goto rest;
                    }
                }
                Vec3_ScaleS(R32(0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
                v = R32(0x2D4) - dt;
                R32(0x2D4) = v;
                k = *(u32*)(o + 0x25C) == 4;
                if (v < 0) {
                    v = 0;
                }
                R32(0x2D4) = -k & v;
                if (ff) {
                    v = 0;
                    if (k) {
                        v = !(*(u16*)(r + 0xAC) < gGameState->numPlayers);
                    }
                    R32(0x2FC) = (-v & 0xFFFD8000) - 0x8000;
                } else {
                    R32(0x2D4) = 0x10000;
                    R32(0x2FC) = 0;
                }
                Vec3_Combine(q, (s32*)(r + 0x1C8), q, Fix_Mul64(R32(0x2D4), dt), Fix_Mul64(R32(0x2FC), dt));
                R32(0x1C8) += q[0];
                R32(0x1CC) += q[1];
                R32(0x1D0) += q[2];
                v = R32(0x240);
                R32(0x244) = Fix_MulInl(R32(0x1C8), R32(0x1C8)) + Fix_MulInl(R32(0x1CC), R32(0x1CC)) +
                             Fix_MulInl(R32(0x1D0), R32(0x1D0));
                sq = SquareRoot12(R32(0x244));
                R32(0x1E0) = sq * 4;
                R32(0x240) = sq * 4;
                R32(0x1E4) = SDivInl(sq * 4 - v, dt);
                if (R32(0x1E0) != 0) {
                    Vec3_ScaleToS(R32(0x1E0) < 0 ? -RECIP2(-R32(0x1E0)) : RECIP2(R32(0x1E0)), (s32*)(r + 0x1C8),
                                  (s16*)(r + 0x1C2));
                }
                gte_ldopv1SV((r + 0x20A));
                gte_ldopv2SV((r + 0x1C2));
                gte_op12();
                gte_stsv((r + 0x32E));
                if (Vec3S_Normalize((s16*)(r + 0x32E)) == 0) {
                    RS16(0x32E) = R32(0x1B0);
                    RS16(0x330) = RS16(0x1B2);
                    RS16(0x332) = R32(0x1B4);
                }
                v = (Fix_Atan2(Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x32E)),
                               Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x1C2))) *
                     0x6488) >>
                    8;
                R32(0x2A4) = v;
                R32(0x2B0) = v + 0x3243F;
            rest:
                if (R32(0x240) == 0) {
                    R32(0x2A8) = 0;
                    R32(0x2D4) = 0;
                    if (R32(0x2A4) != 0) {
                        RS16(0x1C2) = R32(0x210);
                        RS16(0x1C4) = RS16(0x212);
                        RS16(0x1C6) = R32(0x214);
                        gte_ldopv1SV((r + 0x20A));
                        gte_ldopv2SV((r + 0x1C2));
                        gte_op12();
                        gte_stsv((r + 0x32E));
                        if (Vec3S_Normalize((s16*)(r + 0x32E)) == 0) {
                            RS16(0x32E) = R32(0x1B0);
                            RS16(0x330) = RS16(0x1B2);
                            RS16(0x332) = R32(0x1B4);
                        }
                        R32(0x2A4) = 0;
                    }
                }
            }
        } else {
            if (!(RU32(0x238) & 0xF) && R32(0x240) > 0) {
                R32(0x2F0) = -Fix_Mul64(gEnvTuning.drag[*(s8*)(r + 0x216)],
                                        Fix_Mul64(*(s32*)(*(u8**)(r + 0x22C) + 0x144), R32(0x244)));
                if (RU32(0x238) & 0x80) {
                    v = R32(0x2D4);
                    k = 10;
                    if (v > -0x30001) {
                        k = v < 0 ? 6 - v / 0xC000 : 6;
                    }
                    R32(0x2F0) *= k;
                } else if (RU32(0x238) & 0x10) {
                    R32(0x2F0) = Fix_Mul64(ABS(R32(0x2A4)) * 100 + 0x10000, R32(0x2F0));
                }
                v = R32(0x2F8) + R32(0x2F0);
                R32(0x2FC) = v;
                R32(0x1E4) = v;
                v = R32(0x240) + Fix_Mul64(v, dt);
                R32(0x240) = v;
                if (v < 0x23C36) {
                    v = 0x23C36;
                }
                R32(0x240) = v;
                if ((RU32(0x184) & 1) && RS16(0x1C4) < -0x800) {
                    R32(0x240) = Fix_ScaleAbove(R32(0x240), *(s32*)(*(u8**)(r + 0x22C) + 0xE0) >> 1,
                                               Fix_Mul64(0x3C267, RS16(0x1C4) << 4) + 0x2E133);
                }
            }
            RU32(0x234) &= ~0x3000;
            if (RU32(0x238) & 0x80) {
                if (R32(0x358) == 0 || R32(0x440) == 0) {
                    // Wobble at speed (sliding without a passenger)
                    // Віляння на швидкості (ковзання без пасажира)
                    if (!(RU32(0x230) & 0x4000000) && R32(0x240) > 0x4FFFF &&
                        (R32(0x2D4) <= 0 || ABS(R32(0x27C)) <= 0xCCCC)) {
                        v = R32(0x240);
                        if (v < 0x110000) {
                            k = 0x10000;
                            if (v > 0x4FFFF) {
                                k = Fix_Mul64(-0xCCC, v - 0x110000) + 0x6666;
                            }
                            if (R32(0x2D4) < 0) {
                                R32(0x2D4) = 0;
                            } else {
                                d = RECIP2(k);
                                R32(0x2D4) += dt;
                                if (d * 3 <= R32(0x2D4)) {
                                    R32(0x2D4) -= d;
                                }
                            }
                            d = Fix_Mul64(0x10000, SINCOS((u32)Fix_Mul64(k, R32(0x2D4)) >> 4, 0));
                            if (R32(0x240) < 0x50000) {
                                v = 0xCCCC;
                            } else {
                                v = Fix_Mul64(-0xEEE, R32(0x240) - 0x110000) + 0x1999;
                            }
                            v = Fix_Mul64(v, d);
                            if (R32(0x2D4) < 0x10000) {
                                R32(0x1E8) = Fix_Mul64(0x10000 - R32(0x2D4), R32(0x1E8)) + Fix_Mul64(R32(0x2D4), d);
                                R32(0x27C) = Fix_Mul64(0x10000 - R32(0x2D4), R32(0x27C)) + Fix_Mul64(R32(0x2D4), v);
                            } else {
                                R32(0x1E8) = d;
                                R32(0x27C) = v;
                            }
                        } else {
                            R32(0x2D4) -= dt;
                        }
                    } else if (*(u32*)(o + 0x25C) > 1) {
                        RU32(0x230) &= ~0x4000000;
                        RU32(0x238) = (RU32(0x238) & ~0x80) | 0x200840;
                    }
                }
            } else {
                if (R32(0x294) != 0) {
                    R32(0x290) += Fix_Mul64(R32(0x294), dt);
                }
                if (R32(0x290) == 0) {
                    if (R32(0x280) != 0) {
                        v = R32(0x27C) + Fix_Mul64(R32(0x280), dt);
                        k = 0;
                        if ((R32(0x284) <= v && R32(0x284) < R32(0x27C)) ||
                            (v <= R32(0x284) && R32(0x27C) < R32(0x284))) {
                            k = 1;
                        }
                        R32(0x2A0) = 0;
                        R32(0x27C) = R32(0x284) + (-k & (v - R32(0x284)));
                        R32(0x280) = -k & R32(0x280);
                    }
                } else {
                    if (R32(0x294) == 0) {
                        v = R32(0x28C) + Fix_Mul64(R32(0x290), dt);
                    } else {
                        R32(0x2D4) += dt;
                        v = R32(0x298) + Fix_Mul64(R32(0x2D4), R32(0x290) - Fix_Mul64(R32(0x294), R32(0x2D4)) / 2);
                    }
                    R32(0x28C) = v;
                    if (ABS(R32(0x28C)) > 0x1921E) {
                        R32(0x28C) = R32(0x28C) > 0 ? 0x1921F : -0x1921F;
                        R32(0x294) = 0;
                        R32(0x290) = 0;
                    }
                    R32(0x2A0) = 0;
                }
                if (R32(0x248) != 0) {
                    v = R32(0x1E8) + Fix_Mul64(R32(0x248), dt);
                    if ((v < 0 && R32(0x1E8) >= 0) || (v > 0 && R32(0x1E8) < 1)) {
                        R32(0x248) = 0;
                        R32(0x1E8) = 0;
                    } else {
                        R32(0x1E8) = v;
                    }
                    k = *(s32*)(*(u8**)(r + 0x22C) + 0xE8);
                    R32(0x1E8) = CLAMP_LOHI(R32(0x1E8), -k, k);
                }
                f = RU32(0x238);
                if (f & 0x40) {
                    if (!(f & 0x18000) || (s32)(R32(0x290) ^ R32(0x28C)) < 0) {
                        R32(0x2AC) = 0;
                    } else {
                        k = R32(0x28C) < 0 ? -0x28000 : 0x28000;
                        if (R32(0x2AC) != k) {
                            R32(0x2D4) = 0;
                            R32(0x2B0) = R32(0x2A4);
                        }
                        R32(0x2AC) = k;
                        RU32(0x238) |= 0x20000;
                    }
                    v = ABS(R32(0x28C));
                    if (v > 0xB2B8 || (RU32(0x238) & 0x200000)) {
                        if (*(u32*)(o + 0x25C) < 2) {
                            *(u32*)(o + 0x228) |= 0x8000;
                        }
                        if (twin) {
                            p = *(u8**)(*(u8**)(r + 0x358) + 0x354);
                            if (*(u32*)(p + 0x25C) < 2) {
                                *(u32*)(p + 0x228) |= 0x8000;
                            }
                        }
                    }
                    if (v == 0x1921F) {
                        RU32(0x238) = (RU32(0x238) & ~0x238040) | 0x900;
                        Sfx_PlayWorld(R32(0xB8), R32(0xC0), (((GetRCnt(0xF2000002) & 0xFF) * 5) >> 8) + 0x32, 0);
                    }
                } else if (f & 0x20) {
                    jump = 0;
                    if (R32(0x358) != 0 && R32(0x440) != 0) {
                        jump = R32(0x2A4) > 0;
                    }
                    if (jump) {
                        R32(0x27C) = Fix_Mul64(FIX_DIV_SIGNED(R32(0x2B0) - R32(0x2A4), 0x595C) - 0x10000, 0x860A);
                    }
                    if (jump ? R32(0x2A4) == R32(0x2B0) : R32(0x27C) == 0) {
                        // Landing: bounce and downward tilt
                        // Приземлення: підстрибування і нахил вниз
                        R32(0x1E8) = R32(0x2A4) > 0 ? 0x80000 : -0x80000;
                        R32(0x2D8) = 0;
                        RS16(0x31C) = R32(0x210);
                        RS16(0x31E) = RS16(0x212);
                        RS16(0x320) = R32(0x214);
                        k = Fix_ArcSin(RS16(0x1C4) << 4);
                        lim = ((s16*)gSinCosTbl)[((0x4E3 - k) & 0xFFF) * 2 + 1];
                        if (R32(0x240) > 0x787EF) {
                            v = FIX_DIV_SIGNED(0x787EF, R32(0x240));
                            if ((s16)(v >> 4) >= lim) {
                                lim = v >> 4;
                            }
                        }
                        if (RS16(0x1C4) < lim || lim != RS16(0x1C4)) {
                            k = lim << 4;
                            RS16(0x1C4) = lim;
                            w[0] = RS16(0x1C2) << 4;
                            w[2] = RS16(0x1C6) << 4;
                            d = Fix_Mul64(w[0], w[0]) + Fix_Mul64(w[2], w[2]);
                            if (d < 6) {
                                w[0] = 0;
                                w[2] = 0x28F;
                                d = 6;
                            }
                            sq = SquareRoot12(FIX_DIV_SIGNED(0x10000 - Fix_Mul64(k, k), d));
                            RS16(0x1C2) = Fix_Mul64(sq << 2, w[0]) >> 4;
                            RS16(0x1C6) = Fix_Mul64(sq << 2, w[2]) >> 4;
                        }
                        RU32(0x238) = (RU32(0x238) & ~0x20) | 0x40A00;
                    } else if (!jump && (R32(0x2A4) == R32(0x2B0) || R32(0x240) == 0) && !(RU32(0x238) & 0x20000)) {
                        R32(0x284) = 0;
                        R32(0x280) = R32(0x27C) > 0 ? -0x48000 : 0x48000;
                        R32(0x248) = R32(0x1E8) > 0 ? -0x30000 : 0x30000;
                        RU32(0x238) |= 0x20000;
                    }
                    if (!jump && ((RU32(0x238) & 0x200) || (u32)R32(0x27C) < 0x860A ||
                                  (R32(0x27C) > -0x860A && R32(0x27C) < 0))) {
                        if (*(u32*)(o + 0x25C) < 2) {
                            *(u32*)(o + 0x228) |= 0x8000;
                        }
                        if (twin) {
                            p = *(u8**)(*(u8**)(r + 0x358) + 0x354);
                            if (*(u32*)(p + 0x25C) < 2) {
                                *(u32*)(p + 0x228) |= 0x8000;
                            }
                        }
                    }
                }
            }
        }
    }
    Racers_StepAirList(gRacersSliding);
    Racers_StepAirList(gRacersFalling);
    r = (u8*)gRacerList[0].first;
    for (i = *gRacerList[0].lastIndex; i >= 0; i--) {
        if (RU32(0x238) & 0x8001800) {
            Racer_MoveToListEnd(r, dt);
        }
        o = *(u8**)(r + 0x354);
        if (*(u32*)(o + 0x25C) > 1 && *(s16*)(o + 0x140) != 0) {
            Model_StepOffBike(o, dt);
        }
        if ((*(u8*)(*(u8**)(r + 0x354) + 0x23C) & 0x10)) {
            o = *(u8**)(*(u8**)(r + 0x358) + 0x354);
            if (*(u32*)(o + 0x25C) > 1 && *(s16*)(o + 0x140) != 0) {
                Model_StepOffBike(o, dt);
            }
        }
        r += gRacerList[0].stride;
    }
    Steer_UpdateList(gRacersStopped);
    Steer_UpdateList(gRacersSliding);

    // Wrecked (gRacersWrecked): rotation and braking
    // Розбиті (gRacersWrecked): обертання й гальмування
    FOR_LIST(n, gRacersWrecked) {
        r = (u8*)RACER_FROM_NODE(n);
        if (RU32(0x238) & 0x80000) {
            if (R32(0x280) != 0) {
                v = R32(0x2C4) + Fix_Mul64(R32(0x280), dt);
                k = 0x1921F;
                R32(0x2C4) = v;
                if (R32(0x358) != 0 && v > 0) {
                    k = 0x2CAE2;
                }
                R32(0x2C4) = CLAMP_LOHI(R32(0x2C4), -k, k);
                if (ABS(R32(0x2C4)) == k) {
                    R32(0x280) = 0;
                }
            }
            sk = 1;
            v = Vec3_DotS((s16*)(r + 0x328), (s16*)(r + 0x20A));
            ff = 0;
            if (!(RU32(0x238) & 0x100000)) {
                if (v < 1) {
                    ff = 1;
                }
            } else if (v >= 0) {
                ff = 1;
            }
            if (ff && Vec3_DotS((s16*)(r + 0x322), (s16*)(r + 0x20A)) < 0) {
                if (!(RU32(0x238) & 0x100000)) {
                    RU32(0x238) |= 0x100000;
                } else {
                    RU32(0x238) &= ~0x100000;
                }
                ff = 0;
            }
            v = R32(0x1E8);
            if (v == 0 || ff) {
                R32(0x1E8) = 0;
                v = Vec3_DotS((s16*)(r + 0x31C), (s16*)(r + 0x20A));
                if (ABS(v) < 0x199A) {
                    gte_ldopv1SV((r + 0x20A));
                    gte_ldopv2SV((r + 0x328));
                    gte_op12();
                    gte_stsv((r + 0x31C));
                } else {
                    Vec3S_AddScaled((s16*)(r + 0x31C), (s16*)(r + 0x20A), -v, w);
                    RS16(0x31C) = w[0] >> 4;
                    RS16(0x31E) = w[1] >> 4;
                    sk = 0;
                    RS16(0x320) = w[2] >> 4;
                }
                Vec3S_Normalize((s16*)(r + 0x31C));
                gte_ldopv1SV((r + 0x31C));
                gte_ldopv2SV((r + 0x20A));
                gte_op12();
                gte_stsv((r + 0x328));
                if (sk == 0) {
                    Vec3S_Normalize((s16*)(r + 0x328));
                    gte_ldopv1SV((r + 0x328));
                    gte_ldopv2SV((r + 0x31C));
                    gte_op12();
                    gte_stsv((r + 0x322));
                } else {
                    RS16(0x322) = RS16(0x20A);
                    RS16(0x324) = RS16(0x20C);
                    RS16(0x326) = RS16(0x20E);
                }
                v = R32(0x1E8);
            }
            if (v == 0 && R32(0x280) == 0 && sk) {
                RU32(0x238) |= 0x200000;
            }
            drag = 0;
        } else {
            if (R32(0x2D8) != 0) {
                v = R32(0x2D4) + dt;
                R32(0x2D4) = v;
                if (R32(0x2D8) < v) {
                    d = dt - (v - R32(0x2D8));
                    R32(0x2D8) = 0;
                } else {
                    d = dt;
                }
                if (R32(0x290) != 0) {
                    R32(0x2B4) += Fix_Mul64(R32(0x290), d);
                }
                if (R32(0x280) != 0) {
                    R32(0x2C4) += Fix_Mul64(R32(0x280), d);
                }
            }
            R32(0x1E8) = Fix_Mul64(0xFEB8, R32(0x1E8));
            drag = Fix_Mul64(gEnvTuning.brakeDrag, dt);
        }
        if (R32(0x1E8) != 0) {
            v = R32(0x268) + Fix_Mul64(R32(0x1E8), dt);
            R32(0x268) = v;
            if (v >= 0x6487E) {
                R32(0x268) = v - 0x6487E;
            } else if (v < -0x6487D) {
                R32(0x268) = v + 0x6487E;
            }
            k = ANG(R32(0x268));
            Vec3S_CombineToS((s16*)(r + 0x26C), (s16*)(r + 0x274), (s16*)(r + 0x328), SINCOS(k, 1), SINCOS(k, 0));
            Vec3S_CombineToS((s16*)(r + 0x26C), (s16*)(r + 0x274), (s16*)(r + 0x322), SINCOS(k, 1), -SINCOS(k, 0));
        }
        sa = SINCOS(0, 0);
        ca = SINCOS(0, 1);
        sb = SINCOS(ANG(R32(0x2B4)), 0);
        cb = SINCOS(ANG(R32(0x2B4)), 1);
        sc = SINCOS(ANG(R32(0x2C4)), 0);
        cc = SINCOS(ANG(R32(0x2C4)), 1);
        EULER_MAT(m, sb, cb, sa, ca, sc, cc);
        gte_SetRotMatrix(m);
        gte_ldclmv((r + 0x31C));
        gte_rtir();
        gte_stclmv((r + 0x1B0));
        gte_ldclmv((r + 0x31E));
        gte_rtir();
        gte_stclmv((r + 0x1B2));
        gte_ldclmv((r + 0x320));
        gte_rtir();
        gte_stclmv((r + 0x1B4));
        if (!(RU32(0x234) & 0x100000)) {
            R32(0x1C8) -= Fix_Mul64(drag, R32(0x1C8));
            R32(0x1CC) -= Fix_Mul64(drag, R32(0x1CC)) - Fix_Mul64(0x9D087, dt);
            R32(0x1D0) -= Fix_Mul64(drag, R32(0x1D0));
        }
        v = R32(0x1E0);
        SPEED_FROM_VEL();
        if (v > 0x8F0D7 && R32(0x1E0) < 0x8F0D8) {
            R32(0x1E0) = 0x8F0D8;
            Vec3_ScaleS(0x8F0D8, (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        }
        R32(0x2F4) += dt;
        Basis_OrthoFromZ(r);
    }
    FOR_LIST(n, gRacersOnTrack) { Bot_StepFar(RACER_FROM_NODE(n), dt); }
}
#undef R32
#undef RU32
#undef RS16
#undef FOR_LIST
#undef RECIP2
#undef SINCOS
#undef ANG
#undef SPEED_FROM_VEL
#undef EULER_MAT
