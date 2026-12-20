// Coll_TrafficPair (G): 4 structural, 6 instructions — the sum of the 0x128/0x12C products: in the original it stays in
// s0, a copy goes to a0, and the store to u (sw a0,52(sp)) sits in the jal slot; ours has GCC compute the sum directly
// in a0. Permuter (400 s) did not help. Also (2026-10-28): u = the sum before or after the call, s/w/u in various
// combinations — 4–6, and via a separate expression — 89. The form `w = s; u = w;` (one w for the sum and the result)
// gave 3/4, but it is variable reuse — removed
// Collision of r with o: push-out via Coll_FindPointInside or func_800AA140, then a check for head-on motion,
// Racer_HitObstacle and sound 0x13; result 3 sets bits 0x10 (and 0x80 if 0x10 was not set yet) in o's 0x1FD
// Coll_TrafficPair (G): 4 структурні, 6 інструкцій — сума добутків 0x128/0x12C: в оригіналі вона лишається в s0, у a0 іде
// копія, і запис у u (sw a0,52(sp)) стоїть у слоті jal; у нас GCC рахує суму одразу в a0. Permuter (400 с) не допоміг
// Також (2026-10-28): u = сума до або після виклику, s/w/u в різних поєднаннях — 4–6, а через окремий вираз — 89. Форма
// `w = s; u = w;` (одна w для суми й результату) давала 3/4, але це повторне використання змінної — прибрано
// Зіткнення r з o: виштовхування за Coll_FindPointInside або func_800AA140, далі перевірка зустрічного руху,
// Racer_HitObstacle і звук 0x13; результат 3 ставить біти 0x10 (і 0x80, якщо 0x10 ще не було) у 0x1FD o
void Coll_TrafficPair(u8* r, u8* o) {
    s32 v[4];
    s16 sv[4];
    s32 t;
    s32 u;
    s32 c;
    s32 d;
    s32 k;
    s32 w;
    s32 s;
    void* p;

    if (func_800A8C78((s32)r, 0x140000, 0x1C0000) != 0) {
        k = Coll_FindPointInside(r + 0xC4, o + 0x1B0, o + 0xC4, 0x10, &t, &u);
        if (k == 8) {
            return;
        }
        Box_FaceNormal(o + 0xC4, o + 0x1B0, t, sv, 0);
        u += 0x2000;
        Vec3_ScaleS(u, sv, v);
        Obj_Translate(r, (u8*)v, 1);
        c = k | 0x100;
        d = t | 0x200;
    } else {
        p = func_800AA140((u8*)r, (u8*)o, &c, &d, (u8*)v);
        if (p != NULL) {
            Obj_Translate(p, (u8*)v, 1);
        }
        sv[0] = -*(s16*)(o + 0x1B6);
        sv[1] = -*(s16*)(o + 0x1B8);
        sv[2] = -*(s16*)(o + 0x1BA);
    }
    if (c != 0) {
        s = Fix_Mul64(*(s32*)(r + 0x128), *(s32*)(o + 0x128));
        s += Fix_Mul64(*(s32*)(r + 0x12C), *(s32*)(o + 0x12C));
        u = s;
        w = *(s32*)(r + 0x1E0) - Fix_Mul64(s, ((Racer*)o)->speed);
        if (*(s16*)(r + 0x1C2) * ((*(s32*)(o + 0xB8) - *(s32*)(r + 0xB8)) / 2) +
                *(s16*)(r + 0x1C6) * ((*(s32*)(o + 0xC0) - *(s32*)(r + 0xC0)) / 2) > 0) {
            if (w <= 0) {
                d = 0;
            }
        } else if (w >= 0) {
            d = 0;
        }
        if (c != 0 && Racer_HitObstacle(r, sv, *(s32*)(o + 0x1E0), (s16*)(o + 0x1C2), o + 0xAC, 0) != 0 &&
            (*(s32*)(r + 0x1E0) > 0x1017E || *(s32*)(o + 0x1E0) > 0x1017E)) {
            Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), 0x13, 0);
        }
    }
    if ((u8)d == 3) {
        if (!(o[0x1FD] & 0x10)) {
            o[0x1FD] |= 0x80;
        }
        o[0x1FD] |= 0x10;
    }
}
