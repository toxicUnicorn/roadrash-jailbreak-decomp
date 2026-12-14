// func_80064144 (ovl_i): 10 differences — in the original the atoi result is copied to s0 (`move s0,v0` after the store
// to *out) and checked from there; ours uses v0 directly.
// 2026-12-13: tried (standalone cc1) if ((*out = atoi(s)) == 0 …), *out == 0, return (char*)v — v is still in v0: in
// the original v lives across the strchr call (s0), i.e. it is probably used later — 10
// func_80064144 (ovl_i): 10 розбіжностей — в оригіналі результат atoi копіюється в s0 (`move s0,v0` після запису *out)
// і перевіряється звідти; у нас — v0 одразу.
// 2026-12-13: спробувано (окремий cc1) if ((*out = atoi(s)) == 0 …), *out == 0, return (char*)v — v однаково у v0: в
// оригіналі v зберігається на час виклику strchr (s0), тобто, певно, використовується далі — 10
char* func_80064144(char* s, s32* out) {
    s32 v;
    char* p;

    v = atoi(s);
    *out = v;
    if (v == 0 && strchr(s, '0') == NULL) {
        return NULL;
    }
    p = s;
    while ((u8)(*p - '0') >= 10 && *p != '-') {
        p++;
    }
    p++;
    while ((u8)(*p - '0') < 10) {
        p++;
    }
    return p;
}
