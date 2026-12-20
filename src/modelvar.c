#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "gamestate.h"
#include "modelvar.h"

// Pair from the variant table gModelRanges: id and model variant key (ModelVar_Select)
// Пара з таблиці варіантів gModelRanges: id і ключ варіанта моделі (ModelVar_Select)
typedef struct {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 key;
} VarPair;

typedef struct {
    /* 0x0 */ s16 count;
    /* 0x4 */ VarPair* P32 tbl;
} VarPairList;

extern VarPairList gModelRanges[];
s32 gVariantBaseA[2]; // {0, 9}: data in data_main, here a tentative definition (COMMON) so that access goes through $gp / {0, 9}: дані в data_main, тут — умовне визначення (COMMON), щоб доступ ішов через $gp
s32 gVariantBaseB[2]; // {30, 0}, likewise / {30, 0}, так само
extern u8 gVariantByState[];
extern u8 gVariantByModel[];
extern s32 gVariantCounts[];


extern u8 gVariantAnimA[];
extern u8 gVariantAnimB[];
extern u8 gVariantAnimC[];
extern u8 gVariantAnimD[];

s32 Model_InitVariants(ModelObj* o, u32 v, s32 a, s32 b);
s32 ModelVar_Select(ModelObj* o, s32 key);

// Applies variant idx of kind kind (1–6) to model o; idx == 0xFFFF for kind 3 means random.
// Returns the variant number or 0xFFFF
// Застосовує до моделі o варіант idx виду kind (1–6); idx == 0xFFFF для виду 3 — випадковий.
// Повертає номер варіанта або 0xFFFF
s32 Model_ApplyVariant(void* o, s32 kind, u32 idx, s32 a) {
    IdMap* m;
    u8 st;
    s32 b;
    VarPair* e;
    s32 v = -1;
    s32 res = idx;
    s32 j = 0;
    s32 t;
    s32 n;
    s32 r;

    m = &gIdMaps[kind];
    switch (kind) {
    case 5:
    case 6:
        v = m->tbl[j];
        break;
    case 1:
        j = gVariantBaseA[idx - 9 < 9];
        v = m->tbl[j];
        break;
    case 2:
        t = 0;
        if (idx - 3 < 3 || idx - 12 < 3) {
            t = 1;
        }
        j = idx - t * 3;
        v = m->tbl[j];
        break;
    case 4:
        n = gModelRanges[kind].count;
        if (n == 0) {
            break;
        }
        idx = Rand_Next() % n;
        if (idx >= gModelRanges[kind].count) {
            break;
        }
        e = &gModelRanges[kind].tbl[idx];
        res = e->id - m->base;
        j = gVariantBaseB[(u32)res < 30];
        v = m->tbl[j];
        break;
    case 3:
        n = gModelRanges[kind].count;
        if (n == 0) {
            break;
        }
        if (idx == 0xFFFF) {
            st = gGameState->raceMode;
            b = st & 1;
            if (st == 0x2C) {
                n -= b + 2;
            } else {
                n -= b;
            }
            idx = Rand_Next() % n;
        }
        if (idx >= gModelRanges[kind].count) {
            break;
        }
        e = &gModelRanges[kind].tbl[idx];
        res = e->id - m->base;
        v = m->tbl[res];
        break;
    }
    if (v < 0) {
        return 0xFFFF;
    }
    r = Model_InitVariants(o, v, a, gVariantCounts[kind]);
    if (r < 0) {
        return 0xFFFF;
    }
    switch (kind) {
    case 5:
    case 6:
        Model_SetVariant(o, res);
        r = 0;
        break;
    case 1:
        r = ModelVar_Select(o, gVariantByState[res]);
        break;
    case 2:
        r = ModelVar_Select(o, gVariantByModel[res]);
        break;
    case 4:
        r = ModelVar_Select(o, e->key);
        break;
    }
    if (r != 0) {
        return 0xFFFF;
    }
    return res;
}

// v = 0
// v = 0
static inline void Vec3i_Zero(s32* v) {
    v[2] = 0;
    v[1] = 0;
    v[0] = 0;
}

// v = 0
// v = 0
static inline void Vec3s_Zero(s16* v) {
    v[2] = 0;
    v[1] = 0;
    v[0] = 0;
}

// Fills model object o for model set v (<50): definition, bones (allocated if a != 0), zero pose, flags and the
// animation table by kind; the palette is kept, fixed by the model id or random. b != 0 — selects the default variant.
// Returns -1 if there is no such set or no bones
// Заповнює об'єкт моделі o для набору моделей v (<50): опис, кістки (виділяє, якщо a != 0), нульова поза, прапорці й
// таблиця анімацій за видом; палітра зберігається, задана номером моделі або випадкова. b != 0 — вибирає типовий
// варіант. Повертає -1, якщо такого набору чи кісток немає
s32 Model_InitVariants(ModelObj* o, u32 v, s32 a, s32 b) {
    ModelSet* s = NULL;
    s32 n;
    s32 m;
    s32 i;
    s32 save;
    u32 pal;

    if (v < 50 && gModelSets[v].id != 0) {
        s = &gModelSets[v];
    }
    o->sets = s;
    if (s == NULL) {
        return -1;
    }
    o->setIdx = o->sets->count - 1;
    o->unkA = o->setIdx;
    o->unkB = o->setIdx;
    o->def = o->sets->entries[o->setIdx].def;
    o->drawFlags |= 3;
    n = o->def->numBones;
    m = o->sets->entries[0].def->numBones;
    if (a != 0) {
        o->bones = Mem_Alloc(m * sizeof(Bone), 0);
    }
    if (o->bones == NULL) {
        return -1;
    }
    for (i = 0; i < n; i++) {
        o->bones[i].part = o->sets->entries[o->setIdx].parts[i];
    }
    o->drawFlags &= ~4;
    for (i = 0; i < 2; i++) {
        o->parts[i][0] = 0;
        o->parts[i][1] = 0;
    }
    o->kind = 0;
    o->unk49 = -1;
    o->unk34 = 0;
    Vec3i_Zero(o->pos);
    Vec3s_Zero(o->unk1C);
    for (i = 0; i < m; i++) {
        o->bones[i].m[0][1] = 0;
        o->bones[i].m[0][2] = 0;
        o->bones[i].m[1][0] = 0;
        o->bones[i].m[1][2] = 0;
        o->bones[i].m[2][0] = 0;
        o->bones[i].m[2][1] = 0;
        o->bones[i].m[0][0] = 0x1000;
        o->bones[i].m[1][1] = 0x1000;
        o->bones[i].m[2][2] = 0x1000;
    }
    o->dist[0] = 0x7FFFFFFF;
    o->dist[1] = 0x7FFFFFFF;
    pal = MODEL_FLAGS(o)->pal;
    o->unk28 = o->def->sectMargin;
    save = o->scale;
    o->scale = 0x10000;
    o->flags = 0x3F000;
    switch ((o->def->info & 0x78) >> 3) {
    case 1:
        o->anim = gVariantAnimC;
        o->scale = save;
        MODEL_FLAGS(o)->hasAnim = 1;
        MODEL_FLAGS(o)->pal = pal;
        MODEL_FLAGS(o)->flag18 = 0;
        break;
    case 4:
        o->anim = gVariantAnimD;
        MODEL_FLAGS(o)->hasAnim = 1;
        break;
    case 2:
        o->anim = gVariantAnimB;
        MODEL_FLAGS(o)->hasAnim = 1;
        MODEL_FLAGS(o)->pal = pal;
        MODEL_FLAGS(o)->bit0 = 0;
        MODEL_FLAGS(o)->flag18 = 0;
        MODEL_FLAGS(o)->bit27 = 0;
        MODEL_FLAGS(o)->bit29 = 0;
        MODEL_FLAGS(o)->bit28 = 0;
        MODEL_FLAGS(o)->unk19 = 0;
        MODEL_FLAGS(o)->unk30 = 0;
        break;
    case 3:
        o->anim = gVariantAnimA;
        MODEL_FLAGS(o)->hasAnim = 1;
        if (o->def->modelId == 300) {
            MODEL_FLAGS(o)->pal = 0x2F;
        } else if (o->def->modelId == 0x13B) {
            MODEL_FLAGS(o)->pal = 0x2E;
        } else if (o->def->modelId == 0x135) {
            MODEL_FLAGS(o)->pal = 0x1C;
        } else {
            MODEL_FLAGS(o)->pal = Rand_Next() % 15 + 14;
        }
        MODEL_FLAGS(o)->flag18 = 0;
        break;
    case 5:
    default:
        o->anim = NULL;
        break;
    }
    o->var = -1;
    if (b != 0) {
        ModelVar_Select(o, 0);
    }
    return 0;
}


// Selects a model variant by key key (0 — the default from def) and writes its palette to bits 12..17 of flags
// Вибирає варіант моделі за ключем key (0 — типовий з def) і записує його палітру в біти 12..17 flags
s32 ModelVar_Select(ModelObj* o, s32 key) {
    ModelVar* v;
    s32 i;

    if (key != 0) {
        i = 0;
        for (v = gModelVars; i < 34; i++, v++) {
            if (v->key == key) {
                break;
            }
        }
        {
            s32 r = -1;

            if (i < 34) {
                r = i;
            }
            o->var = r;
        }
    } else {
        o->var = o->sets->var;
    }
    if (o->var == -1) {
        return -1;
    }
    if ((o->flags & 0x3F400) == 0x3F400) {
        ModelVar* w = gModelVars;
        u16 pal;

        w += o->var;
        pal = w->pal;

        MODEL_FLAGS(o)->pal = (0x1FF - (pal >> 6)) * 3 + (((pal & 0x3F) - 40) >> 3);
    }
    return 0;
}

// Binds id k of map i to index v, if it is not bound yet
// Прив'язує id k мапи i до індексу v, якщо його ще не прив'язано
void IdMap_SetIfFree(s32 i, s32 k, s32 v) {
    IdMap* e = &gIdMaps[i];

    k -= e->base;
    if (e->tbl[k] < 0) {
        e->tbl[k] = v;
        e->count++;
    }
}

s32 Blk_FindByRoutePos(s32 id, s32 pos);

// Channel (Blk_FindByRoutePos) covering the route position of object o; if o is on the first player's
// route, its position is first shifted by d toward the player without stepping past them. -1 — none
// Канал (Blk_FindByRoutePos), що покриває позицію об'єкта o на маршруті; якщо o на маршруті першого
// гравця, позицію спершу зсуває на d до гравця, не переступаючи через нього. -1 — немає
s32 Blk_FindNearObj(RacerSub* o, s16 d) {
    u32 v = o->route.key;
    u16 plId = gPlayers[0].routeId;
    s32 pos;
    s32 ppos;
    TrackJunction* e;
    s32 k;
    TrackSeg* f;

    if ((v >> 16) == 0) {
        pos = o->route.pos >> 10;
        if (d != 0 && (v & 0xFFFF) == plId) {
            ppos = gPlayers[0].routePos >> 10;
            if (pos < ppos) {
                pos += d;
                if (!(ppos < pos)) {
                    ppos = pos;
                }
            } else {
                pos -= d;
                if (!(pos < ppos)) {
                    ppos = pos;
                }
            }
            pos = ppos;
        }
        return Blk_FindByRoutePos((u16)o->route.key, pos);
    } else {
        e = TrackJunction_Get(v & 0xFFFF);
        k = e->links[0].seg;
        f = TrackSeg_Get(k);
        pos = 1;
        if (e->links[0].dir <= 0) {
            pos = f->len - 1;
        }
        return Blk_FindByRoutePos(k, pos);
    }
}

// Whether position pos of route id lies in one of the (up to 4) ranges r
// Чи лежить позиція pos маршруту id в одному з діапазонів r (до 4)
static inline s32 Route_Contains(RouteRange* r, s32 id, s32 pos) {
    s32 j;

    for (j = 0; j < 4; j++, r++) {
        if (r->id == -1) {
            break;
        }
        if (id == r->id && pos >= r->lo && pos < r->hi) {
            return 1;
        }
    }
    return 0;
}

// Searches the occupied channels (type 0 or 8) for one whose route id contains position pos;
// returns its id without the type, or -1
// Шукає серед зайнятих каналів (тип 0 або 8) той, у якого маршрут id містить позицію pos;
// повертає його ідентифікатор без типу або -1
s32 Blk_FindByRoutePos(s32 id, s32 pos) {
    s32 i;
    s32 k;
    BlkSlot* e = gBlkTbl->ent;

    for (i = 0; i < gBlkTbl->numSlots; i++, e++) {
        if ((e->flags & 0x12) != 0x12) {
            continue;
        }
        k = e->src->kind;
        if (k != 0 && k != 8) {
            continue;
        }
        if (Route_Contains((RouteRange*)e->ranges, id, pos)) {
            return e->src->id;
        }
    }
    return -1;
}
