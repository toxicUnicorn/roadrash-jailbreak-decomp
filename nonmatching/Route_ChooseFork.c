void Obj_SwitchToNearerSeg(Unk36614* p);

#define SIGN5(x) ((x) > 0 ? 5 : -5)

// Transition of racer p between route sections at a fork: among the bounds of the route node (Ent104) takes the one
// nearest to position 0xB8 (approximate distance in the xz plane), and if p is already past it (the dot product with
// the bound's normal is less than -0x83), moves at = p+0x148 onto the route beyond the bound: the first or last node of
// the section.
// Resets the direction of travel 0x16C to ±5 if the value of the section's field 6 has changed
// Перехід гонщика p між ділянками маршруту на розвилці: серед меж вузла маршруту (Ent104) бере найближчу до позиції
// 0xB8 (наближена відстань у площині xz), і якщо p уже за нею (скалярний добуток з нормаллю межі менший за -0x83),
// переводить at = p+0x148 на маршрут за межею: перший або останній вузол ділянки.
// Напрям руху 0x16C скидає до ±5, якщо значення поля 6 ділянки змінилося
void Route_ChooseFork(Unk36614* p) {
    RouteAt* at = (RouteAt*)&p->unk148;
    u16 tag = p->unk150->unk6;
    s32 mask;
    s32 x;

    if (*(u16*)((u8*)p + 0x16A) == 0) {
        Obj_SwitchToNearerSeg(p);
    } else {
        RouteEnt* r = at->route;
        Ent20List* list = at->list;

        if (r->hi == 1 && *(s16*)r == 0) {
            Ent104* b = TrkLinks_Get(list->unk0);
            Ent24* e;
            Ent24* best;
            s32 bestDist;
            s32 i;
            s32 d[3];
            s32 bd[3];
            s32* pos = (s32*)p->unkB8;

            if (b == NULL) {
                return;
            }
            bestDist = 0xFFFF0000;
            best = NULL;
            for (i = 0, e = b->ents; i < b->count; i++, e++) {
                s32 dist;

                d[0] = *(s32*)p->unkB8 - e->pt[0];
                d[1] = *(s32*)(p->unkB8 + 4) - e->pt[1];
                d[2] = *(s32*)(p->unkB8 + 8) - e->pt[2];
                if (ABS(d[0]) > 0x5A8000 || ABS(d[2]) > 0x5A8000) {
                    dist = 0x7FFF0000;
                } else {
                    s32 dx = *(s32*)p->unkB8 - e->pt[0];
                    s32 dz = pos[2] - e->pt[2];
                    s32 mn;

                    dx = ABS(dx);
                    dz = ABS(dz);
                    mn = dz;

                    if (dx < dz) {
                        mn = dx;
                    }
                    dist = dx + dz - mn / 2;
                }
                if (bestDist == 0xFFFF0000 || dist < bestDist) {
                    best = e;
                    bestDist = dist;
                    bd[0] = d[0];
                    bd[1] = d[1];
                    bd[2] = d[2];
                }
            }
            if (best == NULL) {
                return;
            }
            if (Fix_MulInl(bd[0], best->n[0] << 4) + Fix_MulInl(bd[1], best->n[1] << 4) +
                    Fix_MulInl(bd[2], best->n[2] << 4) < -0x83) {
                RouteEnt* nr = (RouteEnt*)RouteList_FindRoute((Ent32Holder*)list, best->id);
                RouteSeg* seg;
                RouteNode* node;

                if (nr == NULL) {
                    return;
                }
                seg = &list->segs[nr->seg];
                i = seg->first;
                if (best->unk2 <= 0) {
                    i = i - 1 + seg->count;
                }
                node = list->nodes + i;
                RouteNode_Project((s32*)p->unkB8, node, &at->unk10, &at->unk14);
                at->route = nr;
                at->seg = seg;
                at->node = node;
                at->grp = NULL;
                at->item = NULL;
            }
        }
    }
    mask = 0;
    if (p->unk150->unk6 == (s16)tag) {
        mask = -1;
    }
    x = *(s32*)((u8*)p + 0x16C);
    *(s32*)((u8*)p + 0x16C) = SIGN5(x) + (mask & (x - SIGN5(x)));
}
