// func_800AB7A0 (G, collision of two racers r and q): 24 instructions, only scheduling in the gCollMasks group block
// (the original loads gPlayer2Racer earlier and the gCollMasks address later). Techniques: side = n == 0x1F separately
// (otherwise fold makes from (n == 0x1F) + 1 a conditional expression with branches), m = k − 1 separately (otherwise
// id − (k − 1) → (id + 1) − k), search conditions via ||, a single return res at the end.
// func_800AB7A0 (G, зіткнення двох гонщиків r і q): 24 інструкції, лише планування в блоці групи gCollMasks (оригінал
// раніше завантажує gPlayer2Racer і пізніше — адресу gCollMasks). Прийоми: side = n == 0x1F окремо (інакше fold робить
// з (n == 0x1F) + 1 умовний вираз із переходами), m = k − 1 окремо (інакше id − (k − 1) → (id + 1) − k), умови пошуку
// через ||, один return res наприкінці.
void Coll_SharedDir(Racer* a, Racer* b, s16* out);

// Group of racer id (2 bits from gCollMasksCopy)
// Група гонщика id (2 біти з gCollMasksCopy)

s32 func_800AB7A0(u8* r, u8* q, s32 noRec) {
    s32 v[4];
    s32 w[4];
    s16 dir[4];
    s32 fl;
    s32 ang;
    s32 lat;
    s32 lon;
    s32 b;
    s32 a;
    s32 c;
    s32 res;
    s32 moving;
    s32 kind;
    s32 side;
    s32 i;
    u32 n;
    u32 id;
    u32 k;
    u32 m;
    u32 t;
    u8* hit;
    u8* o;
    s32 x;
    s32 y;

    fl = 0;
    res = 0;
    moving = Racer_HeadingFromMove(r);
    moving |= Racer_HeadingFromMove(q) << 1;
    if (func_800A8C78((s32)r, 0x140000, 0x1C0000)) {
        *(u16*)(q + 0x140) |= 0xC;
        id = *(u16*)(q + 0xAC);
        t = 0;
        if (id < gGameState->numPlayers) {
            k = (id == 1) & (((u32)gCollMasks[0] >> 2) & 1);
            m = k - 1;
            gCollMasks[*(u16*)(r + 0xAC) >> 4] |= (id - m) << ((*(u16*)(r + 0xAC) & 0xF) * 2);
            if (q == (u8*)gPlayer2Racer) {
                t = k == 0;
            }
            gCollMasks[0] |= t << 3;
        }
        gCollGroup3Mask = Racer_Group3(*(u16*)(r + 0xAC)) ? gCollGroup3Mask | (1 << *(u16*)(r + 0xAC)) : gCollGroup3Mask;
        gCollGroup3Mask = Racer_Group3(*(u16*)(q + 0xAC)) ? gCollGroup3Mask | (1 << *(u16*)(q + 0xAC)) : gCollGroup3Mask;
        if (noRec == 0 && gNumCollHits != 0) {
            for (i = 0; i < gNumCollHits; i++) {
                if ((gCollHits[i].a == *(u16*)(r + 0xAC) && gCollHits[i].b == *(u16*)(q + 0xAC)) ||
                    (gCollHits[i].a == *(u16*)(q + 0xAC) && gCollHits[i].b == *(u16*)(r + 0xAC))) {
                    return 0;
                }
            }
        }
        n = Racer_ClassifyApproach(r, q, &fl, &ang, &lat, &lon);
        side = n == 0x1F;
        kind = side + 1;
        if (n == -1) {
            return 0;
        }
    } else {
        if (moving & 1) {
            *(s32*)(r + 0x124) = Fix_Atan2(*(s16*)(r + 0x1C2) << 4, *(s16*)(r + 0x1C6) << 4);
            *(s32*)(r + 0x128) = Trig_CosInl(*(s32*)(r + 0x124));
            *(s32*)(r + 0x12C) = Trig_SinInl(*(s32*)(r + 0x124));
        }
        if (moving & 2) {
            *(s32*)(q + 0x124) = Fix_Atan2(*(s16*)(q + 0x1C2) << 4, *(s16*)(q + 0x1C6) << 4);
            *(s32*)(q + 0x128) = Trig_CosInl(*(s32*)(q + 0x124));
            *(s32*)(q + 0x12C) = Trig_SinInl(*(s32*)(q + 0x124));
        }
        kind = 0;
    }
    c = 0;
    if (kind == 2) {
        hit = Coll_BikeBike(r, q, fl, ang, lat, lon, &b, &a, v);
    } else if (kind == 1) {
        hit = Coll_SweepRacers(q, r, &a, &b, v, &c);
        if (*(u8**)(r + 0x358) != NULL && hit == NULL) {
            hit = Coll_SweepRacers(r, q, &b, &a, v, &c);
        }
    } else {
        hit = func_800AA140((u8*)q, (u8*)r, &a, &b, (u8*)v);
    }
    if (b != 0 || a != 0) {
        if (*(s32*)(hit + 0x440) == 0) {
            hit = *(u8**)(hit + 0x358);
        }
        if (hit == r) {
            o = q;
            x = b;
            y = a;
        } else {
            o = r;
            x = a;
            y = b;
        }
        if (noRec == 0) {
            Obj_Translate(hit, (u8*)v, 1);
        }
        if (kind > 0) {
            res = 1;
            if (c > 0) {
                Coll_SharedDir((Racer*)o, (Racer*)hit, dir);
                Vec3_ScaleS(Fix_Mul64(*(s32*)(o + 0x240), c), dir, w);
                Obj_Translate(r, (u8*)w, 1);
                Obj_Translate(q, (u8*)w, 1);
                *(u32*)(r + 0x228) = (u32)c >= *(u32*)(r + 0x228) ? c : *(u32*)(r + 0x228);
                *(u32*)(q + 0x228) = (u32)c >= *(u32*)(q + 0x228) ? c : *(u32*)(q + 0x228);
            }
            for (i = 0; i < gNumCollHits; i++) {
                if (gCollHits[i].a == *(u16*)(hit + 0xAC) && gCollHits[i].b == *(u16*)(o + 0xAC)) {
                    break;
                }
                if (gCollHits[i].a == *(u16*)(o + 0xAC) && gCollHits[i].b == *(u16*)(hit + 0xAC)) {
                    break;
                }
            }
            if (i >= 8) {
                Coll_RacerRacer(hit, o, x, y);
                return 1;
            }
            if (noRec != 0 && i < gNumCollHits) {
                return 1;
            }
            gCollHits[i].a = *(u16*)(hit + 0xAC);
            gCollHits[i].v[0] = v[0];
            gCollHits[i].v[1] = v[1];
            gNumCollHits++;
            gCollHits[i].v[2] = v[2];
            gCollHits[i].b = *(u16*)(o + 0xAC);
            gCollHits[i].unk1C = x | (y << 16);
            if (gCollGroup3Mask & (1 << *(u16*)(hit + 0xAC))) {
                func_800A7AB4(hit, (u8*)v, *(u16*)(o + 0xAC));
            }
        } else {
            Coll_RacerRacer(hit, o, x, y);
        }
    }
    return res;
}
