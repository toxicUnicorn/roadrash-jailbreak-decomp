// Unk6160, D_800D6160 and PtxGrp are declared in ptx.c before Ptx_AssignSlots
// Unk6160, D_800D6160 і PtxGrp оголошено в ptx.c перед Ptx_AssignSlots

// Moves the palettes of resource e's textured primitives to new slots (D_800D8768) once
// (flags 4 and 8 in unkC): which == 0 — off[7] (groups of the second kind), otherwise off[6] (all groups,
// with page recalculation)
// Переносить палітри текстурованих примітивів ресурсу e у нові слоти (D_800D8768) один раз
// (прапорці 4 і 8 у unkC): which == 0 — off[7] (групи другого виду), інакше off[6] (усі групи,
// з перерахунком сторінки)
void Ptx_UploadCluts(Unk87E8* e, s32 which) {
    u8* p;
    s32 g;
    s32 n;
    u16 c;

    if (e->unk8 == -1 || e->unk4 == NULL) {
        return;
    }
    if (which == 0) {
        if (e->unk4->off[7] == 0 || !(e->unkC & 4)) {
            return;
        }
        e->unkC &= ~4;
        p = (u8*)e->unk4->off[7];
        for (g = e->unk4->unk4 + e->unk4->unk6; g < e->unk4->unk4 + e->unk4->unk6 * 2; g++) {
            for (n = ((PtxGrp*)e->unk4->off[2])[g].n3; n > 0; n--, p += 0x14) {
                c = *(u16*)(p + 0xA);
                if (c != D_800D6160.from) {
                    *(u16*)(p + 0xA) = D_800D8768[c & 0x1F];
                } else {
                    *(u16*)(p + 0xA) = D_800D6160.to;
                    p[5] -= D_800D6160.dv;
                    p[9] -= D_800D6160.dv;
                    p[0xD] -= D_800D6160.dv;
                }
            }
            for (n = ((PtxGrp*)e->unk4->off[2])[g].n4; n > 0; n--, p += 0x18) {
                c = *(u16*)(p + 0xA);
                if (c != D_800D6160.from) {
                    *(u16*)(p + 0xA) = D_800D8768[c & 0x1F];
                } else {
                    *(u16*)(p + 0xA) = D_800D6160.to;
                    p[5] -= D_800D6160.dv;
                    p[9] -= D_800D6160.dv;
                    p[0xD] -= D_800D6160.dv;
                    p[0xF] -= D_800D6160.dv;
                }
            }
        }
    } else {
        if (e->unk4->off[6] == 0 || !(e->unkC & 8)) {
            return;
        }
        e->unkC &= ~8;
        p = (u8*)e->unk4->off[6];
        for (g = 0; g < e->unk4->unk4 + e->unk4->unk6; g++) {
            for (n = ((PtxGrp*)e->unk4->off[2])[g].n3; n > 0; n--, p += 0x14) {
                c = *(u16*)(p + 0xA);
                if (c != D_800D6160.from) {
                    *(u16*)(p + 0xA) = D_800D8768[c & 0x1F] >> ((c & 0x800) >> 7);
                    p[0] = (p[0] >> 3 < 15 ? (p[0] & 0xF8) << 1 : ((p[0] >> 3) - 15) << 4) | (p[0] & 7);
                    p[5] &= 0x7F;
                    p[0xD] &= 0x7F;
                    p[9] &= 0x7F;
                } else {
                    *(u16*)(p + 0xA) = D_800D6160.to;
                }
            }
            for (n = ((PtxGrp*)e->unk4->off[2])[g].n4; n > 0; n--, p += 0x18) {
                c = *(u16*)(p + 0xA);
                if (c != D_800D6160.from) {
                    *(u16*)(p + 0xA) = D_800D8768[c & 0x1F] >> ((c & 0x800) >> 7);
                    p[0] = (p[0] >> 3 < 15 ? (p[0] & 0xF8) << 1 : ((p[0] >> 3) - 15) << 4) | (p[0] & 7);
                    p[5] &= 0x7F;
                    p[9] &= 0x7F;
                    p[0xD] &= 0x7F;
                    p[0xF] &= 0x7F;
                } else {
                    *(u16*)(p + 0xA) = D_800D6160.to;
                }
            }
        }
    }
}
