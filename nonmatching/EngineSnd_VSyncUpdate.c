// EngineSnd_VSyncUpdate (racesnd, restored 2026-10-29 from an old wip): 2 structural — registers r (unk38 in a0 in the
// original) and the m/vol pair (s2/s3 swapped). Found (permuter): `m = e->unk60 = e->unk60 + e->unk68`. Did not help:
// declaration order, `e->unk30 = r = …`, unk30 + unk38. The r2 form (rpm = clamped unk30, then pitch = rpm + (-turbo &
// (e->unk30 >> 2))) gives 0 structural and 30 register mismatches, but the mixed read is unnatural
// EngineSnd_VSyncUpdate (racesnd, відновлено 2026-10-29 зі старої wip): 2 структурних — регістри r (unk38 у a0 в
// оригіналі) і пари m/vol (s2/s3 навпаки). Знайдено (permuter): `m = e->unk60 = e->unk60 + e->unk68`. Не допомогли:
// порядок оголошень, `e->unk30 = r = …`, unk30 + unk38. r2-форма (rpm = обмежене unk30, далі pitch = rpm + (-turbo &
// (e->unk30 >> 2))) дає 0 структурних і 30 регістрових, але змішане читання неприродне
extern s32 gEngineSndTurn;
void RaceSfx_SetVolPitch(u32 h, SfxParams* p);
// Per-frame engine sound update for player gEngineSndTurn (in the two-player game players take turns): RPM unk30
// and mix unk60 approach their targets, then the pitch and volume of four voices
// Покадрове оновлення звуку двигуна гравця gEngineSndTurn (у грі вдвох гравці по черзі): оберти unk30
// і суміш unk60 наближаються до цілей, далі висота й гучність чотирьох голосів
void EngineSnd_VSyncUpdate(void) {
    Unk84* e;
    SfxParams p;
    s32 r;
    s32 m;
    s32 turbo;
    s32 vol;
    s32 k;

    if (gLoadedOverlays & 4) {
        if (gGameState->numPlayers == 2 || gEngineSndTurn == 0) {
            e = &gEngineSnd[gEngineSndTurn];
            r = e->unk38 + e->unk30;
            e->unk30 = r;
            e->unk30 = ((e->unk30 - e->unk34) * e->unk38 >= 0) ? e->unk34 : e->unk30;
            m = e->unk60 = e->unk60 + e->unk68;
            e->unk60 = ((r - e->unk64) * e->unk68 >= 0) ? e->unk64 : e->unk60;
            if (e->started) {
                turbo = (e->racer->unk234 >> 9) & 1;
                p.pan = e->unk74;
                p.pitch = e->unk30 + (-turbo & (e->unk30 >> 2));
                p.pitch = (p.pitch * e->unk78) >> 16;
                vol = e->unk70;
                if (turbo) {
                    p.vol = vol;
                } else {
                    p.vol = (vol * m) >> 7;
                }
                RaceSfx_SetVolPitch(e->unk10, &p);
                if (e->unk14 != 0) {
                    if (turbo) {
                        p.vol = vol;
                        p.pitch = (p.pitch >> 1) + (p.pitch >> 2);
                    } else {
                        p.vol = (vol * (0x7F - m)) >> 7;
                    }
                    RaceSfx_SetVolPitch(e->unk14, &p);
                } else {
                    p.pitch = (e->unk78 * ((s32 (*)(s32, s32, s32))SndBank_GetPitch)(e->bank, 4, 0)) >> 16;
                    p.vol = vol;
                    RaceSfx_SetVolPitch(e->unk18, &p);
                }
                k = e->unk30 >> 4;
                p.vol = (vol * (k < 0x80 ? k : 0x7F)) >> 7;
                p.pitch = (p.pitch * e->unk2C[3]) >> 16;
                p.pitch = (p.pitch * e->unk78) >> 16;
                RaceSfx_SetVolPitch(e->unk1C, &p);
                p.vol = 0;
                p.pitch = (e->unk30 >> e->unk2C[4]) + e->unk40;
                p.pitch = (p.pitch * e->unk78) >> 16;
                RaceSfx_SetVolPitch(e->unk20, &p);
            }
        }
        gEngineSndTurn ^= 1;
    }
    Snd_FlushKeys();
}
