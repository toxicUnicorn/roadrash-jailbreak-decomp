// Pano_Unregister (gamestate): 9 mismatches at the end — in the original the temporary register for numSlots-- is v0,
// and li v0,1 is in the jr slot; with a volatile numSlots 5 remain, but then Pano_Register (lh) does not match. Did not
// help (2026-10-30): a local PanoState* per Ghidra (47), a single return 2 branch at the end (46), numSlots-- before
// zeroing (19), success inside the if (11/3 structural), return found (17), u8/s16 found (23), s16 i (24), separate ifs
// for cur/prev (34), key/verts/obj zeroing order (11), a local PanoState* before zeroing (9)
// Pano_Unregister (gamestate): 9 розбіжностей у кінці — в оригіналі тимчасовий регістр для numSlots-- це v0, а li v0,1
// стоїть у слоті jr; з volatile numSlots лишається 5, але тоді не збігається Pano_Register (lh).
// Не допомогли (2026-10-30): локальний PanoState* за Ghidra (47), одна гілка return 2 наприкінці (46), numSlots-- перед
// обнуленням (19), успіх усередині if (11/3 структурні), return found (17), u8/s16 found (23), s16 i (24), окремі if
// для cur/prev (34), порядок обнулення key/verts/obj (11), локальний PanoState* перед обнуленням (9)
s32 Pano_Unregister(Unk13828* obj) {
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
    if (!found) {
        return 2;
    }
    if (i == gPanoState->cur || i == gPanoState->prev) {
        return 2;
    }
    s->obj = NULL;
    s->verts = NULL;
    s->key = 0;
    gPanoState->numSlots--;
    return 1;
}
