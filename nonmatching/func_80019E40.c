// Snd_Calc3D (racesnd, restored 2026-10-29 from the old wip): 22 — ours copies parameter z to t0 on entry (in the
// original it is modified in a2), then a register shift; permuter (10 min) — only a hack with duplicated branches
// Volume, pan and pitch (Doppler effect) of a sound from point (x, z) for listener i; (x2, z2) — the same point in the
// previous frame, compared with the listener's previous position. pitch may be NULL
// Snd_Calc3D (racesnd, відновлено 2026-10-29 зі старої wip): 22 — у нас параметр z копіюється в t0 на вході (в
// оригіналі змінюється в a2), далі зсув регістрів; permuter (10 хв) — лише хак із продубльованими гілками
// Гучність, панорама й висота (ефект Доплера) звуку з точки (x, z) для слухача i; (x2, z2) — та сама точка в
// попередньому кадрі, порівнюється з попередньою позицією слухача. pitch може бути NULL
void Snd_Calc3D(s32 i, s32 x, s32 z, s32 x2, s32 z2, s32* vol, s32* pan, s32* pitch, s32 shift) {
    Unk48b* l = &D_8005B40C[i];
    s32 ang = 0;
    s32 t;
    s32 a;
    s32 b;
    s32 d;

    if (D_8005B40C == NULL) {
        *vol = 0x7F;
        *pan = 0x40;
        return;
    }
    *pan = l->unk14;
    x -= l->unk4;
    z -= l->unk8;
    a = ABS(x);
    b = ABS(z);
    if (a < b) {
        t = a;
        a = b;
        b = t;
    }
    t = b + (b >> 1);
    d = (a - (a >> 5) - (a >> 7) + (t >> 2) + (t >> 6)) >> shift;
    if (d > 0x400000) {
        *vol = 0;
        if (pitch != NULL) {
            *pitch = 0x10000;
        }
        return;
    }
    if (d <= 0xFFFF) {
        *vol = 0x7F;
    } else {
        t = 0x7F - (d >> 15);
        *vol = CLAMP0(t, 0x7F);
        ang = Fix_Atan2(x, -z);
        if (gGameState->numPlayers == 1) {
            *pan = ((((l->unk0 - ang) & 0xFFF) >> 4) + 0x40) & 0xFF;
        }
    }
    if (pitch != NULL) {
        s32 x3 = x2 - l->unkC;
        s32 z3 = z2 - l->unk10;
        s32 a2;
        s32 b2;
        s32 t2;
        s32 d2;

        a2 = ABS(x3);
        b2 = ABS(z3);
        if (a2 < b2) {
            t2 = a2;
            a2 = b2;
            b2 = t2;
        }
        t2 = b2 + (b2 >> 1);
        d2 = a2 - (a2 >> 5) - (a2 >> 7) + (t2 >> 2) + (t2 >> 6);
        a2 = Fix_Atan2(x3, -z3);
        d2 = (d2 >> 8) * (((s16*)gSinCosTbl)[(((a2 - ang) & 0xFFF) << 1) | 1] >> 4);
        t2 = d2 + 0x2000000;
        if (t2 > 0) {
            *pitch = Fix_Div(0x2000000, t2);
        } else {
            *pitch = -Fix_Div(0x2000000, -t2);
        }
    }
}
