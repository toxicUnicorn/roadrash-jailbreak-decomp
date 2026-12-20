// Hazard_UpdateAll (G): 16 structural mismatches (2026-10-29, from Ghidra; was 22).
// Prototype `void Hazard_UpdateAll(s32 dt);` (same in src since 2026-10-30).
// Found: radius rad and distance along the track ds are variables separate from k/d (otherwise k and d live across
// calls in s-registers); lim is clamped in place (`lim = rad << 16; lim = lim + …`); the Route_AdvanceBy argument is a
// ternary expression; the hi/lo swap and 1.5·lo use one temporary tmp (then both are in a0, and `move` goes into the
// delay slot); seg is reread only after `0x10C += dur`. Remaining: in the derivative loop loop.c hoists seg*4 out of
// the loop (in the original — recomputed each time from the stack), so dur is in s7 instead of s6.
// Hazard_UpdateAll (G): 16 структурних розбіжностей (2026-10-29, з Ghidra; було 22).
// Прототип `void Hazard_UpdateAll(s32 dt);` (у src так само з 2026-10-30).
// Знайдено: радіус rad і відстань уздовж траси ds — окремі від k/d змінні (інакше k і d живуть через виклики в
// s-регістрах); lim обмежується на місці (`lim = rad << 16; lim = lim + …`); аргумент Route_AdvanceBy — тернарний
// вираз; обмін hi/lo і 1.5·lo — одна тимчасова tmp (тоді обидві в a0, і `move` іде в слот затримки); seg перечитується
// вже після `0x10C += dur`. Лишилось: у циклі похідної loop.c виносить seg*4 з циклу (в оригіналі — щоразу заново зі
// стека), через це dur у s7 замість s6.
extern u8* gHazardStarts;
extern s32 gNumHazardStarts;
void Racer_Eliminate(Racer* r);
void Spline_BasisDeriv(s32 t, s32* p1, s32* p2, s32* p3, s32* p4);

// Movement of the three gHazardObjs objects (0x118 bytes each) along entry e (0x114, Path138): while there are none
// (gHazardsActive), searches gHazardStarts (16 bytes each) for an entry for the segment of player gPlayer1Racer within
// distance and creates the objects (Hazard_SpawnLinked) at the player's position or at a route point at that distance.
// Objects without flag 1 at distance ≥ 0x259 from the player (> 300 if field 0xB4 is nonzero) are removed
// (Racer_Eliminate). On segment 0x108 (time 0x110 from start 0x10C) it drives the position with a Hermite spline
// (p — points, q — tangents), direction — by the derivative (Vec3_NormalizeFix), builds basis 0xC4, velocity 0xDC and
// vector 0xD6; after the last segment moves straight at velocity 0xDC
// Рух трьох об'єктів gHazardObjs (по 0x118 байтів) за записом e (0x114, Path138): поки жодного немає (gHazardsActive),
// шукає в gHazardStarts (по 16 байтів) запис для ділянки гравця gPlayer1Racer у межах відстані й створює об'єкти
// (Hazard_SpawnLinked) у позиції гравця або в точці маршруту на цій відстані. Об'єкти без прапорця 1 на
// відстані ≥ 0x259 від гравця (> 300, якщо поле 0xB4 ненульове) прибирає (Racer_Eliminate). На відрізку 0x108 (час
// 0x110 від початку 0x10C) веде положення сплайном Ерміта (p — точки, q — дотичні), напрям — похідною
// (Vec3_NormalizeFix), будує базис 0xC4, швидкість 0xDC і вектор 0xD6; після останнього відрізка рухає прямо зі
// швидкістю 0xDC
void Hazard_UpdateAll(s32 dt) {
    RouteAt at;
    s16 mat[9];
    s32 v[3];
    s16 ang[3];
    s32 b0;
    s32 b1;
    s32 b2;
    s32 b3;
    Racer* r;
    Path138* e;
    s16* n;
    s16* m;
    s32 t;
    s16 sy;
    s32 i;
    s32 seg;
    u8* o;
    u8* ent;
    u8* pos;
    s32 k;
    s32 rad;
    s32 ds;
    s32 tmp;
    s32 a;
    s32 lim;
    s32 d;
    s32 dur;
    s32 hi;
    s32 lo;
    s32 f;
    s32 sx;
    s32 sz;
    TrackDirEnt* dl;

    sy = 0;
    r = gPlayer1Racer;
    if (gHazardsActive == 0) {
        if (*(s16*)((u8*)r + 0x140) != 0) {
            for (i = 0; i < gNumHazardStarts; i++) {
                ent = gHazardStarts + i * 16;
                if (*(s8*)(ent + 0xC) != 0 && *(s32*)ent == *(s32*)((u8*)r + 0x168)) {
                    rad = *(s16*)(ent + 0xE);
                    lim = rad << 16;
                    lim = lim + (((lim - 0xA0000) >> 31) & (0xA0000 - lim)) + (((0xC80000 - lim) >> 31) & (0xC80000 - lim));
                    ds = *(s32*)(ent + 4) - *(s32*)((u8*)r + 0x170);
                    if (ABS(ds) < lim && !(**(u8**)((u8*)r + 0x43C) & 0x80)) {
                        if (rad != 0) {
                            Mem_Copy32(&at, (u8*)r + 0x148, 0x20);
                            Route_AdvanceBy(NULL, &at, ds < 0 ? -lim : lim);
                            pos = (u8*)at.node->org;
                            dl = Route_FindDir(*(Ent120**)((u8*)r + 0x1AC), *(u16*)((u8*)r + 0x168));
                            mat[6] = at.node->r1[0];
                            mat[7] = 0;
                            mat[8] = at.node->r1[2];
                            if (dl != NULL && dl->dir < 0) {
                                mat[6] = -mat[6];
                                mat[8] = -mat[8];
                            }
                            m = mat;
                            mat[0] = mat[8];
                            mat[1] = 0;
                            mat[2] = -mat[6];
                            mat[3] = 0;
                            mat[4] = 0x1000;
                            mat[5] = 0;
                        } else {
                            pos = (u8*)r + 0x1F8;
                            m = (s16*)((u8*)r + 0x204);
                        }
                        Hazard_SpawnLinked(ent, (s32)pos, (s32)m);
                        break;
                    }
                }
            }
        }
        if (gHazardsActive == 0) {
            return;
        }
    }
    for (i = 0; i < 3; i++) {
        o = gHazardObjs + i * 0x118;
        if (*(u16*)(o + 0xAC) == 0) {
            continue;
        }
        hi = (*(s32*)(o + 0xB8) - r->x) >> 16;
        lo = (*(s32*)(o + 0xC0) - r->z) >> 16;
        hi = ABS(hi);
        lo = ABS(lo);
        if (hi < lo) {
            tmp = hi;
            hi = lo;
            lo = tmp;
        }
        tmp = lo + (lo >> 1);
        d = hi - (hi >> 5) - (hi >> 7) + (tmp >> 2) + (tmp >> 6);
        if (*(s32*)(o + 0xB4) == 0 ? d >= 0x259 : d > 300) {
            if (!(o[9] & 1)) {
                Racer_Eliminate((Racer*)o);
                continue;
            }
        }
        e = *(Path138**)(o + 0x114);
        if (e->n < 2) {
            continue;
        }
        if (*(s32*)(o + 0x108) >= e->n) {
            Vec3_AddScaledS((s32*)(o + 0xB8), (s16*)(o + 0xD6), Fix_Mul64(*(s32*)(o + 0xDC), dt), (s32*)(o + 0xB8));
            *(s32*)(o + 0xB0) = -1;
            continue;
        }
        if (e->unk0 < 0 && *(s32*)(o + 0x110) == 0) {
            Path138_Turn((Path138*)e);
        }
        if (e->unk1 != 0) {
            m = (s16*)(o + 0xF4);
            n = mat;
        } else {
            *(s32*)(o + 0xE0) = *(s32*)((u8*)r + 0x1F8);
            *(s32*)(o + 0xE4) = *(s32*)((u8*)r + 0x1FC);
            *(s32*)(o + 0xE8) = *(s32*)((u8*)r + 0x200);
            m = mat;
            Angle_Approach((s32*)(o + 0xEC), Fix_Atan2(*(s16*)((u8*)r + 0x1C2), *(s16*)((u8*)r + 0x1C6)), dt, 0x70000);
            n = (s16*)(o + 0xF4);
            Angle_Approach((s32*)(o + 0xF0), -Fix_ArcSin(*(s16*)((u8*)r + 0x1C4) << 4), dt, 0x70000);
            ang[0] = -*(s16*)(o + 0xF0);
            ang[1] = -*(s16*)(o + 0xEC);
            ang[2] = 0;
            RotMatrix(ang, (Mat*)m);
        }
        seg = *(s32*)(o + 0x108);
        dur = e->dur[seg];
        t = *(s32*)(o + 0x110) + dt - *(s32*)(o + 0x10C);
        *(s32*)(o + 0x110) += dt;
        if (t >= dur) {
            *(s32*)(o + 0x108) += 1;
            if (*(s32*)(o + 0x108) >= e->n - 1) {
                if (e->unk0 > 0) {
                    *(s32*)(o + 0x108) = e->n;
                    *(s32*)(o + 0xDC) = e->spd[e->n - 1];
                } else {
                    *(s32*)(o + 0x10C) = 0;
                    *(s32*)(o + 0x110) = 0;
                    *(s32*)(o + 0x108) = 0;
                    *(s8*)(o + 0x106) = -1;
                }
                t = dur;
            } else {
                *(s32*)(o + 0x10C) += dur;
                seg = *(s32*)(o + 0x108);
                t = *(s32*)(o + 0x110) - *(s32*)(o + 0x10C);
                dur = e->dur[seg];
            }
        }
        t = FIX_DIV_SIGNED(t, dur);
        if (e->unk0 < 0) {
            if (e->q[0][0] != 0) {
                k = 0;
                a = 1;
            } else {
                k = 1;
                a = 0;
            }
            *(s32*)(o + 0xDC) = e->q[k][0] + Fix_Mul64(t, e->q[a][1] - e->q[k][0]);
        } else {
            *(s32*)(o + 0xDC) = e->spd[seg] + Fix_Mul64(t, e->spd[seg + 1] - e->spd[seg]);
            Spline_Basis(t, &b0, &b1, &b2, &b3);
            t = Fix_Mul64(e->key[seg], b0) + Fix_Mul64(e->key[seg + 1], b1) +
                Fix_Mul64(dur, Fix_Mul64(e->tan[seg], b2) + Fix_Mul64(e->tan[seg + 1], b3));
            dur = e->key[seg + 1] - e->key[seg];
            t = FIX_DIV_SIGNED(t - e->key[seg], dur);
        }
        Spline_Basis(t, &b0, &b1, &b2, &b3);
        for (k = 0; k < 3; k++) {
            v[k] = Fix_Mul64(e->p[k][seg], b0) + Fix_Mul64(e->p[k][seg + 1], b1) +
                   Fix_Mul64(dur, Fix_Mul64(e->q[k][seg], b2) + Fix_Mul64(e->q[k][seg + 1], b3));
        }
        Hazard_PlaceOnPath(o, v, (u8*)m);
        Spline_BasisDeriv(t, &b0, &b1, &b2, &b3);
        for (k = 0; k < 3; k++) {
            v[k] = Fix_Mul64(e->q[k][seg], b2) + FIX_DIV_SIGNED(Fix_Mul64(e->p[k][seg], b0) + Fix_Mul64(e->p[k][seg + 1], b1), dur) + Fix_Mul64(e->q[k][seg + 1], b3);
        }
        Vec3_NormalizeFix(v);
        n[6] = v[0] >> 4;
        n[7] = v[1] >> 4;
        n[8] = v[2] >> 4;
        if (e->unk2 != 0) {
            sy = n[7];
            n[7] = 0;
            Vec3S_Normalize(&n[6]);
        }
        if (ABS(v[0]) > 0x28F || ABS(v[2]) > 0x28F) {
            f = *(s8*)(o + 0x106) < 0;
            if (e->unk0 < 2 || f) {
                n[1] = 0;
                n[0] = n[8];
                n[2] = -n[6];
                sx = n[0] > 0;
                sz = n[2] > 0;
                if (!f && *(s8*)(o + 0x106) != sx && *(s8*)(o + 0x107) != sz) {
                    n[0] = -n[0];
                    n[1] = -n[1];
                    n[2] = -n[2];
                } else {
                    o[0x106] = sx;
                    o[0x107] = sz;
                }
                Vec3S_Normalize(n);
                gte_ldopv1SV(&n[6]);
                gte_ldopv2SV(n);
                gte_op12();
                gte_stsv(&n[3]);
                Vec3S_RotatePair(&n[3], n,
                              e->roll[seg] + (Fix_Mul64(t, (e->roll[seg + 1] - e->roll[seg]) << 16) >> 16));
            } else {
                gte_ldopv1SV(&n[6]);
                gte_ldopv2SV(n);
                gte_op12();
                gte_stsv(&n[3]);
                Vec3S_Normalize(&n[3]);
                gte_ldopv1SV(&n[3]);
                gte_ldopv2SV(&n[6]);
                gte_op12();
                gte_stsv(n);
            }
            Mat3_MulS(n, m, (s16*)(o + 0xC4));
        }
        if (e->unk2 != 0) {
            n[7] = sy;
            Vec3S_MulMat(&n[6], m, (s16*)(o + 0xD6));
        } else {
            *(s16*)(o + 0xD6) = *(s16*)(o + 0xD0);
            *(s16*)(o + 0xD8) = *(s16*)(o + 0xD2);
            *(s16*)(o + 0xDA) = *(s16*)(o + 0xD4);
        }
    }
}
