// func_8007F0BC (G, 2026-10-28, from Ghidra): 19 structural of 612 (was 39) (angles via Trig_SinCosInl2, as in
// Steer_UpdateList). The original loads 0x238 for air and state 0x1F earlier (before the position store), takes the
// gSinCosTbl address earlier in the steer branch and stores the 64-bit product on the stack in the roll branch.
// Vec_ScaleInl and Vec_AddScaledInl32 are new inline helpers (modelled on Vec_AddScaledInl from cddir.h): the original
// addresses these vectors through pointer parameters.
// 2026-10-29: the vertical 0x210 from 0x1C2/0x32E — inline Vec_MixInl with six s64 products (in the original all the
// multiplications first, one product on the stack); 0x238 is read once into st for air and `& 0x1F`. Remaining: the
// load of st after the position store (before it in the original), register a0/v1 for 0x234.
// func_8007F0BC (G, 2026-10-28, з Ghidra): 19 структурних з 612 (було 39) (кути через Trig_SinCosInl2, як у
// Steer_UpdateList). Оригінал раніше завантажує 0x238 для air і стану 0x1F (до запису позиції), раніше бере адресу
// gSinCosTbl у гілці steer і зберігає 64-бітний добуток у стек у гілці roll. Vec_ScaleInl і Vec_AddScaledInl32 — нові
// inline-помічники (за зразком Vec_AddScaledInl з cddir.h): оригінал адресує ці вектори через вказівники-параметри.
// 2026-10-29: вертикаль 0x210 з 0x1C2/0x32E — inline Vec_MixInl з шістьма s64-добутками (в оригіналі спершу всі
// множення, один добуток у стеку); 0x238 читається один раз у st для air і `& 0x1F`. Лишилось: завантаження st після
// запису позиції (в оригіналі до), регістр a0/v1 для 0x234.
static inline s32 Trig_SinCosInl2(s32 a, s32 c) {
    s16* t = (s16*)gSinCosTbl;

    return t[((a & 0xFFF) << 1) + c] << 4;
}
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a))))
// out = k * d (d — a 4.12 direction)
// out = k * d (d — напрямок 4.12)
static inline void Vec_ScaleInl(s16* d, s32 k, s32* out) {
    out[0] = Fix_MulInl(k, d[0] << 4);
    out[1] = Fix_MulInl(k, d[1] << 4);
    out[2] = Fix_MulInl(k, d[2] << 4);
}

// out = org + v * k
static inline void Vec_AddScaledInl32(s32* v, s32 k, s32* org, s32* out) {
    out[0] = Fix_MulInl(v[0], k) + org[0];
    out[1] = Fix_MulInl(v[1], k) + org[1];
    out[2] = Fix_MulInl(v[2], k) + org[2];
}

// func_8007F0BC: movement step of racer r over time dt (if it moves, spins or has angle 0x2A4) and its entry in the
// frame list 0x1F800000. An attached racer (0x600 in 0x238) moves point 0x310 at speed 0x1C8; its position is that
// point + 0x570A along axis 0x1B6 (with trailer 0x358 — another −2·0x130 along 0x1B0). Otherwise: speed 0x1C8 = 0x240
// · direction 0x1C2; the support point 0x1F8 — by speed (in the air with bit 18 in 0x234 — only projections onto axes
// 0x104/0x110 of companion 0x340 into 0x308/0x30C, in state 0xF or with bit 3 — via 0x310), position = support +
// offset 0x31C. The vertical 0x210 is turned towards 0x204 by angle 0x2E8 or 0x1E8 · dt (in state 0x1F) or computed
// from 0x1C2/0x32E by angle 0x2A4; the support is shifted by −0x134 along 0x210.
// func_8007F0BC: крок руху гонщика r за час dt (якщо він рухається, крутиться чи має кут 0x2A4) і запис у список кадру
// 0x1F800000. Прикріплений (0x600 у 0x238) рухає точку 0x310 зі швидкістю 0x1C8, а його позиція — ця точка + 0x570A
// уздовж осі 0x1B6 (з причепом 0x358 — ще −2·0x130 уздовж 0x1B0). Інакше: швидкість 0x1C8 = 0x240 · напрям 0x1C2;
// точка опори 0x1F8 — за швидкістю (у повітрі з бітом 18 у 0x234 — лише проєкції на осі 0x104/0x110 супутника 0x340 у
// 0x308/0x30C, у стані 0xF чи з бітом 3 — через 0x310), позиція = опора + зсув 0x31C. Вертикаль 0x210 повертає до
// 0x204 на кут 0x2E8 чи 0x1E8 · dt (у стані 0x1F) або обчислює з 0x1C2/0x32E за кутом 0x2A4; опору зсуває на −0x134
// уздовж 0x210.
// Vec_MixInl: out = c·a + s·b (1.12 angles): all six 64-bit products first, then the sums
// Vec_MixInl: out = c·a + s·b (кути 1.12): спершу всі шість 64-бітних добутків, потім суми
static inline void Vec_MixInl(s16* a, s16* b, s32 c, s32 s, s16* out) {
    s64 a0 = (s64)c * (a[0] << 4);
    s64 b0 = (s64)s * (b[0] << 4);
    s64 a1 = (s64)c * (a[1] << 4);
    s64 b1 = (s64)s * (b[1] << 4);
    s64 a2 = (s64)c * (a[2] << 4);
    s64 b2 = (s64)s * (b[2] << 4);

    out[0] = ((s32)(a0 >> 16) + (s32)(b0 >> 16)) >> 4;
    out[1] = ((s32)(a1 >> 16) + (s32)(b1 >> 16)) >> 4;
    out[2] = ((s32)(a2 >> 16) + (s32)(b2 >> 16)) >> 4;
}

void func_8007F0BC(u8* r, s32 dt) {
    u32 st;
    s32 att;
    s32 k;
    s32 held;
    s32 air;
    s32 steer;
    s32 roll;
    s32 t;
    s32 a;
    u32 ang;
    s32 c;
    s32 s;
    u8* p;

    att = (*(u32*)(r + 0x238) & 0x600) != 0;
    if (SEL01(att, *(s32*)(r + 0x240), *(s32*)(r + 0x1E0)) != 0 || (*(u32*)(r + 0x234) & 0x8000)
        || (*(u32*)(r + 0x238) & 0xF) || *(s32*)(r + 0x1E8) != 0 || *(s32*)(r + 0x2A4) != 0) {
        if (att) {
            if (*(u32*)(r + 0x238) & 0x800) {
                Racer_ResetMotion(r);
                *(u32*)(r + 0x238) |= 0x8000000;
                *(u32*)(r + 0x234) |= 0x800000;
            }
            Vec3_AddScaled((s32*)(r + 0x310), (s32*)(r + 0x1C8), dt, (s32*)(r + 0x310));
            Vec_AddScaledInl((s16*)(r + 0x1B6), 0x570A, (s32*)(r + 0x310), (s32*)(r + 0xB8));
            if (*(u8**)(r + 0x358) != NULL && *(s32*)(r + 0x440) != 0) {
                Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x1B0), *(s32*)(r + 0x130) * -2, (s32*)(r + 0xB8));
            }
        } else {
            k = *(s32*)(r + 0x240);
            *(s32*)(r + 0x31C) = *(s32*)(r + 0xB8) - *(s32*)(r + 0x1F8);
            *(s32*)(r + 0x320) = *(s32*)(r + 0xBC) - *(s32*)(r + 0x1FC);
            *(s32*)(r + 0x324) = *(s32*)(r + 0xC0) - *(s32*)(r + 0x200);
            Vec_ScaleInl((s16*)(r + 0x1C2), k, (s32*)(r + 0x1C8));
            if ((*(u32*)(r + 0x238) & 0x800) && (*(u32*)(r + 0x238) & 0x1E0)) {
                Racer_StartFallAngles(r);
                *(u32*)(r + 0x238) |= 0x8000000;
            }
            held = *(u32*)(r + 0x234) >> 18 & 1;
            if ((*(u32*)(r + 0x238) & 0xF) || (*(u32*)(r + 0x234) & 8)) {
                Vec3_AddScaled((s32*)(r + 0x310), (s32*)(r + 0x1C8), dt, (s32*)(r + 0x310));
                Vec3_AddScaledS((s32*)(r + 0x310), (s16*)(r + 0x210), -*(s32*)(r + 0x134), (s32*)(r + 0x1F8));
            } else if (held) {
                p = *(u8**)(r + 0x340);
                *(s32*)(r + 0x308) += Fix_Mul64(Fix_MulInl(*(s32*)(r + 0x1C8), *(s16*)(p + 0x104) << 4)
                                                    + Fix_MulInl(*(s32*)(r + 0x1CC), *(s16*)(p + 0x106) << 4)
                                                    + Fix_MulInl(*(s32*)(r + 0x1D0), *(s16*)(p + 0x108) << 4),
                                                dt);
                p = *(u8**)(r + 0x340);
                *(s32*)(r + 0x30C) += Fix_Mul64(Fix_MulInl(*(s32*)(r + 0x1C8), *(s16*)(p + 0x110) << 4)
                                                    + Fix_MulInl(*(s32*)(r + 0x1CC), *(s16*)(p + 0x112) << 4)
                                                    + Fix_MulInl(*(s32*)(r + 0x1D0), *(s16*)(p + 0x114) << 4),
                                                dt);
            } else {
                Vec_AddScaledInl32((s32*)(r + 0x1C8), dt, (s32*)(r + 0x1F8), (s32*)(r + 0x1F8));
            }
            steer = 0;
            st = *(u32*)(r + 0x238);
            air = st >> 14 & 1;
            *(s32*)(r + 0xB8) = *(s32*)(r + 0x1F8) + *(s32*)(r + 0x31C);
            *(s32*)(r + 0xBC) = *(s32*)(r + 0x1FC) + *(s32*)(r + 0x320);
            *(s32*)(r + 0xC0) = *(s32*)(r + 0x200) + *(s32*)(r + 0x324);
            if (((st & 0x1F) || (*(u32*)(r + 0x234) & 0x3400)) && !air) {
                steer = 1;
            }
            roll = 0;
            if ((!(*(u32*)(r + 0x238) & 0x600) && *(s32*)(r + 0x240) != 0) || air || held || *(s32*)(r + 0x1E8) != 0
                || *(s32*)(r + 0x2A4) != 0) {
                roll = 1;
            }
            t = dt;
            if ((*(u32*)(r + 0x238) & 0xF) && !air) {
                *(s32*)(r + 0x2D4) += dt;
                if (*(s32*)(r + 0x2D8) < *(s32*)(r + 0x2D4)) {
                    t = dt + (*(s32*)(r + 0x2D8) - *(s32*)(r + 0x2D4));
                }
            }
            if (steer) {
                a = *(s32*)(r + 0x2E8);
                if (a == 0) {
                    a = *(s32*)(r + 0x1E8);
                }
                if (a != 0) {
                    ang = (u32)(Fix_MulInl(a, t) * 0xA3) >> 14;
                    Vec3S_CombineToS((s16*)(r + 0x210), (s16*)(r + 0x204), (s16*)(r + 0x210),
                                  Trig_SinCosInl2(ang, 1), Trig_SinCosInl2(ang, 0));
                }
            } else if (roll) {
                *(s32*)(r + 0x240) = SEL01(*(s32*)(r + 0x24C) > 0 || *(s32*)(r + 0x240) > 0x3333
                                               || (*(u32*)(r + 0x230) & 0x300),
                                           0, *(s32*)(r + 0x240));
                if (*(s32*)(r + 0x1E8) != 0 || *(s32*)(r + 0x2A4) != 0 || held) {
                    a = Fix_Mul64(*(s32*)(r + 0x1E8) + *(s32*)(r + 0x2E8), dt);
                    ang = (u32)((a + *(s32*)(r + 0x2A4)) * 0xA3) >> 14;
                    c = Trig_SinCosInl2(ang, 1);
                    s = Trig_SinCosInl2(ang, 0);
                    Vec_MixInl((s16*)(r + 0x1C2), (s16*)(r + 0x32E), c, s, (s16*)(r + 0x210));
                }
            }
            Vec_AddScaledInl((s16*)(r + 0x210), -*(s32*)(r + 0x134), (s32*)(r + 0x1F8), (s32*)(r + 0x1F8));
        }
        **(u8***)0x1F800000 = r;
        *(u8***)0x1F800000 += 1;
    }
}
#undef SEL01
