#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "inline_c.h"
#include "trkload.h"

// Variants of the next position (Route_StepFwd / Route_StepBack)
// Варіанти наступного положення (Route_StepFwd / Route_StepBack)
typedef struct {
    /* 0x00 */ RouteAt at[3];
} RouteNext;

s32 Route_StepFwd(RacerSub* o, RouteAt* at, RouteNext* nx, s32* x, s32 mode);

RouteNode* Route_ChooseBranch(RacerSub* o, RouteNext* nx, s32* x, s32 k, RouteAt* at, s32* dir);
s32 Route_StepBack(RacerSub* o, RouteAt* at, RouteNext* nx, s32* x, s32 mode);
s32 gPlayerAtRouteEnd; // the player has reached the end of the route (Route_AdvanceTo) / гравець дійшов до кінця маршруту (Route_AdvanceTo)

// Advances position at of racer o to point pos: from the sign of the projection of pos onto the current node walks the
// nodes (at a section edge — Route_StepFwd / Route_StepBack and Route_ChooseBranch) until the projection changes sign
// or stops changing noticeably (≤ 0x82). Returns the node at which at stopped
// Просуває положення at гонщика o до точки pos: від знака проєкції pos на поточний вузол іде по вузлах (на краю ділянки
// — Route_StepFwd / Route_StepBack і Route_ChooseBranch), доки проєкція не змінить знак або не перестане помітно
// змінюватися (≤ 0x82). Повертає вузол, на якому зупинилося at
RouteNode* Route_AdvanceTo(RacerSub* o, RouteAt* at, s32* pos) {
    RouteAt cur;
    RouteNext nx;
    s32 x[4];
    s32 dir = 0;
    RouteNode* node;
    RouteNode* p;
    s32 d;
    s32 s;
    s32 prev;
    s32 diff;

    nx.at[0].item = NULL;
    cur.list = NULL;
    cur.seg = at->seg;
    cur.node = at->node;
    node = at->node;
    d = Dot_RelInl(node->r1, pos, node->org);
    prev = 0;
    if (d != 0) {
        if (d <= 0) {
            dir = -1;
        } else {
            dir = 1;
        }
        x[0] = dir;
        s = dir;
        p = node;
        if (cur.node->idx != 0 && cur.node->idx != cur.seg->count - 1) {
            p += s;
            cur.node = p;
        } else {
            if (cur.list == NULL) { // cur is not yet fully copied from at / cur ще не скопійовано з at повністю
                Mem_Copy32(&cur, at, 0x20);
                cur.node = p;
            }
            p = Route_ChooseBranch(o, &nx, x, (dir > 0 ? Route_StepFwd : Route_StepBack)(o, &cur, &nx, x, 3), &cur, &dir);
        }
        d = RouteNode_ProjFromEdge(s, dir, p, pos);
        do {
            if (!((dir > 0 && d >= 0) || (dir < 0 && d < 0))) {
                break;
            }
            if (at->seg == cur.seg) {
                at->node = cur.node;
            } else {
                Mem_Copy32(at, &cur, 0x20);
            }
            node = at->node;
            if ((o->trk.flags & 0x80) && node->mark != 0) {
                Racer* r = &gRacerTbl[o->id]; // o->unk0 here is the racer index (type 0) / o->unk0 тут — індекс гонщика (тип 0)

                r->markNode = node;
            }
            s = dir;
            if (cur.node->idx != 0 && cur.node->idx != cur.seg->count - 1) {
                p += s;
                cur.node = p;
            } else {
                if (cur.list == NULL) {
                    Mem_Copy32(&cur, at, 0x20);
                    cur.node = p;
                }
                if (Route_IsEndInDir(&cur, dir) != 0) {
                    if (o->id < gGameState->numPlayers) {
                        gPlayerAtRouteEnd = 1;
                    }
                    break;
                }
                p = Route_ChooseBranch(o, &nx, x, (dir > 0 ? Route_StepFwd : Route_StepBack)(o, &cur, &nx, x, 3), &cur, &dir);
            }
            d = RouteNode_ProjFromEdge(s, dir, p, pos);
            diff = d - prev;
            prev = d;
        } while (ABS(diff) > 0x82); // the projection barely changes (0x82 ≈ 0.002 in 16.16) / проєкція майже не змінюється (0x82 ≈ 0.002 у 16.16)
        if (s < 0 && dir < 0 && d > 0 && d < cur.node->len) {
            if (at->seg == cur.seg) {
                at->node = cur.node;
            } else {
                Mem_Copy32(at, &cur, 0x20);
            }
            node = at->node;
            if ((o->trk.flags & 0x80) && node->mark != 0) {
                Racer* r = &gRacerTbl[o->id];

                r->markNode = node;
            }
        }
    }
    o->trk.flags &= ~0x80;
    return node;
}

// If seg->unk6 changed after Route_AdvanceTo, route.dir is reset to ±5 (the sign is kept)
// Якщо після Route_AdvanceTo змінилося seg->unk6, route.dir скидається до ±5 (знак зберігається)
void Obj_SyncRoute(RouteMover* p) {
    s16 old = p->seg->unk6;
    RouteNode* lim = p->node;
    RouteNode* r = Route_AdvanceTo((RacerSub*)&p->id, (RouteAt*)&p->unk148, (s32*)p->pos);
    s32 v = p->route.dir;
    s32 mask = p->seg->unk6 == old ? -1 : 0;
    s32 sign = -5;
    s32 d;

    if (v > 0) {
        sign = 5;
    }
    d = p->route.dir > 0 ? p->route.dir - 5 : p->route.dir + 5;
    p->route.dir = sign + (mask & d);
    RouteNode_Project((s32*)p->pos, r, &p->side, &p->unk15C);
    RoutePos_FromAt(p->moveDir, (RouteAt*)&p->unk148, &p->route);
    if (r == lim) {
        p->flags &= ~0x40;
    } else {
        p->flags |= 0x40;
    }
}

// Movement step of racer r. The predicted point unkF4 lies ahead along baseRot[2]: from r->x by halfLength if bits
// 0x600 of unk238 are set, otherwise from basePos by twice that step. Route_AdvanceTo moves the route position to that
// point and the resulting node goes into routeEnt. Then positions the linked object m (r->partner), offset from r along
// baseRot[0] (from r->x, or from basePos moved one step ahead), and updates m's route
// Крок руху гонщика r. Прогнозна точка unkF4 лежить попереду вздовж baseRot[2]: від r->x на halfLength, якщо
// встановлено біти 0x600 unk238, інакше від basePos на подвоєний крок. Route_AdvanceTo переводить положення на маршруті
// до цієї точки, а отриманий вузол іде в routeEnt. Далі ставить пов'язаний об'єкт m (r->partner) зі зміщенням від r
// уздовж baseRot[0] (від r->x або від basePos, просунутого на крок уперед) й оновлює маршрут m
void Racer_StepMove(Racer* r) {
    RouteAt at;
    s32 fl;
    Racer* m;

    at.list = (RouteList*)r->at.list;
    at.route = (RouteEnt*)r->at.route;
    at.seg = (RouteSeg*)r->at.seg;
    at.node = (RouteNode*)r->at.node;
    at.grp = NULL;
    at.item = NULL;
    at.side = 0;
    at.along = 0;
    fl = (r->u238.flags & 0x600) != 0;
    if (fl) {
        Vec_AddScaledInl(r->baseRot[2], r->halfLength, &r->x, r->nextPos);
    } else {
        Vec_AddScaledInl(r->baseRot[2], r->halfLength * 2, r->basePos, r->nextPos);
    }
    Route_AdvanceTo((RacerSub*)&r->id, &at, r->nextPos);
    r->groundNode = (s32)at.node;
    if (r->partner != NULL && r->listNext != 0) {
        m = r->partner;
        if (fl) {
            Vec3_AddScaledS(&r->x, r->baseRot[0], r->halfWidth + m->halfWidth, &m->x);
        } else {
            Vec3_AddScaledS(r->basePos, r->baseRot[2], r->halfLength, m->basePos);
            Vec3_AddScaledS(m->basePos, r->baseRot[0], r->halfWidth + m->halfWidth, &m->x);
        }
        if (r->input & 0x08000000) {
            ((RouteMover*)m)->flags &= ~0x20;
        } else {
            Route_ChooseFork((RouteMover*)m);
            ((RouteMover*)m)->flags |= 0x20;
        }
        Obj_SyncRoute((RouteMover*)m);
    }
}

// Updates the flags of all objects in the scratchpad
// Оновлює прапорці всіх об'єктів у scratchpad
void Obj_UpdateRouteFlags(void) {
    RouteMover* P32* pp;
    RouteMover* o;

    for (pp = (RouteMover* P32*)0x1F800004; o = *pp, pp < *(RouteMover* P32* P32*)0x1F800000; pp++) {
        if (o->markNode != NULL) {
            o->flags &= ~0x80;
            o->rideFlags &= ~0x4000000;
        } else {
            o->flags |= 0x80;
            o->rideFlags |= 0x4000000;
        }
        if (o->input & 0x8000000) {
            o->flags &= ~0x20;
        } else {
            Route_ChooseFork(o);
            o->flags |= 0x20;
        }
        Obj_SyncRoute(o);
        if (o->rideFlags & 0x40000) {
            o->route.dir = o->unk340->unkC0;
        }
        Racer_StepMove((Racer*)o);
    }
}

// Moves the object along the route: position, sections, distance, shade. Returns bit 6 of flags
// Просуває об'єкт маршрутом: позиція, ділянки, відстань, тінь. Повертає біт 6 прапорців
s32 Obj_StepRoute(RouteMover* p) {
    Obj_SyncRoute(p);
    if ((p->id >> 5) == 0) {
        Racer_StepMove((Racer*)p);
    }
    RouteObj_Step((RouteObj*)p);
    Obj_SetRouteEnt((RouteEntObj*)&p->id, 1, 0);
    p->trackDist = Racer_TrackDist((RacerSub*)&p->id);
    Obj_UpdateShade((ShadeObj*)p);
    return (p->flags >> 6) & 1;
}

// Obj_StepRoute; if on is set, first chooses the way at a fork
// Obj_StepRoute; якщо on не 0, спершу вибирає шлях на розвилці
s32 Obj_StepRouteFork(RouteMover* p, s32 on) {
    if (on) {
        Route_ChooseFork(p);
        p->flags |= 0x20;
    } else {
        p->flags &= ~0x20;
    }
    return Obj_StepRoute(p);
}

// Shifts position at by dist along the route: finds the section node by the marks (50 units each); outside the route
// sets the first or the last node
// Зсуває положення at на dist уздовж маршруту: знаходить вузол ділянки за позначками (по 50 одиниць); за межами
// маршруту ставить перший або останній вузол
RouteNode* RouteAt_MoveBy(RouteAt* at, s32 dist) {
    RouteNode* r = NULL;
    RouteSeg* seg;
    RouteList* l;
    RouteEnt* route;
    RouteNode* last;
    struct RouteMark* marks;
    struct RouteMark* m;
    s32 nm;
    s32 pos;
    s32 s;
    s32 k;
    s32 n;
    s32 d;

    if (at == NULL) {
        return r;
    }
    seg = at->seg;
    l = at->list;
    route = at->route;
    marks = l->marks;
    last = &l->nodes[seg->first + seg->count - 1];
    pos = at->node->start;
    nm = l->numMarks;
    s = -1;
    if (dist > 0) {
        s = 1;
    }
    if (s > 0) {
        d = pos + dist;
    } else {
        d = pos - dist;
    }
    if (route->hi == 0 && nm > 0 && marks != NULL) {
        if ((d >> 16) >= (route->start >> 16) && ((s16*)&route->len)[1] >= (d >> 16)) {
            k = ((d - route->start) >> 16) / 50 - 1;
            n = seg->numMarks - 1;
            if (n < k) {
                k = n;
            }
            if (k >= 0) {
                m = &marks[seg->firstMark + k];
                r = &l->nodes[seg->first + m->node];
            } else {
                r = &l->nodes[seg->first];
            }
            while (r->idx < seg->count && r->len < d - r->start) {
                r++;
            }
            if (last >= r) {
                at->node = r;
                at->along = d - r->start;
            } else {
                at->node = last;
                at->along = last->len;
            }
        } else if ((d >> 16) >= ((s16*)&route->len)[1]) {
            at->node = last;
            at->along = last->len;
        } else {
            r = &l->nodes[seg->first];
            at->along = 0;
            at->node = r;
        }
    }
    return r;
}

// Shifts at by distance d along the route (direction — o->0xC0 or the sign of d): walks the section nodes, at the
// section edge looks for the next one (Route_StepFwd / Route_StepBack and Route_ChooseBranch); at->unk14 holds the
// offset within the node.
// Returns the current node
// Зсуває at на відстань d уздовж маршруту (напрям — o->0xC0 або знак d): переходить по вузлах ділянки, на краю ділянки
// шукає наступну (Route_StepFwd / Route_StepBack і Route_ChooseBranch); у at->unk14 — відступ у вузлі. Повертає
// поточний вузол
RouteNode* Route_AdvanceBy(void* o, RouteAt* at, s32 d) {
    RouteNext nx;
    s32 x[4];
    s32 dir;
    s32 rem = 0;
    RouteNode* node;
    s32 left;
    s32 len;
    s32 (*cb)(RacerSub*, RouteAt*, RouteNext*, s32*, s32);

    if (at == NULL) {
        return NULL;
    }
    nx.at[0].item = NULL;
    node = at->node;
    if (d == 0) {
        return node;
    }
    if (o != NULL) {
        dir = *(s32*)((u8*)o + 0xC0);
    } else {
        dir = d > 0 ? 1 : -1;
    }
    if (dir > 0) {
        left = node->len - at->along;
    } else {
        left = at->along;
    }
    d = ABS(d);
    x[0] = dir;
    if (left < d) {
        if (at->node->idx != 0 && at->node->idx != at->seg->count - 1) {
            if (dir > 0) {
                at->node = ++node;
            } else {
                at->node = --node;
            }
        } else {
            cb = dir > 0 ? Route_StepFwd : Route_StepBack;
            node = Route_ChooseBranch(o, &nx, x, cb(o, at, &nx, x, 3), at, &dir);
        }
        while (left < d) {
            len = node->len;
            if (len >= d - left) {
                rem = d - left;
                if (dir <= 0) {
                    rem = len - rem;
                }
                left = d;
            } else {
                left += len;
                if (at->node->idx != 0 && at->node->idx != at->seg->count - 1) {
                    at->node = dir > 0 ? ++node : --node;
                } else {
                    if (Route_IsEndInDir(at, dir) != 0) {
                        break;
                    }
                    cb = dir > 0 ? Route_StepFwd : Route_StepBack;
                    node = Route_ChooseBranch(o, &nx, x, cb(o, at, &nx, x, 3), at, &dir);
                }
            }
        }
    } else {
        rem = at->along;
        if (dir <= 0) {
            rem -= d;
        } else {
            rem += d;
        }
    }
    at->along = rem;
    return node;
}

RouteList* RouteGrp_FwdRoutes(RacerSub* unused, RouteList* l, s32 x);

// First (dir >= 0) or last node of seg
// Перший (dir >= 0) чи останній вузол seg
static inline s32 RouteSeg_EdgeIdx(RouteSeg* seg, s32 dir) {
    s32 i = seg->first;

    if (dir >= 0) {
        return i;
    }
    i--;
    return i + seg->count;
}

// Node of section seg where the movement in direction dir begins: the first one, or the last one when dir < 0
// Вузол ділянки seg, з якого починається рух у напрямку dir: перший або, коли dir < 0, останній
static inline RouteNode* RouteSeg_EdgeNode(RouteNode* nodes, RouteSeg* seg, s32 dir) {
    return &nodes[RouteSeg_EdgeIdx(seg, dir)];
}

// The same for a fork element f: its kind is the direction
// Те саме для елемента розгалуження f: напрямок — його kind
static inline RouteNode* RouteSeg_EntryNodeFwd(RouteList* l, RouteSeg* seg, RouteGroup* f) {
    s32 i = seg->first;
    RouteNode* nodes = l->nodes;

    if (f->kind > 0) {
        return &nodes[i];
    }
    i--;
    i += seg->count;
    return &nodes[i];
}

// The same for the opposite direction
// Те саме для протилежного напрямку
static inline RouteNode* RouteSeg_EntryNodeBack(RouteList* l, RouteSeg* seg, RouteGroup* f) {
    s32 i = seg->first;
    RouteNode* nodes = l->nodes;

    if (f->kind <= 0) {
        return &nodes[i];
    }
    i--;
    i += seg->count;
    return &nodes[i];
}

// Link id of element ref on the side that f leads to
// id зв'язку елемента ref з того боку, куди веде f
static inline s32 Ent12_FwdId(RouteGroup* ref, RouteGroup* f) {
    s32 id = ref->kind;

    if (f->kind > 0) {
        id = ref->unkA;
    }
    return id;
}

// The same for the opposite side
// Те саме для протилежного боку
static inline s32 Ent12_BackId(RouteGroup* ref, RouteGroup* f) {
    s32 id = ref->unkA;

    if (f->kind > 0) {
        id = ref->kind;
    }
    return id;
}

// The next position after at in the direction of movement (dir > 0): the next node of the section; otherwise the
// section that the track file leads to (RouteGrp_FwdRoutes), an TrkLinks node boundary or a fork (up to mode variants
// via IdTables). Writes the variants into nx (x — directions), returns their count
// Наступне положення за at у напрямку руху (dir > 0): наступний вузол ділянки; інакше ділянка, на яку веде файл траси
// (RouteGrp_FwdRoutes), межа вузла TrkLinks або розгалуження (до mode варіантів за IdTables). Варіанти пише в nx (x —
// напрямки), повертає їх кількість
s32 Route_StepFwd(RacerSub* o, RouteAt* at, RouteNext* nx, s32* x, s32 mode) {
    RouteList* l = at->list;
    RouteEnt* r = at->route;
    RouteNode* node = NULL;
    s32 n = 0;
    RouteSeg* seg = at->seg;
    RouteGroup* ref = at->item;
    RouteNode* orig = at->node;
    s32 st = 0;
    RouteList* old;
    TrkLinks* t;
    TrkLink* lk;
    RouteGroup* g;
    RouteGroup* f;
    RouteAt* d;
    RouteGroup* P32 buf[4];
    s32 cnt;
    s32 i;
    s32 k;

    if (orig->idx < seg->count - 1) {
        r = NULL;
        node = orig + 1;
        st = 1;
    } else if (old = l, l->keyType == 0) {
        l = RouteGrp_FwdRoutes(o, l, -1);
        if (l != NULL) {
            r = l->keyType == 0 ? l->routes : (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, old->forkId);
            if (r != NULL) {
                st = 1;
            }
        }
    } else {
        t = TrkLinks_Get(l->blockId);
        if (t != NULL) {
            if (l->isFork == 1) {
                lk = TrkLinks_FindRoute(t, r->lo);
                if (lk != NULL) {
                    l = RouteGrp_FwdRoutes(o, l, r->lo);
                    if (l != NULL) {
                        r = l->keyType == 0 ? l->routes : (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, lk->id);
                        if (r != NULL) {
                            st = 1;
                        }
                    }
                }
            } else if (r->hi == 0) {
                lk = TrkLinks_FindRoute(t, r->lo);
                if (lk != NULL) {
                    if (lk->dir > 0) {
                        l = RouteGrp_FwdRoutes(o, l, r->lo);
                        r = NULL;
                        if (l != NULL) {
                            r = (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, lk->id);
                        }
                        if (r != NULL) {
                            st = 1;
                        }
                    } else {
                        g = IdTables_FindInList(l->blockId);
                        if (g != NULL) {
                            cnt = IdTables_CollectKind((ItemGroup*)g, lk->id, buf, mode);
                            if (cnt > 0 && cnt < mode) {
                                for (i = 0; i < cnt; i++) {
                                    ref = buf[i];
                                    f = IdTables_GetRef((RefHolder*)ref);
                                    if (f != NULL) {
                                        r = &l->routes[f->ref];
                                        seg = &l->segs[r->seg + f->segOfs];
                                        if (ref->dir > 0) {
                                            node = RouteSeg_EntryNodeFwd(l, seg, f);
                                            x[n] = f->kind;
                                        } else {
                                            node = RouteSeg_EntryNodeBack(l, seg, f);
                                            x[n] = -f->kind;
                                        }
                                        d = &nx->at[n];
                                        d->along = at->along;
                                        d->side = at->side;
                                        d->list = l;
                                        d->route = r;
                                        d->seg = seg;
                                        d->node = node;
                                        d->grp = g;
                                        d->item = ref;
                                        n++;
                                        st = 1;
                                    }
                                }
                            }
                        }
                    }
                }
            } else if (ref != NULL) {
                f = IdTables_GetRef((RefHolder*)ref);
                if (f != NULL) {
                    k = ref->dir > 0 ? Ent12_FwdId(ref, f) : Ent12_BackId(ref, f);
                    r = NULL;
                    lk = TrkLinks_FindRoute(t, k);
                    if (lk != NULL) {
                        r = (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, lk->id);
                    }
                    if (r != NULL) {
                        seg = &l->segs[r->seg];
                        node = RouteSeg_EdgeNode(l->nodes, seg, lk->dir);
                        *x = lk->dir;
                        st = 2;
                    }
                }
            }
        }
    }
    if (st != 0) {
        if (n == 0) {
            n = 1;
            d = &nx->at[0];
            if (r == NULL && (seg == at->seg || node == orig)) {
                d->seg = at->seg;
                d->node = node;
            } else {
                if (st != 2) {
                    seg = &l->segs[r->seg];
                    node = RouteSeg_EdgeNode(l->nodes, seg, 1);
                    *x = 1;
                }
                d->along = at->along;
                d->side = at->side;
                d->list = l;
                d->route = r;
                d->seg = seg;
                d->node = node;
                d->grp = NULL;
                d->item = NULL;
            }
        }
    } else {
        d = &nx->at[n];
        d->seg = at->seg;
        d->node = at->node;
        n++;
    }
    return n;
}

RouteList* RouteGrp_BackRoutes(s32 unused, s32* idp, s32 x);

// First (dir > 0) or last node of seg
// Перший (dir > 0) чи останній вузол seg
static inline s32 RouteSeg_EdgeIdxBack(RouteSeg* seg, s32 dir) {
    s32 i = seg->first;

    if (dir > 0) {
        return i;
    }
    i--;
    return i + seg->count;
}

// RouteSeg_EdgeNode for moving backwards: the last node for dir == 0 too
// RouteSeg_EdgeNode для руху назад: останній вузол і тоді, коли dir == 0
static inline RouteNode* RouteSeg_EdgeNodeBack(RouteNode* nodes, RouteSeg* seg, s32 dir) {
    return &nodes[RouteSeg_EdgeIdxBack(seg, dir)];
}

// Mirror of Route_StepFwd for moving backwards (dir < 0): the previous node of the section; otherwise the section that
// the track file leads to (RouteGrp_BackRoutes), an TrkLinks node boundary or a fork (up to mode variants via
// IdTables). Writes the variants into nx (x — directions), returns their count
// Дзеркало Route_StepFwd для руху назад (dir < 0): попередній вузол ділянки; інакше ділянка, на яку веде файл траси
// (RouteGrp_BackRoutes), межа вузла TrkLinks або розгалуження (до mode варіантів за IdTables). Варіанти пише в nx (x —
// напрямки), повертає їх кількість
s32 Route_StepBack(RacerSub* o, RouteAt* at, RouteNext* nx, s32* x, s32 mode) {
    RouteList* l = at->list;
    RouteEnt* r = at->route;
    RouteNode* node = NULL;
    s32 n = 0;
    TrkLink* lk = (TrkLink*)-1; // also holds the link id until the search below / також тримає id зв'язку до пошуку нижче
    s32 st = 0;
    RouteSeg* seg = at->seg;
    RouteNode* orig = at->node;
    RouteGroup* ref = at->item;
    RouteList* old;
    TrkLinks* t;
    RouteGroup* g;
    RouteGroup* f;
    RouteAt* d;
    RouteGroup* P32 buf[4];
    s32 cnt;
    s32 i;

    if (orig->idx != 0) {
        node = orig;
        node--;
        r = NULL;
        st = 1;
    } else if (old = l, l->keyType == 0) {
        l = RouteGrp_BackRoutes((s32)o, &l->blockId, -1);
        if (l != NULL) {
            r = l->keyType == 0 ? l->routes : (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, old->forkId);
            if (r != NULL) {
                st = 1;
            }
        }
    } else {
        t = TrkLinks_Get(l->blockId);
        if (t != NULL) {
            if (l->isFork == 1) {
                lk = TrkLinks_FindRoute(t, r->lo);
                if (lk != NULL) {
                    l = RouteGrp_BackRoutes((s32)o, &l->blockId, r->lo);
                }
                if (l != NULL && lk != NULL) {
                    r = l->keyType == 0 ? l->routes : (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, lk->id);
                    if (r != NULL) {
                        st = 1;
                    }
                }
            } else if (r->hi == 0) {
                lk = TrkLinks_FindRoute(t, r->lo);
                if (lk != NULL) {
                    if (lk->dir > 0) {
                        g = IdTables_FindInList(l->blockId);
                        if (g != NULL) {
                            cnt = IdTables_CollectKind((ItemGroup*)g, lk->id, buf, mode);
                            if (cnt > 0 && cnt < mode) {
                                for (i = 0; i < cnt; i++) {
                                    ref = buf[i];
                                    f = IdTables_GetRef((RefHolder*)ref);
                                    if (f != NULL) {
                                        r = &l->routes[f->ref];
                                        seg = &l->segs[r->seg + f->segOfs];
                                        if (ref->dir > 0) {
                                            node = RouteSeg_EntryNodeFwd(l, seg, f);
                                            x[n] = f->kind;
                                        } else {
                                            node = RouteSeg_EntryNodeBack(l, seg, f);
                                            x[n] = -f->kind;
                                        }
                                        d = &nx->at[n];
                                        d->along = at->along;
                                        d->side = at->side;
                                        d->list = l;
                                        d->route = r;
                                        d->seg = seg;
                                        d->node = node;
                                        d->grp = g;
                                        d->item = ref;
                                        n++;
                                        st = 1;
                                    }
                                }
                            }
                        }
                    } else {
                        l = RouteGrp_BackRoutes((s32)o, &l->blockId, r->lo);
                        r = NULL;
                        if (l != NULL) {
                            r = (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, lk->id);
                        }
                        if (r != NULL) {
                            st = 1;
                        }
                    }
                }
            } else {
                if (ref != NULL) {
                    f = IdTables_GetRef((RefHolder*)ref);
                    if (ref->dir > 0) {
                        lk = (TrkLink*)(ref->unkA);
                        if (f->kind > 0) {
                            lk = (TrkLink*)(ref->kind);
                        }
                    } else {
                        lk = (TrkLink*)(ref->kind);
                        if (f->kind > 0) {
                            lk = (TrkLink*)(ref->unkA);
                        }
                    }
                }
                r = NULL;
                lk = TrkLinks_FindRoute(t, (s32)lk);
                if (lk != NULL) {
                    r = (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, lk->id);
                }
                if (r != NULL) {
                    seg = &l->segs[r->seg];
                    node = RouteSeg_EdgeNodeBack(l->nodes, seg, lk->dir);
                    *x = lk->dir;
                    st = 2;
                }
            }
        }
    }
    if (st != 0) {
        if (n == 0) {
            n = 1;
            d = &nx->at[0];
            if (r == NULL && (seg == at->seg || node == orig)) {
                d->seg = at->seg;
                d->node = node;
            } else {
                if (st != 2) {
                    seg = &l->segs[r->seg];
                    node = &l->nodes[seg->first + seg->count - 1];
                    *x = -1;
                }
                d->along = at->along;
                d->side = at->side;
                d->list = l;
                d->route = r;
                d->seg = seg;
                d->node = node;
                d->grp = NULL;
                d->item = NULL;
            }
        }
    } else {
        d = &nx->at[n];
        d->seg = at->seg;
        d->node = at->node;
        n++;
    }
    return n;
}

s32 Fix_Mul64(s32 a, s32 b);
s32 Vec3S_Normalize(s16* v); // normalizes an s16 vector (4.12) in place, returns the squared length before normalization / нормує вектор s16 (4.12) на місці, повертає квадрат довжини до нормування

// Route direction at a point at distance b from the node (corrected for slope c): interpolates between the directions
// of the current and the next node, the result is in out; returns 1, or 0 at the end of the route
// Напрямок маршруту в точці на відстані b від вузла (із поправкою на нахил c): інтерполює між напрямками поточного й
// наступного вузла, результат у out; повертає 1 або 0 наприкінці маршруту
s32 Route_DirAt(void* o, s32 b, s32 c, RouteAt* at, s16* out) {
    RouteAt t;
    RouteNext nx;
    s32 x[4];
    RouteNode* node;
    s32 len;
    s32 k;

    nx.at[0].item = NULL;
    node = at->node;
    if ((node->idx == 0 || node->idx == at->seg->count - 1) && Route_IsEndInDir(at, 1) != 0) {
        return 0;
    }
    Mem_Copy32(&t, at, 0x20);
    if (Route_StepFwd(RACER_SUB(o), &t, &nx, x, 3) == 0) {
        goto fail;
    }
    k = node->len - Fix_Mul64(c, Trig_Tan(node->ang));
    k = FIX_DIV_SIGNED(b, k);
    k = CLAMP0(k, 0x10000);
    Vec3S_CombineToS(node->dir, nx.at[0].node->dir, out, 0x10000 - k, k);
    Vec3S_Normalize(out);
    return 1;
fail:
    return 0;
}

// Quadratic B-spline point: the sum of points p, q, r with weights a, b, c
// Точка квадратичного B-сплайна: сума точок p, q, r з вагами a, b, c
#define SPLINE_POINT(out, a, p, b, q, c, r) do { \
    (out)[0] = Fix_Mul64(a, (p)[0]) + Fix_Mul64(b, (q)[0]) + Fix_Mul64(c, (r)[0]); \
    (out)[1] = Fix_Mul64(a, (p)[1]) + Fix_Mul64(b, (q)[1]) + Fix_Mul64(c, (r)[1]); \
    (out)[2] = Fix_Mul64(a, (p)[2]) + Fix_Mul64(b, (q)[2]) + Fix_Mul64(c, (r)[2]); \
} while (0)

// A point on the route at distance dist from position at (offset ofs within the node, direction dir), smoothed by a
// quadratic B-spline through the midpoints of neighbouring nodes (shifted sideways by the node's unk26/unk27).
// Near the end of the route (Route_IsEndInDir) — simply a point on the node axis. The result is in out; the final
// position is copied into res (if not NULL). Restores the node of at at the end
// Точка на маршруті на відстані dist від положення at (відступ ofs у вузлі, напрям dir), згладжена квадратичним
// B-сплайном за серединами сусідніх вузлів (зсунутими вбік на unk26/unk27 вузла).
// Біля кінця маршруту (Route_IsEndInDir) — просто точка на осі вузла. Результат у out; кінцеве положення копіює в res
// (якщо не NULL). Вузол at наприкінці відновлює
// FIX_DIV_SIGNED(0, len) inside `if (len > 0)` is needed so that the second len > 0 check stays (the original checks it
// again after len = 0).
// FIX_DIV_SIGNED(0, len) усередині `if (len > 0)` потрібен, щоб друга перевірка len > 0 лишилася (оригінал перевіряє її
// повторно після len = 0).
void Route_PointAhead(void* o, s32 dist, s32 ofs, s32 dir, RouteAt* at, s32* out, RouteAt* res) {
    s32 p0[3];
    s32 p1[3];
    s32 p2[3];
    RouteAt tmp;
    RouteAt tmp2;
    RouteNext nx;
    s32 x[4];
    s32 d;
    Racer* r = o;
    RouteNode* saved;
    RouteAt* at2;
    s32 d0;
    RouteNode* n0;
    RouteNode* n;
    s32 pos;
    s32 len;
    s32 k0;
    s32 k1;
    s32 k2;
    s32 t;
    s32 flag;
    s32 c;
    RouteAt* cur;
    s32 (*cb)(RacerSub*, RouteAt*, RouteNext*, s32*, s32);

    cur = at;
    saved = cur->node;
    if (dir > 0) {
        d = 1;
        pos = saved->len - ofs;
    } else {
        d = -1;
        pos = ofs;
    }
    while (pos < dist) {
        if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
            cur->node += d;
        } else {
            x[0] = d;
            if (cur == at) {
                cur = &tmp;
                Mem_Copy32(cur, at, sizeof(tmp));
            }
            if (Route_IsEndInDir(cur, d) != 0) {
                Vec3_AddScaledS(cur->node->org, cur->node->r1, d > 0 ? dist - pos : pos - dist, out);
                if (res != NULL) {
                    Mem_Copy32(res, cur, sizeof(tmp));
                }
                return;
            }
            cb = d > 0 ? Route_StepFwd : Route_StepBack;
            Route_ChooseBranch(RACER_SUB(r), &nx, x, cb(RACER_SUB(r), cur, &nx, x, 3), cur, &d);
        }
        pos += cur->node->len;
    }
    at2 = cur;
    if (res != NULL) {
        Mem_Copy32(res, cur, sizeof(tmp));
    }
    d0 = d;
    n0 = cur->node;
    len = n0->len;
    if (d0 > 0) {
        pos = len - (pos - dist);
        k0 = n0->unk26 << 13;
    } else {
        pos = pos - dist;
        k0 = n0->unk27 << 13;
    }
    d = 1;
    if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
        cur->node++;
    } else {
        x[0] = d;
        cur = &tmp2;
        Mem_Copy32(cur, at2, sizeof(tmp2));
        cb = d > 0 ? Route_StepFwd : Route_StepBack;
        Route_ChooseBranch(RACER_SUB(r), &nx, x, cb(RACER_SUB(r), cur, &nx, x, 3), cur, &d);
    }
    n = cur->node;
    if (d > 0) {
        k1 = d0 > 0 ? n->unk26 << 13 : n->unk27 << 13;
    } else {
        k1 = d0 > 0 ? n->unk27 << 13 : n->unk26 << 13;
        len += n->len;
    }
    if (pos < len >> 1) {
        Vec3_AddScaledS(n->org, n->r0, k1, p2);
        Vec3_AddScaledS(n0->org, n0->r0, k0, p1);
        if (pos < 0) {
            flag = 1;
            if (len > 0) {
                len = FIX_DIV_SIGNED(0, len);
                Vec3_Combine(p1, p2, p2, 0x10000 - len, len);
                len = 0;
            }
            pos = 0x8000 + FIX_DIV_SIGNED(pos, len);
            cur = at2;
            cur->node = n0;
            d = -1;
            if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
                cur->node--;
            } else {
                x[0] = d;
                cur = &tmp2;
                Mem_Copy32(cur, at2, sizeof(tmp2));
                cb = d > 0 ? Route_StepFwd : Route_StepBack;
                Route_ChooseBranch(RACER_SUB(r), &nx, x, cb(RACER_SUB(r), cur, &nx, x, 3), cur, &d);
            }
            if (d < 0) {
                n = cur->node;
                k2 = d0 > 0 ? n->unk26 << 13 : n->unk27 << 13;
            } else {
                if (cur->seg->count >= 2) {
                    cur->node++;
                } else {
                    cb = d > 0 ? Route_StepFwd : Route_StepBack;
                    cb(RACER_SUB(r), cur, &nx, x, 3);
                }
                n = cur->node;
                {
                    s8 u = n->unk26;

                    if ((d ^ d0) >= 0) {
                        k2 = n->unk27 << 13;
                    } else {
                        k2 = u << 13;
                    }
                }
                // t is not used on this path, but the original has the check
                // На цьому шляху t не використано, але перевірка в оригіналі є
                if (d < 0) {
                    t = 0;
                }
            }
            Vec3_AddScaledS(n->org, n->r0, k2, p0);
        } else {
            flag = 0;
            pos = FIX_DIV_SIGNED(pos, len);
            Vec3_Combine(p1, p2, out, 0x10000 - pos, pos);
        }
    } else {
        Vec3_AddScaledS(n0->org, n0->r0, k0, p0);
        Vec3_AddScaledS(n->org, n->r0, k1, p1);
        pos = len - pos;
        if (pos < 0) {
            flag = 1;
            if (len > 0) {
                len = FIX_DIV_SIGNED(0, len);
                Vec3_Combine(p1, p0, p0, 0x10000 - len, len);
                len = 0;
            }
            pos = 0x8000 - FIX_DIV_SIGNED(pos, len);
            at2 = cur;
            c = d;
            if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
                cur->node += c;
            } else {
                x[0] = d;
                cur = &tmp2;
                Mem_Copy32(cur, at2, sizeof(tmp2));
                cb = d > 0 ? Route_StepFwd : Route_StepBack;
                Route_ChooseBranch(RACER_SUB(r), &nx, x, cb(RACER_SUB(r), cur, &nx, x, 3), cur, &d);
            }
            t = 0;
            if (c < 0) {
                t = d > 0;
            }
            n = cur->node + t;
            Vec3_AddScaledS(n->org, n->r0, n->unk26 << 13, p2);
        } else {
            flag = 0;
            pos = FIX_DIV_SIGNED(pos, len);
            Vec3_Combine(p1, p0, out, 0x10000 - pos, pos);
        }
    }
    if (flag) {
        k0 = Fix_Mul64(pos, pos);
        {
            s32 h = 0x8000;

            k1 = k0 >> 1;
            k2 = k1 + h - pos;
            k0 = pos - (k0 - h);
        }
        SPLINE_POINT(out, k2, p0, k0, p1, k1, p2);
    }
    at->node = saved;
}

extern TrafficObj gTraffic[];
// The object avoids sections 11, 12, 20 and 26 in the gGameState->raceMode & 0x10 mode
// Ділянки 11, 12, 20 і 26 об'єкт оминає в режимі gGameState->raceMode & 0x10
#define SEG_ALLOWED(id) (((id) < 0xB || (id) > 0xC) && (id) != 0x14 && (id) != 0x1A)
RouteEntry* Route_FindBySeg(s32 id);
extern s32 gNumRacers;
s32 Racer_PickBranch(RouteMover* o, RouteAt* at, s32 n);

// Chooses one of k forks nx (x[i] — the direction of each) for object o and puts it into at: a racer repeats the
// remembered choice or asks Racer_PickBranch, an object of kind 3 — the branch to the target racer or one with a route,
// otherwise a random one. Returns the node of at
// Вибирає одне з k розгалужень nx (x[i] — напрям кожного) для об'єкта o і ставить його в at: гонщик повторює
// запам'ятований вибір або питає Racer_PickBranch, об'єкт виду 3 — гілку до гонщика-цілі чи з маршрутом, інакше
// випадкову. Повертає вузол at
RouteNode* Route_ChooseBranch(RacerSub* o, RouteNext* nx, s32* x, s32 k, RouteAt* at, s32* dir) {
    s32 sel = -1;
    s32 kind = 6;
    RouteMover* r = NULL;
    TrafficObj* p;
    s32 want;
    s32 found;
    Racer* q;
    s32 i;
    s32 v;
    s16 w;

    if (o != NULL) {
        kind = o->id >> 5;
        if (kind == 0) {
            r = (RouteMover*)&gRacerTbl[o->id];
        }
    }
    if (nx->at[0].item != NULL) {
        if (k >= 2) {
            if (kind != 0) {
                if (kind == 3) {
                    want = found = -1;
                    p = &gTraffic[o->id & 0x1F];
                    if (Route_Find(nx->at[0].route->lo) != NULL) {
                        if ((gGameState->raceMode & 1) && p->unkB4 == 0 && p->target < gNumRacers) {
                            q = &gRacerTbl[p->target];
                            if (q != NULL && (q->route.key >> 16) == 0) {
                                want = q->route.key;
                            }
                        }
                        for (i = 0; i < k; i++) {
                            v = nx->at[i].item->unkA;
                            if (gGameState->raceMode & 0x10) {
                                if (Route_FindBySeg(v) != NULL && SEG_ALLOWED(v)) {
                                    found = i;
                                    break;
                                }
                            } else if ((want != -1 && v == want) || Route_FindBySeg(v) != NULL) {
                                found = i;
                                break;
                            }
                        }
                    }
                    if (found == -1) {
                        if (gGameState->raceMode & 0x10) {
                            for (i = 0; i < k; i++) {
                                w = nx->at[i].item->unkA;
                                if (SEG_ALLOWED(w)) {
                                    found = i;
                                    break;
                                }
                            }
                        } else {
                            found = Rand_Next() % k;
                        }
                    }
                    sel = found;
                } else {
                    sel = Rand_Next() % k;
                }
            } else {
                if (r != NULL && (r->id < gGameState->numPlayers || (r->slot->classRank & 0xF) != 2) &&
                    r->forkGrp != NULL) {
                    if (r->forkGrp->ref == nx->at[0].grp->ref) {
                        sel = r->forkChoice;
                    } else {
                        r->forkChoice = -1;
                        r->forkGrp = NULL;
                        r->forkItem = 0;
                    }
                }
                if (r != NULL && sel == -1) {
                    sel = Racer_PickBranch(r, nx->at, k);
                }
            }
            Mem_Copy32(at, &nx->at[sel], 0x20);
            *dir = x[sel];
            if (r != NULL && r->forkGrp == NULL) {
                r->forkChoice = sel;
                r->forkGrp = at->grp;
                r->forkItem = at->item;
            }
        } else {
            if (at->seg == nx->at[0].seg) {
                at->node = nx->at[0].node;
            } else {
                Mem_Copy32(at, &nx->at[0], 0x20);
                *dir = x[0];
            }
        }
    } else {
        if (r != NULL && r->unk164 != 0) {
            r->forkChoice = -1;
            r->forkGrp = NULL;
            r->forkItem = 0;
        }
        if (at->seg == nx->at[0].seg) {
            at->node = nx->at[0].node;
        } else {
            Mem_Copy32(at, &nx->at[0], 0x20);
        }
        if (x[0] == 1 || x[0] == -1) {
            *dir = x[0];
        }
    }
    return at->node;
}

// Whether it is the route end in direction dir for position at: 1 — there is no group, no neighbour (−1) or the
// neighbouring group is not loaded; 0 — the node is not the last one in this direction, the route is of kind 1, the
// boundary direction does not match or there is a neighbour.
// Takes the neighbour from RouteLinkEnt (fwd/back) for a group with one route, otherwise from the TrkLinks_FindRoute
// boundary of the TrkLinks group
// Чи кінець маршруту в напрямку dir для положення at: 1 — групи немає, сусіда немає (−1) або сусідня група не
// завантажена; 0 — вузол не крайній у цьому напрямку, маршрут виду 1, напрямок межі не збігається або сусід є. Сусіда
// бере з RouteLinkEnt (fwd/back) для групи з одним маршрутом, інакше з межі TrkLinks_FindRoute групи TrkLinks
s32 Route_IsEndInDir(RouteAt* at, s32 dir) {
    RouteList* l;
    RouteLinkEnt* t;
    TrkLinks* n;
    TrkLink* b;
    s32 id;
    TrkEnt* g;

    if (at->list == NULL) {
        return 1;
    }
    if (at->route->hi == 1) {
        return 0;
    }
    if (at->node->idx != 0 || dir >= 0) {
        if (at->node->idx < at->seg->count - 1) {
            return 0;
        }
        if (dir <= 0) {
            return 0;
        }
    }
    l = at->list;
    if (l->keyType == 0) {
        t = IdTables_Find(l->blockId);
        if (t == NULL) {
            return 1;
        }
        id = t->back;
        if (dir > 0) {
            id = t->fwd;
        }
    } else {
        n = TrkLinks_Get(l->blockId);
        if (n == NULL) {
            return 1;
        }
        b = TrkLinks_FindRoute(n, at->route->lo);
        if (b == NULL) {
            return 1;
        }
        if (l->isFork == 1) {
            if (dir > 0) {
                id = n->next;
                if (b->dir > 0) {
                    id = b->link;
                }
            } else {
                id = b->link;
                if (b->dir > 0) {
                    id = n->next;
                }
            }
        } else if ((dir ^ b->dir) < 0) {
            return 0;
        } else {
            id = n->next;
        }
    }
    if (id == -1) {
        return 1;
    }
    g = TrkEnt_Get(id);
    if (g == NULL || g->list == NULL) {
        return 1;
    }
    return 0;
}

void Obj_SwitchToNearerSeg(RouteMover* p);

#define SIGN5(x) ((x) > 0 ? 5 : -5)

// Approximate distance between points in the xz plane: the sum minus half of the smaller one
// Наближена відстань між точками в площині xz: сума мінус половина меншої
static inline s32 Vec_ApproxDistXZ(s32* a, s32* b) {
    s32 dx = a[0] - b[0];
    s32 dz = a[2] - b[2];

    dx = ABS(dx);
    dz = ABS(dz);
    return dx + dz - (dx < dz ? dx : dz) / 2;
}

// Transition of racer p between route sections at a fork: among the boundaries of the route node (TrkLinks) takes the
// one nearest to position 0xB8 (approximate distance in the xz plane), and if p is already past it (the dot product
// with the boundary normal is less than -0x83), moves at = p+0x148 onto the route beyond the boundary: the first or the
// last node of the section. Resets the movement direction 0x16C to ±5 if the section's field 6 changed
// Перехід гонщика p між ділянками маршруту на розвилці: серед меж вузла маршруту (TrkLinks) бере найближчу до позиції
// 0xB8 (наближена відстань у площині xz), і якщо p уже за нею (скалярний добуток з нормаллю межі менший за -0x83),
// переводить at = p+0x148 на маршрут за межею: перший або останній вузол ділянки. Напрям руху 0x16C скидає до ±5, якщо
// значення поля 6 ділянки змінилося
void Route_ChooseFork(RouteMover* p) {
    s16 tag = p->seg->unk6;

    if (*(u16*)((u8*)p + 0x16A) == 0) {
        Obj_SwitchToNearerSeg(p);
    } else {
        RouteAt* at = (RouteAt*)&p->unk148;
        RouteEnt* r = at->route;
        RouteList* list = at->list;

        if (r->hi == 1 && *(s16*)r == 0) {
            TrkLinks* b = TrkLinks_Get(list->blockId);
            TrkLink* e;
            TrkLink* best;
            s32 bestDist;
            s32 i;
            s32 d[3];
            RouteSeg* seg;
            RouteNode* node;
            s32 bd[3];

            if (b == NULL) {
                return;
            }
            bestDist = 0xFFFF0000;
            best = NULL;
            for (i = 0, e = b->ents; i < b->count; e++, i++) {
                s32 dist;

                d[0] = ((s32*)p->pos)[0] - e->pt[0];
                d[1] = ((s32*)p->pos)[1] - e->pt[1];
                d[2] = ((s32*)p->pos)[2] - e->pt[2];
                if (ABS(d[0]) > 0x5A8000 || ABS(d[2]) > 0x5A8000) {
                    dist = 0x7FFF0000;
                } else {
                    dist = Vec_ApproxDistXZ((s32*)p->pos, e->pt);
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
            if (Fix_MulInl(bd[0], best->n[0] << 4) + Fix_MulInl(bd[1], best->n[1] << 4)
                    + Fix_MulInl(bd[2], best->n[2] << 4)
                < -0x83) {
                r = (RouteEnt*)RouteList_FindRoute((RouteFinder*)list, best->id);
                if (r == NULL) {
                    return;
                }
                seg = &list->segs[r->seg];
                node = &list->nodes[seg->first + (best->dir > 0 ? 0 : seg->count - 1)];
                RouteNode_Project((s32*)p->pos, node, &at->side, &at->along);
                at->route = r;
                at->seg = seg;
                at->node = node;
                at->grp = NULL;
                at->item = NULL;
            }
        }
    }
    *(s32*)((u8*)p + 0x16C) =
        SIGN5(*(s32*)((u8*)p + 0x16C))
        + (-(p->seg->unk6 == tag) & (*(s32*)((u8*)p + 0x16C) - SIGN5(*(s32*)((u8*)p + 0x16C))));
}

// Entry of gIdTables->tbl32 by id, or NULL
// Запис gIdTables->tbl32 за id або NULL
TrkEnt* TrkEnt_Get(s32 id) {
    s32 k;
    TrkEnt* e;

    if (id < 0 || id >= gIdTables->tbl32Count) {
        return NULL;
    }
    if (id < gIdTables->base) {
        k = id + gIdTables->count;
    } else {
        k = id - gIdTables->base;
    }
    if (k < gIdTables->tbl32Count) {
        e = &gIdTables->tbl32[k];
        if (e->id == id) {
            return e;
        }
    }
    return NULL;
}

// Entry of gIdTables->ents by id, or NULL
// Запис gIdTables->ents за id або NULL
RouteLinkEnt* IdTables_Find(s32 id) {
    IdTables* t = gIdTables;
    s32 k = id - t->base;
    RouteLinkEnt* e;

    if (id < 0 || k >= t->count) {
        return NULL;
    }
    e = &t->ents[k];
    if (e->id == id) {
        return e;
    }
    return NULL;
}

// Entry of gIdTables->tbl104 by id, or NULL
// Запис gIdTables->tbl104 за id або NULL
TrkLinks* TrkLinks_Get(s32 id) {
    TrkLinks* e;

    if (id < 0 || id >= gIdTables->base) {
        return NULL;
    }
    e = &gIdTables->tbl104[id];
    if (e->id == id) {
        return e;
    }
    return NULL;
}

// Entry of gIdTables->list by id, or NULL
// Запис gIdTables->list за id або NULL
RouteGroup* IdTables_FindInList(s32 id) {
    IdTables* t;
    RouteGroup* e;
    s32 i;

    if (id >= 0) {
        t = gIdTables;
        e = t->list;
        for (i = 0; i < t->listCount; i++, e++) {
            if (e->id == id) {
                return e;
            }
        }
    }
    return NULL;
}

// Collects into out the entries of group g of type kind; -1 — overflow; the check comes before the store, so up to max
// + 1 entries end up in out (the buffer must hold max + 1)
// Збирає в out записи групи g типу kind; -1 — переповнення; перевірка стоїть до запису, тож у out потрапляє до max + 1
// записів (буфер має бути на max + 1)
s32 IdTables_CollectKind(ItemGroup* g, s32 kind, RouteGroup* P32* out, s32 max) {
    s32 n = 0;
    s32 i;
    RouteGroup* e;
    IdTables* t;

    if (g != NULL && n < g->count) {
        i = 0;
        t = gIdTables;
        do {
            e = &t->items[g->first + i];
            if (e->kind == kind) {
                if (max < n) {
                    return -1;
                }
                n++;
                *out++ = e;
            }
        } while (++i < g->count);
    }
    return n;
}

// The entry of gIdTables->refs that p points to, or NULL
// Запис gIdTables->refs, на який вказує p, або NULL
RouteGroup* IdTables_GetRef(RefHolder* p) {
    RouteGroup* r = NULL;
    s32 i;

    if (p != NULL) {
        i = p->ref;
        if (i < 0 || i >= gIdTables->refCount) {
            return NULL;
        }
        r = &gIdTables->refs[i];
    }
    return r;
}

// Route x in list h, or NULL
// Маршрут x у списку h або NULL
RouteFindEnt* RouteList_FindRoute(RouteFinder* h, s32 x) {
    RouteFindEnt* e;
    RouteFindEnt* end;

    if (h != NULL && h->unk10 == 1) {
        e = h->ents;
        end = e + h->count;
        for (; e < end; e++) {
            if (!(e->unk2 | (e->unkC - x))) {
                return e;
            }
        }
    }
    return NULL;
}

typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s16 hi16; // upper half of the key / старша половина ключа
    /* 0x06 */ u8 pad6[6];
    /* 0x0C */ RouteFinder* P32 holder;
    /* 0x10 */ u16 lo16; // lower half of the key / молодша половина ключа
    /* 0x12 */ u8 pad12[4];
    /* 0x16 */ s16 lo;
    /* 0x18 */ u8 pad18[2];
    /* 0x1A */ s16 hi;
    /* 0x1C */ s32 unk1C;
} TrkMatchRef;

typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ u8 pad4[6];
    /* 0xA */ s16 pos;
} TrkMatchPos;

// Whether b corresponds to object a: the key matches and the position is in range (its own or from the holder entry)
// Чи відповідає b об'єкту a: збіг ключа й позиція в діапазоні (власному або з запису holder)
s32 TrkObj_Matches(TrkMatchRef* a, TrkMatchPos* b) {
    s32 key;
    s32 pos;
    RouteFindEnt* e;

    if (b == NULL) {
        return 0;
    }
    if (a == NULL || a->holder == NULL) {
        return 0;
    }
    key = (a->hi16 << 16) | a->lo16;
    pos = b->pos;
    if (a->hi16 == 0) {
        if (key == b->key && pos >= a->lo && pos <= a->hi) {
            return 1;
        }
    } else if (key == b->key) {
        return a->unk1C == 0;
    } else {
        e = RouteList_FindRoute(a->holder, b->key & 0xFFFF);
        if (e != NULL && e->unk2 == 0 && pos >= e->lo && pos <= e->hi) {
            return 1;
        }
    }
    return 0;
}

// Searches for the entry that corresponds to b: first the current entry of o, then all gTrkSlots entries.
// For an object that does not belong to an on-screen player the current entry takes priority
// Шукає запис, що відповідає b: спершу поточний запис o, далі всі записи gTrkSlots.
// Для об'єкта, що не належить гравцю на екрані, поточний запис має перевагу
RouteList* RouteList_ForPos(RouteListObj* o, void* b) {
    TrkEnt* p;
    s32 skip = -1;
    RouteList* res = NULL;
    s32 i;

    if (o != NULL && o->active != 0) {
        p = TrkEnt_Get(*o->list);
        if (p == NULL) {
            return NULL;
        }
        if (((o->id >> 5) < 2 & (o->id & 0x1F) < (s32)gGameState->numPlayers) || TrkObj_Matches((TrkMatchRef*)p, b)) {
            return p->list;
        }
        res = p->list;
        skip = *o->list;
    }
    for (i = 0; i <= gLastTrkSlot; i++) {
        if (gTrkSlots[i].id == -1 || skip == gTrkSlots[i].id) {
            continue;
        }
        p = TrkEnt_Get(gTrkSlots[i].id);
        if (p != NULL && TrkObj_Matches((TrkMatchRef*)p, b)) {
            if (skip == -1) {
                return p->list;
            }
            return res;
        }
    }
    return NULL;
}

// Whether object o is visible to the players: looks up its track file (0 — none), puts point pt onto the route
// (RouteAt_Set), then checks the distance to the players (Player_IsNear). For an invisible racer far from the players
// along the track (> 200) sets bit 5 in botFlags
// Чи видно об'єкт o гравцям: шукає його файл траси (0 — немає), ставить на маршрут точку pt (RouteAt_Set), далі
// перевіряє відстань до гравців (Player_IsNear). Невидимому гонщику, далекому від гравців уздовж траси (> 200), ставить
// біт 5 в botFlags
#ifdef PC_PORT
// Player_IsNear by the draw distance (Port_ObjRadius). Cops keep the original's distance: it decides who chases the
// player
// Player_IsNear за дальністю промальовування (Port_ObjRadius). Копи лишаються з відстанню оригіналу: вона вирішує, хто
// женеться за гравцем
static s32 Obj_PortIsNear(RacerSub* o, s32 player, s32 add, s32 far) {
    u32 kind = o->id >> 5;
    s32 r = Port_ObjRadius();

    if (Player_IsNear(kind, &o->pt, player, add, far)) {
        Port_PropSeen(o->id);
        return 1;
    }
    if (r == 0 || kind >= 6 || (kind < 2 && (gRacerTbl[o->id & 0x1F].slot->classRank & 0xF) == 2)) {
        return 0;
    }
    return Port_PlayerDist(&o->pt) < (far ? r + 30 : r);
}
#define Player_IsNear(kind, pt, player, add, far) Obj_PortIsNear(o, player, add, far)
#endif

// Whether object o is near a player and must be on the track; for one that was not, first computes its place from the
// route. A police racer more than 200 units from every player gets bit 0x20 in botFlags
// Чи об'єкт o поруч із гравцем і має бути на трасі; якщо його там не було, спершу обчислює місце за маршрутом.
// Поліцейський, що далі за 200 одиниць від усіх гравців, отримує біт 0x20 в botFlags
s32 Obj_CheckVisible(RacerSub* o) {
    RouteList* l;
    s32 vis = 0;
    s32 near = 0;
    RouteNode* n;
    Racer* r;
    Racer* q;
    Player* pl;
    s32 i;
    s32 j;
    s32 dist;
    s32 best;
    s32 dx;
    s32 dz;
    s32 t;
    s32 d[2];

    l = RouteList_ForPos((RouteListObj*)o, &o->route);
    if (l != NULL) {
        vis = o->active;
        if ((o->id >> 5) < 2 && vis == 0) {
            if (!RouteAt_Set(l, &o->route, &o->at)) {
                return 0;
            }
            n = o->at.node;
            Vec3_AddScaledS(n->org, n->r1, o->at.along, (s32*)&o->pt);
            Vec3_AddScaledS((s32*)&o->pt, n->r0, o->at.side, (s32*)&o->pt);
        }
        if ((o->id >> 5) < 2 & (o->id & 0x1F) < (s32)gGameState->numPlayers) {
            if ((o->id >> 5) == 0) {
                r = &gRacerTbl[o->id];
                if (r != NULL) {
                    if (r->listNext == 0) {
                        r = r->partner;
                    }
                    if (r != NULL && r->model->u25C.animClass < 3) {
                        vis = 1;
                    }
                }
            } else {
                vis = 1;
            }
            if (vis) {
                return vis;
            }
        }
        j = 0;
        best = 999;
        do {
            dx = gPlayers[j].pos.x.i - o->pt.x.i;
            dz = gPlayers[j].pos.z.i - o->pt.z.i;
            dx = ABS(dx);
            dz = ABS(dz);
            if (dx < dz) {
                t = dx;
                dx = dz;
                dz = t;
            }
            t = dz + (dz >> 1);
            dist = dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6);
            if (best < dist) {
                dist = best;
            }
            best = dist;
            j++;
        } while (j < gGameState->numPlayers);
        if (vis) {
            for (i = 0; i < (s32)gGameState->numPlayers; i++) {
                near |= Player_IsNear(o->id >> 5, &o->pt, i, 0x140000, 1);
            }
            vis = near;
        }
        if (o->active == 0) {
            for (i = 0; i < (s32)gGameState->numPlayers; i++) {
                near |= Player_IsNear(o->id >> 5, &o->pt, i, 0, 0);
            }
            vis = near;
        }
    }
    if (vis && (o->id >> 5) == 0) {
        q = &gRacerTbl[o->id];
        if (q->id >= gGameState->numPlayers && (q->slot->classRank & 0xF) == 2) {
            for (i = 0; i < (s32)gGameState->numPlayers; i++) {
                d[i] = abs((q->trackDist - gRacers[i]->trackDist) >> 12);
            }
            if (gGameState->numPlayers == 2) {
                if (d[0] > 200 && d[1] > 200) {
                    q->botFlags |= 0x20;
                }
            } else if (d[0] > 200) {
                q->botFlags |= 0x20;
            }
        }
    }
    return vis;
}

#ifdef PC_PORT
#undef Player_IsNear
#endif

// Link of l that belongs to route id, or NULL
// Зв'язок із l, що належить маршруту id, або NULL
TrkLink* TrkLinks_FindRoute(TrkLinks* l, s32 id) {
    TrkLink* e;
    s32 i;

    if (l != NULL && l->count < 5) {
        e = l->ents;
        for (i = 0; i < l->count; i++, e++) {
            if (e->id == id) {
                return e;
            }
        }
    }
    return NULL;
}

// A random id from the object's list; -1 if there is no list
// Випадковий id зі списку об'єкта; -1, якщо списку немає
s32 Route_RandomSeg(RouteObj* o, s32 id) {
    s32 r = -1;
    u32 i = 0;
    RouteEntry* l;

    if (gRaceCfg.count != -1) {
        l = Route_FindLinked(o->routeEnt, id);
        if (l != NULL) {
            if (l->count >= 2) {
                i = Rand_Next() % l->count;
            }
            r = l->ids[i];
        }
    }
    return r;
}

RouteNode* RouteAt_MoveBy(RouteAt* at, s32 d);

// Sets position at from position p: the route group RouteList_ForPos, in it the route entry (the only one or the one
// with key p->key if its upper half is 0), the section and the first node; the distance p->pos − start, clamped to
// 0…len, is converted into a node via RouteAt_MoveBy. 0 — there is no group or the route does not fit, otherwise 1
// Ставить положення at за позицією p: група маршрутів RouteList_ForPos, у ній запис маршруту (єдиний або з ключем
// p->key, якщо його старша половина 0), ділянка й перший вузол; відстань p->pos − start, обмежена 0…len, переходить у
// вузол через RouteAt_MoveBy. 0 — групи немає або маршрут не підходить, інакше 1
s32 Route_AtFromPos(RoutePos* p, RouteAt* at) {
    s32 r = 0;
    RouteEnt* e = NULL;
    RouteList* l;
    RouteSeg* seg;
    RouteNode* node;
    s32 i;
    s32 d;

    l = RouteList_ForPos(NULL, p);
    if (l != NULL) {
        if (l->keyType == 0) {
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
        // The value set here is not used: the original has no code for the check, only the order of loads shows it
        // Записане тут значення не використано: коду для цієї перевірки в оригіналі немає, її видно з порядку читань
        if (at == NULL) {
            i = 0;
        }
        at->list = l;
        at->route = e;
        at->seg = seg;
        at->node = node;
        at->side = at->along = 0;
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

// The node at the end of the section of position p (for a key of type 1 — the node itself): mode 0 — the nearest end,
// mode 1 — the end in direction p->dir. Writes the node id into *outId: -1 — no end or the node is not a junction
// (fewer than three branches); if there is no node entry, id stays as is; returns the distance to it (16.16)
// Вузол на кінці ділянки позиції p (для ключа типу 1 — сам вузол): mode 0 — найближчий кінець, mode 1 — кінець у
// напрямку p->dir. id вузла пише в *outId: -1 — немає кінця або вузол не розвилка (менше трьох гілок); якщо запису
// вузла немає, id лишається як є; повертає відстань до нього (16.16)
s32 Route_NextJunction(RoutePos* p, s32* outId, s32 mode) {
    s32 r = 0;
    s32 id = -1;
    TrackSeg* f;
    TrackJunction* j;

    if ((p->key >> 16) == 1) {
        id = p->key & 0xFFFF;
    } else {
        f = TrackSeg_Get(p->key & 0xFFFF);
        if (f == NULL) {
            goto out;
        }
        id = f->next;
        r = ((f->len >> 6) << 16) - p->pos;
        if ((mode == 0 && p->pos < r) || (p->dir < 0 && mode == 1)) {
            r = p->pos;
            id = f->prev;
        }
    }
out:
    if (id != -1) {
        j = TrackJunction_Get(id);
        if (j != NULL) {
            id = (j->count < 3) ? -1 : j->id;
        }
    }
    *outId = id;
    return r;
}

// Fills position at on route l from position p: for a key of type 0 — the route entry and the node (RouteAt_MoveBy),
// for type 1 — the section from Route_Find and the entry of group id that refers to it.
// The locals k and segs of the type 0 block make re->seg and l->segs be read before the at->list/route stores, as in
// the original
// Заповнює положення at на маршруті l за позицією p: для ключа типу 0 — запис маршруту й вузол (RouteAt_MoveBy), для
// типу 1 — ділянку з Route_Find і запис групи id, що на неї посилається.
// Завдяки локальним k і segs у блоці типу 0 re->seg і l->segs читаються до записів at->list/route, як в оригіналі
s32 RouteAt_Set(RouteList* l, RoutePos* p, RouteAt* at) {
    RouteEnt* re;
    RouteSeg* seg;
    RouteEntry* e;
    RouteGroup* g;
    RouteGroup* it = NULL;
    RouteGroup* r;
    s32 val;
    s32 j;

    if (l == NULL) {
        return 0;
    }
    if ((p->key >> 16) == 0) {
        if (l->keyType == 0) {
            re = l->routes;
        } else {
            re = (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, p->key & 0xFFFF);
        }
        if (re == NULL) {
            return 0;
        }
        {
            s32 k = re->seg;
            RouteSeg* segs = l->segs;

            at->list = l;
            at->route = re;
            at->seg = &segs[k];
            at->node = &l->nodes[at->seg->first];
            at->side = 0;
            at->along = 0;
            at->grp = NULL;
            at->item = NULL;
            RouteAt_MoveBy(at, p->pos - re->start);
            return 1;
        }
    }
    if (l->keyType != (p->key >> 16) || l->forkId != (p->key & 0xFFFF)) {
        return 0;
    }
    if (l->isFork != 0) {
        return 0;
    }
    re = l->routes;
    seg = l->segs;
    e = Route_Find(l->forkId);
    if (e == NULL) {
        return 0;
    }
    if (e->count > 0) {
        at->list = l;
        at->route = re;
        seg = (RouteSeg*)TrkData_FindAtPos((TrkDataAt*)at, e->junctionPos, e->ids[0], &val);
    }
    if (seg != NULL) {
        at->list = l;
        at->route = re;
        at->seg = seg;
        at->node = &l->nodes[seg->first];
        g = IdTables_FindInList(l->blockId);
        if (g != NULL) {
            for (j = 0; j < ((ItemGroup*)g)->count; j++) {
                RouteSeg* rs;

                it = &gIdTables->items[((ItemGroup*)g)->first + j];
                r = &gIdTables->refs[it->ref];
                rs = &l->segs[r->segOfs];
                if (r->dir != 0 && rs == seg) {
                    break;
                }
            }
            at->grp = g;
            at->item = it;
        } else {
            at->grp = NULL;
            at->item = NULL;
        }
        at->along = 0;
        at->side = 0;
        return 1;
    }
    return 0;
}

// Distance v with a sign: negative for a slow object (below 0x83) and for a faster one in half the cases
// Відстань v зі знаком: від'ємна для повільного об'єкта (менше 0x83), а для швидшого — у половині випадків
s32 Rival_PickDistance(s32 v, SpeedObj* o) {
    if (o->speed < 0x83 || (Rand_Next() & 1)) {
        v = -v;
    }
    return v;
}

s32 Obj_SegmentSidesDiffer(u8* o, u8* e);

// Updates the road-zone state of object p: goes through the line segments (Bsdt28) of its current ZoneRef or of the
// list 0x1EC and, for each one the object has crossed, sets bits b8/b9 by the segment kind and st (1 - always, 2 -
// flickers: the higher the speed, the fewer frames it stays on, cnt counts them). Then copies st along both attachment
// chains
// Оновлює стан дорожньої зони для об'єкта p: проходить відрізки (Bsdt28) поточного ZoneRef або списку 0x1EC і для
// кожного, який об'єкт перетнув, ставить біти b8/b9 за видом відрізка та st (1 — завжди, 2 — блимає: що більша
// швидкість, то менше кадрів він увімкнений, їх рахує cnt). Потім копіює st уздовж обох ланцюгів причеплених об'єктів
void Obj_UpdateShade(ShadeObj* p) {
    s32 tbl[6] = {15, 15, 15, 7, 1, 1};
    s32 st;
    u8* e;
    ZoneRef* z;
    s32 n;
    s32 i;
    s32 j;
    Bsdt28* b;
    s32 k;
    u32 lim;
    ShadeObj* o;

    st = p->st;
    e = NULL;
    p->st = 0;
    p->b8 = 0;
    p->b9 = 0;
    if (p->zoneRef != NULL) {
        z = p->zoneRef;
        n = 1;
    } else {
        if (p->zoneList == NULL) {
            return;
        }
        e = p->zoneList;
        if (p->side >= 0) {
            e += 2;
        }
        n = e[1];
        z = NULL;
    }
    if (n > 0) {
        if (z == NULL && e != NULL) {
            z = (ZoneRef*)&p->list->zoneRefTbl[e[0] * 4];
        }
        for (i = 0; i < n; i++) {
            b = &p->list->zoneLines[z->idx];
            for (j = 0; j < z->count; j++) {
                if (Obj_SegmentSidesDiffer(p, b) != 0) {
                    switch (b->kind & 0xF) {
                    case 1:
                    case 2:
                        p->b9 = b->kind >> 9;
                        break;
                    case 5:
                        p->st = 1;
                        p->b8 = 1;
                        p->b9 = 1;
                        break;
                    case 4:
                    case 6:
                    case 7:
                    case 8:
                        if (((p->id >> 5) != 4) | ((p->id & 0x1F) < 0x1E)) {
                            if ((p->speed >> 16) != 0) {
                                k = p->speed >> 20;
                                lim = tbl[(~(k >> 31) & k) + (((5 - k) >> 31) & (5 - k))];
                                if (p->cnt < lim) {
                                    p->st = st != 0 ? 2 : 0;
                                } else if (st != 0) {
                                    p->cnt = 0;
                                    if (Rand_Next() & lim) {
                                        p->st = 0;
                                        p->cnt = Rand_Next() % lim;
                                    }
                                } else {
                                    p->cnt = 0;
                                    p->st = 2;
                                }
                                p->cnt++;
                            }
                        }
                        p->b9 = 1;
                        p->b8 = (b->kind & 0xF) != 6 && (b->kind & 0xF) != 8;
                        break;
                    case 3:
                        p->b8 = 1;
                        p->b9 = 1;
                        break;
                    }
                }
                b++;
                if (p->st != 0) {
                    break;
                }
            }
            z++;
            if (p->st != 0) {
                break;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        for (o = p; (o = o->link[i].next) != NULL;) {
            o->st = p->st;
        }
    }
}

// For all objects in the scratchpad: updates the position on the track and sets bit 7 in slot->unk0
// if the object moves against the direction of its section
// Для всіх об'єктів у scratchpad: оновлює положення на трасі й ставить біт 7 у slot->unk0,
// якщо об'єкт рухається проти напрямку своєї ділянки
void Obj_UpdateRoutePosAll(void) {
    Racer* P32* pp;
    Racer* o;
    TrackDirEnt* d;

    for (pp = (Racer* P32*)0x1F800004; o = *pp, pp < *(Racer* P32* P32*)0x1F800000; pp++) {
        Obj_SetRouteEnt((RouteEntObj*)&o->id, 1, 0);
        if (o->partner != NULL) {
            o->partner->routeEnt = o->routeEnt;
        }
        o->slot->flags &= 0x7F;
        if (gRaceCfg.count != -1 && o->model->u25C.animClass < 3 &&
            (o->id < gGameState->numPlayers || (o->slot->classRank & 0xF) != 2) && (o->route.key >> 16) == 0 &&
            (d = Route_FindDir(o->routeEnt, o->route.key & 0xFFFF)) != NULL && (d->dir ^ o->route.dir) < 0) {
            o->slot->flags |= 0x80;
        }
        Obj_UpdateShade((void*)o);
    }
}

// Finds (flag 0 or none yet) or updates the route entry of object p
// Знаходить (flag 0 або його ще немає) чи оновлює запис маршруту об'єкта p
void Obj_SetRouteEnt(RouteEntObj* p, s32 flag, Racer* x) {
    Racer* e = NULL;
    u32 k;

    if (p != NULL) {
        k = p->id >> 5;
        if (k == 0) {
            e = &gRacerTbl[p->id];
        }
        if (p->routeEnt == NULL || flag == 0) {
            Obj_InitRouteEnt(p, e, k, x);
        } else {
            Obj_UpdateRouteEnt((RacerSub*)p, k, e, x);
        }
    }
}

// Initially assigns the route entry (RouteEntry) to p->routeEnt: by racer e (and marks it in the entry),
// for k == 1 — by the slot's racer, otherwise by direction p->unkBC or by the entry of object x
// Початково призначає p->routeEnt запис маршруту (RouteEntry): за гонщиком e (і позначає його в записі),
// для k == 1 — за гонщиком слота, інакше за напрямком p->unkBC або за записом об'єкта x
void Obj_InitRouteEnt(RouteEntObj* p, Racer* e, u32 k, Racer* x) {
    Racer* o = x;
    void* v = NULL;
    RouteEntry* w;
    Passenger* r;

    if (p == NULL) {
        return;
    }
    if (e != NULL) {
        if (e->id < gGameState->numPlayers || (e->slot->classRank & 0xF) != 2) {
            p->routeEnt = &gRaceCfg.ents[gRaceCfg.count];
        } else if (o != NULL) {
            p->routeEnt = o->routeEnt;
        } else {
            w = Route_FindByDir(p->routeKey);
            if (w != NULL) {
                p->routeEnt = w;
            }
        }
        e->routeEnt->players |= 1 << e->id;
        return;
    }
    if (k == 1) {
        r = gPassengers + (p->id & 0x1F);
        if (r != NULL) {
            p->routeEnt = r->rider->routeEnt;
        } else {
            p->routeEnt = NULL;
        }
        return;
    }
    if (o != NULL) {
        v = Route_FindDir(o->routeEnt, p->routeKey);
    }
    if (v == NULL) {
        w = Route_FindByDir(p->routeKey);
        if (w != NULL) {
            p->routeEnt = w;
            return;
        }
        if (o == NULL) {
            return;
        }
    }
    p->routeEnt = o->routeEnt;
}

// Updates the route entry p->routeEnt (RouteEntry) after p->route changes: for a route of kind 1 looks for it among the
// neighbours of the current entry and marks racer e, otherwise — by direction or by the nearest node
// Оновлює запис маршруту p->routeEnt (RouteEntry) після зміни p->route: для маршруту виду 1 шукає його серед сусідів
// поточного запису й позначає гонщика e, інакше — за напрямком або за найближчим вузлом
void Obj_UpdateRouteEnt(RacerSub* p, u32 k, Racer* e, Racer* x) {
    RouteEntry* s;
    u32 key;
    s32 i;
    s32 id;
    s32 link;

    key = p->route.key;
    if ((key >> 16) == 1) {
        if (k == 1 || (k == 0 && e != NULL)) {
            s = p->routeEnt;
            if (s == NULL || s->count <= 0) {
                return;
            }
            key &= 0xFFFF;
            if (s->id == key) {
                if (e != NULL) {
                    s->players |= 1 << e->id;
                }
                return;
            }
            for (i = 0; i < s->count; i++) {
                link = s->links[i];
                if (link != -1 && key == link) {
                    s = Route_Find(link);
                    if (s != NULL) {
                        p->routeEnt = s;
                    }
                    if (e != NULL) {
                        // goto to the shared store in the branch below: this is how the original merges two identical
                        // tails
                        // goto на спільний запис у гілці нижче: так в оригіналі злито два однакові хвости
                        if (s == NULL) {
                            p->routeEnt->players &= ~(1 << e->id);
                        } else {
                            goto set;
                        }
                    }
                    return;
                }
            }
            if (e != NULL) {
                p->routeEnt->players &= ~(1 << e->id);
            }
            return;
        }
        s = Route_Find((u16)p->route.key);
        if (s != NULL) {
            p->routeEnt = s;
        }
    } else if (!Route_FindDir(p->routeEnt, key & 0xFFFF)) {
        if (k >= 2 || (e != NULL && k == 0 && (e->slot->classRank & 0xF) != 2 && e->id >= gGameState->numPlayers)) {
            s = Route_FindByDir((u16)p->route.key);
            if (s != NULL) {
                p->routeEnt = s;
            }
            return;
        set:
            p->routeEnt->players |= 1 << e->id;
            return;
        }
        s = p->routeEnt;
        if (s == NULL || e == NULL || s->count <= 0) {
            return;
        }
        if (Route_NextJunction(&e->route, &id, 0) > 0x320000) {
            return;
        }
        for (i = 0; i < s->count; i++) {
            link = s->links[i];
            if (link != -1 && link == id) {
                s = Route_Find(link);
                if (s != NULL && Route_HasSeg(s, (u16)e->route.key)) {
                    p->routeEnt = s;
                }
                return;
            }
        }
    }
}

// Direction of route entry l that leads along section id, or NULL
// Напрямок запису маршруту l, що веде ділянкою id, або NULL
TrackDirEnt* Route_FindDir(RouteEntry* l, s32 id) {
    TrackDirEnt* r = NULL;
    TrackDirEnt* e;
    s32 i;

    if (gRaceCfg.count == -1) {
        return r;
    }
    if (l != NULL) {
        for (i = 0; i < l->dirCount; i++) {
            e = &l->dirs[i];
            if (e->id == id) {
                r = e;
                break;
            }
        }
    }
    return r;
}

// Recomputes the distance along the track for all objects; if an object jumped back
// over the lap mark, sets bit 0 in slot->unk44
// Перераховує відстань уздовж траси для всіх об'єктів; якщо об'єкт перескочив
// через позначку кола назад, ставить біт 0 в slot->unk44
void Track_UpdateDists(void) {
    RouteMover* P32* pp;
    RouteMover* o;
    s32 prev;
    s32 lim;

    for (pp = (RouteMover* P32*)0x1F800004; o = *pp, pp < *(RouteMover* P32* P32*)0x1F800000; pp++) {
        prev = o->trackDist;
        o->trackDist = Racer_TrackDist((RacerSub*)&o->id);
        lim = 0x649581;
        while (o->trackDist < lim && !(o->slot->unk44 & 1)) {
            if (lim < prev) {
                o->slot->unk44 |= 1;
            } else {
                lim += -0x192560;
            }
        }
        if (o->partner != NULL) {
            o->partner->trackDist = o->trackDist;
        }
    }
}

// Racer's distance along the track (>> 4, at least 0): within section l (key >> 16 == 1) counts from its start via
// TrkData_FindAtPos/Route_AdvanceTo, near the gRaceCfg.finish mark — |lim - pos|, otherwise by the direction entry
// and the offset of the next section
// Відстань гонщика вздовж траси (>> 4, не менше 0): у межах секції l (key >> 16 == 1) рахує від її початку через
// TrkData_FindAtPos/Route_AdvanceTo, біля позначки gRaceCfg.finish — |lim - pos|, інакше за записом напрямку й
// зміщенням наступної секції
s32 Racer_TrackDist(RacerSub* p) {
    RoutePos* r = &p->route;
    RouteEntry* l = p->routeEnt;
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

    if (gRaceCfg.count == -1) {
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
        d = l->dist;
        if (l->count > 0) {
            seg = (RouteSeg*)TrkData_FindAtPos((TrkDataAt*)&p->at, l->junctionPos, l->ids[0], &val);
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
                    at.along = 0;
                    at.side = 0;
                    n = Route_AdvanceTo(p, &at, (s32*)&p->pt);
                    x = n->start + Plane_SignedDist((u8*)&p->pt, (u8*)n->r1, (u8*)n->org);
                }
                if (val > 0) {
                    d = d - l->junctionPos + ((seg->unkC - x) >> 4);
                } else {
                    d = d - l->junctionPos + (x >> 4);
                }
            }
        }
    } else {
        q = gRaceCfg.finish;
        if ((q->seg == l->id || q->seg == -1) && hi == 0 && (key & 0xFFFF) == q->id) {
            if ((q->dir > 0 && r->pos >= q->pos) || (q->dir < 0 && r->pos <= q->pos)) {
                d = 0;
            } else {
                d = ABS(-r->pos + gRaceCfg.finish->pos) >> 4;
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
                    d += l->dist;
                }
            }
        }
    }
    if (d < 0) {
        d = 0;
    }
    return d;
def:
    d = p->route.pos >> 4;
    if (d < 0) {
        d = 0;
    }
    return d;
}

// Whether p is on the known route: at its junction or on one of its sections
// Чи p на відомому маршруті: на його перехресті або на одній із його ділянок
s32 Racer_HasRouteDir(RacerSub* p) {
    s32 r = 0;
    u32 k;

    if (p != NULL && p->routeEnt != NULL) {
        k = p->route.key;
        if ((k >> 16) == 1) {
            if ((u16)k == p->routeEnt->id) {
                r = 1;
            }
        } else if (Route_FindDir(p->routeEnt, k & 0xFFFF)) {
            r = 1;
        }
    }
    return r;
}

// The racer's distance along the track, or a very large one off the known route
// Відстань гонщика трасою або дуже велике число поза відомим маршрутом
s32 Racer_DistOrMax(Racer* r) {
    return Racer_HasRouteDir((RacerSub*)&r->id) ? r->trackDist : 0x7FFFF000;
}

// Entry of kind 1 in tbl32 with the pair (unk10, unk1C), or NULL
// Запис виду 1 у tbl32 з парою (unk10, unk1C) або NULL
TrkEnt* TrkEnt_FindByPair(s32 a, s32 b) {
    TrkEnt* r = NULL;
    IdTables* t;
    TrkEnt* e;
    s32 i;

    if (a >= 0) {
        t = gIdTables;
        if (t->tbl32Count > 0 && t->base > 0) {
            e = &t->tbl32[t->count];
            for (i = t->count; i < t->tbl32Count; i++, e++) {
                if (e->kind == 1 && e->pairA == a && e->pairB == b) {
                    r = e;
                    break;
                }
            }
        }
    }
    return r;
}

// Finds records of kind in the group of object id and converts them into route positions at and directions dirs
// (the sign — the side of movement); returns the count or 0
// Знаходить записи виду kind у групі об'єкта id і переводить їх у положення на маршруті at та напрями dirs (знак — бік
// руху); повертає кількість або 0
s32 Route_FindKindAts(s32 id, s32 kind, RouteAt* at, s32* dirs, s32 max) {
    RouteGroup* P32 found[4];
    s32 n = 0;
    TrkEnt* p;
    RouteList* l;
    RouteGroup* g;
    RouteGroup* e;
    RouteGroup* r;
    RouteEnt* route;
    RouteSeg* seg;
    RouteNode* node;
    s32 i;

    p = TrkEnt_FindByPair(id, 0);
    if (p != NULL && p->list != NULL) {
        l = p->list;
        g = IdTables_FindInList(l->blockId);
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
                route = &l->routes[r->ref];
                seg = &l->segs[route->seg + r->segOfs];
                if (e->dir > 0) {
                    node = &l->nodes[seg->first + (r->kind > 0 ? 0 : seg->count - 1)];
                    dirs[i] = r->kind;
                } else {
                    node = &l->nodes[seg->first + (r->kind <= 0 ? 0 : seg->count - 1)];
                    dirs[i] = -r->kind;
                }
                at[i].along = 0;
                at[i].side = 0;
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

// Writes into out the unkA field of entries of type kind from the group of object id; the count or 0
// Записує в out поле unkA записів типу kind із групи об'єкта id; кількість або 0
s32 IdTables_CollectValsById(s32 id, s32 kind, s32* out, s32 max) {
    RouteGroup* P32 found[4];
    s32 n = 0;
    TrkEnt* p;
    RouteGroup* g;
    s32 i;

    if (id < 0 || kind < 0) {
        return 0;
    }
    p = TrkEnt_FindByPair(id, 0);
    if (p != NULL && p->list != NULL) {
        g = IdTables_FindInList(p->list->blockId);
        if (g == NULL) {
            return 0;
        }
        n = IdTables_CollectKind((ItemGroup*)g, kind, found, max);
        if (n < 0 || max < n) {
            return 0;
        }
        for (i = 0; i < n; i++) {
            out[i] = found[i]->unkA;
        }
    }
    return n;
}

// Searches the group for the entry (kind, sub): *val gets its value from refs, *found the entry itself;
// returns the data address (0x1C bytes each) or 0
// Шукає в групі запис (kind, sub): у *val його значення з refs, у *found сам запис;
// повертає адресу даних (по 0x1C байти) або 0
u8* TrkGrp_FindEntry(TrkDataAt* a, s32 kind, s32 sub, s32* val, RouteGroup* P32* found) {
    u8* res = NULL;
    s32 i;
    RouteGroup* e;
    RouteGroup* r;

    if (a != NULL && a->grp != NULL) {
        for (i = 0; i < a->grp->count; i++) {
            e = &gIdTables->items[a->grp->first + i];
            if (e->kind == kind && e->unkA == sub) {
                r = &gIdTables->refs[e->ref];
                res = a->unk0->data + (a->unk4->base + r->segOfs) * 0x1C;
                *val = r->kind;
                *found = e;
                break;
            }
        }
    }
    return res;
}

// Searches the data entries of a for the one whose position (+0xC, rounded to whole units) equals pos >> 12 and that
// entry sub of the group refers to; *val gets the value from refs with the sign of the direction; returns the entry
// address or 0
// Шукає серед записів даних a той, чия позиція (+0xC, округлена до цілих) дорівнює pos >> 12 і на який посилається
// запис sub групи; у *val — значення з refs зі знаком напрямку; повертає адресу запису або 0
u8* TrkData_FindAtPos(TrkDataAt* a, s32 pos, s32 sub, s32* val) {
    u8* res = NULL;
    TrkDataBase* h;
    TrkDataList* d;
    u8* e;
    RouteGroup* g;
    RouteGroup* it;
    RouteGroup* r;
    s32 i;
    s32 j;

    if (a != NULL && sub != -1) {
        h = a->unk4;
        d = a->unk0;
        for (i = 0; i < h->count; i++) {
            e = d->data + (h->base + i) * 0x1C;
            if (((*(s32*)(e + 0xC) + 0x8000) >> 16) == (pos >> 12)) {
                g = IdTables_FindInList(d->id);
                if (g != NULL) {
                    for (j = 0; j < ((ItemGroup*)g)->count; j++) {
                        it = &gIdTables->items[((ItemGroup*)g)->first + j];
                        if (it->unkA == sub) {
                            r = &gIdTables->refs[it->ref];
                            if (e == d->data + (h->base + r->segOfs) * 0x1C) {
                                res = e;
                                if (it->dir > 0) {
                                    *val = r->kind;
                                } else {
                                    *val = -r->kind;
                                }
                                return res;
                            }
                        }
                    }
                }
            }
        }
    }
    return res;
}

// If the object is on a regular route near a node (Route_NextJunction), tries the neighbouring sections of the node
// (TrkLinks of the track file): switches to the first one where its node is closer than on the current one
// Якщо об'єкт стоїть на звичайному маршруті неподалік вузла (Route_NextJunction), пробує сусідні ділянки вузла
// (TrkLinks файлу траси): переходить на першу, де до її вузла ближче, ніж на поточній
void Obj_SwitchToNearerSeg(RouteMover* p) {
    TrkLinks* t = NULL;
    RouteList* list;
    RouteAt at;
    RoutePos pos;
    s32 v[3];
    s32 dv[3];
    s32 id;
    s32 best;
    s32 i;
    TrkLink* e;
    RouteFindEnt* r;
    RouteSeg* seg;
    RouteNode* n;
    s32 len;
    RouteEntry* s;
    s32 k;
    s32 dist;

    if (p->route.key >> 16 != 0 || p->road == 0 || !(p->flags & 1)) {
        return;
    }
    list = p->unk148;
    Mem_Set32(&at, 0, sizeof(at));
    at.list = list;
    dist = Route_NextJunction(&p->route, &id, 0);
    if (id == -1 || dist > 0x31FFFF) {
        return;
    }
    n = p->node;
    Vec3_AddScaledS(n->org, n->r1, p->unk15C, v);
    dv[0] = ((s32*)p->pos)[0] - v[0];
    dv[1] = ((s32*)p->pos)[1] - v[1];
    dv[2] = ((s32*)p->pos)[2] - v[2];
    best = Vec_ApproxLen(dv[0] >> 16, dv[1] >> 16, dv[2] >> 16);
    if (list->keyType == 1 && list->isFork == 0) {
        t = TrkLinks_Get(list->blockId);
    }
    if (t == NULL) {
        return;
    }
    for (i = 0; i < t->count; i++) {
        e = &t->ents[i];
        if (p->route.key >> 16 == 0 && (p->route.key & 0xFFFF) == e->id) {
            continue;
        }
        r = RouteList_FindRoute((RouteFinder*)list, e->id);
        if (r == NULL) {
            return;
        }
        seg = &list->segs[r->seg];
        if (e->dir > 0) {
            n = &list->nodes[seg->first];
            len = 0;
        } else {
            n = &list->nodes[seg->first + seg->count - 1];
            len = n->len;
        }
        at.route = (RouteEnt*)r;
        at.seg = seg;
        at.node = n;
        at.along = len;
        n = Route_AdvanceTo((RacerSub*)&p->id, &at, (s32*)p->pos);
        at.side = Plane_SignedDist(p->pos, (u8*)n->r0, (u8*)n->org);
        at.along = Plane_SignedDist(p->pos, (u8*)n->r1, (u8*)n->org);
        RoutePos_FromAt(p->moveDir, &at, &pos);
        Vec3_AddScaledS(n->org, n->r1, at.along, v);
        dv[0] = ((s32*)p->pos)[0] - v[0];
        dv[1] = ((s32*)p->pos)[1] - v[1];
        dv[2] = ((s32*)p->pos)[2] - v[2];
        if (Vec_ApproxLen(dv[0] >> 16, dv[1] >> 16, dv[2] >> 16) < best && p->route.key >> 16 == 0
            && pos.key >> 16 == 0 && p->route.key != pos.key) {
            Mem_Copy32(&p->unk148, &at, sizeof(at));
            Mem_Copy32(&p->route, &pos, sizeof(pos));
            Route_UpdateMove((RouteObj*)p, 1, NULL, -1);
            Obj_UpdateZones((RouteObj*)p, 1, -1);
            s = Route_Find(id);
            if (s != NULL) {
                p->routeEnt = s;
            }
            if (p->routeEnt != NULL && (p->id >> 5) < 2) {
                k = p->id & 0x1F;
                if (k >= gNumRacers) {
                    k -= gNumRacers;
                }
                if (s != NULL) {
                    p->routeEnt->players |= 1 << k;
                } else {
                    p->routeEnt->players &= ~(1 << k);
                }
            }
            Obj_SetRouteEnt((RouteEntObj*)&p->id, 1, 0);
            p->trackDist = Racer_TrackDist((RacerSub*)&p->id);
            return;
        }
    }
}

// Writes into out up to max ids of active (unk0 != -1) entries gTrkSlots[0..gLastTrkSlot]; returns the count
// Записує в out до max id активних (unk0 != -1) записів gTrkSlots[0..gLastTrkSlot]; повертає кількість
s32 TrkSlot_ListActive(s32* out, s32 max) {
    TrkSlot* e;
    s32 n = 0;
    s32 i;

    if (out != NULL) {
        for (i = 0; i <= gLastTrkSlot; i++) {
            e = &gTrkSlots[i];
            if (e->id != -1) {
                if (n >= max) {
                    break;
                }
                out[n] = e->id;
                n++;
            }
        }
    }
    return n;
}

// Item id in the list of entry key, or NULL
// Елемент id у списку запису key або NULL
TrkItem* TrkEnt_FindItem(s32 id, s32 key) {
    TrkItem* r = NULL;
    TrkEnt* v;
    RouteList* l;
    TrkItem* e;
    s32 i;

    v = TrkEnt_Get(key);
    if (v != NULL && (l = v->list) != NULL) {
        e = l->ents;
        for (i = 0; i < l->count; i++, e++) {
            if (e->id == id) {
                r = e;
                break;
            }
        }
    }
    return r;
}

// Length of the section p refers to, 16.16
// Довжина ділянки, на яку вказує p, 16.16
s32 SegRef_Length(SegLenRef* p) {
    s32 r = 0;
    TrackSeg* e;

    if (p->src->kind == 1) {
        r = p->val->unkC;
    } else {
        e = TrackSeg_Get(p->src->seg);
        if (e != NULL) {
            r = (e->len >> 6) << 16;
        }
    }
    return r;
}

s32 Racer_IsOffRoute(RouteMover* o);
extern s32 gHudRouteLimits[]; // distance threshold to a node by difficulty / поріг відстані до вузла за складністю

// State flags of object o: 0x80 — route of kind 1; 1 — moves against its section (bit 7 of slot->unk0) nearly
// parallel to the section direction while Racer_IsOffRoute returns 0; 2 — Racer_IsOffRoute returns nonzero; 0x10/0x40 —
// close to the junction ahead, its first/second neighbouring section is in the object's list
// Прапорці стану об'єкта o: 0x80 — маршрут виду 1; 1 — рухається проти своєї ділянки (біт 7 slot->unk0) майже
// паралельно її напрямку, а Racer_IsOffRoute повертає 0; 2 — Racer_IsOffRoute повертає не 0; 0x10/0x40 — поблизу
// розвилки попереду її перша/друга сусідня ділянка є в списку об'єкта
s32 Obj_RouteHudFlags(RouteMover* o) {
    s32 fl = (((u16*)&o->route.key)[1] == 1) << 7;
    s32 n;
    s32 id;
    s32 pair[3];
    RouteEntry* l;

    if (!Racer_IsOffRoute(o) && (o->slot->flags & 0x80) &&
        ABS(Vec3_DotS((s16*)o->moveDir, o->node->r1)) > 0xC000) {
        fl |= 1;
    }
    if (!(fl & 1) && Racer_IsOffRoute(o)) {
        fl |= 2;
    }
    if ((fl & 3) == 0 && ((u16*)&o->route.key)[1] == 0) {
        n = Route_NextJunction(&o->route, &id, 1);
        if (id != -1 && gHudRouteLimits[gGameState->difficulty] >= n) {
            l = Route_FindLinked(o->routeEnt, id);
            if (l != NULL && IdTables_CollectValsById(id, (u16)o->route.key, pair, 3) == 2) {
                if (Route_HasSeg(l, pair[0])) {
                    fl |= 0x10;
                }
                if (Route_HasSeg(l, pair[1])) {
                    fl |= 0x40;
                }
            }
        }
    }
    return fl;
}

s32 Plane_SignedDist(void* pt, u8* a, u8* b);

// Advances the cursor over the group's segments while point pt lies beyond the boundary of the next segment
// Просуває курсор по відрізках групи, поки точка pt лежить за межею наступного відрізка
Seg34* SegCursor_Advance(SegCursor* c, void* pt) {
    Seg34* cur;
    Seg34* last;
    Seg34* next;

    if (c == NULL) {
        return NULL;
    }
    cur = c->cur;
    last = &c->hdr->segs[c->grp->first + c->grp->count - 1];
    if (cur != last) {
        next = cur + 1;
        if (Plane_SignedDist(pt, next->a, next->b) > 0) {
            do {
                if (cur->idx >= last->idx) {
                    return cur;
                }
                cur = next;
                if (next->idx < last->idx) {
                    next = cur + 1;
                }
            } while (Plane_SignedDist(pt, next->a, next->b) > 0);
        }
    }
    return cur;
}

// Neighbour of group l past the end of the route (the side of greater pos, RouteLinkEnt.fwd; for an TrkLinks node —
// beyond boundary x): the list of its routes or NULL
// Сусід групи l за кінцем маршруту (бік більшого pos, RouteLinkEnt.fwd; для вузла TrkLinks — за межею x): список його
// маршрутів або NULL
RouteList* RouteGrp_FwdRoutes(RacerSub* unused, RouteList* l, s32 x) {
    s32 id = -1;
    RouteList* r = NULL;
    TrkEnt* o = TrkEnt_Get(l->blockId);
    TrkEnt* p;
    RouteLinkEnt* e;
    TrkLinks* t;
    TrkLink* y;

    if (o == NULL) {
        return r;
    }
    if (o->kind == 0) {
        e = IdTables_Find(l->blockId);
        if (e != NULL) {
            id = e->fwd;
        }
    } else {
        t = TrkLinks_Get(l->blockId);
        if (t != NULL) {
            if (o->pairB != 0) {
                y = TrkLinks_FindRoute(t, x);
                if (y == NULL) {
                    goto done;
                }
                if (y->dir > 0) {
                    id = y->link;
                    goto done;
                }
            }
            id = t->next;
        }
    }
done:
    p = TrkEnt_Get(id);
    if (p != NULL) {
        r = p->list;
    }
    return r;
}

// The same for the neighbour before the start of the route (the side of smaller pos, RouteLinkEnt.back)
// Те саме для сусіда перед початком маршруту (бік меншого pos, RouteLinkEnt.back)
RouteList* RouteGrp_BackRoutes(s32 unused, s32* idp, s32 x) {
    s32 id = -1;
    RouteList* r = NULL;
    TrkEnt* o = TrkEnt_Get(*idp);
    TrkEnt* p;
    RouteLinkEnt* e;
    TrkLinks* t;
    TrkLink* y;

    if (o == NULL) {
        return r;
    }
    if (o->kind == 0) {
        e = IdTables_Find(*idp);
        if (e != NULL) {
            id = e->back;
        }
    } else {
        t = TrkLinks_Get(*idp);
        if (t != NULL) {
            if (o->pairB == 0) {
                id = t->next;
            } else {
                y = TrkLinks_FindRoute(t, x);
                if (y == NULL) {
                    goto done;
                }
                if (y->dir > 0) {
                    id = t->next;
                } else {
                    id = y->link;
                }
            }
        }
    }
done:
    p = TrkEnt_Get(id);
    if (p != NULL) {
        r = p->list;
    }
    return r;
}

// Registers id in the gTrkSlots table with value val for side side. If id is already there: in two-side mode (bit 0x10
// in gGameState->raceMode) the other side adds its value (-1), otherwise -3. A new id goes into a free entry (1; the
// second side — 0, counter gNumTrkSlots, highest index gLastTrkSlot); without a free entry — 0
// Реєструє id у таблиці gTrkSlots зі значенням val для сторони side. Якщо id уже є: у режимі двох сторін (біт 0x10 у
// gGameState->raceMode) інша сторона дописує своє значення (-1), інакше -3. Новий id іде у вільний запис (1; друга
// сторона — 0, лічильник gNumTrkSlots, найбільший індекс gLastTrkSlot); без вільного запису — 0
s32 TrkSlot_Register(s32 id, s32 val, s32 side) {
    s32 free = -1;
    s32 i;

    for (i = 0; i < 6; i++) {
        if (gTrkSlots[i].id == id) {
            if ((gGameState->raceMode & 0x10) && side != gTrkSlots[i].side) {
                goto set;
            }
            return -3;
        }
        if (free == -1 && gTrkSlots[i].id == -1) {
            free = i;
        }
    }
    if (free == -1) {
        goto fail;
    }
    gTrkSlots[free].id = id;
    gTrkSlots[free].side = side;
    gTrkSlots[free].buf[side] = val;
    gTrkSlots[free].buf[side ^ 1] = 0;
    gNumTrkSlots++;
    if (free >= gLastTrkSlot) {
        gLastTrkSlot = free;
    }
    return 1;
set:
    gTrkSlots[i].buf[side] = val;
    return -1;
fail:
    return 0;
}

// Unregisters id for side side: if the other side still holds the entry, only clears its own value (returns the index
// if the entry passes to the other side, otherwise 6); if not — frees the entry (-1). The gRacers test has the same
// result both ways, and so it was in the original: GCC merged the branches, but the address &gRacers[side ^ 1] is still
// computed before the loop
// Знімає id з обліку для сторони side: якщо запис ще тримає інша сторона, лише очищає своє значення (повертає індекс,
// якщо запис переходить до іншої сторони, інакше 6); якщо ні — звільняє запис (-1). Перевірка gRacers дає однаковий
// результат в обох випадках, і так було в оригіналі: GCC злив гілки, але адреса &gRacers[side ^ 1] і далі обчислюється
// перед циклом
s32 TrkSlot_Release(s32 id, s32 side) {
    s32 i;

    for (i = 0; i <= gLastTrkSlot; i++) {
        if (gTrkSlots[i].id != -1 && gTrkSlots[i].id == id) {
            if (gTrkSlots[i].buf[side ^ 1] != 0) {
                gTrkSlots[i].buf[side] = 0;
                if (gRacers[side ^ 1] != NULL) {
                    if (gTrkSlots[i].side != side) {
                        goto keep;
                    }
                } else if (gTrkSlots[i].side != side) {
                    goto keep;
                }
                gTrkSlots[i].side = side ^ 1;
                return i;
            keep:
                return 6;
            }
            gTrkSlots[i].id = -1;
            gTrkSlots[i].buf[0] = 0;
            gTrkSlots[i].buf[1] = 0;
            gNumTrkSlots--;
            if (i >= gLastTrkSlot) {
                while (gLastTrkSlot != -1 && gTrkSlots[gLastTrkSlot].id == -1) {
                    gLastTrkSlot--;
                }
            }
            return -1;
        }
    }
    return -1;
}

// Picks one of the n positions at: an opponent (not a player, mode 2 in slot->unk1, speed < 0x83) takes the one that
// leads to the section of the last racer in its list unk3BE; otherwise — the one that leads to a random section from
// the linked route entry. Returns its index, or n - 2 if none fits (with no route entries and n == 2 — a random index)
// Вибирає одне з n положень at: суперник (не гравець, режим 2 в slot->unk1, швидкість < 0x83) бере те, що веде на
// ділянку останнього гонщика зі свого списку unk3BE; інакше — те, що веде на випадкову ділянку з пов'язаного запису
// маршруту. Повертає його індекс або n - 2, якщо жодне не підходить (без записів маршруту і з n == 2 — випадковий)
s32 Racer_PickBranch(RouteMover* o, RouteAt* at, s32 n) {
    s32 res = n - 2;
    s32 id = -1;
    RouteEntry* l;
    u32 k;
    s32 i;
    u16 v;
    Racer* r;

    if (o->id >= gGameState->numPlayers && (o->slot->classRank & 0xF) == 2 && o->speed < 0x83) {
        v = o->unk3BE[o->numHits - 1].id;
        if (v != 0xE0 && (v >> 5) == 0) {
            r = &gRacerTbl[v];
            if (r != NULL) {
                id = *(u16*)&r->route.key;
            }
        }
    }
    if (gRaceCfg.count != -1) {
        l = Route_FindLinked(o->routeEnt, at[0].list->forkId);
        if (l == NULL) {
            return res;
        }
        k = 0;
        if (l->count >= 2) {
            k = Rand_Next() % n;
        }
        for (i = 0; i < n; i++) {
            if (o->id >= gGameState->numPlayers && (o->slot->classRank & 0xF) == 2 && id != -1) {
                if (at[i].item->unkA == id) {
                    res = i;
                    break;
                }
            } else if (at[i].item->unkA == l->ids[k]) {
                res = i;
                break;
            }
        }
    } else if (n == 2) {
        res = Rand_Next() % n;
    }
    return res;
}

void Racers_UpdateVisible(void);
void Racers_StepMounting(void);
#ifndef PC_PORT
int strncmp(const char* a, const char* b, int n);
#endif
s32 TrkFile_Parse(s32 a, u16 id);
extern char gTagGrpt[]; // "GRPT"
extern char gTagSubt[]; // "SUBT"
extern char gTagSlct[]; // "SLCT"
extern char gTagXsih[]; // "XSIH"
extern char gTagXsdh[]; // "XSDH"
extern char gTagXsai[]; // "XSAI"
extern char gTagDist[]; // "DIST"
extern char gTagSeg[]; // "SEG_"
extern char gTagBgdt[]; // "BGDT"
extern char gTagBsdt[]; // "BSDT"
extern char gTagBzdt[]; // "BZDT"
extern char gTagNmbd[]; // "NMBD"
extern RouteList* P32 gTrkDataList; // first loaded track file / перший завантажений файл траси

// Registers track file a under id for side side and parses it. Returns 2 if id is outside the table; |result of
// TrkSlot_Register| if that result is not positive; 0 if TrkFile_Parse failed; otherwise 1. On success, if either
// player's racer has not finished yet (slot->unk28 == 0), calls the overlay code
// Реєструє файл траси a під id для сторони side і розбирає його. Повертає 2, якщо id поза таблицею; |результат
// TrkSlot_Register|, якщо він не додатний; 0, якщо TrkFile_Parse не вдалася; інакше 1. У разі успіху, якщо гонщик
// котрогось із гравців ще не фінішував (slot->unk28 == 0), викликає код оверлея
s32 TrkSlot_Load(s32 a, u16 id, s32 side) {
    s32 r;

    if (id >= gIdTables->tbl32Count) {
        return 2;
    }
    r = TrkSlot_Register(id, a, side);
    if (r <= 0) {
        return abs(r);
    }
    if (!TrkFile_Parse(a, id)) {
        return 0;
    }
    if (gPlayer1Racer != NULL || gPlayer2Racer != NULL) {
        if ((gPlayer1Racer != NULL && gPlayer1Racer->slot->finishTime == 0)
            || (gPlayer2Racer != NULL && gPlayer2Racer->slot->finishTime == 0)) {
            Racers_UpdateVisible();
            Racers_StepMounting();
        }
    }
    return 1;
}

// Parses the blocks of track file a (after the 0x6C header, up to 0x4000): each has a 4-letter tag and the size in word
// 1, data from +8; an unknown tag ends parsing. Binds the file to entry id and patches the BSDT points for tracks 11
// and 105. 0 — there is no entry id
// Розбирає блоки файлу траси a (після заголовка 0x6C, до 0x4000): кожен має тег із 4 літер і розмір у слові 1, дані з
// +8; невідомий тег завершує розбір. Прив'язує файл до запису id і латає точки BSDT для трас 11 і 105. 0 — запису id
// немає
s32 TrkFile_Parse(s32 a, u16 id) {
    RouteList* l;
    TrkEnt* o;
    u8* c;
    s32* ch;
    u8* end;
    Bsdt28* e;

    o = TrkEnt_Get(id);
    if (o == NULL) {
        return 0;
    }
    l = (RouteList*)(u32)a;
    c = (u8*)l + 0x6C;
    end = (u8*)l + 0x4000;
    for (; c < end; c += ch[1]) {
        ch = (s32*)c;
        if (strncmp((char*)ch, gTagGrpt, 4) == 0) {
            l->routes = (struct RouteEnt*)(c + 8);
        } else if (strncmp((char*)ch, gTagSubt, 4) == 0) {
            l->segs = (RouteSeg*)(c + 8);
        } else if (strncmp((char*)ch, gTagSlct, 4) == 0) {
            l->nodes = (RouteNode*)(c + 8);
        } else if (strncmp((char*)ch, gTagXsih, 4) == 0) {
            l->zones = (RouteZone*)(c + 8);
        } else if (strncmp((char*)ch, gTagXsdh, 4) == 0) {
            l->blocks = (RoadSect*)(c + 8);
        } else if (strncmp((char*)ch, gTagXsai, 4) == 0) {
            l->xsai = (Xsai14*)(c + 8);
        } else if (strncmp((char*)ch, gTagDist, 4) == 0) {
            l->marks = (struct RouteMark*)(c + 8);
        } else if (strncmp((char*)ch, gTagSeg, 4) == 0) {
            l->ents = (TrkItem*)(c + 8);
        } else if (strncmp((char*)ch, gTagBgdt, 4) == 0) {
            l->edges = (struct Edge14*)(c + 8);
        } else if (strncmp((char*)ch, gTagBsdt, 4) == 0) {
            l->zoneLines = (Bsdt28*)(c + 8);
        } else if (strncmp((char*)ch, gTagBzdt, 4) == 0) {
            l->zoneRefTbl = c + 8;
        } else if (strncmp((char*)ch, gTagNmbd, 4) == 0) {
            l->edgeList = (struct Edge18List*)(c + 8);
        } else {
            break;
        }
    }
    o->list = l;
    if (gTrkDataList == NULL) {
        gTrkDataList = l;
    }
    if ((gGameState->raceMode & 0x10) && l != NULL && l->blockId == 11) {
        e = &l->zoneLines[39];
        e->p0[0] = 0xB897B7D;
        e->p0[1] = -0xF23AC;
        e->p0[2] = 0x1538BC84;
        e = &l->zoneLines[10];
        e->p0[0] = 0xB775E29;
        e->p0[1] = -0xF44B7;
        e->p0[2] = 0x1515ACCF;
        e = &l->zoneLines[25];
        e->p0[0] = 0xB38FCEC;
        e->p0[1] = -0xF44B7;
        e->p0[2] = 0x15361E79;
        e = &l->zoneLines[34];
        e->p0[1] = e->p1[1];
    }
    if (l != NULL && l->blockId == 105) {
        e = &l->zoneLines[63];
        e->p0[0] = -0x12DBCE53;
        e->p0[1] = -0x1F9D800;
        e->p0[2] = -0x1438987C;
        e = &l->zoneLines[62];
        e->p1[0] = -0x12DBCE53;
        e->p1[1] = -0x1F9D800;
        e->p1[2] = -0x1438987C;
        e->p0[0] = -0x12F72736;
        e->p0[1] = -0x1F5C2B3;
        e->p0[2] = -0x1439B963;
        e = &l->zoneLines[61];
        e->p1[0] = -0x12F72736;
        e->p1[1] = -0x1F5C2B3;
        e->p1[2] = -0x1439B963;
        e->p0[0] = -0x13129AE3;
        e->p0[1] = -0x1F619E9;
        e->p0[2] = -0x1440E514;
    }
    return 1;
}

// The track file is moved from old to new: shifts by new - old the pointers of all objects standing on it (players,
// racers with trailers and models, lists gRacerList[2..6])
// Файл траси перенесено з old на new: зсуває на new - old вказівники всіх об'єктів, що стоять на ньому (гравці, гонщики
// з причепами й моделями, списки gRacerList[2..6])
void TrkFile_Relocate(s32 new, s32 old) {
    s32 d = new - old;
    s32 i;
    Player* pl;
    RacerList* list;
    Racer* r;
    Racer* m;
    RacerSub* q;

    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        pl = &gPlayers[i];
        if (pl->at[0] == old) {
            TrkBlock_Relocate((RouteObj*)((u8*)pl + 0xAC), d);
            Obj_RelocateZoneRefs((RouteObj*)pl, d);
        }
    }
    list = gRacerList;
    for (i = *list->lastIndex, r = list->first; i >= 0; i--, r = (Racer*)((u8*)r + list->stride)) {
        if (r->active != 0 && r->at.list == old) {
            TrkBlock_Relocate((RouteObj*)&r->id, d);
            Obj_RelocateZoneRefs((RouteObj*)r, d);
            if (r->partner != NULL && r->listNext != 0) {
                TrkBlock_Relocate((RouteObj*)&r->partner->id, d);
                Obj_RelocateZoneRefs((RouteObj*)r->partner, d);
            }
        }
        if ((r->model->u25C.animClass == 3 || r->model->u25C.animClass == 4) && r->model->active != 0
            && r->model->at.list == old) {
            m = r->model;
            TrkBlock_Relocate((RouteObj*)&m->id, d);
            Obj_RelocateZoneRefs((RouteObj*)m, d);
        }
        if (r->partner != NULL && r->listNext != 0 && (r->model->modelBits & 0x10)) {
            if (r->partner->model->u25C.animClass == 3 || r->partner->model->u25C.animClass == 4) {
                m = r->partner->model;
                if (m->active != 0 && m->at.list == old) {
                    TrkBlock_Relocate((RouteObj*)&m->id, d);
                    Obj_RelocateZoneRefs((RouteObj*)m, d);
                }
            }
        }
    }
    list = &gRacerList[2];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->id != 0 && m->at.list == old) {
            TrkBlock_Relocate((RouteObj*)&m->id, d);
            Obj_RelocateZoneRefs((RouteObj*)m, d);
        }
    }
    list = &gRacerList[3];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->id != 0 && m->at.list == old) {
            TrkBlock_Relocate((RouteObj*)&m->id, d);
            Obj_RelocateZoneRefs((RouteObj*)m, d);
        }
    }
    list = &gRacerList[4];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->id != 0 && m->at.list == old) {
            TrkBlock_Relocate((RouteObj*)&m->id, d);
            Obj_RelocateZoneRefs((RouteObj*)m, d);
        }
    }
    list = &gRacerList[5];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->id != 0 && m->at.list == old) {
            TrkBlock_Relocate((RouteObj*)&m->id, d);
        }
    }
    list = &gRacerList[6];
    for (i = *list->lastIndex, q = (RacerSub*)list->first; i >= 0; i--, q = (RacerSub*)((u8*)q + list->stride)) {
        if (q->id != 0 && (s32)q->at.list == old) {
            TrkBlock_Relocate((RouteObj*)q, d);
        }
    }
}

// Shifts pointer zoneList by d (after the block is moved in memory)
// Зсуває вказівник zoneList на d (після переміщення блоку в пам'яті)
void Obj_RelocateZoneRefs(RouteObj* o, s32 d) {
    u8* v = o->zoneList;

    if (v != NULL) {
        v += d;
    }
    o->zoneList = v;
}

// Adds d to the addresses of a track block; the four optional ones may be 0
// Додає d до адрес блока траси; чотири необов'язкові можуть бути 0
void TrkBlock_Relocate(RouteObj* o, s32 d) {
    s32 a = o->optPtrs[0];
    s32 b;
    s32 c;
    s32 e;

    o->ptrs[0] += d;
    o->ptrs[1] += d;
    o->ptrs[2] += d;
    o->ptrs[3] += d;
    if (a != 0) {
        a += d;
    }
    b = o->optPtrs[1];
    o->optPtrs[0] = a;
    if (b != 0) {
        b += d;
    }
    c = o->optPtrs[2];
    o->optPtrs[1] = b;
    if (c != 0) {
        c += d;
    }
    e = o->optPtrs[3];
    o->optPtrs[2] = c;
    if (e != 0) {
        e += d;
    }
    o->optPtrs[3] = e;
}

extern s32 gCopStartFlags;
s32 TrkSlot_Release(s32 id, s32 side);
void ObjPool_Free(void* o, s32 kind);

// Loads track file id for player side: 2 — not needed (id outside the table, no file, or the player or their racer is
// already on it), 0 — TrkFile_Parse failed, 1 — done. With two players the file is moved into a slot of gTrkSlots
// (TrkFile_Relocate), otherwise reset, and the visibility of the list objects is rechecked
// Завантажує файл траси id для гравця side: 2 — не треба (id поза таблицею, файлу немає або гравець чи його гонщик уже
// на ньому), 0 — TrkFile_Parse не вдалася, 1 — готово. У грі вдвох файл переносять у слот gTrkSlots
// (TrkFile_Relocate), інакше скидають і заново перевіряють видимість об'єктів списків
s32 TrkFile_LoadForPlayer(u16 id, s32 side) {
    TrkEnt* o;
    Racer* r;
    s32 k;
    s32 buf;
    RouteList* old;
    RacerList* list;
    s32 i;
    Racer* m;
    RacerSub* q;

    if (id < gIdTables->tbl32Count) {
        o = TrkEnt_Get(id);
        if (o != NULL && o->list != NULL) {
            r = gRacers[side];
            if (!((gPlayers[side].at[0] != 0 && ((RouteList*)(u32)gPlayers[side].at[0])->blockId == id)
                || (r != NULL && r->model->u25C.animClass < 3 && r->at.list != 0 && ((RouteList*)r->at.list)->blockId == id)
                || (r != NULL && (r->model->u25C.animClass == 3 || r->model->u25C.animClass == 4) && r->model->at.list != 0
                    && ((RouteList*)r->model->at.list)->blockId == id)
                || ((gGameState->raceMode & 1) && gPlayers[side].specialView != 0 && gCopStartFlags == 1))) {
                k = TrkSlot_Release(id, side);
                if (k >= 0 && gGameState->numPlayers == 2) {
                    if (k == 6) {
                        return 1;
                    }
                    buf = gTrkSlots[k].buf[gTrkSlots[k].side];
                    old = o->list;
                    if (!TrkFile_Parse(buf, id)) {
                        return 0;
                    }
                    TrkFile_Relocate(buf, (s32)old);
                    return 1;
                }
                o->list = NULL;
                if (gPlayer1Racer == NULL && gPlayer2Racer == NULL) {
                    return 1;
                }
                Racers_UpdateVisible();
                Racers_StepMounting();
                list = &gRacerList[2];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->id != 0 && (m->active = Obj_CheckVisible((RacerSub*)&m->id)) == 0) {
                        ObjPool_Free(&m->id, 2);
                    }
                }
                list = &gRacerList[3];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->id != 0 && (m->active = Obj_CheckVisible((RacerSub*)&m->id)) == 0) {
                        ObjPool_Free(&m->id, 3);
                    }
                }
                list = &gRacerList[4];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->id != 0 && (m->active = Obj_CheckVisible((RacerSub*)&m->id)) == 0) {
                        ObjPool_Free(&m->id, 4);
                    }
                }
                list = &gRacerList[5];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->id != 0 && (m->active = Obj_CheckVisible((RacerSub*)&m->id)) == 0) {
                        ObjPool_Free(&m->id, 5);
                    }
                }
                list = &gRacerList[6];
                for (i = *list->lastIndex, q = (RacerSub*)list->first; i >= 0;
                     i--, q = (RacerSub*)((u8*)q + list->stride)) {
                    if (q->id != 0 && (q->active = Obj_CheckVisible(q)) == 0) {
                        ObjPool_Free(q, 6);
                    }
                }
                return 1;
            }
        }
    }
    return 2;
}

// 1 if points e+0x14/0x1C and e+8/0x10 (x, z) lie on different sides of o (o+0xB8/0xC0) along the direction of segment
// o+0x154 (+0xE/+0x12). The sign of the product is checked by `((a ^ b) >> 31) != 0` — this way GCC gives slti, as in
// the original; `(a ^ b) < 0` gives srl (match 2026-10-30)
// 1, якщо точки e+0x14/0x1C і e+8/0x10 (x, z) лежать по різні боки від o (o+0xB8/0xC0) уздовж напрямку відрізка o+0x154
// (+0xE/+0x12). Знак добутку перевіряє `((a ^ b) >> 31) != 0` — так GCC дає slti, як в оригіналі; `(a ^ b) < 0` дає srl
// (збіг 2026-10-30)
s32 Obj_SegmentSidesDiffer(u8* o, u8* e) {
    s32 d[2];
    s32 a;
    s32 b;

    d[0] = *(s16*)(*(u8* P32*)(o + 0x154) + 0xE) << 4;
    d[1] = *(s16*)(*(u8* P32*)(o + 0x154) + 0x12) << 4;
    a = Fix_MulInl(d[0], *(s32*)(o + 0xB8) - *(s32*)(e + 0x14)) + Fix_MulInl(d[1], *(s32*)(o + 0xC0) - *(s32*)(e + 0x1C));
    b = Fix_MulInl(d[0], *(s32*)(o + 0xB8) - *(s32*)(e + 8)) + Fix_MulInl(d[1], *(s32*)(o + 0xC0) - *(s32*)(e + 0x10));
    return ((a ^ b) >> 31) != 0;
}

// Interval of the junction the object is at; -1 — it is not at a junction
// Проміжок перехрестя, на якому стоїть об'єкт; -1 — об'єкт не на перехресті
s32 Obj_FindInterval(RouteObj* o) {
    s32 r = -1;
    void* e;

    if (o != NULL) {
        if (o->keyType != 1) {
            return r;
        }
        e = TrkLinks_Get(o->list->blockId);
        if (e != NULL) {
            r = Route_FindInterval(o->pos, e, 0, 0, r);
        }
    }
    return r;
}

s32 Obj_LocateAtJunction(RouteObj* o, RouteTrack* a, RouteAtRaw* b, s32 c);
s32 Route_UpdateZone(RouteAt* a, RoutePos* b, RouteTrack* c, s32 d);

// Updates the object's movement along the route (reset == 1 — from scratch); 1 if the object was or is on a node with
// flag 1
// Оновлює рух об'єкта маршрутом (reset == 1 — з нуля); 1, якщо об'єкт був або є на вузлі з прапорцем 1
u8 Route_UpdateMove(RouteObj* o, s32 reset, RouteAtRaw* b, s32 c) {
    s32 had = 0;
    s32 r;

    if (o->trk.sect != 0) {
        had = o->trk.flags & 1;
    }
    if (reset == 1) {
        o->trk.sect = 0;
        o->trk.zone = NULL;
        o->trk.seg = 0;
        o->trk.node = 0;
    }
    if (o->keyType == 1) {
        if (o->trk.zone != NULL && o->trk.zone->block >= 0) {
            o->trk.zone = NULL;
        }
        r = Obj_LocateAtJunction(o, &o->trk, b, c);
    } else {
        if (o->trk.zone != NULL && o->trk.zone->block < 0) {
            o->trk.zone = NULL;
        }
        r = Route_UpdateZone((RouteAt*)&o->list, (RoutePos*)&o->route, &o->trk, c);
        if (b != NULL) {
            b->unkC = 0;
        }
    }
    if (o->trk.sect != 0 && ((o->trk.flags & 1) || had)) {
        r = 1;
    }
    return r;
}

// Finds the road zones for the object's place; reset clears the old ones first
// Знаходить зони дороги для місця об'єкта; reset спершу скидає попередні
void Obj_UpdateZones(RouteObj* o, s32 reset, s32 x) {
    if (reset == 1) {
        Mem_Set32(&o->zoneList, 0, 12);
    }
    if (o->keyType == 1) {
        o->zoneList = NULL;
        if (o->zoneRef == (ZoneRef*)-1) {
            o->zoneRef = NULL;
        }
        Obj_FindRouteEdge(o, x);
    } else {
        o->zoneRef = NULL;
        if (o->zoneList == (u8*)-1) {
            o->zoneList = NULL;
        }
        Obj_SetNodeZoneRefs(o);
    }
}

// Object step on the route: updates the movement, switches to the neighbouring route if needed
// and sets flag 0x40 if the object is on a node
// Крок об'єкта на маршруті: оновлює рух, за потреби переходить на сусідній маршрут
// і ставить прапорець 0x40, якщо об'єкт на вузлі
void RouteObj_Step(RouteObj* o) {
    RouteAtRaw tmp;
    s32 r;
    s32 hit;

    r = Obj_FindInterval(o);
    hit = Route_UpdateMove(o, 0, &tmp, r);
    if ((o->id >> 5) < 2 && ((o->trk.flags & 0x20) || (o->trk.sect != 0 && (o->trk.flags & 1)))
        && o->keyType == 1 && o->unk14C[1] == 1 && tmp.unkC != 0 && o->seg != tmp.unk8 && tmp.unk4 != NULL
        && tmp.unk4[1] == o->unk14C[1]) {
        Mem_Copy32(&o->list, &tmp, sizeof(tmp));
        RoutePos_FromAt(o->moveDir, (RouteAt*)&o->list, (RoutePos*)&o->route);
    }
    if (o->trk.flags & 0x41) {
        hit = 1;
    }
    Obj_UpdateZones(o, 0, r);
    o->trk.flags |= -hit & 0x40;
}

// For each object of the list in the scratchpad (0x1F800000 — the end) — RouteObj_Step (and for o->partner); for an
// object with bit 0x800 in unk238 sets bit 0x40 in flags
// Для кожного об'єкта списку в scratchpad (0x1F800000 — кінець) — RouteObj_Step (і для o->partner); об'єкту з бітом
// 0x800 в unk238 ставить біт 0x40 у flags
void Obj_StepRouteAll(void) {
    RouteMover* P32* pp;
    RouteMover* o;

    for (pp = (RouteMover* P32*)0x1F800004; o = *pp, pp < *(RouteMover* P32* P32*)0x1F800000; pp++) {
        RouteObj_Step((RouteObj*)o);
        if (o->partner != NULL) {
            RouteObj_Step((RouteObj*)o->partner);
        }
        if (o->unk238 & 0x800) {
            o->flags |= 0x40;
        }
    }
}

// The road block (RoadSect) at the edge of route section id in list l (only for l with one neighbour in the edge
// direction, unk10 == 1, unkC == 0): the first zone of the section if the TrkLink boundary leads forward (unk2 > 0),
// otherwise the last one; *dir — the boundary direction. NULL — there is no block
// Блок дороги (RoadSect) на краю ділянки маршруту id у списку l (лише для l з одним сусідом за напрямком ребра, unk10
// == 1, unkC == 0): перша зона ділянки, якщо межа TrkLink веде вперед (unk2 > 0), інакше остання; *dir — напрямок межі.
// NULL — блоку немає
RoadSect* RouteList_EdgeBlock(RouteList* l, s32 id, s32* dir) {
    TrkLinks* t = NULL;
    RoadSect* res = NULL;
    TrkLink* lk;
    RouteEnt* r;
    RouteSeg* seg;
    RouteZone* z;

    if (l != NULL && l->keyType == 1 && l->isFork == 0) {
        t = TrkLinks_Get(l->blockId);
    }
    if (t != NULL) {
        lk = TrkLinks_FindRoute(t, id);
        if (lk != NULL) {
            r = (RouteEnt*)RouteList_FindRoute((RouteFinder*)l, id);
            if (r != NULL) {
                seg = &l->segs[r->seg];
                if (seg != NULL) {
                    if (lk->dir > 0) {
                        z = &l->zones[seg->firstZone];
                    } else {
                        z = &l->zones[seg->firstZone + seg->numZones - 1];
                    }
                    if (z->block >= 0) {
                        *dir = lk->dir;
                        res = &l->blocks[z->block];
                    }
                }
            }
        }
    }
    return res;
}

// RouteList.edgeList
typedef struct Edge18List {
    /* 0x00 */ u8 pad0[2];
    /* 0x02 */ s16 count;
    /* 0x04 */ Edge18 ent[1];
} Edge18List;

// The edge from the object's route list that connects the two nearest nodes (via Route_FindInterval), or NULL
// Ребро зі списку маршруту об'єкта, що з'єднує два найближчі вузли (за Route_FindInterval), або NULL
Edge18* Route_FindEdge(RouteObj* o) {
    s32 r = -1;
    s32 i;
    void* t;
    TrkLink* P32 n1;
    TrkLink* P32 n2;
    Edge18List* l;
    Edge18* e;

    if (o != NULL) {
        if (o->active == 0) {
            return NULL;
        }
        if (o->list == NULL || o->list->edgeList == NULL) {
            return NULL;
        }
        t = TrkLinks_Get(o->list->blockId);
        if (t != NULL) {
            r = Route_FindInterval(o->pos, t, &n1, &n2, r);
        }
        if (r < 0) {
            return NULL;
        }
        l = o->list->edgeList;
        for (i = 0, e = l->ent; i < l->count; e++, i++) {
            if ((e->a == n1->id && e->b == n2->id) || (e->b == n1->id && e->a == n2->id)) {
                return e;
            }
        }
    }
    return NULL;
}

typedef struct {
    /* 0x0 */ s16 kind; // 0 — on the road, 1 — on the roadside, 4 — beyond the edge / 0 — на дорозі, 1 — на узбіччі, 4 — за межею
    /* 0x2 */ s16 unk2;
    /* 0x4 */ s32 w;
} RoadHit;

// Compares |x| with the road width w and the width with roadside w2, interpolated between the cross-sections sa and sb
// (t — 16.16): |x| not less than both — out->kind 0 and result 1, not less than w2 but less than w — kind 1, less than
// w2 — kind 4
// Matched 2026-12-16: the sides a and b are picked with ternaries (ka == 2 ? &sa->side[1] : &sa->side[0]); with an
// assignment plus if the register allocation of ABS(x) differed
// Порівнює |x| із шириною дороги w і шириною з узбіччям w2, інтерпольованими між перетинами sa і sb (t — 16.16): |x| не
// менше за обидві — out->kind 0 і результат 1, не менше за w2, але менше за w — kind 1, менше за w2 — kind 4
// Збіг 2026-12-16: боки a і b вибираються тернарними виразами (ka == 2 ? &sa->side[1] : &sa->side[0]); із
// присвоєнням та if розподіл регістрів у ABS(x) відрізнявся
s32 Road_ClassifyOffset(RoadSect* sa, RoadSect* sb, s32 t, s32 x, s32 ka, s32 kb, s32 sgn, RoadHit* out) {
    s32 res = 0;
    RoadSide* a;
    RoadSide* b;
    s32 w;
    s32 w2;
    s32 wa;
    s32 wb;

    if ((x ^ sgn) < 0) {
        x = 0;
    }
    x = ABS(x);
    a = ka == 2 ? &sa->side[1] : &sa->side[0];
    b = kb == 2 ? &sb->side[1] : &sb->side[0];
    w = Fix_Lerp(t, ABS(a->w), ABS(b->w));
    w2 = w;
    wa = ABS(a->w);
    wb = ABS(b->w);
    if (a->n > 0 || b->n > 0) {
        if (a->n != 0) {
            wa = ABS(a->w2);
        }
        if (b->n != 0) {
            wb = ABS(b->w2);
        }
        w2 = Fix_Lerp(t, wa, wb);
    }
    if (x >= ABS(w2)) {
        if (x >= ABS(w)) {
            res |= 1;
            out->w = w;
            out->unk2 = 0;
            out->kind = 0;
        } else {
            out->w = w2;
            out->unk2 = a->unk12;
            out->kind = 1;
        }
    } else {
        out->unk2 = 1;
        out->w = 0;
        out->kind = 4;
    }
    return res;
}

// Linear interpolation a..b with coefficient t (16.16)
// Лінійна інтерполяція a..b з коефіцієнтом t (16.16)
s32 Fix_Lerp(s32 t, s32 a, s32 b) {
    return Fix_MulInl(0x10000 - t, a) + Fix_MulInl(t, b);
}

// What lies at lateral offset v of road block t on the side of kind: out gets the surface kind and its parameter. 1 —
// beyond the road
// Що лежить на бічному зміщенні v блока дороги t з боку kind: в out — вид поверхні та її параметр. 1 — за межами дороги
s32 RoadSect_Classify(RoadSect* t, s32 v, s32 kind, s16* out) {
    RoadSide* p;
    s32 r = 0;
    s32 lim;
    s32 far;
    s32 near;

    v = ABS(v);
    if (kind == 2) {
        p = &t->side[1];
    } else {
        p = &t->side[0];
    }
    far = p->w;
    near = p->unk48;
    lim = far;
    if (p->unk6 > 0 && v < ABS(near)) {
        s16 b = p->unk52;
        out[0] = 5;
        out[1] = b;
    } else {
        if (p->n > 0) {
            lim = p->w2;
        }
        if (v >= ABS(lim)) {
            if (v >= ABS(far)) {
                r |= 1;
                out[1] = 0;
                out[0] = 0;
            } else {
                s16 b = p->unk12;
                out[0] = 1;
                out[1] = b;
            }
        } else {
            out[1] = 1;
            out[0] = 4;
        }
    }
    return r;
}

s32 RoadSect_InterpState(RoadSect* sa, RouteZone* z, s32 da, s32 db, RoadSect* sb, s32 x, s32 t, RouteTrack* out, s32 sgn);

// Position of object o on the road between the two nearest boundaries of node e: the route section between them, the
// node and the projections onto it (at), the zone and the pair of road sections from XSAI and the fraction t of the way
// along the section; fills a (RoadSect_InterpState), and b with the route position if the route is of kind 1
// Положення об'єкта o на дорозі між двома найближчими межами вузла e: ділянка маршруту між ними, вузол і проєкції на
// нього (at), зона й пара ділянок дороги з XSAI і частка t шляху по ділянці; заповнює a (RoadSect_InterpState), а b —
// положенням на маршруті, якщо маршрут виду 1
u8 Obj_LocateOnRoad(RouteObj* o, TrkLinks* e, RouteTrack* a, RouteAt* b, s32 c) {
    RouteAt at;
    s16 dir[3];
    RoutePos rp;
    TrkLink* P32 n1;
    TrkLink* P32 n2;
    s32 sgn;
    RouteGroup* P32 found;
    s32 x;
    s32 y;
    RouteSeg* seg;
    RouteNode* node;
    RoadSect* sa;
    RoadSect* sb;
    RouteZone* z;
    s32 da;
    s32 db;
    RouteList* l;
    Xsai14* xs;
    s32 len;
    s32 t;
    s32 r;

    seg = NULL;
    node = NULL;
    sa = NULL;
    sb = NULL;
    z = NULL;
    da = 0;
    db = 0;
    sgn = 1;
    l = o->list;
    t = 0;
    if (e == NULL || l->xsai == NULL) {
        goto done;
    }
    if (Route_FindInterval(o->pos, e, &n1, &n2, c) < 0) {
        goto done;
    }
    seg = (RouteSeg*)TrkGrp_FindEntry((TrkDataAt*)&o->list, n1->id, n2->id, &sgn, &found);
    len = seg->unkC;
    Mem_Copy32(&at, &o->list, 0x20);
    at.seg = seg;
    at.node = &l->nodes[seg->first];
    node = Route_AdvanceTo((RacerSub*)&o->id, &at, (s32*)o->pos);
    RouteNode_Project((s32*)o->pos, node, &x, &y);
    if (e->count == 2) {
        x = ABS(x);
    }
    at.side = x;
    at.along = y;
    dir[0] = node->r1[0];
    dir[1] = node->r1[1];
    dir[2] = node->r1[2];
    RoutePos_FromAt((u8*)dir, &at, &rp);
    if (seg->firstZone < 0) {
        goto done;
    }
    z = &l->zones[seg->firstZone];
    xs = &l->xsai[seg->firstZone];
    if (xs->sectA == -1 || xs->sectB == -1) {
        goto done;
    }
    if (n1->id == xs->idA && n2->id == xs->idB) {
        da = n1->dir;
        db = n2->dir;
        sa = &(l->blocks)[xs->sectA];
        sb = &(l->blocks)[xs->sectB];
    } else {
        sa = &(l->blocks)[xs->sectB];
        sb = &(l->blocks)[xs->sectA];
        da = n2->dir;
        db = n1->dir;
    }
    t = Fix_SDivInl(Clamp0(rp.pos, len), len);
done:
    if (sa != NULL) {
        r = RoadSect_InterpState(sa, z, da, db, sb, x, t, a, sgn);
        if (b != NULL) {
            if (at.route->hi == 1) {
                b->list = at.list;
                b->route = at.route;
                b->seg = seg;
                b->node = node;
                b->side = x;
                b->along = y;
                b->grp = at.grp;
                b->item = found;
            } else {
                b->node = NULL;
            }
        }
    } else {
        r = 1;
        a->sect = 0;
        a->flags &= ~0xF;
        if (b != NULL) {
            b->node = NULL;
        }
    }
    return r;
}

// Finds between which boundaries of t pos lies: the first boundary i such that pos is behind it (<= 0) and ahead of
// the next one. hint >= 0 — a ready boundary number. a/b get the boundaries; returns the number or -1
// Знаходить, між якими межами t лежить pos: перша межа i, від якої pos позаду (<= 0), а від наступної — попереду.
// hint >= 0 — готовий номер межі. У a/b — межі; повертає номер або -1
s32 Route_FindInterval(void* pos, TrkLinks* t, TrkLink* P32* a, TrkLink* P32* b, s32 hint) {
    s32 d[4];
    s16 v[3];
    s32 idx = -1;
    s32 nb = 0;
    s32 i;
    TrkLink* e;

    if (hint >= 0 && hint < t->count) {
        idx = hint;
        i = idx;
        if (idx < t->count - 1) {
            nb = idx + 1;
        }
    } else {
        for (i = 0; i < t->count; i++) {
            e = &t->ents[i];
            v[0] = -e->n[2];
            v[1] = e->n[1];
            v[2] = e->n[0];
            d[i] = Plane_SignedDist(pos, (u8*)v, (u8*)e->pt);
        }
        for (i = 0; i < t->count; i++) {
            nb = 0;
            if (i < t->count - 1) {
                nb = i;
                nb++;
            }
            idx++;
            if (d[i] <= 0 && d[nb] > 0) {
                break;
            }
        }
    }
    if (idx < 0) {
        return idx;
    }
    if (a != NULL) {
        *a = &t->ents[i];
    }
    if (b != NULL) {
        *b = &t->ents[nb];
    }
    return idx;
}

s32 Road_ClassifyOffset(RoadSect* sa, RoadSect* sb, s32 t, s32 x, s32 ka, s32 kb, s32 sgn, RoadHit* out);

// Fills the movement state out between cross-sections sa and sb (t — the fraction of the way, 16.16): the road side by
// the signs of da and db, the interpolated edge width in ent[1], unk34 — from unk4 of the cross-sections, the lower 4
// bits of flags hold the result of Road_ClassifyOffset for point x (its output is in out->unk14); z — the route zone.
// Returns 0
// Заповнює стан руху out між перетинами sa і sb (t — частка шляху, 16.16): бік дороги за знаками da і db,
// інтерпольована ширина краю в ent[1], unk34 — з unk4 перетинів, у молодших 4 бітах flags — результат
// Road_ClassifyOffset для точки x (її вихідні дані — в out->unk14); z — зона маршруту. Повертає 0
s32 RoadSect_InterpState(RoadSect* sa, RouteZone* z, s32 da, s32 db, RoadSect* sb, s32 x, s32 t, RouteTrack* out, s32 sgn) {
    RoadSide* a;
    RoadSide* b;
    s32 ka;
    s32 kb;
    RoadLanes tmp;
    s32 res;
    s32 v;

    if (da > 0) {
        a = &sa->side[0];
        ka = 1;
    } else {
        a = &sa->side[1];
        ka = 2;
    }
    if (db > 0) {
        b = &sb->side[1];
        kb = 2;
    } else {
        b = &sb->side[0];
        kb = 1;
    }
    tmp.unk0 = Fix_Lerp(t, ABS(a->w), ABS(b->w));
    tmp.numLanes = a->numLanes;
    res = Road_ClassifyOffset(sa, sb, t, x, ka, kb, sgn, (RoadHit*)out->hit);
    v = Fix_Lerp(t, sa->unk4, sb->unk4);
    out->ent[0].unk0 = 0;
    out->ent[0].numLanes = 0;
    out->ent[1].unk0 = tmp.unk0;
    out->ent[1].numLanes = tmp.numLanes;
    out->laneWidth = v;
    out->sect = (s32)sa;
    out->zone = z;
    out->seg = (s32)sb;
    out->node = (s32)z;
    out->flags = (out->flags & ~0xF) | res;
    return 0;
}

// Looks for the object among the routes of its junction; if it is on none of them, clears a and b->unkC
// Шукає об'єкт серед маршрутів його перехрестя; якщо його немає на жодному, очищає a та b->unkC
s32 Obj_LocateAtJunction(RouteObj* o, RouteTrack* a, RouteAtRaw* b, s32 c) {
    u8 r = 0;
    RouteList* p = o->list;
    s32 v = 0;
    TrkLinks* e;

    if (o->unk14C[1] == 1) {
        e = TrkLinks_Get(p->blockId);
        if (e != NULL) {
            r = Obj_LocateOnRoad(o, e, a, (RouteAt*)b, c);
            v = a->sect;
        }
    }
    if (v == 0) {
        a->sect = 0;
        a->flags &= ~0xF;
        if (b != NULL) {
            b->unkC = 0;
        }
    }
    return r;
}

// Route zone for position b: clamps the position to the first and the last node of the section, keeps the current zone
// c->zone if the position is within it, otherwise searches among the section's zones (by the upper 16 bits). Copies the
// zone block into the tail of c (0x1C..0x34) and computes the RoadSect_Classify flags. Returns 1 if it searched
// Зона маршруту для позиції b: позицію обмежує першим і останнім вузлом ділянки, поточну зону c->zone лишає, якщо
// позиція в її межах, інакше шукає серед зон ділянки (за старшими 16 бітами). Блок зони копіює в хвіст c (0x1C..0x34) і
// рахує прапорці RoadSect_Classify. Повертає 1, якщо шукав
s32 Route_UpdateZone(RouteAt* a, RoutePos* b, RouteTrack* c, s32 d) {
    s32 n = 0;
    s32 fl = 0;
    RoadSect* res = NULL;
    s32 ret = 0;
    RouteList* list = a->list;
    RouteSeg* seg = a->seg;
    RouteNode* node = a->node;
    RouteZone* cur;
    RouteNode* last;
    s32 pos;
    s32 v;
    s32 i;

    if (a->route->hi == 0) {
        n = seg->numZones;
        if (n < 0) {
            n = 0;
        }
    }
    cur = c->zone;
    last = &list->nodes[seg->first + seg->count - 1];
    pos = b->pos;
    v = a->side;
    if ((node->idx == 0 && pos < node->start) || (node == last && node->start + node->len < pos)) {
        s32 st = node->start;
        s32 end = st + node->len;

        pos = b->pos;
        pos = end < pos ? end : pos;
        pos = st < pos ? pos : st;
    }
    if (n == 0 || c->sect == 0) {
        cur = NULL;
    }
    if (cur != NULL) {
        if (cur->start <= b->pos && b->pos <= cur->end && cur->block >= 0) {
            res = (RoadSect*)(u32)c->sect;
        } else {
            cur = NULL;
        }
    }
    if (n > 0 && cur == NULL) {
        for (i = 0; i < n; i++) {
            RouteZone* z = &list->zones[seg->firstZone + i];

            if ((pos >> 16) < (z->start >> 16)) {
                continue;
            }
            if ((z->end >> 16) < (pos >> 16)) {
                continue;
            }
            cur = z;
            if (z->block >= 0) {
                res = &list->blocks[z->block];
            } else {
                res = NULL;
            }
            break;
        }
        ret = 1;
    }
    if (res != NULL) {
        c->laneWidth = res->unk4;
        c->ent[1].unk0 = res->side[1].w;
        c->ent[1].numLanes = res->side[1].numLanes;
        c->ent[0].unk0 = res->side[0].w;
        c->ent[0].numLanes = res->side[0].numLanes;
        fl = RoadSect_Classify(res, v, v >= 0 ? 2 : 1, c->hit);
    }
    c->sect = (s32)res;
    c->zone = cur;
    c->seg = 0;
    c->node = 0;
    c->flags = (c->flags & ~0xF) | fl;
    return ret;
}

// Puts into zoneList the pairs {first ZoneRef, count} of the current route node (RouteNode.zoneRefs)
// Ставить у zoneList пари {перший ZoneRef, кількість} поточного вузла маршруту (RouteNode.zoneRefs)
void Obj_SetNodeZoneRefs(RouteObj* o) {
    o->zoneList = o->node->zoneRefs[0];
}

// Route graph edge (0x14 bytes), RouteList.edges
// Ребро графа маршруту (0x14 байт), RouteList.edges
typedef struct Edge14 {
    /* 0x00 */ u8 unk0;
    /* 0x01 */ u8 pad1;
    /* 0x02 */ u8 kind; // 1 — an edge between nodes / 1 — ребро між вузлами
    /* 0x03 */ u8 node; // for a == 0xFF — the node / для a == 0xFF — вузол
    /* 0x04 */ u16 unk4;
    /* 0x06 */ u8 unk6;
    /* 0x07 */ u8 pad7;
    /* 0x08 */ u8 a; // edge ends (node ids), 0xFF — none / кінці ребра (id вузлів), 0xFF — немає
    /* 0x09 */ u8 b;
    /* 0x0A */ u8 padA[0x14 - 0xA];
} Edge14;

// RouteObj + 0x1EC: the found edge
// RouteObj + 0x1EC: знайдене ребро
typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ u16* P32 p; // &v or NULL / &v або NULL
    /* 0x8 */ u16 v;
    /* 0xA */ u8 a;
    /* 0xB */ u8 b;
} Hit1EC;

// Searches the first (at most 3) edges of object o's route graph for an edge of kind 1 between the two nearest nodes
// (Route_FindInterval with x) or an edge without ends (a == 0xFF) that leads to the found node; copies the found one
// into o + 0x1EC (Hit1EC), otherwise resets Hit1EC.p
// Шукає серед перших (не більше 3) ребер графа маршруту об'єкта o ребро виду 1 між двома найближчими вузлами
// (Route_FindInterval з x) або ребро без кінців (a == 0xFF), що веде до знайденого вузла; знайдене копіює в o + 0x1EC
// (Hit1EC), інакше скидає Hit1EC.p
void Obj_FindRouteEdge(RouteObj* o, s32 x) {
    s32 r = -1;
    s32 found = 0;
    Hit1EC* h;
    void* t;
    TrkLink* P32 n1;
    TrkLink* P32 n2;
    RouteList* l;
    Edge14* e;
    s32 n;
    s32 i;

    if (o == NULL) {
        return;
    }
    h = (Hit1EC*)&o->zoneList;
    t = TrkLinks_Get(o->list->blockId);
    if (t != NULL) {
        r = Route_FindInterval(o->pos, t, &n1, &n2, x);
    }
    if (r < 0) {
        return;
    }
    l = o->list;
    n = l->numEdges < 4 ? l->numEdges : 3;
    e = l->edges;
    if (e != NULL && n > 0) {
        for (i = 0; i < n; e++, i++) {
            if (e->kind != 1) {
                continue;
            }
            if (e->a != 0xFF) {
                if ((e->a == n1->id && e->b == n2->id) || (e->b == n1->id && e->a == n2->id)) {
                    found = 1;
                    break;
                }
            } else if (r == e->node) {
                found = 1;
                break;
            }
        }
    }
    if (!found) {
        h->p = NULL;
        return;
    }
    h->p = &h->v;
    h->a = e->unk0;
    h->v = e->unk4;
    h->b = e->unk6;
}

// Route entry by id, or NULL
// Запис маршруту за id або NULL
RouteEntry* Route_Find(s32 id) {
    s32 i;
    RouteEntry* r = NULL;

    for (i = 0; i < gRaceCfg.count; i++) {
        if (gRaceCfg.ents[i].id == id) {
            r = &gRaceCfg.ents[i];
            break;
        }
    }
    return r;
}

// Searches for id in list l: l itself or the linked gRaceCfg entry
// Шукає id у списку l: сам l або пов'язаний запис gRaceCfg
RouteEntry* Route_FindLinked(RouteEntry* l, s32 id) {
    RouteEntry* r = NULL;
    s32 i;
    s32 j;

    if (gRaceCfg.count == -1) {
        return r;
    }
    if (l != NULL && id != -1) {
        if (l->id == id) {
            r = l;
        } else {
            for (i = 0; i < l->count; i++) {
                if (l->links[i] == id) {
                    for (j = 0; j < gRaceCfg.count; j++) {
                        if (gRaceCfg.ents[j].id == id) {
                            r = &gRaceCfg.ents[j];
                            break;
                        }
                    }
                }
            }
        }
    }
    return r;
}

// The first gRaceCfg entry whose list contains id
// Перший запис gRaceCfg, у списку якого є id
RouteEntry* Route_FindByDir(s32 id) {
    s32 i;
    RouteEntry* r = NULL;
    RouteEntry* e;

    for (i = 0; i < gRaceCfg.count; i++) {
        e = &gRaceCfg.ents[i];
        if (Route_FindDir(e, id)) {
            r = e;
            break;
        }
    }
    return r;
}

// Whether entry p has segment id
// Чи має запис p сегмент id
s32 Route_HasSeg(RouteEntry* p, s32 id) {
    s32 r = 0;
    s32 i;

    if (p != NULL && id >= 0) {
        for (i = 0; i < p->count; i++) {
            if (p->ids[i] == id) {
                r = 1;
                break;
            }
        }
    }
    return r;
}

// The first gRaceCfg entry, including the extra one at index count, whose list contains id
// Перший запис gRaceCfg (разом із додатковим записом за індексом count), у списку якого є id
RouteEntry* Route_FindBySeg(s32 id) {
    s32 i;
    RouteEntry* r = NULL;
    RouteEntry* e;

    for (i = 0; i < gRaceCfg.count + 1; i++) {
        e = &gRaceCfg.ents[i];
        if (Route_HasSeg(e, id)) {
            r = e;
            break;
        }
    }
    return r;
}
