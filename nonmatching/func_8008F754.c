
#define FMUL(x, y) ((s32)(((s64)(x) * (y)) >> 16))
static inline u32 func_8008F754_inv(s32 v) {
    return 0x80000000 / (u32)((v >> 1) + ((v - 2) >> 31));
}

void func_8008F754(u8* r, s32 dt, s32* tm) {
    s32 low = *(s16*)(r + 0x20C) < 0xDDB;
    u16 id = *(u16*)(r + 0x220);
    s32 fwd;
    s32 brk;
    s32 t;
    s32 m;
    s32 u;
    s32 k2;
    s32 c;
    s32 a;
    s32 v[3];
    s16 d[3];
    u16 x;
    s32 y;
    u16 z;

    if (id == 0x2D || id == 0x32 || id == 0x33) {
        x = *(u16*)(r + 0x1C2);
        z = *(u16*)(r + 0x1C6);
        if (ABS((s16)x) > ABS((s16)z)) {
            y = x ^ *(u16*)(r + 0x1BC);
        } else {
            y = z ^ *(u16*)(r + 0x1C0);
        }
        fwd = y & 0x8000;
        fwd = fwd == 0;
    } else {
        fwd = 1;
    }
    Vec3S_Combine(r + 0x1BC, r + 0x1B0, (u8*)v, Fix_Mul64(*(s16*)(r + 0x1BE) << 4, 0x9D087), Fix_Mul64(*(s16*)(r + 0x1B2) << 4, 0x9D087));
    if (*(s32*)(r + 0x1E0) == 0) {
        if (low && (*(u16*)(r + 0xAC) >> 5) == 1) {
            s32 px = FMUL(v[0], *(s16*)(r + 0x26E) << 4);
            s32 py = FMUL(v[1], *(s16*)(r + 0x270) << 4);
            s32 pz = FMUL(v[2], *(s16*)(r + 0x272) << 4);

            if (pz + (py + px) > 0) {
                *(s32*)(r + 0x1E0) = 0x10000;
            }
        }
        if (*(s32*)(r + 0x1E0) == 0) {
            return;
        }
    }
    id = *(u16*)(r + 0x220);
    brk = 0;
    if (id == 0x2D || id == 0x37 || id == 0x38 || id == 0x39 || id == 0x34 || id == 0x35 || id == 0x3A || id == 0x3B ||
        id == 0x36 || id == 0x31) {
        brk = 1;
    }
    *tm -= dt;
    u = *tm;
    if (u < 0) {
        u = 0;
    }
    *tm = u;
    u += -low & ((u < 0x10000 ? 0x10000 : u) - u);
    *tm = u;
    a = (u16)(*(u16*)(r + 0x220) - 0x32) < 2 ? -0x10000 : -0x8000;
    t = Fix_Mul64(u, dt);
    c = 0;
    if (!low) {
        c = !brk;
    }
    Vec3_Combine(v, (s32*)(r + 0x1C8), v, t, Fix_Mul64(-c & a, dt));
    *(s32*)(r + 0x1C8) += v[0];
    *(s32*)(r + 0x1CC) += v[1];
    *(s32*)(r + 0x1D0) += v[2];
    a = *(s32*)(r + 0x1E0);
    *(s32*)(r + 0x1E0) = Vec3_Len((s32*)(r + 0x1C8));
    *tm = *tm > 0 ? *tm - dt : 0;
    d[0] = *(s16*)(r + 0x1C2);
    d[1] = *(s16*)(r + 0x1C4);
    d[2] = *(s16*)(r + 0x1C6);
    if (*(s32*)(r + 0x1E0) != 0) {
        s32 k;

        if (*(s32*)(r + 0x1E0) < 0) {
            k = -func_8008F754_inv(-*(s32*)(r + 0x1E0));
        } else {
            k = func_8008F754_inv(*(s32*)(r + 0x1E0));
        }
        Vec3_ScaleToS(k, (s32*)(r + 0x1C8), (s16*)(r + 0x1C2));
    }
    if (Vec3_DotS((s16*)(r + 0x1C2), d) < 0) {
        u8* l = *(u8**)(r + 0x21C);
        AnimEv* e = &(*(AnimEv**)(l + 4))[*(s32*)(l + 0xC)];

        if (e->flags & 1) {
            e->flags &= ~1;
            *(u32*)(r + 0x228) &= ~0x8000000;
        } else {
            e->flags |= 1;
            *(u32*)(r + 0x228) |= 0x8000000;
        }
    }
    if (*(s32*)(r + 0x1E0) < a) {
        if (brk || (low && *(s32*)(r + 0x1E0) <= 0x15752)) {
            *(s32*)(r + 0x1E0) = a;
            Vec3_ScaleS(a, (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        }
    }
    *(s16*)(r + 0x1BC) = *(s16*)(r + 0x1C2);
    *(s16*)(r + 0x1BE) = *(s16*)(r + 0x1C4);
    *(s16*)(r + 0x1C0) = *(s16*)(r + 0x1C6);
    if (!fwd) {
        *(s16*)(r + 0x1BC) = -*(s16*)(r + 0x1BC);
        *(s16*)(r + 0x1BE) = -*(s16*)(r + 0x1BE);
        *(s16*)(r + 0x1C0) = -*(s16*)(r + 0x1C0);
    }
    x = *(u16*)(r + 0x20A);
    y = *(u16*)(r + 0x20C);
    z = *(u16*)(r + 0x20E);
    *(u16*)(r + 0x1B6) = x;
    *(u16*)(r + 0x1B8) = y;
    *(u16*)(r + 0x1BA) = z;
    gte_ldopv1SV(r + 0x1B6);
    gte_ldopv2SV(r + 0x1BC);
    gte_op12();
    gte_stsv(r + 0x1B0);
    if (Vec3S_Normalize((s16*)(r + 0x1B0)) == 0) {
        Racer_ResetBasis(r);
    }
    gte_ldopv1SV(r + 0x1B0);
    gte_ldopv2SV(r + 0x1B6);
    gte_op12();
    gte_stsv(r + 0x1BC);
    *(s16*)(r + 0x1C2) = *(s16*)(r + 0x1BC);
    *(s16*)(r + 0x1C4) = *(s16*)(r + 0x1BE);
    *(s16*)(r + 0x1C6) = *(s16*)(r + 0x1C0);
    if (!fwd) {
        *(s16*)(r + 0x1C2) = -*(s16*)(r + 0x1C2);
        *(s16*)(r + 0x1C4) = -*(s16*)(r + 0x1C4);
        *(s16*)(r + 0x1C6) = -*(s16*)(r + 0x1C6);
    }
}
#undef FMUL
