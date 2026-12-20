// Racer_UpdateKnockdown (G): 118 structural differences (2026-10-29, from Ghidra). The order of cases in the code is
// 0x26, 0x2A, 0x27, 0x28, 0x29 (per the asm layout); clamps are `v > C ? v : C`; the store of 0x41 to 0x244 is in every
// case with break. Remaining: the bone quaternion rotation (in the original q is read through a pointer with lhu + sign
// extension, sine/cosine with `lh` and `<< 18 >> 16`), `-rev & 0x100` (ours sll 8), the order of the initial
// assignments, the gAnimDefs address.
// Racer_UpdateKnockdown (G): 118 структурних розбіжностей (2026-10-29, з Ghidra). Порядок випадків у коді — 0x26, 0x2A,
// 0x27, 0x28, 0x29 (за розкладкою asm); обмеження — `v > C ? v : C`; запис 0x41 у 0x244 — у кожному випадку з break.
// Лишилось: поворот кватерніона кістки (в оригіналі q читається через вказівник lhu + розширення знака, синус/косинус —
// `lh` і `<< 18 >> 16`), `-rev & 0x100` (у нас sll 8), порядок початкових присвоєнь, адреса gAnimDefs.
void Model_PoseFallSide(u8* r, s32* out);
void Model_PoseFallBack(u8* r, s32* out);
void Model_PoseFallFront(u8* r, s32* out);
void ModelInst_GetTracks(u8* p, u16* v);
void ModelInst_SetTracks(u8* p, u16* v);

// Direction of r (0x1C2) — its own saved one (0x1C8, bit 0x200000 in 0x228) or the direction of opponent o
// Напрямок r (0x1C2) — власний збережений (0x1C8, біт 0x200000 у 0x228) або напрямок суперника o
static inline void Fall_SetDir(u8* r, u8* o) {
    if (*(u32*)(r + 0x228) & 0x200000) {
        *(s16*)(r + 0x1C2) = *(s16*)(r + 0x1C8);
        *(s16*)(r + 0x1C4) = *(s16*)(r + 0x1CA);
        *(s16*)(r + 0x1C6) = *(s16*)(r + 0x1CC);
    } else {
        *(s16*)(r + 0x1C2) = *(s16*)(o + 0x1C2);
        *(s16*)(r + 0x1C4) = *(s16*)(o + 0x1C4);
        *(s16*)(r + 0x1C6) = *(s16*)(o + 0x1C6);
    }
}

// Turns direction 0x1C2 in the XZ plane by a small angle (sin ≈ 0x165 / 0x1000)
// Повертає напрямок 0x1C2 у площині XZ на малий кут (sin ≈ 0x165 / 0x1000)
static inline void Fall_Turn(u8* r) {
    *(s16*)(r + 0x1C2) += *(s16*)(r + 0x1C6) * 0x165 >> 12;
    *(s16*)(r + 0x1C6) -= *(s16*)(r + 0x1C2) * 0x165 >> 12;
}

// Fall of racer r after a hit (state 0x220: 0x26 — knocked off, 0x27/0x59, 0x28/0x58, 0x29/0x5A, 0x2A/0x5B — different
// hits) from opponent o (0x254, and with bit 5 in 0x23C — its bike 0x358): preparation func_8008E…, direction and speed
// 0x1E0 / 0x1C8 from o, basis 0x1B0..0x1BC via GTE OP, for players — hit flags in gPlayers and Sfx_PlayVoice. Then
// rotates model bone 0x21C around the axes by yaw and roll (quaternion, ModelInst_GetTracks/36C) and starts animation anim
// (Racer_PlayAnim) at speed spd
// Падіння гонщика r після удару (стан 0x220: 0x26 — злетів, 0x27/0x59, 0x28/0x58, 0x29/0x5A, 0x2A/0x5B — різні удари)
// від суперника o (0x254, а з бітом 5 у 0x23C — його мотоцикл 0x358): підготовка func_8008E…, напрямок і швидкість
// 0x1E0 / 0x1C8 від o, базис 0x1B0..0x1BC через GTE OP, для гравців — прапорці удару в gPlayers і Sfx_PlayVoice. Потім
// обертає кістку моделі 0x21C навколо осей на yaw і roll (кватерніон, ModelInst_GetTracks/36C) і запускає анімацію anim
// (Racer_PlayAnim) зі швидкістю spd
void Racer_UpdateKnockdown(u8* r) {
    u16 q[4];
    s16 q2[4];
    s32 spd;
    s32 roll;
    u32 alt;
    u8* o;
    u32 fl;
    s32 yaw;
    u32 rev;
    u32 anim;
    s32 v;
    s32 t;
    u32 ex;
    u16 id;
    s32 c;
    s32 s;
    s16* tbl;

    alt = (r[0x23C] >> 5) & 1;
    if (alt) {
        o = *(u8**)(*(u8**)(r + 0x254) + 0x358);
        *(s32*)(o + 0x2D4) = 0;
    } else {
        o = *(u8**)(r + 0x254);
    }
    fl = 1;
    spd = 10;
    roll = 0;
    yaw = 0;
    *(s32*)(r + 0x1E8) = 0;
    *(s32*)(r + 0x244) = gEnvTuning.brakeDrag;
    rev = (*(u32*)(r + 0x228) >> 27) & 1;
    tbl = (s16*)gSinCosTbl;
    switch (*(u16*)(r + 0x220)) {
    case 0x26:
        v = *(s32*)(r + 0x1E0);
        *(u32*)(r + 0x228) &= ~0x40000000;
        v = v > 0x30000 ? v : 0x30000;
        *(s32*)(r + 0x1E0) = v;
        anim = 0x33;
        if (v > 0x140000) {
            anim = 0x30;
        }
        if (*(u32*)(r + 0x228) & 0x8000000) {
            fl |= 0x182;
        } else {
            fl |= 0x82;
        }
        Model_PoseFallSide(r, NULL);
        Fall_SetDir(r, o);
        *(s32*)(r + 0x1E0) = Fix_Mul64(anim == 0x30 ? 0xD999 : 0xE666, *(s32*)(o + 0x1E0));
        Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        *(s16*)(r + 0x1B6) = *(s16*)(o + 0x20A);
        *(s16*)(r + 0x1B8) = *(s16*)(o + 0x20C);
        *(s16*)(r + 0x1BA) = *(s16*)(o + 0x20E);
        *(s16*)(r + 0x1BC) = *(s16*)(r + 0x1C2);
        *(s16*)(r + 0x1BE) = *(s16*)(r + 0x1C4);
        *(s16*)(r + 0x1C0) = *(s16*)(r + 0x1C6);
        gte_ldopv1SV(r + 0x1B6);
        gte_ldopv2SV(r + 0x1BC);
        gte_op12();
        gte_stsv(r + 0x1B0);
        if (Vec3S_Normalize((s16*)(r + 0x1B0)) == 0) {
            Racer_ResetBasis(r);
        }
        *(s32*)(r + 0x258) = 0x30000;
        *(s32*)(r + 0x1FC) = 0;
        break;
    case 0x2A:
    case 0x5B:
        *(u32*)(r + 0x228) |= 0x40000000;
        Racer_SnapToModel(r, NULL);
        Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        *(s16*)(r + 0x1B6) = *(s16*)(o + 0x20A);
        fl |= 0x82;
        *(s16*)(r + 0x1B8) = *(s16*)(o + 0x20C);
        *(s16*)(r + 0x1BA) = *(s16*)(o + 0x20E);
        *(s16*)(r + 0x1BC) = *(s16*)(r + 0x1C2);
        *(s16*)(r + 0x1BE) = *(s16*)(r + 0x1C4);
        *(s16*)(r + 0x1C0) = *(s16*)(r + 0x1C6);
        gte_ldopv1SV(r + 0x1B6);
        gte_ldopv2SV(r + 0x1BC);
        gte_op12();
        gte_stsv(r + 0x1B0);
        Vec3S_Normalize((s16*)(r + 0x1B0));
        gte_ldopv1SV(r + 0x1BC);
        gte_ldopv2SV(r + 0x1B0);
        gte_op12();
        gte_stsv(r + 0x1B6);
        yaw = 0x400 - Fix_ArcSin(Vec3_DotS((s16*)(r + 0x1C2), (s16*)(o + 0x1BC)));
        if (yaw >= 0x2AB) {
            anim = 0x2E;
        } else {
            spd = 0x14;
            anim = 0x30;
            if (rev == 0) {
                fl |= 0x100;
            }
        }
        Sfx_PlayVoice(*(u16*)(o + 0xAC), 1);
        if (!alt && *(u16*)(o + 0xAC) < gGameState->numPlayers) {
            gPlayers[*(u16*)(o + 0xAC)].flags |= ((*(u32*)(r + 0x228) & 0x10000) ? 0xE000000 : 0x6000000) | 0x80;
        }
        break;
    case 0x27:
    case 0x59:
        fl |= -rev & 0x100;
        anim = 0x30;
        spd = 0x28;
        *(u32*)(r + 0x228) |= 0x40000000;
        if (alt) {
            spd = 0x19;
        }
        Model_PoseFallBack(r, NULL);
        *(s16*)(r + 0x1B0) = *(s16*)(o + 0x1BC);
        *(s16*)(r + 0x1B2) = *(s16*)(o + 0x1BE);
        *(s16*)(r + 0x1B4) = *(s16*)(o + 0x1C0);
        *(s16*)(r + 0x1BC) = *(s16*)(o + 0x1B0);
        *(s16*)(r + 0x1BE) = *(s16*)(o + 0x1B2);
        *(s16*)(r + 0x1C0) = *(s16*)(o + 0x1B4);
        *(s16*)(r + 0x1B6) = *(s16*)(o + 0x1B6);
        *(s16*)(r + 0x1B8) = *(s16*)(o + 0x1B8);
        *(s16*)(r + 0x1BA) = *(s16*)(o + 0x1BA);
        if (rev) {
            *(s16*)(r + 0x1B0) = -*(s16*)(r + 0x1B0);
            *(s16*)(r + 0x1B2) = -*(s16*)(r + 0x1B2);
            *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1B4);
        } else {
            *(s16*)(r + 0x1BC) = -*(s16*)(r + 0x1BC);
            *(s16*)(r + 0x1BE) = -*(s16*)(r + 0x1BE);
            *(s16*)(r + 0x1C0) = -*(s16*)(r + 0x1C0);
        }
        yaw = 0x400;
        if (*(u32*)(o + 0x238) & 0x140) {
            *(s32*)(r + 0x1E0) = 0x50000;
        } else {
            *(s32*)(r + 0x1E0) = Fix_Mul64(0x13333, *(s32*)(o + 0x1E0));
        }
        Fall_SetDir(r, o);
        if (alt) {
            Fall_Turn(r);
        }
        t = Fix_ArcSin(*(s16*)(r + 0x1C4) << 4);
        func_8007E868((s16*)(r + 0x1C2), *(s32*)(r + 0x1E0), tbl[(((0x471 - t) & 0xFFF) << 1) | 1], 0x633B6);
        Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        Sfx_PlayVoice(*(u16*)(o + 0xAC), 1);
        if (!alt && *(u16*)(o + 0xAC) < gGameState->numPlayers) {
            gPlayers[*(u16*)(o + 0xAC)].flags |= 0x6000080;
        }
        *(s32*)(r + 0x244) = 0x41;
        break;
    case 0x28:
    case 0x58:
        fl |= 0x82;
        *(u32*)(r + 0x228) |= 0x40000000;
        func_8008E50C(r);
        Fall_SetDir(r, o);
        if (alt) {
            Fall_Turn(r);
        }
        if (*(u32*)(r + 0x228) & 0x10000) {
            func_8007E868((s16*)(r + 0x1C2), 0, -0xB34, 0);
            v = *(s32*)(r + 0x1E0) / 3;
            *(s32*)(r + 0x1E0) = v;
            v = v > 0x50000 ? v : 0x50000;
            *(s32*)(r + 0x1E0) = v;
        } else {
            t = Fix_ArcSin(*(s16*)(r + 0x1C4) << 4);
            func_8007E868((s16*)(r + 0x1C2), *(s32*)(r + 0x1E0), tbl[(((0x471 - t) & 0xFFF) << 1) | 1], 0x633B6);
            roll = Fix_ArcSin(Vec3_DotS((s16*)(r + 0x1BC), (s16*)(r + 0x1C2))) - 0x400;
        }
        *(s16*)(r + 0x1B6) = *(s16*)(o + 0x20A);
        *(s16*)(r + 0x1B8) = *(s16*)(o + 0x20C);
        *(s16*)(r + 0x1BA) = *(s16*)(o + 0x20E);
        gte_ldopv1SV(r + 0x1B6);
        gte_ldopv2SV(r + 0x1C2);
        gte_op12();
        gte_stsv(r + 0x1B0);
        if (Vec3S_Normalize((s16*)(r + 0x1B0)) == 0) {
            Racer_ResetBasis(r);
        }
        gte_ldopv1SV(r + 0x1B0);
        gte_ldopv2SV(r + 0x1B6);
        gte_op12();
        gte_stsv(r + 0x1BC);
        Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        ex = -1;
        if (*(u8*)(*(u8**)(o + 0x354) + 0x23C) & 0x10) {
            if (alt) {
                id = *(u16*)(*(u8**)(o + 0x354) + 0x220);
            } else {
                id = *(u16*)(*(u8**)(*(u8**)(o + 0x358) + 0x354) + 0x220);
            }
            if (gAnimDefs[id][1] == 6) {
                ex = id;
            }
        }
        do {
            t = Rand_Next() % 3;
            anim = (t == 0 ? 0x31 : 0x2E) + (t == 1);
        } while (anim == ex);
        if (anim == 0x2F) {
            spd = 0x14;
        }
        Sfx_PlayVoice(*(u16*)(o + 0xAC), 1);
        if (!alt && *(u16*)(o + 0xAC) < gGameState->numPlayers) {
            gPlayers[*(u16*)(o + 0xAC)].flags |= ((*(u32*)(r + 0x228) & 0x10000) ? 0xE000000 : 0x6000000) | 0x80;
        }
        *(s32*)(r + 0x244) = 0x41;
        break;
    case 0x29:
    case 0x5A:
        fl |= 0x82;
        anim = 0x2B;
        *(u32*)(r + 0x228) |= 0x40000000;
        Model_PoseFallFront(r, NULL);
        Fall_SetDir(r, o);
        *(s16*)(r + 0x1BC) = *(s16*)(r + 0x1C2);
        *(s16*)(r + 0x1BE) = *(s16*)(r + 0x1C4);
        *(s16*)(r + 0x1C0) = *(s16*)(r + 0x1C6);
        if (*(s32*)(o + 0x1E0) > 0x50000) {
            *(s32*)(r + 0x1E0) = Fix_Mul64(0x8000, *(s32*)(o + 0x1E0));
        } else {
            *(s16*)(r + 0x1C2) = -*(s16*)(r + 0x1C2);
            *(s16*)(r + 0x1C4) = -*(s16*)(r + 0x1C4);
            *(s16*)(r + 0x1C6) = -*(s16*)(r + 0x1C6);
            *(s32*)(r + 0x1E0) = 0x50000 - *(s32*)(o + 0x1E0);
        }
        Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        *(s16*)(r + 0x1B2) = 0;
        *(s16*)(r + 0x1B0) = *(s16*)(r + 0x1C0);
        *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1BC);
        if (Vec3S_Normalize((s16*)(r + 0x1B0)) == 0) {
            Racer_ResetBasis(r);
        }
        gte_ldopv1SV(r + 0x1BC);
        gte_ldopv2SV(r + 0x1B0);
        gte_op12();
        gte_stsv(r + 0x1B6);
        Sfx_PlayVoice(*(u16*)(o + 0xAC), 1);
        if (!alt && *(u16*)(o + 0xAC) < gGameState->numPlayers && (*(u32*)(o + 0x238) & 0x200)) {
            gPlayers[*(u16*)(o + 0xAC)].flags |= (*(u32*)(r + 0x228) & 0x10000) ? 0xE000000 : 0x6000000;
        }
        break;
    default:
        anim = *(u16*)(r + 0x220);
        break;
    }
    Model_CopyRoute(r);
    if (!alt && *(u16*)(o + 0xAC) < gGameState->numPlayers) {
        Replay_SetRacer(*(u16*)(o + 0xAC), (s32)r);
    }
    if (yaw != 0) {
        ModelInst_GetTracks(*(u8**)(r + 0x21C), q);
        c = (s16)(tbl[((yaw / 2 & 0xFFF) << 1) | 1] << 2);
        s = (s16)(tbl[(yaw / 2 & 0xFFF) << 1] << 2);
        q2[3] = (c * (s16)q[3] >> 14) - (s * (s16)q[1] >> 14);
        q2[1] = (c * (s16)q[1] >> 14) + (s * (s16)q[3] >> 14);
        q2[2] = (c * (s16)q[2] >> 14) - (s * (s16)q[0] >> 14);
        q2[0] = (c * (s16)q[0] >> 14) + (s * (s16)q[2] >> 14);
        ModelInst_SetTracks(*(u8**)(r + 0x21C), (u16*)q2);
    }
    if (roll != 0) {
        ModelInst_GetTracks(*(u8**)(r + 0x21C), q);
        c = (s16)(tbl[((roll / 2 & 0xFFF) << 1) | 1] << 2);
        s = (s16)(tbl[(roll / 2 & 0xFFF) << 1] << 2);
        q2[3] = (c * (s16)q[3] >> 14) - (s * (s16)q[0] >> 14);
        q2[1] = (c * (s16)q[1] >> 14) - (s * (s16)q[2] >> 14);
        q2[2] = (c * (s16)q[2] >> 14) + (s * (s16)q[1] >> 14);
        q2[0] = (c * (s16)q[0] >> 14) + (s * (s16)q[3] >> 14);
        ModelInst_SetTracks(*(u8**)(r + 0x21C), (u16*)q2);
    }
    Racer_PlayAnim((u16)anim, (Racer*)r, fl | 0x800 | spd << 16);
    Model_SnapToGround(r);
    Obj_BoxVerts(r);
    r[0x217] = 0;
    *(u32*)(r + 0x228) = (*(u32*)(r + 0x228) & ~0x270000) | 1;
}
