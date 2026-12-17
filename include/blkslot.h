#ifndef BLKSLOT_H
#define BLKSLOT_H

// Track block slots: loading, the new-block queue and unloading by route position (sae.c)
// Слоти блоків траси: завантаження, черга нових блоків і вивантаження за позицією на маршруті (sae.c)
#include "common.h"
#include "game.h"
#include "main.h"
#include "strmdata.h"

void Blk_ProcessNew(void);

void Blk_ReleaseIdx(s32);

s32 Blk_CountFree(s32);

void Blk_UnloadPassed(s32);

void Blk_ReleaseNoCS(s32);

// Slot block header: type and id in the first word, at 0x1C — side and request in the replay queue
// Заголовок блоку слота: тип і id у першому слові, у 0x1C — бік і запит у черзі replay
typedef struct {
    /* 0x00 */ u32 id : 28;
    /* 0x00 */ u32 kind : 4;
    /* 0x04 */ Ent6 ent[4];
    /* 0x1C */ u32 side : 1;
    /* 0x1C */ u32 req : 31;
} BlkHdr;

// Position range on route `id`: [lo, hi) (26.6); a slot block stores up to 4 of these at the end of its data
// (BlkSlot.unk18), end — id -1
// Діапазон позицій на маршруті з номером id: [lo, hi) (26.6); блок слота зберігає до 4 таких у кінці даних
// (BlkSlot.unk18), кінець — id -1
typedef struct {
    /* 0x0 */ s32 id;
    /* 0x4 */ s32 lo;
    /* 0x8 */ s32 hi;
} RouteRange;

typedef struct {
    /* 0x00 */ s32 flags; // bit 0 — active, 0x8/0x10 — type, 0x20 — relocated, bits 12..15 — reference count / біт 0 — активний, 0x8/0x10 — тип, 0x20 — переставлено, біти 12..15 — лічильник посилань
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 cur;
    /* 0x0C */ u8* P32 base;
    /* 0x10 */ u8* P32 buf;
    /* 0x14 */ BlkHdr* P32 src;
    /* 0x18 */ u8* P32 unk18; // end of block data / кінець даних блоку
    /* 0x1C */ s32 dist; // distance to the route range (written by Blk_UpdateRouteDist) / відстань до діапазону маршруту (пише Blk_UpdateRouteDist)
    /* 0x20 */ s32 unk20; // read request argument / аргумент запиту читання
} BlkSlot;

typedef struct {
    /* 0x000 */ s32 cnt2; // slot counters by state (see Blk_MoveState) / лічильники слотів за станом (див. Blk_MoveState)
    /* 0x004 */ s32 unk4; // block counter / лічильник блоків
    /* 0x008 */ s32 unk8;
    /* 0x00C */ s32 cnt3;
    /* 0x010 */ s32 unk10;
    /* 0x014 */ s32 unk14;
    /* 0x018 */ s32 unk18;
    /* 0x01C */ s32 unk1C;
    /* 0x020 */ s32 nPassed; // Blk_UnloadPassed totals: blocks behind, inside and ahead of the range / підсумки Blk_UnloadPassed: блоків позаду, усередині й попереду діапазону
    /* 0x024 */ s32 nCur;
    /* 0x028 */ s32 nAhead;
    /* 0x02C */ BlkSlot ent[64];
    /* 0x92C */ s32 qWrite; // ring queue of new blocks: write index / кільцева черга нових блоків: індекс запису
    /* 0x930 */ s32 qRead; // read index / індекс читання
    /* 0x934 */ s32 qCount;
    /* 0x938 */ BlkSlot* P32 queue[64];
    /* 0xA38 */ u8* P32 unkA38; // load buffer (func_80030810) / буфер завантаження (func_80030810)
    /* 0xA3C */ s32 unkA3C;
    /* 0xA40 */ struct {
        u32 first;
        u32 last;
    } range[3]; // slot ranges: [0], [1] — players', [2] — shared / діапазони слотів: [0], [1] — гравців, [2] — спільний
    /* 0xA58 */ s32 numSlots; // number of slots (0x20 by default) / кількість слотів (0x20 типово)
    /* 0xA5C */ s32 reserve; // how many free slots to keep without force / скільки вільних слотів лишати без force
} BlkTbl;

extern BlkTbl* P32 gBlkTbl;

extern s32 gBlkInCS;

void Blk_Release(BlkSlot* e);
void Blk_UnloadBlock(BlkSlot* e, s32 arg);

void func_800322D0(s32, s32);

void Mem_Swap32(u8* a, u8* b);

s32 func_800320CC(s32 i);

void Blk_MoveState(s32, s32);

s32 func_80030810(u8* P32* buf, s32* size);
s32 Blk_IsFree(s32 i, s32 unused);
void func_80030B7C(s32 i, s32 j);
void func_80030C8C(s32 i);
void func_80030CB8(s32 x, s32 g);
void Blk_UpdateRouteDist(s32 id, BlkSlot* e, s32 g); // distance to the route id range in slot e (NULL — all slots of player g) / відстань до діапазону маршруту id у слоті e (NULL — усі слоти гравця g)
void Blk_ReleaseByBuf(u8* buf);
void Blk_Activate(BlkSlot* e, s32 f);
void Blk_ResetBuf(BlkSlot* e);
void Blk_SwapTail(BlkSlot* e);
s32 func_80031BC8(u32* p, s32 x);
void func_800320AC(void);

extern char D_80010D2C[]; // "New Block List Full\n"

void Blk_ParseHeader(BlkSlot* e);
void Blk_QueuePush(BlkSlot* e);
BlkSlot* Blk_QueuePop(void);

s32 Blk_Alloc(BlkSlot* P32* out, u32 n, s32 kind, s32 dup, s32 arg);

#endif // BLKSLOT_H
