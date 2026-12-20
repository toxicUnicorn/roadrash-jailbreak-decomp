// 171 structural: as in Route_StepFwd — the original keeps o on the stack, n in s8 (frame 88, ours 96); permuter gave
// only hacks
// Mirror of Route_StepFwd for moving backwards (dir < 0): the previous node of the section; otherwise the section that
// the track file leads to (RouteGrp_FwdRoutes), a bound of node Ent104 or a fork (up to mode variants per IdTables).
// Writes the variants to nx (x — directions), returns their count
// 171 структурна: як у Route_StepFwd — оригінал тримає o на стеку, n у s8 (кадр 88, у нас 96); permuter дав лише хаки
// Дзеркало Route_StepFwd для руху назад (dir < 0): попередній вузол ділянки; інакше ділянка, на яку веде файл траси
// (RouteGrp_FwdRoutes), межа вузла Ent104 або розгалуження (до mode варіантів за IdTables). Варіанти пише в nx (x —
// напрямки), повертає їх кількість
s32 Route_StepBack(RacerSub* o, RouteAt* at, RouteNext* nx, s32* x, s32 mode) {
    RouteNode* node = NULL;
    s32 n = 0;
    s32 k = -1;
    Ent20List* l = at->list;
    RouteEnt* r = at->route;
    RouteSeg* seg = at->seg;
    RouteNode* orig = at->node;
    Ent12* ref = at->item;
    s32 st = 0;
    Ent20List* old;
    Ent104* t;
    Ent24* lk;
    Ent12* g;
    Ent12* e;
    Ent12* f;
    Ent12* buf[4];
    s32 cnt;
    s32 i;
    s32 idx;

    if (orig->idx != 0) {
        node = orig - 1;
        r = NULL;
        st = 1;
        goto end;
    }
    old = l;
    if (l->unk10 == 0) {
        l = RouteGrp_FwdRoutes(o, l, -1);
        if (l == NULL) {
            goto end;
        }
        if (l->unk10 == 0) {
        routes:
            r = l->routes;
            goto found;
        }
        k = old->unk8;
        goto link;
    }
    t = TrkLinks_Get(l->unk0);
    if (t == NULL) {
        goto end;
    }
    if (l->unkC == 1) {
        lk = TrkLinks_FindRoute(t, r->lo);
        if (lk != NULL) {
            l = RouteGrp_FwdRoutes(o, l, r->lo);
        }
        if (l == NULL || lk == NULL) {
            goto end;
        }
        if (l->unk10 == 0) {
            goto routes;
        }
        goto id;
    }
    if (r->hi == 0) {
        lk = TrkLinks_FindRoute(t, r->lo);
        if (lk == NULL) {
            goto end;
        }
        if (lk->unk2 > 0) {
            g = IdTables_FindInList(l->unk0);
            if (g == NULL) {
                goto end;
            }
            cnt = IdTables_CollectKind((ItemGroup*)g, lk->id, buf, mode);
            if (cnt <= 0 || cnt >= mode) {
                goto end;
            }
            for (i = 0; i < cnt; i++) {
                e = buf[i];
                f = IdTables_GetRef((RefHolder*)e);
                if (f == NULL) {
                    continue;
                }
                r = &l->routes[f->unk2];
                seg = &l->segs[r->seg + f->unk4];
                if (e->unk6 > 0) {
                    idx = seg->first;
                    if (f->kind <= 0) {
                        idx = seg->first - 1 + seg->count;
                    }
                    node = &l->nodes[idx];
                    x[n] = f->kind;
                } else {
                    idx = seg->first;
                    if (f->kind > 0) {
                        idx = seg->first - 1 + seg->count;
                    }
                    node = &l->nodes[idx];
                    x[n] = -f->kind;
                }
                nx->at[n].unk14 = at->unk14;
                nx->at[n].list = l;
                nx->at[n].route = r;
                nx->at[n].seg = seg;
                nx->at[n].node = node;
                st = 1;
                nx->at[n].item = e;
                nx->at[n].grp = g;
                nx->at[n].unk10 = at->unk10;
                n++;
            }
            goto end;
        }
        l = RouteGrp_FwdRoutes(o, l, r->lo);
        r = NULL;
        if (l == NULL) {
            goto found;
        }
    id:
        k = lk->id;
    link:
        r = (RouteEnt*)RouteList_FindRoute((Ent32Holder*)l, k);
    found:
        if (r != NULL) {
            st = 1;
        }
        goto end;
    }
    r = NULL;
    if (ref != NULL) {
        f = IdTables_GetRef((RefHolder*)ref);
        if (ref->unk6 > 0) {
            if (f->kind > 0) {
                k = ref->kind;
            } else {
                k = ref->unkA;
            }
        } else if (f->kind > 0) {
            k = ref->unkA;
        } else {
            k = ref->kind;
        }
    }
    lk = TrkLinks_FindRoute(t, k);
    if (lk != NULL) {
        r = (RouteEnt*)RouteList_FindRoute((Ent32Holder*)l, lk->id);
    }
    if (r != NULL) {
        seg = &l->segs[r->seg];
        node = &l->nodes[lk->unk2 <= 0 ? seg->first - 1 + seg->count : seg->first];
        st = 2;
        *x = lk->unk2;
    }
end:
    if (st == 0) {
        nx->at[n].seg = at->seg;
        nx->at[n].node = at->node;
        return n + 1;
    }
    if (n != 0) {
        return n;
    }
    n = 1;
    if (r == NULL && (seg == at->seg || node == orig)) {
        nx->at[0].seg = at->seg;
        nx->at[0].node = node;
        return n;
    }
    if (st != 2) {
        seg = &l->segs[r->seg];
        *x = -1;
        node = &l->nodes[seg->first - 1 + seg->count];
    }
    nx->at[0].list = l;
    nx->at[0].route = r;
    nx->at[0].seg = seg;
    nx->at[0].node = node;
    nx->at[0].unk10 = at->unk10;
    nx->at[0].unk14 = at->unk14;
    nx->at[0].grp = NULL;
    nx->at[0].item = NULL;
    return n;
}
