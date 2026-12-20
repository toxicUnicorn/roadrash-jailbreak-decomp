// Racer_LandHit (ovl_g, a hit of racer r on o: damage dmg = force · max(0x60, 0xF) · 0xC / 0x4000 takes off "health"
// 0xF and 0xE of slot 0x43C (bit 0x20 in 0x44 when crossing 0x40/0x20), sounds 0x6D/0x60/0x61, hit history IdSet_Add
// 0x40/0x42, a fall via Racer_OnKnocked, animation Racer_PlayAnim; returns 1 if the animation was started): first draft,
// 51 structural (2026-10-29; was 78): if instead of ternaries (id, bit 0x20, maximum 0x60), the quotient (dmg + 1) /
// gHitDamageScale before the v < 0 check, u32 hp; remaining are registers s3/s4 and where (k & ~0xF) ^ 0x100 is computed.
// Racer_LandHit (ovl_g, удар гонщика r по o: шкода dmg = сила · max(0x60, 0xF) · 0xC / 0x4000 знімає «здоров'я» 0xF і
// 0xE слота 0x43C (біт 0x20 у 0x44 при перетині 0x40/0x20), звуки 0x6D/0x60/0x61, історія ударів IdSet_Add 0x40/0x42,
// падіння через Racer_OnKnocked, анімація Racer_PlayAnim; повертає 1, якщо анімацію запущено): перша чернетка, 51
// структурна (2026-10-29; було 78): if замість тернарних (id, біт 0x20, максимум 0x60), частка (dmg + 1) / gHitDamageScale
// до перевірки v < 0, u32 hp; лишилися регістри s3/s4 і місце обчислення (k & ~0xF) ^ 0x100.
extern s32 gHitDamageScale[];
s32 Racer_PlayAnim(s32 a, Racer* r, s32 c);

#define SLOT(x) (*(u8**)((x) + 0x43C))
#define MOTO(x) (*(u8**)((x) + 0x354))
#define PAIR(x) (*(u8**)((x) + 0x358))

s32 Racer_LandHit(u8* r, u8* o, u32 k, u32 f) {
    s32 dmg = 0;
    s32 res = 0;
    u8* m = MOTO(r);
    s32 pw;
    u32 ids;
    u16 anim;
    u8* s;
    u8* t;
    s32 v;
    u32 hp;
    s32 q;
    s32 mx;
    s32 snd;
    u16 id;
    u8 b;

    anim = AnimSeq_GetHit(m, MOTO(o), f & 1, &pw);
    if (f & 1) {
        SLOT(r)[0x3D] = (((SLOT(r)[0x3D] & 0xF) + 1) & 0xF) | (SLOT(r)[0x3D] & 0xF0);
        if (!(m[0x23C] & 0x20)) {
            ids = *(u16*)(SLOT(r) + 0x42);
            if (*(s32*)(o + 0x440) == 0) {
                id = *(u16*)(PAIR(o) + 0xAC);
            } else {
                id = *(u16*)(o + 0xAC);
            }
            IdSet_Add(id, &ids);
            *(u16*)(SLOT(r) + 0x42) = ids;
        }
        if (!(MOTO(o)[0x23C] & 0x20)) {
            ids = *(u16*)(SLOT(o) + 0x40);
            IdSet_Add(*(u16*)(r + 0xAC), &ids);
            *(u16*)(SLOT(o) + 0x40) = ids;
        }
        if (*(s8*)(m + 0x23C) & 0x80) {
            pw *= 3;
        }
        if (*(s8*)(m + 0x23C) & 0x80) {
            Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), 0x69, 0);
        }
        s = SLOT(r);
        mx = 0x60;
        if (s[0xF] > 0x60) {
            mx = s[0xF];
        }
        dmg = pw * mx * s[0xC] / 0x4000;
        t = SLOT(o);
        hp = t[0xF];
        v = hp - dmg;
        q = (dmg + 1) / gHitDamageScale[gGameState->difficulty];
        if (v < 0) {
            snd = (s[1] & 0xF) == 0 ? 0x60 : 0x61;
            t[0xF] = 0;
            if (*(u16*)(r + 0xAC) < gGameState->numPlayers || *(s32*)(r + 0x440) == 0) {
                HitSfx_Defer((s32)r, 0x6D, 4, 0);
                HitSfx_Defer((s32)r, snd, 10, *(u16*)(r + 0xAC));
            }
        } else {
            b = t[0x44];
            if ((hp >= 0x40 && v < 0x40) || (hp >= 0x20 && v < 0x20)) {
                b |= 0x20;
            }
            t[0x44] = b;
            SLOT(o)[0xF] = v;
        }
        v = SLOT(o)[0xE] - q;
        if ((MOTO(o)[0x23C] & 0x20) && v <= SLOT(PAIR(o))[0xE]) {
            v = SLOT(PAIR(o))[0xE];
        }
        if (v <= 0) {
            SLOT(o)[0xE] = 0;
        } else {
            t = SLOT(o);
            b = t[0x44];
            if ((t[0xE] >= 0x40 && v < 0x40) || (t[0xE] >= 0x20 && v < 0x20)) {
                b |= 0x20;
            }
            t[0x44] = b;
            SLOT(o)[0xE] = v;
        }
        Stats_Inc(r, 2, 0);
        Stats_Inc(o, 2, 1);
    }
    if (SLOT(o)[0xF] == 0) {
        if (!(*(u32*)(o + 0x238) & 0x3EC) && !(*(u32*)(o + 0x230) & 0x20000000)) {
            Racer_OnKnocked(o, SLOT(r)[0x3C], (k >> 8) & 1, r);
            Stats_Inc(r, 1, 0);
            Stats_Inc(o, 1, 1);
        }
        if (PAIR(o) != r) {
            if (*(s32*)(o + 0x440) == 0) {
                t = SLOT(PAIR(o));
                v = t[0x25] - (t[0x24] >> 4);
                t[0x25] = v < 0 ? 0 : v;
            } else {
                t = SLOT(o);
                v = t[0x25] - (t[0x24] >> 4);
                if (v < 0) {
                    v = 0;
                }
                t[0x25] = v;
            }
        }
    }
    HitLog_Add((Racer*)r, (s32)o);
    if (*(u32*)(MOTO(o) + 0x25C) < 2) {
        if (f & 1) {
            if (!(*(u32*)(o + 0x238) & 0x7FF)) {
                if (*(s32*)(o + 0x440) != 0) {
                    v = m[0x239];
                    if (m[0x23C] & 0x20) {
                        v -= 0x14;
                    }
                    Racer_StartHitWobble(o, m[0x23A], v, (k >> 8) & 1);
                }
                if ((*(u16*)(o + 0xAC) < gGameState->numPlayers
                     || (*(s32*)(o + 0x440) == 0 && !(MOTO(o)[0x23C] & 0x40)))
                    && gDemoMode == 0) {
                    Racer_AttackRumble((Racer*)o, dmg);
                }
            }
            *(u32*)(*(u8**)(m + 0x21C) + 0x24) |= 0x80;
        }
        res = 1;
        Racer_PlayAnim(anim, (Racer*)MOTO(o), ((k & ~0xF) ^ 0x100) | 0x10);
    }
    if ((f & 1)
        && (*(u16*)(r + 0xAC) < gGameState->numPlayers || (*(s32*)(r + 0x440) == 0 && !(MOTO(r)[0x23C] & 0x40)))
        && gDemoMode == 0) {
        Racer_AttackRumble((Racer*)r, dmg);
    }
    return res;
}

#undef SLOT
#undef MOTO
#undef PAIR
