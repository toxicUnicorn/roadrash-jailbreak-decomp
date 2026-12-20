extern s32 gQuadGt4SubdivEdges[];

extern u32* D_1F800020;
extern u32* D_1F800028;
extern u32 D_1F800034;
extern u32 D_1F800038;

void func_80069784(s32 n, u32 ids, s32 depth) {
    u8 v[16];
    u32 t;
    u32 sub;
    s32 i;
    s32 z;
    s32 h;
    s32 dx;
    s32 dy;
    s32 sa;
    s32 sb;
    s32 ax;
    s32 ay;
    u32 sxy;
    s32 m;
    u8 f;
    u8 ia;
    u8 ib;
    u8 ic;
    u8 id;
    u8 all;
    SubVtx* a;
    SubVtx* b;
    SubVtx* c;
    SubVtx* d;
    SubVtx* mid;
    s32* q;
    u32* p;

    t = 0x2C04A4D8;
    *(u32*)v = ids;
    v[4] = n + 1;
    v[5] = n + 3;
    for (i = 4; i >= 0; i--) {
        a = &SUB_VTX[v[t & 7]];
        t >>= 3;
        b = &SUB_VTX[v[t & 7]];
        t >>= 3;
        mid = &SUB_VTX[n + i];
        mid->uv = (((a->uv & ~0x100) + (b->uv & ~0x100)) >> 1) + (a->uv & b->uv & 0x100);
        mid->shade = (a->shade + b->shade) >> 1;
        mid->c.rgb = (mid->c.rgb & 0xFF000000) | (gFadeTables[mid->shade & 0xFF] & 0xFFFFFF);
        mid->x = (a->x + b->x) >> 1;
        mid->y = (a->y + b->y) >> 1;
        z = (a->z + b->z) >> 1;
        mid->z = z;
        if (i != 0) {
            h = (z + 0x80) >> 8;
            sa = a->sxy;
            sb = b->sxy;
            dx = (s16)sa - (s16)sb;
            dy = (sa >> 16) - (sb >> 16);
            ax = ABS(dx);
            ay = ABS(dy);
            mid->y += (((h * 2) & (dx >> 31)) - h) & ((ay - ax * 2) >> 31);
            mid->x += (h + (-(h * 2) & (dy >> 31))) & ((ax - ay * 2) >> 31);
        }
        gte_ldtr(mid->x >> 5, mid->y >> 5, mid->z >> 5);
        gte_rtps_b();
        gte_stsxy(&mid->sxy);
        sxy = mid->sxy;
        z = mid->z;
        f = (sxy & 0x8000) >> 15;
        m = 1 << ((z < 0xC800) + (z < 0x19000 ? 6 : 5));
        if (z < 0x2800) {
            m |= 0x10;
        }
        m |= (s32)sxy >> 16 < 0 ? 8 : 0;
        if ((s32)sxy >> 16 > 0xF0) {
            m |= 4;
        }
        SUB_FLAGS(mid) = (sxy & 0xFFFF) > 0x180 ? m | (f + 1) : m | f;
    }
    v[4] = n;
    v[5] = n + 1;
    v[6] = n + 2;
    v[7] = n + 3;
    v[8] = n + 4;
    depth++;
    for (i = 0, q = gQuadGt4SubdivEdges; i < 4; q++, i++) {
        t = *q;
        ia = v[(s32)t >> 12];
        ib = v[((s32)t >> 8) & 0xF];
        a = &SUB_VTX[ia];
        b = &SUB_VTX[ib];
        sub = ia | (ib << 8);
        ic = v[((s32)t >> 4) & 0xF];
        sub |= ic << 16;
        c = &SUB_VTX[ic];
        id = v[t & 0xF];
        d = &SUB_VTX[id];
        if ((SUB_FLAGS(a) & SUB_FLAGS(b) & SUB_FLAGS(c) & SUB_FLAGS(d) & 0x1F) == 0) {
            all = SUB_FLAGS(a) | SUB_FLAGS(b) | SUB_FLAGS(c) | SUB_FLAGS(d);
            if ((all >> depth) != 0 || (n < 0x13 && (all & 0x10))) {
                func_80069784(n + 5, sub | (id << 24), depth);
            } else {
                if ((u32)*(u32**)0x1F800020 + 0x34 >= gPrimEnd) {
                    *(u32**)0x1F800020 = PrimBuf_Alloc(*(u32**)0x1F800020, 0x34);
                }
                *D_1F800020 = (u32)D_1F800028 | 0x0C000000;
                p = D_1F800020;
                p[1] = (a->c.rgb & 0xFFFFFF) | 0x3C000000;
                p[2] = a->sxy;
                p[3] = a->uv | D_1F800034;
                p[4] = b->c.rgb & 0xFFFFFF;
                p[5] = b->sxy;
                p[6] = b->uv | D_1F800038;
                p[7] = d->c.rgb & 0xFFFFFF;
                p[8] = d->sxy;
                p[9] = d->uv;
                p[10] = c->c.rgb & 0xFFFFFF;
                D_1F800028 = p;
                p[11] = c->sxy;
                D_1F800020 = p + 13;
                p[12] = c->uv;
            }
        }
    }
}
