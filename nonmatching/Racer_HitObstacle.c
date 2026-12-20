// Racer_HitObstacle (ovl_g): 28 structural differences — branches and calls as in the original (the state condition
// inverted, as laid out in the original; the original reads the animation length and threshold 0x10 before the checks;
// tbl = gSinCosTbl separately, as in Racer_Bounce).
// Remaining: the load order in the length expression, the Rand_Next copy in v0, MAX(spd0, force) and lui scheduling.
// Permuter (20 min): useful hints (tbl, AnimEv) applied, the rest are hacks. The normal in 0x204..0x208 is written
// directly from n[] and flipped by re-reading the fields (as in the original: a copy before negu), 489 → 472
// instructions
// Racer_HitObstacle (ovl_g): 28 структурних розбіжностей — гілки й виклики як в оригіналі (умова стану обернена, як
// розкладено в оригіналі; довжину анімації й поріг 0x10 оригінал читає до перевірок; tbl = gSinCosTbl окремо, як у
// Racer_Bounce). Лишилися порядок завантажень у виразі довжини, копія Rand_Next у v0, MAX(spd0, force) і планування
// lui. Permuter (20 хв): корисні підказки (tbl, AnimEv) застосовано, решта — хаки. Нормаль у 0x204..0x208 пишеться прямо
// з n[] і розвертається через перечитування полів (як в оригіналі: копія перед negu), 489 → 472 інструкцій
void Racer_HitRumble(u8* r, u8* a, s32 b, s32 c, s32 d);

// Hit of r against an obstacle with normal n and force force (dir — direction of travel, hit — the object hit, mode ≠ 0
// — forced). A strong hit (or already airborne, bit 0x40000000 in 0x228): outside states 0x3C..0x3F — a fall animation
// (0x3C..0x3F by the angle of dir to 0x1BC, or 0x43/0x44 after the current one) or a bounce (force ≥ 0x8F0D9: speed
// 1.1·force, random deviation of the direction, a new basis and animation 0x2B/0x2E..0x31); in the air — alignment to
// the normal. A weak hit of a human player against a wall (dot(n, 0x1C2) < 0) — push away from n (0x204, 0x258). A stop
// zeroes the speed; after the player falls — Racer_HitRumble.
// Returns 1 if a fall has started
// Удар r об перешкоду з нормаллю n силою force (dir — напрямок руху, hit — об'єкт удару, mode ≠ 0 — примусово). Сильний
// удар (або вже в повітрі, біт 0x40000000 у 0x228): поза станом 0x3C..0x3F — анімація падіння (0x3C..0x3F за кутом dir
// до 0x1BC або 0x43/0x44 після поточної) чи відскок (force ≥ 0x8F0D9: швидкість 1.1·force, випадкове відхилення
// напрямку, новий базис і анімація 0x2B/0x2E..0x31); у повітрі — вирівнювання за нормаллю. Слабкий удар гравця-людини
// об стіну (dot(n, 0x1C2) < 0) — відштовхування від n (0x204, 0x258). Зупинка обнуляє швидкість; після падіння
// гравця — Racer_HitRumble. Повертає 1, якщо почалося падіння
s32 Racer_HitObstacle(u8* r, s16* n, s32 force, s16* dir, u8* hit, s32 mode) {
    u8* o;
    s32 bounce;
    s32 stop;
    s32 res;
    s32 spd0;
    s32 st;
    s32 half;
    s32 lim;
    s32 d;
    s32 pos;
    s32 x;
    s32 a;
    u32 k;
    u32 f;
    u8* m;
    u8* pl;
    u8* tbl;
    u16 s;

    o = NULL;
    if ((*(u16*)(r + 0xAC) >> 5) == 1) {
        o = r;
    }
    bounce = 0;
    stop = 0;
    res = 0;
    spd0 = *(s32*)(r + 0x1E0);
    if ((*(u32*)(r + 0x228) & 0x40000000) || force > 0x23C36 || mode != 0) {
        if ((u32)(*(u16*)(r + 0x220) - 0x3C) < 4 && mode == 0) {
            goto end;
        }
        if (gAnimDefs[*(u16*)(r + 0x220)][1] == 5) {
            Racer_UpdateKnockdown(o);
        }
        res = 1;
        if (*(u32*)(r + 0x228) & 0x40000000) {
            a = Obj_AlignToNormal(r, n, 0x80000);
            if (a == 2) {
                if (*(u16*)(r + 0x220) != 0x2B) {
                    Racer_PlayAnim(0x2B, (Racer*)r, 3);
                }
            } else if (a == 0) {
                res = 0;
            }
        } else {
            m = *(u8**)(r + 0x21C);
            half = *(u16*)((*(u8***)(*(u8**)(m + 0x28) + 4))[(*(AnimEv**)(m + 4))[*(s32*)(m + 0xC)].id] + 0x10) - 1;
            lim = *(s32*)(m + 0x10);
            if (mode != 0 || (st = *(u16*)(r + 0x220)) == 0x43 || st == 0x44 ||
                ((u32)(st - 0x45) < 2 && (s16)half / 2 > lim)) {
                if ((u32)(*(u16*)(r + 0x220) - 0x43) >= 2 || ModelEv_IsDone(*(u8**)(r + 0x21C))) {
                    s = *(u16*)(r + 0x220);
                    st = (s == 0x46 || s == 0x33 || s == 0x2D || s == 0x3D || s == 0x3E || s == 0x44 || s == 0x39 ||
                          s == 0x35) +
                         0x43;
                    goto anim;
                }
                stop = 1;
            } else if (force >= 0x8F0D9) {
                bounce = 1;
            } else {
                stop = 1;
                if (!(*(u32*)(r + 0x228) & 0x20000000)) {
                    d = Vec3_DotS(dir, (s16*)(r + 0x1BC));
                    if (d > 0) {
                        st = 0x3D;
                        if (ABS(d) >= 0x4000) {
                            st = 0x3C;
                        }
                    } else {
                        st = 0x3E;
                        if (ABS(d) < 0x4000) {
                            st = 0x3F;
                        }
                    }
                anim:
                    Racer_PlayAnim(st, (Racer*)r, 2);
                    stop = 1;
                }
            }
        }
        if (bounce) {
            pos = Vec3_DotS(dir, (s16*)(r + 0x1BC)) > 0;
            if (!(*(u32*)(r + 0x228) & 0x20000000)) {
                Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x1B6), -0x10000, (s32*)(r + 0xB8));
            }
            *(s32*)(r + 0x1E0) = Fix_Mul64(0x11999, force);
            x = (s16)(Rand_Next() % 714 - 357);
            *(s16*)(r + 0x1C2) = dir[0] + ((x * dir[2]) >> 12);
            *(s16*)(r + 0x1C4) = dir[1];
            *(s16*)(r + 0x1C6) = dir[2] - ((x * dir[0]) >> 12);
            a = Fix_ArcSin(*(s16*)(r + 0x1C4) << 4);
            // table entry — 4 bytes (sine, cosine); the cosine is at offset 2
            // запис таблиці — 4 байти (синус, косинус); косинус лежить за зсувом 2
            tbl = (u8*)gSinCosTbl;
            func_8007E868((s16*)(r + 0x1C2), *(s32*)(r + 0x1E0), *(s16*)(tbl + ((((0x555 - a) & 0xFFF) << 2) | 2)),
                          0x8DC28);
            Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
            *(s16*)(r + 0x1B2) = 0;
            *(s16*)(r + 0x1BC) = Select01(pos, *(u16*)(r + 0x1C2), -*(u16*)(r + 0x1C2));
            *(s16*)(r + 0x1BE) = Select01(pos, *(u16*)(r + 0x1C4), -*(u16*)(r + 0x1C4));
            *(s16*)(r + 0x1C0) = Select01(pos, *(u16*)(r + 0x1C6), -*(u16*)(r + 0x1C6));
            *(s16*)(r + 0x1B0) = *(s16*)(r + 0x1C0);
            *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1BC);
            Vec3S_Normalize((s16*)(r + 0x1B0));
            gte_ldopv1SV(r + 0x1BC);
            gte_ldopv2SV(r + 0x1B0);
            gte_op12();
            gte_stsv(r + 0x1B6);
            *(u32*)(r + 0x228) |= 0xC0000000;
            if (pos) {
                k = Rand_Next();
                s = (k % 3 == 0 ? 0x31 : 0x2E) + (k % 3 == 1);
            } else {
                s = 0x2B;
            }
            if (s != *(u16*)(r + 0x220)) {
                Racer_PlayAnim(s, (Racer*)r, 3);
            }
            if (o != NULL) {
                *(u32*)(o + 0x228) |= 0x20;
                *(s32*)(o + 0x244) = gEnvTuning.brakeDrag;
                if (((*(u16*)(o + 0xAC) >> 5) == 1) & ((s32)(*(u16*)(o + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) {
                    k = *(u16*)(*(u8**)(o + 0x254) + 0xAC);
                    pl = (u8*)&gPlayers[k];
                    if (*(s32*)(pl + 0x304) == 0 && !(*(u32*)(pl + 0x224) & 0x8000)) {
                        *(u32*)(pl + 0x224) |= 0x600000;
                        *(s32*)(pl + 0x324) = *(s32*)(pl + 0x23C);
                        *(s32*)(pl + 0x328) = *(s32*)(pl + 0x240);
                        *(s32*)(pl + 0x32C) = *(s32*)(pl + 0x244);
                    }
                    *(u32*)(pl + 0x224) &= ~0x1E0000;
                }
            }
        }
        goto end;
    }
    if (o != NULL && !(*(u32*)(r + 0x228) & 0x20000000)) {
        f = *(u32*)(o + 0x228);
        if (f & 0x800) {
            *(u32*)(o + 0x228) = (f & ~0x100100) | 0x80;
        } else {
            if ((u32)(*(u16*)(o + 0x220) - 0x45) < 2 || (f & 0x100018) || Vec3_DotS(n, (s16*)(o + 0x1C2)) >= 0) {
                goto end;
            }
            *(u32*)(o + 0x228) |= 0x100001;
            if (hit == o + 0xAC) {
                a = 0x40000;
            } else {
                a = (*(s32*)(r + 0x130) + *(s32*)(r + 0x134)) / 2;
            }
            *(s32*)(o + 0x258) = FIX_DIV_SIGNED(a, 0x80000);
            d = Vec3_DotS(n, (s16*)(o + 0x204));
            *(s16*)(o + 0x204) = n[0];
            *(s16*)(o + 0x206) = n[1];
            *(s16*)(o + 0x208) = n[2];
            *(u32*)(o + 0x228) &= ~0x60000;
            if (d < 0) {
                *(s16*)(o + 0x204) = -*(s16*)(o + 0x204);
                *(s16*)(o + 0x208) = -*(s16*)(o + 0x208);
                *(s16*)(o + 0x206) = -*(s16*)(o + 0x206);
                *(u32*)(o + 0x228) |= 0x40000;
            } else {
                *(u32*)(o + 0x228) |= 0x20000;
            }
            *(s32*)(o + 0x1E8) = 0;
            goto end;
        }
    }
    stop = 1;
end:
    if (stop) {
        *(s32*)(r + 0x1D0) = 0;
        *(s32*)(r + 0x1CC) = 0;
        *(s32*)(r + 0x1C8) = 0;
        *(s32*)(r + 0x1E0) = 0;
        if (o != NULL) {
            *(s16*)(o + 0x26E) = n[0];
            *(s16*)(o + 0x270) = n[1];
            *(s16*)(o + 0x272) = n[2];
        }
    }
    if (res && o != NULL) {
        *(u32*)(o + 0x228) &= ~0x100018;
        (*(u8**)(*(u8**)(o + 0x254) + 0x43C))[0xF] = 0;
        *(s32*)(o + 0x1E8) = 0;
        if ((((*(u16*)(o + 0xAC) >> 5) == 1) & ((s32)(*(u16*)(o + 0xAC) & 0x1F) < (s32)gGameState->numPlayers) ||
             (*(u32*)(o + 0x23C) & 0x60) == 0x20) &&
            gDemoMode == 0) {
            a = spd0;
            if (a <= force) {
                a = force;
            }
            Racer_HitRumble(*(u8**)(o + 0x254), o, a, 0x165A1C, 2);
        }
    }
    return res;
}
