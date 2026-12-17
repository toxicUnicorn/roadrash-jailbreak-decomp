#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "gamestate.h"
#include "modelvar.h"

// Pair from the variant table D_800CE560: id and model variant key (ModelVar_Select)
// Пара з таблиці варіантів D_800CE560: id і ключ варіанта моделі (ModelVar_Select)
typedef struct {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 key;
} VarPair;

typedef struct {
    /* 0x0 */ s16 count;
    /* 0x4 */ VarPair* P32 tbl;
} VarPairList;

extern VarPairList D_800CE560[];
s32 D_8005AEC8[2]; // {0, 9}: data in data_main, here a tentative definition (COMMON) so that access goes through $gp / {0, 9}: дані в data_main, тут — умовне визначення (COMMON), щоб доступ ішов через $gp
s32 D_8005AED0[2]; // {30, 0}, likewise / {30, 0}, так само
extern u8 D_80054114[];
extern u8 D_8005412C[];
extern s32 D_80054144[];


// Palette p in bits 12–17 of flags word f
// Палітра p у бітах 12–17 слова прапорців f
#define PAL_SET(f, p) (((f) & 0xFFFC0FFF) | (((p) & 0x3F) << 12))

extern u8 D_80054160[];
extern u8 D_80054178[];
extern u8 D_80054198[];
extern u8 D_800541B8[];

s32 Model_InitVariants(ModelObj* o, u32 v, s32 a, s32 b);
s32 ModelVar_Select(ModelObj* o, s32 key);

// Applies variant idx of kind kind (1–6) to model o; idx == 0xFFFF for kind 3 means random.
// Returns the variant number or 0xFFFF
// Застосовує до моделі o варіант idx виду kind (1–6); idx == 0xFFFF для виду 3 — випадковий.
// Повертає номер варіанта або 0xFFFF
s32 Model_ApplyVariant(void* o, s32 kind, u32 idx, s32 a) {
    Unk4C38* m;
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
        j = D_8005AEC8[idx - 9 < 9];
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
        n = D_800CE560[kind].count;
        if (n == 0) {
            break;
        }
        idx = Rand_Next() % n;
        if (idx >= D_800CE560[kind].count) {
            break;
        }
        e = &D_800CE560[kind].tbl[idx];
        res = e->id - m->base;
        j = D_8005AED0[(u32)res < 30];
        v = m->tbl[j];
        break;
    case 3:
        n = D_800CE560[kind].count;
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
        if (idx >= D_800CE560[kind].count) {
            break;
        }
        e = &D_800CE560[kind].tbl[idx];
        res = e->id - m->base;
        v = m->tbl[res];
        break;
    }
    if (v < 0) {
        return 0xFFFF;
    }
    r = Model_InitVariants(o, v, a, D_80054144[kind]);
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
        r = ModelVar_Select(o, D_80054114[res]);
        break;
    case 2:
        r = ModelVar_Select(o, D_8005412C[res]);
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

#ifdef NON_MATCHING
// Model_InitVariants (modelvar, solo 2026-10-29): 6 structural out of 310 — only the inner chain of ids 300/0x13B/0x135
// in case 3: in the original each branch does the and itself (cross-jump merged only or+sw), in ours sched1 hoists the
// constant load above the and, and the and gets merged. Did not help: &=/|= separately, constant first in |, PAL_SET as
// an inline function, pal = constant in the branch, switch (gives a tree), permuter 10 min. Found: case 5 together with
// default (jump table 1..5), Vec3i_Zero/Vec3s_Zero inline (array address in a register), order of unkA/unkB, pal =
// flags >> 12 before the stores and &= 0x3F before the switch, unk28 before save
// Model_InitVariants (modelvar, соло 2026-10-29): 6 структурних з 310 — лише внутрішній ланцюжок id 300/0x13B/0x135 у
// case 3: в оригіналі кожна гілка робить and сама (cross-jump злив лише or+sw), у нас sched1 піднімає завантаження
// сталої вище and, і and зливається. Не допомогли: &=/|= окремо, стала першою в |, PAL_SET inline-функцією, pal = стала
// у гілці, switch (дає дерево), permuter 10 хв. Знайдено: case 5 разом із default (таблиця переходів 1..5),
// Vec3i_Zero/Vec3s_Zero inline (адреса масиву в регістрі), порядок unkA/unkB, pal = flags >> 12 до записів і &= 0x3F
// перед switch, unk28 перед save
static inline void Vec3i_Zero(s32* v) {
    v[2] = 0;
    v[1] = 0;
    v[0] = 0;
}

static inline void Vec3s_Zero(s16* v) {
    v[2] = 0;
    v[1] = 0;
    v[0] = 0;
}

// Initializes model o with variant set v (gModelSets, up to 50): the last variant, bones from the set (a — allocate a
// bone array for the largest variant), identity matrices, animation and palette by model subtype (bits 3–6 of
// def->unkE); b — select the default palette variant immediately. Returns 0 or -1
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, store sizes and
// offsets).
// Ініціалізує модель o набором варіантів v (gModelSets, до 50): останній варіант, кістки з набору (a — виділити масив
// кісток під найбільший варіант), одиничні матриці, анімація й палітра за різновидом моделі (біти 3–6 def->unkE); b —
// одразу вибрати типовий варіант палітри. Повертає 0 або -1
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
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
    o->unk9 |= 3;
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
    o->unk9 &= ~4;
    for (i = 0; i < 2; i++) {
        o->unk38[i][0] = 0;
        o->unk38[i][1] = 0;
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
    pal = o->flags >> 12;
    o->unk28 = o->def->unk10;
    save = o->unk4C;
    o->unk4C = 0x10000;
    o->flags = 0x3F000;
    pal &= 0x3F;
    switch ((o->def->unkE & 0x78) >> 3) {
    case 1:
        o->anim = D_80054198;
        o->unk4C = save;
        o->flags |= 0x400;
        o->flags = PAL_SET(o->flags, pal);
        o->flags &= ~0x40000;
        break;
    case 4:
        o->anim = D_800541B8;
        o->flags |= 0x400;
        break;
    case 2:
        o->anim = D_80054178;
        o->flags |= 0x400;
        o->flags = PAL_SET(o->flags, pal);
        o->flags &= ~1;
        o->flags &= ~0x40000;
        o->flags &= ~0x08000000;
        o->flags &= ~0x20000000;
        o->flags &= ~0x10000000;
        o->flags &= ~0x00780000;
        o->flags &= ~0xC0000000;
        break;
    case 3:
        o->anim = D_80054160;
        o->flags |= 0x400;
        if (o->def->unk8 == 300) {
            o->flags = PAL_SET(o->flags, 0x2F);
        } else if (o->def->unk8 == 0x13B) {
            o->flags = PAL_SET(o->flags, 0x2E);
        } else if (o->def->unk8 == 0x135) {
            o->flags = PAL_SET(o->flags, 0x1C);
        } else {
            o->flags = PAL_SET(o->flags, Rand_Next() % 15 + 14);
        }
        o->flags &= ~0x40000;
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
#else
INCLUDE_ASM("asm/nonmatchings/modelvar", Model_InitVariants);
#endif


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

        o->flags = PAL_SET(o->flags, (0x1FF - (pal >> 6)) * 3 + (((pal & 0x3F) - 40) >> 3));
    }
    return 0;
}

void func_800303BC(s32 i, s32 k, s32 v) {
    Unk4C38* e = &gIdMaps[i];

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
        if (Route_Contains((RouteRange*)e->unk18, id, pos)) {
            return e->src->id;
        }
    }
    return -1;
}
