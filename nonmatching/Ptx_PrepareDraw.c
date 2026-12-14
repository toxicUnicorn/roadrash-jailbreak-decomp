// Ptx_PrepareDraw (ptx, restored 2026-10-29 from an old draft): 36 mismatches. The main one: copying e->mat = view in
// the original goes through 2 registers in groups of 3 words with base pointers (a2 = e + 12, v1 = view), ours uses 4
// registers with offsets; Mat* src, Mem_Copy32, memcpy did not help
// Ptx_PrepareDraw (ptx, відновлено 2026-10-29 зі старої чернетки): 36 розбіжностей. Головна: копіювання e->mat = view
// в оригіналі йде через 2 регістри групами по 3 слова з базовими вказівниками (a2 = e + 12, v1 = view), у нас — через
// 4 регістри зі зміщеннями; не допомогли Mat* src, Mem_Copy32, memcpy
// The part of a gPtxSlots entry starting at offset 0x04, which PtxItem_Cull receives
// Частина запису gPtxSlots від зміщення 0x04, яку отримує PtxItem_Cull
typedef struct {
    /* 0x00 */ PtxHdr* hdr;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ u32 unk8;
    /* 0x0C */ Mat mat; // camera view; t — position relative to the camera / view камери; t — положення відносно камери
    /* 0x2C */ s32 depth;
} PtxItem;
// Prepares for drawing the gPtxSlots entries from list l (n places) for player pl's camera: view matrix
// and position relative to the camera; drops invisible ones (PtxItem_Cull returned 0) from the list
// (*count — how many remain), and puts the player's entry (unk8 == unkB0) at the start of the list
// Готує до малювання записи gPtxSlots зі списку l (n місць) для камери гравця pl: матриця виду
// й положення відносно камери; невидимі (PtxItem_Cull повернула 0) викидає зі списку
// (*count — скільки лишилося), а запис гравця (unk8 == unkB0) ставить на початок списку
void Ptx_PrepareDraw(s32* count, s32 n, Unk9B80* l, s32 pl) {
    s32 tag = gPlayers[pl].unkB0;
    s32 first = -1;
    s32 i;
    PtxItem* e;
    s16* p;
    s32 d[3];
    s32 r[3];
    s32 v[3];
    u8 vis;

    D_8005AEE0 = -1;
    for (i = 0; i < n; i++) {
        if (l->ids[i] == -1) {
            continue;
        }
        e = (PtxItem*)&gPtxSlots[l->ids[i]].unk4;
        e->mat = gCams[pl]->view;
        v[0] = e->hdr->pos[0];
        v[1] = e->hdr->pos[1];
        v[2] = e->hdr->pos[2];
        d[0] = v[0] - gCams[pl]->posK[0];
        d[1] = v[1] - gCams[pl]->posK[1];
        d[2] = v[2] - gCams[pl]->posK[2];
        func_800106DC(d, r);
        e->mat.t[0] = r[0];
        e->mat.t[1] = r[1];
        e->mat.t[2] = r[2];
        p = (s16*)e->hdr->off[3];
        vis = PtxItem_Cull(e, p + p[0], p[1] - p[0], pl);
        if (gPtxSlots[l->ids[i]].unk8 == tag) {
            if (e->depth < 0) {
                e->depth = 0x500;
            }
            D_8005AEE0 = l->ids[i];
            first = i;
        } else if (vis == 0) {
            l->ids[i] = -1;
            (*count)--;
        }
    }
    if (D_8005AEE0 != -1 && first != -1) {
        l->ids[first] = l->ids[0];
        l->ids[0] = D_8005AEE0;
    }
}
