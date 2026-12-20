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

s32 gNumVram0Slots;
s32 gNumVram1Slots;

s32 gPtxCount; // number of occupied gPtxSlots entries / кількість зайнятих записів gPtxSlots
s32 gPtxFirst; // entry that always goes first (-1 — none) / запис, що завжди йде першим (-1 — немає)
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
        if (id != e->key) {
            continue;
        }
        if (kind == 9) {
            e->hdr->off[7] = 0;
            e->flags &= ~0x56;
            continue;
        }
        Pools_FreeByKey(id, g);
        e->hdr = 0;
        e->key = -1;
        e->flags = 0;
        e->partFlags = 0;
        e->id = -1;
        e->ranges = 0;
        for (j = 0; j < 2; j++) {
            gPtxSlots[i].texKeys1[j] = -1;
            gPtxSlots[i].texKeys0[j] = -1;
            gPtxSlots[i].tex1[j] = NULL;
            gPtxSlots[i].tex0[j] = NULL;
        }
        gPtxCount--;
        return 1;
    }
    return 0;
}

// Removes the texture of kind 1 with key x from the cache; always 1
// Прибирає з кешу текстуру виду 1 з ключем x; завжди 1
s32 TexCache_DropKind1(u32 x, s32 arg) {
    x |= 0x80000000;
    TexCache_Drop(PACK_KEY(x), 1, arg);
    return 1;
}

// Removes the texture of kind 0 with key x from the cache; always 1
// Прибирає з кешу текстуру виду 0 з ключем x; завжди 1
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
            if (gPtxSlots[i].key == -1) {
                gPtxSlots[i].key = id;
                gPtxSlots[i].flags = 0;
                gPtxSlots[i].ranges = dataEnd;
                Ptx_InitSlot(&gPtxSlots[i], (s32*)(u32)data, 1);
                gPtxCount++;
                Res_RelocateOffsets((PtxRes*)&gPtxSlots[i].hdr, g);
                gPtxSlots[i].flags |= 1;
                if (kind == 0) {
                    gPtxSlots[i].flags |= 2;
                } else {
                    gPtxSlots[i].hdr->off[7] = 0;
                }
                gPtxSlots[i].unk44 = blkSlot;
            }
        } else {
            i = Ptx_FindSlot(key, g);
            if (i == -1) {
                goto fail; // shared return 0 with the room check: a separate label in the original / спільний return 0 з перевіркою місця: в оригіналі окрема мітка
            }
            if (gPtxSlots[i].hdr == NULL) {
                return 0;
            }
            if (gPtxSlots[i].flags & 2) {
                return 3;
            }
            Ptx_SetAux(&gPtxSlots[i].hdr, data);
            gPtxSlots[i].flags |= 2;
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

// Puts a loaded buffer of kind 1 (bit 0x8000 in the key) into the texture cache
// Кладе в кеш текстур завантажений буфер виду 1 (біт 0x8000 у ключі)
s32 TexCache_StoreKind1(s32 a, u32 x, s32 c, s32 d, s32 e) {
    x = PACK_KEY(x);
    return TexCache_StoreBuf(x | 0x8000, a, 1, 0, c, (void*)(u32)d, e);
}

// Puts a loaded buffer of kind 0 into the texture cache
// Кладе в кеш текстур завантажений буфер виду 0
s32 TexCache_StoreKind0(s32 a, u32 x, s32 flag, s32 d, s32 e, s32 f) {
    return TexCache_StoreBuf(PACK_KEY(x), a, 0, flag != 0, d, (void*)(u32)e, f);
}

s32 Ptx_EnsureInVram(PtxSlot* e, s32 kind, s32 g);
s32 TexCache_FindFreeOfKind(s32 kind, s32 g);

// Updates the slots of group g: places up to 4 entries from the list with flags 0x22222222 in table 0,
// up to 6 entries in table 1, then fills the empty slots of both tables
// Оновлює слоти групи g: до 4 записів зі списку з прапорцями 0x22222222 розміщує в таблиці 0,
// до 6 записів — у таблиці 1, далі заповнює порожні слоти обох таблиць
s32 PtxGrp_UpdateSlots(s32 g) {
    extern s32 gNumPtxDraw[2];
    s32 i;
    s32 cnt;
    s32 id;
    RouteMover* v;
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

    cnt = 0;
    // the far sections of the draw distance (Ptx_PortAddFarSections) leave the list while the game places its own
    // sections' textures, so they neither load nor hold VRAM the game needs; then those whose textures are in VRAM, or
    // fit into what is left of it, come back
    // дальні ділянки дальності промальовування (Ptx_PortAddFarSections) виходять зі списку, поки гра розміщує текстури
    // власних ділянок, тож нічого не завантажують і не тримають потрібної грі VRAM; потім повертаються ті, чиї текстури
    // вже у VRAM або влізають у те, що від неї лишилося
    for (i = 0; i < gNumPtxDraw[g]; i++) {
        id = gPtxDrawIds[g].ids[i];
        if (id != -1 && ((gPtxPortFar[g] >> id) & 1)) {
            farPos[nFar] = i;
            farId[nFar++] = id;
            gPtxDrawIds[g].ids[i] = -1;
        }
    }
    // the road surface past the game's four nearest sections (Ptx_CalcVisibility) is set aside the same way, so it
    // holds no VRAM while the four place theirs; it comes back below if its textures are there or fit
    // полотно дороги після чотирьох найближчих ділянок гри (Ptx_CalcVisibility) так само відкладаємо, щоб воно не
    // тримало VRAM, поки чотири розміщують свої текстури; нижче повертається, якщо його текстури вже там або влізають
    for (i = 0; i < gNumPtxDraw[g]; i++) {
        id = gPtxDrawIds[g].ids[i];
        if (id == -1 || !(gPtxSlots[id].partFlags & 0x22222222)) {
            continue;
        }
        if (cnt < 4) {
            cnt++;
        } else if (nRoad < 12) {
            roadId[nRoad] = id;
            roadBits[nRoad++] = gPtxSlots[id].partFlags & 0x22222222;
            gPtxSlots[id].partFlags &= 0xDDDDDDDD;
        }
    }
#endif
    i = 0;
    cnt = 0;
    // A check for an empty list whose result is not used: in the original only the first loop entry shows it
    // Перевірка на порожній список, результату якої не використано: в оригіналі її видно лише з входу в перший цикл
    if (gNumPtxDraw[g] == 0) {
        k = 0;
    }
    for (; i < gNumPtxDraw[g]; i++) {
        id = gPtxDrawIds[g].ids[i];
        v = (RouteMover*)&gPtxSlots[id].hdr;
        if (id == -1) {
            continue;
        }
        if (!(v->partFlags & 0x22222222)) {
            continue;
        }
        if (cnt < 4) {
            if (Ptx_EnsureInVram(&gPtxSlots[id], 0, g) == -1) {
                v->partFlags &= 0xDDDDDDDD;
            }
            cnt++;
        } else {
            v->partFlags &= 0xDDDDDDDD;
        }
    }
    cnt = 0;
    for (i = 0; i < gNumPtxDraw[g]; i++) {
        if (cnt < 6) {
            if (gPtxDrawIds[g].ids[i] != -1) {
                if (Ptx_EnsureInVram(&gPtxSlots[gPtxDrawIds[g].ids[i]], 1, g) == -1) {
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
            gPtxSlots[roadId[i]].partFlags |= roadBits[i];
        }
    }
    for (i = 0; i < nFar; i++) {
        id = farId[i];
        if (Ptx_PortInVram(&gPtxSlots[id], g) || Ptx_PortLoad(&gPtxSlots[id], 1, g)) {
            if ((gPtxSlots[id].partFlags & 0x22222222) && !Ptx_PortInVram0(&gPtxSlots[id], g) &&
                !Ptx_PortLoad(&gPtxSlots[id], 0, g)) {
                gPtxSlots[id].partFlags &= 0xDDDDDDDD; // its road textures are not in VRAM / текстур дороги немає у VRAM
            }
            gPtxDrawIds[g].ids[farPos[i]] = id; // from here on its textures are in use too / відтепер і її текстури використовуються
        }
    }
#endif
    return 1;
}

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
        if (!(e->partFlags & 0x22222222)) {
            return 1;
        }
        tbl = gVram0Slots[g];
        n = gNumVram0Slots;
        ids = e->texKeys0;
    } else {
        tbl = gVram1Slots[g];
        n = gNumVram1Slots;
        ids = e->texKeys1;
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
        if (idx == -1 || gTexCache[idx].buf == NULL || (kind == 0 && gTexCache[idx].buf2 == NULL)) {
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

// Unloads the entries of player pl in gTexCache (24) whose range has already been passed in the replay
// (Replay_CmpRangeFor < 0) — the counterpart of Blk_UnloadPassed
// Вивантажує записи гравця pl у gTexCache (24), діапазон яких у повторі вже пройдено (Replay_CmpRangeFor < 0) — пара
// до Blk_UnloadPassed
void TexCache_UnloadPassed(s32 pl) {
    TexCacheEnt* e = &gTexCache[pl * 24];
    s32 i;

    for (i = 0; i < 24; i++, e++) {
        if (e->id >= 0 && Replay_CmpRangeFor(e->id, e->ranges, pl) < 0) {
            if (e->kind == 0) {
                TexCache_DropKind0(UNPACK_KEY(e->id), pl);
            } else {
                TexCache_DropKind1(UNPACK_KEY(e->id), pl);
            }
        }
    }
}

// Searches the 24 entries of group g in gTexCache for a free one (unk0 == -1) with unk4 == kind (0 or 1, as
// TexCache_StoreBuf writes); index or -1
// Шукає серед 24 записів групи g у gTexCache вільний (unk0 == -1) з unk4 == kind (0 або 1, як пише TexCache_StoreBuf);
// індекс або -1
s32 TexCache_FindFreeOfKind(s32 kind, s32 g) {
    s32 i;
    TexCacheEnt* e;

    g *= 24;
    e = &gTexCache[g];
    for (i = g; i < g + 24; i++, e++) {
        if (e->kind == kind && e->vramSlot == -1) {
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
            if ((which == 0 && gPtxSlots[i].texKeys0[j] == id) || (which == 1 && gPtxSlots[i].texKeys1[j] == id)) {
                Ptx_UploadCluts(&gPtxSlots[i], which);
                break;
            }
        }
    }
}

// Assigns cache slots to the textures of all 12 sections of group g
// Призначає слоти кешу текстурам усіх 12 секцій групи g
void PtxGrp_AssignSlots(s32 a, s32 g) {
    s32 i;
    s32 end = g * 12 + 12;

    for (i = g * 12; i < end; i++) {
        Ptx_AssignSlots(&gPtxSlots[i], a, g);
    }
}

s32 gNumPtxDraw[2];
u8 PtxList_UsesKey(s32 id, s32* list, s32 n, s32 which);

// Free slot in table kind of group g: first an empty one (key == -1), then one whose key
// nobody in list gPtxDrawIds[g] references; -1 — none
// Вільний слот у таблиці kind групи g: спершу порожній (key == -1), далі той, на чий key
// ніхто зі списку gPtxDrawIds[g] не посилається; -1 — нема
s32 VramSlot_FindReusable(s32 kind, s32 g) {
    s32 n;
    VramSlot* p;
    s32 i;

    if (kind == 0) {
        n = gNumVram0Slots;
        p = gVram0Slots[g];
    } else {
        n = gNumVram1Slots;
        p = gVram1Slots[g];
    }
    for (i = 0; i < n; i++) {
        if (p[i].key == -1) {
            return i;
        }
    }
    for (i = 0; i < n; i++) {
        if (p[i].key != -1 && !PtxList_UsesKey(p[i].key, (s32*)&gPtxDrawIds[g], gNumPtxDraw[g], kind)) {
            return i;
        }
    }
    return -1;
}

// VRAM slot of player g that holds texture key, -1 — none
// Слот VRAM гравця g із текстурою key, -1 — немає
s32 VramSlot_FindKey(s32 kind, s32 key, s32 g) {
    s32 n;
    VramSlot* p;
    s32 i;

    if (kind == 0) {
        n = gNumVram0Slots;
    } else {
        n = gNumVram1Slots;
    }
    if (kind == 0) {
        p = gVram0Slots[g];
    } else {
        p = gVram1Slots[g];
    }
    for (i = 0; i < n; i++) {
        if (p[i].key == key) {
            return i;
        }
    }
    return -1;
}

// Marks VRAM slot i of player g free
// Позначає слот VRAM i гравця g вільним
void VramSlot_Clear(s32 i, s32 kind, s32 g) {
    VramSlot* p;

    if (kind == 0) {
        p = gVram0Slots[g];
    } else {
        p = gVram1Slots[g];
    }
    if (i >= 0) {
        p[i].key = -1;
    }
}

// 1 if some entry of list list[n] references id (which 0: unk50 with flags unk38, 1: unk58)
// 1, якщо якийсь запис зі списку list[n] посилається на id (which 0: unk50 з прапорцями unk38, 1: unk58)
u8 PtxList_UsesKey(s32 id, s32* list, s32 n, s32 which) {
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
                if (id == gPtxSlots[list[i]].texKeys0[j] && (gPtxSlots[list[i]].partFlags & 0x22222222)) {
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
                if (id == gPtxSlots[list[i]].texKeys1[j]) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

void TexCache_Save(s32 k, u32 key, SunPixels* buf, SunPixels* buf2, s32 g);
void TexCache_FreeSlot(s32 k, u32 key, s32 g);
s32 Blk_AllocBlockPair(u8* P32* a, u8* P32* b, s32* c, s32* d, s32 g);
s32 Blk_AllocBlock(u8* P32* buf, s32* id, s32 c);

// Frees slot k of group g of the texture cache (type 0 — gVram0Slots, 1 — gVram1Slots): saves the VRAM area
// into an allocated buffer and records it in gTexCache[slot]; if there is no buffer, unloads the texture.
// 1 — the slot is free, -1 — the texture was unloaded
// Звільняє слот k групи g кешу текстур (type 0 — gVram0Slots, 1 — gVram1Slots): зберігає область VRAM
// у виділений буфер і записує його в gTexCache[slot]; якщо буфера немає, вивантажує текстуру.
// 1 — слот вільний, -1 — текстуру вивантажено
s32 TexCache_Evict(s32 k, s32 type, s32 slot, s32 g) {
    u8* P32 a;
    u8* P32 b;
    s32 c;
    s32 d;
    s32 ok;

    if (type == 0) {
        if (gVram0Slots[g][k].key == -1) {
            return 1;
        }
        PtxGrp_UploadClutsUsing(gVram0Slots[g][k].key, 0, g);
        ok = Blk_AllocBlockPair(&a, &b, &c, &d, g);
        gTexCache[slot].vramSlot = -1;
        if (ok == 0) {
            if (gGameState->numPlayers == 2) {
                gVram0Slots[0][2].key = gVram0Slots[g][k].key;
                TexCache_FreeSlot(k, gVram0Slots[g][k].key, g);
                return -1;
            }
            Blk_OnTexEvicted(gTexCache[TexCache_Find(gVram0Slots[g][k].key, g)].block, g);
            TexCache_Drop(gVram0Slots[g][k].key, 0, g);
            return -1;
        }
        TexCache_Save(k, gVram0Slots[g][k].key, (SunPixels*)a, (SunPixels*)b, g);
        gVram0Slots[g][k].key = -1;
        gTexCache[slot].buf2 = (u8*)b;
        gTexCache[slot].buf = (u8*)a;
        BlkSlot_RestoreKeys(c, d);
        return 1;
    } else {
        if (gVram1Slots[g][k].key == -1) {
            return 1;
        }
        PtxGrp_UploadClutsUsing(gVram1Slots[g][k].key, 1, g);
        ok = Blk_AllocBlock(&a, &c, g);
        gTexCache[slot].vramSlot = -1;
        if (ok == 0) {
            if (gGameState->numPlayers == 2) {
                gVram0Slots[0][2].key = gVram1Slots[g][k].key;
                TexCache_FreeSlot(k, gVram1Slots[g][k].key, g);
                return -1;
            }
            Blk_OnTexEvicted(gTexCache[TexCache_Find(gVram1Slots[g][k].key, g)].block, g);
            TexCache_Drop(gVram1Slots[g][k].key, type, g);
            return -1;
        }
        TexCache_Save(k, gVram1Slots[g][k].key, (SunPixels*)a, NULL, g);
        gVram1Slots[g][k].key = -1;
        gTexCache[slot].buf = (u8*)a;
        BlkSlot_RestoreKey(c);
    }
    return 1;
}

s32 Blk_AllocBlockPair(u8* P32* a, u8* P32* b, s32* c, s32* d, s32 g);
s32 Blk_AllocBlock(u8* P32* buf, s32* id, s32 c);

// Frees the deferred slot gVram0Slots[0][2] (kind 0 — via Blk_AllocBlockPair, 1 — via Blk_AllocBlock): saves the
// texture into a buffer and records it in gTexCache; -1 — no entry or buffer, 1 — done
// Звільняє відкладений слот gVram0Slots[0][2] (kind 0 — через Blk_AllocBlockPair, 1 — через Blk_AllocBlock): зберігає
// текстуру в буфер і записує його в gTexCache; -1 — немає запису або буфера, 1 — готово
s32 TexCache_EvictPending(s32 kind, s32 g) {
    u8* P32 a;
    u8* P32 b;
    s32 c;
    s32 d;
    s32 slot;

    slot = TexCache_Find(gVram0Slots[0][2].key, g);
    if (slot < 0) {
        return -1;
    }
    if (kind == 0) {
        if (gVram0Slots[0][2].key == -1) {
            return 1;
        }
        if (Blk_AllocBlockPair(&a, &b, &c, &d, g) == 0) {
            return -1;
        }
        TexCache_Save(4, gVram0Slots[0][2].key, (SunPixels*)a, (SunPixels*)b, 0);
        gVram0Slots[0][2].key = -1;
        gTexCache[slot].vramSlot = -1;
        gTexCache[slot].buf2 = (u8*)b;
        gTexCache[slot].buf = (u8*)a;
        BlkSlot_RestoreKeys(c, d);
        return 1;
    } else {
        if (gVram0Slots[0][2].key == -1) {
            return 1;
        }
        if (Blk_AllocBlock(&a, &c, g) != 0) {
            TexCache_Save(4, gVram0Slots[0][2].key, (SunPixels*)a, NULL, 0);
            gVram0Slots[0][2].key = -1;
            gTexCache[slot].vramSlot = -1;
            gTexCache[slot].buf = (u8*)a;
            BlkSlot_RestoreKey(c);
        } else {
            return -1;
        }
    }
    return 1;
}

extern u32 gVramSlotIds[]; // by the number in the slot's low 5 bits — id (for kind 1 — two per word) / за номером у молодших 5 бітах слота — id (для kind 1 — по два на слово)
void TexCache_Restore(s32 k, u32 key, u32* buf, u32* buf2, s32 g);

// Moves loaded resource idx into VRAM slot slot of table kind of group g, frees the buffers
// and updates the tables; always 1
// Переносить завантажений ресурс idx у VRAM-слот slot таблиці kind групи g, звільняє буфери
// й оновлює таблиці; завжди 1
s32 Ptx_UploadToSlot(s32 slot, s32 idx, s32 kind, s32 g) {
    TexCacheEnt* e = &gTexCache[idx];

    if (e->buf != NULL) {
        if (e->buf2 != NULL && kind == 0) {
            TexCache_Restore(slot, e->id, (u32*)e->buf, (u32*)e->buf2, g);
            Blk_ReleaseByBuf(e->buf);
            Blk_ReleaseByBuf(e->buf2);
            e->buf = NULL;
            e->buf2 = NULL;
            e->vramSlot = slot;
            gVramSlotIds[(gVram0Slots[0] + slot + g * 3)->val & 0x1F] = e->id;
            (gVram0Slots[0] + slot + g * 3)->key = e->id;
            PtxGrp_AssignSlots(0, g);
        } else if (e->buf != NULL && kind == 1) {
            TexCache_Restore(slot, e->id, (u32*)e->buf, (u32*)e->buf2, g);
            Blk_ReleaseByBuf(e->buf);
            e->buf = NULL;
            e->buf2 = NULL;
            e->vramSlot = slot;
            if (slot & 1) {
                gVramSlotIds[(gVram1Slots[0] + slot)[g * 4].val & 0x1F] =
                    (gVramSlotIds[(gVram1Slots[0] + slot)[g * 4].val & 0x1F] & 0xFFFF0000) | e->id;
            } else {
                gVramSlotIds[(gVram1Slots[0] + slot)[g * 4].val & 0x1F] =
                    (u16)gVramSlotIds[(gVram1Slots[0] + slot)[g * 4].val & 0x1F] | (e->id << 16);
                (gVram1Slots[0] + slot)[g * 4].val |= 0x800;
            }
            gVram1Slots[g][slot].key = e->id;
            PtxGrp_AssignSlots(1, g);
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

// Clears the low 4 bits of the second half-word of p, if any is set
// Обнуляє молодші 4 біти другого півслова p, якщо бодай один встановлено
void PtxPrim_ClearLowUv(PtxSlotTail* unused, u16* p) {
    if (p[1] & 0xF) {
        p[1] &= 0xF0;
    }
}

// Cannot change anything: a 4-bit number is never 16 or more
// Нічого не змінює: 4-бітне число ніколи не сягає 16
void PtxPrim_ClampCell(PtxSlotTail* unused, u8* p) {
    if ((*p >> 4) >= 16) {
        *p |= 0xF0;
    }
}

// Repacks the cell number in the high bits of *p for the cache page; 1 — the stub cell 30
// Перепаковує номер клітинки у старших бітах *p під сторінку кешу; 1 — клітинка-заглушка 30
s32 PtxPrim_PackCell(PtxSlotTail* a, u8* p, s8* c) {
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
} DummyClut;

extern DummyClut gStubTex;

// Resource primitive group (0xC bytes): count of triangles and quads
// Група примітивів ресурсу (0xC байт): кількість трикутників і чотирикутників
typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ s32 n3;
    /* 0x8 */ s32 n4;
} PtxGrp;

extern TexGrid gTexLayouts[][22];

u16 GetClut(s32 x, s32 y);

// Stub palette gStubTex for texture t: offset dv, clut from and the coordinates of cell t->cell in
// the grid of group 8
// Палітра-заглушка gStubTex для текстури t: зсув dv, clut from і координати клітинки t->cell у
// сітці групи 8
static inline void PtxTex_SetDummy(PtxTex* t) {
    s32 k;

    t->dv = gStubTex.dv;
    t->clut = gStubTex.from;
    k = gGameState->numPlayers - 1;
    t->uv = GetClut(((gVramLayout[k].slot[8].page & 0xF) << 6) +
                        (gTexLayouts[k][8].x + t->cell % gTexLayouts[k][8].cols * gTexLayouts[k][8].w),
                    ((gVramLayout[k].slot[8].page & 0x10) << 4) + (gTexLayouts[k][8].y + t->cell / gTexLayouts[k][8].cols));
}

// Assigns cache slots to the textures of resource e's primitives (once, flags 4 and 8 in unkC): which == 0 — off[7]
// (groups of the second kind) by id unk50/unk68, otherwise off[6] (all groups) by unk58/unk60. Primitives of kind 30
// take stub palette gStubTex and a cell of group 8
// Призначає текстурам примітивів ресурсу e слоти кешу (один раз, прапорці 4 і 8 у unkC):
// which == 0 — off[7] (групи другого виду) за id unk50/unk68, інакше off[6] (усі групи) за unk58/unk60. Примітиви виду
// 30 беруть палітру-заглушку gStubTex і клітинку групи 8
void Ptx_AssignSlots(PtxSlot* e, s32 which, s32 g) {
    PtxTex t;
    s32 thr[4];
    TexCacheEnt* P32 tbl[4];
    PtxSlotTail* a;
    s32 k;
    u8* p;
    s32 i;
    s32 n;

    if (e->id == -1 && e->key == -1) {
        return;
    }
    a = (PtxSlotTail*)&e->hdr;
    if (!(e->flags & 0x10) && (e->flags & 3)) {
        e->flags |= 0x10;
    }
    if (which == 0) {
        if (e->flags & 4) {
            return;
        }
        if (e->tex0[0] == NULL || e->tex0[0]->vramSlot < 0) {
            return;
        }
        if (e->tex0[1] == NULL) {
            if (e->texKeys0[1] != -1) {
                return;
            }
        } else if (e->tex0[1]->vramSlot < 0) {
            return;
        }
        if (a->hdr->off[7] == 0) {
            return;
        }
        for (n = 0; n < 2; n++) {
            tbl[n] = e->tex0[n];
            thr[n] = e->texKeys0[n];
        }
        thr[2] = -1;
        Pairs_SortDesc3(thr, (s32*)tbl);
        e->flags |= 4;
        p = (u8*)(u32)a->hdr->off[7];
        for (i = a->hdr->numFixed + a->hdr->numParts; i < a->hdr->numFixed + a->hdr->numParts * 2; i++) {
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
                PtxPrim_ClampCell((PtxSlotTail*)&e->hdr, p);
                PtxPrim_ClearLowUv((PtxSlotTail*)&e->hdr, (u16*)p);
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
                PtxPrim_ClampCell((PtxSlotTail*)&e->hdr, p);
                PtxPrim_ClearLowUv((PtxSlotTail*)&e->hdr, (u16*)p);
            }
        }
    } else {
        if (e->flags & 8) {
            return;
        }
        if (e->tex1[0] == NULL || e->tex1[0]->vramSlot < 0) {
            return;
        }
        if (e->tex1[1] == NULL) {
            if (e->texKeys1[1] != -1) {
                return;
            }
        } else if (e->tex1[1]->vramSlot < 0) {
            return;
        }
        for (n = 0; n < 2; n++) {
            tbl[n] = e->tex1[n];
            thr[n] = e->texKeys1[n];
        }
        thr[2] = -1;
        Pairs_SortDesc3(thr, (s32*)tbl);
        e->flags |= 8;
        p = (u8*)(u32)a->hdr->off[6];
        for (i = 0; i < a->hdr->numFixed + a->hdr->numParts; i++) {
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
                if (PtxPrim_PackCell((PtxSlotTail*)&e->hdr, p, (s8*)&t)) {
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
                if (PtxPrim_PackCell((PtxSlotTail*)&e->hdr, p, (s8*)&t)) {
                    p[5] += t.dv;
                    p[9] += t.dv;
                    p[0xD] += t.dv;
                    p[0xF] += t.dv;
                }
            }
        }
        e->flags |= 0x20;
        a->flags |= 0x40;
    }
}

// Moves the palettes of resource e's textured primitives into new slots (gVramSlotIds) once
// (flags 4 and 8 in unkC): which == 0 — off[7] (groups of the second kind), otherwise off[6] (all groups,
// with page recalculation; at the end also clears flag 0x40)
// Переносить палітри текстурованих примітивів ресурсу e у нові слоти (gVramSlotIds) один раз
// (прапорці 4 і 8 у unkC): which == 0 — off[7] (групи другого виду), інакше off[6] (усі групи,
// з перерахунком сторінки; наприкінці знімає й прапорець 0x40)
void Ptx_UploadCluts(PtxSlot* e, s32 which) {
    u8* p;
    s32 n;
    u32 c;
    PtxItem* item;

    if (e->key == -1 || e->hdr == NULL) {
        return;
    }
    item = (PtxItem*)&e->hdr;
    if (which == 0) {
        s32 g;

        if (item->hdr->off[7] == 0 || !(e->flags & 4)) {
            return;
        }
        e->flags &= ~4;
        p = (u8*)(u32)item->hdr->off[7];
        for (g = item->hdr->numFixed + item->hdr->numParts; g < item->hdr->numFixed + item->hdr->numParts * 2; g++) {
            for (n = ((PtxGrp*)(u32)item->hdr->off[2])[g].n3; n > 0; p += 0x14, n--) {
                c = *(u16*)(p + 0xA);
                if (c != gStubTex.from) {
                    *(u16*)(p + 0xA) = gVramSlotIds[c & 0x1F];
                } else {
                    *(u16*)(p + 0xA) = gStubTex.to;
                    p[5] -= gStubTex.dv;
                    p[9] -= gStubTex.dv;
                    p[0xD] -= gStubTex.dv;
                }
            }
            for (n = ((PtxGrp*)(u32)item->hdr->off[2])[g].n4; n > 0; p += 0x18, n--) {
                c = *(u16*)(p + 0xA);
                if (c != gStubTex.from) {
                    *(u16*)(p + 0xA) = gVramSlotIds[c & 0x1F];
                } else {
                    *(u16*)(p + 0xA) = gStubTex.to;
                    p[5] -= gStubTex.dv;
                    p[9] -= gStubTex.dv;
                    p[0xD] -= gStubTex.dv;
                    p[0xF] -= gStubTex.dv;
                }
            }
        }
    } else {
        s32 g;
        u32 h;
        u32 v;

        if (item->hdr->off[6] == 0 || !(e->flags & 8)) {
            return;
        }
        e->flags &= ~8;
        p = (u8*)(u32)item->hdr->off[6];
        for (g = 0; g < item->hdr->numFixed + item->hdr->numParts; g++) {
            for (n = ((PtxGrp*)(u32)item->hdr->off[2])[g].n3; n > 0; p += 0x14, n--) {
                c = *(u16*)(p + 0xA);
                if (c != gStubTex.from) {
                    *(u16*)(p + 0xA) = gVramSlotIds[c & 0x1F] >> ((c & 0x800) >> 7);
                    c = p[0];
                    h = c >> 3;
                    if (h >= 15) {
                        v = h - 15;
                        v <<= 4;
                    } else {
                        v = c & 0xF8;
                        v <<= 1;
                    }
                    c &= 7;
                    p[0] = v | c;
                    p[5] &= 0x7F;
                    p[9] &= 0x7F;
                    p[0xD] &= 0x7F;
                } else {
                    *(u16*)(p + 0xA) = gStubTex.to;
                }
            }
            for (n = ((PtxGrp*)(u32)item->hdr->off[2])[g].n4; n > 0; p += 0x18, n--) {
                c = *(u16*)(p + 0xA);
                if (c != gStubTex.from) {
                    *(u16*)(p + 0xA) = gVramSlotIds[c & 0x1F] >> ((c & 0x800) >> 7);
                    c = p[0];
                    h = c >> 3;
                    if (h >= 15) {
                        v = h - 15;
                        v <<= 4;
                    } else {
                        v = c & 0xF8;
                        v <<= 1;
                    }
                    c &= 7;
                    p[0] = v | c;
                    p[5] &= 0x7F;
                    p[9] &= 0x7F;
                    p[0xD] &= 0x7F;
                    p[0xF] &= 0x7F;
                } else {
                    *(u16*)(p + 0xA) = gStubTex.to;
                }
            }
        }
        item->unk8 &= ~0x40;
    }
}


// Removes texture key from the cache and from the sections that use it; -1 — it was not there
// Прибирає текстуру key з кешу та із секцій, що її використовують; -1 — її там не було
s32 TexCache_Drop(u32 key, s32 mode, s32 arg) {
    s32 i = TexCache_Find(key, arg);
    TexCacheEnt* t;

    if (i == -1) {
        return -1;
    }
    Ptx_DropKey(key, arg);
    t = gTexCache;
    VramSlot_Clear(t[i].vramSlot, t[i].kind, arg);
    t[i].id = -1;
    t[i].buf = NULL;
    t[i].buf2 = NULL;
    t[i].vramSlot = -1;
    t[i].block = -1;
    Mem_Set32(t[i].ranges, -1, sizeof(t[i].ranges));
    return 1;
}

void Ptx_BindWaiting(TexCacheEnt* o, s32 which, s32 row);

// Stores buffer buf of resource key in table gTexCache of group g (the entry with this key, or a free one if there is
// none): kind 0 — one half of a buffer pair (half says which), kind 1 — a whole buffer. Once the resource is complete
// (both halves, or kind 1) and not yet in a VRAM slot (VramSlot_FindKey), uploads it into a free slot.
// 3 — this buffer is already stored or the entry is taken, 1 — done
// Записує буфер buf ресурсу key в таблицю gTexCache групи g (запис із цим ключем або вільний, якщо такого немає):
// kind 0 — одна половина пари буферів (half — котра), kind 1 — цілий буфер. Коли ресурс повний (обидві половини або
// kind 1) і його ще немає у VRAM-слоті (VramSlot_FindKey), завантажує його у вільний слот.
// 3 — цей буфер уже записано або запис зайнятий, 1 — готово
s32 TexCache_StoreBuf(u32 key, s32 buf, s32 kind, s32 half, s32 x, void* src, s32 g) {
    s32 i;
    s32 j;
    TexCacheEnt* e;

    i = TexCache_Find(key, g);
    if (i == -1) {
        i = TexCache_Find(-1, g);
    } else {
        if (kind == 0) {
            if ((half == 0 && gTexCache[i].buf != NULL) || (half == 1 && gTexCache[i].buf2 != NULL)) {
                return 3;
            }
        }
        if (kind == 1 && gTexCache[i].buf != NULL) {
            return 3;
        }
        if (gTexCache[i].vramSlot != -1) {
            return 3;
        }
    }
    e = &gTexCache[i];
    if (kind == 0) {
        e->id = key;
        e->kind = 0;
        if (half == 0) {
            e->buf = (u8*)(u32)buf;
        } else {
            e->buf2 = (u8*)(u32)buf;
        }
        e->block = x;
    } else {
        e->id = key;
        e->buf = (u8*)(u32)buf;
        e->kind = kind;
        e->block = x;
    }
    Mem_Copy32(e->ranges, src, 0x18);
    Ptx_BindWaiting(e, kind, g);
    if ((kind == 0 && gTexCache[i].buf != NULL && gTexCache[i].buf2 != NULL) || kind == 1) {
        if (VramSlot_FindKey(kind, key, g) < 0) {
            j = VramSlot_FindKey(kind, -1, g);
            if (j != -1) {
                Ptx_UploadToSlot(j, i, kind, g);
            }
        }
    }
    return 1;
}

// Twin of PtxPart_Transform for a gPtxSlots entry (o = &gPtxSlots[i].unk4, see PtxItem in Ptx_PrepareDraw): transforms
// n vertices of the part (indices data) by matrix o+0xC, but stores them nowhere; o+0x2C gets the largest depth
// (initially -0x281), o+0x30 the smallest (initially 0xFFFF). Visibility: 0 - all vertices off-screen, 2 - all on
// screen, 1 - partially (the same z and x clip codes as in PtxPart_Transform). pl is not read
// Двійник PtxPart_Transform для запису gPtxSlots (o = &gPtxSlots[i].unk4, див. PtxItem у Ptx_PrepareDraw): переводить n
// вершин частини (індекси data) матрицею o+0xC, але нікуди не зберігає; у o+0x2C — найбільша глибина (спершу -0x281), у
// o+0x30 — найменша (спершу 0xFFFF). Видимість: 0 — усі вершини поза кадром, 2 — усі в кадрі, 1 — частково (ті самі
// коди відсікання по z і x, що й у PtxPart_Transform). pl не читається
s32 PtxItem_Cull(void* o, s16* data, s32 n, s32 pl) {
    s32 flag;
    s32 cand = 0xFF;
    s32 cor = 0;
    s32 i;
    s32 out[3];
    s16 v[4];

    gte_SetRotMatrix((u8*)o + 0xC);
    gte_SetTransMatrix((u8*)o + 0xC);
    *(s32*)((u8*)o + 0x2C) = -0x281;
    *(s32*)((u8*)o + 0x30) = 0xFFFF;
    for (i = 0; i < n; i++, data++) {
        s16* src = (s16*)(*(u8* P32*)(*(u8* P32*)o + 0x34) + (*data * 8 + 4));
        s32 z;
        s32 x;
        s32 near;
        s32 nz;
        s32 c;
        s32 d;
        s32 t;

        v[0] = src[0];
        v[1] = src[1];
        v[2] = src[2];
        gte_ldv0(v);
        gte_rtv0tr();
        gte_stlvnl(out);
        gte_stflg(&flag);
        z = out[2];
        x = out[0];
        if (z < *(s32*)((u8*)o + 0x30)) {
            *(s32*)((u8*)o + 0x30) = z;
        }
        if (*(s32*)((u8*)o + 0x2C) < z) {
            *(s32*)((u8*)o + 0x2C) = z;
        }
        z <<= 4;
        x = PORT_WIDE_X(x);
        x *= 21;
        c = (z < -0x280) << 2;
        near = c;
        z = ABS(z);
        if (z < x) {
            c |= 2;
        }
        nz = -z;
        t = x < nz;
        cand &= c | t;
        x = PORT_WIDE_X(out[0]) << 4;
        d = near;
        if (z < x) {
            d |= 2;
        }
        t = x < nz;
        cor |= d | t;
    }
    if (cand != 0) {
        return 0;
    }
    if (cor == 0) {
        return 2;
    }
    return 1;
}

// Rotates n vertices of the part (indices data into the vertex list of header o->off[5]) by matrix o+0xC into gVertCam
// (16 bytes each); *zmin/*zmax get the smallest and largest depth, *zsum the average depth of the first four. Clip
// codes: bit 2 - nearer than the plane, bits 1/0 - outside in x (with a 21/16 margin and without it).
// 0 - all vertices off-screen, 2 - all on screen, 1 - partially
// Обертає n вершин частини (індекси data у списку вершин заголовка o->off[5]) матрицею o+0xC у gVertCam (по 16 байт);
// у *zmin/*zmax — найменша й найбільша глибина, у *zsum — середня глибина перших чотирьох. Коди відсікання: біт 2 —
// ближче за площину, біти 1/0 — за межами по x (із запасом 21/16 і без нього).
// 0 — усі вершини поза кадром, 2 — усі в кадрі, 1 — частково
// g is not read / g не читається
s32 PtxPart_Transform(RouteMover* o, s16* data, s32 n, s32* zsum, s32* zmin, s32* zmax, s32 g) {
    s32 flag;
    s32 cand = 7;
    s32 cor = 0;
    s32 i;
    s32* buf = (s32*)gVertCam;

    gte_SetRotMatrix((u8*)o + 0xC);
    gte_SetTransMatrix((u8*)o + 0xC);
    *zmin = 0xFFFFFF;
    *zmax = -0x281;
    *zsum = 0;
    for (i = 0; i < n; i++, data++) {
        s32 z;
        s32 x;
        s32 near;
        s32 nz;
        s32 c;
        s32 d;
        s32 t;
        s32* out = buf + i * 4;

        gte_ldv0(*(u8* P32*)(*(u8* P32*)o + 0x34) + (*data * 8 + 4));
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
        x = PORT_WIDE_X(x);
        x *= 21;
        c = (z < -0x280) << 2;
        near = c;
        z = ABS(z);
        if (z < x) {
            c |= 2;
        }
        nz = -z;
        t = x < nz;
        cand &= c | t;
        x = PORT_WIDE_X(out[0]) << 4;
        d = near;
        if (z < x) {
            d |= 2;
        }
        t = x < nz;
        cor |= d | t;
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

// out = (m · v) >> 12 for s32 vector v and s16 matrix m (gte_asm.s, in software, without the GTE)
// out = (m · v) >> 12 для s32-вектора v і s16-матриці m (gte_asm.s, програмно, без GTE)
void Mat_MulVec32(s32* v, s32* out, Mat* m);

// Prepares for drawing the gPtxSlots entries from list ids (n places) for the camera of player pl: view matrix and
// position relative to the camera; invisible ones (PtxItem_Cull returned 0) are dropped from the list (*count: how
// many remain), and the player's entry (unk8 == unkB0) is moved to the start of the list
// Готує до малювання записи gPtxSlots зі списку ids (n місць) для камери гравця pl: матриця виду й положення відносно
// камери; невидимі (PtxItem_Cull повернула 0) викидає зі списку (*count — скільки лишилося), а запис гравця (unk8 ==
// unkB0) ставить на початок списку
void Ptx_PrepareDraw(s32* count, s32 n, s32* ids, s32 pl) {
    s32 tag = gPlayers[pl].section;
    s32 first = -1;
    s32 i;
    PtxItem* e;
    s16* p;
    s32 d[3];
    s32 r[3];
    s32 v[3];
    u8 vis;

    gPtxFirst = -1;
    for (i = 0; i < n; i++) {
        if (ids[i] == -1) {
            continue;
        }
        e = (PtxItem*)&gPtxSlots[ids[i]].hdr;
        gte_CopyMatrix(&e->mat, &gCams[pl]->view);
        v[0] = e->hdr->pos[0];
        v[1] = e->hdr->pos[1];
        v[2] = e->hdr->pos[2];
        d[0] = v[0] - gCams[pl]->posK[0];
        d[1] = v[1] - gCams[pl]->posK[1];
        d[2] = v[2] - gCams[pl]->posK[2];
        Mat_MulVec32(d, r, &e->mat);
        e->mat.t[0] = r[0];
        e->mat.t[1] = r[1];
        e->mat.t[2] = r[2];
        p = (s16*)(u32)e->hdr->off[3];
        vis = PtxItem_Cull(e, p + p[0], p[1] - p[0], pl);
        if (gPtxSlots[ids[i]].key == tag) {
            if (e->depth < 0) {
                e->depth = 0x500;
            }
            gPtxFirst = ids[i];
            first = i;
        } else if (vis == 0) {
            ids[i] = -1;
            (*count)--;
        }
    }
    if (gPtxFirst != -1 && first != -1) {
        ids[first] = ids[0];
        ids[0] = gPtxFirst;
    }
}

s32 PtxPart_Transform(RouteMover* o, s16* data, s32 n, s32* zsum, s32* zmin, s32* zmax, s32 g);

// For each of the n entries of p->ids (-1 — empty) computes the visibility of its parts (PtxPart_Transform) and sets
// each part's flags in unk38 through PtxPart_AddFlags: 0 — not visible; 1 — visible, 5 — visible and either partially
// off-screen or closer than 0x800 (average depth d1); 3 and 7 — the same two cases for entries that have off[7] and
// whose nearest depth d2 is below lim (at most four such entries); 12 is added when d1 < lim.
// lim is 0x2580, halved with two players
// Для кожного з n записів p->ids (-1 — порожній) рахує видимість його частин (PtxPart_Transform) і через
// PtxPart_AddFlags ставить частині прапорці в unk38: 0 — не видно; 1 — видно, 5 — видно, але частково поза кадром або
// ближче за 0x800 (середня глибина d1); 3 і 7 — ті самі два випадки для записів, що мають off[7] і найменшу глибину
// d2, нижчу за lim (не більше чотирьох таких записів); 12 додається, коли d1 < lim.
// lim — 0x2580, для двох гравців удвічі менша
void Ptx_CalcVisibility(s32 n, PtxIdList* p, s32 g) {
    s32 cnt = 0;
    s32 lim;
    s32 i;
    u8 flag;
    RouteMover* v;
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
            v = (RouteMover*)&gPtxSlots[p->ids[i]].hdr;
            hdr = *(PtxHdr* P32*)v;
            v->partFlags = 0;
            for (k = 0; k < hdr->numParts; k++) {
                data = (s16*)(u32)hdr->off[3];
                r = PtxPart_Transform(v, &data[data[k + 1]], data[k + 2] - data[k + 1], &d1, &d2, &d3, g);
                if (k == 1) {
                    ((PtxSlot*)((u8*)v - 4))->dist = d1;
                }
                if (r == 0) {
                    PtxPart_AddFlags(v, k, 0);
                } else {
#ifdef PC_PORT
                    // the draw distance: the road surface (the detailed layer off[7], the one with the lane markings)
                    // is asked for farther and for more than four sections; PtxGrp_UpdateSlots gives it to those past
                    // the game's four when their road textures are in VRAM or fit there. Farther than the factor says
                    // (three times): the original limit is close, 300 units, when riders are seen from 7680, and the
                    // markings ended just past the nearest of them
                    // дальність промальовування: полотно дороги (детальний шар off[7], саме він із розміткою) запитуємо
                    // далі й для більш ніж чотирьох ділянок; PtxGrp_UpdateSlots дає його тим, що після чотирьох гри,
                    // коли їхні текстури дороги у VRAM або влізають туди. Далі, ніж каже множник (утричі): оригінальна
                    // межа близька, 300 одиниць, тоді як гонщиків видно із 7680, і розмітка закінчувалася одразу за
                    // найближчими з них
                    if ((*(PtxHdr* P32*)v)->off[7] != 0 &&
                        d2 < (Port_DrawDistance() > 100 ? lim * 3 * Port_DrawDistance() / 100 : lim) &&
                        (cnt < 4 || Port_DrawDistance() > 100)) {
#else
                    if ((*(PtxHdr* P32*)v)->off[7] != 0 && d2 < lim && cnt < 4) {
#endif
                        flag = 1;
                        if (r == 1 || d1 < 0x800) {
                            PtxPart_AddFlags(v, k, 7);
                        } else {
                            PtxPart_AddFlags(v, k, 3);
                        }
                    } else if (r == 1 || d1 < 0x800) {
                        PtxPart_AddFlags(v, k, 5);
                    } else {
                        PtxPart_AddFlags(v, k, 1);
                    }
                    if (d1 < lim) {
                        PtxPart_AddFlags(v, k, 12);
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

s32 gNumPtxReady[2];

// Prepares the sections of player g for drawing: transform, sort by depth, visibility
// Готує секції гравця g до малювання: перетворення, сортування за глибиною, видимість
void PtxGrp_Prepare(s32 g) {
    Ptx_UpdateSectionModels(g);
    if (gNumPtxDraw[g] > 0) {
        Ptx_PrepareDraw(&gNumPtxReady[g], gNumPtxDraw[g], gPtxDrawIds[g].ids, g);
        Ptx_SortByDepth(gNumPtxDraw[g], gPtxDrawIds[g].ids, g);
        Ptx_CalcVisibility(gNumPtxDraw[g], &gPtxDrawIds[g], g);
    }
}

extern s32 gOtNearDepth;
extern s32 gOtShift;
extern volatile s32 gFrameShown; // changes the VSync handler / змінює обробник VSync
extern u32* P32 gSkyOt;
extern Rect16 gSunStripRect;
s32 PtxGrp_UpdateSlots(s32 g);
void PrimBuf_NextFrame(s32 near, s32 far);
void ModelList_DrawWithNodes(s32* ids, s32 n, s32 g);
void Obj_DrawPartsMasked(PtxHdr* P32* p, s32 g, s32 nr);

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

    if (gNumPtxDraw[g] == 0) {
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
    for (i = gNumPtxDraw[g] - 1; i >= 0; i--) {
        if (gPtxDrawIds[g].ids[i] == -1) {
            continue;
        }
        e = &gPtxSlots[gPtxDrawIds[g].ids[i]];
        if (e->depth <= 0) {
            continue;
        }
        if ((e->partFlags & 0x22222222) && e->minZ < 0x800 && e->depth < 0x4000) {
            nearList[nNear++] = gPtxDrawIds[g].ids[i];
            e = &gPtxSlots[gPtxDrawIds[g].ids[i]];
            if (e->minZ < nearMin) {
                nearMin = e->minZ;
            }
            if (nearMax < e->depth) {
                nearMax = e->depth;
            }
        } else {
            farList[nFar++] = gPtxDrawIds[g].ids[i];
            e = &gPtxSlots[gPtxDrawIds[g].ids[i]];
            if (e->minZ < farMin) {
                farMin = e->minZ;
            }
            if (farMax < e->depth) {
                farMax = e->depth;
            }
        }
    }
    if (nFar > 0) {
        PrimBuf_NextFrame(farMin, farMax);
        ModelList_DrawWithNodes(farList, nFar, g);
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
            *(s32*)0x1F800004 = gOtNearDepth;
            *(s32*)0x1F80001C = gOtSize - 2;
            *(s32*)0x1F800000 = gOtShift;
            Obj_DrawPartsMasked(&gPtxSlots[farList[i]].hdr, g, gOtNearDepth);
        }
        if (g == 0 && !flipped) {
            Frame_WaitFlip();
            flipped = 1;
            if (gFrameShown == 1) {
                gFrameShown = 2;
                DrawOTag(gSkyOt + 4);
            }
        }
        DrawOTag(gDisp->ot + gOtSize - 1);
        StoreImage(&gSunStripRect, (SunPixels*)&gSunPixels[gPrimFrame]);
    }
    if (nNear > 0) {
        PrimBuf_NextFrame(nearMin, nearMax);
        ModelList_DrawWithNodes(nearList, nNear, g);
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
            *(s32*)0x1F800004 = gOtNearDepth;
            *(s32*)0x1F80001C = gOtSize - 2;
            *(s32*)0x1F800000 = gOtShift;
            Obj_DrawPartsMasked(&gPtxSlots[nearList[i]].hdr, g, gOtNearDepth);
        }
        if (g == 0 && !flipped) {
            Frame_WaitFlip();
            flipped = 1;
            if (gFrameShown == 1) {
                gFrameShown = 2;
                DrawOTag(gSkyOt + 4);
            }
        }
        DrawOTag(gDisp->ot + gOtSize - 1);
        StoreImage(&gSunStripRect, (SunPixels*)&gSunPixels[gPrimFrame]);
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
        if (gPtxSlots[i].id != -1 && gPtxSlots[i].key != -1 && gPtxSlots[i].hdr != 0
            && PtxSlot_HasTextures(&gPtxSlots[i])) {
            dst[n++] = i;
        }
    }
    return n;
}

// Without extern (COMMON), so that they are accessed through $gp as in the original (defined in replay.c and data_main)
// Без extern (COMMON), щоб доступ ішов через $gp, як в оригіналі (визначення - в replay.c і data_main)
ReplayJump* P32 gReplaySections[2];
u32* P32 gReplaySectionTbl;
s32 gNumPtxListed; // total entries in the two lists / разом записів у двох списках
s32 gNumPtxWanted; // count in gPtxWanted / кількість у gPtxWanted
extern s32 gPtxWanted[6]; // keys of models not yet among the ready gPtxSlots entries / ключі моделей, яких ще нема серед готових записів gPtxSlots

u8 PtxSlot_HasTextures(PtxSlot* p);

#ifdef PC_PORT
// The draw distance (port's settings menu): the sections the next route sections (ReplayJump) see, ahead in the
// direction of motion, join player g's list when they are already loaded; 1.5× — one more route section, 2× — two,
// and so on. The CD streaming does not learn about them (gPtxWanted stays as it was), so nothing extra is loaded, and
// PtxGrp_UpdateSlots draws one only if its textures are already in VRAM (gPtxPortFar marks them)
// Дальність промальовування (меню налаштувань порту): ділянки, які бачать наступні ділянки маршруту (ReplayJump)
// попереду за напрямком руху, додаються до списку гравця g, якщо вже завантажені; 1.5× — ще одна ділянка маршруту,
// 2× — дві і так далі. Потокове читання з CD про них не знає (gPtxWanted не змінюється), тож зайвого не завантажується,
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
    if (steps <= 0 || gReplaySectionTbl == NULL || gReplaySections[g] == NULL) {
        return;
    }
    first = (ReplayJump*)gReplaySectionTbl[gReplaySections[g]->range.id];
    for (j = 1; j <= steps; j++) {
        z = gReplaySections[g] + dir * j;
        if (z < first || z->range.id != gReplaySections[g]->range.id) {
            break;
        }
        for (i = 0; i < 6 && gNumPtxDraw[g] < 12; i++) {
            k = z->keys[i];
            if (k == 0xFFFF) {
                break;
            }
            key = ((k & 0x8000) << 16) | ((k & 0x7C00) << 13) | (k & 0x3FF);
            s = Ptx_FindSlot(key & 0x0FFFFFFF, g);
            if (s == -1 || gPtxSlots[s].key == -1 || gPtxSlots[s].hdr == 0 || !PtxSlot_HasTextures(&gPtxSlots[s])) {
                continue;
            }
            for (m = 0; m < gNumPtxDraw[g] && gPtxDrawIds[g].ids[m] != s; m++) {
            }
            if (m == gNumPtxDraw[g]) {
                gPtxDrawIds[g].ids[gNumPtxDraw[g]++] = s;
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
        if (e->texKeys0[i] == -1) {
            continue;
        }
        for (j = 0; j < gNumVram0Slots && e->texKeys0[i] != gVram0Slots[g][j].key; j++) {
        }
        if (j == gNumVram0Slots) {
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
        if (e->texKeys1[i] == -1) {
            continue;
        }
        for (j = 0; j < gNumVram1Slots && e->texKeys1[i] != gVram1Slots[g][j].key; j++) {
        }
        if (j == gNumVram1Slots) {
            return 0;
        }
    }
    return 1;
}

// Whether slot j of the kind's table may take another texture: it is empty, or neither a section in player g's list
// (also one that is out of sight now, unlike VramSlot_FindReusable: the camera may turn) nor section e refers to its
// texture
// Чи може слот j таблиці цього виду взяти іншу текстуру: він порожній, або на його текстуру не посилається ні ділянка
// зі списку гравця g (навіть невидима зараз, на відміну від VramSlot_FindReusable: камера може повернутися), ні ділянка
// e
static s32 Ptx_PortSlotFree(VramSlot* tbl, s32 j, PtxSlot* e, s32 kind, s32 g) {
    s32 m;
    s32* ids;
    PtxSlot* q;

    if (tbl[j].key == -1) {
        return 1;
    }
    for (m = -1; m < gNumPtxDraw[g]; m++) {
        if (m >= 0 && gPtxDrawIds[g].ids[m] == -1) {
            continue;
        }
        q = m < 0 ? e : &gPtxSlots[gPtxDrawIds[g].ids[m]];
        ids = kind == 0 ? q->texKeys0 : q->texKeys1;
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
    gTexCache[old].vramSlot = -1;
    TexCache_Save(k, tbl[k].key, (SunPixels*)a, (SunPixels*)b, g);
    tbl[k].key = -1;
    gTexCache[old].buf = (u8*)a;
    if (kind == 0) {
        gTexCache[old].buf2 = (u8*)b;
        BlkSlot_RestoreKeys(c, d);
    } else {
        BlkSlot_RestoreKey(c);
    }
    return 1;
}

// Puts the missing textures of section e (kind 0 — the road surface, unk50; 1 — the rest, unk58) into VRAM if they all
// wait in RAM and there are slots for all of them (Ptx_PortSlotFree). One texture a frame. 1 — all are in VRAM now
// Кладе у VRAM текстури ділянки e, яких бракує (вид 0 — полотно дороги, unk50; 1 — решта, unk58), якщо всі вони чекають
// у RAM і для всіх є слоти (Ptx_PortSlotFree). Одна текстура за кадр. 1 — усі вже у VRAM
static s32 Ptx_PortLoad(PtxSlot* e, s32 kind, s32 g) {
    VramSlot* tbl = kind == 0 ? gVram0Slots[g] : gVram1Slots[g];
    s32 n = kind == 0 ? gNumVram0Slots : gNumVram1Slots;
    s32* ids = kind == 0 ? e->texKeys0 : e->texKeys1;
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
        if (idx == -1 || gTexCache[idx].kind != kind || gTexCache[idx].buf == NULL ||
            (kind == 0 && gTexCache[idx].buf2 == NULL)) {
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
    tbl[slot].key = gTexCache[want].id;
    Ptx_UploadToSlot(slot, want, kind, g);
    return kind == 0 ? Ptx_PortInVram0(e, g) : Ptx_PortInVram(e, g);
}
#endif

// Whether position pos of route id lies in segment e (e is passed by value)
// Чи лежить позиція pos маршруту id у відрізку e (e передається за значенням)
static inline s32 Ent6_Has(u32 id, s32 pos, SegRange e) {
    s32 r = 0;

    if (e.id == id && e.a <= pos) {
        r = pos <= e.b;
    }
    return r;
}

// The motorcycle of racer p while the racer rides it (animation class 3 or 4), otherwise the racer
// Мотоцикл гонщика p, поки той на ньому їде (клас анімації 3 чи 4), інакше - сам гонщик
static inline Racer* Racer_MountOrSelf(Racer* p) {
    if (p->model->u25C.animClass - 3 < 2) {
        p = p->model;
        return p;
    }
    return p;
}

// Updates the section model lists for player g: finds the route section (ReplayJump) with the racer's position (the
// current one, the neighbor in the direction of motion, or by search in table gReplaySectionTbl) and splits its keys
// into ready gPtxSlots entries (gPtxDrawIds[g]) and missing ones (gPtxWanted). Returns the number of ready ones
// Оновлює списки моделей ділянки для гравця g: знаходить ділянку маршруту (ReplayJump) з позицією гонщика (поточну,
// сусідню в напрямку руху або пошуком у таблиці gReplaySectionTbl) і розкладає її ключі на готові записи gPtxSlots
// (gPtxDrawIds[g]) та відсутні (gPtxWanted). Повертає кількість готових
s32 Ptx_UpdateSectionModels(s32 g) {
    Racer* self;
    Racer* r;
    ReplayJump* z;
    u32 id;
    s32 pos;
    s32 i;
    u32 k;
    u32 key;
    s32 s;

    if (gReplaySectionTbl == NULL) {
        gNumPtxReady[g] = gNumPtxDraw[g] = PtxGrp_ListReady(gPtxDrawIds[g].ids, g);
#ifdef PC_PORT
        gPtxPortFar[g] = 0; // a new list without far sections / новий список без дальніх ділянок
#endif
    }
    self = gRacers[g];
    // A check for NULL whose result is not used: in the original only the register choice shows it
    // Перевірка на NULL, результату якої не використано: в оригіналі її видно лише з вибору регістрів
    if (self == NULL) {
        i = 0;
    }
    r = Racer_MountOrSelf(self);
    if ((r->route.key >> 16) == 0) {
        id = r->route.key & 0xFFFF;
        pos = ((Fixed*)&r->route.pos)->i;
        if (gReplaySections[g] == NULL || !Ent6_Has(id, pos, gReplaySections[g]->range)) {
            if (gReplaySections[g] != NULL) {
                if (id == gReplaySections[g]->range.id) {
                    gReplaySections[g] += r->route.dir;
                }
            }
            if (gReplaySections[g] == NULL || !Ent6_Has(id, pos, gReplaySections[g]->range)) {
                gReplaySections[g] = NULL;
                z = (ReplayJump*)gReplaySectionTbl[id];
                for (i = 0; i < 0x8C; i++, z++) {
                    if (id != z->range.id) {
                        break;
                    }
                    if (Ent6_Has(id, pos, z->range)) {
                        gReplaySections[g] = z;
                        break;
                    }
                }
            }
        }
    }
    if (gReplaySections[g] != NULL) {
        for (i = 0; i < 12; i++) {
            gPtxDrawIds[g].ids[i] = -1;
        }
        for (i = 0; i < 6; i++) {
            gPtxWanted[i] = -1;
        }
        gNumPtxDraw[g] = 0;
        gNumPtxListed = 0;
        gNumPtxWanted = 0;
        for (i = 0; i < 6; i++) {
            k = gReplaySections[g]->keys[i];
            if (k == 0xFFFF) {
                break;
            }
            key = ((k & 0x8000) << 16) | ((k & 0x7C00) << 13) | (k & 0x3FF);
            if (key != -1) {
                s = Ptx_FindSlot(key & 0x0FFFFFFF, g);
                if (s == -1 || gPtxSlots[s].key == -1 || gPtxSlots[s].hdr == 0) {
                    gPtxWanted[gNumPtxWanted++] = key;
                } else if (!PtxSlot_HasTextures(&gPtxSlots[s])) {
                    gPtxWanted[gNumPtxWanted++] = key;
                } else {
                    gPtxDrawIds[g].ids[gNumPtxDraw[g]++] = s;
                }
            }
        }
#ifdef PC_PORT
        Ptx_PortAddFarSections(g);
#endif
        gNumPtxReady[g] = gNumPtxDraw[g];
        gNumPtxListed = gNumPtxDraw[g] + gNumPtxWanted;
        return gNumPtxDraw[g];
    }
    return 0;
}

// Whether both textures the section needs are loaded
// Чи завантажено обидві текстури, потрібні секції
u8 PtxSlot_HasTextures(PtxSlot* p) {
    s32 i;

    for (i = 0; i < 2; i++) {
        if (p->texKeys1[i] != -1 && p->tex1[i] == NULL) {
            return 0;
        }
    }
    return 1;
}

// Bubble-sorts n slot numbers in list by depth for player g (-1 - empty place, skipped); if the depths differ by less
// than 0x280, compares unk40. Slot gPtxFirst (if set) is put first and does not take part in the sorting
// Сортує бульбашкою n номерів слотів у list за глибиною для гравця g (-1 — порожнє місце, пропускається); якщо глибини
// відрізняються менш ніж на 0x280, порівнює unk40. Слот gPtxFirst (якщо заданий) стає першим і в сортуванні участі не
// бере
void Ptx_SortByDepth(s32 n, s32* list, s32 g) {
    s16 v[3];
    s32 swapped;
    Player* pl = gPlayers;
    s16* fw = pl->rot[2];
    s32 skip;
    s32 i;
    s32 j;
    s32 a;
    s32 b;
    s32 t;

    v[0] = pl[g].rot[2][0];
    v[1] = pl[g].rot[2][1];
    v[2] = pl[g].rot[2][2];
    Vec3_DotS(((RouteAt*)pl[g].at)->node->r1, fw + g * (sizeof(Player) / sizeof(s16)));
    swapped = 1;
    if (gPtxFirst != -1) {
        s32* p = list++;

        *p = gPtxFirst;
        skip = 2;
    } else {
        skip = 1;
    }
    while (swapped > 0) {
        swapped = 0;
        for (i = 0; i < n - skip; i++) {
            if (list[i] == -1) {
                continue;
            }
            j = i + 1;
            a = gPtxSlots[list[i]].depth;
            while (list[j] == -1 && j < n - skip) {
                j++;
            }
            if (list[j] == -1) {
                continue;
            }
            b = gPtxSlots[list[j]].depth;
            if (ABS(a - b) < 0x280) {
                b = gPtxSlots[list[j]].dist;
                a = gPtxSlots[list[i]].dist;
            }
            if (b < a) {
                t = list[i];
                swapped++;
                list[i] = list[j];
                list[j] = t;
            }
        }
    }
}

// Adds visibility flags v to part i (4 bits per part)
// Додає прапорці видимості v частині i (по 4 біти на частину)
void PtxPart_AddFlags(RouteMover* p, s32 i, u32 v) {
    p->partFlags |= v << (i * 4);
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
    c->pos = at->node->start + at->along;
    if (at->route->hi == 0) {
        if (at->list->keyType == 1 && at->list->isFork == 0) {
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

#ifdef PC_PORT
// How bright the road is under a point of the world. The Gouraud faces of the track carry a baked light level per
// corner (the number of a colour in the scene palette), and the shade of trees, bridges and buildings is in it
// Наскільки світла дорога під точкою світу. Гуро-грані траси мають записаний рівень світла в кожному куті (номер
// кольору в палітрі сцени), і саме в ньому — тінь дерев, мостів і будинків
typedef struct {
    s16 x, y, z;
    u8 light;
    u8 pad;
} RoadVtx;

typedef struct {
    s32 first;
    s32 numTris;
    s32 numQuads;
} RoadFaceGroup;

#define ROAD_SLOTS 24
#define ROAD_PARTS 8 // unk38 has 4 bits for each / unk38 має по 4 біти на кожну
#define ROAD_REACH 0x200 // a face farther above or below the point is another road / грань, вища чи нижча від точки понад це, — інша дорога

// What is known of a loaded section: bounds of its faces by part and kind (0 — Gouraud, 1 — road strips), relative to
// the section, and how many corners of the road have each light level (by 4)
// Що відомо про завантажену ділянку: межі граней за частиною й видом (0 — гуро, 1 — смуги дороги) відносно ділянки та
// скільки кутів дороги мають кожен рівень світла (по 4)
static struct {
    PtxHdr* hdr;
    s32 id;
    struct {
        s16 x0, x1, z0, z1;
    } box[ROAD_PARTS][2];
    u16 hist[64];
} sRoad[ROAD_SLOTS];
static float sRoadLit; // level of the road in full light / рівень дороги на повному світлі

typedef struct {
    const u32* w;
    s32 tris; // of 5 words / по 5 слів
    s32 quads; // of 6 words / по 6 слів
} RoadFaces;

// Faces of the road surface (kind 0) or of its lane markings (1) in a part of a section
// Грані полотна дороги (kind 0) або її розмітки (1) у частині секції
static RoadFaces Road_Faces(PtxHdr* hdr, s32 part, s32 kind) {
    const RoadFaceGroup* g = (const RoadFaceGroup*)(u32)hdr->off[2] + hdr->numFixed + part + hdr->numParts * (1 + kind);
    RoadFaces f;

    f.w = (const u32*)((const u8*)(u32)hdr->off[7] + g->first);
    f.tris = kind ? 0 : g->numTris; // the strips are quads only / смуги — лише чотирикутники
    f.quads = g->numQuads;
    return f;
}

// Next face of f: numbers of its corners (3 or 4, *n) / Наступна грань f: номери її кутів (3 або 4, *n)
static const u16* Road_NextFace(RoadFaces* f, s32* n) {
    const u32* w = f->w;

    if (f->tris > 0) {
        f->tris--;
        f->w += 5;
        *n = 3;
        return (const u16*)w + 7;
    }
    if (f->quads > 0) {
        f->quads--;
        f->w += 6;
        *n = 4;
        return (const u16*)w + 8;
    }
    return NULL;
}

// Light of triangle abc at (x, z), *y — its height there; 0 if the point is outside
// Світло трикутника abc у точці (x, z), *y — його висота там; 0, якщо точка зовні
static s32 Road_TriLight(const RoadVtx* a, const RoadVtx* b, const RoadVtx* c, s32 x, s32 z, float* light, float* y) {
    const float bx = b->x - a->x, bz = b->z - a->z, cx = c->x - a->x, cz = c->z - a->z;
    const float px = x - a->x, pz = z - a->z;
    const float d = bx * cz - cx * bz;
    float u, v;

    if (d == 0.0f) {
        return 0;
    }
    u = (px * cz - cx * pz) / d;
    v = (bx * pz - px * bz) / d;
    if (u < -0.001f || v < -0.001f || u + v > 1.002f) {
        return 0;
    }
    *light = a->light + u * ((s32)b->light - a->light) + v * ((s32)c->light - a->light);
    *y = a->y + u * (b->y - a->y) + v * (c->y - a->y);
    return 1;
}

// Fills sRoad[s] for the section just loaded / Заповнює sRoad[s] для щойно завантаженої ділянки
static void Road_Scan(s32 s, PtxHdr* hdr, const RoadVtx* vtx) {
    s32 k, kind, i, n;

    sRoad[s].hdr = hdr;
    sRoad[s].id = gPtxSlots[s].id;
    memset(sRoad[s].hist, 0, sizeof(sRoad[s].hist));
    for (k = 0; k < ROAD_PARTS; k++) {
        for (kind = 0; kind < 2; kind++) {
            s16 x0 = 0x7FFF, x1 = -0x8000, z0 = 0x7FFF, z1 = -0x8000;

            if (k < hdr->numParts) {
                RoadFaces f = Road_Faces(hdr, k, kind);
                const u16* v;

                while ((v = Road_NextFace(&f, &n)) != NULL) {
                    for (i = 0; i < n; i++) {
                        const RoadVtx* p = &vtx[v[i]];

                        x0 = p->x < x0 ? p->x : x0;
                        x1 = p->x > x1 ? p->x : x1;
                        z0 = p->z < z0 ? p->z : z0;
                        z1 = p->z > z1 ? p->z : z1;
                        if (kind == 1) {
                            sRoad[s].hist[p->light >> 2]++;
                        }
                    }
                }
            }
            sRoad[s].box[k][kind].x0 = x0;
            sRoad[s].box[k][kind].x1 = x1;
            sRoad[s].box[k][kind].z0 = z0;
            sRoad[s].box[k][kind].z1 = z1;
        }
    }
}

// Level of full light: four fifths of the road corners in all the loaded sections are not brighter
// Рівень повного світла: чотири п'ятих кутів дороги в усіх завантажених ділянках не світліші за нього
static void Road_FindLit(void) {
    s32 total = 0;
    s32 sum = 0;
    s32 k, i;

    for (k = 0; k < ROAD_SLOTS; k++) {
        for (i = 0; sRoad[k].hdr != NULL && i < 64; i++) {
            total += sRoad[k].hist[i];
        }
    }
    if (total == 0) {
        return;
    }
    for (i = 0; i < 64; i++) {
        for (k = 0; k < ROAD_SLOTS; k++) {
            sum += sRoad[k].hdr != NULL ? sRoad[k].hist[i] : 0;
        }
        if (sum * 5 >= total * 4) {
            break;
        }
    }
    sRoadLit = i * 4 + 2;
}

// Forgets all sections: another course can get the same addresses and numbers (Ptx_ResetAll)
// Забуває всі ділянки: інша траса може отримати ті самі адреси й номери (Ptx_ResetAll)
void Port_RoadReset(void) {
    memset(sRoad, 0, sizeof(sRoad));
    sRoadLit = 0.0f;
}

// Brings sRoad in line with the sections loaded now / Узгоджує sRoad із ділянками, завантаженими зараз
static void Road_Update(void) {
    s32 changed = 0;
    s32 s;

    for (s = 0; s < ROAD_SLOTS; s++) {
        PtxSlot* e = &gPtxSlots[s];
        PtxHdr* hdr = e->hdr;

        if (e->id == -1 || e->key == -1 || hdr == NULL || !PtxSlot_HasTextures(e) || hdr->off[7] == 0) {
            changed |= sRoad[s].hdr != NULL;
            sRoad[s].hdr = NULL;
        } else if (sRoad[s].hdr != hdr || sRoad[s].id != e->id) {
            Road_Scan(s, hdr, (const RoadVtx*)((u8*)(u32)hdr->off[5] + 4));
            changed = 1;
        }
    }
    if (changed) {
        Road_FindLit();
    }
}

// Light of the road under point pos (world, 16.16): 1 — full, 0 — black; -1 — no road there. Of several faces (a bridge
// over the road) takes the one nearest in height
// Світло дороги під точкою pos (світ, 16.16): 1 — повне, 0 — чорно; -1 — дороги там немає. З кількох граней (міст над
// дорогою) бере найближчу за висотою
float Port_RoadLight(const s32* pos) {
    float best = ROAD_REACH;
    float res = -1.0f;
    s32 s, k, kind, n;

    Road_Update();
    for (s = 0; s < ROAD_SLOTS; s++) {
        PtxHdr* hdr = sRoad[s].hdr;
        const RoadVtx* vtx;
        s32 x, y, z;

        if (hdr == NULL) {
            continue;
        }
        vtx = (const RoadVtx*)((u8*)(u32)hdr->off[5] + 4);
        x = (pos[0] >> 10) - hdr->pos[0];
        y = (pos[1] >> 10) - hdr->pos[1];
        z = (pos[2] >> 10) - hdr->pos[2];
        for (k = 0; k < hdr->numParts && k < ROAD_PARTS; k++) {
            for (kind = 0; kind < 2; kind++) {
                RoadFaces f;
                const u16* v;

                if (x < sRoad[s].box[k][kind].x0 || x > sRoad[s].box[k][kind].x1 || z < sRoad[s].box[k][kind].z0 ||
                    z > sRoad[s].box[k][kind].z1) {
                    continue;
                }
                f = Road_Faces(hdr, k, kind);
                while ((v = Road_NextFace(&f, &n)) != NULL) {
                    const RoadVtx* a = &vtx[v[0]];
                    const RoadVtx* b = &vtx[v[1]];
                    const RoadVtx* c = &vtx[v[2]];
                    const RoadVtx* d = &vtx[v[n - 1]];
                    float light, h;

                    if ((a->x < x && b->x < x && c->x < x && d->x < x) || (a->x > x && b->x > x && c->x > x && d->x > x) ||
                        (a->z < z && b->z < z && c->z < z && d->z < z) || (a->z > z && b->z > z && c->z > z && d->z > z)) {
                        continue;
                    }
                    if (!Road_TriLight(a, b, c, x, z, &light, &h) &&
                        (n == 3 || (!Road_TriLight(b, c, d, x, z, &light, &h) &&
                                    !Road_TriLight(a, c, d, x, z, &light, &h)))) {
                        continue;
                    }
                    h = h > y ? h - y : y - h;
                    if (h < best) {
                        best = h;
                        res = light;
                    }
                }
            }
        }
    }
    if (res < 0.0f || sRoadLit <= 0.0f) {
        return -1.0f;
    }
    return res < sRoadLit ? res / sRoadLit : 1.0f;
}

#endif // PC_PORT
