// PtxGrp_UpdateSlots (ptx, 2026-10-29): 7 structural (was 12; the second loop per Ghidra — id is read inside cnt < 6).
// Remaining: the entry check of the first loop in the original goes through a register (zero in s1, the counter is a
// copy), ours is `blez` with a constant; did not help: declaration order, cnt = i = 0, i = cnt = 0, separate
// assignments
// Updates the slots of group g: places up to 4 entries from the list with flags 0x22222222 in table 0, up to 6 entries
// in table 1, then fills the empty slots of both tables
// PtxGrp_UpdateSlots (ptx, 2026-10-29): 7 структурних (було 12; другий цикл за Ghidra — id читається всередині cnt <
// 6). Лишилося: перевірка входу в перший цикл в оригіналі через регістр (нуль у s1, лічильник = копія), у нас `blez` з
// константою; не допомогли порядок оголошень, cnt = i = 0, i = cnt = 0, окремі присвоєння
// Оновлює слоти групи g: до 4 записів зі списку з прапорцями 0x22222222 розміщує в таблиці 0, до 6 записів — у таблиці
// 1, далі заповнює порожні слоти обох таблиць
s32 PtxGrp_UpdateSlots(s32 g) {
    extern s32 gNumPtxDraw[2];
    s32 i;
    s32 cnt = 0;
    s32 id;
    Unk36614* v;
    s32 k;
    s32 slot;
    s32 idx;

    for (i = 0; i < gNumPtxDraw[g]; i++) {
        id = gPtxDrawIds[g].ids[i];
        v = (Unk36614*)&gPtxSlots[id].unk4;
        if (id == -1) {
            continue;
        }
        if (!(v->unk34 & 0x22222222)) {
            continue;
        }
        if (cnt < 4) {
            if (Ptx_EnsureInVram(&gPtxSlots[id], 0, g) == -1) {
                v->unk34 &= 0xDDDDDDDD;
            }
            cnt++;
        } else {
            v->unk34 &= 0xDDDDDDDD;
        }
    }
    cnt = 0;
    for (i = 0; i < gNumPtxDraw[g]; i++) {
        if (cnt < 6) {
            id = gPtxDrawIds[g].ids[i];
            if (id != -1) {
                if (Ptx_EnsureInVram(&gPtxSlots[id], 1, g) == -1) {
                    gPtxDrawIds[g].ids[i] = -1;
                }
                cnt++;
            }
        } else {
            printf("ERROR:Number of patches in PTX exceeds Maximum\n");
        }
    }
    for (k = 0; k < 2; k++) {
        slot = VramSlot_FindKey(k, -1, g);
        if (slot != -1) {
            idx = TexCache_FindFreeOfKind(k, g);
            if (idx != -1) {
                Ptx_UploadToSlot(slot, idx, k, g);
            }
        }
    }
    return 1;
}
