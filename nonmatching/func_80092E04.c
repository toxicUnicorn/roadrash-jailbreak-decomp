// Draft (solo, 2026-10-29): 33 structural of 887 (the first version per Ghidra — 78). Racer r mounting bike b = r+0x354
// (or a passenger via b+0x254): in mode unk39 == 2 — a delay in the hit history and proximity to gPlayer1Racer; then
// hit (mounts: copies the position, basis and route from b, sets the attached 0x358, for a player without
// 0x43C+0x25/0xE — b onto the section) or the escort Rider_WalkToBike / 80098F2C / 80099710 / 8009989C. Found: branches
// t <= 0, 0x258 <= 0 and 0x43C+0x27 < 0xF7 first; a separate wt for bit 0x100000; 0x238 |= !fl ? 0x900 : 0x100; 1B8
// before 1BA; s+0x144 at the start of the group.
// Remaining: in the "b onto the section" block the target re-reads memory after each store (looks like inline vector
// functions), the order of ABS in the proximity check and the tail stores.
// Чернетка (соло, 2026-10-29): 33 структурні з 887 (перша версія за Ghidra — 78). Посадка гонщика r на мотоцикл b =
// r+0x354 (або пасажира через b+0x254): у режимі unk39 == 2 — затримка в історії ударів і близькість до gPlayer1Racer;
// далі hit (сідає: копіює позицію, базис і маршрут з b, ставить прив'язаного 0x358, для гравця без 0x43C+0x25/0xE — b
// на ділянку) або супровід Rider_WalkToBike / 80098F2C / 80099710 / 8009989C. Знайдено: гілки t <= 0, 0x258 <= 0 і
// 0x43C+0x27 < 0xF7 перші; окремий wt для біта 0x100000; 0x238 |= !fl ? 0x900 : 0x100; 1B8 перед 1BA; s+0x144 на
// початку групи. Лишилося: у блоці «b на ділянку» ціль перечитує пам'ять після кожного запису (схоже на inline-функції
// векторів), порядок ABS у близькості та записи хвоста.
s32 Rider_WalkToBike(u8* r, u8* o, s16* n, s16* dir);
void Rider_StartWalk(u8* r, s16* n, s16* dir, s32 len, s32 flag);
void Rider_WalkAround(u8* r, s16* a, s16* b, s32 s);
void Rider_TurnToward(u8* r, u8* o, s32* v, s32 sq, s32 have, s32 k);
void Racer_PutOnBike(u8* r, s32 reset);
void Racer_MountBike(u8* r);
void Racer_Finish(u8* r, s32 k);
void Camera_ResetMotion(u8* p);
void Player_OnCrashEvent(s32 crash);
void Racer_RouteDir(u8* r);
extern s32 gDemoMode;
extern s32 gCrashEndDelay;

void func_80092E04(u8* r, s32 dt) {
    s16 nv[4];
    s16 dir[4];
    s32 d[3];
    u8* b;
    u8* o;
    u8* n;
    u8* s;
    Player* pl;
    s32 human;
    s32 ride;
    s32 hit;
    s32 far;
    s32 len;
    s32 lo;
    s32 hi;
    s32 t;
    s32 neg;
    s32 fl;
    s32 wt;
    s32 sq;
    s32 big;
    s32 side;
    u32 st;

    b = *(u8**)(r + 0x354);
    human = *(u16*)(r + 0xAC) < gGameState->numPlayers;
    ride = (b[0x23C] >> 5) & 1;
    if (ride) {
        r = *(u8**)(*(u8**)(b + 0x254) + 0x358);
    }
    if (gGameState->unk39 == 2) {
        if (human) {
            o = *(u8**)(r + 0x43C);
            if (*(s32*)(o + 0x28) == 0 && o[0x27] < 0xF8) {
                Player_OnCrashEvent(1);
            }
            return;
        }
        o = r + (s8)r[0x3B2] * 8 + 0x3B4;
        if (*(u16*)(o + 4) != 0) {
            t = *(u16*)(o + 4) - (dt * 300 >> 16);
            if (t <= 0) {
                *(u16*)(o + 4) = 0;
            } else {
                *(u16*)(o + 4) = t;
                return;
            }
        } else {
            o = *(u8**)((u8*)gPlayer1Racer + 0x43C);
            if (*(s32*)(o + 0x28) != 0 || o[0x27] >= 0xF8) {
                s = *(u8**)((u8*)gPlayer1Racer + 0x354);
                hi = ABS((*(s32*)(b + 0xB8) - *(s32*)(s + 0xB8)) >> 16);
                lo = ABS((*(s32*)(b + 0xC0) - *(s32*)(s + 0xC0)) >> 16);
                if (hi < lo) {
                    t = hi;
                    hi = lo;
                    lo = t;
                }
                lo += lo >> 1;
                len = hi - (hi >> 5) - (hi >> 7) + (lo >> 2) + (lo >> 6);
                if (len < 0x19) {
                    gCrashEndDelay = 0x20000;
                }
            }
        }
    }
    if (*(s16*)(b + 0x140) == 0) {
        return;
    }
    hit = 0;
    if ((*(u32*)(b + 0x228) & 0x1000) || (*(s32*)(r + 0x358) != 0 && *(s32*)(r + 0x440) != 0 && !ride)
        || (human && gDemoMode != 0)) {
        hit = 1;
    }
    far = 0;
    if (!hit && human && *(s16*)(r + 0x140) != 0 && (*(u32*)(r + 0x184) & 1) && (*(u32*)(r + 0x238) & 0x100)) {
        d[0] = *(s32*)(r + 0xB8) - *(s32*)(*(u8**)(r + 0x154) + 0x14);
        d[1] = *(s32*)(r + 0xBC) - *(s32*)(*(u8**)(r + 0x154) + 0x18);
        d[2] = *(s32*)(r + 0xC0) - *(s32*)(*(u8**)(r + 0x154) + 0x1C);
        n = *(u8**)(r + 0x154);
        t = Fix_MulInl(d[0], *(s16*)(n + 8) << 4) + Fix_MulInl(d[1], *(s16*)(n + 0xA) << 4)
            + Fix_MulInl(d[2], *(s16*)(n + 0xC) << 4);
        hit = ABS(t) > 0x10000;
    }
    len = Vec_ApproxLen((*(s32*)(b + 0xB8) - *(s32*)(r + 0xB8)) >> 16, (*(s32*)(b + 0xBC) - *(s32*)(r + 0xBC)) >> 16,
                        (*(s32*)(b + 0xC0) - *(s32*)(r + 0xC0)) >> 16);
    if (human) {
        far = len > 200;
    }
    hit = hit || (far && (*(u32*)(r + 0x230) & 0x8000000));
    st = *(u16*)(b + 0x220);
    if (gAnimDefs[st][1] != 8) {
        if (st - 0x45 >= 2) {
            return;
        }
        if (ModelEv_IsDone(*(u8**)(b + 0x21C)) == 0) {
            return;
        }
        if (!hit) {
            return;
        }
    }
    *(u32*)(b + 0x228) &= ~0x1000;
    if (hit) {
        *(s16*)(r + 0x140) = 1;
        *(s32*)(b + 0x15C) = 0;
        *(s32*)(b + 0x158) = 0;
        *(s32*)(r + 0x15C) = 0;
        *(s32*)(r + 0x158) = 0;
        *(s32*)(r + 0x1F8) = *(s32*)(*(u8**)(b + 0x154) + 0x14);
        *(s32*)(r + 0x1FC) = *(s32*)(*(u8**)(b + 0x154) + 0x18);
        *(s32*)(r + 0x200) = *(s32*)(*(u8**)(b + 0x154) + 0x1C);
        *(s32*)(r + 0xB8) = *(s32*)(r + 0x1F8);
        *(s32*)(r + 0xBC) = *(s32*)(r + 0x1FC);
        *(s32*)(r + 0xC0) = *(s32*)(r + 0x200);
        *(s16*)(r + 0x210) = *(s16*)(*(u8**)(b + 0x154) + 0xE);
        *(s16*)(r + 0x212) = *(s16*)(*(u8**)(b + 0x154) + 0x10);
        *(s16*)(r + 0x214) = *(s16*)(*(u8**)(b + 0x154) + 0x12);
        *(s16*)(r + 0x20A) = *(s16*)(*(u8**)(b + 0x154) + 8);
        *(s16*)(r + 0x20C) = *(s16*)(*(u8**)(b + 0x154) + 0xA);
        *(s16*)(r + 0x20E) = *(s16*)(*(u8**)(b + 0x154) + 0xC);
        *(s16*)(r + 0x20A) = -*(s16*)(r + 0x20A);
        *(s16*)(r + 0x20C) = -*(s16*)(r + 0x20C);
        *(s16*)(r + 0x20E) = -*(s16*)(r + 0x20E);
        *(s16*)(r + 0x204) = *(s16*)(*(u8**)(b + 0x154) + 2);
        *(s16*)(r + 0x206) = *(s16*)(*(u8**)(b + 0x154) + 4);
        *(s16*)(r + 0x208) = *(s16*)(*(u8**)(b + 0x154) + 6);
        Mem_Copy32(r + 0x148, b + 0x148, 0x20);
        *(s32*)(r + 0x1AC) = *(s32*)(b + 0x1AC);
        Obj_SetRouteEnt((Unk3AF9C*)(r + 0xAC), 1, 0);
        Racer_RouteDir(r);
        neg = *(s16*)(r + 0x1B2) < 0;
        *(s16*)(r + 0x1BC) = *(s16*)(r + 0x210);
        *(s16*)(r + 0x1BE) = *(s16*)(r + 0x212);
        *(s16*)(r + 0x1C0) = *(s16*)(r + 0x214);
        *(s16*)(r + 0x1B0) = *(s16*)(r + 0x20A);
        *(s16*)(r + 0x1B2) = *(s16*)(r + 0x20C);
        *(s16*)(r + 0x1B4) = *(s16*)(r + 0x20E);
        *(s16*)(r + 0x1B6) = *(s16*)(r + 0x204);
        *(s16*)(r + 0x1B8) = *(s16*)(r + 0x206);
        *(s16*)(r + 0x1BA) = *(s16*)(r + 0x208);
        if (neg) {
            *(s16*)(r + 0x1B0) = -*(s16*)(r + 0x1B0);
            *(s16*)(r + 0x1B2) = -*(s16*)(r + 0x1B2);
            *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1B4);
        } else {
            *(s16*)(r + 0x1B6) = -*(s16*)(r + 0x1B6);
            *(s16*)(r + 0x1B8) = -*(s16*)(r + 0x1B8);
            *(s16*)(r + 0x1BA) = -*(s16*)(r + 0x1BA);
        }
        *(s16*)(r + 0x1C2) = *(s16*)(r + 0x210);
        *(s16*)(r + 0x1C4) = *(s16*)(r + 0x212);
        *(s16*)(r + 0x1C6) = *(s16*)(r + 0x214);
        RoutePos_FromAt(r + 0x1C2, (RouteAt*)(r + 0x148), (RoutePos*)(r + 0x168));
        fl = (*(u32*)(r + 0x238) >> 8) & 1;
        *(s32*)(r + 0x1D0) = 0;
        *(s32*)(r + 0x1CC) = 0;
        *(s32*)(r + 0x1C8) = 0;
        *(s16*)(r + 0x32E) = *(s16*)(r + 0x204);
        *(s16*)(r + 0x330) = *(s16*)(r + 0x206);
        *(s16*)(r + 0x332) = *(s16*)(r + 0x208);
        Racer_ResetPhysics(r);
        *(u32*)(r + 0x238) |= !fl ? 0x900 : 0x100;
        *(s32*)(r + 0x28C) = (-neg & 0xFFFCDBC2) + 0x1921F;
        *(s32*)(r + 0x1EC) = *(s32*)(b + 0x1EC);
        *(s32*)(r + 0x1F0) = *(s32*)(b + 0x1F0);
        Mem_Copy32(r + 0x174, b + 0x174, 0x38);
        *(s32*)(r + 0x144) = *(s32*)(b + 0x144);
        *(s32*)(r + 0x158) = 0;
        *(s32*)(r + 0x15C) = 0;
        *(s16*)(r + 0x188) = 4;
        *(s16*)(r + 0x18A) = 1;
        *(u32*)(r + 0x184) &= ~1;
        Obj_UpdateShade(r);
        s = *(u8**)(r + 0x358);
        if (s != NULL && *(s32*)(r + 0x440) != 0) {
            Mem_Copy32(s + 0x148, r + 0x148, 0x20);
            *(s32*)(s + 0x1AC) = *(s32*)(r + 0x1AC);
            Obj_SetRouteEnt((Unk3AF9C*)(s + 0xAC), 1, 0);
            *(s32*)(s + 0x168) = *(s32*)(r + 0x168);
            *(s32*)(s + 0x170) = *(s32*)(r + 0x170);
            *(s32*)(s + 0x16C) = *(s32*)(r + 0x16C);
            *(s32*)(s + 0x1EC) = *(s32*)(r + 0x1EC);
            *(s32*)(s + 0x1F0) = *(s32*)(r + 0x1F0);
            Mem_Copy32(s + 0x174, r + 0x174, 0x38);
            *(s32*)(s + 0x144) = *(s32*)(b + 0x144);
            *(u32*)(s + 0x184) &= ~1;
            *(s32*)(s + 0x158) = 0;
            *(s32*)(s + 0x15C) = 0;
            *(s16*)(s + 0x188) = 4;
            *(s16*)(s + 0x18A) = 1;
            *(s16*)(s + 0x140) = 1;
            Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x1B0), *(s32*)(r + 0x130) + *(s32*)(s + 0x130), (s32*)(s + 0xB8));
        }
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
            o = *(u8**)(r + 0x43C);
            if (o[0x25] == 0 || o[0xE] == 0) {
                Racer_Finish(r, 8);
                *(s32*)(r + 0x1E0) = 0;
                *(s32*)(b + 0x1E0) = 0;
                *(s32*)(b + 0x1E8) = 0;
                *(s32*)(b + 0x15C) = 0;
                *(s32*)(b + 0x158) = *(s32*)(b + 0x130) + *(s32*)(r + 0x130) * 2;
                Vec3_AddScaledS((s32*)(*(u8**)(b + 0x154) + 0x14), (s16*)(*(u8**)(b + 0x154) + 2), *(s32*)(b + 0x158),
                                (s32*)(b + 0xB8));
                *(s32*)(b + 0x1FC) = 0;
                *(s16*)(b + 0x20A) = *(s16*)(*(u8**)(b + 0x154) + 8);
                *(s16*)(b + 0x20C) = *(s16*)(*(u8**)(b + 0x154) + 0xA);
                *(s16*)(b + 0x20E) = *(s16*)(*(u8**)(b + 0x154) + 0xC);
                *(s16*)(b + 0x20A) = -*(s16*)(b + 0x20A);
                *(s16*)(b + 0x20C) = -*(s16*)(b + 0x20C);
                *(s16*)(b + 0x20E) = -*(s16*)(b + 0x20E);
                *(s16*)(b + 0x204) = *(s16*)(*(u8**)(b + 0x154) + 0xE);
                *(s16*)(b + 0x206) = *(s16*)(*(u8**)(b + 0x154) + 0x10);
                *(s16*)(b + 0x208) = *(s16*)(*(u8**)(b + 0x154) + 0x12);
                *(s16*)(b + 0x210) = *(s16*)(*(u8**)(b + 0x154) + 2);
                *(s16*)(b + 0x212) = *(s16*)(*(u8**)(b + 0x154) + 4);
                *(s16*)(b + 0x214) = *(s16*)(*(u8**)(b + 0x154) + 6);
                *(s16*)(b + 0x214) = -*(s16*)(b + 0x214);
                *(s16*)(b + 0x210) = -*(s16*)(b + 0x210);
                *(s16*)(b + 0x212) = -*(s16*)(b + 0x212);
                *(s32*)(b + 0x1D0) = 0;
                *(s32*)(b + 0x1CC) = 0;
                *(s32*)(b + 0x1C8) = 0;
                *(s16*)(b + 0x1B0) = *(s16*)(b + 0x20A);
                *(s16*)(b + 0x1B2) = *(s16*)(b + 0x20C);
                *(s16*)(b + 0x1B4) = *(s16*)(b + 0x20E);
                *(s16*)(b + 0x1B6) = *(s16*)(b + 0x204);
                *(s16*)(b + 0x1B8) = *(s16*)(b + 0x206);
                *(s16*)(b + 0x1BA) = *(s16*)(b + 0x208);
                *(s16*)(b + 0x1BC) = *(s16*)(b + 0x210);
                *(s16*)(b + 0x1BE) = *(s16*)(b + 0x212);
                *(s16*)(b + 0x1C0) = *(s16*)(b + 0x214);
                *(s16*)(b + 0x1C2) = *(s16*)(b + 0x210);
                *(s16*)(b + 0x1C4) = *(s16*)(b + 0x212);
                *(s16*)(b + 0x1C6) = *(s16*)(b + 0x214);
                Obj_SetRouteEnt((Unk3AF9C*)(b + 0xAC), 1, 0);
                RoutePos_FromAt(b + 0x1C2, (RouteAt*)(b + 0x148), (RoutePos*)(b + 0x168));
                *(s16*)(b + 0x188) = 4;
                *(s16*)(b + 0x18A) = 1;
                *(u32*)(b + 0x184) &= ~1;
                Obj_UpdateShade(b);
                return;
            }
            pl = &gPlayers[*(u16*)(r + 0xAC)];
            pl->flags = (pl->flags | 6) & 0xFF807FFF;
            Camera_ResetMotion((u8*)pl);
        }
        Racer_MountBike(r);
        return;
    }
    if (((u8*)*(u8**)(r + 0x43C))[0x27] < 0xF7) {
        *(s32*)(b + 0x1E4) = 0x7FFF0000;
        if (far || ((*(u32*)(r + 0x230) & 0x2000000) && len < 3)) {
            *(u32*)(b + 0x228) |= 0x1000800;
        } else {
            wt = (*(u32*)(b + 0x228) >> 20) & 1;
            if (wt) {
                *(s32*)(b + 0x258) -= dt;
                if (*(s32*)(b + 0x258) <= 0) {
                    wt = 0;
                    *(u32*)(b + 0x228) &= ~0x100000;
                } else {
                    *(u32*)(b + 0x228) |= 0x100;
                }
                if (wt) {
                    goto end;
                }
            }
            if (Rider_WalkToBike(b, r, nv, dir) != 0) {
                d[0] = *(s32*)(b + 0x244) - *(s32*)(b + 0xB8);
                d[1] = *(s32*)(b + 0x248) - *(s32*)(b + 0xBC);
                d[2] = *(s32*)(b + 0x24C) - *(s32*)(b + 0xC0);
                if (ABS(d[0]) > 0x5A8000 || ABS(d[1]) > 0x5A8000 || ABS(d[2]) > 0x5A8000) {
                    big = 1;
                    sq = 0x7FFF0000;
                } else {
                    big = 0;
                    sq = Vec3_LenSq(d);
                }
                if (ride && sq < 0x40000) {
                    if (*(s32*)(r + 0x1E0) == 0) {
                        Racer_PutOnBike(r, 0);
                    }
                } else {
                    side = (*(u32*)(b + 0x228) & 0x18) != 0;
                    if (!(*(u32*)(b + 0x228) & 0x800) || side || sq < 0x40000) {
                        *(u32*)(b + 0x228) &= ~0xF80;
                        if (side) {
                            if (*(s32*)(r + 0x1E0) != 0 || *(s32*)(r + 0x1E8) != 0) {
                                *(u32*)(b + 0x228) &= ~0x18;
                                side = 0;
                            }
                        }
                        if (side) {
                            if (*(u32*)(b + 0x228) & 8) {
                                if (human) {
                                    o = *(u8**)(r + 0x43C);
                                    if (o[0x25] == 0 || o[0xE] == 0) {
                                        Racer_Finish(r, 8);
                                    }
                                }
                                Rider_StartWalk(b, nv, dir, sq, big);
                            }
                            if (*(u32*)(b + 0x228) & 0x10) {
                                Rider_WalkAround(b, nv, dir, dt);
                            }
                        } else {
                            Rider_TurnToward(b, r, d, sq, big, dt);
                        }
                    }
                }
            }
        }
end:
        if (*(u32*)(b + 0x228) & 0x800) {
            *(u32*)(b + 0x228) &= 0xFFEFFFE7;
            if ((*(u16*)(b + 0xAC) >> 5 == 1) & ((s32)(*(u16*)(b + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) {
                gPlayers[*(u16*)(*(u8**)(b + 0x254) + 0xAC)].flags &= ~0x80;
            }
        }
    } else {
        *(u32*)(b + 0x228) &= 0xFFEFFFE7;
    }
}
