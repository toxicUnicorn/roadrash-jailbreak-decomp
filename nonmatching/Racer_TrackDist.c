int abs(int x);

// The racer's distance along the track (>> 4, at least 0): within section l (key >> 16 == 1) counts from its start via
// TrkData_FindAtPos/Route_AdvanceTo, near the D_800D6170.finish mark — |lim - pos|, otherwise by the direction entry
// and the offset of the next section
// Відстань гонщика вздовж траси (>> 4, не менше 0): у межах ділянки l (key >> 16 == 1) рахує від її початку через
// TrkData_FindAtPos/Route_AdvanceTo, біля позначки D_800D6170.finish — |lim - pos|, інакше за записом напрямку й
// зміщенням наступної ділянки
s32 Racer_TrackDist(RacerSub* p) {
    RoutePos* r = &p->route;
    Ent120* l = p->unk100;
    u32 key;
    u32 hi;
    s32 d;
    s32 x;
    s32 val;
    RouteSeg* seg;
    RouteAt at;
    RouteNode* n;
    RaceMark* q;
    TrackDirEnt* e;
    s32 nx;

    if (D_800D6170.count == -1) {
        return 0;
    }
    if (l == NULL) {
        return p->route.pos;
    }
    key = p->route.key;
    hi = key >> 16;
    if (hi == 1) {
        l = Route_FindLinked(l, key & 0xFFFF);
        if (l == NULL) {
            goto def;
        }
        d = l->unk4;
        if (l->count > 0) {
            seg = (RouteSeg*)TrkData_FindAtPos((Unk3BD2C*)&p->at, l->unk8, l->ids[0], &val);
            if (seg != NULL) {
                if (seg == p->at.seg) {
                    x = p->route.pos;
                } else {
                    at.list = p->at.list;
                    at.route = p->at.route;
                    at.seg = seg;
                    at.node = &p->at.list->nodes[seg->first];
                    at.grp = NULL;
                    at.item = NULL;
                    at.unk14 = 0;
                    at.unk10 = 0;
                    n = Route_AdvanceTo(p, &at, (s32*)&p->pt);
                    x = n->start + Plane_SignedDist((u8*)&p->pt, (u8*)n->r1, (u8*)n->org);
                }
                if (val > 0) {
                    d = d - l->unk8 + ((seg->unkC - x) >> 4);
                } else {
                    d = d - l->unk8 + (x >> 4);
                }
            }
        }
    } else {
        q = D_800D6170.finish;
        if ((q->seg == l->id || q->seg == -1) && hi == 0 && (key & 0xFFFF) == q->id) {
            if ((q->dir > 0 && r->pos >= q->pos) || (q->dir < 0 && r->pos <= q->pos)) {
                d = 0;
            } else {
                d = ABS(-r->pos + D_800D6170.finish->pos) >> 4;
            }
        } else {
            e = Route_FindDir(l, (u16)r->key);
            if (e == NULL) {
                goto def;
            }
            if (e->dir > 0) {
                d = (e->unk8 - r->pos) >> 4;
                nx = e->unkE;
            } else {
                d = r->pos >> 4;
                nx = e->unkC;
            }
            if (nx != -1) {
                l = Route_FindLinked(l, nx);
                if (l != NULL) {
                    d += l->unk4;
                }
            }
        }
    }
    goto end;
def:
    d = p->route.pos >> 4;
end:
    if (d < 0) {
        d = 0;
    }
    return d;
}
