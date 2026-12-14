// register allocation: in the original x in t0, neg in t1, idx in v1, sh in a3, constant 1 in a0
// розподіл регістрів: в оригіналі x у t0, neg у t1, idx у v1, sh у a3, константа 1 у a0
s32 Fix_ArcSin(s32 x) {
    s32 neg = 0;
    s32 r;
    s32 base;
    s32 sh;
    s32 idx;
    s32 f;
    u16* p;

    if (x < 0) {
        neg = 1;
        x = -x;
    }
    if (x > 0xFFFF) {
        r = 0x400;
    } else {
        base = 0xFFF8;
        idx = 0;
        if (x < base) {
            base = 0x8000;
            sh = 15;
            while (x >= base) {
                sh--;
                base += 1 << sh;
                idx += 4;
            }
            base -= 1 << sh;
            sh -= 2;
        } else {
            idx = 0x34;
            sh = 0;
        }
        f = (x - base) >> sh;
        base += f << sh;
        idx += f;
        p = &D_800527E0[idx];
        r = ((((x - base) * (p[1] - p[0])) >> sh) + 8 + p[0]) >> 4;
    }
    if (neg) {
        r = -r;
    }
    return r;
}
