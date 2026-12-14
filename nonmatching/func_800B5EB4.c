// func_800B5EB4 (ovl_g): 429/438 — the branch structure and calls as in the original; the original keeps the
// differences c0 − a on the stack (frame 0x68 versus 0x60) and does all the 64-bit multiplications at once, and the >>
// 16 shifts and sums afterwards. Dir_DotDelta is not inlined here (call 0x800CBED8).
// func_800B5EB4 (ovl_g): 429/438 — структура гілок і виклики як в оригіналі; оригінал тримає різниці c0 − a на стеку
// (кадр 0x68 проти 0x60) і спершу виконує всі 64-бітні множення, а зсуви >> 16 й суми робить потім. Dir_DotDelta тут
// не вбудовується (виклик 0x800CBED8).
// Side code for coordinate x on segment [0, lim]: 0 — inside, 1 — less than 0, 2 — greater than lim
// Код сторони для координати x на відрізку [0, lim]: 0 — усередині, 1 — менше 0, 2 — більше lim
static inline s32 Rect_SideCode(s32 x, s32 lim) {
    s32 c = -(x >> 31);

    if (lim < x) {
        c += 2;
    }
    return c;
}

// Segment a..b against a rectangle with corner c0 and axes u, v (sizes w, h; other corners c1..c3) in plane pl. Rejects
// segments lying on one side of the rectangle or of the line (all corners on one side — Plane_SignedDist) and returns
// -1; otherwise 1, and in *out — base + the smaller of the entry/exit parameters along direction n, in *inside —
// whether the exit comes before the entry
// Відрізок a..b проти прямокутника з кутом c0 і осями u, v (розміри w, h; інші кути c1..c3) у площині pl. Відсікає
// відрізки, що лежать з одного боку від прямокутника або від прямої (усі кути з одного боку — Plane_SignedDist), і
// повертає -1; інакше 1, а в *out — base + менший із параметрів входу/виходу вздовж напрямку n, *inside — чи вихід
// раніше за вхід
s32 func_800B5EB4(s32* a, s32* b, s16* n, u8* pl, s32 base, s32* c0, u8* c1, u8* c2, u8* c3, s16* u, s16* v, s32 w,
                  s32 h, u32* inside, s32* out) {
    s32 dx;
    s32 dy;
    s32 dz;
    s32 ua;
    s32 va;
    s32 ub;
    s32 vb;
    s32 cau;
    s32 cav;
    s32 cbu;
    s32 cbv;
    s32 s;
    s32 ku;
    s32 kv;
    s32 ru;
    s32 rv;
    s32 e0u;
    s32 e1u;
    s32 e0v;
    s32 e1v;
    s32 lo;
    s32 hi;

    dx = c0[0] - a[0];
    dy = c0[1] - a[1];
    dz = c0[2] - a[2];
    ua = Fix_MulInl(dx, u[0] << 4) + Fix_MulInl(dy, u[1] << 4) + Fix_MulInl(dz, u[2] << 4);
    va = Fix_MulInl(dx, v[0] << 4) + Fix_MulInl(dy, v[1] << 4) + Fix_MulInl(dz, v[2] << 4);
    dx = c0[0] - b[0];
    dy = c0[1] - b[1];
    dz = c0[2] - b[2];
    ub = Fix_MulInl(dx, u[0] << 4) + Fix_MulInl(dy, u[1] << 4) + Fix_MulInl(dz, u[2] << 4);
    vb = Fix_MulInl(dx, v[0] << 4) + Fix_MulInl(dy, v[1] << 4) + Fix_MulInl(dz, v[2] << 4);
    cau = Rect_SideCode(ua, w);
    cav = Rect_SideCode(va, h);
    cbu = Rect_SideCode(ub, w);
    cbv = Rect_SideCode(vb, h);
    *inside = 0;
    *out = 0;
    if ((cau != 0 || cav != 0) && (cbu != 0 || cbv != 0)) {
        if (cau != 0 && cau == cbu) {
            return -1;
        }
        if (cav != 0 && cav == cbv) {
            return -1;
        }
        if ((cau != 0 || cbu != 0) && (cav != 0 || cbv != 0)) {
            s = Plane_SignedDist((u8*)c0, pl, (u8*)a);
            if ((s ^ Plane_SignedDist(c1, pl, (u8*)a)) >= 0 && (s ^ Plane_SignedDist(c2, pl, (u8*)a)) >= 0 &&
                (s ^ Plane_SignedDist(c3, pl, (u8*)a)) >= 0) {
                return -1;
            }
        }
    }
    ku = Vec3_DotS(n, u);
    kv = Vec3_DotS(n, v);
    if (ABS(ku) < 0x28F) {
        if (kv > 0) {
            lo = va;
            hi = h - vb;
        } else {
            lo = h - va;
            hi = vb;
        }
    } else if (ABS(kv) < 0x28F) {
        if (ku > 0) {
            lo = ua;
            hi = w - ub;
        } else {
            lo = w - ua;
            hi = ub;
        }
    } else {
        ru = RECIP_SIGNED(ku);
        rv = RECIP_SIGNED(kv);
        if (ru <= 0) {
            e0u = Fix_Mul64(ua - w, ru);
            e1u = -Fix_Mul64(ub, ru);
        } else {
            e0u = Fix_Mul64(ua, ru);
            e1u = Fix_Mul64(w - ub, ru);
        }
        if (rv <= 0) {
            e0v = Fix_Mul64(va - h, rv);
            e1v = -Fix_Mul64(vb, rv);
        } else {
            e0v = Fix_Mul64(va, rv);
            e1v = Fix_Mul64(h - vb, rv);
        }
        lo = e0v;
        if (e0u < lo) {
            lo = e0u;
        }
        hi = e1u;
        if (e1v <= hi) {
            hi = e1v;
        }
    }
    *inside = hi < lo;
    if (lo < hi) {
        hi = lo;
    }
    *out = base + hi;
    return 1;
}
