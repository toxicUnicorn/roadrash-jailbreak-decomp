// TexRects_Load (I): 243 instructions (the count matches) — register and spill allocation (the original keeps src,
// numPlayers, (n-1)*11, i*4, i*0x1C on the stack); permuter (900 s) — 8595 → 5645
// TexRects_Load (I): 243 інструкції (кількість збігається) — розподіл регістрів і спілів (оригінал тримає src,
// numPlayers, (n-1)*11, i*4, i*0x1C на стеку); permuter (900 с) — 8595 → 5645
// A rectangle in a texture page (0x1C bytes, like TexRect in trackobj.c)
// Прямокутник у текстурній сторінці (0x1C байт, як TexRect у trackobj.c)
typedef struct {
    /* 0x00 */ s32 u;
    /* 0x04 */ s32 v;
    /* 0x08 */ s32 w;
    /* 0x0C */ s32 h;
    /* 0x10 */ u16 tpage;
    /* 0x12 */ u16 nclut;
    /* 0x14 */ u16 clut[4];
} TexRect;
// Texture position in the page and number of palettes
// Розташування текстури в сторінці й кількість палітр
typedef struct {
    /* 0x0 */ u8 u;
    /* 0x1 */ u8 v;
    /* 0x2 */ u16 nclut;
} TexPos;
extern TexPos D_8006B4C0[];
extern Rect16 D_8005B398;
void TexRects_Load(u16* p, u8* src) {
    Rect16 r;
    TIM_IMAGE img;
    s32 buf[16];
    s32* w;
    u8* t;
    TexRect* e;
    s32 n;
    s32 i;
    s32 j;
    s32 k;

    k = 0;
    w = (s32*)src;
    n = gGameState->numPlayers;
    t = (u8*)&gVramLayout[n - 1];
    for (i = 0; i < 11; i++) {
        w[i] += (s32)src;
        e = &gTexRects[i];
        Tim_Load(&img, (u32*)w[i]);
        r.x = D_8006B4C0[i].u + ((t[0x36] & 0xF) << 6);
        r.y = D_8006B4C0[i].v + (t[0x35] + ((t[0x36] & 0x10) << 4));
        r.w = img.prect->w;
        r.h = img.prect->h;
        e->u = D_8006B4C0[i].u * 4;
        e->v = ((t[0x36] & 0x10) << 4) + t[0x35] + D_8006B4C0[i].v;
        e->w = r.w * 4;
        e->h = img.prect->h;
        LoadImage(&r, img.paddr);
        if (i == 0) {
            e->tpage = ((r.y & 0x100) >> 4) | ((r.x & 0x3FF) >> 6) | 0x40 | ((r.y & 0x200) << 2);
        } else {
            e->tpage = ((r.y & 0x100) >> 4) | ((r.x & 0x3FF) >> 6) | ((r.y & 0x200) << 2);
        }
        e->nclut = D_8006B4C0[i].nclut;
        for (j = 0; j < e->nclut; j++) {
            ((s32*)src)[k + 22] += (s32)src;
            r.x = ((t[0x36] & 0xF) << 6) + (*(u16*)&D_80053254[(n - 1) * 0xB0 + 0x68] +
                                             (k % D_80053254[(n - 1) * 0xB0 + 0x6C]) * D_80053254[(n - 1) * 0xB0 + 0x6E]);
            r.y = ((t[0x36] & 0x10) << 4) + (*(u16*)&D_80053254[(n - 1) * 0xB0 + 0x6A] + k / D_80053254[(n - 1) * 0xB0 + 0x6C]);
            r.w = 16;
            r.h = 1;
            LoadImage(&r, (u32*)((s32*)src)[k++ + 22]);
            e->clut[j] = (r.y << 6) | ((r.x >> 4) & 0x3F);
        }
    }
    t = (u8*)&gVramLayout[n - 1];
    D_8005B398.x = ((t[0x36] & 0xF) << 6) + 12;
    D_8005B398.w = 0x20;
    D_8005B398.h = 1;
    D_8005B398.y = t[0x35] + ((t[0x36] & 0x10) << 4) + 0x78;
    for (i = 15; i >= 0; i--) {
        buf[i] = 0;
    }
    LoadImage(&D_8005B398, (u32*)buf);
}
