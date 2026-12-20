// func_8005F1E4 (I): in the loops over gDashRects the original keeps one pointer (a0 → s0, +0xE0), ours has GCC make
// separate givs for &e[4], &e[6] and take an extra s-register; the rest is not verified
// func_8005F1E4 (I): у циклах по gDashRects оригінал тримає один покажчик (a0 → s0, +0xE0), у нас GCC робить окремі giv
// для &e[4], &e[6] і бере зайвий s-регістр; далі не вивірено
s32 func_8005F1E4(char* name) {
    u16 out[5];
    u8* buf;
    s32 size;
    u8* p;
    s32 n;
    s32 i;
    DashRect* e;
    Dash48* d;
    u8* t;
    HudSpr* s;
    HudSpr* h;

    size = 0;
    if (File_LoadAllocOnDevice(name, gFileDevice, (void**)&buf, &size, 0) == 0) {
        return 0;
    }
    if (buf == NULL) {
        return 0;
    }
    p = buf;
    p += Str_ParseCsvInts(p, (s16*)out);
    gDashTexX = out[0];
    gDashTexY = out[1];
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = gDashRects[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[0], 0, 0x20);
        e[0].x = out[0];
        e[0].y = out[1];
        e[0].w = out[2];
        e[0].h = out[3];
        Mem_Set32(&e[4], 0, 0x20);
        e[4].x = out[0];
        e[4].y = out[1];
        e[4].w = out[2];
        e[4].h = out[3];
        Mem_Set32(&e[6], 0, 0x20);
        e[6].x = out[0];
        e[6].y = out[1];
        e[6].w = out[2];
        e[6].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = gDashRects[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[1], 0, 0x20);
        e[1].x = out[0];
        e[1].y = out[1];
        e[1].w = out[2];
        e[1].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = gDashRects[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[2], 0, 0x20);
        e[2].x = out[0];
        e[2].y = out[1];
        e[2].w = out[2];
        e[2].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = gDashRects[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[5], 0, 0x20);
        e[5].x = out[0];
        e[5].y = out[1];
        e[5].w = out[2];
        e[5].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = gDashRects[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[3], 0, 0x20);
        e[3].x = out[0];
        e[3].y = out[1];
        e[3].w = out[2];
        e[3].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, d = gPlayerGauges; i < (s32)gGameState->numPlayers; i++, d++) {
        d->a[0] = out[0];
        d->a[1] = out[1];
        d->a[2] = out[2];
        d->a[3] = out[3];
        d->a[4] = out[4];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, d = gPlayerGauges; i < (s32)gGameState->numPlayers; i++, d++) {
        d->b[0] = out[0];
        d->b[1] = out[1];
        d->b[2] = out[2];
        d->b[3] = out[3];
        d->b[4] = out[4];
    }
    p += n;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        p += Str_ParseCsvInts(p, (s16*)out);
        gDashSpeedoPos[i].x = out[0];
        gDashSpeedoPos[i].y = out[1];
        p += Str_ParseCsvInts(p, (s16*)out);
        gDashTimerPos[i].x = out[0];
        gDashTimerPos[i].y = out[1];
        p += Str_ParseCsvInts(p, (s16*)out);
        gDashClockPos[i].x = out[0];
        gDashClockPos[i].y = out[1];
        p += Str_ParseCsvInts(p, (s16*)out);
        gDashPlacePos[i].x = out[0];
        gDashPlacePos[i].y = out[1];
    }
    p += Str_ParseCsvInts(p, (s16*)out);
    gNumDashRows = out[0];
    for (i = 0; i < gNumDashRows; i++) {
        p += Str_ParseCsvInts(p, (s16*)out);
        gHudTexRefs[i][4] = out[0];
        gHudTexRefs[i][5] = out[1];
        *(u16*)&gHudTexRefs[i][6] = out[2];
    }
    for (i = 0; i < 0x3E; i++) {
        p += Str_ParseCsvInts(p, (s16*)out);
        t = gHudImageUv[i];
        t[4] = out[0];
        t[5] = out[1];
        t[8] = out[0] + out[2] - 1;
        t[9] = out[1];
        t[0xC] = out[0];
        t[0xD] = out[1] + out[3] - 1;
        t[0xE] = out[0] + out[2] - 1;
        t[0xF] = out[1] + out[3] - 1;
        t[2] = out[2];
        t[3] = out[3];
        *(u16*)t = out[4];
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (HudSpr*)gPlayerStrips[i];
        for (s = h; s < h + 110; s++) {
            n = Str_ParseCsvInts(p, (s16*)out);
            s->x = out[0];
            s->img = -1;
            s->flip = 0;
            s->y = out[1];
            if (out[4] == 0) {
                s->img = out[2];
            }
            if (out[4] != 2) {
                s->flip = out[3] & 1;
            }
            s->kind = out[4];
            p += n;
        }
    }
    if (buf != NULL) {
        Mem_Free(buf);
    }
    return 1;
}
