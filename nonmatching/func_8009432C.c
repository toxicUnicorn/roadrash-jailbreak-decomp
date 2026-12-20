// Draft (solo, 2026-10-29): 61 structural of 879 (the first version per Ghidra — 165; 63 → 61 — the 0x228 store per
// ordperm, 2026-10-31). Puts racer r on the route (start, restart, unk39 modes): kind mode, position 0x158/0x170, basis
// 0x1B0–0x1C0 from node 0x154, a copy to the bike 0x354, a tail for bots. Found: place == 0xFE unsigned; o — if/else;
// the failure branch is an else at the end (no goto); fw for unk39 >= 3 — `((AC >> 1) - 1) & 1`; branches mode & 2, rt
// != NULL, mode & 8, v > 0xA0000 and "bot on lap 2" first; the history index via pointer e, as in the twins.
// Чернетка (соло, 2026-10-29): 61 структурна з 879 (перша версія за Ghidra — 165; 63 → 61 — запис 0x228 за ordperm,
// 2026-10-31). Ставить гонщика r на маршрут (старт, рестарт, режими unk39): вид mode, позиція 0x158/0x170, базис
// 0x1B0–0x1C0 з вузла 0x154, копія на мотоцикл 0x354, хвіст для ботів. Знайдено: place == 0xFE беззнаково; o — if/else;
// гілка відмови — else наприкінці (без goto); fw для unk39 >= 3 — `((AC >> 1) - 1) & 1`; гілки mode & 2, rt != NULL,
// mode & 8, v > 0xA0000 і «бот на колі 2» перші; індекс історії через вказівник e, як у близнюках.
extern RaceMark* gFinishMark;
void Obj_UpdateZones(Obj1F0* o, s32 reset, s32 x);
void ModelInst_SetAnimSet(ModelInst* inst, s32 arg1);
void Cops_CountActive(s32 d);
void Obj_SetRouteEnt(Unk3AF9C* p, s32 flag, Racer* x);
void HitHist_Clear(u8* p);
s32 HitHist_Push(s16* q, s32 a, Racer* e);
void Obj_SetBasisFromSeg(u8* r);
void Obj_DetachPart(u8* r, u8* e, s32 c);

void func_8009432C(Racer* p) {
    u8* r = (u8*)p;
    u8* m;
    u8* n;
    u8* s;
    u8* o;
    TrackDirEnt* rt;
    s32 ok;
    s32 ang;
    s32 lat;
    s32 v;
    s32 i;
    s32 hi;
    s32 lo;
    s32 t;
    s32 fw;
    u32 mode;
    u32 pl;
    s8 g;
    HitHist h;
    u8* e;
    s16 mat[12];
    s32 dist[2];

    ok = 0;
    ang = Fix_Mul64(0x3C0000, 0xB);
    lat = 0;
    o = NULL;
    if (r == NULL) {
        return;
    }
    if (gGameState->raceMode == 0x2C && gGameState->unk39 == 0) {
        *(s16*)(r + 0x140) = 0;
    }
    if (*(s16*)(r + 0x140) == 0) {
        return;
    }
    if ((gGameState->raceMode & 1) && *(u16*)(r + 0xAC) >= gGameState->numPlayers
        && (*(ObjSlotInfo**)(r + 0x43C))->place == 0xFE) {
        mode = 0x3D;
        ang = Fix_Mul64(0xA0000, 0xB);
        *(u32*)(r + 0x230) |= 0x20000000;
    } else if (gGameState->unk39 == 1) {
        mode = 0x43;
        if (gPlayer1Racer->unk43C->unk28 == 0) {
            mode = 0x7B;
        }
        lat = *(s32*)(r + 0x158);
        ang = *(s32*)(r + 0x124);
        *(s32*)(r + 0x39C) = 0;
    } else {
        if (gGameState->unk39 > 2 && *(u16*)(r + 0xAC) >= gGameState->numPlayers) {
            s = *(u8**)(r + 0x43C);
            mode = 0x55;
            if ((s[1] & 0xF) == (gPlayer1Racer->unk43C->unk1 & 0xF)) {
                s[0] |= 0x10;
                ang = Fix_Mul64(0x9B0000, 0xB);
                goto found;
            }
        }
        mode = 1;
        if (*(u32*)(*(u8**)(r + 0x354) + 0x25C) > 2 && *(s16*)(*(u8**)(r + 0x354) + 0x140) != 0) {
            mode = 0xA1;
        }
        if (*(u16*)(r + 0xAC) >= gGameState->numPlayers) {
            if (gGameState->numPlayers == 2) {
                o = (u8*)gRacers[gRacers[1]->unk144 < gRacers[0]->unk144];
            } else {
                o = (u8*)gPlayer1Racer;
            }
            if ((*(ObjSlotInfo**)(o + 0x43C))->place <= gNumRacers
                && (*(ObjSlotInfo**)(r + 0x43C))->unk28 != 0) {
                if ((*(ObjSlotInfo**)(r + 0x43C))->place <= (8 >> (gGameState->numPlayers - 1))) {
                    v = gFinishMark->pos;
                    *(s32*)(r + 0x170) = v;
                    pl = (*(ObjSlotInfo**)(r + 0x43C))->place;
                    mode |= 0x3C;
                    *(u32*)(r + 0x230) |= 0x20000000;
                    *(s32*)(r + 0x170) = v + (pl >> 1) * (1 - (pl & 1) * 2) * 0x30000;
                } else {
                    mode = 0;
                }
            }
        }
    }
found:
    if (mode != 0) {
        ok = Route_AtFromPos(r + 0x168, r + 0x148);
    }
    if (ok != 0 && mode != 0) {
        rt = Route_FindDir(*(Ent120**)(r + 0x1AC), *(s32*)(*(u8**)(r + 0x14C) + 0xC));
        Route_UpdateMove(r, 1, 0, -1);
        if (mode & 4) {
            if (gGameState->unk39 >= 3) {
                fw = ((*(u16*)(r + 0xAC) >> 1) - 1) & 1;
                if (!fw) {
                    ang = -ang;
                }
            } else {
                fw = 0;
                if (gGameState->numPlayers == 2) {
                    fw = gFinishMark->id == 0x20;
                }
            }
            if (fw) {
                *(s32*)(r + 0x158) = *(s32*)(r + 0x19C) - *(s32*)(r + 0x134) * 2;
            } else {
                *(s32*)(r + 0x158) = *(s32*)(r + 0x190) + *(s32*)(r + 0x134) * 2;
            }
            *(s32*)(r + 0x39C) = 0;
        }
        e = r + ((s8)r[0x3B2] - 1) * 8;
        h.type = *(u16*)(e + 0x3BC);
        if (mode & 2) {
            *(s32*)(r + 0x158) = lat;
        } else {
            if (!(mode & 4)
                && (*(u16*)(r + 0xAC) < gGameState->numPlayers || ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) != 2)
                && h.type != 1) {
                *(s32*)(r + 0x158) = 0;
            } else if (*(u16*)(r + 0xAC) >= gGameState->numPlayers
                       && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2 && h.type == 1) {
                if (*(s32*)(r + 0x16C) > 0) {
                    *(s32*)(r + 0x158) = *(s32*)(r + 0x1A0);
                } else {
                    *(s32*)(r + 0x158) = *(s32*)(r + 0x194);
                }
            }
        }
        n = *(u8**)(r + 0x154);
        Vec3_AddScaledS((s32*)(n + 0x14), (s16*)(n + 0xE), *(s32*)(r + 0x15C), (s32*)(r + 0xB8));
        Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(n + 2), *(s32*)(r + 0x158), (s32*)(r + 0xB8));
        *(s32*)(r + 0x1F8) = *(s32*)(r + 0xB8);
        *(s32*)(r + 0x1FC) = *(s32*)(r + 0xBC);
        *(s32*)(r + 0x200) = *(s32*)(r + 0xC0);
        *(s32*)(r + 0x1D4) = *(s32*)(r + 0xB8);
        *(s32*)(r + 0x1D8) = *(s32*)(r + 0xBC);
        *(s32*)(r + 0x1DC) = *(s32*)(r + 0xC0);
        Obj_StepRoute((Unk36614*)r);
        Obj_UpdateZones((Obj1F0*)r, 1, -1);
        *(s16*)(r + 0x1B0) = *(s16*)(n + 2);
        *(s16*)(r + 0x1B2) = *(s16*)(n + 4);
        *(s16*)(r + 0x1B4) = *(s16*)(n + 6);
        *(s16*)(r + 0x1B6) = *(s16*)(n + 8);
        *(s16*)(r + 0x1B8) = *(s16*)(n + 0xA);
        *(s16*)(r + 0x1BA) = *(s16*)(n + 0xC);
        *(s16*)(r + 0x1B6) = -*(s16*)(r + 0x1B6);
        *(s16*)(r + 0x1B8) = -*(s16*)(r + 0x1B8);
        *(s16*)(r + 0x1BA) = -*(s16*)(r + 0x1BA);
        *(s16*)(r + 0x1BC) = *(s16*)(n + 0xE);
        *(s16*)(r + 0x1BE) = *(s16*)(n + 0x10);
        *(s16*)(r + 0x1C0) = *(s16*)(n + 0x12);
        if (rt != NULL) {
            *(s32*)(r + 0x16C) = rt->dir;
            if (rt->dir < 0) {
                *(s16*)(r + 0x1BC) = -*(s16*)(r + 0x1BC);
                *(s16*)(r + 0x1BE) = -*(s16*)(r + 0x1BE);
                *(s16*)(r + 0x1C0) = -*(s16*)(r + 0x1C0);
                *(s16*)(r + 0x1B0) = -*(s16*)(r + 0x1B0);
                *(s16*)(r + 0x1B2) = -*(s16*)(r + 0x1B2);
                *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1B4);
            }
        } else {
            *(s32*)(r + 0x16C) = 1;
        }
        if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2) {
            o = (u8*)gPlayer1Racer;
            if (gGameState->numPlayers == 2) {
                for (i = 0; i < (s32)gGameState->numPlayers; i++) {
                    hi = *(s16*)(r + 0xBA) - *(s16*)((u8*)gRacers[i] + 0xBA);
                    lo = *(s16*)(r + 0xC2) - *(s16*)((u8*)gRacers[i] + 0xC2);
                    hi = ABS(hi);
                    lo = ABS(lo);
                    if (hi < lo) {
                        t = hi;
                        hi = lo;
                        lo = t;
                    }
                    t = lo + (lo >> 1);
                    dist[i] = hi - (hi >> 5) - (hi >> 7) + (t >> 2) + (t >> 6);
                }
                o = (u8*)gRacers[dist[1] < dist[0]];
            }
            if (*(s32*)(o + 0x168) == *(s32*)(r + 0x168) && (*(s32*)(r + 0x16C) ^ *(s32*)(o + 0x16C)) < 0) {
                *(s16*)(r + 0x1BC) = -*(s16*)(r + 0x1BC);
                *(s16*)(r + 0x1C0) = -*(s16*)(r + 0x1C0);
                *(s16*)(r + 0x1BE) = -*(s16*)(r + 0x1BE);
                *(s16*)(r + 0x1B2) = -*(s16*)(r + 0x1B2);
                *(s16*)(r + 0x1B0) = -*(s16*)(r + 0x1B0);
                *(s32*)(r + 0x16C) = -*(s32*)(r + 0x16C);
                *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1B4);
            }
        }
        if (mode & 0x10) {
            Mat3_RotAxisS((s16*)(n + 8), ang, mat);
            Mat3_MulS((s16*)(r + 0x1B0), mat, (s16*)(r + 0x1B0));
        }
        *(s16*)(r + 0x204) = *(s16*)(r + 0x1B0);
        *(s16*)(r + 0x206) = *(s16*)(r + 0x1B2);
        *(s16*)(r + 0x208) = *(s16*)(r + 0x1B4);
        *(s16*)(r + 0x20A) = *(s16*)(r + 0x1B6);
        *(s16*)(r + 0x20C) = *(s16*)(r + 0x1B8);
        *(s16*)(r + 0x20E) = *(s16*)(r + 0x1BA);
        *(s16*)(r + 0x210) = *(s16*)(r + 0x1BC);
        *(s16*)(r + 0x212) = *(s16*)(r + 0x1BE);
        *(s16*)(r + 0x214) = *(s16*)(r + 0x1C0);
        Racer_ResetPhysics(r);
        if (mode & 0x88) {
            if (mode & 8) {
                *(s32*)(r + 0x27C) = 0x6FB3;
                *(s32*)(r + 0x28C) = *(s32*)(r + 0x29C) + 0x6FB3;
            } else {
                *(s32*)(r + 0x28C) = 0x1921F;
                *(s32*)(r + 0x27C) = 0x1921F - *(s32*)(r + 0x29C);
            }
            Mat3_RotAxisS((s16*)(r + 0x1BC), *(s32*)(r + 0x28C) * 0x28C >> 16, mat);
            Mat3_MulS((s16*)(r + 0x1B0), mat, (s16*)(r + 0x1B0));
            *(u32*)(r + 0x238) |= 0x100;
        }
        if (mode & 0x20) {
            Obj_DetachPart(r, *(u8**)(r + 0x354), 0);
        }
        Obj_UpdateBox((Racer*)r);
        *(s32*)(r + 0x124) = Fix_Atan2(*(s16*)(r + 0x1BC) << 4, *(s16*)(r + 0x1C0) << 4);
        *(s32*)(r + 0x128) = Trig_SinCosInl(*(s32*)(r + 0x124), 1);
        *(s32*)(r + 0x12C) = Trig_SinCosInl(*(s32*)(r + 0x124), 0);
        Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x210), *(s32*)(r + 0x134) << 1, (s32*)(r + 0x370));
        v = *(s32*)(r + 0x39C);
        *(s16*)(r + 0x1C2) = *(s16*)(r + 0x1BC);
        *(s32*)(r + 0x1E0) = v;
        *(s32*)(r + 0x240) = v;
        *(s16*)(r + 0x1C4) = *(s16*)(r + 0x1BE);
        *(s16*)(r + 0x1C6) = *(s16*)(r + 0x1C0);
        *(s16*)(r + 0x32E) = *(s16*)(r + 0x1B0);
        *(s16*)(r + 0x330) = *(s16*)(r + 0x1B2);
        *(s16*)(r + 0x332) = *(s16*)(r + 0x1B4);
        if (v > 0xA0000) {
            g = *(s8*)(*(u8**)(r + 0x22C) + 0x1BC) - 1;
        } else {
            g = 0;
        }
        r[0x351] = g;
        if ((mode & 0x40) && *(s16*)(r + 0x3BC) == 1) {
            *(s16*)(r + 0x3C0) = 1;
            *(u32*)(r + 0x234) &= ~0x200;
        }
        if (!(mode & 0x20)) {
            m = *(u8**)(r + 0x354);
            Mem_Copy32(m + 0x148, r + 0x148, 0x20);
            *(s32*)(m + 0xB8) = *(s32*)(r + 0xB8);
            *(s32*)(m + 0xBC) = *(s32*)(r + 0xBC);
            *(s32*)(m + 0xC0) = *(s32*)(r + 0xC0);
            *(s32*)(m + 0x1D4) = *(s32*)(r + 0xB8);
            *(s32*)(m + 0x1D8) = *(s32*)(r + 0xBC);
            *(s32*)(m + 0x1DC) = *(s32*)(r + 0xC0);
            *(s16*)(m + 0x140) = *(s16*)(r + 0x140);
            *(s32*)(m + 0x228) = 0;
            if (!(mode & 8)) {
                Obj_SetBasisFromSeg(r);
            }
            Obj_AttachPart(r, m, 2, 0);
            v = *(s32*)(r + 0x39C);
            r[0x48] = 0;
            *(s32*)(r + 0x1E0) = v;
            *(s32*)(r + 0x240) = v;
            *(s32*)(r + 0x244) = Fix_Mul64(v, v);
            g = 0;
            if (*(s32*)(r + 0x1E0) > 0xA0000) {
                g = *(s8*)(*(u8**)(r + 0x22C) + 0x1BC) - 1;
            }
            r[0x351] = g;
            *(s16*)(m + 0x1BC) = *(s16*)(r + 0x1BC);
            *(s16*)(m + 0x1BE) = *(s16*)(r + 0x1BE);
            *(s16*)(m + 0x1C0) = *(s16*)(r + 0x1C0);
            *(s16*)(m + 0x1B6) = *(s16*)(r + 0x1B6);
            *(s16*)(m + 0x1B8) = *(s16*)(r + 0x1B8);
            *(s16*)(m + 0x1BA) = *(s16*)(r + 0x1BA);
            *(s16*)(m + 0x1B0) = *(s16*)(r + 0x1B0);
            *(s16*)(m + 0x1B2) = *(s16*)(r + 0x1B2);
            *(s16*)(m + 0x1B4) = *(s16*)(r + 0x1B4);
            if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2
                && *(ModelInst**)(m + 0x21C) == NULL) {
                *(ModelInst**)(m + 0x21C) = InstPool_Alloc(&gInstPool, (Racer*)m);
            }
            ModelInst_SetAnimSet(*(ModelInst**)(m + 0x21C), gAnimSets[0]);
            if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2
                && !(r[0x3A0] & 0x10)) {
                *(u32*)(m + 0x25C) = 0;
                v = 4;
            } else {
                *(u32*)(m + 0x25C) = 1;
                v = 0xB;
            }
            Racer_PlayAnim(v, (Racer*)m, 1);
        }
        *(u32*)(r + 0x238) |= 0x8000000;
    } else {
        *(s16*)(r + 0x140) = 0;
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
            return;
        }
    }
    if (*(u16*)(r + 0xAC) >= gGameState->numPlayers && ((*(ObjSlotInfo**)(r + 0x43C))->unk1 & 0xF) == 2) {
        if (*(s16*)(r + 0x140) == 0 || !(r[0x3A0] & 0x10)) {
            Cops_CountActive(1);
            r[0x3A0] = (r[0x3A0] & ~0x20) | 0x10;
            Obj_SetRouteEnt((Unk3AF9C*)(r + 0xAC), 0, (Racer*)o);
            (*(ObjSlotInfo**)(r + 0x43C))->unk28 = 0;
            HitHist_Clear(r);
            h.type = 1;
            if (*(s16*)(r + 0x140) == 0) {
                h.type = 4;
            }
        } else {
            HitHist_Clear(r);
            h.type = 4;
        }
        h.id = 0xE0;
        HitHist_Push((s16*)&h, 1, (Racer*)r);
        ObjNode_AddKind5(r);
    }
}
