// func_8005E9A0 (I): registers — the original keeps k in s6, the outer loop counter in fp, the table entry in s7, the
// buffer in s5 and sets r.h = 8 via s2; the logic matches
// func_8005E9A0 (I): регістри — оригінал тримає k у s6, лічильник зовнішнього циклу в fp, запис таблиці в s7, буфер у
// s5 і ставить r.h = 8 через s2; логіка збігається
void func_8005E9A0(s32 n) {
    u32 buf[8];
    Rect16 r;
    s32 i;
    s32 j;
    s32 k;
    s32 m;
    s32 x;

    for (j = 7; j >= 0; j--) {
        buf[j] = 0;
    }
    r.h = 8;
    r.w = 2;
    k = n - 1;
    r.y = gVramLayout[k].slot[21].y + ((gVramLayout[k].slot[21].page & 0x10) << 4) + 2;
    for (m = 0; m < 4; m++) {
        for (j = 0, x = 8; j < 24; j++, x += 2) {
            r.x = ((gVramLayout[k].slot[21].page & 0xF) << 6) + x;
            for (i = 0; i < 4; i++) {
                buf[i] = (NoiseTex_RandomTexels() << 16) | 0x1111;
            }
            for (i = 4; i < 8; i++) {
                buf[i] = NoiseTex_RandomTexels() | 0x11110000;
            }
            LoadImage(&r, buf);
        }
        r.y += 8;
    }
    buf[0] = 0x10000;
    buf[1] = 0x6F7B739C;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 0;
    buf[5] = 0;
    buf[6] = 0;
    buf[7] = 0;
    r.x = ((gVramLayout[n - 1].slot[21].page & 0xF) << 6) + 16;
    r.w = 16;
    r.h = 1;
    r.y = gVramLayout[n - 1].slot[21].y + ((gVramLayout[n - 1].slot[21].page & 0x10) << 4);
    LoadImage(&r, buf);
}
