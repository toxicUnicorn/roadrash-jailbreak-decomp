// Racer_StartFallAngles (ovl_g, resetting the racer state by the 0x238 flags: 0x40 — angle 0x290/0x294 and speeds via
// Fix_Mul64, 0x20 — angle 0x2B0 and rotation 0x2A8/0x27C, 0x80 — copying the direction to the bike, 0x100 — turnaround
// by Vec3_DotS): 43 structural (2026-10-29; was 60). The 0x40 branch matches (the 0x290 clamp is inline Max_S32, bit 15
// is a bitfield); branches 0x20, 0x80, 0x100 — per Ghidra: if with separate variables instead of ternaries. Remaining
// in 0x20: the original's chain of copies (move a3,a0 etc.) — looks like inline helpers for the ±0x20000 clamp.
// Racer_StartFallAngles (ovl_g, скидання стану гонщика за прапорцями 0x238: 0x40 — кут 0x290/0x294 і швидкості через Fix_Mul64,
// 0x20 — кут 0x2B0 і поворот 0x2A8/0x27C, 0x80 — копія напряму в мотоцикл, 0x100 — розворот за Vec3_DotS): 43
// структурні (2026-10-29; було 60). Гілка 0x40 збігається (обмеження 0x290 — inline Max_S32, біт 15 — бітове поле);
// гілки 0x20, 0x80, 0x100 — за Ghidra: if з окремими змінними замість тернарних. Лишилося в 0x20: ланцюг копій
// оригіналу (move a3,a0 тощо) — схоже на inline-помічники обмеження ±0x20000.
extern u8 gFallLean;

#define I32(o) (*(s32*)(r + (o)))
#define HALF_PI 0x1921F
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a))))

static inline s32 Max_S32(s32 a, s32 b) {
    if (a < b) {
        a = b;
    }
    return a;
}

typedef struct {
    u32 pad0 : 15;
    u32 b15 : 1;
} Bits238b;

void Racer_StartFallAngles(u8* r) {
    u8* m;
    u32 f;
    s32 k;
    s32 v;
    s32 t;
    s32 z;
    s32 x;
    s32 n;
    s32 a;
    s32 b;
    s32 e;
    s32 pos;
    s32 flag;
    s32 c;

    m = *(u8**)(r + 0x354);
    I32(0x3A4) = 0;
    I32(0x2E8) = 0;
    *(u32*)(r + 0x234) &= 0xC0018200;
    f = *(u32*)(r + 0x238);
    if (f & 0x40) {
        I32(0x298) = I32(0x28C);
        I32(0x2D4) = 0;
        I32(0x2AC) = 0;
        if (*(u32*)(r + 0x238) & 0x18000) {
            k = 0x1AAAA;
            I32(0x248) = 0;
            I32(0x290) = gFallLean << 10;
            I32(0x290) = Max_S32(I32(0x290), 0x3333);
            flag = ((Bits238b*)(r + 0x238))->b15;
            if (flag ? I32(0x28C) > 0 : I32(0x28C) < 0) {
                I32(0x290) = I32(0x28C) < 0 ? -I32(0x290) : I32(0x290);
            } else {
                I32(0x290) = (I32(0x28C) > 0 ? -I32(0x290) : 0) + (I32(0x28C) < 0 ? I32(0x290) : 0)
                             + (I32(0x28C) == 0 ? SEL01(flag, -I32(0x290), I32(0x290)) : 0);
            }
            I32(0x294) = I32(0x290) < 0 ? -0x10000 : 0x10000;
            I32(0x2A8) = 0;
            I32(0x2B0) = I32(0x28C) > 0 ? HALF_PI : -HALF_PI;
        } else {
            k = 0x35555;
            I32(0x294) = I32(0x28C) > 0 ? HALF_PI : -HALF_PI;
            I32(0x294) = Fix_Mul64((I32(0x294) - I32(0x28C)) * 2, 0xB1C71);
            I32(0x290) = 0;
            if (*(u32*)(r + 0x238) & 0x20000) {
                I32(0x2B0) = I32(0x28C) > 0 ? HALF_PI : -HALF_PI;
                I32(0x2A8) = Fix_Mul64(I32(0x2B0) - I32(0x2A4), 0x35555);
            }
        }
        I32(0x248) = -Fix_Mul64(I32(0x1E8), k);
        I32(0x26C) = -Fix_Mul64(I32(0x268), k);
    } else if (f & 0x20) {
        c = 0;
        if (*(u8**)(r + 0x358) != NULL) {
            c = 0 < I32(0x2A4);
        }
        t = (-c & (I32(0x2A4) - 0x138C3)) + HALF_PI;
        I32(0x2B0) = t;
        z = -t;
        if (I32(0x28C) > 0) {
            z = t;
        }
        x = z;
        if (I32(0x2A4) > 0) {
            x = t;
        }
        if (I32(0x2A4) < 0) {
            x += -t - z;
        }
        v = I32(0x2A8);
        I32(0x2B0) = x;
        n = -v;
        if ((v ^ x) >= 0) {
            n = v;
        }
        I32(0x2A8) = n;
        pos = 0 < I32(0x2B0);
        if (n == 0) {
            n = (pos * 0x40000 - 0x20000) * 4;
        } else {
            n <<= 2;
        }
        I32(0x2A8) = n;
        a = n;
        if (n < 0x20000) {
            a = 0x20000;
        }
        if (n < 0) {
            b = n;
            if (n > -0x20000) {
                b = -0x20000;
            }
            if (n < 0x20000) {
                n = 0x20000;
            }
            a += b - n;
        }
        v = I32(0x2A4);
        I32(0x2A8) = a;
        v = v + (((v + HALF_PI) >> 31) & (-v - HALF_PI)) + (((HALF_PI - v) >> 31) & (HALF_PI - v));
        I32(0x2A4) = v;
        e = 0;
        if (ABS(v) < HALF_PI) {
            e = a;
        }
        c = 0;
        I32(0x2A8) = e;
        I32(0x2AC) = 0;
        if (I32(0x27C) == 0 || (*(u8**)(r + 0x358) != NULL && I32(0x27C) > 0)) {
            c = 1;
        }
        I32(0x27C) += -c & ((-pos & 0x82) - (I32(0x27C) + 0x41));
        *(u32*)(r + 0x238) &= ~0x20000;
    } else if (f & 0x80) {
        k = 0;
        if (ABS(I32(0x27C)) > 0x8000) {
            k = 0xCCC;
        }
        I32(0x2D4) = k;
        I32(0x2AC) = 0;
        I32(0x2B0) = 0;
        I32(0x2A8) = -I32(0x2A4);
        if (*(u32*)(m + 0x25C) < 2) {
            *(s16*)(m + 0x1C8) = *(s16*)(r + 0x1C2);
            *(s16*)(m + 0x1CA) = *(s16*)(r + 0x1C4);
            *(u32*)(m + 0x228) |= 0x208000;
            *(s16*)(m + 0x1CC) = *(s16*)(r + 0x1C6);
        }
    } else if (f & 0x100) {
        I32(0x2AC) = 0;
        v = Vec3_DotS((s16*)(r + 0x210), (s16*)(*(u8**)(r + 0x154) + 2));
        if (*(u32*)(r + 0x238) & 0x400000) {
            k = 0x4000;
            if (-v > 0) {
                k = -0x4000;
            }
        } else {
            k = 0x4000;
            if (v > 0) {
                k = -0x4000;
            }
        }
        t = -HALF_PI;
        I32(0x2A8) = k;
        I32(0x268) = 0;
        I32(0x26C) = 0;
        I32(0x270) = 0;
        if (I32(0x28C) > 0) {
            t = HALF_PI;
        }
        I32(0x28C) = t;
        I32(0x290) = 0;
        I32(0x294) = 0;
        I32(0x280) = 0;
        I32(0x1E8) = 0;
        I32(0x248) = 0;
        if (*(u8**)(r + 0x358) != NULL) {
            *(s32*)(*(u8**)(r + 0x358) + 0x1E8) = 0;
        }
        I32(0x2C0) = 0;
        I32(0x25C) = 0;
        I32(0x2D4) = 0x30000;
        Vec3_ScaleS(I32(0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        *(u32*)(r + 0x238) &= ~0x10000000;
    }
    *(u32*)(r + 0x238) &= ~0x800;
}

#undef I32
#undef HALF_PI
#undef SEL01
