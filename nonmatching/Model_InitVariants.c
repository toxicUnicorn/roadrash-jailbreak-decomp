// Model_InitVariants (modelvar, solo 2026-10-29): 6 structural out of 310 — only the inner chain of ids 300/0x13B/0x135
// in case 3: in the original each branch does the and itself (cross-jump merged only or+sw), ours has sched1 hoist the
// constant load above the and, and the and gets merged. Did not help: separate &=/|=, constant first in |, PAL_SET as
// an inline function, pal = constant in the branch, switch (gives a tree), permuter 10 min. Found: case 5 together with
// default (jump table 1..5), Vec3i_Zero/Vec3s_Zero inline (array address in a register), unkA/unkB order, pal = flags
// >> 12 before the writes and &= 0x3F before the switch, unk28 before save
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

// Initializes model o with variant set v (gModelSets, up to 50): last variant, bones from the set (a — allocate a bone
// array for the largest variant), identity matrices, animation and palette by the model variety (bits 3–6 of
// def->unkE); b — select the default palette variant immediately. Returns 0 or -1
// Ініціалізує модель o набором варіантів v (gModelSets, до 50): останній варіант, кістки з набору (a — виділити масив
// кісток під найбільший варіант), одиничні матриці, анімація й палітра за різновидом моделі (біти 3–6 def->unkE); b —
// одразу вибрати типовий варіант палітри. Повертає 0 або -1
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
        o->anim = gVariantAnimC;
        o->unk4C = save;
        o->flags |= 0x400;
        o->flags = PAL_SET(o->flags, pal);
        o->flags &= ~0x40000;
        break;
    case 4:
        o->anim = gVariantAnimD;
        o->flags |= 0x400;
        break;
    case 2:
        o->anim = gVariantAnimB;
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
        o->anim = gVariantAnimA;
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
