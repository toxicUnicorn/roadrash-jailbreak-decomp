// CopTimer_Step (G, cop spawn for each player): 90 structural mismatches. Remaining: the original does not keep
// &gCopState in a register across calls (we get a spill and an 8-byte larger frame), last is on the stack in the
// original, near in s8.
// The double SegRef_Length call in the limit looks like CLAMP0(v, SegRef_Length(…)) (like ABS in Traffic_Spawn), but
// that form gives 93–107 structural (2026-10-30), so a/b are kept.
// CopTimer_Step (G, поява поліцейського для кожного гравця): 90 структурних розбіжностей. Лишилося: оригінал не тримає
// &gCopState у регістрі між викликами (у нас — спіл і кадр на 8 байтів більший), last в оригіналі на стеку, near у s8.
// Подвійний виклик SegRef_Length у межі — схоже на CLAMP0(v, SegRef_Length(…)) (як ABS у Traffic_Spawn), але ця форма
// дає 93–107 структурних (2026-10-30), тож лишено a/b.
extern s32 gCopsOn;
extern s32 gCopTimers[];
extern s32 gCopSpawnTimers[];
extern s32 gCopTimeLimits[];
extern u32 gCopJunctionChance[];
extern s32 gCopSpawnDists[];
extern s32 gCopSpeeds[];
extern s32 gCopState[];
void Cops_PickPlayers(s32* out);

// Cop racer timer for each player
// Таймер гонщика-поліцейського для кожного гравця
void CopTimer_Step(s32 dt) {
    s16 q[2];
    s32 act[2];
    s32 id;
    s32 force;
    s32 i;
    u8* r;
    u8* c;
    u8* t;
    s32 near;
    u32 st;
    s32 last;
    s32 fast;
    s32 lim;
    s32 d;
    s32 a;
    s32 b;
    u32 v;
    s32* tm;

    force = 0;
    if (gCopsOn == 0) {
        return;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        act[i] = 0;
        r = (u8*)gRacers[i];
        if (*(s32*)((u8*)((Racer*)r)->unk43C + 0x28) == 0 && !(gGameState->raceMode & 1) &&
            !(*(u8*)((Racer*)r)->unk43C & 0x40) &&
            (*(s16*)(r + 0x140) != 0 ||
             (*(u32*)(*(u8**)(r + 0x354) + 0x25C) > 2 && *(s16*)(*(u8**)(r + 0x354) + 0x140) != 0)) &&
            gCopState[1] > 0) {
            act[i] = 1;
        }
    }
    Cops_PickPlayers(act);
    tm = gCopTimers;
    for (i = 0; i < (s32)gGameState->numPlayers; i++, tm++) {
        if (act[i] == 0) {
            goto off;
        }
        r = (u8*)gRacers[i];
        fast = 0;
        near = Racer_IsOffRoute((Racer*)r);
        st = *(u8*)((Racer*)r)->unk43C >> 7;
        v = ((u8*)((Racer*)r)->unk43C)[0x27];
        last = v == 1;
        if ((s32)v >= gNumRacers - gCopState[1]) {
            fast = *(s32*)(r + 0x1E0) < 0x165A12;
        }
        if (gGameState->raceMode == 0x2C && gGameState->unk39 == 3) {
            force = 1;
        }
        gCopSpawnTimers[i] += dt;
        lim = gGameState->difficulty;
        if (gCopState[0] > 0) {
            lim += 3;
        }
        if (gCopSpawnTimers[i] >= gCopTimeLimits[lim]) {
            v = Rand_Next();
            lim = gGameState->difficulty;
            if (gCopState[0] > 0) {
                lim += 3;
            }
            if (v % 100 < gCopJunctionChance[lim] &&
                Route_NextJunction((RoutePos*)(r + 0x168), &id, 1) > gCopSpawnDists[gGameState->difficulty]) {
                force = 1;
            }
            gCopSpawnTimers[i] = 0;
        }
        if (*(s32*)(*(u8**)(r + 0x354) + 0x25C) == 1 && *(s32*)(r + 0x1E0) > gCopSpeeds[gGameState->difficulty] &&
            st == 0 && near == 0 && last == 0 && !fast && !force) {
            goto off;
        }
        if (*tm < 0) {
            *tm = 0;
        } else {
            *tm += dt;
        }
        if (!force) {
            lim = gGameState->difficulty;
            if (gCopState[0] > 0) {
                lim += 3;
            }
            if (*tm <= gCopTimeLimits[lim]) {
                if (st != 0) {
                    lim = gGameState->difficulty;
                    if (gCopState[0] > 0) {
                        lim += 3;
                    }
                    if (*tm > gCopTimeLimits[lim] >> 1) {
                        goto spawn;
                    }
                }
                if (near == 0) {
                    continue;
                }
                lim = gGameState->difficulty;
                if (gCopState[0] > 0) {
                    lim += 3;
                }
                if (*tm <= gCopTimeLimits[lim] >> 1) {
                    continue;
                }
            }
        }
    spawn:
        c = (u8*)Cop_FindFree();
        if (c != NULL) {
            t = *(u8**)(r + 0x354);
            d = -(gCopSpawnDists[gGameState->difficulty] >> 1);
            if (*(u32*)(t + 0x25C) < 3) {
                t = r;
                if (force) {
                    *(s32*)(c + 0x168) = *(s32*)(r + 0x168);
                    *(s32*)(c + 0x16C) = *(s32*)(r + 0x16C) > 0 ? 1 : -1;
                    if (*(s32*)(c + 0x16C) > 0) {
                        a = gCopSpawnDists[gGameState->difficulty];
                    } else {
                        a = -gCopSpawnDists[gGameState->difficulty];
                    }
                    *(s32*)(c + 0x170) = *(s32*)(r + 0x170) + a;
                    a = SegRef_Length((UnkC520*)(r + 0x148));
                    b = SegRef_Length((UnkC520*)(r + 0x148));
                    v = *(u32*)(c + 0x170);
                    *(u32*)(c + 0x170) = (~((s32)v >> 31) & v) + (((s32)(a - v) >> 31) & (b - v));
                    goto done;
                }
            } else if ((s32)(*(u32*)(r + 0x16C) ^ *(u32*)(t + 0x16C)) < 0) {
                d = gCopSpawnDists[gGameState->difficulty] >> 1;
            }
            RoutePos_Advance((RoutePos*)(t + 0x168), (RoutePos*)(c + 0x168), d);
        done:
            if (*(u16*)(c + 0x16A) == 0) {
                Racer_ResetPhysics(c);
                *(s32*)(c + 0x39C) = gCopSpeeds[gGameState->difficulty];
                *(s32*)(c + 0x1E0) = gCopSpeeds[gGameState->difficulty];
                Cop_LoadProfile(c);
                *(s16*)(c + 0x140) = 1;
                *(s32*)(*(u8**)(c + 0x354) + 0x25C) = 1;
                Racer_OnVisibleChange((Racer*)c, 0);
                HitHist_Clear(c);
                q[0] = 4;
                q[1] = 0xE0;
                HitHist_Push(q, 1, (Racer*)c);
                *(s16*)((u8*)((Racer*)c)->unk43C + 0x3E) = gGameState->frame >> 8;
            }
        }
    off:
        *tm = -0x10000;
    }
}
