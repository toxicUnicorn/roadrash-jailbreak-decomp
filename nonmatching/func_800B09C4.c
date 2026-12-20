// Draft of Coll_RacerOneSided (G): control flow, calls, frame 0x260 and registers match; 1 scheduling block remains at the
// start: the original puts ride = 0 (move s5,zero) in the 0x340 load slot and the store c = 0 in the bne slot, while
// ours does the store of c first and ride = 0 in the bne slot. Variants: c = 0 after the first if — the store stays at
// the merge; a ternary ride — move s4,a1 moves out of the prologue. To build, ApplySign (defined further down in
// ovl_g.c, before Coll_FindPointInside) must be moved up; the Coll_SweepRacers prototype is already in ovl_g.c (with s32*
// c).
//
// Hit of r against object o. If r "sits" on o (0x340, bit 7 in 0x235) — ride; if o is 0x33C without ride, nothing. q is
// o if o is a racer (group id < 5, from gRacerList), otherwise a temporary copy of o as a racer (0x118 bytes from 0xAC,
// direction 0x1C2 from o+0x110, zero speeds). Nearby (func_800A8C78) — collision Coll_SweepRacers (if the result is the
// linked racer 0x358, then r itself); with depth c > 0 both are pushed out by 0x1E0·c along 0x1C2, and 0x228 is at
// least c. Otherwise (when moving Racer_HeadingFromMove — angle 0x124 and its cos/sin in 0x128/0x12C) — func_800AA140.
// Then on a result or ride — Racer_HitObjectSide (the normal is flipped if the hitter is not r), and on a hit —
// func_800A9408 with side k (0..3) by the distance of o from r along the route or plane 0x1B0 relative to ±0x130
// Чернетка Coll_RacerOneSided (G): потік керування, виклики, кадр 0x260 і регістри збігаються; лишився 1 блок планування
// на початку: оригінал ставить ride = 0 (move s5,zero) у слот завантаження 0x340, а запис c = 0 — у слот bne; у нас
// запис c іде першим, а ride = 0 — у слот bne. Варіанти: c = 0 після першого if — запис лишається на злитті; тернарний
// ride — move s4,a1 виходить із прологу. Для збірки ApplySign (у ovl_g.c визначено нижче, перед Coll_FindPointInside)
// треба перенести вище; прототип Coll_SweepRacers уже є в ovl_g.c (з s32* c).
//
// Удар r об об'єкт o. Якщо r «сидить» на o (0x340, біт 7 у 0x235) — ride; якщо o — це 0x33C без ride, нічого. q — o,
// якщо o — гонщик (група id < 5, з gRacerList), інакше тимчасова копія o у вигляді гонщика (0x118 байтів із 0xAC,
// напрямок 0x1C2 з o+0x110, нульові швидкості). Поблизу (func_800A8C78) — зіткнення Coll_SweepRacers (якщо результат —
// пов'язаний гонщик 0x358, то сам r); за глибини c > 0 обидва виштовхуються на 0x1E0·c уздовж 0x1C2, а 0x228 — не менше
// c. Інакше (за руху Racer_HeadingFromMove — кут 0x124 і його cos/sin у 0x128/0x12C) — func_800AA140. Далі за
// результату або ride — Racer_HitObjectSide (нормаль обертається, якщо вдарив не r), і за удару — func_800A9408 з боком
// k (0..3) за відстанню o від r уздовж маршруту чи площини 0x1B0 відносно ±0x130
void Coll_RacerOneSided(u8* r, u8* o) {
    u8 tmp[0x1F8];
    s32 v[4];
    s32 w[4];
    s32 a;
    s32 b;
    s32 c;
    RacerList* l;
    u8* q;
    u8* hit;
    s32 ride;
    s32 moving;
    u16 id;
    s32 d;
    s32 k;

    ride = 0;
    c = 0;
    if (*(u8**)(r + 0x340) == o) {
        ride = *(u8*)(r + 0x235) >> 7;
    }
    if (*(u8**)(r + 0x33C) == o && !ride) {
        return;
    }
    id = *(u16*)o;
    if ((id >> 5) >= 5) {
        Mem_Set32(tmp, 0, 0xAC);
        Mem_Copy32(tmp + 0xAC, o, 0x118);
        *(s16*)(tmp + 0x1C2) = *(s16*)(o + 0x110);
        *(s16*)(tmp + 0x1C4) = *(s16*)(o + 0x112);
        *(s16*)(tmp + 0x1C6) = *(s16*)(o + 0x114);
        q = tmp;
        *(s32*)(tmp + 0x1E0) = 0;
        *(s32*)(tmp + 0x1C8) = 0;
        *(s32*)(tmp + 0x1CC) = 0;
        *(s32*)(tmp + 0x1D0) = 0;
        *(s32*)(tmp + 0x1E8) = 0;
        *(s32*)(tmp + 0x1EC) = 0;
        *(s32*)(tmp + 0x1F0) = 0;
    } else {
        l = gRacerList;
        q = (u8*)l[id >> 5].first + l[id >> 5].stride * (id & 0x1F);
    }
    moving = Racer_HeadingFromMove(r);
    if (func_800A8C78((s32)r, 0x140000, 0x1C0000)) {
        hit = Coll_SweepRacers(r, q, &a, &b, v, &c);
        if (hit != NULL && hit == *(u8**)(r + 0x358)) {
            hit = r;
        }
        if (c > 0) {
            Vec3_ScaleS(Fix_Mul64(*(s32*)(r + 0x1E0), c), (s16*)(r + 0x1C2), w);
            Obj_Translate(r, (u8*)w, 1);
            if ((*(u16*)o >> 5) < 5) {
                Obj_Translate(q, (u8*)w, 1);
            }
            *(u32*)(r + 0x228) = (u32)c >= *(u32*)(r + 0x228) ? c : *(u32*)(r + 0x228);
        }
    } else {
        if (moving) {
            *(s32*)(r + 0x124) = Fix_Atan2(*(s16*)(r + 0x1C2) << 4, *(s16*)(r + 0x1C6) << 4);
            *(s32*)(r + 0x128) = Trig_CosInl(*(s32*)(r + 0x124));
            *(s32*)(r + 0x12C) = Trig_SinInl(*(s32*)(r + 0x124));
        }
        hit = func_800AA140((u8*)r, (u8*)q, &a, &b, (u8*)v);
    }
    if (a != 0 || ride) {
        if (hit != r) {
            v[0] = (s16)-v[0];
            v[1] = (s16)-v[1];
            v[2] = (s16)-v[2];
        }
        a = Racer_HitObjectSide(r, o, a, b, v);
    }
    if (a != 0) {
        if (*(u32*)(o + 0xBC) == *(u32*)(r + 0x168) &&
            (!(*(u32*)(o + 0xBC) >> 16) || *(s32*)(o + 0xA4) == *(s32*)(r + 0x150))) {
            d = *(s32*)(o + 0xAC) - *(s32*)(r + 0x158);
            d = ApplySign(*(s32*)(r + 0x16C), d);
        } else {
            d = Plane_SignedDist(o + 0xC, r + 0x1B0, r + 0xB8);
        }
        k = 0;
        if (d >= -*(s32*)(r + 0x130)) {
            k = 3;
        }
        if (d > *(s32*)(r + 0x130)) {
            k--;
        }
        func_800A9408(r, 0, 0, 0x10000, k);
    }
}
