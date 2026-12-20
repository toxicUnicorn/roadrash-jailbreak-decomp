// func_800AE794 (G, 2026-10-28, from Ghidra): 89 structural differences of 579. Known causes: `again = attached & (own
// == 0)` GCC turns into a branch (the original — sltiu/and in the jal delay slot); the kind check `*o >> 5 == 6` (the
// original — xori/bnez); t = along ± len (the original keeps −len separately) and across ± wid (the original does not
// fold `across + −wid` into a subtraction); s2/s4/s5 allocation for fast/wid/len; the store to gCollHits and the
// ending.
// func_800AE794 (G, 2026-10-28, з Ghidra): 89 структурних розбіжностей з 579. Відомі причини: `again = attached & (own
// == 0)` GCC робить переходом (оригінал — sltiu/and у слоті затримки jal); перевірка виду `*o >> 5 == 6` (оригінал —
// xori/bnez); t = along ± len (оригінал тримає −len окремо) і across ± wid (оригінал не згортає `across + −wid` у
// віднімання); розподіл s2/s4/s5 для fast/wid/len; запис у gCollHits і закінчення.
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a))))
// Checks collision of racer r with object o (kind in the upper bits of *o, 6 — another racer): first by the height of
// frame 0xC4 (with 0x600 in 0x238 — the whole frame, otherwise the top of the front and the bottom of the rear corners)
// against the object's 0x8C/0x58; then in the plane — via func_800ADC74 near the edge (angle 0x2A4 up to ±0x1921E) or
// by the projection of o onto the direction of travel 0x128/0x12C (k — hit side: 1/3 — front or rear, 0/2 — side). For
// the attached 0x358 (via 0x440) repeats and keeps the deepest hit in best. Writes the hit to gCollHits (a racer with
// bit 4 in 0x140 of a kind-6 object) or handles it right away with func_800AF0A0
// Перевіряє зіткнення гонщика r з об'єктом o (вид у старших бітах *o, 6 — інший гонщик): спершу за висотою рамки 0xC4
// (з 0x600 у 0x238 — уся рамка, інакше верх передніх і низ задніх кутів) проти 0x8C/0x58 об'єкта; далі в площині —
// через func_800ADC74 біля краю (кут 0x2A4 до ±0x1921E) або за проєкцією o на напрям руху 0x128/0x12C (k — бік удару:
// 1/3 — спереду чи ззаду, 0/2 — збоку). Для прикріпленого 0x358 (за 0x440) повторює й зберігає найглибший удар у best.
// Удар записує в gCollHits (гонщик з бітом 4 у 0x140 об'єкта виду 6) або одразу обробляє func_800AF0A0
void func_800AE794(u8* r, u8* o) {
    s32 v[3];
    s16 dir[3];
    HitRec best;
    s32 t;
    s32 margin;
    s32 own;
    s32 moved;
    s32 flag;
    u32 i;
    s32 hi;
    s32 lo;
    s32 y;
    s32 below;
    u32 k;
    s32 hit;
    s32 again;
    s32 attached;
    s32 fast;
    s32 along;
    s32 across;
    s32 wid;
    s32 len;
    s32 lim;
    s32 a;
    s16* d;
    s32 side;

    own = 0;
    if (*(u8**)(r + 0x340) == o) {
        own = *(u8*)(r + 0x235) >> 7;
    }
    if (*(u8**)(r + 0x33C) == o && own == 0) {
        return;
    }
    moved = Racer_HeadingFromMove(r);
    if (*(u32*)(r + 0x238) & 0x600) {
        lo = hi = ((s32*)(r + 0xC4))[1];
        for (i = 1; i < 8; i++) {
            y = ((s32*)(r + 0xC4))[i * 3 + 1];
            if (hi < y) {
                hi = y;
            } else if (y < lo) {
                lo = y;
            }
        }
    } else {
        hi = ((s32*)(r + 0xC4))[1];
        lo = ((s32*)(r + 0xC4))[4 * 3 + 1];
        for (i = 5; i < 8; i++) {
            if (hi < ((s32*)(r + 0xC4))[(i - 4) * 3 + 1]) {
                hi = ((s32*)(r + 0xC4))[(i - 4) * 3 + 1];
            }
            if (((s32*)(r + 0xC4))[i * 3 + 1] < lo) {
                lo = ((s32*)(r + 0xC4))[i * 3 + 1];
            }
        }
    }
    if (*(s32*)(o + 0x8C) < *(s32*)(r + 0x1FC) - hi) {
        return;
    }
    if (*(u16*)o >> 5 == 6) {
        flag = 0;
        below = *(s32*)(o + 0x58) < *(s32*)(r + 0x1FC) - lo;
        margin = SEL01(below, *(s32*)(o + 0x84), *(s32*)(o + 0x54)) - 0x10;
        if (margin > 0x10000) {
            flag = below & 1;
        }
    } else {
        flag = 0;
        margin = (*(s32*)(o + 0x84) < *(s32*)(o + 0x88) ? *(s32*)(o + 0x84) : *(s32*)(o + 0x88)) - 0x10;
    }
    best.b = 0;
    do {
        k = 6;
        attached = 0;
        t = 0;
        if (*(u8**)(r + 0x358) != NULL) {
            attached = *(u32*)(r + 0x440) != 0;
        }
        again = attached & (own == 0);
        if (func_800A8C78((s32)r, 0x140000, 0x1C0000) != 0 && *(s32*)(r + 0x2A4) > -0x1921F
            && *(s32*)(r + 0x2A4) <= 0x1921E && *(s32*)(r + 0x2A4) != 0) {
            k = func_800ADC74(r, o, margin, v, &t);
            hit = k < 6;
        } else {
            if (moved) {
                a = Fix_Atan2(*(s16*)(r + 0x1C2) << 4, *(s16*)(r + 0x1C6) << 4);
                *(s32*)(r + 0x124) = a;
                *(s32*)(r + 0x128) = ((s16*)gSinCosTbl)[((a & 0xFFF) << 1) | 1] << 4;
                *(s32*)(r + 0x12C) = ((s16*)gSinCosTbl)[(*(s32*)(r + 0x124) & 0xFFF) << 1] << 4;
            }
            hit = 0;
            len = *(s32*)(r + 0x134) + margin;
            wid = *(s32*)(r + 0x130) + margin;
            along = Fix_Mul64(*(s32*)(r + 0x12C), *(s32*)(o + 0xC) - *(s32*)(r + 0xB8))
                  + Fix_Mul64(*(s32*)(r + 0x128), *(s32*)(o + 0x14) - *(s32*)(r + 0xC0));
            across = Fix_Mul64(*(s32*)(r + 0x128), *(s32*)(o + 0xC) - *(s32*)(r + 0xB8))
                   + Fix_Mul64(-*(s32*)(r + 0x12C), *(s32*)(o + 0x14) - *(s32*)(r + 0xC0));
            fast = *(s32*)(r + 0x1E0) > 0x100000;
            lim = SEL01(fast, 0, Fix_Mul64(gCollDt, *(s32*)(r + 0x1E0)));
            if (along < len && -len - lim < along) {
                t = ((s16*)gSinCosTbl)[(((u32)(*(s32*)(r + 0x27C) * 0xA3) >> 14) & 0xFFF) << 1] << 4;
                t = Fix_Mul64(t, *(s32*)(r + 0x138));
                if (*(s32*)(r + 0x27C) < 0) {
                    if (across < wid) {
                        hit = t - wid < across;
                    }
                } else if (across < wid + t) {
                    hit = -wid < across;
                }
            }
            if (hit) {
                if (ABS(across) - margin < 0x2147) {
                    t = along + len + (along > 0 ? len * -2 : SEL01(fast, 0, len * -2));
                    k = (along > 0) ? 3 : fast * 2 + 1;
                    v[0] = Fix_Mul64(*(s32*)(r + 0x12C), t);
                    v[2] = Fix_Mul64(*(s32*)(r + 0x128), t);
                } else {
                    t = across + (across < 0 ? wid : -wid);
                    k = SEL01(across >= 0, 0, 2);
                    v[0] = Fix_Mul64(*(s32*)(r + 0x128), t);
                    v[2] = -Fix_Mul64(*(s32*)(r + 0x12C), t);
                }
                v[1] = 0;
            }
        }
        again &= !hit | (k == 2) | (k == 3);
        if (hit) {
            side = (k & 5) == 1;
            d = (s16*)(r + SEL01(side, 0x32E, 0x1C2));
            dir[0] = d[0];
            dir[1] = d[1];
            dir[2] = d[2];
            if (k & 2) {
                dir[0] = -dir[0];
                dir[1] = -dir[1];
                dir[2] = -dir[2];
            }
            if (again) {
                best.a = *(u16*)(r + 0xAC);
                best.b = *(u16*)o;
                best.dir[0] = dir[0];
                best.dir[1] = dir[1];
                best.dir[2] = dir[2];
                best.v[0] = v[0];
                best.v[1] = v[1];
                best.v[2] = v[2];
                best.t = ABS(t);
                best.flags = k | (flag << 4);
            }
        }
        if (*(s32*)(r + 0x440) == 0) {
            again = 2;
        }
        if (again) {
            r = *(u8**)(r + 0x358);
            moved = 1;
        }
    } while (again == 1);
    if (best.b == *(u16*)o) {
        t = ABS(t);
        if (hit) {
            if (k == 0 || (best.flags & 0xF) == 2) {
                k = 3;
                dir[0] = -*(s16*)(r + 0x1C2);
                dir[1] = -*(s16*)(r + 0x1C4);
                dir[2] = -*(s16*)(r + 0x1C6);
                Vec3_AddScaledS(v, dir, *(s32*)(r + 0x134) - *(s32*)(*(u8**)(r + 0x358) + 0x134), v);
                v[0] += best.v[0];
                v[1] += best.v[1];
                v[2] += best.v[2];
                t += best.t;
            } else if (k != 3 || (best.flags & 0xF) != 3) {
                v[0] += best.v[0];
                v[1] += best.v[1];
                v[2] += best.v[2];
            }
        }
        if (!hit || (t < best.t && k == 3 && (best.flags & 0xF) == 3)) {
            hit = 1;
            k = best.flags & 0xF;
            dir[0] = best.dir[0];
            dir[1] = best.dir[1];
            dir[2] = best.dir[2];
            v[0] = best.v[0];
            v[1] = best.v[1];
            v[2] = best.v[2];
        }
        flag |= best.flags >> 4;
    }
    if (hit) {
        if (own == 0 && *(u16*)o >> 5 == 6 && (*(u16*)(r + 0x140) & 4) && gNumCollHits < 8) {
            gCollHits[gNumCollHits].a = *(u16*)(r + 0xAC);
            gCollHits[gNumCollHits].b = *(u16*)o;
            gCollHits[gNumCollHits].dir[0] = dir[0];
            gCollHits[gNumCollHits].dir[1] = dir[1];
            gCollHits[gNumCollHits].dir[2] = dir[2];
            gCollHits[gNumCollHits].v[0] = v[0];
            gCollHits[gNumCollHits].v[1] = v[1];
            gCollHits[gNumCollHits].flags = k | (flag << 4);
            gCollHits[gNumCollHits].v[2] = v[2];
            gNumCollHits++;
        } else {
            func_800AF0A0(r, o, dir, k, flag, v);
        }
    }
}
#undef SEL01
