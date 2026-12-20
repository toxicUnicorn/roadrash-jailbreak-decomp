// Kind2_Spawn (G): 76 structural mismatches (2026-10-29; was 97 — InstPool_Alloc failure as the first branch, the kind
// speed is read before the writes to 0x1B6..0x1BA, as in Ghidra).
// The look choice (Kind2_PickLook) is separate in each of the three id branches in the original (< 0x13, 0x15, the
// rest) — our GCC merges two of them; early return 0 and failure — via a shared exit; registers s0/s1 for s and d
// swapped.
// Kind2_Spawn (G): 76 структурних розбіжностей (2026-10-29; було 97 — невдача InstPool_Alloc першою гілкою, швидкість
// виду читається до записів 0x1B6..0x1BA, як у Ghidra).
// Вибір вигляду (Kind2_PickLook) оригінал має окремо в трьох гілках id (< 0x13, 0x15, решта) — у нас GCC зливає дві з
// них; ранні return 0 і невдача — через спільний вихід; регістри s0/s1 для s і d навпаки.
extern s16 gPassengerModelSet;
void RouteNode_Project(s32* pos, RouteNode* m, s32* a, s32* b);

// Look of a kind-2 object s: for kind s[0x236] with a nonzero unk0 — randomly 1 or 2, otherwise 0
// Вигляд об'єкта s виду 2: для виду s[0x236] з ненульовим unk0 — випадково 1 або 2, інакше 0
static inline void Kind2_PickLook(u8* s, u8* p) {
    if (gPassengerCfgs[s[0x236]].unk0 != 0) {
        *p = (Rand_Next() & 1) ? 1 : 2;
    } else {
        *p = 0;
    }
}

u8* Kind2_Spawn(u8* d, s32 att, Racer* x) {
    RoutePos pos;
    RouteAt at;
    void* l;
    u8* s;
    u8* o;
    RouteNode* n;
    s32 i;
    s32 j;
    u32 id;
    u32 k;
    u8* p;
    s32 t;
    s16 c;
    u8* q;
    s32 spd;

    if (gInstPool.count == gInstPool.capacity || gPassengerModelSet == 0) {
        return NULL;
    }
    pos.key = *(s32*)(d + 8);
    pos.pos = *(s32*)(d + 0x24);
    pos.dir = *(s16*)(d + 0x3C);
    l = RouteList_ForPos(0, (s32*)&pos);
    if (l == NULL) {
        return NULL;
    }
    s = NULL;
    if (gPoolObj23C.items != NULL && gPoolObj23C.firstFree < 4 && gPoolObj23C.used < gMaxPassengers) {
        i = gPoolObj23C.firstFree;
        for (j = i + 1, o = (u8*)gPoolObj23C.items + j * 0x23C; j < 4; j++, o += 0x23C) {
            if (*(u16*)(o + 0xAC) == 0 && *(s32*)(o + 4) != 0) {
                break;
            }
        }
        gPoolObj23C.firstFree = j;
        s = (u8*)gPoolObj23C.items + i * 0x23C;
        *(u16*)(s + 0xAC) = i + 0x40;
        gPoolObj23C.used++;
        if (gPoolObj23C.last < i) {
            gPoolObj23C.last = i;
        }
    }
    if (s == NULL) {
        return NULL;
    }
    *(s8*)(s + 0x237) = -1;
    *(s32*)(s + 0x38) = 0;
    if (*(s32*)(d + 0x2C) != 0) {
        *(s32*)(d + 0x14) += (Rand_Next() % *(u32*)(d + 0x2C)) << 16;
    }
    if (*(s32*)(d + 0x28) != 0) {
        *(s32*)(d + 0x1C) += (Rand_Next() % *(u32*)(d + 0x28)) << 16;
    }
    if (!RouteAt_Set(l, &pos, &at)) {
        goto fail;
    }
    if ((pos.key >> 16) == 1) {
        SegCursor_Advance(&at, (s32*)(d + 0x14));
    }
    Mem_Copy32(s + 0x148, &at, 0x20);
    n = *(RouteNode**)(s + 0x154);
    *(s32*)(s + 0xB4) = Model_ApplyVariant(s, 4, 0xFFFF, 0);
    if (*(s32*)(s + 0xB4) == 0xFFFF) {
        goto fail;
    }
    id = *(u16*)(d + 2);
    p = s + 0x234;
    if (id < 0x13) {
        s[0x236] = id;
        Kind2_PickLook(s, p);
    } else if (id == 0x13) {
        k = Rand_Next();
        s[0x234] = 1;
        s[0x236] = k % 13;
    } else if (id == 0x14) {
        k = Rand_Next();
        s[0x234] = 2;
        s[0x236] = k % 13;
    } else if (id == 0x15) {
        s[0x236] = Rand_Next() % 13;
        Kind2_PickLook(s, p);
    } else if (id == 0x16) {
        k = Rand_Next();
        s[0x234] = 0;
        s[0x236] = k % 6 + 13;
    } else {
        s[0x236] = Rand_Next() % 19;
        Kind2_PickLook(s, p);
    }
    Obj_InitBox(s, 0);
    if (att != 0) {
        *(s32*)(s + 0xB8) = *(s32*)(d + 0x14);
        *(s32*)(s + 0xBC) = *(s32*)(d + 0x18);
        *(s32*)(s + 0xC0) = *(s32*)(d + 0x1C);
        RouteNode_Project((s32*)(s + 0xB8), n, (s32*)(s + 0x158), (s32*)(s + 0x15C));
    } else {
        *(s32*)(s + 0xB8) = *(s32*)((u8*)n + 0x14);
        *(s32*)(s + 0xBC) = *(s32*)((u8*)n + 0x18);
        *(s32*)(s + 0xC0) = *(s32*)((u8*)n + 0x1C);
        Vec3_AddScaledS((s32*)((u8*)n + 0x14), (s16*)((u8*)n + 0xE), *(s32*)(s + 0x15C), (s32*)(s + 0xB8));
    }
    spd = gPassengerCfgs[s[0x236]].speed;
    *(s16*)(s + 0x1B6) = 0;
    *(s16*)(s + 0x1B8) = 0x1000;
    *(s16*)(s + 0x1BA) = 0;
    *(s32*)(s + 0x1E0) = spd;
    *(s16*)(s + 0x1BC) = *(s16*)((u8*)n + 0xE);
    *(s16*)(s + 0x1BE) = *(s16*)((u8*)n + 0x10);
    *(s16*)(s + 0x1C0) = *(s16*)((u8*)n + 0x12);
    *(s16*)(s + 0x1BC) = -*(s16*)(s + 0x1BC);
    *(s16*)(s + 0x1B2) = 0;
    *(s32*)(s + 0xBC) -= 0x10000;
    *(s16*)(s + 0x1C0) = -*(s16*)(s + 0x1C0);
    *(s16*)(s + 0x1B0) = *(s16*)(s + 0x1C0);
    *(s16*)(s + 0x1C6) = *(s16*)(s + 0x1C0);
    *(s16*)(s + 0x1BE) = -*(s16*)(s + 0x1BE);
    *(s16*)(s + 0x1B4) = -*(s16*)(s + 0x1BC);
    *(s16*)(s + 0x1C2) = *(s16*)(s + 0x1BC);
    *(s16*)(s + 0x1C4) = *(s16*)(s + 0x1BE);
    RoutePos_FromAt(s + 0x1C2, (RouteAt*)(s + 0x148), (RoutePos*)(s + 0x168));
    *(s32*)(s + 0x16C) = pos.dir;
    Obj_SetRouteEnt((Unk3AF9C*)(s + 0xAC), 0, x);
    *(s32*)(s + 0x144) = Racer_TrackDist(s + 0xAC);
    *(u16*)(s + 0x142) = *(u16*)(d + 0x3E);
    *(s32*)(s + 0x13C) = 0x4B0000;
    *(s32*)(s + 0x22C) = *(s32*)(d + 0x40) << 4;
    *(s16*)(s + 0x140) = Obj_CheckVisible(s + 0xAC);
    if (*(s16*)(s + 0x140) == 0) {
        goto fail;
    }
    Route_UpdateMove(s, 1, 0, -1);
    Obj_UpdateZones((Obj1F0*)s, 1, -1);
    t = *(s32*)(s + 0x158);
    if (t < 0 && t < *(s32*)(s + 0x190)) {
        Vec3_AddScaledS((s32*)(s + 0xB8), (s16*)((u8*)n + 2), *(s32*)(s + 0x190) - t + 0x10000, (s32*)(s + 0xB8));
    } else if (*(s32*)(s + 0x19C) < *(s32*)(s + 0x158)) {
        Vec3_AddScaledS((s32*)(s + 0xB8), (s16*)((u8*)n + 2), *(s32*)(s + 0x19C) - *(s32*)(s + 0x158) - 0x10000,
                        (s32*)(s + 0xB8));
    }
    if (att == 0) {
        *(s32*)(s + 0x158) = *(s32*)(d + 0x20);
        t = *(s32*)(d + 0x20);
        if (ABS(t) == 0x10000 && (q = *(u8**)(s + 0x174)) != NULL) {
            if (t > 0) {
                if (*(s16*)(q + 0x8A) == 0) {
                    t = *(s32*)(q + 0x90) - 0x10000;
                } else {
                    t = *(s32*)(q + 0xA0) + 0x10000;
                }
            } else if (*(s16*)(q + 0xA) == 0) {
                t = *(s32*)(q + 0x10) + 0x10000;
            } else {
                t = *(s32*)(q + 0x20) - 0x10000;
            }
            *(s32*)(s + 0x158) = t;
        }
        Vec3_AddScaledS((s32*)(s + 0xB8), (s16*)((u8*)n + 2), *(s32*)(s + 0x158), (s32*)(s + 0xB8));
    }
    *(s32*)(s + 0x228) = 0;
    *(s32*)(s + 0x21C) = 0;
    s[0x235] = 0;
    *(s32*)(s + 0x230) = 0;
    *(u32*)(s + 0x228) = (*(u32*)(s + 0x228) & 0xFFFF00FF) | 1;
    *(ModelInst**)(s + 0x21C) = InstPool_Alloc(&gInstPool, (Racer*)s);
    s[0x48] = 3;
    if (*(ModelInst**)(s + 0x21C) == NULL) {
    fail:
        ObjPool_Free(s + 0xAC, 2);
        return NULL;
    }
    Kind2_StepState(s);
    Obj_RestartByType(s);
    Kind2_ReactToPlayer(s);
    *(s32*)(s + 0xB0) = -1;
    *(s32*)(s + 0x224) = gGameState->frame;
    if (s[0x236] == 0) {
        Model_AllocSlot(s, 10, 9);
    }
    return s;
}
