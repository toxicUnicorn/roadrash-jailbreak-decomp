// func_800716C0 (G): 6 difference blocks — m and q must be in s1/s4 (ours s0/s3), and the original shifts the
// SquareRoot12 result in place in v0, while GCC copies it to another register; the rest matches
// Quaternion q (x, y, z, w; 2.14) from rotation matrix m (s16[3][3], 4.12)
// func_800716C0 (G): 6 блоків розбіжностей — m і q мають бути в s1/s4 (у нас s0/s3), а результат SquareRoot12 оригінал
// зсуває на місці у v0, тоді як GCC копіює його в інший регістр; решта збігається
// Кватерніон q (x, y, z, w; 2.14) з матриці повороту m (s16[3][3], 4.12)
void func_800716C0(void* mp, void* qp) {
    s32 nxt[3] = { 1, 2, 0 };
    s16(*m)[3] = mp;
    s16* q = qp;
    s32 tr;
    s32 s;
    s32 i;
    s32 j;
    s32 l;

    tr = (m[0][0] + m[1][1] + m[2][2]) << 4;
    if (tr > 0) {
        s = SquareRoot12(tr + 0x10000);
        q[3] = (u32)s >> 1;
        s <<= 3;
        s = RECIP_SIGNED(s);
        q[0] = ((m[1][2] - m[2][1]) * s) >> 14;
        q[1] = ((m[2][0] - m[0][2]) * s) >> 14;
        q[2] = ((m[0][1] - m[1][0]) * s) >> 14;
    } else {
        i = m[0][0] < m[1][1];
        if (m[i][i] < m[2][2]) {
            i = 2;
        }
        j = nxt[i];
        l = nxt[j];
        s = SquareRoot12(((m[i][i] - (m[j][j] + m[l][l])) << 4) + 0x10000);
        q[i] = (u32)s >> 1;
        s <<= 3;
        s = RECIP_SIGNED(s);
        q[3] = ((m[j][l] - m[l][j]) * s) >> 14;
        q[j] = ((m[i][j] + m[j][i]) * s) >> 14;
        q[l] = ((m[i][l] + m[l][i]) * s) >> 14;
    }
}
