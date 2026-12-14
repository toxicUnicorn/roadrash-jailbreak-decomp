// func_800A91AC (G): 107 instructions — s-register allocation (fl, b, d are s2/s0/s1 in the original), ABS and the
// 0x134 bound; permuter 735 → 440 only by reordering
// 2026-10-30: an early `if (!(fl & 0x200)) return fl;` per Ghidra — 107; `-(b130 / 8) - b130` — 104, but 9 blocks (the
// original computes `-b130 - b130 / 8`, as here).
// k is s32, as in the prototype for the call (matching code passes an int); the index byte is taken at the point of
// use (andi a0,0xFF).
// func_800A91AC (G): 107 інструкцій — розподіл s-регістрів (fl, b, d в оригіналі s2/s0/s1), ABS і межа 0x134; permuter
// 735 → 440 лише перестановками
// 2026-10-30: ранній `if (!(fl & 0x200)) return fl;` за Ghidra — 107; `-(b130 / 8) - b130` — 104, але 9 блоків
// (оригінал рахує `-b130 - b130 / 8`, як тут).
// k — s32, як у прототипі для виклику (код, що збігається, передає int); байт індексу беремо в місці використання
// (andi a0,0xFF).
// Object points: 8 vectors from 0xC4
// Точки об'єкта: 8 векторів від 0xC4
typedef struct {
    /* 0x00 */ u8 pad0[0xC4];
    /* 0xC4 */ Vec3i pts[8];
} PtsC4;

s32 func_800A91AC(s32 k, s32 fl, u8* r, u8* b, s32* d) {
    s32 v[3];
    s32 cr;
    s32 t;
    s32 w;
    s32 m;

    if (fl & 0x200) {
        if ((fl & 0xFF) != 3 && (fl & 0xFF) != 1) {
            return fl;
        }
        v[0] = d[0] + ((PtsC4*)r)->pts[k & 0xFF].unk0;
        v[1] = d[1] + ((PtsC4*)r)->pts[k & 0xFF].unk4;
        v[2] = d[2] + ((PtsC4*)r)->pts[k & 0xFF].unk8;
        cr = *(s16*)(r + 0x1C2) * *(s16*)(b + 0x1C0) - *(s16*)(r + 0x1C6) * *(s16*)(b + 0x1BC);
        t = Plane_SignedDist((u8*)v, b + 0x1B0, b + 0xB8);
        w = *(s32*)(b + 0x130) * 3 / 4;
        if (t > w && t < *(s32*)(b + 0x130) + *(s32*)(b + 0x130) / 8 && cr > 0) {
            Vec3_ScaleS(t - w, (s16*)(b + 0x1B0), v);
            fl = 0x202;
        } else if (t < -w && t > -*(s32*)(b + 0x130) - *(s32*)(b + 0x130) / 8 && cr < 0) {
            Vec3_ScaleS(t + w, (s16*)(b + 0x1B0), v);
            fl = 0x200;
        } else {
            return fl;
        }
        m = Plane_SignedDist(r + 0x1D4, b + 0x1BC, b + 0x1D4);
        if (ABS(m) < *(s32*)(b + 0x134) + *(s32*)(r + 0x134) - 0x1000) {
            d[0] = v[0];
            d[1] = v[1];
            d[2] = v[2];
        } else {
            d[0] += v[0];
            d[1] += v[1];
            d[2] += v[2];
        }
    }
    return fl;
}
