// func_800A7BF8 (G): a draft from Ghidra pseudocode, 262 structural differences (2026-10-28; 2026-10-29 — negation of n
// in order 0, 1, 2), the logic is not fully verified.
// The original has heavy register pressure: dist (sp+148), res (124), seg (128) on the stack; dist and cnt seem to be
// one variable.
// Contact point of r with the road: section and group from func_800A8498 (cache e), then iterating over the
// triangles/quads of the strips of the segment (table off[4] of the header): the point in v, the normal (−) in n, the
// material in 0x216; returns the new cache or -1
// func_800A7BF8 (G): чернетка з псевдокоду Ghidra, 262 структурні розбіжності (2026-10-28; 2026-10-29 — зміна знака n у
// порядку 0, 1, 2), логіку не звірено до кінця.
// В оригіналі гостро бракує регістрів: dist (sp+148), res (124), seg (128) на стеку; dist і cnt, схоже, одна змінна.
// Точка дотику r з дорогою: ділянка й група з func_800A8498 (кеш e), далі перебір трикутників/чотирикутників смуг
// сегмента (таблиця off[4] заголовка): точка в v, нормаль (−) у n, матеріал у 0x216; повертає новий кеш або -1
u32 func_800A8498(s32* pos, s16* dir, s32* out, u8** verts, s32* org, u32* cache);

void Poly_NewellNormal(s32 (*p)[3], s32 cnt, s16* out);
s32 func_800A7BF8(u8* r, s32 a, s32* v, s16* n, s32 e) {
    s32* pos = (s32*)a;
    s32 d[3];
    s32 org[3];
    s32 q[4][3];
    u8 sg[8];
    s32 base;
    u8* verts;
    u32 cache;
    u32 res;
    u32 c0;
    u32 same;
    u32 seg;
    u8* tbl;
    u32 fl;
    s32 dist;
    s32 i;
    s32 cnt;
    u8 b;
    u32 cur;
    u32 last;
    u32 lane;
    u32 lim;
    s32 step;
    s32 dl;
    s32 st;
    s32 tries;
    s32 nv;
    u32 ok;
    u16* ix;
    s32 minx;
    s32 maxx;
    s32 minz;
    s32 maxz;
    s32 z;
    s32 j;
    u32 sel;
    s32* p;

    if (pos == NULL) {
        pos = (s32*)(r + 0xB8);
    }
    base = 0;
    dist = *(s32*)(r + 0x2C);
    cache = e & 0x7FF;
    verts = NULL;
    if (gGameState->numPlayers > 1 && *(s32*)(r + 0x30) < dist) {
        cache |= 0x80000000;
        dist = *(s32*)(r + 0x30);
    }
    if (dist < 0x500) {
        cache |= 0x800;
    }
    res = func_800A8498(pos, (s16*)(r + 0x1C2), &base, &verts, org, &cache);
    c0 = cache;
    cache &= 0x7FFFFFFF;
    if (res == 0) {
        return -1;
    }
    d[0] = pos[0] - org[0];
    d[1] = pos[1] - org[1];
    same = ((c0 ^ e) & 0xFFF) == 0;
    d[2] = pos[2] - org[2];
    seg = (-same & (((e >> 14) & 0x3FF) + 1)) - 1;
    tbl = (u8*)gPtxSlots[c0 & 0x3F].unk4->off[4];
    fl = (s32)cache >> 11;
    if (seg >= 0x200) {
        cnt = tbl[fl & 1];
        i = 0;
        seg = 2;
        if (cnt == 0) {
            return -1;
        }
        do {
            b = tbl[seg];
            if ((fl & 1) == (b >> 7) && (((s32)cache >> 6) & 7) == ((b & 0x70) >> 4) &&
                (((s32)cache >> 9) & 3) == ((b & 0xC) >> 2)) {
                break;
            }
            i++;
            seg += 2 + tbl[seg + 1];
        } while (i < cnt);
        if (i >= cnt) {
            return -1;
        }
    }
    tbl += seg;
    if (tbl[1] == 0) {
        return (seg << 14) | (c0 & 0xFFF) | 0xFF000000;
    }
    ok = 0;
    cur = (e >> 24) & 0x7F;
    sg[0] = 2;
    lane = (e >> 12) & 3;
    sg[2] = tbl[1] + 4;
    sg[1] = tbl[1] + 1;
    j = sg[2] + tbl[sg[2] - 1];
    sg[3] = j - 1;
    c0 = j + 2;
    sg[4] = c0;
    sg[5] = (u8)c0 + (tbl[(c0 & 0xFF) - 1] & -((u8)fl & 1)) - 1;
    step = 1 - (fl & 2);
    dl = 1 - (((s32)cache >> 12) & 2);
    if (lane < 3) {
        ok = !(sg[lane * 2 + 1] < sg[lane * 2]);
    }
    lane &= -ok;
    if (!same || cur == 0x7F || cur < 2) {
        cur = sg[lane * 2 + (step < 0)];
    }
    last = sg[lane * 2 + (step < 0 ? 2 - (fl & 2) : step)];
    lim = 0;
    if (dl == 1) {
        lim = (fl & 1) + 1;
    }
    while (lim != 0 && sg[lim * 2] > sg[lim * 2 + 1]) {
        lim--;
    }
    tries = 0;
    cnt = sg[1] + sg[3] - sg[2] + (-(fl & 1) & (sg[5] - (c0 & 0xFF) + 1));
    do {
        minx = 0x3FFF0000;
        maxx = -0x3FFF0000;
        maxz = -0x3FFF0000;
        minz = 0x3FFF0000;
        sel = !(tbl[cur] < (res & 0xFFFF));
        j = tbl[cur] - (-sel & 0xFFFF & res);
        nv = sel + 3;
        ix = (u16*)(base + 0xE + (j + (-sel & ((res & 0xFFFF) - j))) * 0x14 + (-sel & (j * 0xC + 1)) * 2);
        p = q[0];
        for (i = 0; i < nv; i++) {
            p[0] = *(s16*)(verts + ix[i] * 8) << 10;
            p[1] = *(s16*)(verts + ix[i] * 8 + 2) << 10;
            z = *(s16*)(verts + ix[i] * 8 + 4) << 10;
            p[2] = z;
            minx = minx < p[0] ? minx : p[0];
            maxx = p[0] < maxx ? maxx : p[0];
            minz = minz < z ? minz : z;
            maxz = z < maxz ? maxz : z;
            p += 3;
        }
        if (minx <= d[0] && d[0] <= maxx && minz <= d[2] && d[2] <= maxz && func_800B6E08(d, q, nv, 1)) {
            if (nv == 4) {
                p = q[1];
                if (func_800B6E08(d, p, 3, 1) == 0) {
                    q[2][0] = q[3][0];
                    q[2][1] = q[3][1];
                    q[2][2] = q[3][2];
                    p = q[0];
                }
                Poly_NewellNormal((s32(*)[3])p, 3, n);
                n[0] = -n[0];
                n[1] = -n[1];
                n[2] = -n[2];
                v[0] = q[1][0] + org[0];
                v[1] = q[1][1] + org[1];
                v[2] = q[1][2] + org[2];
            } else {
                Poly_NewellNormal(q, 3, n);
                n[0] = -n[0];
                n[1] = -n[1];
                n[2] = -n[2];
                v[0] = q[0][0] + org[0];
                v[1] = q[0][1] + org[1];
                v[2] = q[0][2] + org[2];
            }
            if (nv < 4) {
                r[0x216] = ix[-6] >> 12;
            } else {
                r[0x216] = ix[-7] >> 12;
            }
            st = 2;
        } else {
            st = 0;
            if (cur == last) {
                if (lane == lim) {
                    st = 1;
                } else {
                    lane += dl;
                    j = lane * 2 - (step >> 31);
                    cur = sg[j];
                    last = sg[j + step];
                }
            } else {
                cur += step;
            }
        }
        tries++;
    } while (tries <= cnt && st == 0);
    if (st == 2) {
        return (cur << 24) | (seg << 14) | (lane << 12) | (cache & 0xFFF);
    }
    return (-st & ((seg << 14) | (cache & 0xFFF) | 0xFF000000) + 1) - 1;
}
