// Draft (does not match): the logic and the order of computations match, register allocation remains
// (our `near` lands in a0, so zmin goes to a2 and n to s1). Needs gte_stflg and a prototype with u8* v
// Чернетка (не збігається): логіка й порядок обчислень збігаються, лишився розподіл регістрів
// (`near` у нас потрапляє в a0, через це zmin іде в a2, а n — у s1). Потрібні gte_stflg і прототип з u8* v

// Transforms n vertices of a part (indices data into the header vertex list v->off[5]) by matrix v+0xC into gVertCam
// (16 bytes each); in *zmin/*zmax — the smallest and largest depth, in *zsum — the average depth of the first four.
// Clip codes: bit 2 — nearer than the plane, bits 1/0 — outside in x (with a 21/16 margin and without it). 0 — all
// vertices off-frame, 2 — all in frame, 1 — partially
// Перетворює n вершин частини (індекси data у списку вершин заголовка v->off[5]) матрицею v+0xC і записує в gVertCam
// (по 16 байт); у *zmin/*zmax — найменша й найбільша глибина, у *zsum — середня глибина перших чотирьох.
// Коди відсікання: біт 2 — ближче за площину, біти 1/0 — за межами по осі x (з запасом 21/16 і без нього).
// 0 — усі вершини поза кадром, 2 — усі в кадрі, 1 — частково
s32 PtxPart_Transform(Unk36614* o, s16* data, s32 n, s32* zsum, s32* zmin, s32* zmax, s32 g) { // g is not read / g не читається
    u8* v = (u8*)o; // part header: 0 — vertices, 0xC — matrix / заголовок частини: 0 — вершини, 0xC — матриця
    s32 flag;
    s32 cand = 7;
    s32 cor = 0;
    s32 i;
    s32* buf = (s32*)gVertCam;

    gte_SetRotMatrix(v + 0xC);
    gte_SetTransMatrix(v + 0xC);
    *zmin = 0xFFFFFF;
    *zmax = -0x281;
    *zsum = 0;
    for (i = 0; i < n; i++, data++) {
        s32 z;
        s32 x;
        s32 near;
        s32 nz;
        s32 c;
        s32* out = buf + i * 4;

        gte_ldv0(*(u8**)(*(u8**)v + 0x34) + *data * 8 + 4);
        gte_rtv0tr();
        gte_stlvnl(out);
        gte_stflg(&flag);
        z = out[2];
        x = out[0];
        if (z < *zmin) {
            *zmin = z;
        }
        if (*zmax < z) {
            *zmax = z;
        }
        if (i < 4) {
            *zsum += z;
        }
        z <<= 4;
        x *= 21;
        near = (z < -0x280) << 2;
        z = ABS(z);
        c = near;
        if (z < x) {
            c = near | 2;
        }
        nz = -z;
        c |= x < nz;
        cand &= c;
        x = out[0] << 4;
        c = near;
        if (z < x) {
            c |= 2;
        }
        c |= x < nz;
        cor |= c;
    }
    *zsum >>= 2;
    if (cand != 0) {
        return 0;
    }
    if (cor == 0) {
        return 2;
    }
    return 1;
}
