// Draft (solo, 2026-10-28): 21 structural of 705 (was 29; 2026-10-29 — the minus in 0x204–0x208 in natural order). The
// first part (the plane ahead — gResElemStates or 0x154/ Route_FindEdge) is shared with func_800976C4 and has the same
// flaw: GCC keeps e + 0x10 in an s-register across the Vec3_DotS call, the original computes the address twice (the
// argument and nrm after the branches merge). Also: the original re-reads 0x228 after `|= 2`.
// The branches (0x800, &1, 0x10) are in the original's order.
// Wall hit of r: if there is a plane ahead — bit 2 in 0x228, normal in 0x26E, speed 0; without 0x800 and 0x100000 — a
// new bounce (0x258 = 0.5, 0x204 = ±normal, direction 0x20000/0x40000); in state 0x25C = 3 — sound, speed and
// func_8008F754/Model_StepAnim; otherwise rotation of 0x204 by 0x1E8·dt, the basis, a direction check towards 0x254,
// movement or Model_StepSlide; after the hit (or state 4) — basis 0x1B0 from 0x210
// Чернетка (соло, 2026-10-28): 21 структурна з 705 (було 29; 2026-10-29 — мінус у 0x204–0x208 у природному порядку).
// Перша частина (площина попереду — gResElemStates чи 0x154/ Route_FindEdge) спільна з func_800976C4 і має ту саму ваду:
// GCC тримає e + 0x10 у s-регістрі через виклик Vec3_DotS, оригінал рахує адресу двічі (аргумент і nrm після злиття
// гілок). Ще: оригінал перечитує 0x228 після `|= 2`. Гілки (0x800, &1, 0x10) — у порядку оригіналу.
// Удар об стіну r: якщо площина попереду — біт 2 у 0x228, нормаль у 0x26E, швидкість 0; без 0x800 і 0x100000 — новий
// відскок (0x258 = 0.5, 0x204 = ±нормаль, напрям 0x20000/0x40000); у стані 0x25C = 3 — звук, швидкість і
// func_8008F754/Model_StepAnim; інакше поворот 0x204 на 0x1E8·dt, базис, перевірка напрямку до 0x254, рух або
// Model_StepSlide; після удару (чи стану 4) — базис 0x1B0 з 0x210
void func_8008F754(u8* r, s32 dt, s32* p);
s32 Model_StepSlide(u8* r);
void Racer_AnalogSteer(u8* r, s32 x);
void Model_StartSlide(u8* r);

void func_80097BCC(u8* r, s32 dt) {
    s32 face;
    s32 hit;
    s16* nrm;
    u8* e;
    u8* s;
    s32 dx;
    s32 dz;
    s32 t;
    s32 v;
    s32 d;
    u32 f;
    s32 k;
    s32 res;
    u32 ang;
    s32 dv[3];
    s16 neg[3];
    u8 lo;

    if (!(*(u32*)(r + 0x228) & 0x18)) {
        face = 0;
        hit = 0;
        nrm = NULL;
        if (((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) {
            e = gResElemStates + *(u16*)(*(u8**)(r + 0x254) + 0xAC) * 28;
            if (*(s16*)(e + 0x16) != 0 && *(s32*)e == *(s32*)(r + 0x168)) {
                dx = (*(s32*)(e + 4) - *(s32*)(r + 0xB8)) >> 16;
                dz = (*(s32*)(e + 0xC) - *(s32*)(r + 0xC0)) >> 16;
                dx = ABS(dx);
                dz = ABS(dz);
                if (dx < dz) {
                    t = dx;
                    dx = dz;
                    dz = t;
                }
                t = dz + (dz >> 1);
                if (dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6) < 0x32) {
                    if (Vec3_DotS((s16*)(r + 0x1C2), (s16*)(e + 0x10)) <= 0) {
                        face = *(s16*)(e + 0x10) * ((*(s32*)(e + 4) - *(s32*)(r + 0xB8)) >> 16) +
                                   *(s16*)(e + 0x14) * ((*(s32*)(e + 0xC) - *(s32*)(r + 0xC0)) >> 16) >
                               0;
                    }
                    nrm = (s16*)(e + 0x10);
                }
            }
        }
        if ((*(u32*)(r + 0x184) & 1) && *(s32*)(r + 0x174) != 0 && !((*(u32*)(r + 0x24) >> 9) & 1)) {
            s = *(u8**)(r + 0x154);
            v = *(s32*)(r + 0x158);
            lo = s[0x31];
            if ((v > 0 ? s[0x30] : lo) != 0) {
                d = Vec3_DotS((s16*)(r + 0x1C2), (s16*)(*(u8**)(r + 0x154) + 2));
                hit = 0;
                s = *(u8**)(r + 0x154);
                if ((v > s[0x30] << 15 && d > 0) || (v < -(s[0x31] << 15) && d < 0)) {
                    hit = 1;
                }
                if (hit) {
                    nrm = (s16*)(*(u8**)(r + 0x154) + 2);
                    if (d > 0) {
                        neg[0] = -nrm[0];
                        neg[1] = -nrm[1];
                        neg[2] = -nrm[2];
                        nrm = neg;
                    }
                }
            } else {
                e = Route_FindEdge(r);
                if (e != NULL) {
                    hit = 0;
                    if (Vec3_DotS((s16*)(r + 0x1C2), (s16*)(e + 0x10)) <= 0) {
                        hit = *(s16*)(e + 0x10) * ((*(s32*)(e + 4) - *(s32*)(r + 0xB8)) >> 16) +
                                  *(s16*)(e + 0x14) * ((*(s32*)(e + 0xC) - *(s32*)(r + 0xC0)) >> 16) >
                              0;
                    }
                    if (hit) {
                        nrm = (s16*)(e + 0x10);
                    }
                }
            }
        }
        if (hit || face) {
            *(u32*)(r + 0x228) |= 2;
            f = *(u32*)(r + 0x228);
            *(s16*)(r + 0x26E) = nrm[0];
            *(s16*)(r + 0x270) = nrm[1];
            *(s16*)(r + 0x272) = nrm[2];
            *(s32*)(r + 0x1E0) = 0;
            *(s32*)(r + 0x1D0) = 0;
            *(s32*)(r + 0x1CC) = 0;
            *(s32*)(r + 0x1C8) = 0;
            if (f & 0x800) {
                *(u32*)(r + 0x228) = (f & ~0x100100) | 0x80;
            } else if (!(f & 0x100000)) {
                *(u32*)(r + 0x228) = f | 0x100001;
                *(s32*)(r + 0x258) = Fix_Div(0x40000, 0x80000);
                k = Vec3_DotS(nrm, (s16*)(r + 0x204));
                *(s16*)(r + 0x204) = nrm[0];
                *(s16*)(r + 0x206) = nrm[1];
                *(s16*)(r + 0x208) = nrm[2];
                *(u32*)(r + 0x228) &= ~0x60000;
                if (k < 0) {
                    *(s16*)(r + 0x204) = -*(s16*)(r + 0x204);
                    *(s16*)(r + 0x206) = -*(s16*)(r + 0x206);
                    *(s16*)(r + 0x208) = -*(s16*)(r + 0x208);
                    *(u32*)(r + 0x228) |= 0x40000;
                } else {
                    *(u32*)(r + 0x228) |= 0x20000;
                }
                *(s32*)(r + 0x1E8) = 0;
            }
        }
    }
    if (*(s32*)(r + 0x25C) == 3) {
        if (((((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers))
             || (r[0x23C] & 0x20))
            && *(s32*)(r + 0x1E0) > 0x30000) {
            ObjNode_AddKind7((TrackObj*)r, 3, 300, 1);
        }
        if (*(u32*)(r + 0x228) & 1) {
            Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        }
        func_8008F754(r, dt, (s32*)(r + 0x258));
        Mat3_CopyS(9, (u16*)(r + 0x1B0), (u16*)(r + 0x204));
        res = Model_StepAnim(r);
        if (*(u32*)(r + 0x228) & 0x80000) {
            res = 0;
        }
    } else {
        if (*(s32*)(r + 0x1E8) != 0) {
            ang = (u32)(Fix_Mul64(*(s32*)(r + 0x1E8), dt) * 0xA3) >> 14;
            Vec3S_CombineToS((s16*)(r + 0x210), (s16*)(r + 0x204), (s16*)(r + 0x204), -Trig_SinInl(ang), Trig_CosInl(ang));
        }
        if (*(u32*)(r + 0x228) & 1) {
            gte_ldopv1SV(r + 0x204);
            gte_ldopv2SV(r + 0x20A);
            gte_op12();
            gte_stsv(r + 0x210);
            if (Vec3S_Normalize((s16*)(r + 0x210)) == 0) {
                Racer_ResetBasis(r);
            }
            gte_ldopv1SV(r + 0x20A);
            gte_ldopv2SV(r + 0x210);
            gte_op12();
            gte_stsv(r + 0x204);
            *(s16*)(r + 0x1C4) = -FIX_DIV_SIGNED(Fix_Mul64(*(s16*)(r + 0x1C2) << 4, *(s16*)(r + 0x20A) << 4)
                                                     + Fix_Mul64(*(s16*)(r + 0x1C6) << 4, *(s16*)(r + 0x20E) << 4),
                                                 *(s16*)(r + 0x20C) << 4) >> 4;
            if (Vec3S_Normalize((s16*)(r + 0x1C2)) == 0) {
                Racer_ResetBasis(r);
            }
        } else if (*(s32*)(r + 0x1E8) != 0) {
            if (Vec3S_Normalize((s16*)(r + 0x204)) == 0) {
                Racer_ResetBasis(r);
            }
            gte_ldopv1SV(r + 0x204);
            gte_ldopv2SV(r + 0x20A);
            gte_op12();
            gte_stsv(r + 0x210);
        }
        f = *(u32*)(r + 0x228);
        if (f & 0x10) {
            Vec3_AddScaledS((s32*)(r + 0x1C8), (s16*)(r + 0x204), *(s32*)(r + 0x1E4), (s32*)(r + 0xB8));
        } else {
            if (f & 0x60000) {
                *(u32*)(r + 0x228) = f & ~0x600;
                if (f & 0x20000) {
                    *(u32*)(r + 0x228) |= 0x400;
                } else {
                    *(u32*)(r + 0x228) |= 0x200;
                }
                dv[0] = *(s32*)(*(u8**)(r + 0x254) + 0xB8) - *(s32*)(r + 0xB8);
                dv[1] = *(s32*)(*(u8**)(r + 0x254) + 0xBC) - *(s32*)(r + 0xBC);
                dv[2] = *(s32*)(*(u8**)(r + 0x254) + 0xC0) - *(s32*)(r + 0xC0);
                f = *(u32*)(r + 0x228);
                if ((f & 0x800)
                    || Fix_MulInl(dv[0], *(s16*)(r + 0x210) << 4) + Fix_MulInl(dv[1], *(s16*)(r + 0x212) << 4)
                               + Fix_MulInl(dv[2], *(s16*)(r + 0x214) << 4)
                           > 0) {
                    *(u32*)(r + 0x228) = f & ~0x60000;
                }
            }
            if (gAnimDefs[*(u16*)(r + 0x220)][1] == 8) {
                Racer_AnalogSteer(r, dt);
            }
        }
        res = Model_StepSlide(r);
    }
    if (res != 0) {
        Model_StartSlide(*(u8**)(r + 0x254));
    }
    if (*(s32*)(r + 0x25C) == 4 || res != 0) {
        *(s16*)(r + 0x1B2) = 0;
        *(s16*)(r + 0x1C2) = *(s16*)(r + 0x210);
        *(s16*)(r + 0x1C4) = *(s16*)(r + 0x212);
        *(s16*)(r + 0x1C6) = *(s16*)(r + 0x214);
        *(s16*)(r + 0x1B0) = *(s16*)(r + 0x214);
        *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x210);
        if (Vec3S_Normalize((s16*)(r + 0x1B0)) == 0) {
            *(s16*)(r + 0x1B0) = 0x1000;
            *(s16*)(r + 0x1B4) = 0;
        }
        *(s16*)(r + 0x1B8) = 0x1000;
        *(s16*)(r + 0x1BE) = 0;
        *(s16*)(r + 0x1B6) = 0;
        *(s16*)(r + 0x1BA) = 0;
        *(s16*)(r + 0x1BC) = -*(s16*)(r + 0x1B4);
        *(s16*)(r + 0x1C0) = *(s16*)(r + 0x1B0);
    }
    *(u32*)(r + 0x228) &= ~1;
}
