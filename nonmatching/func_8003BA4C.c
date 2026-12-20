// Route_FindKindAts (trkload, restored 2026-10-29 from an old draft):
// 33 — in the original the address found[i] is reduced to a separate offset (s6 += 4, one more s-register and frame
// 72), ours does sll every time; the e->unk6 branches do not merge the node computation. Did not help: declaration
// order, *(found + i), u32 i, pointer at++. Permuter (9 min) — only hacks
// Finds entries of kind kind in the group of object id and converts them to route positions at and directions dirs
// (sign — side of travel); the count, or 0
// Route_FindKindAts (trkload, відновлено 2026-10-29 зі старої чернетки): 33 — в оригіналі адреса found[i] зведена до
// окремого зсуву (s6 += 4, ще один s-регістр і кадр 72), у нас sll щоразу; гілки e->unk6 не зливають обчислення node.
// Не допомогли: порядок оголошень, *(found + i), u32 i, вказівник at++. Permuter (9 хв) — лише хаки
// Знаходить записи виду kind у групі об'єкта id і переводить їх у положення на маршруті at та напрями dirs (знак — бік
// руху); кількість або 0
s32 Route_FindKindAts(s32 id, s32 kind, RouteAt* at, s32* dirs, s32 max) {
    Ent12* found[4];
    s32 n = 0;
    Unk39A08* p;
    Ent20List* l;
    Ent12* g;
    Ent12* e;
    Ent12* r;
    RouteEnt* route;
    RouteSeg* seg;
    RouteNode* node;
    s32 i;
    s32 k;

    p = TrkEnt_FindByPair(id, 0);
    if (p != NULL && p->list != NULL) {
        l = p->list;
        g = IdTables_FindInList(l->unk0);
        if (g != NULL) {
            n = IdTables_CollectKind((ItemGroup*)g, kind, found, max);
            if (n < 0 || max < n) {
                return 0;
            }
            for (i = 0; i < n; i++) {
                e = found[i];
                r = IdTables_GetRef((RefHolder*)e);
                if (r == NULL) {
                    return 0;
                }
                route = &l->routes[r->unk2];
                seg = &l->segs[route->seg + r->unk4];
                if (e->unk6 > 0) {
                    k = seg->first;
                    if (r->kind <= 0) {
                        k = k - 1 + seg->count;
                    }
                    node = &l->nodes[k];
                    dirs[i] = r->kind;
                } else {
                    k = seg->first;
                    if (r->kind > 0) {
                        k = k - 1 + seg->count;
                    }
                    node = &l->nodes[k];
                    dirs[i] = -r->kind;
                }
                at[i].unk14 = 0;
                at[i].unk10 = 0;
                at[i].list = l;
                at[i].route = route;
                at[i].seg = seg;
                at[i].node = node;
                at[i].grp = g;
                at[i].item = e;
            }
        }
    }
    return n;
}
