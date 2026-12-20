// Draft of func_800B74F0 (G): 8 differences — only registers: v[1] (lh v1 in the original, v0 here) and the order of
// reloading the spills 0x20C and r before the points loop. Needs ApplySign (from ovl_g.c) and the surrounding
// prototypes. Did not help (2026-10-30): -ApplySign(k, dir[i]) (25), ternaries instead of inline for all (189) or only
// v[1] (8, 4 → 8 structural)
// Чернетка func_800B74F0 (G): 8 розбіжностей — лише регістри: v[1] (lh v1 в оригіналі, тут v0) і порядок
// повторного завантаження 0x20C і r зі стека перед циклом точок. Потрібні ApplySign (з ovl_g.c) і прототипи навколо.
// Не допомогли (2026-10-30): -ApplySign(k, dir[i]) (25), тернарні замість inline для всіх (189) чи лише v[1] (8, 4 → 8
// структурних)

void Box_GetFace(s32 (*c)[3], s16 (*ax)[3], s32 face, s32 (*q)[3], s16 (*n)[3]);

s32 func_800B74F0(u8* r, s16* dir, s32 k, u8* a, u8* b, s32 mask, s32* face, s32* dist) {
    s32 idx = 0x606600;
    s32 resPt = 8;
    s32 resFace = 6;
    s32 resDist = 0;
    u32 pt = 8;
    s32 max = 0;
    s32 lim = 0x800;
    u32 j;
    s32 i;
    s32 d;
    u8* p;
    u8* q;
    s32 pts[6][4][3];
    s16 dirs[6][4][3];
    s16 v[4];
    s32 out[4];
    s16 n[4];

    v[0] = ApplySign(k, -dir[0]);
    v[1] = ApplySign(k, -dir[1]);
    v[2] = ApplySign(k, -dir[2]);
    k = ABS(k);
    for (j = 0; j < 6; j++) {
        if ((mask >> j) & 1) {
            continue;
        }
        Box_GetFace(a, b, j, pts[j][0], dirs[j][0]);
        Box_FaceNormal(a, b, j, n, NULL);
        i = 7;
        q = a + ((idx >> (j * 4)) & 0xF) * 12;
        n[0] = -n[0];
        n[1] = -n[1];
        n[2] = -n[2];
        for (p = r + 0x54; i >= 0; i--, p -= 12) {
            if (Plane_SignedDist(p, (u8*)n, q) < 0) {
                continue;
            }
            d = Ray_PlaneDist((s32*)p, v, n, (s32*)q);
            if (d < -lim || k + lim < d) {
                continue;
            }
            Vec3_AddScaledS((s32*)p, v, -d, out);
            if (!Planes_AllAbove((u8*)out, (u8*)pts[j], (u8*)dirs[j], 4, lim)) {
                continue;
            }
            d = lim < d ? d : lim;
            if (max < d) {
                max = d;
                pt = i;
            }
        }
        if (pt < 8) {
            if (Vec3_DotS(n, v) <= 0x1000) {
                *face = j;
                *dist = max;
                return pt;
            }
            resFace = j;
            resPt = pt;
            resDist = max;
        }
    }
    *face = resFace;
    *dist = resDist;
    return resPt;
}
