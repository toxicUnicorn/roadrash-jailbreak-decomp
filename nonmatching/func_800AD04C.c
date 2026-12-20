// Coll_RacerVsRacer (G, 2026-10-28, from Ghidra): 20 structural of 604 (was 26) (0x128/0x12C via
// Trig_CosInl/Trig_SinInl). `res = kb` before `if (res || own)` gave frame 0x88, as in the original (same/res/len in
// one s3). Remaining: own in s5 instead of s6, the repeated read of id in choosing k = ka/kb (the original reads 0xAC
// again only on the equality branch), max for 0x228, scheduling of lui gSinCosTbl. The magnitude of dot for 0x138 is a
// separate variable mag (otherwise dot is overwritten in place and the 0x138 store comes from another register).
// Coll_RacerVsRacer (G, 2026-10-28, з Ghidra): 20 структурних з 604 (було 26) (0x128/0x12C через
// Trig_CosInl/Trig_SinInl). `res = kb` перед `if (res || own)` дав кадр 0x88, як в оригіналі (same/res/len в одному
// s3). Лишилося: own у s5 замість s6, повторне читання id у виборі k = ka/kb (оригінал читає 0xAC знову лише на гілці
// рівності), max для 0x228, планування lui gSinCosTbl. Модуль dot для 0x138 — окрема змінна mag (інакше dot
// перезаписується на місці й запис 0x138 іде з іншого регістра).
void Racer_KnockOffBike(Racer* r, Racer* o);

// Collision of racer r with another racer o (id in o+0xAC; kind 1 — a passenger, then rider is its entry in
// gPassengers). Skips its own rider (the same 0x354 or trailer 0x358) by state 2 in 0x25C or bits 0xEC in 0x238. The
// hit node is found by Coll_SweepRacers near the edge (with depth — pushes both apart along 0x1C2) or func_800AA140;
// normal dir — from side ka/kb of the frame (Box_FaceNormal). If corner kb penetrated: saves the speed (0x35C–0x364);
// depending on the relative motion the hit is resolved by Racer_HitObjectSide (with 0x134/0x138 temporarily swapped)
// or Racer_KnockOffBike; sound and effects depend on the hit force
// Зіткнення гонщика r з іншим гонщиком o (id у o+0xAC; вид 1 — пасажир, тоді rider — його запис у gPassengers). Свого
// водія (той самий 0x354 або причепа 0x358) за станом 2 у 0x25C чи бітами 0xEC у 0x238 пропускає. Вузол удару шукає
// Coll_SweepRacers біля краю (з глибиною — розштовхує обох уздовж 0x1C2) або func_800AA140; нормаль dir — від сторони
// ka/kb рамки (Box_FaceNormal). Якщо кут kb увійшов усередину: зберігає швидкість (0x35C–0x364); залежно від
// відносного руху удар обробляє Racer_HitObjectSide (з тимчасово переставленими 0x134/0x138) або Racer_KnockOffBike; звук
// і ефекти — за силою удару
void Coll_RacerVsRacer(u8* r, u8* o) {
    s32 v[3];
    s32 d[3];
    s32 w[3];
    s16 dir[3];
    s32 ka;
    s32 kb;
    s32 depth;
    s32 own;
    Passenger* rider;
    s32 same;
    s32 moved;
    u8* hit;
    u8* side;
    s32 a;
    s32 res;
    s32 i;
    s32 j;
    s32 lo;
    s32 len;
    s32 n;
    s32 dot;
    s32 mag;
    s32 tmp;
    s32 k;
    u32 m;

    own = 0;
    depth = 0;
    if (*(u8**)(r + 0x340) == o + 0xAC) {
        own = *(u8*)(r + 0x235) >> 7;
    }
    rider = NULL;
    if (*(u16*)(o + 0xAC) >> 5 == 1) {
        rider = &gPassengers[*(u16*)(o + 0xAC) & 0x1F];
    }
    same = 0;
    if (rider != NULL) {
        if (*(u16*)(*(u8**)(r + 0x354) + 0xAC) == rider->id
            || ((*(u8*)(*(u8**)(r + 0x354) + 0x23C) & 0x10)
                && *(u16*)(*(u8**)(*(u8**)(r + 0x358) + 0x354) + 0xAC) == rider->id)) {
            same = 1;
        }
        // the repeated rider check changes the code (without it 15 difference blocks instead of 13) — looks like an
        // inlined check
        // повторна перевірка rider змінює код (без неї 15 блоків розбіжностей замість 13) — схоже на вбудовану
        // перевірку
        if (rider != NULL && (rider->animClass == 2 || (*(u32*)(r + 0x238) & 0xEC)) && same) {
            return;
        }
    }
    if (*(u8**)(r + 0x33C) == o + 0xAC && !own) {
        return;
    }
    moved = Racer_HeadingFromMove(r);
    if (func_800A8C78((s32)r, 0x140000, 0x1C0000) != 0) {
        hit = Coll_SweepRacers(r, o, &ka, &kb, v, &depth);
        if (hit != NULL && hit == *(u8**)(r + 0x358)) {
            hit = r;
        }
        if (depth > 0) {
            Vec3_ScaleS(Fix_Mul64(*(s32*)(r + 0x1E0), depth), (s16*)(r + 0x1C2), w);
            Obj_Translate(r, (u8*)w, 1);
            Obj_Translate(o, (u8*)w, 1);
            m = depth;
            if (m < *(u32*)(r + 0x228)) {
                m = *(u32*)(r + 0x228);
            }
            *(u32*)(r + 0x228) = m;
        }
    } else {
        if (moved) {
            *(s32*)(r + 0x124) = Fix_Atan2(*(s16*)(r + 0x1C2) << 4, *(s16*)(r + 0x1C6) << 4);
            *(s32*)(r + 0x128) = Trig_CosInl(*(s32*)(r + 0x124));
            *(s32*)(r + 0x12C) = Trig_SinInl(*(s32*)(r + 0x124));
        }
        hit = func_800AA140((u8*)r, (u8*)o, &ka, &kb, (u8*)v);
    }
    if (hit != NULL) {
        side = r;
        if (*(u16*)(hit + 0xAC) == *(u16*)(r + 0xAC)) {
            side = o;
        }
        k = ka;
        if (*(u16*)(hit + 0xAC) == *(u16*)(r + 0xAC)) {
            k = kb;
        }
        Box_FaceNormal(side + 0xC4, side + 0x1B0, k & 0xFF, dir, 0);
        if (side == o) {
            dir[0] = -dir[0];
            dir[1] = -dir[1];
            dir[2] = -dir[2];
        }
    }
    if (kb && rider != NULL && same
        && ((*(s32*)(r + 0x1E0) == 0 && rider->anim - 0x48 < 2u) || (*(u32*)(r + 0x238) & 0xE0)
            || ((rider->unk228 & 0x40000000) && (*(u32*)(r + 0x238) & 0x600))
            || (gGameState->unk39 == 2 && (u8*)rider == *(u8**)(*(u8**)((u8*)gPlayer1Racer + 0x358) + 0x354)))) {
        kb = 0;
    }
    res = kb;
    if (res || own) {
        if (!(*(u32*)(r + 0x238) & 0x2000000)) {
            *(s16*)(r + 0x360) = *(s16*)(r + 0x1C2);
            *(s16*)(r + 0x362) = *(s16*)(r + 0x1C4);
            *(s16*)(r + 0x364) = *(s16*)(r + 0x1C6);
            *(s32*)(r + 0x35C) = *(s32*)(r + 0x1E0);
            *(u32*)(r + 0x238) |= 0x2000000;
        }
        d[0] = *(s32*)(o + 0xB8) - *(s32*)(r + 0xB8);
        d[1] = *(s32*)(o + 0xBC) - *(s32*)(r + 0xBC);
        d[2] = *(s32*)(o + 0xC0) - *(s32*)(r + 0xC0);
        Vec3_ScaleS(*(s32*)(o + 0x1E0), (s16*)(o + 0x1C2), w);
        w[0] -= *(s32*)(r + 0x1C8);
        w[1] -= *(s32*)(r + 0x1CC);
        w[2] -= *(s32*)(r + 0x1D0);
        res = 0;
        if (own || !(*(u32*)(o + 0x228) & 0x20000000) || Vec3_Dot(d, w) < 0) {
            res = 1;
        }
        if (res) {
            if (own || !(*(u32*)(o + 0x228) & 0x40000000)) {
                j = 7;
                lo = ((s32*)(o + 0xC4))[7 * 3 + 1];
                for (i = 6; i >= 0; i--) {
                    if (((s32*)(o + 0xC4))[i * 3 + 1] < lo) {
                        j = i;
                        lo = ((s32*)(o + 0xC4))[i * 3 + 1];
                    }
                }
                len = *(s32*)(o + 0x134);
                *(s32*)(o + 0x134) = *(s32*)(o + 0x138);
                d[0] = ((s32*)(o + 0xC4))[j * 3] - *(s32*)(o + 0xB8);
                d[1] = ((s32*)(o + 0xC4))[j * 3 + 1] - *(s32*)(o + 0xBC);
                d[2] = ((s32*)(o + 0xC4))[j * 3 + 2] - *(s32*)(o + 0xC0);
                dot = Fix_MulInl(d[0], *(s16*)(r + 0x20A) << 4) + Fix_MulInl(d[1], *(s16*)(r + 0x20C) << 4)
                    + Fix_MulInl(d[2], *(s16*)(r + 0x20E) << 4);
                *(s32*)(o + 0x138) = dot;
                mag = ABS(dot);
                if (mag < 0x4CCC) {
                    mag = 0x4CCC;
                }
                *(s32*)(o + 0x138) = mag;
                res = Racer_HitObjectSide(r, o + 0xAC, ka, kb, 0);
                tmp = *(s32*)(o + 0x134);
                own = 0;
                *(s32*)(o + 0x134) = len;
                *(s32*)(o + 0x138) = tmp;
                if (*(u8**)(r + 0x340) == o + 0xAC) {
                    own = *(u8*)(r + 0x235) >> 7;
                }
            } else if (rider != NULL && !(rider->unk228 & 0x20) && !(*(u32*)(r + 0x230) & 0x20000000)
                       && Fix_MulInl(d[0], *(s16*)(r + 0x20A) << 4) + Fix_MulInl(d[1], *(s16*)(r + 0x20C) << 4)
                                + Fix_MulInl(d[2], *(s16*)(r + 0x20E) << 4)
                              < -0xC000) {
                Racer_KnockOffBike((Racer*)rider, (Racer*)r);
            }
            if (res) {
                n = *(s32*)(r + 0x1E0)
                  - Fix_Mul64(Fix_Mul64(*(s32*)(r + 0x128), *(s32*)(o + 0x128))
                                  + Fix_Mul64(*(s32*)(r + 0x12C), *(s32*)(o + 0x12C)),
                              *(s32*)(o + 0x1E0));
                n = ABS(n) / 0x20000;
                n = CLAMP0(n, 4);
                if (Racer_HitObstacle(o, dir, *(s32*)(r + 0x35C), (s16*)(r + 0x360), r + 0xAC, own) && n > 0) {
                    Sfx_PlayWorld(*(s32*)(o + 0xB8), *(s32*)(o + 0xC0), 0x13, 0);
                    if (*(u16*)(r + 0xAC) < gGameState->numPlayers && *(u32*)(*(u8**)(r + 0x354) + 0x25C) < 2
                        && gDemoMode == 0) {
                        Racer_HitRumble(r, NULL, *(s32*)(r + 0x1E0), 0x23C361, 2);
                    }
                    if (*(u16*)(o + 0xAC) >= 0x40) {
                        HitSfx_PlayModel(*(s32*)(o + 0xB8), *(s32*)(o + 0xC0), o, 1);
                    } else {
                        Sfx_PlayVoice(rider->rider->unkAC, 1);
                    }
                }
            }
        }
    }
    if (kb && (!res || !own) && gAnimDefs[*(u16*)(o + 0x220)][1] != 5) {
        if (*(u16*)(hit + 0xAC) == *(u16*)(r + 0xAC)) {
            v[0] = -v[0];
            v[1] = -v[1];
            v[2] = -v[2];
            Obj_Translate(o, (u8*)v, 1);
        } else {
            Obj_Translate(hit, (u8*)v, 1);
        }
    }
}
