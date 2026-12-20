// func_8009CFF4 (ovl_g, spawning opponents near players: once per D_800D871C[i] frames (accumulates dt in gRivalSpawnTimer)
// and after the time threshold gRivalStartFrames looks for a route point at ±gRivalSpawnDist from the player (RoutePos_Advance),
// picks a direction and creates a racer Traffic_Spawn): draft, 19 difference blocks of 412 instructions. Needs
// SpawnDesc.id as u16 (already so in ovl_g.c). Remaining: in the second loop the original keeps i*4 in a separate
// register (s2, shared for want, gRacers and gSpawnLimits[i + 3]) and re-reads want[i]; ours computes i*4 every time, the
// register pressure is lower, so spawned is not spilled to the stack (in the original it is at 0x70(sp)).
// func_8009CFF4 (ovl_g, поява суперників біля гравців: раз на D_800D871C[i] кадрів (накопичує dt у gRivalSpawnTimer) і після
// порогу часу gRivalStartFrames шукає точку на маршруті за ±gRivalSpawnDist від гравця (RoutePos_Advance), обирає напрям і створює
// гонщика Traffic_Spawn): чернетка, 19 блоків розбіжностей із 412 інструкцій. Потребує SpawnDesc.id як u16 (у ovl_g.c
// уже так). Лишилось: у другому циклі оригінал тримає i*4 окремим регістром (s2, спільний для want, gRacers і
// gSpawnLimits[i + 3]) і перечитує want[i]; у нас i*4 рахується щоразу, тиск на регістри менший, тож spawned не
// витісняється в стек (в оригіналі він за 0x70(sp)).
extern s32 gTrafficOn;
extern s32 gRivalSpawnTimer;
extern s32 gRivalSpawnDist;
#define SPAWN16(o) (*(s16*)((u8*)gSpawnLimits + (o))) // spawn chances and distances (s16) in block gSpawnLimits / шанси й відстані появи (s16) у блоці gSpawnLimits
void Racer_RouteBounds(s32 i);

void Rivals_PickPlayers(s32* out);
void func_8009CFF4(s32 dt) {
    SpawnDesc d;
    RoutePos at;
    s32 want[2];
    s32 spawned = 0;
    s32 dist = gRivalSpawnDist << 16;
    s32 i;
    s32 late = 0;
    s32 ch;
    s32 p;
    Racer* r;
    TrackDirEnt* e;
    RoutePos* rt;
    s32 x;
    s32 k;

    if (gTrafficOn == 0) {
        return;
    }
    for (i = 0; i < gGameState->numPlayers; i++) {
        r = gRacers[i];
        want[i] = 1;
        Racer_RouteBounds(i);
        if (!Obj_CanSpawn(3) || !Rivals_HasRoom(i) || r->unk43C->unk28 != 0) {
            want[i] = 0;
        }
        if (*(u8*)r->unk43C & 0x40) {
            want[i] = 0;
        }
    }
    if (gGameState->numPlayers == 2 && want[0] == 0 && want[1] == 0) {
        return;
    }
    if (gGameState->numPlayers == 1 && want[0] == 0) {
        return;
    }
    gRivalSpawnTimer += dt;
    if (gGameState->frame <= gRivalStartFrames[gGameState->difficulty + ((gGameState->raceMode & 4) ? 6 : (-(gGameState->raceMode & 1) & 3))] * 300 >> 16) {
        return;
    }
    if (gGameState->frame <= gRivalStartFrames[gGameState->difficulty + ((gGameState->raceMode & 4) ? 6 : (-(gGameState->raceMode & 1) & 3))] * 600 >> 16) {
        late = 1;
    }
    Rivals_PickPlayers(want);
    for (i = 0; i < gGameState->numPlayers; i++) {
        if (want[i] == 0) {
            continue;
        }
        r = gRacers[i];
        if (gSpawnLimits[i + 3] << 16 >= gRivalSpawnTimer) {
            continue;
        }
        rt = &r->route;
        if (want[i] == 1) {
            x = Rand_Next() % 100;
            if (r->speed > 0x141DDD) {
                ch = SPAWN16(0x24);
            } else if (gGameState->raceMode == 0x2C) {
                ch = 0x5A;
            } else if (r->speed > 0x50000) {
                ch = SPAWN16(0x26);
            } else {
                ch = SPAWN16(0x28);
            }
            p = 100;
            if (ch < 101) {
                p = ch;
            }
            if (100 - p > 0 && x <= 100 - p) {
                dist = -dist;
            }
        } else if (want[i] == 3) {
            dist = -dist;
        }
        if (dist < 0) {
            dist = -(gSpawnLimits[8] << 16);
        }
        RoutePos_Advance(&r->route, &at, dist);
        if ((at.key >> 16) != 0) {
            continue;
        }
        if ((gGameState->raceMode & 0x10) && (at.key - 0xB < 2 || at.key == 0x14 || at.key == 0x1A)) {
            continue;
        }
        if ((r->route.key >> 16) == 0) {
            if (r->route.key == at.key) {
                at.dir = r->route.dir > 0 ? 1 : -1;
            } else {
                e = Route_FindDir(*(Ent120**)((u8*)r + 0x1AC), at.key & 0xFFFF);
                at.dir = e != NULL ? e->dir : 1;
            }
            if (dist > 0) {
                if (gGameState->raceMode == 0x2C) {
                    x = Rand_Next() % 100;
                    if (x < 0x4C) {
                        at.dir = -at.dir;
                    }
                } else if (late) {
                    at.dir = -at.dir;
                } else {
                    at.dir = Rival_PickDistance(at.dir, (Unk3A98C*)r);
                }
            }
        } else {
            if (late) {
                continue;
            }
            e = Route_FindDir(*(Ent120**)((u8*)r + 0x1AC), at.key & 0xFFFF);
            if (e != NULL) {
                if (Route_HasSeg(*(Ent120**)((u8*)r + 0x1AC), at.key & 0xFFFF)) {
                    at.dir = -e->dir;
                } else {
                    at.dir = e->dir;
                }
            } else {
                at.dir = rt->dir;
            }
        }
        d.id = 0xFFFF;
        d.kind = 4;
        d.seg = (s16)at.key;
        d.pos = at.pos;
        d.dir = at.dir;
        k = Traffic_PickLane((u8*)&d);
        if ((d.seg != r->route.key || ABS(r->route.pos - d.pos) > 0x780000) && k != 1) {
            if (Traffic_IsOnTrack(Traffic_Spawn(&d, r))) {
                spawned = 1;
            }
        }
    }
    if (spawned) {
        gRivalSpawnTimer = 0;
    }
}
#undef SPAWN16
