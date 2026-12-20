// Draft (overlay G): 2 differing instructions. The original loads 0xB0 straight into s0 (lw s0,0xB0(t0); addu
// s0,s0,t1), ours via v0. The ±K clamps are written as expanded expressions; one variable k (register s0, as in the
// original) holds both the bound and bit 0x100.
// Did not help (2026-10-30): a different order of addends and declarations, k = B0; k += …, a separate variable for the
// product, permuter 900 s. Checked again: `k = B0; k += …` gives the needed lw s0 and addu s0,s0,t1, but then t also
// goes to s0 — 12 mismatches; in a separate test file without the rest of the function this piece matches.
// Чернетка (оверлей G): 2 розбіжні інструкції. Оригінал завантажує 0xB0 одразу в s0 (lw s0,0xB0(t0); addu s0,s0,t1),
// у нас — через v0. Обмеження ±K записано розгорнутими виразами; одна змінна k (регістр s0, як в оригіналі) тримає і
// межу, і біт 0x100.
// Не допомогли (2026-10-30): інший порядок доданків і оголошень, k = B0; k += …, окрема змінна для добутку, permuter
// 900 с. Перевірено ще раз: `k = B0; k += …` дає потрібні lw s0 і addu s0,s0,t1, але t тоді теж іде в s0 — 12
// розбіжностей; в окремому тестовому файлі без решти функції цей фрагмент збігається.
void Racer_RevStanding(u8* r, s32 dt) {
    u8* t;
    s32 best;
    s32 bi;
    s32 i;
    s32 k;
    s32 v;
    s32 a;
    s32 b;
    s32 c;
    s32 m;
    u32 fl;

    best = 0;
    bi = 0;
    t = *(u8**)(r + 0x22C);
    for (i = 0; i < 29; i++) {
        if (best < ((s32*)(t + 0x3C))[i]) {
            bi = i;
            best = ((s32*)(t + 0x3C))[i];
        }
    }
    k = *(s32*)(t + 0xB0) + bi * *(s32*)(t + 0xB8);
    *(s32*)(r + 0x25C) += Fix_Mul64(0x27100000, dt);
    if (*(s32*)(r + 0x25C) < k) {
        k = *(s32*)(r + 0x25C);
    }
    *(s32*)(r + 0x25C) = k;
    fl = *(u32*)(r + 0x230);
    if (fl & 0x300) {
        k = fl >> 8;
        k &= 1;
        m = -k;
        a = *(s32*)(r + 0x27C) + Fix_Mul64((m & -0x860A) + 0x4305, dt);
        *(s32*)(r + 0x27C) = a + (((a + 0x4305) >> 31) & (-0x4305 - a)) + (((0x4305 - a) >> 31) & (0x4305 - a));
        b = *(s32*)(r + 0x1E8) + Fix_Mul64((m & -0x20000) | 0x10000, dt);
        *(s32*)(r + 0x1E8) = b + (((b + 0x10000) >> 31) & (-0x10000 - b)) + (((0x10000 - b) >> 31) & (0x10000 - b));
        c = *(s32*)(r + 0x2A4) + Fix_Mul64((m & -0x6666) + 0x3333, dt);
        *(s32*)(r + 0x2A4) = c + (((c + 0x3333) >> 31) & (-0x3333 - c)) + (((0x3333 - c) >> 31) & (0x3333 - c));
        *(s16*)(r + 0x33A) = *(s32*)(r + 0x27C) * 341 / 0x4305;
    }
    if (ABS(*(s32*)(r + 0x27C)) < 0x477) {
        *(s32*)(r + 0x27C) += (s32)(Rand_Next() % 2286) - 0x477;
    }
    v = *(s32*)(r + 0x268) + ((s32)(Rand_Next() % 2286) - 0x477);
    *(s32*)(r + 0x2BC) = 0x20000;
    *(u32*)(r + 0x234) |= 0x8000000;
    *(s32*)(r + 0x240) = 0;
    *(s32*)(r + 0x268) = v + (((v + 0x1657) >> 31) & (-0x1657 - v)) + (((0x1657 - v) >> 31) & (0x1657 - v));
}
