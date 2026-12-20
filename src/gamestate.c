#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "gamestate.h"

extern s32 gSegModelIdx[];
extern ResElemState gResElemStates[];


GameState* P32 gGameState;
u32 gLoadedBikes;
BikeSpec* P32 gBikeSpecs;
s32 gNearDist;
s32 gCopStartFlags;
s32 gNumRacers; // racers in gRacerTbl (Racer_Alloc) / гонщиків у gRacerTbl (Racer_Alloc)
Racer* P32 gRacers[2];
PanoState* P32 gPanoState;
s32 gPanoDisabled;

// Gives racer idx of gRacers the bike parameters of their class, if those are loaded (gLoadedBikes)
// Дає гонщикові idx із gRacers параметри мотоцикла його класу, якщо їх завантажено (gLoadedBikes)
void Racer_SelectBikeSpec(s32 idx) {
    Racer* r = gRacers[idx];
    s32 n;

    if (r->input & 0x08000000) {
        n = r->slot->classRank & 0xF;
        if ((gLoadedBikes & (1 << n)) && (r->partner == NULL || r->listNext == 0)) {
            r->spec = &gBikeSpecs[n];
        }
    } else {
        u32 flags = gLoadedBikes;
        s32 last = flags >> 24;
        s32 second = 0;

        if (idx == 0) {
            second = gGameState->numPlayers == 2;
        }
        second++;
        n = last - second;
        if (flags & (1 << n)) {
            r->spec = &gBikeSpecs[n];
        }
    }
}

// Makes obj part i of owner
// Робить obj частиною i об'єкта owner
void Obj_AttachPart(PartOwner* owner, PartOwner* obj, s32 arg, s32 i) {
    obj->unk48 = 1;
    owner->slots[i].obj = obj;
    owner->slots[i].arg = arg;
    obj->owner = owner;
}

// Switches a model instance to another animation set and marks it as just created
// Перемикає екземпляр моделі на інший набір анімацій і позначає його щойно створеним
void ModelInst_SetAnimSet(ModelInst* inst, s32 arg1) {
    inst->animSet = arg1;
    inst->unk30 = 0;
    inst->model->drawFlags |= 4;
    inst->events->kind = 5;
}

// For models with segment type 1 or 4 sets index gSegModelIdx and flag 4 (= f) of the instance.
// Mask m_ in a variable and the body in do/while(0): the original keeps -5 in a register and does not fold (flags & ~4)
// | 4 (outside the loop local-alloc moves li -5 to the and, and there combine folds it into ori)
// Для моделей з типом ділянки 1 або 4 ставить індекс gSegModelIdx і прапорець 4 (= f) екземпляра.
// Маска m_ у змінній, а тіло в do/while(0): оригінал тримає -5 у регістрі й не згортає (flags & ~4) | 4 (поза циклом
// local-alloc переносить li -5 до and, і там combine згортає його в ori)
#define INST_SET_KIND(inst, kind, k, f) do {                       \
    s32 c_ = (kind);                                           \
    s32 m_ = ~4;                                               \
    if (c_ == 1 || c_ == 4) {                                  \
        (inst)->unk6E0 = gSegModelIdx[c_ == 4 ? (k) + 1 : (k)];  \
        (inst)->flags = ((f) << 2) | ((inst)->flags & m_);     \
    }                                                          \
} while (0)

// Takes a free instance for a model; NULL — there is none
// Бере вільний екземпляр для моделі; NULL — вільних немає
ModelInst* InstPool_Alloc(InstPool* pool, Racer* model) {
    ModelInst* inst;
    s32 i;

    if (pool->count == pool->capacity) {
        return NULL;
    }
    for (i = 0; i < pool->capacity; i++) {
        if (pool->items[i].flags == 0) {
            break;
        }
    }
    inst = &pool->items[i];
    inst->model = model;
    inst->unk6E0 = -1;
    inst->flags |= 5;
    INST_SET_KIND(inst, (model->def->info & 0x78) >> 3, 0, 1);
    inst->events->kind = 5;
    pool->count++;
    return inst;
}

// Switches the model to variant idx from the set; returns the previous variant
// Перемикає модель на варіант idx із набору; повертає попередній варіант
s32 Model_SetVariant(Racer* r, s32 idx) {
    s32 prev = r->setIdx;
    s32 i;
    s32 n;

    if (idx == prev) {
        return prev;
    }
    if (idx < r->sets->count) {
        r->setIdx = idx;
        r->def = r->sets->entries[idx].def;
        r->sectMargin = r->def->sectMargin;
        n = r->def->numBones;
        for (i = 0; i < n; i++) {
            r->bones[i].part = r->sets->entries[idx].parts[i];
        }
        if (((r->def->info & 0x78) >> 3) == 5 && (prev == 4 || prev == 0)) {
            r->bones->m[0][1] = 0;
            r->bones->m[0][2] = 0;
            r->bones->m[1][0] = 0;
            r->bones->m[1][2] = 0;
            r->bones->m[2][0] = 0;
            r->bones->m[2][1] = 0;
            r->bones->m[0][0] = 0x1000;
            r->bones->m[1][1] = 0x1000;
            r->bones->m[2][2] = 0x1000;
        }
    }
    return prev;
}

// Point of model variant idx, 16.16; -1 — there is none
// Точка варіанта моделі idx, 16.16; -1 — її немає
s32 Model_GetVariantPoint(Racer* r, s32 idx, s32* out) {
    ModelPoint* pt = r->sets->entries[idx].point;

    if (pt != NULL) {
        out[0] = (pt->x >> (r->sets->entries[idx].def->info >> 12)) << 10;
        out[1] = (pt->y >> (r->sets->entries[idx].def->info >> 12)) << 10;
        out[2] = (pt->z >> (r->sets->entries[idx].def->info >> 12)) << 10;
        return 0;
    }
    return -1;
}


// Copies element src of resource arg1 into the entry of player idx in gResElemStates
// Копіює елемент src ресурсу arg1 у запис гравця idx у gResElemStates
void ResElem_StoreForPlayer(ResElem40* src, s32 arg1, s32 idx) {
    ResElemState* d = &gResElemStates[idx];

    d->unk0 = src->unk8;
    d->unk4 = src->unk14;
    d->unk8 = src->unk18;
    d->unkC = src->unk1C;
    d->unk10 = src->unkE;
    d->unk12 = src->unk10;
    d->unk14 = src->unk12;
    d->unk18 = arg1;
    d->unk16 = 1;
}



u32 Rand_Next(void);

// Advances position start by delta along the track and writes it to pos
// Note: the random branch index is in the same k as the loop counter; the segment end is chosen by pos->dir
// (GCC takes the just-written value from a register) — this makes the s-register allocation match
// Зсуває позицію start на delta вздовж траси й записує в pos
// Примітка: випадковий індекс гілки — у тій самій k, що й лічильник циклів; кінець ділянки вибирає pos->dir
// (GCC бере щойно записане значення з регістра) — так збігається розподіл s-регістрів
void RoutePos_Advance(RoutePos* start, RoutePos* pos, s32 delta) {
    TrackSeg* seg;
    TrackJunction* j;
    RouteEntry* route;
    TrackLink* link = NULL;
    TrackDirEnt* td;
    s32 left;
    s32 cur;
    s32 len;
    s32 chosen;
    u32 want;
    u32 k;

    Mem_Copy32(pos, start, sizeof(RoutePos));
    left = ABS(delta);
    if (delta < 0) {
        pos->dir = -pos->dir;
    }
    cur = pos->key & 0xFFFF;
    while (left > 0) {
        if ((pos->key >> 16) == 0) {
            seg = TrackSeg_Get(pos->key & 0xFFFF);
            len = (seg->len >> 6) << 16;
            if (pos->dir > 0) {
                pos->pos += left;
            } else {
                pos->pos -= left;
            }
            if (pos->pos < 0 || len < pos->pos) {
                if (pos->pos < 0) {
                    cur = seg->prev;
                    left = -pos->pos;
                } else {
                    left = pos->pos - len;
                    cur = seg->next;
                }
                pos->key = (cur & 0xFFFF) | 0x10000;
                pos->pos = 0;
            } else {
                left = 0;
            }
        } else {
            j = TrackJunction_Get(cur);
            if (j != NULL && j->count >= 2) {
                chosen = 0;
                if (gRaceCfg.count != -1) {
                    if (delta > 0) {
                        // In the original a0 = 0 (asm: addu a0,s5,zero with s5 = 0), so Route_FindLinked always returns
                        // NULL and the random branch choice by route never triggers; keep this behavior for the port
                        // В оригіналі a0 = 0 (asm: addu a0,s5,zero при s5 = 0), тож Route_FindLinked завжди повертає
                        // NULL і випадковий вибір гілки за маршрутом ніколи не спрацьовує; для порту поведінку зберегти
                        route = Route_FindLinked(NULL, cur);
                        if (route != NULL) {
                            if (route->count >= 2) {
                                want = route->ids[Rand_Next() % route->count];
                            } else {
                                want = route->ids[0];
                            }
                            for (k = 0; k < j->count; k++) {
                                link = &j->links[k];
                                if (link->seg == want) {
                                    chosen = 1;
                                    break;
                                }
                            }
                            if (k >= j->count) {
                                chosen = 0;
                            }
                        }
                    } else {
                        for (k = 0; k < j->count; k++) {
                            link = &j->links[k];
                            td = Route_FindDir(NULL, link->seg);
                            if (td != NULL && ((td->dir < 0 && link->dir > 0) || (td->dir > 0 && link->dir < 0))) {
                                chosen = 1;
                                break;
                            }
                        }
                    }
                }
                if (!chosen) {
                    k = Rand_Next() % j->count;
                    link = &j->links[k];
                }
                pos->key = link->seg & 0xFFFF;
                pos->dir = link->dir;
                if (pos->dir > 0) {
                    pos->pos = 0;
                } else {
                    pos->pos = ((TrackSeg_Get(pos->key & 0xFFFF))->len >> 6) << 16;
                }
            } else {
                left = 0;
            }
        }
    }
    pos->dir = 1;
    if (pos->key == start->key) {
        pos->dir = start->dir;
    }
    if (gRaceCfg.count != -1 && (pos->key >> 16) == 0) {
        td = Route_FindDir(NULL, pos->key & 0xFFFF);
        if (td != NULL) {
            pos->dir = td->dir;
        }
    }
}

// Sets the collision sizes halfWidth, halfLength and height from the point of model variant idx; racers get a margin
// Задає розміри для зіткнень halfWidth, halfLength й height за точкою варіанта моделі idx; гонщикам додає запас
void Obj_InitBox(Racer* r, s32 idx) {
    s32 v[3];
    s32 k;
    s32 t;

    Model_GetVariantPoint(r, idx, v);
    if ((r->id >> 5) == 1 || (r->id >> 5) == 2) {
        r->height = v[0] * 2;
        r->halfLength = v[1];
        r->halfWidth = v[2];
    } else {
        r->halfWidth = v[0];
        r->height = v[1] * 2;
        r->halfLength = v[2];
        if ((r->id >> 5) == 0) {
            if (r->state >= 18) {
                r->height = r->height * 11 / 16;
            } else {
                k = 0;
                if (r->state < 9 || gGameState->difficulty == 2) {
                    k = 1;
                }
                t = (k * 2 + 9) * r->height / 8;
                r->height = t;
                if (r->id < gGameState->numPlayers) {
                    r->height = t - 0x1000;
                }
            }
        }
    }
}

#ifdef PC_PORT
// The draw distance (port's settings menu): objects are shown up to 120 units times the setting (Obj_IsTooFar), so they
// have to exist a little farther. 0 — the original's distances are enough; a split screen keeps them too
// Дальність промальовування (меню налаштувань порту): об'єкти видно до 120 одиниць, помножених на налаштування
// (Obj_IsTooFar), тож існувати вони мають трохи далі. 0 — досить відстаней оригіналу; розділений екран теж лишається з
// ними
int Port_ObjRadius(void) {
    s32 r = 120 * Port_DrawDistance() / 100 + 30;

    return gGameState->numPlayers == 1 && !(gGameState->raceMode & 0x10) && r > 200 ? r : 0;
}

// Approximate distance on the ground from player 1 to pt
// Наближена відстань на землі від гравця 1 до pt
int Port_PlayerDist(const void* pt) {
    s32 dx = gPlayers[0].pos.x.i - ((const FixVec3*)pt)->x.i;
    s32 dz = gPlayers[0].pos.z.i - ((const FixVec3*)pt)->z.i;

    return Vec_ApproxLen(dx, 0, dz);
}
#endif

// Whether player player is closer than the threshold to point pt (approximate distance without a square root)
// Чи гравець player ближче за поріг до точки pt (наближена відстань без кореня)
s32 Player_IsNear(u32 mode, FixVec3* pt, s32 player, s32 add, s32 far) {
    s32 dx = gPlayers[player].pos.x.i - pt->x.i;
    s32 dz = gPlayers[player].pos.z.i - pt->z.i;
    s32 t;
    s32 dist;

    dx = ABS(dx);
    dz = ABS(dz);
    if (dx < dz) {
        t = dx;
        dx = dz;
        dz = t;
    }
    t = dz + (dz >> 1);
    dist = dx - (dx >> 5) - (dx >> 7) + (t >> 2) + (t >> 6);
    if (mode == 6) {
        return dist < (gNearDist + add) >> 16;
    }
    if (mode >= 2) {
        return far ? dist < 230 : dist < 200;
    }
    return far ? dist < 350 : dist < 300;
}

// Loaded slot of player row that holds resource id, or NULL
// Завантажений слот гравця row з ресурсом id або NULL
PtxSlot* PtxSlot_FindByKey(s32 id, s32 row) {
    // gPtxSlots — rows of 12 entries; with index row * 12 the code does not match
    // gPtxSlots — рядки по 12 записів; з індексом row * 12 код не збігається
    PtxSlot* e = ((PtxSlot(*)[12])gPtxSlots)[row];
    PtxSlot* end = ((PtxSlot(*)[12])gPtxSlots)[row + 1];

    for (; e < end; e++) {
        if ((e->id == -1) | (e->key == -1) | (e->hdr == NULL)) {
            continue;
        }
        if (e->key == id) {
            return e;
        }
    }
    return NULL;
}

// Tracks whether player player is near entry id (1…0xDF; gPoolObj118 entry by id & 0x1F, Player_IsNear): sets the
// player's bit in mask when they come close and clears it when they move away. Returns 1 if the state changed
// Відстежує, чи гравець player поруч із записом id (1…0xDF; запис gPoolObj118 за id & 0x1F, Player_IsNear): біт гравця
// в mask ставить, коли той наблизився, і знімає, коли віддалився. Повертає 1, якщо стан змінився
s32 Obj118_UpdateNearMask(s32 arg0, s32 id, s32 player) {
    s32 ok = 0;

    if ((u16)(id - 1) < 0xDF) {
        Obj118* e = &gPoolObj118.items[id & 0x1F];
        s32 near = Player_IsNear(arg0, &e->pos, player, 0, 1);
        u8 mask = e->mask;
        s32 bit = 1 << player;

        if (mask & bit) {
            if (!near) {
                e->mask = mask & (1 << (player ^ 1));
                ok = 1;
            }
        } else if (near) {
            e->mask = mask | bit;
            ok = 1;
        }
    }
    return ok;
}

// The same resource in the other player's slots; NULL outside split screen
// Той самий ресурс у слотах іншого гравця; без поділу екрана — NULL
PtxSlot* PtxSlot_FindOther(s32 id, s32 arg1) {
    PtxSlot* e = NULL;

    if (gGameState->raceMode & 0x10) {
        e = PtxSlot_FindByKey(id, arg1 == 0);
    }
    return e;
}

// Copies the entry state of one player's resource into the other's resource
// Копіює стан записів ресурсу одного гравця в ресурс іншого
void Res_CopyStateToOther(s32 id, s32 player) {
    PtxSlot* from;
    PtxSlot* to;
    ResHdr* src;
    ResHdr* dst;
    s32 i;

    if (gGameState->raceMode & 0x10) {
        from = PtxSlot_FindByKey(id, player);
        to = PtxSlot_FindOther(id, player);
        if (from != NULL && to != NULL) {
            src = (ResHdr*)(u32)from->hdr->off[0];
            dst = (ResHdr*)(u32)to->hdr->off[0];
            for (i = 0; i < src->counts[1]; i++) {
                dst->tbl.p.a1[i].unk4 = src->tbl.p.a1[i].unk4;
            }
            for (i = 0; i < src->counts[0]; i++) {
                dst->tbl.p.a0[i].unk4 = src->tbl.p.a0[i].unk4;
            }
            for (i = 0; i < src->counts[3]; i++) {
                dst->tbl.p.a3[i].id = src->tbl.p.a3[i].id;
                if (src->tbl.p.a3[i].id > 0) {
                    Obj118_UpdateNearMask(6, (u16)src->tbl.p.a3[i].id, player ^ 1);
                }
            }
            for (i = 0; i < src->counts[2]; i++) {
                dst->tbl.p.a2[i].state = src->tbl.p.a2[i].state;
                if ((gGameState->raceMode & 0x10) && dst->tbl.p.a2[i].type == 50) {
                    // Original bug: passes the dst header instead of the element &dst->tbl.p.a2[i]
                    // (ovl_g, Trigger_Fire, passes the element). The port should fix this deliberately.
                    // Баг оригіналу: передає заголовок dst, а не елемент &dst->tbl.p.a2[i]
                    // (ovl_g, Trigger_Fire, передає елемент). Порт має виправити це свідомо.
                    ResElem_StoreForPlayer((ResElem40*)dst, id, player);
                }
            }
            for (i = 0; i < src->counts[4]; i++) {
                dst->tbl.p.a4[i].state = src->tbl.p.a4[i].state;
            }
        }
    }
}

// Turns the offsets of the resource's five tables into addresses
// Перетворює зміщення п'яти таблиць ресурсу на адреси
void Res_RelocateOffsets(PtxRes* arg0, s32 arg1) {
    ResHdr* h = (ResHdr*)(u32)arg0->res->off[0];

    h->tbl.offsets[0] = h->counts[0] != 0 ? (s32)h + h->tbl.offsets[0] : 0;
    h->tbl.offsets[1] = h->counts[1] != 0 ? (s32)h + h->tbl.offsets[1] : 0;
    h->tbl.offsets[2] = h->counts[2] != 0 ? (s32)h + h->tbl.offsets[2] : 0;
    h->tbl.offsets[3] = h->counts[3] != 0 ? (s32)h + h->tbl.offsets[3] : 0;
    h->tbl.offsets[4] = h->counts[4] != 0 ? (s32)h + h->tbl.offsets[4] : 0;
    Res_CopyStateToOther(arg0->id, arg1);
}

// Registers a 'PANO' buffer with four vertices verts in a free gPanoState slot. 1 — registered,
// 0 — no free slot, 2 — disabled or not PANO, 3 — a slot with the same vertices already exists
// (all four are compared with verts[0])
// Реєструє буфер 'PANO' з чотирма вершинами verts у вільному слоті gPanoState. 1 — зареєстровано,
// 0 — немає вільного слота, 2 — вимкнено або не PANO, 3 — уже є слот з такими самими вершинами
// (усі чотири порівнюються з verts[0])
s32 Pano_Register(u8* buf, PanoVert* verts, s32 c) {
    ResElemLists* obj;
    PanoHdr* hdr;
    PanoInfo* info;
    PanoSlot* s;
    PanoVert* v;
    s32 j;
    s32 k;
    s32 same;
    s32 n;
    s32 found;

    if (gPanoDisabled != 0) {
        return 2;
    }
    obj = (ResElemLists*)buf;
    hdr = &obj->hdr;
    if (hdr->magic != MAGIC_PANO) {
        return 2;
    }
    if (gPanoState->numSlots < 20) {
        s = gPanoState->slots;
        for (j = 0; j < 20; j++, s++) {
            if (s->obj != NULL) {
                same = 1;
                v = s->verts;
                for (k = 0; k < 4; k++, v++) {
                    if (v->seg != verts->seg || v->y0 != verts->y0 || v->y1 != verts->y1) {
                        same = 0;
                        break;
                    }
                }
                if (same) {
                    return 3;
                }
            }
        }
        n = 20;
        found = 0;
        s = gPanoState->slots;
        do {
            if (s->obj != NULL) {
                s++;
                n--;
            } else {
                found = 1;
            }
        } while (n != 0 && !found);
        if (found) {
            goto add; // early return 0 instead of goto gives a different block layout / ранні return 0 замість goto дають інше розташування блоків
        }
    }
    return 0;
add:
    info = &hdr->info;
    info->unk4 = obj->unk4;
    info->unk8 = obj->unk8;
    info->obj = obj;
    gPanoState->numSlots++;
    s->obj = obj;
    s->verts = verts;
    s->key = c;
    return 1;
}

// Frees the panorama slot of obj; returns 1, or 2 if panoramas are off, obj is not a panorama, it has no slot or the
// slot is the current or previous one
// Звільняє слот панорами obj; повертає 1 або 2, якщо панорами вимкнено, obj не панорама, слота немає або він поточний
// чи попередній
s32 Pano_Unregister(ResElemLists* obj) {
    PanoSlot* s;
    s32 n;
    s32 found;
    s32 i;

    if (gPanoDisabled != 0) {
        return 2;
    }
    if (obj->hdr.magic != MAGIC_PANO) {
        return 2;
    }
    n = 20;
    found = 0;
    i = 0;
    s = gPanoState->slots;
    do {
        if (s->obj == obj) {
            found = 1;
        } else {
            s++;
            n--;
            i++;
        }
    } while (n != 0 && !found);
    if (found) {
        if (i == gPanoState->cur || i == gPanoState->prev) {
            return 2;
        }
        s->obj = NULL;
        s->verts = NULL;
        s->key = 0;
        gPanoState->numSlots--;
    } else {
        return 2;
    }
    return 1;
}

s32 Racer_DistOrMax(Racer*);

// Place of racer r in the race (1 — first)
// Місце гонщика r у заїзді (1 — перший)
s32 Race_GetPlace(Racer* r, s32 mode) {
    RacerList* list;
    Racer* o;
    s32 place = 1;
    s32 i;
    s32 my;
    s32 d;

    if ((r->slot->classRank & 0xF) == 2 && r->slot->place < 0xF7 &&
        (r->id >= gGameState->numPlayers || ((gGameState->raceMode & 1) && !(gCopStartFlags & 1)))) {
        return gNumRacers + 1;
    }
    if (r->slot->finishTime != 0 || r->slot->place >= 0xF8) {
        return r->slot->place;
    }
    my = Racer_DistOrMax(r);
    list = gRacerList;
    for (i = *list->lastIndex, o = list->first; i >= 0; i--) {
        if ((r->id < gGameState->numPlayers || (o->slot->classRank & 0xF) != 2) && o->id != r->id &&
            o->slot->place <= gNumRacers) {
            if (mode == 1) {
                place += o->slot->finishTime > 0;
            } else {
                d = Racer_DistOrMax(o);
                place += o->slot->finishTime > 0 || d < my;
            }
        }
        o = (Racer*)((u8*)o + list->stride);
    }
    return place;
}

// DecDCTout callback of the panorama: a strip has been decoded (state 2)
// Обробник DecDCTout для панорами: смугу розпаковано (стан 2)
void Pano_DecodeDone(void) {
    gPanoState->decodeState = 2;
}

// Size w × h in the size field of the sprite's kind and in its own copy
// Розмір w × h у полі розміру для цього виду спрайта та в його копії
static inline void Sprite_SetSize(HudSprite* o, s32 w, s32 h) {
    if (o->kind == 0) {
        o->unk10 = (h << 16) | w;
    } else {
        o->unkC = (h << 16) | w;
    }
    o->size.wh = (h << 16) | w;
}

// Gives sprite o the image src
// Дає спрайтові o зображення src
void Sprite_SetImage(HudSprite* o, u8* src) {
    s32 w;
    s32 h;

    if (o->kind == 0) {
        o->src = src;
        o->size.s.w = src[2];
        o->size.s.h = src[3];
        w = src[2];
        h = src[3];
        o->unk8 = o->unk18;
        Sprite_SetSize(o, w, h);
    } else if (o->kind == 1) {
        o->size.s.w = src[2];
        o->size.s.h = src[3];
    }
}


// Gives sprite o the digit image d
// Дає спрайтові o зображення цифри d
static inline void Sprite_SetDigit(HudSprite* o, DigitImg* d) {
    s32 w;
    s32 h;

    if (o->kind == 0) {
        o->unkC = d->unk4;
        w = d->w;
        h = d->h;
        o->unk8 = o->unk18;
        Sprite_SetSize(o, w, h);
    }
}

// Prints time t (1/2560 s) as five digits: minutes, tens of seconds, seconds, tenths, hundredths.
// Returns the parity of the tenths (for blinking)
// Виводить час t (1/2560 с) п'ятьма цифрами: хвилини, десятки секунд, секунди, десяті, соті.
// Повертає парність десятих (для блимання)
s32 Hud_DrawTime(s32 t, HudSprite* spr, DigitImg* digits) {
    s32 min;
    s32 tens;
    s32 sec;
    s32 tenth;
    s32 hund;

    if (t > 0x176F0000) {
        return 0;
    }
    min = (t / 600) >> 8;
    t -= min * 153600;
    tens = (t / 60) >> 8;
    t -= tens * 15360;
    sec = (t / 10) >> 8;
    t -= sec * 2560;
    tenth = t >> 8;
    t -= tenth << 8;
    hund = (t * 10) >> 8;
    if (hund >= 10) {
        hund = 0;
    }
    Sprite_SetDigit(&spr[0], &digits[min]);
    Sprite_SetDigit(&spr[1], &digits[tens]);
    Sprite_SetDigit(&spr[2], &digits[sec]);
    Sprite_SetDigit(&spr[3], &digits[tenth]);
    Sprite_SetDigit(&spr[4], &digits[hund]);
    return tenth & 1;
}

// Step of a blinking HUD element: switches state after on or off ticks; after delay and len switches it off
// Крок елемента HUD, що блимає: перемикає state через on або off тактів; після delay і len вимикає його
void Blink_Update(Blink* b) {
    s32 period;
    s32 elapsed;
    s32 done;
    s32 early;
    s32 late;

    period = b->state ? b->on : b->off;
    done = 0;
    early = 1;
    if (gGameState->mode == 3 || gGameState->mode == 4) {
        return;
    }
    elapsed = b->start ? gGameState->frame - b->start : 0;
    if (elapsed != 0) {
        early = elapsed <= b->delay;
        late = !early && elapsed <= b->delay + b->len;
        done = !early && !late;
    }
    if (early && b->last + period < gGameState->frame) {
        b->state ^= 1;
        b->last = gGameState->frame;
        b->count++;
        if (b->count > 16) {
            b->count = -60;
        }
        return;
    }
    if (b->start != 0 && !early) {
        b->state = !done;
        if (!b->state) {
            b->start = 0;
        }
    }
}
