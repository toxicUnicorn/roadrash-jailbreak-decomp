// func_800A8498 (G): a draft from Ghidra pseudocode, 65 structural differences (2026-10-28). Helped: type Vert8, z as a
// separate variable, g as one variable with a clamp, min/max as ternaries, parentheses (slot | g << 6). Remaining: in
// the original hi is in t9 (preserved around the call), k on the stack (0x78), the parameters in the home slots; ours
// has hi on the stack. The declaration order has no effect (24 permutations), separate mx/mz and cnt — worse; permuter
// (900 s): only registers, of which the natural ones are separate dot and mx (score 6885 → ~5855)
// Search for the section under point pos among the gPtxSlots entries (half by bit 31 of *cache; cache — slot, group
// 6..8, segment 9..10)
// func_800A8498 (G): чернетка з псевдокоду Ghidra, 65 структурних розбіжностей (2026-10-28). Допомогло: тип Vert8, z
// окремою змінною, g — одна змінна з обмеженням, min/max тернарними виразами, дужки (slot | g << 6). Лишилося: в
// оригіналі hi у t9 (зберігається навколо виклику), k — на стеку (0x78), параметри — в домашніх слотах; у нас на стеку
// hi. Порядок оголошень не впливає (24 перестановки), окремі mx/mz і cnt — гірше; permuter (900 с): лише регістри, з
// них природні — окремі dot і mx (score 6885 → ~5855)
// Пошук ділянки під точкою pos серед записів gPtxSlots (половина за бітом 31 *cache; кеш — слот, група 6..8, сегмент
// 9..10)
typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s16 pad;
} Vert8;

s32 func_800B6E08(s32* p, s32 (*v)[3], s32 n, s32 a);

u32 func_800A8498(s32* pos, s16* dir, s32* out, u8** verts, s32* org, u32* cache) {
    s32 v[6][3];
    s32 d[3];
    s32 lo;
    s32 hi;
    s32 k;
    s32 slot;
    s32 g;
    s32 j;
    s32 i;
    s32 n;
    s32 m;
    s32 o;
    s16* idx;
    s16* grp;
    PtxHdr** h;
    s32 minx;
    s32 maxx;
    s32 minz;
    s32 maxz;
    s32 best;
    s32 sel;
    s32 dx;
    s32 dz;
    s32 t;
    s32 dist;
    s32 a;
    s32 b;
    s32 x;
    s32 y;
    s32 z;
    s32 dot;
    s32 mx;
    u32 f;
    s32* e;

    lo = 0;
    hi = 12;
    if ((s32)*cache < 0) {
        lo = 12;
        hi = 24;
    }
    slot = *cache & 0x3F;
    for (k = lo; k < hi; k++) {
        slot = lo + (-(lo <= slot && slot < hi) & (slot - lo));
        if (gPtxSlots[slot].id != -1) {
            h = &gPtxSlots[slot].unk4;
            *verts = (u8*)(*h)->off[5] + 4;
            idx = (s16*)(*h)->off[3];
            org[0] = (*h)->pos[0] << 10;
            org[1] = (*h)->pos[1] << 10;
            org[2] = (*h)->pos[2] << 10;
            d[0] = pos[0] - org[0];
            d[1] = pos[1] - org[1];
            d[2] = pos[2] - org[2];
            g = ((s32)*cache >> 6) & 7;
            for (j = 0; j < (*h)->unk6; j++) {
                g = g < (*h)->unk6 ? g : 0;
                minz = 0x3FFF0000;
                minx = 0x3FFF0000;
                maxz = -0x3FFF0000;
                maxx = -0x3FFF0000;
                grp = &idx[g];
                n = grp[2] - grp[1];
                m = n;
                for (i = 0; i < n; i++) {
                    m--;
                    o = idx[grp[1] + i];
                    v[m][0] = ((Vert8*)*verts)[o].x << 10;
                    v[m][1] = ((Vert8*)*verts)[o].y << 10;
                    z = ((Vert8*)*verts)[o].z << 10;
                    v[m][2] = z;
                    minx = minx < v[m][0] ? minx : v[m][0];
                    maxx = v[m][0] < maxx ? maxx : v[m][0];
                    minz = minz < z ? minz : z;
                    maxz = z < maxz ? maxz : z;
                }
                if (minx <= d[0] && d[0] <= maxx && minz <= d[2] && d[2] <= maxz && func_800B6E08(d, v, n, 1)) {
                    best = 0x3FFF0000;
                    sel = 0;
                    *cache = (*cache & 0xFFFFF800) | (slot | (g << 6));
                    for (i = 0; i < n; i += 2) {
                        mx = (v[i][0] + v[i + 1][0]) / 2;
                        dx = d[0] - mx;
                        dz = d[2] - (v[i][2] + v[i + 1][2]) / 2;
                        dx = ABS(dx);
                        dz = ABS(dz);
                        if (dx < dz) {
                            t = dx;
                            dx = dz;
                            dz = t;
                        }
                        t = dz + (dz >> 1);
                        dist = dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6);
                        if (dist < best) {
                            sel = (n - i - 1) / 2;
                            best = dist;
                        }
                    }
                    n -= sel * 2;
                    a = n - 1;
                    b = n - 2;
                    *cache |= sel << 9;
                    d[0] = (v[b][0] - v[a][0]) / 4;
                    d[1] = (v[b][1] - v[a][1]) / 4;
                    d[2] = (v[b][2] - v[a][2]) / 4;
                    x = Fix_MulInl(d[0], dir[0] << 4);
                    y = Fix_MulInl(d[1], dir[1] << 4);
                    z = Fix_MulInl(d[2], dir[2] << 4);
                    f = *cache;
                    if (Fix_MulInl(d[2], dir[0] << 4) - Fix_MulInl(d[0], dir[2] << 4) < 0) {
                        f |= 0x2000;
                    }
                    dot = z + (y + x);
                    *cache = f | ((dot >> 31) & 0x1000);
                    if (((s32)*cache >> 11) & 1) {
                        if ((*h)->off[7] != 0) {
                            e = (s32*)((u8*)(*h)->off[2] + ((*h)->unk4 + (*h)->unk6 + g) * 12);
                            *out = (*h)->off[7] + e[0];
                            e = (s32*)((u8*)(*h)->off[2] + ((*h)->unk4 + (*h)->unk6 + g) * 12);
                            return e[1] | (e[2] << 16);
                        }
                    }
                    if ((*h)->off[6] != 0) {
                        *cache &= ~0x800;
                        e = (s32*)((u8*)(*h)->off[2] + ((*h)->unk4 + g) * 12);
                        *out = (*h)->off[6] + e[0];
                        e = (s32*)((u8*)(*h)->off[2] + ((*h)->unk4 + g) * 12);
                        return e[1] | (e[2] << 16);
                    }
                    goto fail;
                }
                g++;
            }
        }
        slot++;
    }
fail:
    *cache = 0;
    return 0;
}
