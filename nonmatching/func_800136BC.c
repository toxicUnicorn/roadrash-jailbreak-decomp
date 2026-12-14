// The structure is almost right (the inner loop with v++ gives two induction variables, as in the original). Remaining:
// the original places the return 3 block between return 0 and the success branch, and the numSlots check jumps to the
// same return 0; move t5,a0 in the build comes before lui. The closest variant: an early return 0 for numSlots and if
// (!found) return 0 before the success branch (without found = 0 at the start).
// Структура майже правильна (внутрішній цикл з v++ дає дві індукційні змінні, як в оригіналі). Лишилось: блок return 3
// оригінал ставить між return 0 і успішною гілкою, а перевірка numSlots стрибає на той самий return 0; move t5,a0 у
// збірці стоїть раніше за lui. Найближчий варіант: ранній return 0 для numSlots і if (!found) return 0 перед успішною
// гілкою (без found = 0 на початку).
s32 Pano_Register(Unk13828* obj, Vec3s* verts, s32 arg2) {
    PanoHdr* hdr;
    PanoInfo* info;
    Unk5B278Slot* slot;
    Vec3s* v;
    s32 i;
    s32 j;
    s32 same;
    s32 n;
    s32 found;

    if (gPanoDisabled != 0) {
        return 2;
    }
    hdr = &obj->hdr;
    if (hdr->magic != MAGIC_PANO) {
        return 2;
    }
    found = 0;
    if (gPanoState->numSlots < 20) {
        slot = gPanoState->slots;
        for (i = 0; i < 20; i++, slot++) {
            if (slot->obj != NULL) {
                same = 1;
                v = slot->verts;
                // Compares each slot vertex with the first vertex of verts — this is what the original does
                // Кожну вершину слота порівнює з першою вершиною verts — так в оригіналі
                for (j = 0; j < 4; j++, v++) {
                    if (v->x != verts->x || v->y != verts->y || v->z != verts->z) {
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
        slot = gPanoState->slots;
        do {
            if (slot->obj != NULL) {
                slot++;
                n--;
            } else {
                found = 1;
            }
        } while (n != 0 && !found);
    }
    if (!found) {
        return 0;
    }
    info = &hdr->info;
    info->unk4 = obj->unk4;
    info->unk8 = obj->unk8;
    info->obj = obj;
    gPanoState->numSlots++;
    slot->obj = obj;
    slot->verts = verts;
    slot->unk8 = arg2;
    return 1;
}
