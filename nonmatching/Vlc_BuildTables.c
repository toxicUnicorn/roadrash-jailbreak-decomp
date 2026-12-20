// Vlc_BuildTables (vlc, restored 2026-10-29 from the old wip): 33 structural; with the C version the data shifts
// (gVlcDefaults 0x18 earlier), in the original frame -8 with s0 and separate givs for gVlcCodesA[i] (len and code)
// Builds direct decoding tables: a — by 13 bits (length + u16 value from a + 0x2000),
// b — by 9 bits (b + 0x200); vals — code values (NULL — defaults). -1 if there are no tables
// Vlc_BuildTables (vlc, відновлено 2026-10-29 зі старої wip): 33 структурні; з C-версією дані зсуваються (gVlcDefaults на
// 0x18 раніше), в оригіналі кадр -8 з s0 і окремі giv для gVlcCodesA[i] (len і code)
// Будує таблиці прямого декодування: a — за 13 бітами (довжина + значення u16 з a + 0x2000), b — за 9 бітами (b +
// 0x200); vals — значення кодів (NULL — типові). -1, якщо таблиць немає
s32 Vlc_BuildTables(u8* a, u8* b, u16* vals) {
    s32 r = -1;
    s32 i;
    s32 j;
    s32 n;
    u16 v;
    u32 base;
    u16* tv;

    gVlcOutA = a;
    gVlcOutB = b;
    if (a != NULL && b != NULL) {
        tv = (u16*)(a + 0x2000);
        if (vals == NULL) {
            vals = gVlcDefaults;
        }
        for (i = 0; i < 96; i++) {
            v = *vals++;
            n = 1 << (13 - gVlcCodesA[i].len);
            base = gVlcCodesA[i].code >> 3;
            for (j = 0; j < n; j++) {
                a[base | j] = gVlcCodesA[i].len;
                tv[base | j] = v;
            }
        }
        a = b;
        tv = (u16*)(a + 0x200);
        for (i = 0; i < 128; i++) {
            v = *vals++;
            n = 1 << (9 - gVlcCodesB[i].len);
            base = gVlcCodesB[i].code >> 7;
            for (j = 0; j < n; j++) {
                a[base | j] = gVlcCodesB[i].len;
                tv[base | j] = v;
            }
        }
        r = 0;
    }
    return r;
}
