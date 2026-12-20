// func_8005DDB8 (I): the original reads gGameState->numPlayers after p[0xC] (our scheduler hoists it above the
// prologue); because of the shift the diff does not line up; the rest is not yet verified
// func_8005DDB8 (I): оригінал читає gGameState->numPlayers після p[0xC] (у нас планувальник піднімає його над
// прологом), через зсув diff не сходиться; решта ще не вивірена
extern s32 gMaxModelTex16[];
extern s32 gMaxModelTex256[];
void Tim_Load(TIM_IMAGE* img, u32* tim);
void DrawSync(s32 mode);
void func_8005DDB8(void* buf) {
    u8* p = buf;
    Rect16 r;
    ModelVarTbl* s;
    ModelVar* v;
    u8* e;
    u8* t;
    u32* tim;
    s32 np;
    s32 i;
    s32 k;
    s32 m;
    s32 n;
    s32 y;

    np = gGameState->numPlayers;
    tim = (u32*)(p + 0x18);
    switch (p[0xC]) {
    case 1:
    case 2:
    case 3: {
        TIM_IMAGE img;

        for (i = 0; i < gModelVarTbl.cnt[0]; i++) {
            if (gModelVarTbl.v[i].key == *(u16*)(p + 0x10)) {
                return;
            }
        }
        s = &gModelVarTbl;
        if (s->cnt[0] >= gMaxModelTex16[np - 1]) {
            return;
        }
        v = &s->v[s->cnt[0]];
        Tim_Load(&img, tim);
        e = (u8*)&gVramLayout[np - 1];
        k = s->cnt[0] & 3;
        r.x = ((e[0x3A] & 0xF) << 6) + ((s->cnt[0] << 4) & 0x3C0);
        r.w = 0x40;
        r.h = 0x3C;
        y = k * 60;
        r.y = e[0x39] + ((e[0x3A] & 0x10) << 4) + y;
        v->key = p[0x10];
        v->unk1 = k;
        v->unk2 = 0;
        v->unk3 = y;
        v->tpage = 0x80 | (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk6 = r.x;
        LoadImage(&r, img.paddr);
        s->cnt[0]++;
        if (v->key == 0x74) {
            n = 0x2F;
        } else if (v->key == 0x95) {
            n = 0x2E;
        } else if (v->key == 0x97) {
            n = 0x29;
        } else {
            n = s->cnt[4];
        }
        t = &gTexLayouts[(np - 1) * 0xB0];
        r.w = 0x80;
        r.h = 1;
        r.y = 0x1FF - n / 3;
        r.x = *(u16*)(t + 0x70) + (n % t[0x74]) * t[0x76] + 0x280;
        v->pal = (r.y << 6) | ((r.x >> 4) & 0x3F);
        if (n == 0x2E || n == 0x2F || n == 0x29) {
            LoadImage(&r, img.caddr);
        }
        break;
    }
    case 4: {
        TIM_IMAGE img;

        for (i = 0; i < gModelVarTbl.cnt[1]; i++) {
            if (gModelVarTbl.w[i].key == *(u16*)(p + 0x10)) {
                return;
            }
        }
        s = &gModelVarTbl;
        np--;
        if (s->cnt[1] >= gMaxModelTex256[np]) {
            return;
        }
        v = &s->w[s->cnt[1]];
        Tim_Load(&img, tim);
        e = (u8*)&gVramLayout[np];
        k = s->cnt[1] & 7;
        m = s->cnt[1] & 1;
        r.x = ((e[0x2E] & 0xF) << 6) + ((s->cnt[1] << 3) & 0x3C0) + (m << 5);
        r.w = 0x20;
        r.h = 0x40;
        y = (k >> 1) << 6;
        r.y = e[0x2D] + ((e[0x2E] & 0x10) << 4) + y;
        v->key = p[0x10];
        v->unk1 = k;
        v->unk2 = m << 6;
        v->unk3 = y;
        v->tpage = 0x80 | (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk6 = r.x;
        LoadImage(&r, img.paddr);
        s->cnt[1]++;
        t = &gTexLayouts[np * 0xB0];
        n = s->cnt[4];
        r.w = 0x80;
        r.h = 1;
        r.y = 0x1FF - n / 3;
        r.x = *(u16*)(t + 0x70) + (n % t[0x74]) * t[0x76] + 0x280;
        v->pal = (r.y << 6) | ((r.x >> 4) & 0x3F);
        LoadImage(&r, img.caddr);
        s->cnt[4]++;
        break;
    }
    case 5:
        e = (u8*)&gVramLayout[np - 1];
        r.x = (e[0x46] & 0xF) << 6;
        r.w = 0x40;
        r.h = 0x20;
        r.y = e[0x45] + ((e[0x46] & 0x10) << 4);
        v = &gModelVarTbl.fixed[0];
        v->key = p[0x10];
        v->tpage = (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk1 = 0;
        v->unk2 = e[0x44] << 2;
        v->unk6 = r.x;
        v->unk3 = e[0x45];
        v->unk4 = (v->unk4 & 0xE004) | (((v->unk3 + ((e[0x46] & 0x10) << 4) + 0x1F) & 0x1FF) << 4) | 0xE;
        LoadImage(&r, tim);
        gModelVarTbl.cnt[2] = 1;
        break;
    case 6:
        e = (u8*)&gVramLayout[np - 1];
        r.x = (e[0x12] & 0xF) << 6;
        r.w = 0x40;
        r.h = 0xC0;
        r.y = e[0x11] + ((e[0x12] & 0x10) << 4);
        v = &gModelVarTbl.fixed[1];
        v->key = p[0x10];
        v->tpage = (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk1 = 0;
        v->unk2 = e[0x10] << 2;
        v->unk6 = r.x;
        v->unk3 = e[0x11];
        v->unk4 = (v->unk4 & 0xE004) | (((v->unk3 + ((e[0x12] & 0x10) << 4) + 0xBF) & 0x1FF) << 4) | 0xE;
        LoadImage(&r, tim);
        gModelVarTbl.cnt[3] = 1;
        break;
    }
    DrawSync(0);
}
