#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "gamestate.h"
#include "inline_c.h"
#ifdef PC_PORT
// the port's draw distance (Ptx_PortAddFarSections): bit s — gPtxSlots entry s is a far section added to player g's
// list (the list gets sorted, so the position does not tell)
// дальність промальовування порту (Ptx_PortAddFarSections): біт s — запис gPtxSlots s є дальньою ділянкою, доданою до
// списку гравця g (список сортується, тож позиція цього не скаже)
static u32 gPtxPortFar[2];
static s32 Ptx_PortInVram(PtxSlot* e, s32 g);
static s32 Ptx_PortInVram0(PtxSlot* e, s32 g);
static s32 Ptx_PortLoad(PtxSlot* e, s32 kind, s32 g);
static s32 sPtxPortBudget; // textures Ptx_PortLoad may still move in this frame / скільки текстур Ptx_PortLoad ще може перемістити в цьому кадрі
#endif

s32 D_8005AEE4;
s32 D_8005AEE8;

s32 gPtxCount; // number of occupied gPtxSlots entries / кількість зайнятих записів gPtxSlots
s32 D_8005AEE0; // entry that always goes first (-1 — none) / запис, що завжди йде першим (-1 — немає)
void Pools_FreeByKey(s32 id, s32 g);

// Finds in group g the entry with key id: for kind 9 only clears the flags, otherwise frees the entry.
// 1 — freed, 0 — not found or kind 9
// Знаходить у групі g запис із ключем id: для kind 9 лише скидає прапорці, інакше звільняє запис.
// 1 — звільнено, 0 — не знайдено або kind 9
s32 PtxGrp_Release(s32 id, s32 kind, s32 g) {
    s32 i;
    s32 j;
    s32 start = g * 12;
    s32 end = start + 12;
    PtxSlot* e;

    for (i = start; i < end; i++) {
        e = &gPtxSlots[i];
        if (id != e->unk8) {
            continue;
        }
        if (kind == 9) {
            e->unk4->off[7] = 0;
            e->unkC &= ~0x56;
            continue;
        }
        Pools_FreeByKey(id, g);
        e->unk4 = 0;
        e->unk8 = -1;
        e->unkC = 0;
        e->unk38 = 0;
        e->id = -1;
        e->unk4C = 0;
        for (j = 0; j < 2; j++) {
            gPtxSlots[i].unk58[j] = -1;
            gPtxSlots[i].unk50[j] = -1;
            gPtxSlots[i].unk60[j] = NULL;
            gPtxSlots[i].unk68[j] = NULL;
        }
        gPtxCount--;
        return 1;
    }
    return 0;
}

s32 TexCache_DropKind1(u32 x, s32 arg) {
    x |= 0x80000000;
    TexCache_Drop(PACK_KEY(x), 1, arg);
    return 1;
}

s32 TexCache_DropKind0(u32 x, s32 arg) {
    TexCache_Drop(PACK_KEY(x), 0, arg);
    return 1;
}

// Finds id in group g of 12 entries; returns the index or -1
// Шукає id у групі g із 12 записів; повертає індекс або -1
s32 Ptx_FindSlot(s32 id, s32 g) {
    s32 i;
    s32 end = g * 12 + 12;

    for (i = g * 12; i < end; i++) {
        if (gPtxSlots[i].id == id) {
            return i;
        }
    }
    return -1;
}


s32 Ptx_ResolveIds(PtxSlot* e, s32 g);

// Registers resource id (kind kind = id >> 28) in group g. For kinds 0 and 8 takes a new entry and initializes it from
// data data (for kind 8 the second part off[7] waits for kind 9); for others attaches the second data block data to the
// existing entry (off[7]) and sets bit 2. 0 — no room or no entry, 1 — done, 3 — already present; 2 ("empty id") is
// unreachable, since key after masking is never -1, but the original has the check. dataEnd — end of the block data,
// blkSlot — slot field
// Реєструє ресурс id (вид kind = id >> 28) у групі g. Для видів 0 і 8 займає новий запис і ініціалізує його з даних
// data (для виду 8 друга частина off[7] чекає на вид 9); для інших прив'язує другий блок даних data до наявного запису
// (off[7]) і ставить біт 2. 0 — немає місця або запису, 1 — готово, 3 — уже є; 2 («порожній id») недосяжне, бо key
// після маски не буває -1, але перевірка є в оригіналі. dataEnd — кінець даних блоку, blkSlot — поле слота
s32 Ptx_Register(s32 data, u32 id, s32 kind, s32 dataEnd, s32 blkSlot, s32 g) {
    s32 key = id & 0xFFFFFFF;
    s32 i;
    PtxSlot* e;

    if (key == -1) {
        return 2;
    }
    if (gPtxCount < 0x18) {
        if (kind == 8 || kind == 0) {
            i = Ptx_FindSlot(key, g);
            if (i != -1) {
                return 3;
            }
            i = Ptx_FindSlot(-1, g);
            if (i == -1) {
                return 0;
            }
            gPtxSlots[i].id = id;
            if (gPtxSlots[i].unk8 == -1) {
                gPtxSlots[i].unk8 = id;
                gPtxSlots[i].unkC = 0;
                gPtxSlots[i].unk4C = dataEnd;
                Ptx_InitSlot(&gPtxSlots[i], (s32*)(u32)data, 1);
                gPtxCount++;
                Res_RelocateOffsets((PtxRes*)&gPtxSlots[i].unk4, g);
                gPtxSlots[i].unkC |= 1;
                if (kind == 0) {
                    gPtxSlots[i].unkC |= 2;
                } else {
                    gPtxSlots[i].unk4->off[7] = 0;
                }
                gPtxSlots[i].unk44 = blkSlot;
            }
        } else {
            i = Ptx_FindSlot(key, g);
            if (i == -1) {
                goto fail; // shared return 0 with the room check: a separate label in the original / спільний return 0 з перевіркою місця: в оригіналі окрема мітка
            }
            if (gPtxSlots[i].unk4 == NULL) {
                return 0;
            }
            if (gPtxSlots[i].unkC & 2) {
                return 3;
            }
            Ptx_SetAux(&gPtxSlots[i].unk4, data);
            gPtxSlots[i].unkC |= 2;
        }
        e = &gPtxSlots[i];
        Ptx_ResolveIds(e, g);
        Ptx_AssignSlots(e, 0, g);
        Ptx_AssignSlots(e, 1, g);
        return 1;
    }
fail:
    return 0;
}

s32 func_80032C6C(s32 a, u32 x, s32 c, s32 d, s32 e) {
    x = PACK_KEY(x);
    return TexCache_StoreBuf(x | 0x8000, a, 1, 0, c, (void*)(u32)d, e);
}

s32 func_80032CC8(s32 a, u32 x, s32 flag, s32 d, s32 e, s32 f) {
    return TexCache_StoreBuf(PACK_KEY(x), a, 0, flag != 0, d, (void*)(u32)e, f);
}

s32 Ptx_EnsureInVram(PtxSlot* e, s32 kind, s32 g);
s32 TexCache_FindFreeOfKind(s32 kind, s32 g);

// Updates the slots of group g: places up to 4 entries from the list with flags 0x22222222 in table 0,
// up to 6 entries in table 1, then fills the empty slots of both tables
// Оновлює слоти групи g: до 4 записів зі списку з прапорцями 0x22222222 розміщує в таблиці 0,
// до 6 записів — у таблиці 1, далі заповнює порожні слоти обох таблиць
#ifdef NON_MATCHING
// PtxGrp_UpdateSlots (ptx, 2026-10-29): 7 structural (was 12; the second loop per Ghidra — id is read inside cnt < 6).
// Remaining: the first loop entry check in the original goes through a register (zero in s1, counter = copy), ours
// `blez` with a constant; did not help: declaration order, cnt = i = 0, i = cnt = 0, separate assignments
// 2026-12-13: for (i = cnt; …), s32 i = 0 in the declaration, while with i++, cnt = i = 0 in the for — slt does not
// come back (cse folds it to blez); 13
// Updates the slots of group g: places up to 4 entries from the list with flags 0x22222222 in table 0, up to 6 entries
// in table 1, then fills the empty slots of both tables
// Checked against asm 2026-12-14: logic matches.
// PtxGrp_UpdateSlots (ptx, 2026-10-29): 7 структурних (було 12; другий цикл за Ghidra — id читається всередині cnt <
// 6). Лишилося: перевірка входу в перший цикл в оригіналі через регістр (нуль у s1, лічильник = копія), у нас `blez` з
// константою; не допомогли порядок оголошень, cnt = i = 0, i = cnt = 0, окремі присвоєння
// 2026-12-13: for (i = cnt; …), s32 i = 0 в оголошенні, while з i++, cnt = i = 0 в for — slt не повертається (cse
// згортає до blez); 13
// Оновлює слоти групи g: до 4 записів зі списку з прапорцями 0x22222222 розміщує в таблиці 0, до 6 записів — у таблиці
// 1, далі заповнює порожні слоти обох таблиць
// Звірено з asm 2026-12-14: логіка збігається.
s32 PtxGrp_UpdateSlots(s32 g) {
    extern s32 D_8005B568[2];
    s32 i;
    s32 cnt = 0;
    s32 id;
    Unk36614* v;
    s32 k;
    s32 slot;
    s32 idx;

#ifdef PC_PORT
    s32 farPos[12];
    s32 farId[12];
    s32 nFar = 0;
    s32 roadId[12];
    u32 roadBits[12];
    s32 nRoad = 0;

    // the far sections of the draw distance (Ptx_PortAddFarSections) leave the list while the game places its own
    // sections' textures, so they neither load nor hold VRAM the game needs; then those whose textures are in VRAM, or
    // fit into what is left of it, come back
    // дальні ділянки дальності промальовування (Ptx_PortAddFarSections) виходять зі списку, поки гра розміщує текстури
    // власних ділянок, тож нічого не завантажують і не тримають потрібної грі VRAM; потім повертаються ті, чиї текстури
    // вже у VRAM або влізають у те, що від неї лишилося
    for (i = 0; i < D_8005B568[g]; i++) {
        id = D_800D9B80[g].ids[i];
        if (id != -1 && ((gPtxPortFar[g] >> id) & 1)) {
            farPos[nFar] = i;
            farId[nFar++] = id;
            D_800D9B80[g].ids[i] = -1;
        }
    }
    // the road surface past the game's four nearest sections (Ptx_CalcVisibility) is set aside the same way, so it
    // holds no VRAM while the four place theirs; it comes back below if its textures are there or fit
    // полотно дороги після чотирьох найближчих ділянок гри (Ptx_CalcVisibility) так само відкладаємо, щоб воно не
    // тримало VRAM, поки чотири розміщують свої текстури; нижче повертається, якщо його текстури вже там або влізають
    for (i = 0; i < D_8005B568[g]; i++) {
        id = D_800D9B80[g].ids[i];
        if (id == -1 || !(gPtxSlots[id].unk38 & 0x22222222)) {
            continue;
        }
        if (cnt < 4) {
            cnt++;
        } else if (nRoad < 12) {
            roadId[nRoad] = id;
            roadBits[nRoad++] = gPtxSlots[id].unk38 & 0x22222222;
            gPtxSlots[id].unk38 &= 0xDDDDDDDD;
        }
    }
    cnt = 0;
#endif
    for (i = 0; i < D_8005B568[g]; i++) {
        id = D_800D9B80[g].ids[i];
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
    for (i = 0; i < D_8005B568[g]; i++) {
        if (cnt < 6) {
            id = D_800D9B80[g].ids[i];
            if (id != -1) {
                if (Ptx_EnsureInVram(&gPtxSlots[id], 1, g) == -1) {
                    D_800D9B80[g].ids[i] = -1;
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
#ifdef PC_PORT
    // what is still missing for the sections ahead goes into the VRAM slots no section in the list uses, the nearest
    // section first (the list is sorted by depth). Without it the road ahead had no surface and lane markings until
    // the game itself asked for them, close in front of the player
    // чого ще бракує ділянкам попереду, іде у слоти VRAM, яких не використовує жодна ділянка списку, найближчій
    // ділянці першій (список відсортовано за глибиною). Без цього дорога попереду не мала полотна й розмітки, доки
    // гра сама їх не запитає, вже перед самим гравцем
    sPtxPortBudget = gGameState->numPlayers == 1 ? 1 : 0;
    for (i = 0; i < nRoad; i++) {
        if (Ptx_PortInVram0(&gPtxSlots[roadId[i]], g) || Ptx_PortLoad(&gPtxSlots[roadId[i]], 0, g)) {
            gPtxSlots[roadId[i]].unk38 |= roadBits[i];
        }
    }
    for (i = 0; i < nFar; i++) {
        id = farId[i];
        if (Ptx_PortInVram(&gPtxSlots[id], g) || Ptx_PortLoad(&gPtxSlots[id], 1, g)) {
            if ((gPtxSlots[id].unk38 & 0x22222222) && !Ptx_PortInVram0(&gPtxSlots[id], g) &&
                !Ptx_PortLoad(&gPtxSlots[id], 0, g)) {
                gPtxSlots[id].unk38 &= 0xDDDDDDDD; // its road textures are not in VRAM / текстур дороги немає у VRAM
            }
            D_800D9B80[g].ids[farPos[i]] = id; // from here on its textures are in use too / відтепер і її текстури використовуються
        }
    }
#endif
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/ptx", PtxGrp_UpdateSlots);
#endif

s32 VramSlot_FindReusable(s32 kind, s32 g);
s32 TexCache_Evict(s32 k, s32 type, s32 slot, s32 g);
s32 Ptx_UploadToSlot(s32 slot, s32 idx, s32 kind, s32 g);
s32 TexCache_EvictPending(s32 kind, s32 g);

// Places the id of entry e (unk50 for kind 0, unk58 for kind 1) into the slot table of group g if it is
// not there yet; -1 — no room or the resource is not ready, 1 — done
// Розміщує id запису e (unk50 для kind 0, unk58 для kind 1) у таблиці слотів групи g, якщо його
// там ще немає; -1 — немає місця або ресурс не готовий, 1 — готово
s32 Ptx_EnsureInVram(PtxSlot* e, s32 kind, s32 g) {
    s32 res = 0;
    u8 found = 0;
    VramSlot* tbl;
    s32 n;
    s32* ids;
    s32 i;
    s32 j;
    s32 slot;
    s32 idx;
    s32 k;

    if (kind == 0) {
        if (!(e->unk38 & 0x22222222)) {
            return 1;
        }
        tbl = D_800D7710[g];
        n = D_8005AEE4;
        ids = e->unk50;
    } else {
        tbl = D_800D76D0[g];
        n = D_8005AEE8;
        ids = e->unk58;
    }
    i = 0;
    do {
        if (ids[i] == -1) {
            continue;
        }
        for (j = 0; j < n; j++) {
            if (ids[i] == tbl[j].key) {
                found = 1;
            }
        }
        if (found) {
            found = 0;
            continue;
        }
        slot = VramSlot_FindReusable(kind, g);
        if (slot == -1) {
            return -1;
        }
        idx = TexCache_Find(ids[i], g);
        if (idx == -1 || D_800D9268[idx].buf == NULL || (kind == 0 && D_800D9268[idx].buf2 == NULL)) {
            return -1;
        }
        if (tbl[slot].key != -1) {
            k = TexCache_Find(tbl[slot].key, g);
            if (k != -1) {
                res = TexCache_Evict(slot, kind, k, g);
            }
        }
        tbl[slot].key = ids[i];
        Ptx_UploadToSlot(slot, idx, kind, g);
        if (res < 0) {
            TexCache_EvictPending(kind, g);
        }
        found = 0;
    } while (++i < 2);
    return 1;
}

// Unloads the entries of player pl in D_800D9268 (24) whose range has already been passed in the replay
// (Replay_CmpRangeFor < 0) — the counterpart of Blk_UnloadPassed
// Вивантажує записи гравця pl у D_800D9268 (24), діапазон яких у повторі вже пройдено (Replay_CmpRangeFor < 0) — пара
// до Blk_UnloadPassed
void TexCache_UnloadPassed(s32 pl) {
    Unk9268* e = &D_800D9268[pl * 24];
    s32 i;

    for (i = 0; i < 24; i++, e++) {
        if (e->id >= 0 && Replay_CmpRangeFor(e->id, e->unk18, pl) < 0) {
            if (e->unk4 == 0) {
                TexCache_DropKind0(UNPACK_KEY(e->id), pl);
            } else {
                TexCache_DropKind1(UNPACK_KEY(e->id), pl);
            }
        }
    }
}

// Searches the 24 entries of group g in D_800D9268 for a free one (unk0 == -1) with unk4 == kind (0 or 1, as
// TexCache_StoreBuf writes); index or -1
// Шукає серед 24 записів групи g у D_800D9268 вільний (unk0 == -1) з unk4 == kind (0 або 1, як пише TexCache_StoreBuf);
// індекс або -1
s32 TexCache_FindFreeOfKind(s32 kind, s32 g) {
    s32 i;
    Unk9268* e;

    g *= 24;
    e = &D_800D9268[g];
    for (i = g; i < g + 24; i++, e++) {
        if (e->unk4 == kind && e->unk0 == -1) {
            return i;
        }
    }
    return -1;
}

// For each entry of row row that references id (via unk50 or unk58), calls Ptx_UploadCluts
// Для кожного запису рядка row, що посилається на id (через unk50 або unk58), викликає Ptx_UploadCluts
void PtxGrp_UploadClutsUsing(s32 id, s32 which, s32 row) {
    s32 i;
    s32 j;
    s32 end;
    s32 start;

    start = row * 12;
    end = start + 12;
    for (i = start; i < end; i++) {
        for (j = 0; j < 2; j++) {
            if ((which == 0 && gPtxSlots[i].unk50[j] == id) || (which == 1 && gPtxSlots[i].unk58[j] == id)) {
                Ptx_UploadCluts(&gPtxSlots[i], which);
                break;
            }
        }
    }
}

void func_800333F4(s32 a, s32 g) {
    s32 i;
    s32 end = g * 12 + 12;

    for (i = g * 12; i < end; i++) {
        Ptx_AssignSlots(&gPtxSlots[i], a, g);
    }
}

s32 D_8005B568[2];
u8 func_8003367C(s32 id, s32* list, s32 n, s32 which);

// Free slot in table kind of group g: first an empty one (key == -1), then one whose key
// nobody in list D_800D9B80[g] references; -1 — none
// Вільний слот у таблиці kind групи g: спершу порожній (key == -1), далі той, на чий key
// ніхто зі списку D_800D9B80[g] не посилається; -1 — нема
s32 VramSlot_FindReusable(s32 kind, s32 g) {
    s32 n;
    VramSlot* p;
    s32 i;

    if (kind == 0) {
        n = D_8005AEE4;
        p = D_800D7710[g];
    } else {
        n = D_8005AEE8;
        p = D_800D76D0[g];
    }
    for (i = 0; i < n; i++) {
        if (p[i].key == -1) {
            return i;
        }
    }
    for (i = 0; i < n; i++) {
        if (p[i].key != -1 && !func_8003367C(p[i].key, (s32*)&D_800D9B80[g], D_8005B568[g], kind)) {
            return i;
        }
    }
    return -1;
}

s32 VramSlot_FindKey(s32 kind, s32 key, s32 g) {
    s32 n;
    VramSlot* p;
    s32 i;

    if (kind == 0) {
        n = D_8005AEE4;
    } else {
        n = D_8005AEE8;
    }
    if (kind == 0) {
        p = D_800D7710[g];
    } else {
        p = D_800D76D0[g];
    }
    for (i = 0; i < n; i++) {
        if (p[i].key == key) {
            return i;
        }
    }
    return -1;
}

void VramSlot_Clear(s32 i, s32 kind, s32 g) {
    VramSlot* p;

    if (kind == 0) {
        p = D_800D7710[g];
    } else {
        p = D_800D76D0[g];
    }
    if (i >= 0) {
        p[i].key = -1;
    }
}

// 1 if some entry of list list[n] references id (which 0: unk50 with flags unk38, 1: unk58)
// 1, якщо якийсь запис зі списку list[n] посилається на id (which 0: unk50 з прапорцями unk38, 1: unk58)
u8 func_8003367C(s32 id, s32* list, s32 n, s32 which) {
    s32 i;
    s32 j;

    if (which == 0) {
        for (i = 0; i < n; i++) {
#ifdef PC_PORT
            if (list[i] == -1) { // a hole in the list: the original reads gPtxSlots[-1] / діра в списку: оригінал читає gPtxSlots[-1]
                continue;
            }
#endif
            for (j = 0; j < 2; j++) {
                if (id == gPtxSlots[list[i]].unk50[j] && (gPtxSlots[list[i]].unk38 & 0x22222222)) {
                    return 1;
                }
            }
        }
    } else {
        for (i = 0; i < n; i++) {
#ifdef PC_PORT
            if (list[i] == -1) {
                continue;
            }
#endif
            for (j = 0; j < 2; j++) {
                if (id == gPtxSlots[list[i]].unk58[j]) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

void TexCache_Save(s32 k, u32 key, Unk34* buf, Unk34* buf2, s32 g);
void TexCache_FreeSlot(s32 k, u32 key, s32 g);
s32 Blk_AllocBlockPair(u8* P32* a, u8* P32* b, s32* c, s32* d, s32 g);
s32 Blk_AllocBlock(u8* P32* buf, s32* id, s32 c);

// Frees slot k of group g of the texture cache (type 0 — D_800D7710, 1 — D_800D76D0): saves the VRAM area
// into an allocated buffer and records it in D_800D9268[slot]; if there is no buffer, unloads the texture.
// 1 — the slot is free, -1 — the texture was unloaded
// Звільняє слот k групи g кешу текстур (type 0 — D_800D7710, 1 — D_800D76D0): зберігає область VRAM
// у виділений буфер і записує його в D_800D9268[slot]; якщо буфера немає, вивантажує текстуру.
// 1 — слот вільний, -1 — текстуру вивантажено
s32 TexCache_Evict(s32 k, s32 type, s32 slot, s32 g) {
    u8* P32 a;
    u8* P32 b;
    s32 c;
    s32 d;
    s32 ok;

    if (type == 0) {
        if (D_800D7710[g][k].key == -1) {
            return 1;
        }
        PtxGrp_UploadClutsUsing(D_800D7710[g][k].key, 0, g);
        ok = Blk_AllocBlockPair(&a, &b, &c, &d, g);
        D_800D9268[slot].unk0 = -1;
        if (ok == 0) {
            if (gGameState->numPlayers == 2) {
                D_800D7710[0][2].key = D_800D7710[g][k].key;
                TexCache_FreeSlot(k, D_800D7710[g][k].key, g);
                return -1;
            }
            func_80030CB8(D_800D9268[TexCache_Find(D_800D7710[g][k].key, g)].unk14, g);
            TexCache_Drop(D_800D7710[g][k].key, 0, g);
            return -1;
        }
        TexCache_Save(k, D_800D7710[g][k].key, (Unk34*)a, (Unk34*)b, g);
        D_800D7710[g][k].key = -1;
        D_800D9268[slot].buf2 = (u8*)b;
        D_800D9268[slot].buf = (u8*)a;
        func_80030B7C(c, d);
        return 1;
    } else {
        if (D_800D76D0[g][k].key == -1) {
            return 1;
        }
        PtxGrp_UploadClutsUsing(D_800D76D0[g][k].key, 1, g);
        ok = Blk_AllocBlock(&a, &c, g);
        D_800D9268[slot].unk0 = -1;
        if (ok == 0) {
            if (gGameState->numPlayers == 2) {
                D_800D7710[0][2].key = D_800D76D0[g][k].key;
                TexCache_FreeSlot(k, D_800D76D0[g][k].key, g);
                return -1;
            }
            func_80030CB8(D_800D9268[TexCache_Find(D_800D76D0[g][k].key, g)].unk14, g);
            TexCache_Drop(D_800D76D0[g][k].key, type, g);
            return -1;
        }
        TexCache_Save(k, D_800D76D0[g][k].key, (Unk34*)a, NULL, g);
        D_800D76D0[g][k].key = -1;
        D_800D9268[slot].buf = (u8*)a;
        func_80030C8C(c);
    }
    return 1;
}

s32 Blk_AllocBlockPair(u8* P32* a, u8* P32* b, s32* c, s32* d, s32 g);
s32 Blk_AllocBlock(u8* P32* buf, s32* id, s32 c);

// Frees the deferred slot D_800D7710[0][2] (kind 0 — via Blk_AllocBlockPair, 1 — via Blk_AllocBlock): saves the texture
// into a buffer and records it in D_800D9268; -1 — no entry or buffer, 1 — done
// Звільняє відкладений слот D_800D7710[0][2] (kind 0 — через Blk_AllocBlockPair, 1 — через Blk_AllocBlock): зберігає
// текстуру в буфер і записує його в D_800D9268; -1 — немає запису або буфера, 1 — готово
s32 TexCache_EvictPending(s32 kind, s32 g) {
    u8* P32 a;
    u8* P32 b;
    s32 c;
    s32 d;
    s32 slot;

    slot = TexCache_Find(D_800D7710[0][2].key, g);
    if (slot < 0) {
        return -1;
    }
    if (kind == 0) {
        if (D_800D7710[0][2].key == -1) {
            return 1;
        }
        if (Blk_AllocBlockPair(&a, &b, &c, &d, g) == 0) {
            return -1;
        }
        TexCache_Save(4, D_800D7710[0][2].key, (Unk34*)a, (Unk34*)b, 0);
        D_800D7710[0][2].key = -1;
        D_800D9268[slot].unk0 = -1;
        D_800D9268[slot].buf2 = (u8*)b;
        D_800D9268[slot].buf = (u8*)a;
        func_80030B7C(c, d);
        return 1;
    } else {
        if (D_800D7710[0][2].key == -1) {
            return 1;
        }
        if (Blk_AllocBlock(&a, &c, g) != 0) {
            TexCache_Save(4, D_800D7710[0][2].key, (Unk34*)a, NULL, 0);
            D_800D7710[0][2].key = -1;
            D_800D9268[slot].unk0 = -1;
            D_800D9268[slot].buf = (u8*)a;
            func_80030C8C(c);
        } else {
            return -1;
        }
    }
    return 1;
}

extern u32 D_800D8768[]; // by the number in the slot's low 5 bits — id (for kind 1 — two per word) / за номером у молодших 5 бітах слота — id (для kind 1 — по два на слово)
void TexCache_Restore(s32 k, u32 key, u32* buf, u32* buf2, s32 g);

// Moves loaded resource idx into VRAM slot slot of table kind of group g, frees the buffers
// and updates the tables; always 1
// Переносить завантажений ресурс idx у VRAM-слот slot таблиці kind групи g, звільняє буфери
// й оновлює таблиці; завжди 1
s32 Ptx_UploadToSlot(s32 slot, s32 idx, s32 kind, s32 g) {
    Unk9268* e = &D_800D9268[idx];

    if (e->buf != NULL) {
        if (e->buf2 != NULL && kind == 0) {
            TexCache_Restore(slot, e->id, (u32*)e->buf, (u32*)e->buf2, g);
            Blk_ReleaseByBuf(e->buf);
            Blk_ReleaseByBuf(e->buf2);
            e->buf = NULL;
            e->buf2 = NULL;
            e->unk0 = slot;
            D_800D8768[(D_800D7710[0] + slot + g * 3)->val & 0x1F] = e->id;
            (D_800D7710[0] + slot + g * 3)->key = e->id;
            func_800333F4(0, g);
        } else if (e->buf != NULL && kind == 1) {
            TexCache_Restore(slot, e->id, (u32*)e->buf, (u32*)e->buf2, g);
            Blk_ReleaseByBuf(e->buf);
            e->buf = NULL;
            e->buf2 = NULL;
            e->unk0 = slot;
            if (slot & 1) {
                D_800D8768[(D_800D76D0[0] + slot)[g * 4].val & 0x1F] =
                    (D_800D8768[(D_800D76D0[0] + slot)[g * 4].val & 0x1F] & 0xFFFF0000) | e->id;
            } else {
                D_800D8768[(D_800D76D0[0] + slot)[g * 4].val & 0x1F] =
                    (u16)D_800D8768[(D_800D76D0[0] + slot)[g * 4].val & 0x1F] | (e->id << 16);
                (D_800D76D0[0] + slot)[g * 4].val |= 0x800;
            }
            D_800D76D0[g][slot].key = e->id;
            func_800333F4(1, g);
        }
    }
    return 1;
}

// Swaps a[i] with a[j] and b[i] with b[j]
// Міняє місцями a[i] з a[j] і b[i] з b[j]
void Pairs_Swap(s32* a, s32* b, s32 i, s32 j) {
    s32 t = a[i];
    s32 u;

    a[i] = a[j];
    a[j] = t;
    u = b[i];
    b[i] = b[j];
    b[j] = u;
}

// Sorts three pairs (a[i], b[i]) by descending a; a negative a ends the list
// Впорядковує три пари (a[i], b[i]) за спаданням a; від'ємне a — кінець списку
void Pairs_SortDesc3(s32* a, s32* b) {
    if (a[1] < 0) {
        return;
    }
    if (a[0] < a[1]) {
        Pairs_Swap(a, b, 0, 1);
    }
    if (a[2] < 0) {
        return;
    }
    if (a[1] < a[2]) {
        Pairs_Swap(a, b, 1, 2);
        if (a[1] > a[0]) {
            Pairs_Swap(a, b, 0, 1);
        }
    }
}

void func_80033E5C(Unk33EA0* unused, u16* p) {
    if (p[1] & 0xF) {
        p[1] &= 0xF0;
    }
}

void func_80033E7C(Unk33EA0* unused, u8* p) {
    if ((*p >> 4) >= 16) {
        *p |= 0xF0;
    }
}

s32 func_80033EA0(Unk33EA0* a, u8* p, s8* c) {
    s32 r = 0;
    s32 v;

    if (a->flags & 0x40) {
        v = *p >> 4;
    } else {
        v = *p >> 4;
        if (v < 15) {
            if (c[8] < 0) {
                v += 15;
            }
        } else {
            v = 30;
            r = 1;
        }
    }
    *p = (v << 3) | (*p & 0xF);
    return r;
}

// Placeholder palette: primitives whose clut equals `from` get clut `to`, and their v is shifted by dv
// Палітра-заглушка: примітиви, у яких clut дорівнює from, отримують clut to, а їхнє v зсувається на dv
typedef struct {
    /* 0x0 */ u16 from;
    /* 0x2 */ u16 to;
    /* 0x4 */ u8 pad4[4];
    /* 0x8 */ u8 dv;
} Unk6160;

extern Unk6160 D_800D6160;

// Resource primitive group (0xC bytes): count of triangles and quads
// Група примітивів ресурсу (0xC байт): кількість трикутників і чотирикутників
typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ s32 n3;
    /* 0x8 */ s32 n4;
} PtxGrp;

extern TexGrid D_80053254[][22];

u16 GetClut(s32 x, s32 y);

// Stub palette D_800D6160 for texture t: offset dv, clut from and the coordinates of cell t->cell in
// the grid of group 8
// Палітра-заглушка D_800D6160 для текстури t: зсув dv, clut from і координати клітинки t->cell у
// сітці групи 8
static inline void PtxTex_SetDummy(PtxTex* t) {
    s32 k;

    t->dv = D_800D6160.dv;
    t->clut = D_800D6160.from;
    k = gGameState->numPlayers - 1;
    t->uv = GetClut(((gVramLayout[k].slot[8].page & 0xF) << 6) +
                        (D_80053254[k][8].x + t->cell % D_80053254[k][8].cols * D_80053254[k][8].w),
                    ((gVramLayout[k].slot[8].page & 0x10) << 4) + (D_80053254[k][8].y + t->cell / D_80053254[k][8].cols));
}

// Assigns cache slots to the textures of resource e's primitives (once, flags 4 and 8 in unkC): which == 0 — off[7]
// (groups of the second kind) by id unk50/unk68, otherwise off[6] (all groups) by unk58/unk60. Primitives of kind 30
// take stub palette D_800D6160 and a cell of group 8
// Призначає текстурам примітивів ресурсу e слоти кешу (один раз, прапорці 4 і 8 у unkC):
// which == 0 — off[7] (групи другого виду) за id unk50/unk68, інакше off[6] (усі групи) за unk58/unk60. Примітиви виду
// 30 беруть палітру-заглушку D_800D6160 і клітинку групи 8
void Ptx_AssignSlots(PtxSlot* e, s32 which, s32 g) {
    PtxTex t;
    s32 thr[4];
    Unk9268* P32 tbl[4];
    Unk33EA0* a;
    s32 k;
    u8* p;
    s32 i;
    s32 n;

    if (e->id == -1 && e->unk8 == -1) {
        return;
    }
    a = (Unk33EA0*)&e->unk4;
    if (!(e->unkC & 0x10) && (e->unkC & 3)) {
        e->unkC |= 0x10;
    }
    if (which == 0) {
        if (e->unkC & 4) {
            return;
        }
        if (e->unk68[0] == NULL || e->unk68[0]->unk0 < 0) {
            return;
        }
        if (e->unk68[1] == NULL) {
            if (e->unk50[1] != -1) {
                return;
            }
        } else if (e->unk68[1]->unk0 < 0) {
            return;
        }
        if (a->hdr->off[7] == 0) {
            return;
        }
        for (n = 0; n < 2; n++) {
            tbl[n] = e->unk68[n];
            thr[n] = e->unk50[n];
        }
        thr[2] = -1;
        Pairs_SortDesc3(thr, (s32*)tbl);
        e->unkC |= 4;
        p = (u8*)(u32)a->hdr->off[7];
        for (i = a->hdr->unk4 + a->hdr->unk6; i < a->hdr->unk4 + a->hdr->unk6 * 2; i++) {
            for (n = ((PtxGrp*)(u32)a->hdr->off[2])[i].n3; n > 0; n--, p += 0x14) {
                t.key = *(u16*)(p + 0xA);
                k = (t.key >> 10) & 0x1F;
                t.cell = p[1];
                if (k == 30) {
                    PtxTex_SetDummy(&t);
                    p[5] += t.dv;
                    p[9] += t.dv;
                    p[0xD] += t.dv;
                } else {
                    PtxTex_SetFromThreshold(&t, thr, tbl, g);
                }
                *(u16*)(p + 0xA) = t.clut;
                *(u16*)(p + 6) = t.uv;
                *(u16*)(p + 6) = t.uv;
                func_80033E7C((Unk33EA0*)&e->unk4, p);
                func_80033E5C((Unk33EA0*)&e->unk4, (u16*)p);
            }
            for (n = ((PtxGrp*)(u32)a->hdr->off[2])[i].n4; n > 0; n--, p += 0x18) {
                t.key = *(u16*)(p + 0xA);
                k = (t.key >> 10) & 0x1F;
                t.cell = p[1];
                if (k == 30) {
                    PtxTex_SetDummy(&t);
                    p[5] += t.dv;
                    p[9] += t.dv;
                    p[0xD] += t.dv;
                    p[0xF] += t.dv;
                } else {
                    PtxTex_SetFromThreshold(&t, thr, tbl, g);
                }
                *(u16*)(p + 0xA) = t.clut;
                *(u16*)(p + 6) = t.uv;
                func_80033E7C((Unk33EA0*)&e->unk4, p);
                func_80033E5C((Unk33EA0*)&e->unk4, (u16*)p);
            }
        }
    } else {
        if (e->unkC & 8) {
            return;
        }
        if (e->unk60[0] == NULL || e->unk60[0]->unk0 < 0) {
            return;
        }
        if (e->unk60[1] == NULL) {
            if (e->unk58[1] != -1) {
                return;
            }
        } else if (e->unk60[1]->unk0 < 0) {
            return;
        }
        for (n = 0; n < 2; n++) {
            tbl[n] = e->unk60[n];
            thr[n] = e->unk58[n];
        }
        thr[2] = -1;
        Pairs_SortDesc3(thr, (s32*)tbl);
        e->unkC |= 8;
        p = (u8*)(u32)a->hdr->off[6];
        for (i = 0; i < a->hdr->unk4 + a->hdr->unk6; i++) {
            for (n = ((PtxGrp*)(u32)a->hdr->off[2])[i].n3; n > 0; p += 0x14, n--) {
                t.key = *(u16*)(p + 0xA);
                k = (t.key >> 10) & 0x1F;
                t.cell = p[1];
                if (k == 30) {
                    PtxTex_SetDummy(&t);
                } else {
                    PtxTex_SetFromLevel(&t, thr, tbl, g);
                }
                *(u16*)(p + 0xA) = t.clut;
                *(u16*)(p + 6) = t.uv;
                if (func_80033EA0((Unk33EA0*)&e->unk4, p, (s8*)&t)) {
                    p[5] += t.dv;
                    p[9] += t.dv;
                    p[0xD] += t.dv;
                }
            }
            for (n = ((PtxGrp*)(u32)a->hdr->off[2])[i].n4; n > 0; p += 0x18, n--) {
                t.key = *(u16*)(p + 0xA);
                k = (t.key >> 10) & 0x1F;
                t.cell = p[1];
                if (k == 30) {
                    PtxTex_SetDummy(&t);
                } else {
                    PtxTex_SetFromLevel(&t, thr, tbl, g);
                }
                *(u16*)(p + 0xA) = t.clut;
                *(u16*)(p + 6) = t.uv;
                if (func_80033EA0((Unk33EA0*)&e->unk4, p, (s8*)&t)) {
                    p[5] += t.dv;
                    p[9] += t.dv;
                    p[0xD] += t.dv;
                    p[0xF] += t.dv;
                }
            }
        }
        e->unkC |= 0x20;
        a->flags |= 0x40;
    }
}

#ifdef NON_MATCHING
// Unk6160, D_800D6160 and PtxGrp are declared in ptx.c before Ptx_AssignSlots
// Unk6160, D_800D6160 і PtxGrp оголошено в ptx.c перед Ptx_AssignSlots

// Moves the palettes of resource e's textured primitives into new slots (D_800D8768) once
// (flags 4 and 8 in unkC): which == 0 — off[7] (groups of the second kind), otherwise off[6] (all groups,
// with page recalculation; at the end also clears flag 0x40)
// Checked against asm 2026-12-14: fixed — e->unkC &= ~0x40 was missing at the end of the which != 0 branch.
// Переносить палітри текстурованих примітивів ресурсу e у нові слоти (D_800D8768) один раз
// (прапорці 4 і 8 у unkC): which == 0 — off[7] (групи другого виду), інакше off[6] (усі групи,
// з перерахунком сторінки; наприкінці знімає й прапорець 0x40)
// Звірено з asm 2026-12-14: виправлено — бракувало e->unkC &= ~0x40 наприкінці гілки which != 0.
void Ptx_UploadCluts(PtxSlot* e, s32 which) {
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
        p = (u8*)(u32)e->unk4->off[7];
        for (g = e->unk4->unk4 + e->unk4->unk6; g < e->unk4->unk4 + e->unk4->unk6 * 2; g++) {
            for (n = ((PtxGrp*)(u32)e->unk4->off[2])[g].n3; n > 0; n--, p += 0x14) {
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
            for (n = ((PtxGrp*)(u32)e->unk4->off[2])[g].n4; n > 0; n--, p += 0x18) {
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
        p = (u8*)(u32)e->unk4->off[6];
        for (g = 0; g < e->unk4->unk4 + e->unk4->unk6; g++) {
            for (n = ((PtxGrp*)(u32)e->unk4->off[2])[g].n3; n > 0; n--, p += 0x14) {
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
            for (n = ((PtxGrp*)(u32)e->unk4->off[2])[g].n4; n > 0; n--, p += 0x18) {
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
        e->unkC &= ~0x40;
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/ptx", Ptx_UploadCluts);
#endif


s32 TexCache_Drop(u32 key, s32 mode, s32 arg) {
    s32 i = TexCache_Find(key, arg);
    Unk9268* t;

    if (i == -1) {
        return -1;
    }
    Ptx_DropKey(key, arg);
    t = D_800D9268;
    VramSlot_Clear(t[i].unk0, t[i].unk4, arg);
    t[i].id = -1;
    t[i].buf = NULL;
    t[i].buf2 = NULL;
    t[i].unk0 = -1;
    t[i].unk14 = -1;
    Mem_Set32(t[i].unk18, -1, sizeof(t[i].unk18));
    return 1;
}

void Ptx_BindWaiting(Unk9268* o, s32 which, s32 row);

// Stores buffer buf of resource key in table D_800D9268 of group g (the entry with this key, or a free one if there is
// none): kind 0 — one half of a buffer pair (half says which), kind 1 — a whole buffer. Once the resource is complete
// (both halves, or kind 1) and not yet in a VRAM slot (VramSlot_FindKey), uploads it into a free slot.
// 3 — this buffer is already stored or the entry is taken, 1 — done
// Записує буфер buf ресурсу key в таблицю D_800D9268 групи g (запис із цим ключем або вільний, якщо такого немає):
// kind 0 — одна половина пари буферів (half — котра), kind 1 — цілий буфер. Коли ресурс повний (обидві половини або
// kind 1) і його ще немає у VRAM-слоті (VramSlot_FindKey), завантажує його у вільний слот.
// 3 — цей буфер уже записано або запис зайнятий, 1 — готово
s32 TexCache_StoreBuf(u32 key, s32 buf, s32 kind, s32 half, s32 x, void* src, s32 g) {
    s32 i;
    s32 j;
    Unk9268* e;

    i = TexCache_Find(key, g);
    if (i == -1) {
        i = TexCache_Find(-1, g);
    } else {
        if (kind == 0) {
            if ((half == 0 && D_800D9268[i].buf != NULL) || (half == 1 && D_800D9268[i].buf2 != NULL)) {
                return 3;
            }
        }
        if (kind == 1 && D_800D9268[i].buf != NULL) {
            return 3;
        }
        if (D_800D9268[i].unk0 != -1) {
            return 3;
        }
    }
    e = &D_800D9268[i];
    if (kind == 0) {
        e->id = key;
        e->unk4 = 0;
        if (half == 0) {
            e->buf = (u8*)(u32)buf;
        } else {
            e->buf2 = (u8*)(u32)buf;
        }
        e->unk14 = x;
    } else {
        e->id = key;
        e->buf = (u8*)(u32)buf;
        e->unk4 = kind;
        e->unk14 = x;
    }
    Mem_Copy32(e->unk18, src, 0x18);
    Ptx_BindWaiting(e, kind, g);
    if ((kind == 0 && D_800D9268[i].buf != NULL && D_800D9268[i].buf2 != NULL) || kind == 1) {
        if (VramSlot_FindKey(kind, key, g) < 0) {
            j = VramSlot_FindKey(kind, -1, g);
            if (j != -1) {
                Ptx_UploadToSlot(j, i, kind, g);
            }
        }
    }
    return 1;
}

#if defined(NON_MATCHING) && !defined(NM_KEEP_HANDASM) // see vecmath.c / див. vecmath.c
// Draft written 2026-12-14 from asm (not checked for a match; GTE macros as in PtxPart_Transform).
// Twin of PtxPart_Transform for a gPtxSlots entry (e = &gPtxSlots[i].unk4, see PtxItem in Ptx_PrepareDraw): transforms
// n vertices of the part (indices data) by matrix e+0xC, but stores them nowhere; e+0x2C gets the largest depth (depth,
// initially -0x281), e+0x30 the smallest (initially 0xFFFF). Visibility: 0 — all vertices off-screen, 2 — all on
// screen, 1 — partially (the same z and x clip codes as in PtxPart_Transform). pl is not read
// 2026-12-16: the vertex offset as (*data * 8 + 4), the original adds it before reading: vt 44 -> 39 (vt shows GTE
// macros as noise); remaining: o is copied to t2 here, the clip-code temporaries use other registers
// Чернетку написано 2026-12-14 за asm (не перевірялася на збіг; GTE-макроси, як у PtxPart_Transform).
// Двійник PtxPart_Transform для запису gPtxSlots (e = &gPtxSlots[i].unk4, див. PtxItem у Ptx_PrepareDraw): переводить n
// вершин частини (індекси data) матрицею e+0xC, але нікуди не зберігає; у e+0x2C — найбільша глибина (depth, спершу
// -0x281), у e+0x30 — найменша (спершу 0xFFFF). Видимість: 0 — усі вершини поза кадром, 2 — усі в кадрі, 1 — частково
// (ті самі коди відсікання по z і x, що й у PtxPart_Transform). pl не читається
// 2026-12-16: зсув вершини як (*data * 8 + 4), оригінал додає його до читання: vt 44 -> 39 (GTE-макроси vt показує
// як шум); лишилось: o у нас копіюється в t2, тимчасові для кодів відсікання в інших регістрах
s32 PtxItem_Cull(void* o, s16* data, s32 n, s32 pl) {
    u8* e = (u8*)o;
    s32 flag;
    s32 cand = 0xFF;
    s32 cor = 0;
    s32 i;
    s32 out[3];
    s16 v[4];

    gte_SetRotMatrix(e + 0xC);
    gte_SetTransMatrix(e + 0xC);
    *(s32*)(e + 0x2C) = -0x281;
    *(s32*)(e + 0x30) = 0xFFFF;
    for (i = 0; i < n; i++, data++) {
        s16* src = (s16*)(*(u8* P32*)(*(u8* P32*)e + 0x34) + (*data * 8 + 4));
        s32 z;
        s32 x;
        s32 near;
        s32 nz;
        s32 c;

        v[0] = src[0];
        v[1] = src[1];
        v[2] = src[2];
        gte_ldv0(v);
        gte_rtv0tr();
        gte_stlvnl(out);
        gte_stflg(&flag);
        z = out[2];
        x = out[0];
        if (z < *(s32*)(e + 0x30)) {
            *(s32*)(e + 0x30) = z;
        }
        if (*(s32*)(e + 0x2C) < z) {
            *(s32*)(e + 0x2C) = z;
        }
        z <<= 4;
        x = PORT_WIDE_X(x); // widescreen: the view is wider / широкий екран: поле зору ширше
        x *= 21;
        near = (z < -0x280) << 2;
        z = ABS(z);
        c = near;
        if (z < x) {
            c = near | 2;
        }
        nz = -z;
        c |= x < nz;
        cand &= c;
        x = PORT_WIDE_X(out[0]) << 4;
        c = near;
        if (z < x) {
            c |= 2;
        }
        c |= x < nz;
        cor |= c;
    }
    if (cand != 0) {
        return 0;
    }
    if (cor == 0) {
        return 2;
    }
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/ptx", PtxItem_Cull);
#endif

#ifdef NON_MATCHING
// Draft (does not match): logic and computation order match, register allocation remains
// (`near` lands in a0 in ours, so zmin goes to a2 and n to s1). Needs gte_stflg and a prototype with u8* v
// Чернетка (не збігається): логіка й порядок обчислень збігаються, лишився розподіл регістрів
// (`near` у нас потрапляє в a0, через це zmin іде в a2, а n — у s1). Потрібні gte_stflg і прототип з u8* v

// Rotates n vertices of the part (indices data into the vertex list of header v->off[5]) by matrix v+0xC into gVertCam
// (16 bytes each); *zmin/*zmax get the smallest and largest depth, *zsum the average depth of the first four. Clip
// codes: bit 2 — nearer than the plane, bits 1/0 — outside in x (with a 21/16 margin and without it).
// 0 — all vertices off-screen, 2 — all on screen, 1 — partially
// Checked against asm 2026-12-14: logic matches.
// 2026-12-16: the vertex offset as (*data * 8 + 4), as in PtxItem_Cull: vt 56 -> 52
// Обертає n вершин частини (індекси data у списку вершин заголовка v->off[5]) матрицею v+0xC у gVertCam (по 16 байт);
// у *zmin/*zmax — найменша й найбільша глибина, у *zsum — середня глибина перших чотирьох.
// Коди відсікання: біт 2 — ближче за площину, біти 1/0 — за межами по x (з запасом 21/16 і без нього).
// 0 — усі вершини поза кадром, 2 — усі в кадрі, 1 — частково
// Звірено з asm 2026-12-14: логіка збігається.
// 2026-12-16: зсув вершини як (*data * 8 + 4), як у PtxItem_Cull: vt 56 -> 52
s32 PtxPart_Transform(Unk36614* o, s16* data, s32 n, s32* zsum, s32* zmin, s32* zmax, s32 g) { // g is not read / g не читається
    u8* v = (u8*)o; // part header: 0 — vertices, 0xC — matrix / заголовок частини: 0 — вершини, 0xC — матриця
    s32 flag;
    s32 cand = 7;
    s32 cor = 0;
    s32 i;
    s32* buf = (s32*)gVertCam;

    gte_SetRotMatrix(v + 0xC);
    gte_SetTransMatrix(v + 0xC);
    *zmin = 0xFFFFFF;
    *zmax = -0x281;
    *zsum = 0;
    for (i = 0; i < n; i++, data++) {
        s32 z;
        s32 x;
        s32 near;
        s32 nz;
        s32 c;
        s32* out = buf + i * 4;

        gte_ldv0(*(u8* P32*)(*(u8* P32*)v + 0x34) + (*data * 8 + 4));

        gte_rtv0tr();
        gte_stlvnl(out);
        gte_stflg(&flag);
        z = out[2];
        x = out[0];
        if (z < *zmin) {
            *zmin = z;
        }
        if (*zmax < z) {
            *zmax = z;
        }
        if (i < 4) {
            *zsum += z;
        }
        z <<= 4;
        x = PORT_WIDE_X(x); // widescreen: the view is wider / широкий екран: поле зору ширше
        x *= 21;
        near = (z < -0x280) << 2;
        z = ABS_BR(z);
        c = near;
        if (z < x) {
            c = near | 2;
        }
        nz = -z;
        c |= x < nz;
        cand &= c;
        x = PORT_WIDE_X(out[0]) << 4;
        c = near;
        if (z < x) {
            c |= 2;
        }
        c |= x < nz;
        cor |= c;
    }
    *zsum >>= 2;
    if (cand != 0) {
        return 0;
    }
    if (cor == 0) {
        return 2;
    }
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/ptx", PtxPart_Transform);
#endif

#ifdef NON_MATCHING
// Ptx_PrepareDraw (ptx, restored 2026-10-29 from an old draft): 36 differences. The main one: the original copies
// e->mat = view through 2 registers, in groups of 3 words, with base pointers (a2 = e + 12, v1 = view); ours uses 4
// registers with offsets. Mat* src, Mem_Copy32, memcpy did not help.
// The part of a gPtxSlots entry starting at offset 0x04, which is what PtxItem_Cull receives
// Ptx_PrepareDraw (ptx, відновлено 2026-10-29 зі старої чернетки): 36 розбіжностей. Головна: оригінал копіює
// e->mat = view через 2 регістри, групами по 3 слова, з базовими покажчиками (a2 = e + 12, v1 = view); у нас — 4
// регістри зі зміщеннями. Не допомогли Mat* src, Mem_Copy32, memcpy.
// Частина запису gPtxSlots від зміщення 0x04 — саме її отримує PtxItem_Cull
typedef struct {
    /* 0x00 */ PtxHdr* P32 hdr;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ u32 unk8;
    /* 0x0C */ Mat mat; // camera view; t — position relative to the camera / view камери; t — положення відносно камери
    /* 0x2C */ s32 depth;
} PtxItem;
// out = (m · v) >> 12 for s32 vector v and s16 matrix m (gte_asm.s, in software, without the GTE)
// out = (m · v) >> 12 для s32-вектора v і s16-матриці m (gte_asm.s, програмно, без GTE)
void func_800106DC(s32* v, s32* out, Mat* m);

// Prepares for drawing the gPtxSlots entries from list l (n places) for the camera of player pl: view matrix and
// position relative to the camera; invisible ones (PtxItem_Cull returned 0) are dropped from the list (*count — how
// many remain), and the player's entry (unk8 == unkB0) is moved to the start of the list
// Checked against asm 2026-12-14: logic matches.
// Готує до малювання записи gPtxSlots зі списку l (n місць) для камери гравця pl: матриця виду й положення відносно
// камери; невидимі (PtxItem_Cull повернула 0) викидає зі списку (*count — скільки лишилося), а запис гравця (unk8 ==
// unkB0) ставить на початок списку
// Звірено з asm 2026-12-14: логіка збігається.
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
        func_800106DC(d, r, &e->mat); // the original passes the matrix implicitly: &e->mat remains in a2 after the copy / оригінал передає матрицю неявно: у a2 лишається &e->mat після копіювання
        e->mat.t[0] = r[0];
        e->mat.t[1] = r[1];
        e->mat.t[2] = r[2];
        p = (s16*)(u32)e->hdr->off[3];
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
#else
INCLUDE_ASM("asm/nonmatchings/ptx", Ptx_PrepareDraw);
#endif

s32 PtxPart_Transform(Unk36614* o, s16* data, s32 n, s32* zsum, s32* zmin, s32* zmax, s32 g);

// For each of the n entries of p->ids (-1 — empty) computes the visibility of its parts (PtxPart_Transform) and sets
// each part's flags in unk38 through func_80036614: 0 — not visible; 1 — visible, 5 — visible and either partially
// off-screen or closer than 0x800 (average depth d1); 3 and 7 — the same two cases for entries that have off[7] and
// whose nearest depth d2 is below lim (at most four such entries); 12 is added when d1 < lim.
// lim is 0x2580, halved with two players
// Для кожного з n записів p->ids (-1 — порожній) рахує видимість його частин (PtxPart_Transform) і через
// func_80036614 ставить частині прапорці в unk38: 0 — не видно; 1 — видно, 5 — видно, але частково поза кадром або
// ближче за 0x800 (середня глибина d1); 3 і 7 — ті самі два випадки для записів, що мають off[7] і найменшу глибину
// d2, нижчу за lim (не більше чотирьох таких записів); 12 додається, коли d1 < lim.
// lim — 0x2580, для двох гравців удвічі менша
void Ptx_CalcVisibility(s32 n, Unk9B80* p, s32 g) {
    s32 cnt = 0;
    s32 lim;
    s32 i;
    u8 flag;
    Unk36614* v;
    PtxHdr* hdr;
    s32 k;
    s32 r;
    s16* data;
    s32 d1;
    s32 d2;
    s32 d3;

    lim = gGameState->numPlayers == 2 ? 0x12C0 : 0x2580;
    flag = 0;
    for (i = 0; i < n; i++) {
        if (p->ids[i] != -1) {
            v = (Unk36614*)&gPtxSlots[p->ids[i]].unk4;
            hdr = *(PtxHdr* P32*)v;
            v->unk34 = 0;
            for (k = 0; k < hdr->unk6; k++) {
                data = (s16*)(u32)hdr->off[3];
                r = PtxPart_Transform(v, &data[data[k + 1]], data[k + 2] - data[k + 1], &d1, &d2, &d3, g);
                if (k == 1) {
                    ((PtxSlot*)((u8*)v - 4))->unk40 = d1;
                }
                if (r == 0) {
                    func_80036614(v, k, 0);
                } else {
#ifdef PC_PORT
                    // the draw distance: the road surface (the detailed layer off[7], the one with the lane markings) is
                    // asked for farther and for more than four sections; PtxGrp_UpdateSlots gives it to those past the
                    // game's four when their road textures are in VRAM or fit there. Farther than the factor says (three
                    // times): the original limit is close, 300 units, when riders are seen from 7680, and the markings
                    // ended just past the nearest of them
                    // дальність промальовування: полотно дороги (детальний шар off[7], саме він із розміткою) запитуємо
                    // далі й для більш ніж чотирьох ділянок; PtxGrp_UpdateSlots дає його тим, що після чотирьох гри, коли
                    // їхні текстури дороги у VRAM або влізають туди. Далі, ніж каже множник (утричі): оригінальна межа
                    // близька, 300 одиниць, тоді як гонщиків видно із 7680, і розмітка закінчувалася одразу за
                    // найближчими з них
                    if ((*(PtxHdr* P32*)v)->off[7] != 0 &&
                        d2 < (Port_DrawDistance() > 100 ? lim * 3 * Port_DrawDistance() / 100 : lim) &&
                        (cnt < 4 || Port_DrawDistance() > 100)) {
#else
                    if ((*(PtxHdr* P32*)v)->off[7] != 0 && d2 < lim && cnt < 4) {
#endif
                        flag = 1;
                        if (r == 1 || d1 < 0x800) {
                            func_80036614(v, k, 7);
                        } else {
                            func_80036614(v, k, 3);
                        }
                    } else if (r == 1 || d1 < 0x800) {
                        func_80036614(v, k, 5);
                    } else {
                        func_80036614(v, k, 1);
                    }
                    if (d1 < lim) {
                        func_80036614(v, k, 12);
                    }
                }
                hdr = *(PtxHdr* P32*)v;
            }
            if (flag == 1) {
                cnt++;
            }
        }
        flag = 0;
    }
}

s32 D_8005B578[2];

void func_800358C0(s32 g) {
    Ptx_UpdateSectionModels(g);
    if (D_8005B568[g] > 0) {
        Ptx_PrepareDraw(&D_8005B578[g], D_8005B568[g], &D_800D9B80[g], g);
        Ptx_SortByDepth(D_8005B568[g], D_800D9B80[g].ids, g);
        Ptx_CalcVisibility(D_8005B568[g], &D_800D9B80[g], g);
    }
}

extern s32 D_8005B4D4;
extern s32 D_8005B4D8;
extern volatile s32 D_8005B588; // changes the VSync handler / змінює обробник VSync
extern u32* P32 D_8005B59C;
extern Rect16 D_8005B398;
s32 PtxGrp_UpdateSlots(s32 g);
void PrimBuf_NextFrame(s32 near, s32 far);
void func_800674D4(s32* ids, s32 n, s32 g);
void func_80069200(PtxHdr* P32* p, s32 g, s32 nr);

// Draws the ptx of player g in two passes: first the far entries, then the close ones (unk38 & 0x22222222, unk34 <
// 0x800, depth < 0x4000); each pass has its own ordering table, for the first player waits for a frame change before
// the first DrawOTag
// Малює ptx гравця g у два проходи: спершу дальні записи, потім близькі (unk38 & 0x22222222, unk34 < 0x800, depth <
// 0x4000); кожен прохід — своя таблиця впорядкування, для першого гравця перед першим DrawOTag чекає зміни кадру
void Ptx_DrawPlayer(s32 g) {
    s32 farList[12];
    s32 nearList[12];
    s32 i;
    s32 nFar;
    s32 nNear;
    s32 flipped;
    s32 first; // never read, but without it the register allocation differs (probably a leftover of debug code) / ніде не читається, але без неї розподіл регістрів інший (мабуть, залишок налагоджувального коду)
    s32 farMin;
    s32 farMax;
    s32 nearMin;
    s32 nearMax;
    PtxSlot* e;

    if (D_8005B568[g] == 0) {
        return;
    }
    PtxGrp_UpdateSlots(g);
    first = 1;
    nFar = 0;
    nNear = 0;
    flipped = 0;
    farMin = 0x4000;
    farMax = 0;
    nearMin = 0x4000;
    nearMax = 0;
    for (i = D_8005B568[g] - 1; i >= 0; i--) {
        if (D_800D9B80[g].ids[i] == -1) {
            continue;
        }
        e = &gPtxSlots[D_800D9B80[g].ids[i]];
        if (e->depth <= 0) {
            continue;
        }
        if ((e->unk38 & 0x22222222) && e->unk34 < 0x800 && e->depth < 0x4000) {
            nearList[nNear++] = D_800D9B80[g].ids[i];
            e = &gPtxSlots[D_800D9B80[g].ids[i]];
            if (e->unk34 < nearMin) {
                nearMin = e->unk34;
            }
            if (nearMax < e->depth) {
                nearMax = e->depth;
            }
        } else {
            farList[nFar++] = D_800D9B80[g].ids[i];
            e = &gPtxSlots[D_800D9B80[g].ids[i]];
            if (e->unk34 < farMin) {
                farMin = e->unk34;
            }
            if (farMax < e->depth) {
                farMax = e->depth;
            }
        }
    }
    if (nFar > 0) {
        PrimBuf_NextFrame(farMin, farMax);
        func_800674D4(farList, nFar, g);
        for (i = 0; i < nFar; i++) {
            if (first) {
                first = 0;
            }
            *(s16*)0x1F80000A = 0x800;
            *(s16*)0x1F80000C = 0x1000;
            *(s16*)0x1F800012 = 0x200;
            *(s16*)0x1F800014 = 0x300;
            *(s8*)0x1F800018 = -3;
            *(s8*)0x1F800019 = -2;
            *(s16*)0x1F800008 = 0;
            *(s16*)0x1F800010 = 0;
            *(s8*)0x1F80001A = 0;
            *(s32*)0x1F800004 = D_8005B4D4;
            *(s32*)0x1F80001C = D_8005ADFC - 2;
            *(s32*)0x1F800000 = D_8005B4D8;
            func_80069200(&gPtxSlots[farList[i]].unk4, g, D_8005B4D4);
        }
        if (g == 0 && !flipped) {
            Frame_WaitFlip();
            flipped = 1;
            if (D_8005B588 == 1) {
                D_8005B588 = 2;
                DrawOTag(D_8005B59C + 4);
            }
        }
        DrawOTag(gDisp->ot + D_8005ADFC - 1);
        StoreImage(&D_8005B398, (Unk34*)&D_800D75D0[D_8005AE00]);
    }
    if (nNear > 0) {
        PrimBuf_NextFrame(nearMin, nearMax);
        func_800674D4(nearList, nNear, g);
        for (i = 0; i < nNear; i++) {
            if (first) {
                first = 0;
            }
            *(s16*)0x1F80000A = 0x800;
            *(s16*)0x1F80000C = 0x1000;
            *(s16*)0x1F800012 = 0x200;
            *(s16*)0x1F800014 = 0x300;
            *(s8*)0x1F800018 = -3;
            *(s8*)0x1F800019 = -2;
            *(s16*)0x1F800008 = 0;
            *(s16*)0x1F800010 = 0;
            *(s8*)0x1F80001A = 0;
            *(s32*)0x1F800004 = D_8005B4D4;
            *(s32*)0x1F80001C = D_8005ADFC - 2;
            *(s32*)0x1F800000 = D_8005B4D8;
            func_80069200(&gPtxSlots[nearList[i]].unk4, g, D_8005B4D4);
        }
        if (g == 0 && !flipped) {
            Frame_WaitFlip();
            flipped = 1;
            if (D_8005B588 == 1) {
                D_8005B588 = 2;
                DrawOTag(D_8005B59C + 4);
            }
        }
        DrawOTag(gDisp->ot + D_8005ADFC - 1);
        StoreImage(&D_8005B398, (Unk34*)&D_800D75D0[D_8005AE00]);
    }
}

// Writes into dst the indices of the ready entries of row row in gPtxSlots (12 per row); returns the count
// Записує в dst індекси готових записів рядка row у gPtxSlots (по 12 у рядку); повертає кількість
s32 PtxGrp_ListReady(s32* dst, s32 row) {
    s32 n = 0;
    s32 start = row * 12;
    s32 end = start + 12;
    s32 i;

    for (i = start; i < end; i++) {
        if (gPtxSlots[i].id != -1 && gPtxSlots[i].unk8 != -1 && gPtxSlots[i].unk4 != 0
            && func_800363F0(&gPtxSlots[i])) {
            dst[n++] = i;
        }
    }
    return n;
}

#ifdef NON_MATCHING
// Ptx_UpdateSectionModels (ptx, 2026-10-29, from Ghidra): 53 structural out of 298 (was 73). Inline Ent6_Has(id, pos,
// e) — the struct as the last parameter gives slots 0x18/0x28 as in the original; the second check nested in the first,
// early return 0, the key for Ptx_FindSlot — key & 0x0FFFFFFF. Remaining: the Ent6 copy in the loop shares a slot with
// the first one (a separate 0x38 in the original), frame 0x68 with s5–s8, the "found in loop" block in the original
// right after the racer choice
// Without extern (COMMON), so that access goes via $gp, as in the original (definitions — in replay.c and data_main)
// Ptx_UpdateSectionModels (ptx, 2026-10-29, з Ghidra): 53 структурні з 298 (було 73). Inline Ent6_Has(id, pos, e) —
// структура останнім параметром дає слоти 0x18/0x28 як в оригіналі; друга перевірка вкладена в першу, ранній return 0,
// ключ для Ptx_FindSlot — key & 0x0FFFFFFF. Лишилося: копія Ent6 у циклі ділить слот із першою (в оригіналі окремий
// 0x38), кадр 0x68 з s5–s8, блок «знайдено в циклі» в оригіналі одразу після вибору гонщика
// Без extern (COMMON), щоб доступ ішов через $gp, як в оригіналі (визначення — в replay.c і data_main)
ReplayJump* P32 D_8005B508[2];
u32* P32 D_8005B518;
s32 D_8005B570; // total entries in the two lists / разом записів у двох списках
s32 D_8005B574; // count in D_800D9B68 / кількість у D_800D9B68
extern s32 D_800D9B68[6]; // keys of models not yet among the ready gPtxSlots entries / ключі моделей, яких ще нема серед готових записів gPtxSlots

#ifdef PC_PORT
u8 func_800363F0(PtxSlot* p);

// The draw distance (port's settings menu): the sections the next route sections (ReplayJump) see, ahead in the
// direction of motion, join player g's list when they are already loaded; 1.5× — one more route section, 2× — two,
// and so on. The CD streaming does not learn about them (D_800D9B68 stays as it was), so nothing extra is loaded, and
// PtxGrp_UpdateSlots draws one only if its textures are already in VRAM (gPtxPortFar marks them)
// Дальність промальовування (меню налаштувань порту): ділянки, які бачать наступні ділянки маршруту (ReplayJump)
// попереду за напрямком руху, додаються до списку гравця g, якщо вже завантажені; 1.5× — ще одна ділянка маршруту,
// 2× — дві і так далі. Потокове читання з CD про них не знає (D_800D9B68 не змінюється), тож зайвого не завантажується,
// а PtxGrp_UpdateSlots малює таку ділянку, лише коли її текстури вже у VRAM (їх позначає gPtxPortFar)
static void Ptx_PortAddFarSections(s32 g) {
    Racer* r = gRacers[g]->model->u25C.animClass - 3 < 2 ? gRacers[g]->model : gRacers[g];
    ReplayJump* first;
    ReplayJump* z;
    s32 steps = (Port_DrawDistance() - 100 + 49) / 50;
    s32 dir = r->route.dir < 0 ? -1 : 1;
    s32 j;
    s32 i;
    s32 m;
    u32 k;
    u32 key;
    s32 s;

    gPtxPortFar[g] = 0;
    if (steps <= 0 || D_8005B518 == NULL || D_8005B508[g] == NULL) {
        return;
    }
    first = (ReplayJump*)D_8005B518[D_8005B508[g]->range.id];
    for (j = 1; j <= steps; j++) {
        z = D_8005B508[g] + dir * j;
        if (z < first || z->range.id != D_8005B508[g]->range.id) {
            break;
        }
        for (i = 0; i < 6 && D_8005B568[g] < 12; i++) {
            k = z->keys[i];
            if (k == 0xFFFF) {
                break;
            }
            key = ((k & 0x8000) << 16) | ((k & 0x7C00) << 13) | (k & 0x3FF);
            s = Ptx_FindSlot(key & 0x0FFFFFFF, g);
            if (s == -1 || gPtxSlots[s].unk8 == -1 || gPtxSlots[s].unk4 == 0 || !func_800363F0(&gPtxSlots[s])) {
                continue;
            }
            for (m = 0; m < D_8005B568[g] && D_800D9B80[g].ids[m] != s; m++) {
            }
            if (m == D_8005B568[g]) {
                D_800D9B80[g].ids[D_8005B568[g]++] = s;
                gPtxPortFar[g] |= 1u << s;
            }
        }
    }
}

// Whether the road surface textures of a section (kind 0, unk50) are all in VRAM already, without loading
// Чи всі текстури полотна дороги ділянки (вид 0, unk50) вже у VRAM, без завантаження
static s32 Ptx_PortInVram0(PtxSlot* e, s32 g) {
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++) {
        if (e->unk50[i] == -1) {
            continue;
        }
        for (j = 0; j < D_8005AEE4 && e->unk50[i] != D_800D7710[g][j].key; j++) {
        }
        if (j == D_8005AEE4) {
            return 0;
        }
    }
    return 1;
}

// Whether the textures of a section are all in VRAM already (kind 1, as Ptx_EnsureInVram checks), without loading
// Чи всі текстури ділянки вже у VRAM (вид 1, як перевіряє Ptx_EnsureInVram), без завантаження
static s32 Ptx_PortInVram(PtxSlot* e, s32 g) {
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++) {
        if (e->unk58[i] == -1) {
            continue;
        }
        for (j = 0; j < D_8005AEE8 && e->unk58[i] != D_800D76D0[g][j].key; j++) {
        }
        if (j == D_8005AEE8) {
            return 0;
        }
    }
    return 1;
}

// Whether slot j of the kind's table may take another texture: it is empty, or neither a section in player g's list (also
// one that is out of sight now, unlike VramSlot_FindReusable: the camera may turn) nor section e refers to its texture
// Чи може слот j таблиці цього виду взяти іншу текстуру: він порожній, або на його текстуру не посилається ні ділянка зі
// списку гравця g (навіть невидима зараз, на відміну від VramSlot_FindReusable: камера може повернутися), ні ділянка e
static s32 Ptx_PortSlotFree(VramSlot* tbl, s32 j, PtxSlot* e, s32 kind, s32 g) {
    s32 m;
    s32* ids;
    PtxSlot* q;

    if (tbl[j].key == -1) {
        return 1;
    }
    for (m = -1; m < D_8005B568[g]; m++) {
        if (m >= 0 && D_800D9B80[g].ids[m] == -1) {
            continue;
        }
        q = m < 0 ? e : &gPtxSlots[D_800D9B80[g].ids[m]];
        ids = kind == 0 ? q->unk50 : q->unk58;
        if (tbl[j].key == ids[0] || tbl[j].key == ids[1]) {
            return 0;
        }
    }
    return 1;
}

// Empties VRAM slot k for Ptx_PortLoad, as TexCache_Evict, but only if its texture can be kept in RAM: TexCache_Evict
// drops it otherwise, and the game may still need it. 1 — the slot is empty
// Звільняє слот VRAM k для Ptx_PortLoad, як TexCache_Evict, але лише тоді, коли його текстуру можна зберегти в RAM:
// TexCache_Evict інакше викидає її, а вона ще може знадобитися грі. 1 — слот порожній
static s32 Ptx_PortEvict(VramSlot* tbl, s32 k, s32 kind, s32 g) {
    u8* P32 a;
    u8* P32 b = NULL;
    s32 c;
    s32 d;
    s32 old;

    if (tbl[k].key == -1) {
        return 1;
    }
    old = TexCache_Find(tbl[k].key, g);
    if (old == -1) {
        tbl[k].key = -1;
        return 1;
    }
    if (kind == 0 ? Blk_AllocBlockPair(&a, &b, &c, &d, g) == 0 : Blk_AllocBlock(&a, &c, g) == 0) {
        return 0;
    }
    PtxGrp_UploadClutsUsing(tbl[k].key, kind, g);
    D_800D9268[old].unk0 = -1;
    TexCache_Save(k, tbl[k].key, (Unk34*)a, (Unk34*)b, g);
    tbl[k].key = -1;
    D_800D9268[old].buf = (u8*)a;
    if (kind == 0) {
        D_800D9268[old].buf2 = (u8*)b;
        func_80030B7C(c, d);
    } else {
        func_80030C8C(c);
    }
    return 1;
}

// Puts the missing textures of section e (kind 0 — the road surface, unk50; 1 — the rest, unk58) into VRAM if they all
// wait in RAM and there are slots for all of them (Ptx_PortSlotFree). One texture a frame. 1 — all are in VRAM now
// Кладе у VRAM текстури ділянки e, яких бракує (вид 0 — полотно дороги, unk50; 1 — решта, unk58), якщо всі вони чекають
// у RAM і для всіх є слоти (Ptx_PortSlotFree). Одна текстура за кадр. 1 — усі вже у VRAM
static s32 Ptx_PortLoad(PtxSlot* e, s32 kind, s32 g) {
    VramSlot* tbl = kind == 0 ? D_800D7710[g] : D_800D76D0[g];
    s32 n = kind == 0 ? D_8005AEE4 : D_8005AEE8;
    s32* ids = kind == 0 ? e->unk50 : e->unk58;
    s32 want = -1;
    s32 missing = 0;
    s32 slot = -1;
    s32 i;
    s32 idx;

    if (sPtxPortBudget <= 0) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        if (ids[i] == -1 || VramSlot_FindKey(kind, ids[i], g) != -1 || (i == 1 && ids[1] == ids[0])) {
            continue;
        }
        idx = TexCache_Find(ids[i], g);
        if (idx == -1 || D_800D9268[idx].unk4 != kind || D_800D9268[idx].buf == NULL ||
            (kind == 0 && D_800D9268[idx].buf2 == NULL)) {
            return 0;
        }
        missing++;
        if (want == -1) {
            want = idx;
        }
    }
    if (missing == 0) {
        return 1;
    }
    for (i = 0; i < n; i++) {
        if (Ptx_PortSlotFree(tbl, i, e, kind, g)) {
            missing--;
            if (slot == -1 || (tbl[i].key == -1 && tbl[slot].key != -1)) { // an empty one is better / краще порожній
                slot = i;
            }
        }
    }
    if (missing > 0) {
        return 0;
    }
    sPtxPortBudget--;
    if (!Ptx_PortEvict(tbl, slot, kind, g)) {
        return 0;
    }
    tbl[slot].key = D_800D9268[want].id;
    Ptx_UploadToSlot(slot, want, kind, g);
    return kind == 0 ? Ptx_PortInVram0(e, g) : Ptx_PortInVram(e, g);
}
#endif

// Whether position pos of route id lies in segment e (e is passed by value)
// Чи лежить позиція pos маршруту id у відрізку e (e передається за значенням)
static inline s32 Ent6_Has(u32 id, s32 pos, Ent6 e) {
    s32 r = 0;

    if (e.id == id && e.a <= pos) {
        r = pos <= e.b;
    }
    return r;
}

// Updates the section model lists for player g: finds the route section (ReplayJump) with the racer's position (the
// current one, the neighbor in the direction of motion, or by search in table D_8005B518) and splits its keys into
// ready gPtxSlots entries (D_800D9B80[g]) and missing ones (D_800D9B68). Returns the number of ready ones
// Checked against asm 2026-12-14: logic matches.
// Оновлює списки моделей ділянки для гравця g: знаходить ділянку маршруту (ReplayJump) з позицією гонщика (поточну,
// сусідню в напрямку руху або пошуком у таблиці D_8005B518) і розкладає її ключі на готові записи gPtxSlots
// (D_800D9B80[g]) та відсутні (D_800D9B68). Повертає кількість готових
// Звірено з asm 2026-12-14: логіка збігається.
s32 Ptx_UpdateSectionModels(s32 g) {
    Racer* r;
    ReplayJump* z;
    u32 id;
    s32 pos;
    s32 i;
    s32 n;
    u32 k;
    u32 key;
    s32 s;

    if (D_8005B518 == NULL) {
        D_8005B568[g] = D_8005B578[g] = PtxGrp_ListReady(D_800D9B80[g].ids, g);
#ifdef PC_PORT
        gPtxPortFar[g] = 0; // a new list without far sections / новий список без дальніх ділянок
#endif
    }
    r = gRacers[g]->model->u25C.animClass - 3 < 2 ? gRacers[g]->model : gRacers[g];
    if ((r->route.key >> 16) == 0) {
        id = r->route.key & 0xFFFF;
        pos = ((Fixed*)&r->route.pos)->i;
        z = D_8005B508[g];
        if (z != NULL) {
            if (Ent6_Has(id, pos, z->range)) {
                goto found;
            }
            // always true (z == D_8005B508[g]), but the original rereads the global and checks again
            // завжди істинно (z == D_8005B508[g]), але оригінал перечитує глобальну й перевіряє ще раз
            if (D_8005B508[g] != NULL) {
                if (id == D_8005B508[g]->range.id) {
                    D_8005B508[g] += r->route.dir;
                }
                z = D_8005B508[g];
                if (z != NULL && Ent6_Has(id, pos, z->range)) {
                    goto found;
                }
            }
        }
        D_8005B508[g] = NULL;
        z = (ReplayJump*)D_8005B518[id];
        for (i = 0; i < 0x8C; i++, z++) {
            if (id != z->range.id) {
                break;
            }
            if (Ent6_Has(id, pos, z->range)) {
                D_8005B508[g] = z;
                break;
            }
        }
    }
found:
    if (D_8005B508[g] == NULL) {
        return 0;
    }
    for (i = 0; i < 12; i++) {
        D_800D9B80[g].ids[i] = -1;
    }
    for (i = 5; i >= 0; i--) {
        D_800D9B68[i] = -1;
    }
    D_8005B568[g] = 0;
    D_8005B570 = 0;
    D_8005B574 = 0;
    for (i = 0; i < 6; i++) {
        k = D_8005B508[g]->keys[i];
        if (k == 0xFFFF) {
            break;
        }
        key = ((k & 0x8000) << 16) | ((k & 0x7C00) << 13) | (k & 0x3FF);
        if (key != -1) {
            s = Ptx_FindSlot(key & 0x0FFFFFFF, g);
            if (s == -1 || gPtxSlots[s].unk8 == -1 || gPtxSlots[s].unk4 == 0 || !func_800363F0(&gPtxSlots[s])) {
                D_800D9B68[D_8005B574++] = key;
            } else {
                D_800D9B80[g].ids[D_8005B568[g]++] = s;
            }
        }
    }
#ifdef PC_PORT
    Ptx_PortAddFarSections(g);
#endif
    D_8005B578[g] = D_8005B568[g];
    n = D_8005B568[g];
    D_8005B570 = n + D_8005B574;
    return n;
}
#else
INCLUDE_ASM("asm/nonmatchings/ptx", Ptx_UpdateSectionModels);
#endif

u8 func_800363F0(PtxSlot* p) {
    s32 i;

    for (i = 0; i < 2; i++) {
        if (p->unk58[i] != -1 && p->unk60[i] == NULL) {
            return 0;
        }
    }
    return 1;
}

// Bubble-sorts n indices of gPtxSlots entries in list by depth (close ones — by unk40),
// skipping -1; puts D_8005AEE0 at the start
// Сортує бульбашкою n індексів записів gPtxSlots у list за depth (близькі — за unk40),
// пропускаючи -1; D_8005AEE0 ставить на початок
#ifdef NON_MATCHING
// Ptx_SortByDepth (ptx, restored 2026-10-29 from the old wip): 21 structural — the intro (registers of the gPlayers[g]
// base); permuter: alias pl = gPlayers with pl[g] gives 17; merging a with t is variable reuse, so it was not taken.
// Bubble-sorts n indices of gPtxSlots entries in list by depth (close ones — by unk40), skipping -1; puts D_8005AEE0 at
// the start
// Checked against asm 2026-12-14: logic matches.
// Ptx_SortByDepth (ptx, відновлено 2026-10-29 зі старої wip): 21 структурна — вступ (регістри бази gPlayers[g]);
// permuter: псевдонім pl = gPlayers з pl[g] дає 17; злиття a з t — повторне використання змінної, тому його не взято
// Сортує бульбашкою n індексів записів gPtxSlots у list за depth (близькі — за unk40),
// пропускаючи -1; D_8005AEE0 ставить на початок
// Звірено з asm 2026-12-14: логіка збігається.
void Ptx_SortByDepth(s32 n, s32* list, s32 g) {
    s16 v[3];
    s32 swapped;
    s32 lim;
    s32 i;
    s32 j;
    s32 a;
    s32 b;
    s32 t;
    s32 k;
    s32* q;
    PtxSlot* e;
    Player* pl = &gPlayers[g];

    v[0] = pl->rot[2][0];
    v[1] = pl->rot[2][1];
    v[2] = pl->rot[2][2];
    Vec3_DotS(((RouteAt*)pl->unk148)->node->r1, pl->rot[2]);
    swapped = 1;
    if (D_8005AEE0 != -1) {
        *list++ = D_8005AEE0;
        lim = 2;
    } else {
        lim = 1;
    }
    lim = n - lim;
    while (swapped > 0) {
        swapped = 0;
        for (i = 0; i < lim; i++) {
            if (list[i] == -1) {
                continue;
            }
            j = i + 1;
            a = gPtxSlots[list[i]].depth;
            q = &list[j];
            if (*q == -1) {
                while (j < lim) {
                    s32 x;
                    q++;
                    j++;
                    x = *q;
                    if (x != -1) {
                        break;
                    }
                }
                if (list[j] == -1) {
                    continue;
                }
            }
            k = list[j];
            e = &gPtxSlots[k];
            b = e->depth;
            if (ABS(a - b) < 0x280) {
                b = e->unk40;
                a = gPtxSlots[list[i]].unk40;
            }
            if (b < a) {
                t = list[i];
                swapped++;
                list[i] = k;
                list[j] = t;
            }
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/ptx", Ptx_SortByDepth);
#endif

void func_80036614(Unk36614* p, s32 i, u32 v) {
    p->unk34 |= v << (i * 4);
}

// Converts position at into a route position c: key, direction (taking into account
// where a is facing) and distance, clamped to the route bounds
// Переводить положення at у позицію на маршруті c: ключ, напрям (з урахуванням того,
// куди дивиться a) і відстань, обмежена межами маршруту
void RoutePos_FromAt(u8* a, RouteAt* at, RoutePos* c) {
    c->key = ((u16)at->route->hi << 16) | *(u16*)&at->route->lo;
    if (Vec3_DotS((s16*)a, at->node->r1) >= 0) {
        c->dir = (ABS(c->dir) == 5 ? 3 : 1) + (c->dir < 1);
    } else {
        c->dir = (ABS(c->dir) == 5 ? -3 : -1) - (c->dir >= 0);
    }
    c->pos = at->node->start + at->unk14;
    if (at->route->hi == 0) {
        if (at->list->unk10 == 1 && at->list->unkC == 0) {
            c->pos = c->pos < 0 ? 0 : c->pos;
            if (at->route->start != 0) {
                c->pos = at->route->len < c->pos ? at->route->len : c->pos;
            }
        }
        if (at->node->idx == 0 || at->node->idx == at->seg->count - 1) {
            if (Route_IsEndInDir(at, c->dir)) {
                c->pos = at->route->len < c->pos ? at->route->len : c->pos;
                c->pos = c->pos < 0 ? 0 : c->pos;
            }
        }
    }
}

// Projections of point pos (relative to org) onto rows r0 and r1; each output is optional
// Проєкції точки pos (відносно org) на рядки r0 і r1; кожен вихід необов'язковий
void RouteNode_Project(s32* pos, RouteNode* m, s32* a, s32* b) {
    if (a != NULL) {
        *a = Dot_RelInl(m->r0, pos, m->org);
    }
    if (b != NULL) {
        *b = Dot_RelInl(m->r1, pos, m->org);
    }
}

// Projection of pos onto r1 relative to the start (b > 0 or a == b) or the end of the plane
// Проєкція pos на r1 відносно початку (b > 0 або a == b) чи кінця площини
s32 RouteNode_ProjFromEdge(s32 a, s32 b, RouteNode* m, s32* pos) {
    s32 o[3];

    if (b > 0 || a == b) {
        o[0] = m->org[0];
        o[1] = m->org[1];
        o[2] = m->org[2];
    } else {
        Vec_AddScaledInl(m->r1, m->len, m->org, o);
    }
    return Dot_RelInl(m->r1, pos, o);
}
