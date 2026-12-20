// func_80090D84 (ovl_g, bike m loses racer r = m+0x254: a fall animation by the racer's 0x238 bits (0x20 — hit, 0x140,
// 0x680, otherwise a normal fall with braking 0x1E0 and a random player reaction 0x224 via Rand_Next), then
// HitHist_Clear, HitHist_Push events and in mode 1 — Cop_Arrest for nearby players): draft, 20 difference blocks of
// 441 instructions. The stack frame already matches (k is assigned only after Rand_Next, the tail flag is a separate
// variable fin). Remaining: m and keep swap registers (s2/s3), minor order differences in choosing k and in the
// distance check.
// func_80090D84 (ovl_g, мотоцикл m втрачає гонщика r = m+0x254: анімація падіння за бітами 0x238 гонщика (0x20 — удар,
// 0x140, 0x680, інакше звичайне падіння з гальмуванням 0x1E0 і випадковою реакцією гравця 0x224 через Rand_Next), далі
// HitHist_Clear, події HitHist_Push і в режимі 1 — Cop_Arrest для гравців поруч): чернетка, 20 блоків розбіжностей
// із 441 інструкції. Кадр стека вже збігається (k присвоюється лише після Rand_Next, прапорець хвоста — окрема змінна
// fin). Лишилось: m і keep міняються регістрами (s2/s3), дрібні відмінності порядку у виборі k й перевірці відстані.
extern s16 gRiderLossDist[][2];
void HitLog_CreditFall(Racer* r);
#define SLOT(x) (*(u8**)((x) + 0x43C))

void func_80090D84(u8* m) {
    s16 ev[2];
    s32 keep = 1;
    u8* r;
    u32 fl;
    s32 side;
    s32 k;
    s32 fin;
    u16* h;
    s32 x;
    s32 i;
    Racer* o;
    s32 dx;
    s32 dz;
    s32 t;
    Player* pl;

    if (*(u32*)(m + 0x25C) >= 2) {
        goto done;
    }
    r = *(u8**)(m + 0x254);
    side = (m[0x23C] >> 5) & 1;
    SLOT(r)[0xF] = 0;
    fl = *(u32*)(r + 0x238);
    if (!(fl & 0x7FF)) {
        if (*(u32*)(m + 0x228) & 0x60000) {
            Racer_PlayAnim((-side & 0x31) + 0x2A, (Racer*)m, ((*(u32*)(m + 0x228) & 0x40000) != 0) << 8);
        } else {
            Racer_PlayAnim((-side & 0x31) + 0x29, (Racer*)m, 0);
        }
    } else if ((fl & 0x18000) || ((fl & 0x400) && (*(u32*)(m + 0x228) & 0x60000))) {
        Racer_PlayAnim(0x2A, (Racer*)m, ((*(u32*)(m + 0x228) & 0x40000) != 0) << 8);
    } else {
        fl = *(u32*)(r + 0x238);
        k = 0;
        if (fl & 0x20) {
            Racer_PlayAnim((-side & 0x32) + 0x27, (Racer*)m,
                          (*(s32*)(r + 0x2A4) < 0 || ((fl & 0x40) && *(s32*)(r + 0x28C) > 0)) << 8);
            keep = 0;
        } else if (fl & 0x140) {
            keep = 0;
            Racer_PlayAnim((-side & 0x33) + 0x26, (Racer*)m, (*(s32*)(r + 0x2A4) >> 31) & 0x100);
        } else if ((fl & 0x680) && !(fl & 0x40000)) {
            Racer_PlayAnim((-side & 0x31) + 0x29, (Racer*)m, 0);
            keep = (*(u32*)(r + 0x238) & 0x480) != 0;
        } else {
            Racer_PlayAnim((-side & 0x30) + 0x28, (Racer*)m, 0);
            if (!(*(u32*)(r + 0x238) & 0x20000)) {
                *(s32*)(m + 0x1E0) = Fix_Mul64(*(s32*)(m + 0x1E0), 0xC000);
            }
            t = *(s32*)(m + 0x1E0);
            *(s32*)(m + 0x1E0) = t >= 0x50000 ? t : 0x50000;
            Mat3_CopyS(9, (u16*)(r + 0x1B0), (u16*)(m + 0x1B0));
            *(u32*)(r + 0x238) &= 0xFFF9FFFF;
            keep = 0;
            if (((*(u16*)(m + 0xAC) >> 5) == 1) & ((*(u16*)(m + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) {
                if (side) {
                    o = *(Racer**)(*(u8**)(m + 0x254) + 0x358);
                } else {
                    o = *(Racer**)(m + 0x254);
                }
                pl = &gPlayers[o->unkAC];
                pl->flags &= 0xFFFD7FFF;
                if (pl->unk304 == 0) {
                    h = *(u16**)(r + 0x33C);
                    if (h != NULL && (h[0] >> 5) == 8 && (h[1] & 0x200)) {
                        k = 1;
                    } else if (*(u32*)(m + 0x228) & 0x10000) {
                        k = 0;
                    } else {
                        t = Vec3_DotS((s16*)(r + 0x334), (s16*)(*(u8**)(r + 0x154) + 0xE));
                        if (ABS(t) > 0xDDB1) {
                            x = Rand_Next() % 100;
                            if (x < 0x32) {
                                k = 0;
                            } else {
                                k = 2;
                                if (x < 0x14) {
                                    k = 1;
                                }
                            }
                        } else {
                            k = 0;
                        }
                    }
                    switch (k) {
                        case 1:
                            pl->flags |= 0x8000;
                            break;
                        case 2:
                            pl->unk318 = 0;
                            pl->flags |= (*(u32*)(r + 0x238) & 4) ? 0x80020000 : 0x20000;
                            break;
                    }
                }
            }
        }
    }
    if (!keep) {
        HitLog_CreditFall(r);
    }
    Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x1B6), 0xFFFF0000, (s32*)(m + 0xB8));
    *(s32*)(m + 0x1D4) = *(s32*)(m + 0xB8);
    *(s32*)(m + 0x1D8) = *(s32*)(m + 0xBC);
    *(s32*)(m + 0x1DC) = *(s32*)(m + 0xC0);
    HitHist_Clear(r);
    fin = 0;
    if (*(s32*)(SLOT(r) + 0x28) != 0 || SLOT(r)[0x27] >= 0xF8) {
        fin = 1;
    }
    ev[0] = (-fin & 0xFFFE) + 4;
    ev[1] = 0xE0;
    HitHist_Push(ev, 1, (Racer*)r);
    *(s32*)(r + 0x39C) = 0;
    *(s32*)(r + 0x394) = 0;
    *(s32*)(r + 0x398) = 0;
    *(u32*)(r + 0x234) &= 0xFFF7FFFF;
    ev[0] = 0;
    ev[1] = 0xE0;
    HitHist_Push(ev, 0, (Racer*)r);
    if (!side && *(u16*)(r + 0xAC) < gGameState->numPlayers) {
        EngineSnd_SetMounted(*(u16*)(r + 0xAC), 1);
    }
    if (*(u32*)(m + 0x228) & 0x10000) {
        Racer_UpdateKnockdown(m);
    }
    if ((gGameState->raceMode & 1) && (SLOT(r)[1] & 0xF) != 2 && gGameState->raceMode != 0x21) {
        for (i = 0; i < (s32)gGameState->numPlayers; i++) {
            u8* p = (u8*)gRacers[i];

            if ((SLOT(p)[1] & 0xF) == 2 && SLOT(r)[0x27] <= gNumRacers) {
                dx = *(s16*)(p + 0xBA) - *(s16*)(r + 0xBA);
                dz = *(s16*)(p + 0xC2) - *(s16*)(r + 0xC2);
                dx = ABS(dx);
                dz = ABS(dz);
                if (dx < dz) {
                    t = dx;
                    dx = dz;
                    dz = t;
                }
                t = dz + (dz >> 1);
                t = dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6);
                if (*(s32*)(p + 0x1E0) > 0x8F0D8 && t < gRiderLossDist[gGameState->difficulty][1]) {
                    Cop_Arrest(p, r, 9);
                }
            }
        }
    }
done:
    *(u32*)(m + 0x228) &= 0xFFFF7FFF;
}
#undef SLOT
