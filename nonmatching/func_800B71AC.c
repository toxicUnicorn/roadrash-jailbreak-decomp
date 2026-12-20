// Draft of Box_FindEnteredPoint (G): control flow and calls match, but the frame is 0x80 versus 0x78: GCC keeps the address
// faces (from the Mem_Set32 call) and faces + i in registers through the inner loop, while the original computes `sp +
// i` at the store; because of this sgn goes to the stack instead of fp. Needs ApplySign (from ovl_g.c) and the
// surrounding prototypes.
//
// Like Coll_FindPointInside, but for all 8 points: collects into in[] the points inside the body of 6 faces (except
// those marked in mask); for each finds the face to which the ray in direction ∓v (sign sg) is closest (Ray_PlaneDist,
// distance not less than 0x800, then beyond -0x800); among the points picks the one whose smallest distance is the
// largest. Returns the point number (8 — none)
// Чернетка Box_FindEnteredPoint (G): потік керування й виклики збігаються, але кадр 0x80 проти 0x78: GCC тримає адресу faces
// (з виклику Mem_Set32) і faces + i у регістрах упродовж внутрішнього циклу, а оригінал рахує `sp + i` на місці
// запису; через це sgn іде на стек замість fp. Потрібні ApplySign (з ovl_g.c) і прототипи навколо.
//
// Як Coll_FindPointInside, але для всіх 8 точок: точки всередині тіла з 6 граней (крім позначених у mask) збирає в
// in[]; для кожної шукає грань, до якої промінь у напрямку ∓v (знак sg) найближчий (Ray_PlaneDist, відстань не менша за
// 0x800, далі за -0x800); з точок обирає ту, чия найменша відстань найбільша. Повертає номер точки (8 — жодної)

s32 Box_FindEnteredPoint(u8* pts, s16* v, s32 sg, u8* orgs, u8* dirs, s32 mask, s32* face, s32* dist) {
    s16 dir[3];
    s8 in[8];
    s32 best[8];
    s8 faces[8];
    s32 idx = 0x606600;
    u32 sgn = 0x2EDF31;
    s32 lim = 0x800;
    s32 cnt = 0;
    s32 i;
    u32 j;
    s32 s;
    s32 d;
    s32 n;
    s32 k;
    s32 b;

    for (i = 0; i < 8; i++) {
        for (j = 0; j < 6; j++) {
            if (!((mask >> j) & 1)) {
                s = (s32)(sgn << (28 - j * 4)) >> 28;
                n = ABS(s) - 1;
                k = (idx >> (j * 4)) & 0xF;
                d = Plane_SignedDist(pts + i * 12, dirs + n * 6, orgs + k * 12);
                d = ApplySign(s, d);
                if (d < 0) {
                    break;
                }
            }
        }
        if (j == 6) {
            in[cnt++] = i;
        }
    }
    if (cnt == 0) {
        return 8;
    }
    dir[0] = ApplySign(sg, -v[0]);
    dir[1] = ApplySign(sg, -v[1]);
    dir[2] = ApplySign(sg, -v[2]);
    Mem_Set32(faces, 6, 8);
    for (i = 0; i < cnt; i++) {
        best[i] = 0x100000;
        for (j = 0; j < 6; j++) {
            if (!((mask >> j) & 1)) {
                s = (s32)(sgn << (28 - j * 4)) >> 28;
                n = ABS(s) - 1;
                k = (idx >> (j * 4)) & 0xF;
                d = Ray_PlaneDist((s32*)(pts + in[i] * 12), dir, (s16*)(dirs + n * 6), (s32*)(orgs + k * 12));
                if (d > -lim) {
                    if (d <= lim) {
                        d = lim;
                    }
                    if (d < best[i]) {
                        best[i] = d;
                        faces[i] = j;
                    }
                }
            }
        }
    }
    b = 0;
    for (i = 1; i < cnt; i++) {
        b = best[b] < best[i] ? i : b;
    }
    *face = faces[b];
    *dist = best[b];
    return in[b];
}
