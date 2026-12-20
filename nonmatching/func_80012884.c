// Remaining: the original does not fold (flags & ~4) | 4, the mask -5 sits in register a3 before the kind check; GCC
// 2.8.1 gives just ori 4.
// Лишилось: оригінал не згортає (flags & ~4) | 4, маска -5 стоїть у регістрі a3 ще до перевірки kind; GCC 2.8.1 дає
// просто ori 4.
ModelInst* InstPool_Alloc(InstPool* pool, Racer* model) {
    ModelInst* inst;
    s32 i;
    s32 kind;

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
    kind = (model->def->unkE & 0x78) >> 3;
    if (kind == 1 || kind == 4) {
        inst->unk6E0 = gSegModelIdx[kind == 4];
        inst->flags &= ~4;
        inst->flags |= 4;
    }
    inst->unk4->unk1 = 5;
    pool->count++;
    return inst;
}
