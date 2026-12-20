// trkload.c, ~73 differences: the original computes (and does not use) &gRacers[side ^ 1] before the loop; different
// allocation of induction variables
// Unregisters id for side side: if the other side still holds the entry, only clears its own value (returns the index
// if the entry passes to the other side, otherwise 6); if not — frees the entry (-1)
// trkload.c, ~73 розбіжності: оригінал обчислює (і не використовує) &gRacers[side ^ 1] перед циклом; інший розподіл
// індукційних змінних
// Знімає реєстрацію id для сторони side: якщо інша сторона ще тримає запис, лише очищає своє значення (повертає індекс,
// якщо запис переходить до іншої сторони, інакше 6); якщо ні — звільняє запис (-1)
s32 TrkSlot_Release(s32 id, s32 side) {
    s32 i;
    TrkSlot* e;

    for (i = 0, e = gTrkSlots; i <= gLastTrkSlot; i++, e++) {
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
        gNumTrkSlots--;
        if (i >= gLastTrkSlot && gLastTrkSlot != -1) {
            while (gTrkSlots[gLastTrkSlot].id == -1 && --gLastTrkSlot != -1) {
            }
        }
        return -1;
    }
    return -1;
}
