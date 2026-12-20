// Sfx_PickVoiceSlot (racesnd): 5 differences (2026-10-28) — with `(u8)kind == *p` (not `*p == kind`: then CSE takes the
// shift from *p) invariants are hoisted correctly, but the base gSndSlots comes before kind & 0xFF, and bne has the
// operands reversed. A u8 parameter and a separate variable for kind >> 4 — worse
// Permuter (600 s, 130 → 10): only a copy `new_var = (u8)kind >> 4` before the comparison inside the loop — a hack, not
// taken
// Also did not help (2026-10-30): `*p == (kind & 0xFF)` (55), reversed comparison of the shifts (6), three separate ifs
// and a do/while loop per Ghidra (32)
// Picks a sound slot out of 9 (gSndSlotPrio/gSndSlots) starting from a random one: assigns free slots a priority (1 if
// player 1 is in place < 6, otherwise 2); returns a slot with the same kind kind where the group differs or the bank is
// not current, or an empty one
// Sfx_PickVoiceSlot (racesnd): 5 розбіжностей (2026-10-28) — з `(u8)kind == *p` (не `*p == kind`: тоді CSE бере зсув
// від *p) інваріанти виносяться правильно, але база gSndSlots іде до kind & 0xFF, а bne має операнди навпаки.
// u8-параметр і окрема змінна для kind >> 4 — гірше
// Permuter (600 с, 130 → 10): лише копія `new_var = (u8)kind >> 4` перед порівнянням усередині циклу — хак, не беремо
// Також не допомогли (2026-10-30): `*p == (kind & 0xFF)` (55), обернене порівняння зсувів (6), три окремі if і цикл
// do/while за Ghidra (32)
// Вибір слота звуку з 9 (gSndSlotPrio/gSndSlots), починаючи з випадкового: вільним слотам ставить пріоритет (1, якщо
// гравець 1 на місці < 6, інакше 2); повертає слот із тим самим видом kind, де інша група або банк не поточний, чи
// порожній
extern u32 gSndSlotPrio[];

s32 Sfx_PickVoiceSlot(s32 kind) {
    s32 pri = 2;
    s32 i;
    s32 n;
    u32* p;
    Unk6AA0* e;

    if (gEngineSnd != NULL && gEngineSnd->racer != NULL && (u32)Race_GetPlace(gEngineSnd->racer, 0) < 6) {
        pri = 1;
    }
    i = ((GetRCnt(0xF2000002) & 0xFF) * 9) >> 8;
    for (n = 0; n < 9; n++) {
        p = &gSndSlotPrio[i];
        if ((*p & 0xF) < 2) {
            *p = (*p & 3) | (pri << 4);
        }
        if ((u8)kind == *p) {
            e = &gSndSlots[i];
            if ((u8)kind >> 4 != (u8)e->kind >> 4) {
                return i;
            }
            if ((e->unk8 >= 3 && e->bank != gSndBank) || e->unk8 == 0) {
                return i;
            }
        }
        if (++i >= 9) {
            i = 0;
        }
    }
    return -1;
}
