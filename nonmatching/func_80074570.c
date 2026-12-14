// func_80074570 (G): 77 structural differences (2026-10-29; was 82 — one division via inline SDivInl). The registers
// differ from the very start: in the original r is s0, m is s2, speed v is s4 (lives across the call), bit 27 of flags
// 0x230 is s5, dv is in the argument slot sp+0x40. The branch order is already as in the original (0x268 || fly first,
// x >= d first, 0x20000 → 0x10000 → the rest), the cosine via +1 (Trig_SinCosInl, here a copy TrigSC_T).
// AddIfT/TrigSC_T are copies of AddIf and Trig_SinCosInl, which are defined further down in ovl_g.c: move them up
// before inserting.
// func_80074570 (G): 77 структурних розбіжностей (2026-10-29; було 82 — одне ділення через inline SDivInl). Регістри
// інші з самого початку: в оригіналі r — s0, m — s2, швидкість v — s4 (зберігається на час виклику), біт 27 прапорців
// 0x230 — s5, dv — у слоті аргументу sp+0x40. Порядок гілок уже як в оригіналі (0x268 || fly першою, x >= d першою,
// 0x20000 → 0x10000 → решта), косинус — через +1 (Trig_SinCosInl, тут копія TrigSC_T). AddIfT/TrigSC_T — копії AddIf і
// Trig_SinCosInl, які в ovl_g.c визначено нижче: перед вставкою перенести їх вище.
static inline s32 TrigSC_T(s32 a, s32 c) {
    s16* t = (s16*)gSinCosTbl;

    return t[((a & 0xFFF) << 1) + c] << 4;
}

static inline s32 AddIfT(s32 c, s32 d, s32 b) {
    return b + (-c & d);
}

static inline s32 SDivInl(s32 a, s32 b) {
    return FIX_DIV_SIGNED(a, b);
}

void func_80074570(u8* r, s32 att, s32 dv, s32 dt) {
    u8* m;
    u32 f;
    s32 hold;
    s32 fly;
    s32 v;
    s32 t;
    s32 x;
    s32 k;
    s32 w;
    s32 lim;
    s32 tgt;
    s32 hit;
    s32 lo;
    s32 q;
    s32 aq;
    s32 a;

    f = *(u32*)(r + 0x230);
    hold = (f >> 27) & 1;
    fly = (*(u32*)(r + 0x238) & 0x600) != 0;
    v = AddIfT(fly, *(s32*)(r + 0x1E0) - *(s32*)(r + 0x240), *(s32*)(r + 0x240));
    m = *(u8**)(r + 0x22C);
    if ((f & 0x108000) == 0x8000) {
        if (f & 0x80) {
            *(s32*)(r + 0x2C8) = (f & 0x10000) ? 0 : -*(s32*)(m + 0x1A0);
            *(s32*)(r + 0x248) = 0;
            *(u32*)(r + 0x230) &= ~0x80;
            *(u32*)(r + 0x234) &= ~2;
        }
        t = *(s32*)(r + 0x2C8);
        if (t < 0) {
            t += dt;
            *(s32*)(r + 0x2C8) = t;
            if (t > 0) {
                t = 0;
            }
            *(s32*)(r + 0x2C8) = t;
        } else if (*(s32*)(r + 0x27C) != 0) {
            if (t == 0) {
                if (v < *(s32*)(m + 0x164)) {
                    v = *(s32*)(m + 0x16C);
                } else if (v > *(s32*)(m + 0x168)) {
                    v = *(s32*)(m + 0x170);
                } else {
                    v = *(s32*)(m + 0x16C) + Fix_Mul64(v - *(s32*)(m + 0x164), *(s32*)(m + 0x174));
                }
                *(s32*)(r + 0x284) = *(s32*)(r + 0x27C);
                aq = ABS(*(s32*)(r + 0x284));
                v = SDivInl(aq, v);
                *(s32*)(r + 0x2D8) = v;
                if (v < 0x2666) {
                    *(u32*)(r + 0x230) |= 0x20000;
                }
            }
            v = *(s32*)(r + 0x2D8);
            x = *(s32*)(r + 0x2C8) + dt;
            *(s32*)(r + 0x2C8) = x;
            if (x >= v) {
                *(s32*)(r + 0x27C) = 0;
            } else {
                v = FIX_DIV_SIGNED(x, v);
                if (*(u32*)(r + 0x230) & 0x20000) {
                    v = 0x10000 - v;
                    k = *(s32*)(r + 0x284);
                } else if (*(u32*)(r + 0x230) & 0x10000) {
                    v = TrigSC_T((Fix_Mul64(0x1921F, v) * 652) >> 16, 1);
                    k = *(s32*)(r + 0x284);
                } else {
                    v = TrigSC_T((Fix_Mul64(0x3243F, v) * 652) >> 16, 1) + 0x10000;
                    k = *(s32*)(r + 0x284) >> 1;
                }
                *(s32*)(r + 0x27C) = Fix_Mul64(k, v);
            }
        }
        Racer_Steer(r);
        if (*(s16*)(m + 0x1BE) != 0) {
            *(s32*)(r + 0x1E8) = 0;
        }
        if (att) {
            *(s32*)(*(u8**)(r + 0x358) + 0x1E8) = *(s32*)(r + 0x1E8);
        }
        if (dv == 0) {
            return;
        }
        *(s32*)(r + 0x1E8) += dv;
        lim = *(s32*)(m + 0xE8);
        *(s32*)(r + 0x1E8) = CLAMP_LOHI(*(s32*)(r + 0x1E8), -lim, lim);
    } else {
        if (att) {
            w = *(s32*)(*(u8**)(r + 0x358) + 0x1E8);
        } else {
            w = *(s32*)(r + 0x1E8);
        }
        *(u32*)(r + 0x230) &= ~0x30000;
        if (*(s32*)(r + 0x268) != 0 || fly) {
            *(s32*)(r + 0x248) = Fix_Mul64(*(s32*)(r + 0x248), *(s32*)(m + 0x138));
            t = Fix_Mul64(*(s32*)(m + 0xE8), *(s32*)(m + 0x138));
            lim = ABS(w);
            if (lim < t) {
                lim = t;
            }
        } else {
            lim = *(s32*)(m + 0xE8);
            if (att && w > 0) {
                *(s32*)(r + 0x248) = Fix_Mul64(*(s32*)(r + 0x248), *(s32*)(m + 0x134));
            }
        }
        if ((*(u32*)(r + 0x234) & 6) == 4) {
            *(s32*)(r + 0x248) = Fix_Mul64(*(s32*)(r + 0x248), *(s32*)(m + 0x13C));
        }
        tgt = *(s32*)(r + 0xC4);
        x = Fix_MulInl(*(s32*)(r + 0x248), dt) + w;
        hit = 0;
        if ((*(u32*)(r + 0x230) & 0x200000) && ((w <= tgt && tgt <= x) || (tgt <= w && x <= tgt))) {
            hit = 1;
        }
        x = AddIfT(hit, tgt - x, x);
        lo = *(s32*)(m + 0xE0) >> 1;
        if (hold) {
            if (*(u32*)(r + 0x230) & 0x1000000) {
                *(u32*)(r + 0x230) &= ~0x1000000;
                x = tgt;
            }
            if (*(u32*)(r + 0x230) & 0x400000) {
                *(s32*)(r + 0x39C) = 0x50000;
            } else if (x != tgt && ABS(tgt) > 0x6666 && !(**(u8**)(r + 0x43C) & 1)) {
                q = FIX_DIV_SIGNED(tgt - w, dt);
                a = *(s32*)(m + 0x178);
                aq = ABS(q);
                if (aq > a) {
                    *(s32*)(r + 0x39C) = *(s32*)(m + 0x164);
                } else if (aq > *(s32*)(m + 0x17C)) {
                    *(s32*)(r + 0x39C) = *(s32*)(m + 0x164) + FIX_DIV_SIGNED(aq - a, *(s32*)(m + 0x180));
                }
                if (lo < *(s32*)(r + 0x39C)) {
                    lo = *(s32*)(r + 0x39C);
                }
                *(s32*)(r + 0x39C) = lo;
            }
        }
        if (att) {
            *(s32*)(*(u8**)(r + 0x358) + 0x1E8) = x;
        }
        x += dv;
        *(s32*)(r + 0x1E8) = CLAMP_LOHI(x, -lim, lim);
    }
    Racer_LeanFromSteer(r);
}
