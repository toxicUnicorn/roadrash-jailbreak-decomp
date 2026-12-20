// Hazard_SetupStarts (I): ~260 instructions — the structure matches, but the original keeps more values on the stack
// (frame 0x70 vs 0x68: n, &nvar[k], k*16, &ids, t1) and allocates s-registers differently; permuter (900 s) —
// 3320 → 1775
// Hazard_SetupStarts (I): ~260 інструкцій — структура збігається, але оригінал тримає на стеку більше значень (кадр
// 0x70 проти 0x68: n, &nvar[k], k*16, &ids, t1) і інакше розподіляє s-регістри; permuter (900 с) — 3320 → 1775
// Preset point gHazardPoints (0x10 bytes)
// Задана точка gHazardPoints (0x10 байтів)
typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ s32 lo;
    /* 0x8 */ s32 hi;
    /* 0xC */ s16 var;
    /* 0xE */ s16 rad; // start radius (< 0 — take pos) / радіус старту (< 0 — узяти pos)
} MapPoint;
extern s32 gNextHazardPath;
extern s32 gNumHazardStarts;
void Hazard_SetupStarts(void) {
    s32 ids[6];
    MapPick* e;
    MapStart* s;
    MapPoint* t;
    s32 i;
    s32 j;
    s32 k;
    s32 v;
    s32 n;
    s32 neg;
    s32 p;
    s32 m;
    s32 pos;

    for (i = 0; i < 2; i++) {
        if (gHazardPicks[i].kind < 0) {
            break;
        }
    }
    if (i < 2) {
        gHazardPicks[i].kind = 9;
        gHazardPicks[i].var = -100;
        gHazardPicks[i].pos = 0;
    }
    gNextHazardPath = 0;
    gHazardStarts = Mem_Alloc(0x30, 0);
    gNumHazardStarts = 0;
    for (p = 0; p < 2; p++) {
        k = gEnvFile.pair[gHazardPairIdx][p];
        if ((u32)k >= 6) {
            break;
        }
        neg = 0;
        pos = 0;
        v = -1;
        for (i = 0, e = gHazardPicks; i < 2; i++, e++) {
            if (e->kind < 0) {
                break;
            }
            if (e->kind == k) {
                neg = e->var < 0;
                v = ABS(e->var);
                pos = e->pos;
                break;
            }
        }
        if (neg) {
            if (v < 6) {
                ids[gNextHazardPath] = v;
                gHazardPicks[i].var = gNextHazardPath;
                gNextHazardPath++;
            }
            continue;
        }
        n = *(s32*)gHazardCount;
        for (m = 0; m < n; m++) {
            s = &gHazardStarts[gNumHazardStarts];
            if (*(s32*)gHazardCount != 0) {
                t = &((MapPoint*)gHazardPoints)[m];
            } else {
                t = NULL;
            }
            if (k == 0) {
                s->kind = 9;
            } else {
                s->kind = 0;
            }
            s->active = 1;
            s->rad = (t != NULL && t->rad >= 0) ? t->rad : pos;
            if (t != NULL) {
                s->key = t->key;
                s->pos = ((t->lo >> 16) + Rand_Next() % ((t->hi - t->lo) >> 16)) << 16;
            } else {
                s->key = gPlayer1Racer->route.key;
                s->pos = gPlayer1Racer->route.pos;
            }
            i = gEnvFile.nvar[k];
            if (t != NULL && t->var >= 0) {
                v = t->var;
            }
            if (v < 0 || v >= i) {
                v = Rand_Next() % i;
            }
            for (j = 0; j < 3; j++) {
                if (gEnvFile.var[k][v][j] < 0) {
                    s->slot[j] = -1;
                    break;
                }
                s->slot[j] = gNextHazardPath;
                ids[gNextHazardPath++] = gEnvFile.var[k][v][j];
            }
            gNumHazardStarts++;
        }
    }
    gHazardPathBuf = Mem_Alloc(0x750, 0);
    for (i = 0; i < gNextHazardPath; i++) {
        if (ids[i] < 40) {
            Mem_Copy32(&gHazardPathBuf[i], &gEnvFile.path[ids[i]], sizeof(Path138));
        } else {
            gHazardPathBuf[i].unk0 = -1;
        }
    }
    for (; i < 6; i++) {
        gHazardPathBuf[i].unk0 = 0;
    }
    gHazardsActive = 0;
    gHazardObjs = Mem_Alloc(0x348, 0);
    gHazardModels = Mem_Alloc(0x48, 0);
    for (i = 2; i >= 0; i--) {
        gHazardObjs[i].id = 0;
    }
}
