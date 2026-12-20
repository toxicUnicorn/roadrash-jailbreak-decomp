// func_8005F9EC (ovl_i): 14 differences — only register allocation in the second computation of x (k&3 and gDashTexX).
// Needs extern u16 gDashTexX, gDashTexY. The TexRef struct is needed so that the read of gDashTexX comes before the
// store to p->page.
// 2026-12-13: tried a separate variable x = gDashTexX + (k & 3) * 64 at the start (14), x = (k & 3) * 64 and x +=
// gDashTexX (14–17), a different order of the r.x/r.y/p->page stores (14–18) — 14
// func_8005F9EC (ovl_i): 14 розбіжностей — лише розподіл регістрів у другому обчисленні x (k&3 і gDashTexX). Потрібні
// extern u16 gDashTexX, gDashTexY. Структура TexRef потрібна, щоб читання gDashTexX йшло до запису p->page.
// 2026-12-13: спробувано окрему змінну x = gDashTexX + (k & 3) * 64 на початку (14), x = (k & 3) * 64 і x +=
// gDashTexX (14–17), інший порядок записів r.x/r.y/p->page (14–18) — 14
typedef struct {
    u16 page;
    u16 clut;
    u8 x;
    u8 y;
} TexRef;

void func_8005F9EC(u8* q, s32 k) {
    TexRef* p = (TexRef*)q; // gHudTexRefs entry (8 bytes) / запис gHudTexRefs (8 байтів)
    Point16 r;

    r.x = (p->x >> 2) + 0x3C0;
    r.y = p->y;
    p->page = (r.x & 0x3FF) >> 6;
    r.x = (gDashTexX + (k & 3) * 64) / 4 + 0x3C0;
    r.y = gDashTexY + (k >> 2);
    p->clut = GetClut(r.x, r.y);
}
