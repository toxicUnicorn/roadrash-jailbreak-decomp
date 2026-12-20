// Pools_FreeByKey (G): 82 structural differences. Frees everything that belongs to key key: racers (Racer_UpdateVisible),
// models in state 3–4 (Racer_UpdateMountState) and entries of pools 3, 2, 4, 5 (the body is like the branches of
// ObjPool_Free), and in pool 6 clears the player bit.
// The pools are walked with a pointer from entry 0 (the counter from [2] downwards). Remaining: h is on the stack in
// the original (sp+0x10, frame 0x40 versus 0x38) and the choice of base registers in the loops (the original reads
// everything from p = entry + 0xAC).
// Pools_FreeByKey (G): 82 структурні розбіжності. Звільняє все, що належить ключу key: гонщиків (Racer_UpdateVisible), моделі
// в стані 3–4 (Racer_UpdateMountState) і записи пулів 3, 2, 4, 5 (тіло — як гілки ObjPool_Free), а в пулі 6 знімає біт
// гравця. Пули обходимо вказівником від запису 0 (лічильник — від [2] вниз). Лишилися: h в оригіналі на стеку
// (sp+0x10, кадр 0x40 проти 0x38) і вибір базових регістрів у циклах (оригінал усе читає від p = запис + 0xAC).
void ResElem_ForgetForPlayer(s32 v, s32 i);
void Trigger_StoreOther(u8* p, u32 k, u8 i, u16 v);

void Pools_FreeByKey(s32 key, u32 player) {
    u8* h;
    RacerList* l;
    s32 n;
    Racer* r;
    Racer* m;
    s32 i;
    u8* p;
    u8* e;
    s32 id;
    Slot18* q;
    u32 bit;
    u8 b;

    h = NULL;
    if (gGameState->raceMode & 0x10) {
        h = PtxSlot_FindOther(key, player);
        ResElem_ForgetForPlayer(key, player);
    }
    if (h == NULL) {
        l = gRacerList;
        n = *l->lastIndex;
        r = l->first;
        for (; n >= 0; n--) {
            if (r->unkAC >= gGameState->numPlayers && r->unkB0 == key && r->unk140 != 0) {
                Racer_UpdateVisible(r, 1);
            }
            r = (Racer*)((u8*)r + l->stride);
        }
        l = gRacerList;
        n = *l->lastIndex;
        r = l->first;
        for (; n >= 0; n--) {
            if (!(((r->unkAC >> 5) == 1) & ((r->unkAC & 0x1F) < (s32)gGameState->numPlayers))) {
                m = r->model;
                if (m->u25C.animClass - 3 < 2 && m->unkB0 == key && m->unk140 != 0) {
                    Racer_UpdateMountState(m, 1);
                }
            }
            if (r->model->unk23C & 0x10) {
                m = r->unk358->model;
                if (m->u25C.animClass - 3 < 2 && m->unkB0 == key && m->unk140 != 0) {
                    Racer_UpdateMountState(m, 1);
                }
            }
            r = (Racer*)((u8*)r + l->stride);
        }
        e = gTraffic[0];
        for (i = gTrafficPool[2], p = e + 0xAC; i >= 0; i--, p += 0x200, e += 0x200) {
            if (*(u16*)p != 0 && *(s32*)(p + 4) == key) {
                if (*(s32*)(p + 8) == 0) {
                    if ((*(u32*)(e + 0x24) >> 27) & 1) {
                        ObjNode_RemoveAll(e);
                        TrackObj_ClearNodeFlags((TrackObj*)e);
                    }
                }
                *(s16*)(p + 0x94) = 0;
                id = *(u16*)p & 0x1F;
                if (gTrafficPool[0] > 0) {
                    gTrafficPool[0]--;
                }
                if (gTrafficPool[2] == id) {
                    do {
                        gTrafficPool[2]--;
                        gPropPool.freeMem += 0;
                    } while (gTrafficPool[2] >= 0 && ((Obj200*)&gTrafficPool[4])[gTrafficPool[2]].id == 0);
                }
                if (id < gTrafficPool[1]) {
                    gTrafficPool[1] = id;
                }
            }
        }
        if (gPoolObj23C.items != NULL) {
            e = (u8*)gPoolObj23C.items;
            for (i = gPoolObj23C.last, p = e + 0xAC; i >= 0; i--, p += 0x23C, e += 0x23C) {
                if (*(u16*)p != 0 && *(s32*)(p + 4) == key) {
                    *(s16*)(p + 0x94) = 0;
                    Kind2_FreeModel((Racer*)e);
                    id = *(u16*)p & 0x1F;
                    if (gPoolObj23C.used > 0) {
                        gPoolObj23C.used--;
                    }
                    if (gPoolObj23C.last == id) {
                        do {
                            gPoolObj23C.last--;
                            gPropPool.freeMem += 0;
                        } while (gPoolObj23C.last >= 0 && gPoolObj23C.items[gPoolObj23C.last].id == 0);
                    }
                    if (id < gPoolObj23C.firstFree) {
                        gPoolObj23C.firstFree = id;
                    }
                    *(u16*)p = 0;
                }
            }
        }
        for (i = gPoolObj254.last, p = ((u8*)gPoolObj254.items + 0xAC); i >= 0; i--, p += 0x254) {
            if (*(u16*)p != 0 && *(s32*)(p + 4) == key) {
                *(s16*)(p + 0x94) = 0;
                id = *(u16*)p & 0x1F;
                if (gPoolObj254.used > 0) {
                    gPoolObj254.used--;
                }
                if (gPoolObj254.last == id) {
                    do {
                        gPoolObj254.last--;
                        gPropPool.freeMem += 0x254;
                    } while (gPoolObj254.last >= 0 && gPoolObj254.items[gPoolObj254.last].id == 0);
                }
                if (id < gPoolObj254.firstFree) {
                    gPoolObj254.firstFree = id;
                }
                q = *(Slot18**)(p - 0xA8);
                q->key = 0;
                id = q - gPropPool.slots;
                if (id < gPropPool.next) {
                    gPropPool.next = id;
                }
                *(u16*)p = 0;
            }
        }
        for (i = gPoolObj1C4.last, p = ((u8*)gPoolObj1C4.items + 0xAC); i >= 0; i--, p -= 0x1C4) {
            if (*(u16*)p != 0 && *(s32*)(p + 4) == key) {
                *(s16*)(p + 0x94) = 0;
                id = *(u16*)p & 0x1F;
                if (gPoolObj1C4.used > 0) {
                    gPoolObj1C4.used--;
                }
                if (gPoolObj1C4.last == id) {
                    do {
                        gPoolObj1C4.last--;
                        gPropPool.freeMem += 0x1C4;
                    } while (gPoolObj1C4.last >= 0 && *(u16*)((u8*)gPoolObj1C4.items - gPoolObj1C4.last * 0x1C4 + 0xAC) == 0);
                }
                if (id < gPoolObj1C4.firstFree) {
                    gPoolObj1C4.firstFree = id;
                }
                q = *(Slot18**)(p - 0xA8);
                q->key = 0;
                id = q - gPropPool.slots;
                if (id < gPropPool.next) {
                    gPropPool.next = id;
                }
                *(u16*)p = 0;
            }
        }
    }
    if (gPoolObj118.items != NULL) {
        bit = 1 << player;
        for (i = gPoolObj118.last, p = (u8*)gPoolObj118.items; i >= 0; i--, p += 0x118) {
            if (*(u16*)p != 0 && *(s32*)(p + 4) == key) {
                b = p[3];
                if (b & bit) {
                    if (b == (u8)bit) {
                        if (h != NULL) {
                            Trigger_StoreOther(h, 6, p[2], 0);
                        }
                        p[0x94] = 0;
                        p[0x95] = 0;
                        id = *(u16*)p & 0x1F;
                        if (gPoolObj118.used > 0) {
                            gPoolObj118.used--;
                        }
                        if (gPoolObj118.last == id) {
                            do {
                                gPoolObj118.last--;
                                gPropPool.freeMem += 0;
                            } while (gPoolObj118.last >= 0 && gPoolObj118.items[gPoolObj118.last].id == 0);
                        }
                        if (id < gPoolObj118.firstFree) {
                            gPoolObj118.firstFree = id;
                        }
                        *(u16*)p = 0;
                    } else {
                        p[3] = b & (1 << (player ^ 1));
                    }
                }
            }
        }
    }
}
