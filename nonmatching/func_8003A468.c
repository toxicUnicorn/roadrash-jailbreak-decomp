// Route_AtFromPos (trkload, 2026-10-28, from Ghidra): 57 differing of 99, 18 structural — the original stores all
// fields of at after computing seg and node (ours hoists the at->list store into the j slot of the single-route
// branch), l in a0 instead of a2
// Sets position at from position p: route group RouteList_ForPos, in it the route entry (the only one or with key p->key
// if its upper half is 0), the section and the first node; the distance p->pos − start, clamped to 0…len, is converted
// to a node via RouteAt_MoveBy. 0 — no group or the route does not fit, otherwise 1
// Route_AtFromPos (trkload, 2026-10-28, з Ghidra): 57 розбіжних з 99, 18 структурних — оригінал записує всі поля at
// після обчислення seg і node (у нас запис at->list піднято в слот j гілки одного маршруту), l у a0 замість a2
// Ставить положення at за позицією p: група маршрутів RouteList_ForPos, у ній запис маршруту (єдиний або з ключем p->key,
// якщо його старша половина 0), ділянка й перший вузол; відстань p->pos − start, обмежену 0…len, перетворює на вузол
// через RouteAt_MoveBy. 0 — групи немає або маршрут не підходить, інакше 1
s32 Route_AtFromPos(RoutePos* p, RouteAt* at) {
    s32 r = 0;
    RouteEnt* e = NULL;
    Ent20List* l;
    RouteSeg* seg;
    RouteNode* node;
    s32 i;
    s32 d;

    l = RouteList_ForPos(NULL, p);
    if (l != NULL) {
        if (l->unk10 == 0) {
            e = l->routes;
        } else {
            for (i = 0; i < l->numRoutes; i++) {
                e = &l->routes[i];
                if (e->hi == (p->key >> 16) && e->lo == (p->key & 0xFFFF)) {
                    break;
                }
            }
            if (e->hi != 0) {
                return 0;
            }
        }
        seg = &l->segs[e->seg];
        node = &l->nodes[seg->first];
        at->list = l;
        at->route = e;
        at->seg = seg;
        at->node = node;
        at->unk14 = 0;
        at->unk10 = 0;
        at->grp = NULL;
        at->item = NULL;
        d = p->pos - e->start;
        if (d < 0) {
            d = 0;
        }
        if (d > e->len) {
            d = e->len;
        }
        RouteAt_MoveBy(at, d);
        r = 1;
    }
    return r;
}
