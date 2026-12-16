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
                Racer* r = &gRacerTbl[o->unk0]; // o->unk0 here is the racer index (type 0) / o->unk0 тут — індекс гонщика (тип 0)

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
                    if (o->unk0 < gGameState->numPlayers) {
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
                Racer* r = &gRacerTbl[o->unk0];

                r->markNode = node;
            }
        }
    }
    o->trk.flags &= ~0x80;
    return node;
}

// If unk150->unk6 changed after Route_AdvanceTo, route.dir is reset to ±5 (the sign is kept)
// Якщо після Route_AdvanceTo змінилося unk150->unk6, route.dir скидається до ±5 (знак зберігається)
void Obj_SyncRoute(Unk36614* p) {
    s16 old = p->unk150->unk6;
    RouteNode* lim = p->unk154;
    RouteNode* r = Route_AdvanceTo((RacerSub*)&p->unkAC, (RouteAt*)&p->unk148, (s32*)p->unkB8);
    s32 v = p->route.dir;
    s32 mask = p->unk150->unk6 == old ? -1 : 0;
    s32 sign = -5;
    s32 d;

    if (v > 0) {
        sign = 5;
    }
    d = p->route.dir > 0 ? p->route.dir - 5 : p->route.dir + 5;
    p->route.dir = sign + (mask & d);
    RouteNode_Project((s32*)p->unkB8, r, &p->unk158, &p->unk15C);
    RoutePos_FromAt(p->unk1C2, (RouteAt*)&p->unk148, &p->route);
    if (r == lim) {
        p->flags &= ~0x40;
    } else {
        p->flags |= 0x40;
    }
}

// Movement step of racer r. The predicted point unkF4 lies ahead along unk204[2]: from r->x by unk134 if bits 0x600 of
// unk238 are set, otherwise from unk1F8 by twice that step. Route_AdvanceTo moves the route position to that point and
// the resulting node goes into unk100. Then positions the linked object m (r->unk358), offset from r along unk204[0]
// (from r->x, or from unk1F8 moved one step ahead), and updates m's route
// Крок руху гонщика r. Прогнозна точка unkF4 лежить попереду вздовж unk204[2]: від r->x на unk134, якщо встановлено
// біти 0x600 unk238, інакше від unk1F8 на подвоєний крок. Route_AdvanceTo переводить положення на маршруті до цієї
// точки, а отриманий вузол іде в unk100. Далі ставить пов'язаний об'єкт m (r->unk358) зі зміщенням від r уздовж
// unk204[0] (від r->x або від unk1F8, просунутого на крок уперед) й оновлює маршрут m
void Racer_StepMove(Racer* r) {
    RouteAt at;
    s32 fl;
    Racer* m;

    at.list = (Ent20List*)r->at.list;
    at.route = (RouteEnt*)r->at.route;
    at.seg = (RouteSeg*)r->at.seg;
    at.node = (RouteNode*)r->at.node;
    at.grp = NULL;
    at.item = NULL;
    at.unk10 = 0;
    at.unk14 = 0;
    fl = (r->u238.flags & 0x600) != 0;
    if (fl) {
        Vec_AddScaledInl(r->unk204[2], r->unk134, &r->x, r->unkF4);
    } else {
        Vec_AddScaledInl(r->unk204[2], r->unk134 * 2, r->unk1F8, r->unkF4);
    }
    Route_AdvanceTo((RacerSub*)&r->unkAC, &at, r->unkF4);
    r->unk100 = (s32)at.node;
    if (r->unk358 != NULL && r->listNext != 0) {
        m = r->unk358;
        if (fl) {
            Vec3_AddScaledS(&r->x, r->unk204[0], r->unk130 + m->unk130, &m->x);
        } else {
            Vec3_AddScaledS(r->unk1F8, r->unk204[2], r->unk134, m->unk1F8);
            Vec3_AddScaledS(m->unk1F8, r->unk204[0], r->unk130 + m->unk130, &m->x);
        }
        if (r->unk230 & 0x08000000) {
            ((Unk36614*)m)->flags &= ~0x20;
        } else {
            Route_ChooseFork((Unk36614*)m);
            ((Unk36614*)m)->flags |= 0x20;
        }
        Obj_SyncRoute((Unk36614*)m);
    }
}

// Updates the flags of all objects in the scratchpad
// Оновлює прапорці всіх об'єктів у scratchpad
void Obj_UpdateRouteFlags(void) {
    Unk36614** pp;
    Unk36614* o;

    for (pp = (Unk36614**)0x1F800004; o = *pp, pp < *(Unk36614***)0x1F800000; pp++) {
        if (o->markNode != NULL) {
            o->flags &= ~0x80;
            o->unk234 &= ~0x4000000;
        } else {
            o->flags |= 0x80;
            o->unk234 |= 0x4000000;
        }
        if (o->unk230 & 0x8000000) {
            o->flags &= ~0x20;
        } else {
            Route_ChooseFork(o);
            o->flags |= 0x20;
        }
        Obj_SyncRoute(o);
        if (o->unk234 & 0x40000) {
            o->route.dir = o->unk340->unkC0;
        }
        Racer_StepMove((Racer*)o);
    }
}

s32 func_80037450(Unk36614* p) {
    Obj_SyncRoute(p);
    if ((p->unkAC >> 5) == 0) {
        Racer_StepMove((Racer*)p);
    }
    RouteObj_Step((Obj1F0*)p);
    Obj_SetRouteEnt((Unk3AF9C*)&p->unkAC, 1, 0);
    p->unk144 = Racer_TrackDist((RacerSub*)&p->unkAC);
    func_8003A9D8((Obj3A9D8*)p);
    return (p->flags >> 6) & 1;
}

s32 func_800374D4(Unk36614* p, s32 on) {
    if (on) {
        Route_ChooseFork(p);
        p->flags |= 0x20;
    } else {
        p->flags &= ~0x20;
    }
    return func_80037450(p);
}

// Shifts position at by dist along the route: finds the section node by the marks (50 units each); outside the route
// sets the first or the last node
// Зсуває положення at на dist уздовж маршруту: знаходить вузол ділянки за позначками (по 50 одиниць); за межами
// маршруту ставить перший або останній вузол
RouteNode* func_80037524(RouteAt* at, s32 dist) {
    RouteNode* r = NULL;
    RouteSeg* seg;
    Ent20List* l;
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
                at->unk14 = d - r->start;
            } else {
                at->node = last;
                at->unk14 = last->len;
            }
        } else if ((d >> 16) >= ((s16*)&route->len)[1]) {
            at->node = last;
            at->unk14 = last->len;
        } else {
            r = &l->nodes[seg->first];
            at->unk14 = 0;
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
        left = node->len - at->unk14;
    } else {
        left = at->unk14;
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
        rem = at->unk14;
        if (dir <= 0) {
            rem -= d;
        } else {
            rem += d;
        }
    }
    at->unk14 = rem;
    return node;
}

Ent20List* RouteGrp_FwdRoutes(RacerSub* unused, Ent20List* l, s32 x);

#ifdef NON_MATCHING
// 162 structural: register pressure (n goes to the stack, o in a register — the other way round in the original), the
// order of nx->at stores
// The next position after at in the direction of movement (dir > 0): the next node of the section; otherwise the
// section that the track file leads to (RouteGrp_FwdRoutes), an Ent104 node boundary or a fork (up to mode variants via
// IdTables).
// Writes the variants into nx (x — directions), returns their count
// Checked against asm 2026-12-14: the logic matches.
// 162 структурні: тиск регістрів (n іде на стек, o в регістрі — в оригіналі навпаки), порядок записів nx->at
// Наступне положення за at у напрямку руху (dir > 0): наступний вузол ділянки; інакше ділянка, на яку веде файл траси
// (RouteGrp_FwdRoutes), межа вузла Ent104 або розгалуження (до mode варіантів за IdTables). Варіанти пише в nx (x —
// напрямки), повертає їх кількість
// Звірено з asm 2026-12-14: логіка збігається.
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
    t = func_80039AFC(l->unk0);
    if (t == NULL) {
        goto end;
    }
    if (l->unkC == 1) {
        lk = func_8003A37C(t, r->lo);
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
        lk = func_8003A37C(t, r->lo);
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
            r = (RouteEnt*)func_80039C90((Ent32Holder*)l, k);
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
            f = func_80039C38((RefHolder*)e);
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
        f = func_80039C38((RefHolder*)ref);
        if (f == NULL) {
            goto end;
        }
        if (ref->unk6 > 0) {
            k = f->kind > 0 ? ref->unkA : ref->kind;
        } else {
            k = f->kind > 0 ? ref->kind : ref->unkA;
        }
        r = NULL;
        lk = func_8003A37C(t, k);
        if (lk != NULL) {
            r = (RouteEnt*)func_80039C90((Ent32Holder*)l, lk->id);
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
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Route_StepFwd);
#endif

#ifdef NON_MATCHING
Ent20List* RouteGrp_BackRoutes(s32 unused, s32* idp, s32 x);
// 171 structural: as in Route_StepFwd — the original keeps o on the stack, n in s8 (frame 88, ours 96); permuter gave
// only hacks
// Mirror of Route_StepFwd for moving backwards (dir < 0): the previous node of the section; otherwise the section that
// the track file leads to (RouteGrp_BackRoutes), an Ent104 node boundary or a fork (up to mode variants via IdTables).
// Writes the variants into nx (x — directions), returns their count
// Checked against asm 2026-12-14: fixed — the original calls RouteGrp_BackRoutes (all three calls), not
// RouteGrp_FwdRoutes as in Route_StepFwd.
// 171 структурна: як у Route_StepFwd — оригінал тримає o на стеку, n у s8 (кадр 88, у нас 96); permuter дав лише хаки
// Дзеркало Route_StepFwd для руху назад (dir < 0): попередній вузол ділянки; інакше ділянка, на яку веде файл траси
// (RouteGrp_BackRoutes), межа вузла Ent104 або розгалуження (до mode варіантів за IdTables). Варіанти пише в nx (x —
// напрямки), повертає їх кількість
// Звірено з asm 2026-12-14: виправлено — оригінал викликає RouteGrp_BackRoutes (усі три виклики), а не
// RouteGrp_FwdRoutes, як у Route_StepFwd.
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
        l = RouteGrp_BackRoutes((s32)o, &l->unk0, -1);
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
    t = func_80039AFC(l->unk0);
    if (t == NULL) {
        goto end;
    }
    if (l->unkC == 1) {
        lk = func_8003A37C(t, r->lo);
        if (lk != NULL) {
            l = RouteGrp_BackRoutes((s32)o, &l->unk0, r->lo);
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
        lk = func_8003A37C(t, r->lo);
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
                f = func_80039C38((RefHolder*)e);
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
        l = RouteGrp_BackRoutes((s32)o, &l->unk0, r->lo);
        r = NULL;
        if (l == NULL) {
            goto found;
        }
    id:
        k = lk->id;
    link:
        r = (RouteEnt*)func_80039C90((Ent32Holder*)l, k);
    found:
        if (r != NULL) {
            st = 1;
        }
        goto end;
    }
    r = NULL;
    if (ref != NULL) {
        f = func_80039C38((RefHolder*)ref);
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
    lk = func_8003A37C(t, k);
    if (lk != NULL) {
        r = (RouteEnt*)func_80039C90((Ent32Holder*)l, lk->id);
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
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Route_StepBack);
#endif

s32 Fix_Mul64(s32 a, s32 b);
s32 Vec3S_Normalize(s16* v); // normalizes an s16 vector (4.12) in place, returns the squared length before normalization / нормує вектор s16 (4.12) на місці, повертає квадрат довжини до нормування

// Route direction at a point at distance b from the node (corrected for slope c):
// interpolates between the directions of the current and the next node, the result is in out
// Напрямок маршруту в точці на відстані b від вузла (із поправкою на нахил c):
// інтерполює між напрямками поточного й наступного вузла, результат у out
#ifdef NON_MATCHING
// Route_DirAt (trkload, 2026-10-28, from Ghidra): 32 mismatching instructions out of 99, 9 structural — the branch
// layout of FIX_DIV_SIGNED (in the original len is in v0 with copies in a1 in each branch) and a separate return 0 tail
// after return 1, which our GCC merges.
// Permuter (6 min) only reuses parameter c for len. Did not help (2026-10-30): Fix_SDivInl instead of the macro (32),
// if (Route_StepFwd(...) != 0) { ...; return 1; } return 0; (52: GCC puts move v0,zero in the beqz delay slot, the
// original does not)
// 2026-12-13 (wave 5): r = 1 / else r = 0 and `return 1; } else return 0;` — 47 (GCC merges the tail and puts move
// v0,zero in the beqz delay slot); FIX_DIV_SIGNED as an expanded if/else — the same
// Checked against asm 2026-12-14: the logic matches.
// Route_DirAt (trkload, 2026-10-28, з Ghidra): 32 розбіжні інструкції з 99, 9 структурних — розкладка гілок
// FIX_DIV_SIGNED (в оригіналі len у v0 і копії в a1 у кожній гілці) і окремий хвіст return 0 після return 1, який GCC у
// нас зливає.
// Permuter (6 хв) лише повторно використовує параметр c під len. Не допомогли (2026-10-30): Fix_SDivInl замість
// макросу (32), if (Route_StepFwd(...) != 0) { ...; return 1; } return 0; (52: GCC кладе move v0,zero у слот затримки
// beqz, оригінал — ні)
// 2026-12-13 (хвиля 5): r = 1 / else r = 0 і `return 1; } else return 0;` — 47 (GCC зливає хвіст і кладе move v0,zero у
// слот затримки beqz); FIX_DIV_SIGNED розгорнутим if/else — те саме
// Звірено з asm 2026-12-14: логіка збігається.
// 2026-12-15: `goto fail` puts the shared return 0 after return 1, as in the original; len read before the calls
// gives the branch layout of the signed division — 16 → 12: len is in s0 instead of v0, and the beq after
// Route_StepFwd fills its delay slot from the target instead of the fall-through.
// 2026-12-15: `goto fail` ставить спільний return 0 після return 1, як в оригіналі; len, прочитаний до викликів, дає
// розкладку переходів знакового ділення — 16 → 12: len у s0 замість v0, а beq після Route_StepFwd заповнює слот
// затримки з цілі, а не з наступного блоку.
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
    len = node->len;
    len -= Fix_Mul64(c, Trig_Tan(node->ang));
    k = FIX_DIV_SIGNED(b, len);
    k = CLAMP0(k, 0x10000); // clamped to 0…0x10000 / обмеження 0…0x10000
    Vec3S_CombineToS(node->dir, nx.at[0].node->dir, out, 0x10000 - k, k);
    Vec3S_Normalize(out);
    return 1;
fail:
    return 0;
}
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Route_DirAt);
#endif

#ifdef NON_MATCHING
// Draft of Route_PointAhead (trkload, 603 instructions): control flow, calls and the locals frame match (45 mismatch
// blocks, 476 lines). Remaining: the original saves parameter o in a separate stack slot 0xFC (ours — in the home slot
// 0x130) and also spills at2 to the stack, so the frame is 0x138 versus our 0x130, and the s registers are allocated
// differently (in the original n0 in fp, k0 in s7, pos in s6); in the branch `(d ^ d0) >= 0` the original reads unk26
// as lbu + sll 24 + sra 11 even before the branch.
// FIX_DIV_SIGNED(0, len) inside `if (len > 0)` is needed so that the second len > 0 check stays (the original checks it
// again after len = 0).
// Чернетка Route_PointAhead (trkload, 603 інструкції): керування, виклики й кадр локальних збігаються (45 блоків
// розбіжностей, 476 рядків). Лишилося: оригінал зберігає параметр o в окремому слоті стека 0xFC (у нас — у домашньому
// слоті 0x130) і виносить на стек ще й at2, тож кадр 0x138 проти нашого 0x130, а s-регістри розподілено інакше (в
// оригіналі n0 у fp, k0 у s7, pos у s6); у гілці `(d ^ d0) >= 0` оригінал читає unk26 як lbu + sll 24 + sra 11 ще до
// розгалуження.
// FIX_DIV_SIGNED(0, len) усередині `if (len > 0)` потрібен, щоб друга перевірка len > 0 лишилася (оригінал перевіряє її
// повторно після len = 0).

// A point on the route at distance dist from position at (offset ofs within the node, direction dir), smoothed by a
// quadratic B-spline through the midpoints of neighbouring nodes (shifted sideways by the node's unk26/unk27).
// Near the end of the route (Route_IsEndInDir) — simply a point on the node axis. The result is in out; the final
// position is copied into res (if not NULL). Restores the node of at at the end
// Checked against asm 2026-12-14: the logic matches.
// Точка на маршруті на відстані dist від положення at (відступ ofs у вузлі, напрям dir), згладжена квадратичним
// B-сплайном за серединами сусідніх вузлів (зсунутими вбік на unk26/unk27 вузла).
// Біля кінця маршруту (Route_IsEndInDir) — просто точка на осі вузла. Результат у out; кінцеве положення копіює в res
// (якщо не NULL). Вузол at наприкінці відновлює
// Звірено з asm 2026-12-14: логіка збігається.
void Route_PointAhead(void* o, s32 dist, s32 ofs, s32 dir, RouteAt* at, s32* out, RouteAt* res) {
    s32 p0[3];
    s32 p1[3];
    s32 p2[3];
    RouteAt tmp;
    RouteAt tmp2;
    RouteNext nx;
    s32 x[4];
    s32 d;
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
    s32 a;
    s32 b;
    s32 c;
    s32 idx;
    RouteAt* cur;
    s32 (*cb)(RacerSub*, RouteAt*, RouteNext*, s32*, s32);

    saved = at->node;
    if (dir > 0) {
        d = 1;
        pos = saved->len - ofs;
    } else {
        d = -1;
        pos = ofs;
    }
    cur = at;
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
            Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
        }
        pos += cur->node->len;
    }
    if (res != NULL) {
        Mem_Copy32(res, cur, sizeof(tmp));
    }
    at2 = cur;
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
        cur->node += 1;
    } else {
        x[0] = d;
        cur = &tmp2;
        Mem_Copy32(cur, at2, sizeof(tmp2));
        cb = d > 0 ? Route_StepFwd : Route_StepBack;
        Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
    }
    n = cur->node;
    if (d > 0) {
        if (d0 > 0) {
            k1 = n->unk26 << 13;
        } else {
            k1 = n->unk27 << 13;
        }
    } else {
        if (d0 > 0) {
            k1 = n->unk27 << 13;
        } else {
            k1 = n->unk26 << 13;
        }
        len += n->len;
    }
    if (pos < len >> 1) {
        Vec3_AddScaledS(n->org, n->r0, k1, p2);
        Vec3_AddScaledS(n0->org, n0->r0, k0, p1);
        if (pos < 0) {
            flag = 1;
            if (len > 0) {
                t = FIX_DIV_SIGNED(0, len);
                Vec3_Combine(p1, p2, p2, 0x10000 - t, t);
                len = 0;
            }
            pos = 0x8000 + FIX_DIV_SIGNED(pos, len);
            cur = at2;
            cur->node = n0;
            d = -1;
            if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
                cur->node -= 1;
            } else {
                x[0] = d;
                cur = &tmp2;
                Mem_Copy32(cur, at2, sizeof(tmp2));
                cb = d > 0 ? Route_StepFwd : Route_StepBack;
                Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
            }
            if (d < 0) {
                n = cur->node;
                if (d0 > 0) {
                    k2 = n->unk26 << 13;
                } else {
                    k2 = n->unk27 << 13;
                }
            } else {
                if (cur->seg->count >= 2) {
                    cur->node += 1;
                } else {
                    cb = d > 0 ? Route_StepFwd : Route_StepBack;
                    cb(RACER_SUB(o), cur, &nx, x, 3);
                }
                n = cur->node;
                if ((d ^ d0) >= 0) {
                    k2 = n->unk27 << 13;
                } else {
                    k2 = n->unk26 << 13;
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
                t = FIX_DIV_SIGNED(0, len);
                Vec3_Combine(p1, p0, p0, 0x10000 - t, t);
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
                Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
            }
            idx = 0;
            if (c < 0) {
                idx = d > 0;
            }
            n = cur->node + idx;
            Vec3_AddScaledS(n->org, n->r0, n->unk26 << 13, p2);
        } else {
            flag = 0;
            pos = FIX_DIV_SIGNED(pos, len);
            Vec3_Combine(p1, p0, out, 0x10000 - pos, pos);
        }
    }
    if (flag) {
        c = Fix_Mul64(pos, pos);
        b = c >> 1;
        a = b + (0x8000 - pos);
        c = pos + 0x8000 - c;
        out[0] = Fix_Mul64(a, p0[0]) + Fix_Mul64(c, p1[0]) + Fix_Mul64(b, p2[0]);
        out[1] = Fix_Mul64(a, p0[1]) + Fix_Mul64(c, p1[1]) + Fix_Mul64(b, p2[1]);
        out[2] = Fix_Mul64(a, p0[2]) + Fix_Mul64(c, p1[2]) + Fix_Mul64(b, p2[2]);
    }
    at->node = saved;
}
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Route_PointAhead);
#endif

extern Obj200 D_800CF660[];
// The object avoids sections 11, 12, 20 and 26 in the gGameState->raceMode & 0x10 mode
// Ділянки 11, 12, 20 і 26 об'єкт оминає в режимі gGameState->raceMode & 0x10
#define SEG_ALLOWED(id) (((id) < 0xB || (id) > 0xC) && (id) != 0x14 && (id) != 0x1A)
Ent120* Route_FindBySeg(s32 id);
extern s32 gNumRacers;
s32 Racer_PickBranch(Unk36614* o, RouteAt* at, s32 n);

// Chooses one of k forks nx (x[i] — the direction of each) for object o and puts it into at: a racer repeats the
// remembered choice or asks Racer_PickBranch, an object of kind 3 — the branch to the target racer or one with a route,
// otherwise a random one. Returns the node of at
// Вибирає одне з k розгалужень nx (x[i] — напрям кожного) для об'єкта o і ставить його в at: гонщик повторює
// запам'ятований вибір або питає Racer_PickBranch, об'єкт виду 3 — гілку до гонщика-цілі чи з маршрутом, інакше
// випадкову. Повертає вузол at
RouteNode* Route_ChooseBranch(RacerSub* o, RouteNext* nx, s32* x, s32 k, RouteAt* at, s32* dir) {
    s32 sel = -1;
    s32 kind = 6;
    Unk36614* r = NULL;
    Obj200* p;
    s32 want;
    s32 found;
    Racer* q;
    s32 i;
    s32 v;
    s16 w;

    if (o != NULL) {
        kind = o->unk0 >> 5;
        if (kind == 0) {
            r = (Unk36614*)&gRacerTbl[o->unk0];
        }
    }
    if (nx->at[0].item != NULL) {
        if (k >= 2) {
            if (kind != 0) {
                if (kind == 3) {
                    want = found = -1;
                    p = &D_800CF660[o->unk0 & 0x1F];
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
                if (r != NULL && (r->unkAC < gGameState->numPlayers || (r->unk43C->unk1 & 0xF) != 2) &&
                    r->unk3B4 != NULL) {
                    if (r->unk3B4->unk2 == nx->at[0].grp->unk2) {
                        sel = r->unk3B3;
                    } else {
                        r->unk3B3 = -1;
                        r->unk3B4 = NULL;
                        r->unk3B8 = 0;
                    }
                }
                if (r != NULL && sel == -1) {
                    sel = Racer_PickBranch(r, nx->at, k);
                }
            }
            Mem_Copy32(at, &nx->at[sel], 0x20);
            *dir = x[sel];
            if (r != NULL && r->unk3B4 == NULL) {
                r->unk3B3 = sel;
                r->unk3B4 = at->grp;
                r->unk3B8 = at->item;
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
            r->unk3B3 = -1;
            r->unk3B4 = NULL;
            r->unk3B8 = 0;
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
// Takes the neighbour from Ent8 (fwd/back) for a group with one route, otherwise from the func_8003A37C boundary of the
// Ent104 group
// Чи кінець маршруту в напрямку dir для положення at: 1 — групи немає, сусіда немає (−1) або сусідня група не
// завантажена; 0 — вузол не крайній у цьому напрямку, маршрут виду 1, напрямок межі не збігається або сусід є. Сусіда
// бере з Ent8 (fwd/back) для групи з одним маршрутом, інакше з межі func_8003A37C групи Ent104
s32 Route_IsEndInDir(RouteAt* at, s32 dir) {
    Ent20List* l;
    Ent8* t;
    Ent104* n;
    Ent24* b;
    s32 id;
    Unk39A08* g;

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
    if (l->unk10 == 0) {
        t = IdTables_Find(l->unk0);
        if (t == NULL) {
            return 1;
        }
        id = t->back;
        if (dir > 0) {
            id = t->fwd;
        }
    } else {
        n = func_80039AFC(l->unk0);
        if (n == NULL) {
            return 1;
        }
        b = func_8003A37C(n, at->route->lo);
        if (b == NULL) {
            return 1;
        }
        if (l->unkC == 1) {
            if (dir > 0) {
                id = n->next;
                if (b->unk2 > 0) {
                    id = b->link;
                }
            } else {
                id = b->link;
                if (b->unk2 > 0) {
                    id = n->next;
                }
            }
        } else if ((dir ^ b->unk2) < 0) {
            return 0;
        } else {
            id = n->next;
        }
    }
    if (id == -1) {
        return 1;
    }
    g = func_80039A08(id);
    if (g == NULL || g->list == NULL) {
        return 1;
    }
    return 0;
}

#if defined(NON_MATCHING) && !defined(NM_KEEP_HANDASM) // asm stays in the image (tools/nm_image.sh): otherwise the EXE code is 8 bytes longer than the space before the data / в образі (tools/nm_image.sh) лишається asm: код EXE інакше на 8 байтів довший за місце до даних
void Obj_SwitchToNearerSeg(Unk36614* p);

#define SIGN5(x) ((x) > 0 ? 5 : -5)

// Transition of racer p between route sections at a fork: among the boundaries of the route node (Ent104) takes the one
// nearest to position 0xB8 (approximate distance in the xz plane), and if p is already past it (the dot product with
// the boundary normal is less than -0x83), moves at = p+0x148 onto the route beyond the boundary: the first or the last
// node of the section.
// Resets the movement direction 0x16C to ±5 if the value of the section's field 6 changed
// Checked against asm 2026-12-14: the logic matches.
// Перехід гонщика p між ділянками маршруту на розвилці: серед меж вузла маршруту (Ent104) бере найближчу до позиції
// 0xB8 (наближена відстань у площині xz), і якщо p уже за нею (скалярний добуток з нормаллю межі менший за -0x83),
// переводить at = p+0x148 на маршрут за межею: перший або останній вузол ділянки.
// Напрям руху 0x16C скидає до ±5, якщо значення поля 6 ділянки змінилося
// Звірено з asm 2026-12-14: логіка збігається.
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
            Ent104* b = func_80039AFC(list->unk0);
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
                RouteEnt* nr = (RouteEnt*)func_80039C90((Ent32Holder*)list, best->id);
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
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Route_ChooseFork);
#endif

Unk39A08* func_80039A08(s32 id) {
    s32 k;
    Unk39A08* e;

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

Ent8* IdTables_Find(s32 id) {
    IdTables* t = gIdTables;
    s32 k = id - t->base;
    Ent8* e;

    if (id < 0 || k >= t->count) {
        return NULL;
    }
    e = &t->ents[k];
    if (e->id == id) {
        return e;
    }
    return NULL;
}

Ent104* func_80039AFC(s32 id) {
    Ent104* e;

    if (id < 0 || id >= gIdTables->base) {
        return NULL;
    }
    e = &gIdTables->tbl104[id];
    if (e->id == id) {
        return e;
    }
    return NULL;
}

Ent12* IdTables_FindInList(s32 id) {
    IdTables* t;
    Ent12* e;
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
s32 IdTables_CollectKind(ItemGroup* g, s32 kind, Ent12** out, s32 max) {
    s32 n = 0;
    s32 i;
    Ent12* e;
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

Ent12* func_80039C38(RefHolder* p) {
    Ent12* r = NULL;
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

Ent32* func_80039C90(Ent32Holder* h, s32 x) {
    Ent32* e;
    Ent32* end;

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
    /* 0x0C */ Ent32Holder* holder;
    /* 0x10 */ u16 lo16; // lower half of the key / молодша половина ключа
    /* 0x12 */ u8 pad12[4];
    /* 0x16 */ s16 lo;
    /* 0x18 */ u8 pad18[2];
    /* 0x1A */ s16 hi;
    /* 0x1C */ s32 unk1C;
} Unk39CFC;

typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ u8 pad4[6];
    /* 0xA */ s16 pos;
} Unk39CFCb;

// Whether b corresponds to object a: the key matches and the position is in range (its own or from the holder entry)
// Чи відповідає b об'єкту a: збіг ключа й позиція в діапазоні (власному або з запису holder)
s32 TrkObj_Matches(Unk39CFC* a, Unk39CFCb* b) {
    s32 key;
    s32 pos;
    Ent32* e;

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
        e = func_80039C90(a->holder, b->key & 0xFFFF);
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
Ent20List* func_80039DFC(Unk39DFC* o, void* b) {
    Unk39A08* p;
    s32 skip = -1;
    Ent20List* res = NULL;
    s32 i;

    if (o != NULL && o->unk94 != 0) {
        p = func_80039A08(*o->unk9C);
        if (p == NULL) {
            return NULL;
        }
        if (((o->unk0 >> 5) < 2 & (o->unk0 & 0x1F) < (s32)gGameState->numPlayers) || TrkObj_Matches((Unk39CFC*)p, b)) {
            return p->list;
        }
        res = p->list;
        skip = *o->unk9C;
    }
    for (i = 0; i <= D_8005B31C; i++) {
        if (gTrkSlots[i].id == -1 || skip == gTrkSlots[i].id) {
            continue;
        }
        p = func_80039A08(gTrkSlots[i].id);
        if (p != NULL && TrkObj_Matches((Unk39CFC*)p, b)) {
            if (skip == -1) {
                return p->list;
            }
            return res;
        }
    }
    return NULL;
}

// Whether object o is visible to the players: looks up its track file (0 — none), puts point pt onto the route
// (func_8003A700), then checks the distance to the players (Player_IsNear). For an invisible racer far from the players
// along the track (> 200) sets bit 5 in unk3A0
// Чи видно об'єкт o гравцям: шукає його файл траси (0 — немає), ставить на маршрут точку pt (func_8003A700), далі
// перевіряє відстань до гравців (Player_IsNear). Невидимому гонщику, далекому від гравців уздовж траси (> 200), ставить
// біт 5 в unk3A0
s32 Obj_CheckVisible(RacerSub* o) {
    Ent20List* l;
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

    l = func_80039DFC((Unk39DFC*)o, &o->route);
    if (l != NULL) {
        vis = o->unk94;
        if ((o->unk0 >> 5) < 2 && vis == 0) {
            if (!func_8003A700(l, &o->route, &o->at)) {
                return 0;
            }
            n = o->at.node;
            Vec3_AddScaledS(n->org, n->r1, o->at.unk14, (s32*)&o->pt);
            Vec3_AddScaledS((s32*)&o->pt, n->r0, o->at.unk10, (s32*)&o->pt);
        }
        if ((o->unk0 >> 5) < 2 & (o->unk0 & 0x1F) < (s32)gGameState->numPlayers) {
            if ((o->unk0 >> 5) == 0) {
                r = &gRacerTbl[o->unk0];
                if (r != NULL) {
                    if (r->listNext == 0) {
                        r = r->unk358;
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
                near |= Player_IsNear(o->unk0 >> 5, &o->pt, i, 0x140000, 1);
            }
            vis = near;
        }
        if (o->unk94 == 0) {
            for (i = 0; i < (s32)gGameState->numPlayers; i++) {
                near |= Player_IsNear(o->unk0 >> 5, &o->pt, i, 0, 0);
            }
            vis = near;
        }
    }
    if (vis && (o->unk0 >> 5) == 0) {
        q = &gRacerTbl[o->unk0];
        if (q->unkAC >= gGameState->numPlayers && (q->unk43C->unk1 & 0xF) == 2) {
            for (i = 0; i < (s32)gGameState->numPlayers; i++) {
                d[i] = abs((q->unk144 - gRacers[i]->unk144) >> 12);
            }
            if (gGameState->numPlayers == 2) {
                if (d[0] > 200 && d[1] > 200) {
                    q->unk3A0 |= 0x20;
                }
            } else if (d[0] > 200) {
                q->unk3A0 |= 0x20;
            }
        }
    }
    return vis;
}

Ent24* func_8003A37C(Ent104* l, s32 id) {
    Ent24* e;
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
s32 Route_RandomSeg(Obj1F0* o, s32 id) {
    s32 r = -1;
    u32 i = 0;
    Ent120* l;

    if (D_800D6170.count != -1) {
        l = Route_FindLinked(o->unk1AC, id);
        if (l != NULL) {
            if (l->count >= 2) {
                i = Rand_Next() % l->count;
            }
            r = l->ids[i];
        }
    }
    return r;
}

RouteNode* func_80037524(RouteAt* at, s32 d);

#ifdef NON_MATCHING
// Route_AtFromPos (trkload, 2026-10-28, from Ghidra): 57 mismatching out of 99, 18 structural — the original writes all
// fields of at
// 2026-12-13 (wave 4): at->seg = …; at->node = &l->nodes[at->seg->first] with the list/route stores first — 20 (l in
// a0, as in the original, but the stores are earlier); i/d as the node index, separate segs/nodes bases — 33…41. sched1
// dump: the stores into at have priority 2, and in the original they come after seg and node are computed (we hoist
// the at->list store into the delay slot of j in the single-route branch), l in a0 instead of a2
// Sets position at from position p: the route group func_80039DFC, in it the route entry (the only one or the one with
// key p->key if its upper half is 0), the section and the first node; the distance p->pos − start, clamped to 0…len, is
// converted into a node via func_80037524. 0 — there is no group or the route does not fit, otherwise 1
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, sizes and offsets of
// stores).
// Route_AtFromPos (trkload, 2026-10-28, з Ghidra): 57 розбіжних з 99, 18 структурних — оригінал записує всі поля at
// 2026-12-13 (хвиля 4): at->seg = …; at->node = &l->nodes[at->seg->first] з записами list/route першими — 20 (l в a0,
// як в оригіналі, але записи раніше); i/d як індекс вузла, окремі бази segs/nodes — 33…41. Дамп sched1: записи в at
// мають пріоритет 2, а в оригіналі стоять після обчислення seg і node (у нас запис at->list піднято в слот затримки
// j у гілці одного маршруту), l у a0 замість a2
// Ставить положення at за позицією p: група маршрутів func_80039DFC, у ній запис маршруту (єдиний або з ключем p->key,
// якщо його старша половина 0), ділянка й перший вузол; відстань p->pos − start, обмежена 0…len, переходить у вузол
// через func_80037524. 0 — групи немає або маршрут не підходить, інакше 1
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
s32 Route_AtFromPos(RoutePos* p, RouteAt* at) {
    s32 r = 0;
    RouteEnt* e = NULL;
    Ent20List* l;
    RouteSeg* seg;
    RouteNode* node;
    s32 i;
    s32 d;

    l = func_80039DFC(NULL, p);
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
        func_80037524(at, d);
        r = 1;
    }
    return r;
}
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Route_AtFromPos);
#endif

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

// Fills position at on route l from position p: for a key of type 0 — the route entry and the node (func_80037524), for
// type 1 — the section from Route_Find and the entry of group id that refers to it.
// The locals k and segs of the type 0 block make re->seg and l->segs be read before the at->list/route stores, as in
// the original
// Заповнює положення at на маршруті l за позицією p: для ключа типу 0 — запис маршруту й вузол (func_80037524), для
// типу 1 — ділянку з Route_Find і запис групи id, що на неї посилається.
// Завдяки локальним k і segs у блоці типу 0 re->seg і l->segs читаються до записів at->list/route, як в оригіналі
s32 func_8003A700(Ent20List* l, RoutePos* p, RouteAt* at) {
    RouteEnt* re;
    RouteSeg* seg;
    Ent120* e;
    Ent12* g;
    Ent12* it = NULL;
    Ent12* r;
    s32 val;
    s32 j;

    if (l == NULL) {
        return 0;
    }
    if ((p->key >> 16) == 0) {
        if (l->unk10 == 0) {
            re = l->routes;
        } else {
            re = (RouteEnt*)func_80039C90((Ent32Holder*)l, p->key & 0xFFFF);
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
            at->unk10 = 0;
            at->unk14 = 0;
            at->grp = NULL;
            at->item = NULL;
            func_80037524(at, p->pos - re->start);
            return 1;
        }
    }
    if (l->unk10 != (p->key >> 16) || l->unk8 != (p->key & 0xFFFF)) {
        return 0;
    }
    if (l->unkC != 0) {
        return 0;
    }
    re = l->routes;
    seg = l->segs;
    e = Route_Find(l->unk8);
    if (e == NULL) {
        return 0;
    }
    if (e->count > 0) {
        at->list = l;
        at->route = re;
        seg = (RouteSeg*)TrkData_FindAtPos((Unk3BD2C*)at, e->unk8, e->ids[0], &val);
    }
    if (seg != NULL) {
        at->list = l;
        at->route = re;
        at->seg = seg;
        at->node = &l->nodes[seg->first];
        g = IdTables_FindInList(l->unk0);
        if (g != NULL) {
            for (j = 0; j < ((ItemGroup*)g)->count; j++) {
                RouteSeg* rs;

                it = &gIdTables->items[((ItemGroup*)g)->first + j];
                r = &gIdTables->refs[it->unk2];
                rs = &l->segs[r->unk4];
                if (r->unk6 != 0 && rs == seg) {
                    break;
                }
            }
            at->grp = g;
            at->item = it;
        } else {
            at->grp = NULL;
            at->item = NULL;
        }
        at->unk14 = 0;
        at->unk10 = 0;
        return 1;
    }
    return 0;
}

s32 func_8003A98C(s32 v, Unk3A98C* o) {
    if (o->speed < 0x83 || (Rand_Next() & 1)) {
        v = -v;
    }
    return v;
}

#ifdef NON_MATCHING
// func_8003A9D8 (trkload): the code matches almost completely (240 of 275 due to a register shift). In the original the
// constants -97 and -31 are hoisted out of the loop: -97 into a2 (preserved around calls), -31 into fp; in the build
// -97 is in s8, and -31 is not hoisted. Permuter 15 min without improvement.
// func_8003A9D8 (trkload): код збігається майже повністю (240 з 275 через зсув регістрів). В оригіналі константи -97 і
// -31 винесено з циклу: -97 в a2 (зберігається навколо викликів), -31 у fp; у збірці -97 в s8, а -31 не винесено.
// Permuter 15 хв без покращень.
s32 Obj_SegmentSidesDiffer(u8* o, u8* e);

// Checked against asm 2026-12-14: the logic matches.
// Звірено з asm 2026-12-14: логіка збігається.
void func_8003A9D8(Obj3A9D8* p) {
    s32 tbl[6] = { 15, 15, 15, 7, 1, 1 };
    s32 st;
    u8* e;
    ZoneRef* z;
    s32 n;
    s32 i;
    s32 j;
    Bsdt28* b;
    s32 k;
    u32 lim;
    Obj3A9D8* o;

    st = p->st;
    e = NULL;
    p->st = 0;
    p->b8 = 0;
    p->b9 = 0;
    if (p->unk1F0 != NULL) {
        z = p->unk1F0;
        n = 1;
    } else {
        if (p->unk1EC == NULL) {
            return;
        }
        e = p->unk1EC;
        if (p->unk158 >= 0) {
            e += 2;
        }
        n = e[1];
        z = NULL;
    }
    if (n > 0) {
        if (z == NULL && e != NULL) {
            z = (ZoneRef*)&p->unk148->unk64[e[0] * 4];
        }
        for (i = 0; i < n; i++, z++) {
            b = &p->unk148->unk60[z->idx];
            for (j = 0; j < z->count; j++, b++) {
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
                        if (((p->unkAC >> 5) != 4) | ((p->unkAC & 0x1F) < 0x1E)) {
                            if ((p->speed >> 16) != 0) {
                                k = p->speed >> 20;
                                lim = tbl[(k & ~(k >> 31)) + ((5 - k) & ((5 - k) >> 31))];
                                if (p->cnt < lim) {
                                    p->st = (st != 0) << 1;
                                } else if (st != 0) {
                                    p->cnt = 0;
                                    if (Rand_Next() & lim) {
                                        p->st = 0;
                                        p->cnt = Rand_Next() % lim;
                                    }
                                } else {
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
                if (p->st != 0) {
                    break;
                }
            }
            if (p->st != 0) {
                break;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        for (o = p->link[i].next; o != NULL; o = o->link[i].next) {
            o->st = p->st;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/trkload", func_8003A9D8);
#endif

// For all objects in the scratchpad: updates the position on the track and sets bit 7 in unk43C->unk0
// if the object moves against the direction of its section
// Для всіх об'єктів у scratchpad: оновлює положення на трасі й ставить біт 7 у unk43C->unk0,
// якщо об'єкт рухається проти напрямку своєї ділянки
void Obj_UpdateRoutePosAll(void) {
    Racer** pp;
    Racer* o;
    TrackDirEnt* d;

    for (pp = (Racer**)0x1F800004; o = *pp, pp < *(Racer***)0x1F800000; pp++) {
        Obj_SetRouteEnt((Unk3AF9C*)&o->unkAC, 1, 0);
        if (o->unk358 != NULL) {
            o->unk358->unk1AC = o->unk1AC;
        }
        o->unk43C->unk0 &= 0x7F;
        if (D_800D6170.count != -1 && o->model->u25C.animClass < 3 &&
            (o->unkAC < gGameState->numPlayers || (o->unk43C->unk1 & 0xF) != 2) && (o->route.key >> 16) == 0 &&
            (d = Route_FindDir(o->unk1AC, o->route.key & 0xFFFF)) != NULL && (d->dir ^ o->route.dir) < 0) {
            o->unk43C->unk0 |= 0x80;
        }
        func_8003A9D8((void*)o);
    }
}

void Obj_SetRouteEnt(Unk3AF9C* p, s32 flag, Racer* x) {
    Racer* e = NULL;
    u32 k;

    if (p != NULL) {
        k = p->unk0 >> 5;
        if (k == 0) {
            e = &gRacerTbl[p->unk0];
        }
        if (p->unk100 == NULL || flag == 0) {
            Obj_InitRouteEnt(p, e, k, x);
        } else {
            Obj_UpdateRouteEnt((RacerSub*)p, k, e, x);
        }
    }
}


// Initially assigns the route entry (Ent120) to p->unk100: by racer e (and marks it in the entry),
// for k == 1 — by the slot's racer, otherwise by direction p->unkBC or by the entry of object x
// Початково призначає p->unk100 запис маршруту (Ent120): за гонщиком e (і позначає його в записі),
// для k == 1 — за гонщиком слота, інакше за напрямком p->unkBC або за записом об'єкта x
void Obj_InitRouteEnt(Unk3AF9C* p, Racer* e, u32 k, Racer* x) {
    Racer* o = x;
    void* v = NULL;
    Ent120* w;
    Passenger* r;

    if (p == NULL) {
        return;
    }
    if (e != NULL) {
        if (e->unkAC < gGameState->numPlayers || (e->unk43C->unk1 & 0xF) != 2) {
            p->unk100 = &D_800D6170.ents[D_800D6170.count];
        } else if (o != NULL) {
            p->unk100 = o->unk1AC;
        } else {
            w = Route_FindByDir(p->unkBC);
            if (w != NULL) {
                p->unk100 = w;
            }
        }
        e->unk1AC->players |= 1 << e->unkAC;
        return;
    }
    if (k == 1) {
        r = gPassengers + (p->unk0 & 0x1F);
        if (r != NULL) {
            p->unk100 = r->rider->unk1AC;
        } else {
            p->unk100 = NULL;
        }
        return;
    }
    if (o != NULL) {
        v = Route_FindDir(o->unk1AC, p->unkBC);
    }
    if (v == NULL) {
        w = Route_FindByDir(p->unkBC);
        if (w != NULL) {
            p->unk100 = w;
            return;
        }
        if (o == NULL) {
            return;
        }
    }
    p->unk100 = o->unk1AC;
}

// Updates the route entry p->unk100 (Ent120) after p->route changes: for a route of kind 1 looks for it among the
// neighbours of the current entry and marks racer e, otherwise — by direction or by the nearest node
// Оновлює запис маршруту p->unk100 (Ent120) після зміни p->route: для маршруту виду 1 шукає його серед сусідів
// поточного запису й позначає гонщика e, інакше — за напрямком або за найближчим вузлом
void Obj_UpdateRouteEnt(RacerSub* p, u32 k, Racer* e, Racer* x) {
    Ent120* s;
    u32 key;
    s32 i;
    s32 id;
    s32 link;

    key = p->route.key;
    if ((key >> 16) == 1) {
        if (k == 1 || (k == 0 && e != NULL)) {
            s = p->unk100;
            if (s == NULL || s->count <= 0) {
                return;
            }
            key &= 0xFFFF;
            if (s->id == key) {
                if (e != NULL) {
                    s->players |= 1 << e->unkAC;
                }
                return;
            }
            for (i = 0; i < s->count; i++) {
                link = s->links[i];
                if (link != -1 && key == link) {
                    s = Route_Find(link);
                    if (s != NULL) {
                        p->unk100 = s;
                    }
                    if (e != NULL) {
                        // goto to the shared store in the branch below: this is how the original merges two identical
                        // tails
                        // goto на спільний запис у гілці нижче: так в оригіналі злито два однакові хвости
                        if (s == NULL) {
                            p->unk100->players &= ~(1 << e->unkAC);
                        } else {
                            goto set;
                        }
                    }
                    return;
                }
            }
            if (e != NULL) {
                p->unk100->players &= ~(1 << e->unkAC);
            }
            return;
        }
        s = Route_Find((u16)p->route.key);
        if (s != NULL) {
            p->unk100 = s;
        }
    } else if (!Route_FindDir(p->unk100, key & 0xFFFF)) {
        if (k >= 2 || (e != NULL && k == 0 && (e->unk43C->unk1 & 0xF) != 2 && e->unkAC >= gGameState->numPlayers)) {
            s = Route_FindByDir((u16)p->route.key);
            if (s != NULL) {
                p->unk100 = s;
            }
            return;
        set:
            p->unk100->players |= 1 << e->unkAC;
            return;
        }
        s = p->unk100;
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
                    p->unk100 = s;
                }
                return;
            }
        }
    }
}

TrackDirEnt* Route_FindDir(Ent120* l, s32 id) {
    TrackDirEnt* r = NULL;
    TrackDirEnt* e;
    s32 i;

    if (D_800D6170.count == -1) {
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
// over the lap mark, sets bit 0 in unk43C->unk44
// Перераховує відстань уздовж траси для всіх об'єктів; якщо об'єкт перескочив
// через позначку кола назад, ставить біт 0 в unk43C->unk44
void Track_UpdateDists(void) {
    Unk36614** pp;
    Unk36614* o;
    s32 prev;
    s32 lim;

    for (pp = (Unk36614**)0x1F800004; o = *pp, pp < *(Unk36614***)0x1F800000; pp++) {
        prev = o->unk144;
        o->unk144 = Racer_TrackDist((RacerSub*)&o->unkAC);
        lim = 0x649581;
        while (o->unk144 < lim && !(o->unk43C->unk44 & 1)) {
            if (lim < prev) {
                o->unk43C->unk44 |= 1;
            } else {
                lim += -0x192560;
            }
        }
        if (o->unk358 != NULL) {
            o->unk358->unk144 = o->unk144;
        }
    }
}

#ifdef NON_MATCHING
// 2026-12-13: declaration order r/l, r assigned later, r-> instead of p->route in some places — 38 or worse (l always
// in s1, while the original has r/d)
// Racer's distance along the track (>> 4, at least 0): within section l (key >> 16 == 1) counts from its start via
// TrkData_FindAtPos/Route_AdvanceTo, near the D_800D6170.finish mark — |lim - pos|, otherwise by the direction entry
// and the offset of the next section
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, sizes and offsets of
// stores).
// 2026-12-16: d and l are swapped in s1/s2; duplicating `d = l->unk4` in both branches of the count check (or an
// early exit with a copy) gives 6, but that is artificial code, so it was not taken
// 2026-12-13: порядок оголошень r/l, r присвоєно пізніше, r-> замість p->route в окремих місцях — 38 або гірше (l
// завжди в s1, а в оригіналі r/d)
// Відстань гонщика вздовж траси (>> 4, не менше 0): у межах ділянки l (key >> 16 == 1) рахує від її початку через
// TrkData_FindAtPos/Route_AdvanceTo, біля позначки D_800D6170.finish — |lim - pos|, інакше за записом напрямку й
// зміщенням наступної ділянки
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
// 2026-12-16: d і l у s1/s2 навпаки; дубль `d = l->unk4` в обох гілках перевірки count (чи ранній вихід з дублем)
// дає 6, але це штучний код, тому не взято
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
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Racer_TrackDist);
#endif

s32 Racer_HasRouteDir(RacerSub* p) {
    s32 r = 0;
    u32 k;

    if (p != NULL && p->unk100 != NULL) {
        k = p->route.key;
        if ((k >> 16) == 1) {
            if ((u16)k == p->unk100->id) {
                r = 1;
            }
        } else if (Route_FindDir(p->unk100, k & 0xFFFF)) {
            r = 1;
        }
    }
    return r;
}

s32 func_8003B96C(Racer* r) {
    return Racer_HasRouteDir((RacerSub*)&r->unkAC) ? r->unk144 : 0x7FFFF000;
}

Unk39A08* func_8003B9A8(s32 a, s32 b) {
    Unk39A08* r = NULL;
    IdTables* t;
    Unk39A08* e;
    s32 i;

    if (a >= 0) {
        t = gIdTables;
        if (t->tbl32Count > 0 && t->base > 0) {
            e = &t->tbl32[t->count];
            for (i = t->count; i < t->tbl32Count; i++, e++) {
                if (e->kind == 1 && e->unk10 == a && e->unk1C == b) {
                    r = e;
                    break;
                }
            }
        }
    }
    return r;
}

// Finds entries of kind kind in the group of object id and converts them into route positions at and directions dirs
// (the sign — the side of movement); returns the count or 0
// Знаходить записи виду kind у групі об'єкта id і переводить їх у положення на маршруті at та напрями dirs (знак — бік
// руху); повертає кількість або 0
#ifdef NON_MATCHING
// Route_FindKindAts (trkload, restored 2026-10-29 from an old draft): 33 — in the original the address of found[i] is
// reduced to a separate offset (s6 += 4, one more s register and frame 72), ours does sll every time; the e->unk6
// branches do not merge the node computation. Did not help: declaration order, *(found + i), u32 i, pointer at++.
// Permuter (9 min) — only hacks
// Checked against asm 2026-12-14: the logic matches.
// 2026-12-16: node index as a ternary on k (k = seg->first first): vt 62 -> 27, and found[i] now gets its own offset
// giv as in the original; remaining: the original adjusts k with an if and multiplies once after the join (that form
// loses the found[i] giv again — 62)
// Route_FindKindAts (trkload, відновлено 2026-10-29 зі старої чернетки): 33 — в оригіналі адреса found[i] зведена до
// окремого зсуву (s6 += 4, ще один s-регістр і кадр 72), у нас sll щоразу; гілки e->unk6 не зливають обчислення node.
// Не допомогли: порядок оголошень, *(found + i), u32 i, вказівник at++. Permuter (9 хв) — лише хаки
// Звірено з asm 2026-12-14: логіка збігається.
// 2026-12-16: індекс node тернарним виразом від k (спершу k = seg->first): vt 62 -> 27, і found[i] тепер має
// власний giv зсуву, як в оригіналі; лишилось: оригінал поправляє k через if і множить один раз після злиття (у такій
// формі giv для found[i] знову зникає — 62)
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

    p = func_8003B9A8(id, 0);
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
                r = func_80039C38((RefHolder*)e);
                if (r == NULL) {
                    return 0;
                }
                route = &l->routes[r->unk2];
                seg = &l->segs[route->seg + r->unk4];
                if (e->unk6 > 0) {
                    k = seg->first;
                    node = &l->nodes[r->kind > 0 ? k : k - 1 + seg->count];
                    dirs[i] = r->kind;
                } else {
                    k = seg->first;
                    node = &l->nodes[r->kind <= 0 ? k : k - 1 + seg->count];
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
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Route_FindKindAts);
#endif

// Writes into out the unkA field of entries of type kind from the group of object id; the count or 0
// Записує в out поле unkA записів типу kind із групи об'єкта id; кількість або 0
s32 IdTables_CollectValsById(s32 id, s32 kind, s32* out, s32 max) {
    Ent12* found[4];
    s32 n = 0;
    Unk39A08* p;
    Ent12* g;
    s32 i;

    if (id < 0 || kind < 0) {
        return 0;
    }
    p = func_8003B9A8(id, 0);
    if (p != NULL && p->list != NULL) {
        g = IdTables_FindInList(p->list->unk0);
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
u8* TrkGrp_FindEntry(Unk3BD2C* a, s32 kind, s32 sub, s32* val, Ent12** found) {
    u8* res = NULL;
    s32 i;
    Ent12* e;
    Ent12* r;

    if (a != NULL && a->grp != NULL) {
        for (i = 0; i < a->grp->count; i++) {
            e = &gIdTables->items[a->grp->first + i];
            if (e->kind == kind && e->unkA == sub) {
                r = &gIdTables->refs[e->unk2];
                res = a->unk0->data + (a->unk4->base + r->unk4) * 0x1C;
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
u8* TrkData_FindAtPos(Unk3BD2C* a, s32 pos, s32 sub, s32* val) {
    u8* res = NULL;
    Unk3BD2C4* h;
    Unk3BD2C0* d;
    u8* e;
    Ent12* g;
    Ent12* it;
    Ent12* r;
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
                            r = &gIdTables->refs[it->unk2];
                            if (e == d->data + (h->base + r->unk4) * 0x1C) {
                                res = e;
                                if (it->unk6 > 0) {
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
// (Ent104 of the track file): switches to the first one where its node is closer than on the current one
// Якщо об'єкт стоїть на звичайному маршруті неподалік вузла (Route_NextJunction), пробує сусідні ділянки вузла (Ent104
// файлу траси): переходить на першу, де до її вузла ближче, ніж на поточній
void Obj_SwitchToNearerSeg(Unk36614* p) {
    Ent104* t = NULL;
    Ent20List* list;
    RouteAt at;
    RoutePos pos;
    s32 v[3];
    s32 dv[3];
    s32 id;
    s32 best;
    s32 i;
    Ent24* e;
    Ent32* r;
    RouteSeg* seg;
    RouteNode* n;
    s32 len;
    Ent120* s;
    s32 k;
    s32 dist;

    if (p->route.key >> 16 != 0 || p->unk174 == 0 || !(p->flags & 1)) {
        return;
    }
    list = p->unk148;
    Mem_Set32(&at, 0, sizeof(at));
    at.list = list;
    dist = Route_NextJunction(&p->route, &id, 0);
    if (id == -1 || dist > 0x31FFFF) {
        return;
    }
    n = p->unk154;
    Vec3_AddScaledS(n->org, n->r1, p->unk15C, v);
    dv[0] = ((s32*)p->unkB8)[0] - v[0];
    dv[1] = ((s32*)p->unkB8)[1] - v[1];
    dv[2] = ((s32*)p->unkB8)[2] - v[2];
    best = Vec_ApproxLen(dv[0] >> 16, dv[1] >> 16, dv[2] >> 16);
    if (list->unk10 == 1 && list->unkC == 0) {
        t = func_80039AFC(list->unk0);
    }
    if (t == NULL) {
        return;
    }
    for (i = 0; i < t->count; i++) {
        e = &t->ents[i];
        if (p->route.key >> 16 == 0 && (p->route.key & 0xFFFF) == e->id) {
            continue;
        }
        r = func_80039C90((Ent32Holder*)list, e->id);
        if (r == NULL) {
            return;
        }
        seg = &list->segs[r->seg];
        if (e->unk2 > 0) {
            n = &list->nodes[seg->first];
            len = 0;
        } else {
            n = &list->nodes[seg->first + seg->count - 1];
            len = n->len;
        }
        at.route = (RouteEnt*)r;
        at.seg = seg;
        at.node = n;
        at.unk14 = len;
        n = Route_AdvanceTo((RacerSub*)&p->unkAC, &at, (s32*)p->unkB8);
        at.unk10 = Plane_SignedDist(p->unkB8, (u8*)n->r0, (u8*)n->org);
        at.unk14 = Plane_SignedDist(p->unkB8, (u8*)n->r1, (u8*)n->org);
        RoutePos_FromAt(p->unk1C2, &at, &pos);
        Vec3_AddScaledS(n->org, n->r1, at.unk14, v);
        dv[0] = ((s32*)p->unkB8)[0] - v[0];
        dv[1] = ((s32*)p->unkB8)[1] - v[1];
        dv[2] = ((s32*)p->unkB8)[2] - v[2];
        if (Vec_ApproxLen(dv[0] >> 16, dv[1] >> 16, dv[2] >> 16) < best && p->route.key >> 16 == 0
            && pos.key >> 16 == 0 && p->route.key != pos.key) {
            Mem_Copy32(&p->unk148, &at, sizeof(at));
            Mem_Copy32(&p->route, &pos, sizeof(pos));
            Route_UpdateMove((Obj1F0*)p, 1, NULL, -1);
            func_8003DF54((Obj1F0*)p, 1, -1);
            s = Route_Find(id);
            if (s != NULL) {
                p->unk1AC = s;
            }
            if (p->unk1AC != NULL && (p->unkAC >> 5) < 2) {
                k = p->unkAC & 0x1F;
                if (k >= gNumRacers) {
                    k -= gNumRacers;
                }
                if (s != NULL) {
                    p->unk1AC->players |= 1 << k;
                } else {
                    p->unk1AC->players &= ~(1 << k);
                }
            }
            Obj_SetRouteEnt((Unk3AF9C*)&p->unkAC, 1, 0);
            p->unk144 = Racer_TrackDist((RacerSub*)&p->unkAC);
            return;
        }
    }
}

// Writes into out up to max ids of active (unk0 != -1) entries gTrkSlots[0..D_8005B31C]; returns the count
// Записує в out до max id активних (unk0 != -1) записів gTrkSlots[0..D_8005B31C]; повертає кількість
s32 TrkSlot_ListActive(s32* out, s32 max) {
    TrkSlot* e;
    s32 n = 0;
    s32 i;

    if (out != NULL) {
        for (i = 0; i <= D_8005B31C; i++) {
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

Ent20* func_8003C494(s32 id, s32 key) {
    Ent20* r = NULL;
    Unk39A08* v;
    Ent20List* l;
    Ent20* e;
    s32 i;

    v = func_80039A08(key);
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

s32 func_8003C520(UnkC520* p) {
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

s32 func_80095410(Unk36614* o);
extern s32 D_800531A0[]; // distance threshold to a node by difficulty / поріг відстані до вузла за складністю

// State flags of object o: 0x80 — route of kind 1; 1 — moves against its section (bit 7 of unk43C->unk0) nearly
// parallel to the section direction while func_80095410 returns 0; 2 — func_80095410 returns nonzero; 0x10/0x40 —
// close to the junction ahead, its first/second neighbouring section is in the object's list
// Прапорці стану об'єкта o: 0x80 — маршрут виду 1; 1 — рухається проти своєї ділянки (біт 7 unk43C->unk0) майже
// паралельно її напрямку, а func_80095410 повертає 0; 2 — func_80095410 повертає не 0; 0x10/0x40 — поблизу розвилки
// попереду її перша/друга сусідня ділянка є в списку об'єкта
s32 Obj_RouteHudFlags(Unk36614* o) {
    s32 fl = (((u16*)&o->route.key)[1] == 1) << 7;
    s32 n;
    s32 id;
    s32 pair[3];
    Ent120* l;

    if (!func_80095410(o) && (o->unk43C->unk0 & 0x80) &&
        ABS(Vec3_DotS((s16*)o->unk1C2, o->unk154->r1)) > 0xC000) {
        fl |= 1;
    }
    if (!(fl & 1) && func_80095410(o)) {
        fl |= 2;
    }
    if ((fl & 3) == 0 && ((u16*)&o->route.key)[1] == 0) {
        n = Route_NextJunction(&o->route, &id, 1);
        if (id != -1 && D_800531A0[gGameState->difficulty] >= n) {
            l = Route_FindLinked(o->unk1AC, id);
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

// Neighbour of group l past the end of the route (the side of greater pos, Ent8.fwd; for an Ent104 node — beyond
// boundary x): the list of its routes or NULL
// Сусід групи l за кінцем маршруту (бік більшого pos, Ent8.fwd; для вузла Ent104 — за межею x): список його маршрутів
// або NULL
Ent20List* RouteGrp_FwdRoutes(RacerSub* unused, Ent20List* l, s32 x) {
    s32 id = -1;
    Ent20List* r = NULL;
    Unk39A08* o = func_80039A08(l->unk0);
    Unk39A08* p;
    Ent8* e;
    Ent104* t;
    Ent24* y;

    if (o == NULL) {
        return r;
    }
    if (o->kind == 0) {
        e = IdTables_Find(l->unk0);
        if (e != NULL) {
            id = e->fwd;
        }
    } else {
        t = func_80039AFC(l->unk0);
        if (t != NULL) {
            if (o->unk1C != 0) {
                y = func_8003A37C(t, x);
                if (y == NULL) {
                    goto done;
                }
                if (y->unk2 > 0) {
                    id = y->link;
                    goto done;
                }
            }
            id = t->next;
        }
    }
done:
    p = func_80039A08(id);
    if (p != NULL) {
        r = p->list;
    }
    return r;
}

// The same for the neighbour before the start of the route (the side of smaller pos, Ent8.back)
// Те саме для сусіда перед початком маршруту (бік меншого pos, Ent8.back)
Ent20List* RouteGrp_BackRoutes(s32 unused, s32* idp, s32 x) {
    s32 id = -1;
    Ent20List* r = NULL;
    Unk39A08* o = func_80039A08(*idp);
    Unk39A08* p;
    Ent8* e;
    Ent104* t;
    Ent24* y;

    if (o == NULL) {
        return r;
    }
    if (o->kind == 0) {
        e = IdTables_Find(*idp);
        if (e != NULL) {
            id = e->back;
        }
    } else {
        t = func_80039AFC(*idp);
        if (t != NULL) {
            if (o->unk1C == 0) {
                id = t->next;
            } else {
                y = func_8003A37C(t, x);
                if (y == NULL) {
                    goto done;
                }
                if (y->unk2 > 0) {
                    id = t->next;
                } else {
                    id = y->link;
                }
            }
        }
    }
done:
    p = func_80039A08(id);
    if (p != NULL) {
        r = p->list;
    }
    return r;
}

// Registers id in the gTrkSlots table with value val for side side. If id is already there: in two-side mode (bit 0x10
// in gGameState->raceMode) the other side adds its value (-1), otherwise -3. A new id goes into a free entry (1; the
// second side — 0, counter D_8005B320, highest index D_8005B31C); without a free entry — 0
// Реєструє id у таблиці gTrkSlots зі значенням val для сторони side. Якщо id уже є: у режимі двох сторін (біт 0x10 у
// gGameState->raceMode) інша сторона дописує своє значення (-1), інакше -3. Новий id іде у вільний запис (1; друга
// сторона — 0, лічильник D_8005B320, найбільший індекс D_8005B31C); без вільного запису — 0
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
    D_8005B320++;
    if (free >= D_8005B31C) {
        D_8005B31C = free;
    }
    return 1;
set:
    gTrkSlots[i].buf[side] = val;
    return -1;
fail:
    return 0;
}


#ifdef NON_MATCHING
// trkload.c, ~73 mismatches: the original computes (and does not use) &gRacers[side ^ 1] before the loop; a different
// allocation of induction variables
// Unregisters id for side side: if the other side still holds the entry, only clears its own value (returns the index
// if the entry passes to the other side, otherwise 6); if not — frees the entry (-1)
// Checked against asm 2026-12-14: the logic matches.
// trkload.c, ~73 розбіжності: оригінал обчислює (і не використовує) &gRacers[side ^ 1] перед циклом; інший розподіл
// індукційних змінних
// Знімає реєстрацію id стороною side: якщо інша сторона ще тримає запис, лише чистить своє значення (повертає індекс,
// якщо запис переходить до іншої сторони, інакше 6); якщо ні — звільняє запис (-1)
// Звірено з asm 2026-12-14: логіка збігається.
s32 TrkSlot_Release(s32 id, s32 side) {
    s32 i;
    TrkSlot* e;

    for (i = 0, e = gTrkSlots; i <= D_8005B31C; i++, e++) {
        if (e->id == -1 || e->id != id) {
            continue;
        }
        if (gTrkSlots[i].buf[side ^ 1] != 0) {
            gTrkSlots[i].buf[side] = 0;
            if (e->side == side) {
                e->side = side ^ 1;
                return i;
            }
            return 6;
        }
        e->id = -1;
        e->buf[0] = 0;
        e->buf[1] = 0;
        D_8005B320--;
        if (i >= D_8005B31C && D_8005B31C != -1) {
            while (gTrkSlots[D_8005B31C].id == -1 && --D_8005B31C != -1) {
            }
        }
        return -1;
    }
    return -1;
}
#else
INCLUDE_ASM("asm/nonmatchings/trkload", TrkSlot_Release);
#endif

// Picks one of the n positions at: an opponent (not a player, mode 2 in unk43C->unk1, speed < 0x83) takes the one that
// leads to the section of the last racer in its list unk3BE; otherwise — the one that leads to a random section from
// the linked route entry. Returns its index, or n - 2 if none fits (with no route entries and n == 2 — a random index)
// Вибирає одне з n положень at: суперник (не гравець, режим 2 в unk43C->unk1, швидкість < 0x83) бере те, що веде на
// ділянку останнього гонщика зі свого списку unk3BE; інакше — те, що веде на випадкову ділянку з пов'язаного запису
// маршруту. Повертає його індекс або n - 2, якщо жодне не підходить (без записів маршруту і з n == 2 — випадковий)
s32 Racer_PickBranch(Unk36614* o, RouteAt* at, s32 n) {
    s32 res = n - 2;
    s32 id = -1;
    Ent120* l;
    u32 k;
    s32 i;
    u16 v;
    Racer* r;

    if (o->unkAC >= gGameState->numPlayers && (o->unk43C->unk1 & 0xF) == 2 && o->speed < 0x83) {
        v = o->unk3BE[o->unk3B2 - 1].id;
        if (v != 0xE0 && (v >> 5) == 0) {
            r = &gRacerTbl[v];
            if (r != NULL) {
                id = *(u16*)&r->route.key;
            }
        }
    }
    if (D_800D6170.count != -1) {
        l = Route_FindLinked(o->unk1AC, at[0].list->unk8);
        if (l == NULL) {
            return res;
        }
        k = 0;
        if (l->count >= 2) {
            k = Rand_Next() % n;
        }
        for (i = 0; i < n; i++) {
            if (o->unkAC >= gGameState->numPlayers && (o->unk43C->unk1 & 0xF) == 2 && id != -1) {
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

void func_80093E6C(void);
void func_800950E8(void);
#ifndef PC_PORT
int strncmp(const char* a, const char* b, int n);
#endif
s32 TrkFile_Parse(s32 a, u16 id);
extern char D_8005AEEC[]; // "GRPT"
extern char D_8005AEF4[]; // "SUBT"
extern char D_8005AEFC[]; // "SLCT"
extern char D_8005AF04[]; // "XSIH"
extern char D_8005AF0C[]; // "XSDH"
extern char D_8005AF14[]; // "XSAI"
extern char D_8005AF1C[]; // "DIST"
extern char D_8005AF24[]; // "SEG_"
extern char D_8005AF2C[]; // "BGDT"
extern char D_8005AF34[]; // "BSDT"
extern char D_8005AF3C[]; // "BZDT"
extern char D_8005AF44[]; // "NMBD"
extern Ent20List* D_8005AD54; // first loaded track file / перший завантажений файл траси

// Registers track file a under id for side side and parses it. Returns 2 if id is outside the table; |result of
// TrkSlot_Register| if that result is not positive; 0 if TrkFile_Parse failed; otherwise 1. On success, if either
// player's racer has not finished yet (unk43C->unk28 == 0), calls the overlay code
// Реєструє файл траси a під id для сторони side і розбирає його. Повертає 2, якщо id поза таблицею; |результат
// TrkSlot_Register|, якщо він не додатний; 0, якщо TrkFile_Parse не вдалася; інакше 1. У разі успіху, якщо гонщик
// котрогось із гравців ще не фінішував (unk43C->unk28 == 0), викликає код оверлея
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
        if ((gPlayer1Racer != NULL && gPlayer1Racer->unk43C->unk28 == 0)
            || (gPlayer2Racer != NULL && gPlayer2Racer->unk43C->unk28 == 0)) {
            func_80093E6C();
            func_800950E8();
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
    Ent20List* l;
    Unk39A08* o;
    u8* c;
    s32* ch;
    u8* end;
    Bsdt28* e;

    o = func_80039A08(id);
    if (o == NULL) {
        return 0;
    }
    l = (Ent20List*)a;
    c = (u8*)l + 0x6C;
    end = (u8*)l + 0x4000;
    for (; c < end; c += ch[1]) {
        ch = (s32*)c;
        if (strncmp((char*)ch, D_8005AEEC, 4) == 0) {
            l->routes = (struct RouteEnt*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AEF4, 4) == 0) {
            l->segs = (RouteSeg*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AEFC, 4) == 0) {
            l->nodes = (RouteNode*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF04, 4) == 0) {
            l->zones = (RouteZone*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF0C, 4) == 0) {
            l->blocks = (RoadSect*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF14, 4) == 0) {
            l->xsai = (Xsai14*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF1C, 4) == 0) {
            l->marks = (struct RouteMark*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF24, 4) == 0) {
            l->ents = (Ent20*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF2C, 4) == 0) {
            l->edges = (struct Edge14*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF34, 4) == 0) {
            l->unk60 = (Bsdt28*)(c + 8);
        } else if (strncmp((char*)ch, D_8005AF3C, 4) == 0) {
            l->unk64 = c + 8;
        } else if (strncmp((char*)ch, D_8005AF44, 4) == 0) {
            l->edgeList = (struct Edge18List*)(c + 8);
        } else {
            break;
        }
    }
    o->list = l;
    if (D_8005AD54 == NULL) {
        D_8005AD54 = l;
    }
    if ((gGameState->raceMode & 0x10) && l != NULL && l->unk0 == 11) {
        e = &l->unk60[39];
        e->p0[0] = 0xB897B7D;
        e->p0[1] = -0xF23AC;
        e->p0[2] = 0x1538BC84;
        e = &l->unk60[10];
        e->p0[0] = 0xB775E29;
        e->p0[1] = -0xF44B7;
        e->p0[2] = 0x1515ACCF;
        e = &l->unk60[25];
        e->p0[0] = 0xB38FCEC;
        e->p0[1] = -0xF44B7;
        e->p0[2] = 0x15361E79;
        e = &l->unk60[34];
        e->p0[1] = e->p1[1];
    }
    if (l != NULL && l->unk0 == 105) {
        e = &l->unk60[63];
        e->p0[0] = -0x12DBCE53;
        e->p0[1] = -0x1F9D800;
        e->p0[2] = -0x1438987C;
        e = &l->unk60[62];
        e->p1[0] = -0x12DBCE53;
        e->p1[1] = -0x1F9D800;
        e->p1[2] = -0x1438987C;
        e->p0[0] = -0x12F72736;
        e->p0[1] = -0x1F5C2B3;
        e->p0[2] = -0x1439B963;
        e = &l->unk60[61];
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
        if (pl->unk148[0] == old) {
            func_8003D7C4((Obj1F0*)((u8*)pl + 0xAC), d);
            Obj_RelocateZoneRefs((Obj1F0*)pl, d);
        }
    }
    list = gRacerList;
    for (i = *list->lastIndex, r = list->first; i >= 0; i--, r = (Racer*)((u8*)r + list->stride)) {
        if (r->unk140 != 0 && r->at.list == old) {
            func_8003D7C4((Obj1F0*)&r->unkAC, d);
            Obj_RelocateZoneRefs((Obj1F0*)r, d);
            if (r->unk358 != NULL && r->listNext != 0) {
                func_8003D7C4((Obj1F0*)&r->unk358->unkAC, d);
                Obj_RelocateZoneRefs((Obj1F0*)r->unk358, d);
            }
        }
        if ((r->model->u25C.animClass == 3 || r->model->u25C.animClass == 4) && r->model->unk140 != 0
            && r->model->at.list == old) {
            m = r->model;
            func_8003D7C4((Obj1F0*)&m->unkAC, d);
            Obj_RelocateZoneRefs((Obj1F0*)m, d);
        }
        if (r->unk358 != NULL && r->listNext != 0 && (r->model->unk23C & 0x10)) {
            if (r->unk358->model->u25C.animClass == 3 || r->unk358->model->u25C.animClass == 4) {
                m = r->unk358->model;
                if (m->unk140 != 0 && m->at.list == old) {
                    func_8003D7C4((Obj1F0*)&m->unkAC, d);
                    Obj_RelocateZoneRefs((Obj1F0*)m, d);
                }
            }
        }
    }
    list = &gRacerList[2];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->unkAC != 0 && m->at.list == old) {
            func_8003D7C4((Obj1F0*)&m->unkAC, d);
            Obj_RelocateZoneRefs((Obj1F0*)m, d);
        }
    }
    list = &gRacerList[3];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->unkAC != 0 && m->at.list == old) {
            func_8003D7C4((Obj1F0*)&m->unkAC, d);
            Obj_RelocateZoneRefs((Obj1F0*)m, d);
        }
    }
    list = &gRacerList[4];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->unkAC != 0 && m->at.list == old) {
            func_8003D7C4((Obj1F0*)&m->unkAC, d);
            Obj_RelocateZoneRefs((Obj1F0*)m, d);
        }
    }
    list = &gRacerList[5];
    for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
        if (m->unkAC != 0 && m->at.list == old) {
            func_8003D7C4((Obj1F0*)&m->unkAC, d);
        }
    }
    list = &gRacerList[6];
    for (i = *list->lastIndex, q = (RacerSub*)list->first; i >= 0; i--, q = (RacerSub*)((u8*)q + list->stride)) {
        if (q->unk0 != 0 && (s32)q->at.list == old) {
            func_8003D7C4((Obj1F0*)q, d);
        }
    }
}

// Shifts pointer unk1EC by d (after the block is moved in memory)
// Зсуває вказівник unk1EC на d (після переміщення блоку в пам'яті)
void Obj_RelocateZoneRefs(Obj1F0* o, s32 d) {
    u8* v = o->unk1EC;

    if (v != NULL) {
        v += d;
    }
    o->unk1EC = v;
}

void func_8003D7C4(Obj1F0* o, s32 d) {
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

extern s32 D_8005AD48;
s32 TrkSlot_Release(s32 id, s32 side);
void func_8008C000(void* o, s32 kind);

// Loads track file id for player side: 2 — not needed (id outside the table, no file, or the player or their racer is
// already on it), 0 — TrkFile_Parse failed, 1 — done. With two players the file is moved into a slot of gTrkSlots
// (TrkFile_Relocate), otherwise reset, and the visibility of the list objects is rechecked
// Завантажує файл траси id для гравця side: 2 — не треба (id поза таблицею, файлу немає або гравець чи його гонщик уже
// на ньому), 0 — TrkFile_Parse не вдалася, 1 — готово. У грі вдвох файл переносять у слот gTrkSlots
// (TrkFile_Relocate), інакше скидають і заново перевіряють видимість об'єктів списків
s32 TrkFile_LoadForPlayer(u16 id, s32 side) {
    Unk39A08* o;
    Racer* r;
    s32 k;
    s32 buf;
    Ent20List* old;
    RacerList* list;
    s32 i;
    Racer* m;
    RacerSub* q;

    if (id < gIdTables->tbl32Count) {
        o = func_80039A08(id);
        if (o != NULL && o->list != NULL) {
            r = gRacers[side];
            if (!((gPlayers[side].unk148[0] != 0 && ((Ent20List*)gPlayers[side].unk148[0])->unk0 == id)
                || (r != NULL && r->model->u25C.animClass < 3 && r->at.list != 0 && ((Ent20List*)r->at.list)->unk0 == id)
                || (r != NULL && (r->model->u25C.animClass == 3 || r->model->u25C.animClass == 4) && r->model->at.list != 0
                    && ((Ent20List*)r->model->at.list)->unk0 == id)
                || ((gGameState->raceMode & 1) && gPlayers[side].unk304 != 0 && D_8005AD48 == 1))) {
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
                func_80093E6C();
                func_800950E8();
                list = &gRacerList[2];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->unkAC != 0 && (m->unk140 = Obj_CheckVisible((RacerSub*)&m->unkAC)) == 0) {
                        func_8008C000(&m->unkAC, 2);
                    }
                }
                list = &gRacerList[3];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->unkAC != 0 && (m->unk140 = Obj_CheckVisible((RacerSub*)&m->unkAC)) == 0) {
                        func_8008C000(&m->unkAC, 3);
                    }
                }
                list = &gRacerList[4];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->unkAC != 0 && (m->unk140 = Obj_CheckVisible((RacerSub*)&m->unkAC)) == 0) {
                        func_8008C000(&m->unkAC, 4);
                    }
                }
                list = &gRacerList[5];
                for (i = *list->lastIndex, m = list->first; i >= 0; i--, m = (Racer*)((u8*)m + list->stride)) {
                    if (m->unkAC != 0 && (m->unk140 = Obj_CheckVisible((RacerSub*)&m->unkAC)) == 0) {
                        func_8008C000(&m->unkAC, 5);
                    }
                }
                list = &gRacerList[6];
                for (i = *list->lastIndex, q = (RacerSub*)list->first; i >= 0;
                     i--, q = (RacerSub*)((u8*)q + list->stride)) {
                    if (q->unk0 != 0 && (q->unk94 = Obj_CheckVisible(q)) == 0) {
                        func_8008C000(q, 6);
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

    d[0] = *(s16*)(*(u8**)(o + 0x154) + 0xE) << 4;
    d[1] = *(s16*)(*(u8**)(o + 0x154) + 0x12) << 4;
    a = Fix_MulInl(d[0], *(s32*)(o + 0xB8) - *(s32*)(e + 0x14)) + Fix_MulInl(d[1], *(s32*)(o + 0xC0) - *(s32*)(e + 0x1C));
    b = Fix_MulInl(d[0], *(s32*)(o + 0xB8) - *(s32*)(e + 8)) + Fix_MulInl(d[1], *(s32*)(o + 0xC0) - *(s32*)(e + 0x10));
    return ((a ^ b) >> 31) != 0;
}

s32 func_8003DDB0(Obj1F0* o) {
    s32 r = -1;
    void* e;

    if (o != NULL) {
        if (o->unk16A != 1) {
            return r;
        }
        e = func_80039AFC(o->unk148->unk0);
        if (e != NULL) {
            r = Route_FindInterval(o->unkB8, e, 0, 0, r);
        }
    }
    return r;
}

s32 func_8003EE68(Obj1F0* o, UnkEE68* a, UnkEE68b* b, s32 c);
s32 Route_UpdateZone(RouteAt* a, RoutePos* b, UnkEE68* c, s32 d);

// Updates the object's movement along the route (reset == 1 — from scratch); 1 if the object was or is on a node with
// flag 1
// Оновлює рух об'єкта маршрутом (reset == 1 — з нуля); 1, якщо об'єкт був або є на вузлі з прапорцем 1
u8 Route_UpdateMove(Obj1F0* o, s32 reset, UnkEE68b* b, s32 c) {
    s32 had = 0;
    s32 r;

    if (o->trk.unk0 != 0) {
        had = o->trk.flags & 1;
    }
    if (reset == 1) {
        o->trk.unk0 = 0;
        o->trk.zone = NULL;
        o->trk.unk8 = 0;
        o->trk.unkC = 0;
    }
    if (o->unk16A == 1) {
        if (o->trk.zone != NULL && o->trk.zone->block >= 0) {
            o->trk.zone = NULL;
        }
        r = func_8003EE68(o, &o->trk, b, c);
    } else {
        if (o->trk.zone != NULL && o->trk.zone->block < 0) {
            o->trk.zone = NULL;
        }
        r = Route_UpdateZone((RouteAt*)&o->unk148, (RoutePos*)&o->unk168, &o->trk, c);
        if (b != NULL) {
            b->unkC = 0;
        }
    }
    if (o->trk.unk0 != 0 && ((o->trk.flags & 1) || had)) {
        r = 1;
    }
    return r;
}

void func_8003DF54(Obj1F0* o, s32 reset, s32 x) {
    if (reset == 1) {
        Mem_Set32(&o->unk1EC, 0, 12);
    }
    if (o->unk16A == 1) {
        o->unk1EC = NULL;
        if (o->unk1F0 == (ZoneRef*)-1) {
            o->unk1F0 = NULL;
        }
        Obj_FindRouteEdge(o, x);
    } else {
        o->unk1F0 = NULL;
        if (o->unk1EC == (u8*)-1) {
            o->unk1EC = NULL;
        }
        Obj_SetNodeZoneRefs(o);
    }
}

// Object step on the route: updates the movement, switches to the neighbouring route if needed
// and sets flag 0x40 if the object is on a node
// Крок об'єкта на маршруті: оновлює рух, за потреби переходить на сусідній маршрут
// і ставить прапорець 0x40, якщо об'єкт на вузлі
void RouteObj_Step(Obj1F0* o) {
    UnkEE68b tmp;
    s32 r;
    s32 hit;

    r = func_8003DDB0(o);
    hit = Route_UpdateMove(o, 0, &tmp, r);
    if ((o->unkAC >> 5) < 2 && ((o->trk.flags & 0x20) || (o->trk.unk0 != 0 && (o->trk.flags & 1)))
        && o->unk16A == 1 && o->unk14C[1] == 1 && tmp.unkC != 0 && o->unk150 != tmp.unk8 && tmp.unk4 != NULL
        && tmp.unk4[1] == o->unk14C[1]) {
        Mem_Copy32(&o->unk148, &tmp, sizeof(tmp));
        RoutePos_FromAt(o->unk1C2, (RouteAt*)&o->unk148, (RoutePos*)&o->unk168);
    }
    if (o->trk.flags & 0x41) {
        hit = 1;
    }
    func_8003DF54(o, 0, r);
    o->trk.flags |= -hit & 0x40;
}

// For each object of the list in the scratchpad (0x1F800000 — the end) — RouteObj_Step (and for o->unk358); for an
// object with bit 0x800 in unk238 sets bit 0x40 in flags
// Для кожного об'єкта списку в scratchpad (0x1F800000 — кінець) — RouteObj_Step (і для o->unk358); об'єкту з бітом
// 0x800 в unk238 ставить біт 0x40 у flags
void Obj_StepRouteAll(void) {
    Unk36614** pp;
    Unk36614* o;

    for (pp = (Unk36614**)0x1F800004; o = *pp, pp < *(Unk36614***)0x1F800000; pp++) {
        RouteObj_Step((Obj1F0*)o);
        if (o->unk358 != NULL) {
            RouteObj_Step((Obj1F0*)o->unk358);
        }
        if (o->unk238 & 0x800) {
            o->flags |= 0x40;
        }
    }
}


// The road block (RoadSect) at the edge of route section id in list l (only for l with one neighbour in the edge
// direction, unk10 == 1, unkC == 0): the first zone of the section if the Ent24 boundary leads forward (unk2 > 0),
// otherwise the last one; *dir — the boundary direction. NULL — there is no block
// Блок дороги (RoadSect) на краю ділянки маршруту id у списку l (лише для l з одним сусідом за напрямком ребра, unk10
// == 1, unkC == 0): перша зона ділянки, якщо межа Ent24 веде вперед (unk2 > 0), інакше остання; *dir — напрямок межі.
// NULL — блоку немає
RoadSect* func_8003E1E8(Ent20List* l, s32 id, s32* dir) {
    Ent104* t = NULL;
    RoadSect* res = NULL;
    Ent24* lk;
    RouteEnt* r;
    RouteSeg* seg;
    RouteZone* z;

    if (l != NULL && l->unk10 == 1 && l->unkC == 0) {
        t = func_80039AFC(l->unk0);
    }
    if (t != NULL) {
        lk = func_8003A37C(t, id);
        if (lk != NULL) {
            r = (RouteEnt*)func_80039C90((Ent32Holder*)l, id);
            if (r != NULL) {
                seg = &l->segs[r->seg];
                if (seg != NULL) {
                    if (lk->unk2 > 0) {
                        z = &l->zones[seg->firstZone];
                    } else {
                        z = &l->zones[seg->firstZone + seg->numZones - 1];
                    }
                    if (z->block >= 0) {
                        *dir = lk->unk2;
                        res = &l->blocks[z->block];
                    }
                }
            }
        }
    }
    return res;
}


// Ent20List.edgeList
typedef struct Edge18List {
    /* 0x00 */ u8 pad0[2];
    /* 0x02 */ s16 count;
    /* 0x04 */ Edge18 ent[1];
} Edge18List;

// The edge from the object's route list that connects the two nearest nodes (via Route_FindInterval), or NULL
// Ребро зі списку маршруту об'єкта, що з'єднує два найближчі вузли (за Route_FindInterval), або NULL
Edge18* Route_FindEdge(Obj1F0* o) {
    s32 r = -1;
    s32 i;
    void* t;
    Ent24* n1;
    Ent24* n2;
    Edge18List* l;
    Edge18* e;

    if (o != NULL) {
        if (o->unk140 == 0) {
            return NULL;
        }
        if (o->unk148 == NULL || o->unk148->edgeList == NULL) {
            return NULL;
        }
        t = func_80039AFC(o->unk148->unk0);
        if (t != NULL) {
            r = Route_FindInterval(o->unkB8, t, &n1, &n2, r);
        }
        if (r < 0) {
            return NULL;
        }
        l = o->unk148->edgeList;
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

#ifdef NON_MATCHING
// Road_ClassifyOffset (trkload): 3 instructions — registers v0/v1 in ABS(x) right after the branches merge (x = 0 when
// x and sgn have different signs); permuter finds only a hack with an uninitialized variable
// Explicit ABS forms ((x + s) ^ s, (s ^ x) - s), a separate variable d (before or after zeroing), ternary zeroing — the
// same 3 or worse.
// Zeroing x with a ternary expression or if/else with ABS in the branch gives 95+ (a different structure). Permuter
// (900 s, 2026-10-30): `x = (x >> 31) ^ ((x >> 31) + x)` instead of ABS(x) gives 2 mismatches — no match, so ABS is
// kept
// Compares |x| with the road width w and the width with roadside w2, interpolated between the cross-sections sa and sb
// (t — 16.16): |x| not less than both — out->kind 0 and result 1, not less than w2 but less than w — kind 1, less than
// w2 — kind 4
// 2026-12-13: tried an inline function Abs, a separate sign variable, (x ^ s) - s, `x = res` instead of 0, `(sgn ^ x) <
// 0` — sra always in v1 (v0 in the original); 3
// 2026-12-13 (wave 6): x = res instead of 0 (move s1,s5 in the original) with ABS, (s + x) ^ s through a block variable
// or w, x ^ (w + x) — 2…24; best x = res + `(x >> 31) ^ ((x >> 31) + x)` — 2 (sra in v1, v0 in the original)
// 2026-12-13 (wave 7): according to the lreg dump sra (3 refs over 2 insns) loses to the sum (2 over 1) in local-alloc
// — the sum takes v0. Tried: a = &sa->side[0] before/between zeroing and ABS, s in a block variable, a between the sum
// and xor, x += s; x ^= s — 3…23 (sched1 still puts addiu a after xor)
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, sizes and offsets of
// stores).
// Road_ClassifyOffset (trkload): 3 інструкції — регістри v0/v1 в ABS(x) одразу після злиття гілок (x = 0 при різних
// знаках x і sgn); permuter знаходить лише хак із неініціалізованою змінною
// Явні форми ABS ((x + s) ^ s, (s ^ x) - s), окрема змінна d (до чи після обнулення), тернарне обнулення — ті самі 3
// або гірше.
// Обнулення x тернарним виразом чи if/else з ABS у гілці дає 95+ (інша структура).
// Permuter (900 с, 2026-10-30): `x = (x >> 31) ^ ((x >> 31) + x)` замість ABS(x) дає 2 розбіжності — збігу немає, тож
// лишено ABS
// Порівнює |x| із шириною дороги w і шириною з узбіччям w2, інтерпольованими між перетинами sa і sb (t — 16.16): |x| не
// менше за обидві — out->kind 0 і результат 1, не менше за w2, але менше за w — kind 1, менше за w2 — kind 4
// 2026-12-13: спробувано inline-функцію Abs, окрему змінну знака, (x ^ s) - s, `x = res` замість 0, `(sgn ^ x) < 0` —
// sra завжди у v1 (в оригіналі v0); 3
// 2026-12-13 (хвиля 6): x = res замість 0 (в оригіналі move s1,s5) з ABS, (s + x) ^ s через змінну блоку чи w, x ^ (w +
// x) — 2…24; найкраще x = res + `(x >> 31) ^ ((x >> 31) + x)` — 2 (sra у v1, в оригіналі v0)
// 2026-12-13 (хвиля 7): за дампом lreg sra (3 звертання на 2 insn) програє сумі (2 на 1) у local-alloc — сума бере v0.
// Спробувано: a = &sa->side[0] перед/між обнуленням і ABS, s у змінній блоку, a між сумою й xor, x += s; x ^= s — 3…23
// (sched1 однаково ставить addiu a після xor)
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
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
    a = &sa->side[0];
    if (ka == 2) {
        a = &sa->side[1];
    }
    b = &sb->side[0];
    if (kb == 2) {
        b = &sb->side[1];
    }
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
#else
INCLUDE_ASM("asm/nonmatchings/trkload", Road_ClassifyOffset);
#endif

// Linear interpolation a..b with coefficient t (16.16)
// Лінійна інтерполяція a..b з коефіцієнтом t (16.16)
s32 Fix_Lerp(s32 t, s32 a, s32 b) {
    return Fix_MulInl(0x10000 - t, a) + Fix_MulInl(t, b);
}

s32 func_8003E67C(RoadSect* t, s32 v, s32 kind, s16* out) {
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

s32 RoadSect_InterpState(RoadSect* sa, RouteZone* z, s32 da, s32 db, RoadSect* sb, s32 x, s32 t, UnkEE68* out, s32 sgn);

// Position of object o on the road between the two nearest boundaries of node e: the route section between them, the
// node and the projections onto it (at), the zone and the pair of road sections from XSAI and the fraction t of the way
// along the section; fills a (RoadSect_InterpState), and b with the route position if the route is of kind 1
// Положення об'єкта o на дорозі між двома найближчими межами вузла e: ділянка маршруту між ними, вузол і проєкції на
// нього (at), зона й пара ділянок дороги з XSAI і частка t шляху по ділянці; заповнює a (RoadSect_InterpState), а b —
// положенням на маршруті, якщо маршрут виду 1
u8 Obj_LocateOnRoad(Obj1F0* o, Ent104* e, UnkEE68* a, RouteAt* b, s32 c) {
    RouteAt at;
    s16 dir[3];
    RoutePos rp;
    Ent24* n1;
    Ent24* n2;
    s32 sgn;
    Ent12* found;
    s32 x;
    s32 y;
    RouteSeg* seg;
    RouteNode* node;
    RoadSect* sa;
    RoadSect* sb;
    RouteZone* z;
    s32 da;
    s32 db;
    Ent20List* l;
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
    l = o->unk148;
    t = 0;
    if (e == NULL || l->xsai == NULL) {
        goto done;
    }
    if (Route_FindInterval(o->unkB8, e, &n1, &n2, c) < 0) {
        goto done;
    }
    seg = (RouteSeg*)TrkGrp_FindEntry((Unk3BD2C*)&o->unk148, n1->id, n2->id, &sgn, &found);
    len = seg->unkC;
    Mem_Copy32(&at, &o->unk148, 0x20);
    at.seg = seg;
    at.node = &l->nodes[seg->first];
    node = Route_AdvanceTo((RacerSub*)&o->unkAC, &at, (s32*)o->unkB8);
    RouteNode_Project((s32*)o->unkB8, node, &x, &y);
    if (e->count == 2) {
        x = ABS(x);
    }
    at.unk10 = x;
    at.unk14 = y;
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
        da = n1->unk2;
        db = n2->unk2;
        sa = &(l->blocks)[xs->sectA];
        sb = &(l->blocks)[xs->sectB];
    } else {
        sa = &(l->blocks)[xs->sectB];
        sb = &(l->blocks)[xs->sectA];
        da = n2->unk2;
        db = n1->unk2;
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
                b->unk10 = x;
                b->unk14 = y;
                b->grp = at.grp;
                b->item = found;
            } else {
                b->node = NULL;
            }
        }
    } else {
        r = 1;
        a->unk0 = 0;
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
s32 Route_FindInterval(void* pos, Ent104* t, Ent24** a, Ent24** b, s32 hint) {
    s32 d[4];
    s16 v[3];
    s32 idx = -1;
    s32 nb = 0;
    s32 i;
    Ent24* e;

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
s32 RoadSect_InterpState(RoadSect* sa, RouteZone* z, s32 da, s32 db, RoadSect* sb, s32 x, s32 t, UnkEE68* out, s32 sgn) {
    RoadSide* a;
    RoadSide* b;
    s32 ka;
    s32 kb;
    UnkEE68Ent tmp;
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
    tmp.unk8 = a->unk4;
    res = Road_ClassifyOffset(sa, sb, t, x, ka, kb, sgn, (RoadHit*)out->unk14);
    v = Fix_Lerp(t, sa->unk4, sb->unk4);
    out->ent[0].unk0 = 0;
    out->ent[0].unk8 = 0;
    out->ent[1].unk0 = tmp.unk0;
    out->ent[1].unk8 = tmp.unk8;
    out->unk34 = v;
    out->unk0 = (s32)sa;
    out->zone = z;
    out->unk8 = (s32)sb;
    out->unkC = (s32)z;
    out->flags = (out->flags & ~0xF) | res;
    return 0;
}


s32 func_8003EE68(Obj1F0* o, UnkEE68* a, UnkEE68b* b, s32 c) {
    u8 r = 0;
    Ent20List* p = o->unk148;
    s32 v = 0;
    Ent104* e;

    if (o->unk14C[1] == 1) {
        e = func_80039AFC(p->unk0);
        if (e != NULL) {
            r = Obj_LocateOnRoad(o, e, a, (RouteAt*)b, c);
            v = a->unk0;
        }
    }
    if (v == 0) {
        a->unk0 = 0;
        a->flags &= ~0xF;
        if (b != NULL) {
            b->unkC = 0;
        }
    }
    return r;
}

// Route zone for position b: clamps the position to the first and the last node of the section, keeps the current zone
// c->zone if the position is within it, otherwise searches among the section's zones (by the upper 16 bits). Copies the
// zone block into the tail of c (0x1C..0x34) and computes the func_8003E67C flags. Returns 1 if it searched
// Зона маршруту для позиції b: позицію обмежує першим і останнім вузлом ділянки, поточну зону c->zone лишає, якщо
// позиція в її межах, інакше шукає серед зон ділянки (за старшими 16 бітами). Блок зони копіює в хвіст c (0x1C..0x34) і
// рахує прапорці func_8003E67C. Повертає 1, якщо шукав
s32 Route_UpdateZone(RouteAt* a, RoutePos* b, UnkEE68* c, s32 d) {
    s32 n = 0;
    s32 fl = 0;
    RoadSect* res = NULL;
    s32 ret = 0;
    Ent20List* list = a->list;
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
    v = a->unk10;
    if ((node->idx == 0 && pos < node->start) || (node == last && node->start + node->len < pos)) {
        s32 st = node->start;
        s32 end = st + node->len;

        pos = b->pos;
        pos = end < pos ? end : pos;
        pos = st < pos ? pos : st;
    }
    if (n == 0 || c->unk0 == 0) {
        cur = NULL;
    }
    if (cur != NULL) {
        if (cur->start <= b->pos && b->pos <= cur->end && cur->block >= 0) {
            res = (RoadSect*)c->unk0;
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
        c->unk34 = res->unk4;
        c->ent[1].unk0 = res->side[1].w;
        c->ent[1].unk8 = res->side[1].unk4;
        c->ent[0].unk0 = res->side[0].w;
        c->ent[0].unk8 = res->side[0].unk4;
        fl = func_8003E67C(res, v, v >= 0 ? 2 : 1, c->unk14);
    }
    c->unk0 = (s32)res;
    c->zone = cur;
    c->unk8 = 0;
    c->unkC = 0;
    c->flags = (c->flags & ~0xF) | fl;
    return ret;
}

// Puts into unk1EC the pairs {first ZoneRef, count} of the current route node (RouteNode.zoneRefs)
// Ставить у unk1EC пари {перший ZoneRef, кількість} поточного вузла маршруту (RouteNode.zoneRefs)
void Obj_SetNodeZoneRefs(Obj1F0* o) {
    o->unk1EC = o->unk154->zoneRefs[0];
}

// Route graph edge (0x14 bytes), Ent20List.edges
// Ребро графа маршруту (0x14 байт), Ent20List.edges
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

// Obj1F0 + 0x1EC: the found edge
// Obj1F0 + 0x1EC: знайдене ребро
typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ u16* p; // &v or NULL / &v або NULL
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
void Obj_FindRouteEdge(Obj1F0* o, s32 x) {
    s32 r = -1;
    s32 found = 0;
    Hit1EC* h;
    void* t;
    Ent24* n1;
    Ent24* n2;
    Ent20List* l;
    Edge14* e;
    s32 n;
    s32 i;

    if (o == NULL) {
        return;
    }
    h = (Hit1EC*)&o->unk1EC;
    t = func_80039AFC(o->unk148->unk0);
    if (t != NULL) {
        r = Route_FindInterval(o->unkB8, t, &n1, &n2, x);
    }
    if (r < 0) {
        return;
    }
    l = o->unk148;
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

Ent120* Route_Find(s32 id) {
    s32 i;
    Ent120* r = NULL;

    for (i = 0; i < D_800D6170.count; i++) {
        if (D_800D6170.ents[i].id == id) {
            r = &D_800D6170.ents[i];
            break;
        }
    }
    return r;
}

// Searches for id in list l: l itself or the linked D_800D6170 entry
// Шукає id у списку l: сам l або пов'язаний запис D_800D6170
Ent120* Route_FindLinked(Ent120* l, s32 id) {
    Ent120* r = NULL;
    s32 i;
    s32 j;

    if (D_800D6170.count == -1) {
        return r;
    }
    if (l != NULL && id != -1) {
        if (l->id == id) {
            r = l;
        } else {
            for (i = 0; i < l->count; i++) {
                if (l->links[i] == id) {
                    for (j = 0; j < D_800D6170.count; j++) {
                        if (D_800D6170.ents[j].id == id) {
                            r = &D_800D6170.ents[j];
                            break;
                        }
                    }
                }
            }
        }
    }
    return r;
}

// The first D_800D6170 entry whose list contains id
// Перший запис D_800D6170, у списку якого є id
Ent120* Route_FindByDir(s32 id) {
    s32 i;
    Ent120* r = NULL;
    Ent120* e;

    for (i = 0; i < D_800D6170.count; i++) {
        e = &D_800D6170.ents[i];
        if (Route_FindDir(e, id)) {
            r = e;
            break;
        }
    }
    return r;
}

s32 Route_HasSeg(Ent120* p, s32 id) {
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

// The first D_800D6170 entry, including the extra one at index count, whose list contains id
// Перший запис D_800D6170 (разом із додатковим записом за індексом count), у списку якого є id
Ent120* Route_FindBySeg(s32 id) {
    s32 i;
    Ent120* r = NULL;
    Ent120* e;

    for (i = 0; i < D_800D6170.count + 1; i++) {
        e = &D_800D6170.ents[i];
        if (Route_HasSeg(e, id)) {
            r = e;
            break;
        }
    }
    return r;
}
