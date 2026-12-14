// The end remains: the original computes numSlots-- in v0 and puts li v0,1 in the jr slot; the build takes v1 and moves
// li higher.
// Лишився кінець: оригінал рахує numSlots-- у v0 і ставить li v0,1 у слот jr; збірка бере v1 і переносить li вище.
s32 Pano_Unregister(Unk13828* obj) {
    Unk5B278Slot* slot;
    s32 n;
    s32 found;
    s32 i;

    if (gPanoDisabled != 0) {
        return 2;
    }
    if (obj->magic != MAGIC_PANO) {
        return 2;
    }
    n = 20;
    found = 0;
    i = 0;
    slot = gPanoState->slots;
    do {
        if (slot->obj == obj) {
            found = 1;
        } else {
            slot++;
            n--;
            i++;
        }
    } while (n != 0 && !found);
    if (!found) {
        return 2;
    }
    if (i == gPanoState->unk10 || i == gPanoState->unk12) {
        return 2;
    }
    slot->obj = NULL;
    slot->unk4 = 0;
    slot->unk8 = 0;
    gPanoState->numSlots--;
    return 1;
}
