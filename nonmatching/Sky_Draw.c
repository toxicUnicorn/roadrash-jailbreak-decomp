// Sky_Draw (ovl_g): 388/423 — branches and calls as in the original. The original keeps sc and mode on the stack (0x84,
// 0x88), ours in registers; the original re-reads D_800CCD68 after the store (volatile here only to show this); the
// horizon is s32 (long sxy from PsyQ).
// Sky_Draw (ovl_g): 388/423 — гілки й виклики як в оригіналі. Оригінал тримає sc і mode на стеку (0x84, 0x88), у нас —
// у регістрах; D_800CCD68 оригінал перечитує після запису (тут volatile, лише щоб це показати); горизонт — s32 (long
// sxy з PsyQ).
extern volatile s32 D_800CCD68;
extern s16 D_800523D0[8];
extern u8 D_800523F0[];
s32 Fix_Mul64(s32 a, s32 b);
extern s32 D_8005AD24;
void Prim_AddG4(PTag* ot, s16* v0, s16* v1, s16* v2, s16* v3, u8* c0, u8* c1, u8* c2, u8* c3);

// Sky of player i: strip D_800523D0 from the top of the screen to the horizon (y of the camera direction's projection).
// If the sun (azimuth gSceneLight.sunAzim, elevation gSceneLight.sunElev) or the point opposite to it is within ±0x1AA
// of the camera direction, the strip is split into 4 quads with a vertex at the sun's projection (colour mode 1 —
// D_800523F0, mode 2 — D_800523F4), otherwise into 2; the horizon colours are blended with D_800523F0/F4 by the angular
// distance of the sector edges
// Небо гравця i: смуга D_800523D0 від верху екрана до горизонту (y проєкції напрямку камери). Якщо сонце (азимут
// gSceneLight.sunAzim, висота gSceneLight.sunElev) або протилежна йому точка в секторі ±0x1AA від напрямку камери,
// смугу ділить на 4 чотирикутники з вершиною в проєкції сонця (колір mode 1 — D_800523F0, mode 2 — D_800523F4), інакше
// на 2; кольори горизонту змішано з D_800523F0/F4 за кутовою відстанню країв сектора
void Sky_Draw(s32 i) {
    s16 sv[4];
    s16 sxy[2];
    u8 ca[4];
    u8 cb[4];
    s16 q48[2];
    s16 q50[2];
    s16 q58[2];
    s16 q60[2];
    s16 q68[2];
    s16 q70[2];
    s32 hz;
    s32 p;
    s32 flag;
    u8* sc;
    s32 mode;
    s32 a;
    s32 d;
    s32 lo;
    s32 hi;
    s32 t;
    s16* g;

    g = D_800523D0;
    sc = NULL;
    mode = 0;
    a = *(s16*)((u8*)gCams[i] + 0x7C);
    D_800CCD68 = a;
    d = a - gSceneLight.sunAzim;
    sv[0] = ((s16*)gSinCosTbl)[(D_800CCD68 & 0xFFF) << 1];
    lo = d - 0x1AA;
    sv[2] = ((s16*)gSinCosTbl)[((D_800CCD68 & 0xFFF) << 1) | 1];
    hi = d + 0x1AA;
    sv[1] = 0;
    RotTransPers(sv, (s32*)&hz, &p, &flag);
    if (lo < 0) {
        lo = d + 0xE56;
    }
    if (hi < 0) {
        hi = d + 0x11AA;
    } else if (hi > 0x1000) {
        hi = d - 0xE56;
    }
    if (lo > 0xC00 && hi < 0x400) {
        mode = 1;
        sc = &D_800523F0[0];
        sv[0] = ((s16*)gSinCosTbl)[(gSceneLight.sunAzim & 0xFFF) << 1];
        sv[2] = ((s16*)gSinCosTbl)[((gSceneLight.sunAzim & 0xFFF) << 1) | 1];
    } else if (lo < 0x800 && hi > 0x800) {
        mode = 2;
        sc = &D_800523F0[4];
        sv[0] = ((s16*)gSinCosTbl)[((gSceneLight.sunAzim + 0x800) & 0xFFF) << 1];
        sv[2] = ((s16*)gSinCosTbl)[(((gSceneLight.sunAzim + 0x800) & 0xFFF) << 1) | 1];
    } else {
        sv[0] = ((s16*)gSinCosTbl)[((D_800CCD68 - 0x1AA) & 0xFFF) << 1];
        sv[2] = ((s16*)gSinCosTbl)[(((D_800CCD68 - 0x1AA) & 0xFFF) << 1) | 1];
    }
    sv[1] = -((s16*)gSinCosTbl)[(gSceneLight.sunElev & 0xFFF) << 1];
    RotTransPers(sv, (s32*)sxy, &p, &flag);
    if (lo > 0x800) {
        lo = 0x1000 - lo;
    }
    if (hi > 0x800) {
        hi = 0x1000 - hi;
    }
    t = (lo << 16) / 0x800;
    ca[0] = Fix_Mul64(t, D_800523F0[4]) + Fix_Mul64(0x10000 - t, D_800523F0[0]);
    ca[1] = Fix_Mul64(t, D_800523F0[5]) + Fix_Mul64(0x10000 - t, D_800523F0[1]);
    ca[2] = Fix_Mul64(t, D_800523F0[6]) + Fix_Mul64(0x10000 - t, D_800523F0[2]);
    t = (hi << 16) / 0x800;
    cb[0] = Fix_Mul64(t, D_800523F0[4]) + Fix_Mul64(0x10000 - t, D_800523F0[0]);
    cb[1] = Fix_Mul64(t, D_800523F0[5]) + Fix_Mul64(0x10000 - t, D_800523F0[1]);
    cb[2] = Fix_Mul64(t, D_800523F0[6]) + Fix_Mul64(0x10000 - t, D_800523F0[2]);
    if (gGameState->numPlayers >= 2) {
        Rect16* v = &gCurLayout->viewport[i];

        g[0] = v->x;
        g[1] = v->y;
        g[6] = g[0];
        g[2] = v->x + v->w;
        g[3] = g[1];
        if (D_8005AD24 != 0) {
            g[7] = ((s16*)&hz)[1] - gSkyGrid.y;
        } else {
            g[7] = ((s16*)&hz)[1];
        }
        g[4] = g[2];
        g[5] = g[7];
    } else if (D_8005AD24 != 0) {
        g[5] = g[7] = ((s16*)&hz)[1] - gSkyGrid.y + 10;
    } else {
        g[5] = g[7] = ((s16*)&hz)[1] + 10;
    }
    if (mode != 0) {
        q48[0] = sxy[0];
        q48[1] = g[1];
        q50[0] = g[2];
        q50[1] = sxy[1];
        q58[0] = sxy[0];
        q58[1] = g[7];
        q60[0] = g[0];
        q60[1] = sxy[1];
        Prim_AddG4((PTag*)(D_8005B59C + 3), q48, &g[0], sxy, q60, &D_800523F0[8], &D_800523F0[8], sc, ca);
        Prim_AddG4((PTag*)(D_8005B59C + 3), &g[2], q48, q50, sxy, &D_800523F0[8], &D_800523F0[8], cb, sc);
        Prim_AddG4((PTag*)(D_8005B59C + 3), q60, sxy, &g[6], q58, ca, sc, &D_800523F0[12],
                      &D_800523F0[12]);
        Prim_AddG4((PTag*)(D_8005B59C + 3), q50, sxy, &g[4], q58, cb, sc, &D_800523F0[12],
                      &D_800523F0[12]);
    } else {
        q68[0] = g[2];
        q68[1] = sxy[1];
        q70[0] = g[0];
        q70[1] = sxy[1];
        Prim_AddG4((PTag*)(D_8005B59C + 3), &g[2], &g[0], q68, q70, &D_800523F0[8], &D_800523F0[8],
                      cb, ca);
        Prim_AddG4((PTag*)(D_8005B59C + 3), q70, q68, &g[6], &g[4], ca, cb, &D_800523F0[12],
                      &D_800523F0[12]);
    }
}
