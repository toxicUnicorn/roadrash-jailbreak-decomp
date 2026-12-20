// 162 structural: register pressure (n goes to the stack, o in a register — the opposite in the original), the order of
// the nx->at stores
// The next position after at in the direction of travel (dir > 0): the next node of the section; otherwise the section
// that the track file leads to (RouteGrp_FwdRoutes), a bound of node Ent104 or a fork (up to mode variants per
// IdTables). Writes the variants to nx (x — directions), returns their count
// 162 структурні: тиск регістрів (n іде на стек, o в регістрі — в оригіналі навпаки), порядок записів nx->at
// Наступне положення за at у напрямку руху (dir > 0): наступний вузол ділянки; інакше ділянка, на яку веде файл траси
// (RouteGrp_FwdRoutes), межа вузла Ent104 або розгалуження (до mode варіантів за IdTables). Варіанти пише в nx (x —
// напрямки), повертає їх кількість
s32 Route_StepFwd(RacerSub* o, RouteAt* at, RouteNext* nx, s32* x, s32 mode) {
    Ent20List* l = at->list;
    RouteEnt* r = at->route;
    RouteSeg* seg = at->seg;
    Ent12* ref = at->item;
    RouteNode* orig = at->node;
    RouteNode* node = NULL;
    s32 n = 0;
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
    s32 k;

    if (orig->idx < seg->count - 1) {
        r = NULL;
        node = orig + 1;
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
        if (lk == NULL) {
            goto end;
        }
        l = RouteGrp_FwdRoutes(o, l, r->lo);
        if (l == NULL) {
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
                node = &l->nodes[f->kind > 0 ? seg->first : seg->first - 1 + seg->count];
                x[n] = f->kind;
            } else {
                node = &l->nodes[f->kind <= 0 ? seg->first : seg->first - 1 + seg->count];
                x[n] = -f->kind;
            }
            nx->at[n].list = l;
            nx->at[n].route = r;
            nx->at[n].seg = seg;
            nx->at[n].node = node;
            nx->at[n].unk10 = at->unk10;
            nx->at[n].unk14 = at->unk14;
            nx->at[n].grp = g;
            nx->at[n].item = e;
            n++;
            st = 1;
        }
    } else {
        if (ref == NULL) {
            goto end;
        }
        f = IdTables_GetRef((RefHolder*)ref);
        if (f == NULL) {
            goto end;
        }
        if (ref->unk6 > 0) {
            k = f->kind > 0 ? ref->unkA : ref->kind;
        } else {
            k = f->kind > 0 ? ref->kind : ref->unkA;
        }
        r = NULL;
        lk = TrkLinks_FindRoute(t, k);
        if (lk != NULL) {
            r = (RouteEnt*)RouteList_FindRoute((Ent32Holder*)l, lk->id);
        }
        if (r == NULL) {
            goto end;
        }
        seg = &l->segs[r->seg];
        node = &l->nodes[lk->unk2 >= 0 ? seg->first : seg->first - 1 + seg->count];
        *x = lk->unk2;
        st = 2;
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
        *x = 1;
        node = &l->nodes[seg->first];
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
