#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "replay.h"
#include "gamestate.h"

s32 gBlkCountRequest; // request for Blk_CountStub / запит на Blk_CountStub
s32 Blk_FindSameSrc(BlkSlot* e, s32 pl);
void Blk_JoinPairBufs(BlkSlot* e, s32 pl);
void Blk_InstallBlock(BlkSlot* e, s32 a);

// Processes the queue of new blocks: a block whose source already occupies another slot of the same player
// is handed to that slot; the rest are started by kind (1, 2) or marked ready; then starts
// the ready slots
// Обробляє чергу нових блоків: блок, джерело якого вже займає інший слот того самого гравця,
// передає тому слоту; решту запускає за видом (1, 2) або позначає готовими; далі запускає
// готові слоти
void Blk_ProcessNew(void) {
    BlkSlot* left[64];
    s32 n = 0;
    BlkSlot* e;
    s32 j;
    s32 pl;
    u32 id;
    s32 arg;
    s32 i;

    while ((e = Blk_QueuePop()) != NULL) {
        j = Blk_FindSameSrc(e, ((u8*)&e->arg)[2]);
        if (j < 0) {
            left[n] = e;
            n++;
            continue;
        }
        id = e->src->req;
        arg = e->arg;
        Blk_Release(e);
        e = &gBlkTbl->ent[j];
        e->src->req = Replay_PassRequest(id, e->src->ent, arg);
        e->arg = arg;
    }
    for (i = 0; i < n; i++) {
        e = left[i];
        if (e->flags & 0x20) {
            continue;
        }
        pl = ((u8*)&e->arg)[2];
        switch (e->src->kind) {
            case 1:
                Blk_JoinPairBufs(e, pl);
                break;
            case 2:
                ((void (*)(BlkSlot*, s32))Blk_SwapTail)(e, pl);
                break;
            default:
                e->flags |= 0x20;
                break;
        }
    }
    for (i = 0, e = gBlkTbl->ent; i < gBlkTbl->numSlots; i++, e++) {
        pl = ((u8*)&e->arg)[2];
        if ((e->flags & 0x22) == 0x20) {
            Blk_InstallBlock(e, pl);
        }
    }
    Blk_CountInState(5);
    if (gBlkCountRequest) {
        gBlkCountRequest = 0;
        Blk_CountStub();
    }
}

// The whole block buffer as scratch memory: address and size. 0 — there is no buffer
// Увесь буфер блоків як тимчасова пам'ять: адреса й розмір. 0 — буфера немає
s32 Blk_GetScratchBuf(u8* P32* a, s32* b) {
    if (gBlkTbl->bufsReady == 0 || gBlkTbl->bufs == 0) {
        return 0;
    }
    *a = gBlkTbl->bufs;
    *b = gBlkTbl->numSlots << 14;
    return 1;
}

// Whether block i is free
// Чи вільний блок i
s32 Blk_IsFree(s32 i, s32 unused) {
    BlkSlot* e = &gBlkTbl->ent[i];

    return (e->flags ^ 1) & 1;
}

void Blk_ParseHeader(BlkSlot* e);
void Blk_ResetBuf(BlkSlot* e);
void Blk_QueuePush(BlkSlot* e);

// Read callback: slot i received data of kind what (0x10 — header, 8 — buffer)
// Колбек читання: слот i отримав дані виду what (0x10 — заголовок, 8 — буфер)
void Blk_ReadCb(s32 i, s32 what, s32 arg) {
    BlkSlot* e = &gBlkTbl->ent[i];

    if ((e->flags & 9) == 9) {
        printf("SAE: Warning! Audio Dbl Buf overflow in DM\n");
    }
    e->flags = (e->flags | 1) & ~4;
    Blk_MoveState(2, 1);
    if (e->flags & 0x10) {
        gBlkTbl->numReady++;
        gBlkTbl->numKind10--;
    } else if (e->flags & 8) {
        gBlkTbl->numReading++;
        gBlkTbl->numKind8--;
    }
    e->flags |= what;
    e->arg = arg;
    switch (what) {
        case 0x10:
            Blk_ParseHeader(e);
            Blk_QueuePush(e);
            break;
        case 8:
            e->flags |= 0x20;
            Blk_ResetBuf(e);
            Blk_InstallBlock(e, 0);
            break;
    }
}

s32 Blk_GrabPlayer(BlkSlot* P32* out, s32 n, s32 force, s32 g);

// Grabs a pair of slots of player g for a two-part block of kind 1: the headers of both lie in the tail of the second
// slot's buffer (offsets 0x3F60 and 0x3FE0); a/b get the buffers, c/d the ids. Without a pair returns 0
// Захоплює пару слотів гравця g під двочастинний блок виду 1: заголовки обох лежать у хвості буфера другого слота
// (зсуви 0x3F60 і 0x3FE0); у a/b — буфери, у c/d — id. Без пари повертає 0
s32 Blk_AllocBlockPair(u8* P32* a, u8* P32* b, s32* c, s32* d, s32 g) {
    BlkSlot* P32 e[2];
    s32 r = 0;
    s32 n;

    n = Blk_GrabPlayer(e, 2, 1, g);
    if (n == 2) {
        e[0]->flags = 0x33;
        e[0]->buf = e[0]->base;
        e[1]->flags = 0x33;
        e[1]->buf = e[1]->base;
        e[0]->src = (BlkHdr*)(e[1]->base + 0x3F60);
        e[1]->src = (BlkHdr*)(e[1]->base + 0x3FE0);
        *a = e[0]->buf;
        *b = e[1]->buf;
        *c = e[0]->idx;
        *d = e[1]->idx;
        Blk_MoveStateSafe(3, 1);
        Blk_MoveStateSafe(3, 1);
        gBlkTbl->numReady += 2;
        r = 1;
    } else {
        if (n == 1) {
            e[0]->flags = 0;
            Blk_MoveStateSafe(3, 0);
        }
        *a = NULL;
        *b = NULL;
        *c = -1;
        *d = -1;
    }
    return r;
}

// Restores the keys of slots i and j from their headers
// Відновлює ключі слотів i та j з їхніх заголовків
void BlkSlot_RestoreKeys(s32 i, s32 j) {
    gBlkTbl->ent[i].cur = *(s32*)gBlkTbl->ent[i].src;
    gBlkTbl->ent[j].cur = *(s32*)gBlkTbl->ent[j].src;
}

// Takes a new block for a sound: *buf — its memory, *id — its number; 0 if there are no free ones
// Бере новий блок під звук: *buf — його пам'ять, *id — номер; 0, якщо вільних немає
s32 Blk_AllocBlock(u8* P32* buf, s32* id, s32 c) {
    BlkSlot* P32 e;
    s32 r = Blk_GrabPlayer(&e, 1, 1, c);

    if (r != 0) {
        e->flags = 0x33;
        e->buf = e->base;
        e->src = (BlkHdr*)(e->base + 0x3FE0);
        *buf = e->base;
        *id = e->idx;
        Blk_MoveStateSafe(3, 1);
        gBlkTbl->numReady++;
    } else {
        *buf = NULL;
        *id = -1;
    }
    return r;
}

// Restores the key of slot i from its header
// Відновлює ключ слота i з його заголовка
void BlkSlot_RestoreKey(s32 i) {
    gBlkTbl->ent[i].cur = *(s32*)gBlkTbl->ent[i].src;
}

// A texture block has been evicted from the cache
// Блок текстур витіснено з кешу
void Blk_OnTexEvicted(s32 x, s32 g) {
    Replay_OnBlockEvicted(x >> 1, g);
}

s32 Blk_GrabShared(BlkSlot* P32* out, s32 n);

// Allocates n slots of kind kind and activates them: kind 8 takes from the shared pool first, then (without dup) from
// the player's; other kinds take from the player's pool first, then (with dup) from the shared one. With dup the
// shortfall is made up with copies of already allocated slots (reference count in the upper bits of flags)
// Виділяє n слотів виду kind і активує їх: вид 8 бере спершу зі спільного пулу, потім (без dup) із пулу гравця;
// інші види — спершу з пулу гравця, потім (з dup) зі спільного. З dup нестачу добирає копіями вже виділених слотів
// (лічильник посилань у старших бітах flags)
s32 Blk_Alloc(BlkSlot* P32* out, u32 n, s32 kind, s32 dup, s32 arg) {
    u32 cnt;
    u32 i;
    s32 g = (u8)(arg >> 16);

    if (n == 0) {
        return 0;
    }
    if (kind == 8) {
        cnt = Blk_GrabShared(out, n);
        if (!dup) {
            cnt += Blk_GrabPlayer(out + cnt, n - cnt, 0, g);
        }
    } else {
        cnt = Blk_GrabPlayer(out, n, 0, g);
        if (dup) {
            cnt += Blk_GrabShared(out + cnt, n - cnt);
        }
    }
    for (i = 0; i < cnt; i++) {
        Blk_Activate(out[i], kind);
    }
    if (dup) {
        if (cnt < 2 || cnt >= n) {
            return cnt;
        }
        for (i = 0; i < n - cnt; i++) {
            out[i + cnt] = out[i];
            out[i]->flags += 0x1000;
            gBlkTbl->numKind8++;
        }
        cnt = n;
    }
    return cnt;
}

// For ready blocks (flags 0x11 without 0x80) of the slots of player g compares the position with their ranges
// (Replay_CmpRangeFor): counts nCur (inside), nPassed (passed) and nAhead (ahead); unloads the passed blocks
// (Blk_UnloadBlock)
// Для готових блоків (прапорці 0x11 без 0x80) слотів гравця g порівнює позицію з їхніми діапазонами
// (Replay_CmpRangeFor): рахує nCur (усередині), nPassed (пройдено) і nAhead (попереду); пройдені блоки вивантажує
// (Blk_UnloadBlock)
void Blk_UnloadPassed(s32 g) {
    u32 first = gBlkTbl->range[g].first;
    u32 last = gBlkTbl->range[g].last;
    u32 i;
    s32 r;
    BlkSlot* e;

    gBlkTbl->nPassed = 0;
    gBlkTbl->nCur = 0;
    gBlkTbl->nAhead = 0;
    e = &gBlkTbl->ent[first];
    for (i = first; i <= last; i++, e++) {
        if ((e->flags & 0x91) != 0x11) {
            continue;
        }
        r = Replay_CmpRangeFor(e->src->kind, e->src->ent, g);
        if (r < 0) {
            Blk_UnloadBlock(e, g);
        }
        if (r == 0) {
            gBlkTbl->nCur++;
        } else if (r < 0) {
            gBlkTbl->nPassed++;
        } else {
            gBlkTbl->nAhead++;
        }
    }
    TexCache_UnloadPassed(g);
}

// Blk_ReleaseIdx for callers with interrupts off
// Blk_ReleaseIdx для викликів із вимкненими перериваннями
void Blk_ReleaseNoCS(s32 i) {
    gBlkInCS = 1;
    Blk_ReleaseIdx(i);
    gBlkInCS = 0;
}

// Releases block i
// Звільняє блок i
void Blk_ReleaseIdx(s32 i) {
    Blk_Release(&gBlkTbl->ent[i]);
}

// Releases the block with buffer buf
// Звільняє блок із буфером buf
void Blk_ReleaseByBuf(u8* buf) {
    s32 i;
    BlkSlot* e = gBlkTbl->ent;

    for (i = 0; i < gBlkTbl->numSlots; i++, e++) {
        if (e->buf == buf) {
            break;
        }
    }
    Blk_Release(e);
}

// Grabs up to n free slots from the shared range; writes the pointers into out, returns the count
// Захоплює до n вільних слотів зі спільного діапазону; вказівники пише в out, повертає кількість
s32 Blk_GrabShared(BlkSlot* P32* out, s32 n) {
    u32 first = gBlkTbl->range[2].first;
    u32 last = gBlkTbl->range[2].last;
    s32 cnt;
    u32 i;
    BlkSlot* e;

    if (!gBlkInCS) {
        EnterCriticalSection();
    }
    i = first;
    e = &gBlkTbl->ent[i];
    for (cnt = 0; i <= last; i++, e++) {
        if (cnt >= n) {
            break;
        }
        if (e->flags == 0) {
            // do-while (0) — most likely a macro remnant; without it out and cnt swap registers
            // do-while (0) — найімовірніше, слід макросу; без нього out і cnt міняються регістрами
            do {
                *out++ = e;
            } while (0);
            cnt++;
            e->flags = 0x100;
            Blk_MoveState(0, 3);
        }
    }
    if (!gBlkInCS) {
        ExitCriticalSection();
    }
    return cnt;
}

// Grabs up to n free slots of player g; without force skips the first reserve free ones.
// Writes the pointers into out, returns the count
// Захоплює до n вільних слотів гравця g; без force перші reserve вільних пропускає.
// Вказівники пише в out, повертає кількість
s32 Blk_GrabPlayer(BlkSlot* P32* out, s32 n, s32 force, s32 g) {
    u32 first = gBlkTbl->range[g].first;
    u32 last = gBlkTbl->range[g].last;
    s32 skipped;
    s32 cnt;
    u32 i;
    BlkSlot* e;

    if (!gBlkInCS) {
        EnterCriticalSection();
    }
    skipped = 0;
    i = first;
    e = &gBlkTbl->ent[i];
    for (cnt = skipped; i <= last; i++, e++) {
        if (cnt >= n) {
            break;
        }
        if (e->flags != 0) {
            continue;
        }
        if (!force && skipped < gBlkTbl->reserve) {
            skipped++;
            continue;
        }
        out[cnt] = e;
        cnt++;
        e->flags = 0x100;
        Blk_MoveState(0, 3);
    }
    if (!gBlkInCS) {
        ExitCriticalSection();
    }
    return cnt;
}

// Number of free slots of player k; in a single-player game the first two free ones stay in reserve
// Кількість вільних слотів гравця k; в одиночній грі перші два вільні лишаються в запасі
s32 Blk_CountFree(s32 g) {
    u32 first = gBlkTbl->range[g].first;
    u32 last = gBlkTbl->range[g].last;
    s32 kept;
    s32 n;
    u32 i;
    BlkSlot* e;

    n = kept = 0;
    e = &gBlkTbl->ent[first];
    for (i = first; i <= last; i++, e++) {
        if (e->flags == 0) {
            if (gGameState->numPlayers != 1) {
                n++;
            } else if (kept < 2) {
                kept++;
            } else {
                n++;
            }
        }
    }
    return n;
}

// The read of block e has begun; f — its kind (8, 0x10), which is counted
// Почалося читання блока e; f — його вид (8, 0x10), який лічать
void Blk_Activate(BlkSlot* e, s32 f) {
    e->flags = f | 4;
    Blk_MoveStateSafe(3, 2);
    switch (f) {
    case 0x10:
        gBlkTbl->numKind10++;
        break;
    case 8:
        gBlkTbl->numKind8++;
        break;
    }
}

// Releases a slot: removes it from the counters; if it still has references (bits 12..15),
// only decrements their count and marks the slot with flag 4
// Звільняє слот: знімає його з лічильників; якщо на нього ще є посилання (біти 12..15),
// лише зменшує їх кількість і позначає слот прапорцем 4
void Blk_Release(BlkSlot* e) {
    s32 refs = ((e->flags >> 12) & 0xF) != 0;

    if (e->flags & 1) {
        e->flags &= ~0x23;
        Blk_MoveStateSafe(1, 0);
        if (e->flags & 0x10) {
            gBlkTbl->numReady--;
        } else if (e->flags & 8) {
            gBlkTbl->numReading--;
        }
    } else {
        Blk_MoveStateSafe(2, 0);
        if (e->flags & 0x10) {
            gBlkTbl->numKind10--;
        } else if (e->flags & 8) {
            gBlkTbl->numKind8--;
        }
    }
    if (refs) {
        e->flags = (e->flags - 0x1000) | 4;
        Blk_MoveStateSafe(0, 2);
    } else {
        e->cur = 0;
        e->flags = 0;
        e->buf = NULL;
        e->src = NULL;
    }
}

// Parses the block header: the type is in the top 4 bits of the first word
// Розбирає заголовок блоку: тип у старших 4 бітах першого слова
void Blk_ParseHeader(BlkSlot* e) {
    s32 n;
    u32 kind;

    e->src = (BlkHdr*)e->base;
    e->cur = *(s32*)e->src;
    kind = e->src->kind;
    switch (kind) {
    case 1:
    case 2:
        e->ranges = NULL;
        e->buf = e->base;
        break;
    case 0:
    case 8:
        e->buf = e->base + 0x20;
        n = ((s32*)e->buf)[0] * 4 - 0x30;
        if (n > 0) {
            e->ranges = e->buf + n;
        }
        break;
    default:
        e->ranges = NULL;
        e->buf = e->base + 0x20;
        break;
    }
}

// Block e holds nothing and points to its own buffer
// Блок e порожній і вказує на власний буфер
void Blk_ResetBuf(BlkSlot* e) {
    e->cur = -1;
    e->src = NULL;
    e->ranges = NULL;
    e->buf = e->base;
}

INCLUDE_RODATA("asm/nonmatchings/sae", gStrBlockListFull);


extern ReplayStrm* P32 gReplayCur;
s32 Ptx_Register(s32 data, u32 id, s32 kind, s32 dataEnd, s32 blkSlot, s32 g);
s32 TrkSlot_Load(s32 a, u16 id, s32 side);
s32 SfxBank_Load(s32* src, s32 kind, u32 flags);

// Installs the block of slot e by type (top 4 bits of the header); result 1 — done (marks the slot
// with flag 2, for a slot with flag 0x10 calls Replay_ApplyEnt6List, and for the model block of the START
// or FINISH section remembers the entry in gActiveMark), 2 or 3 — failed, the slot is released
// Запускає блок слота e за типом (старші 4 біти заголовка); результат 1 — готово (позначає слот
// прапорцем 2, для слота з прапорцем 0x10 викликає Replay_ApplyEnt6List, а для блоку моделей ділянки START
// чи FINISH запам'ятовує запис у gActiveMark), 2 або 3 — не вдалося, слот звільняється
void Blk_InstallBlock(BlkSlot* e, s32 arg) {
    u32 id = 0;
    u32 kind = 0;
    u8* buf = e->buf;
    BlkHdr* src;
    u8* end;
    u32 r;
    s32 req;
    s32 w;
    s32 side;

    if (e->flags & 8) {
        Music_OnBlockRead(e->idx, (s32)buf);
        r = 1;
    } else {
        src = e->src;
        end = e->ranges;
        req = Replay_PassRequest(src->req, src->ent, e->arg);
        kind = src->kind;
        id = src->id;
        src->req = req;
        side = src->side;
        w = ((s32*)src)[7];
        switch (kind) {
        case 4:
            if (gGameState->numPlayers == 1) {
                r = Pano_Register(buf, (PanoVert*)src->ent, *(s32*)src);
            } else {
                r = 2;
            }
            break;
        case 2:
            if (e->flags & 0x20) {
                r = TexCache_StoreKind1((s32)buf, id, w, (s32)src->ent, arg);
            } else {
                r = 0;
            }
            break;
        case 1:
            if (e->flags & 0x20) {
                r = TexCache_StoreKind0((s32)buf, id, side, w, (s32)src->ent, arg);
            } else {
                r = 0;
            }
            break;
        case 9:
            r = Ptx_Register((s32)buf, id, kind, 0, 0, arg);
            break;
        case 0:
        case 8:
            Blk_UpdateRouteDist(gReplayCur->segId, e, arg);
            r = Ptx_Register((s32)buf, id, kind, (s32)end, (s32)&e->dist, arg);
            break;
        case 3:
            r = TrkSlot_Load((s32)buf, id, arg);
            if (r == 3) {
                r = 1;
            }
            break;
        case 10:
            r = SfxBank_Load((s32*)buf, id, e->idx);
            break;
        default:
            r = 2;
            break;
        }
    }
    switch (r) {
    case 0:
        break;
    case 1:
        if (e->flags != 0) {
            e->flags |= 2;
            if (e->flags & 0x10) {
                Replay_ApplyEnt6List((SegRangeList*)e->src, arg);
                if (kind == 0 || kind == 8) {
                    if (id == gRaceCfg.start->chkId) {
                        gActiveMark = gRaceCfg.start;
                    } else if (id == gRaceCfg.finish->chkId) {
                        gActiveMark = gRaceCfg.finish;
                    }
                }
            }
        }
        break;
    // Separate labels 2 and 3: with one label for 2..3 GCC checks a range (sltiu), and with separate ones it gives two
    // beq, as in the original; identical bodies are merged by cross-jump
    // Окремі мітки 2 і 3: з однією міткою на 2..3 GCC перевіряє діапазоном (sltiu), а з окремими дає два beq, як в
    // оригіналі; однакові тіла зливає cross-jump
    case 2:
        Blk_Release(e);
        break;
    case 3:
        Blk_Release(e);
        break;
    }
}

s32 TrkFile_LoadForPlayer(u16 id, s32 arg);

// Unregisters the slot's block contents with the owner by type (top 4 bits of the header: Pano_Unregister,
// PtxGrp_Release etc.); if it returned 1, releases the slot
// Знімає реєстрацію вмісту блоку слота у власника за типом (старші 4 біти заголовка: Pano_Unregister, PtxGrp_Release
// тощо); якщо той повернув 1, звільняє слот
void Blk_UnloadBlock(BlkSlot* e, s32 arg) {
    BlkHdr* src = e->src;
    u8* buf;
    u32 id;
    u32 kind;
    s32 r;

    buf = e->buf;
    kind = src->kind;
    id = src->id;

    if (!(e->flags & 2)) {
        goto def;
    }
    switch (kind) {
        case 4:
            r = Pano_Unregister((ResElemLists*)buf);
            break;
        case 1:
            TexCache_DropKind0(id, arg);
            r = 1;
            break;
        case 2:
            TexCache_DropKind1(id, arg);
            r = 1;
            break;
        case 0:
        case 8:
        case 9:
            PtxGrp_Release(id, kind, arg);
            r = 1;
            break;
        case 3:
            r = TrkFile_LoadForPlayer(id, arg);
            break;
        case 10:
        default:
        def:
            r = 1;
            break;
    }
    if (r == 1) {
        if (e->flags & 0x10) {
            Replay_OnBlockEvicted(src->req, arg);
        }
        Blk_Release(e);
    }
}

// Block of kind 1 (two slots with the same header for player pl): finds the paired slot for e and swaps the first 32
// bytes of each buffer with the tails 0x3F60/0x3FE0 of the second slot's buffer (e is the second one if its header has
// side != 0); src of both now points to those tails, both get flag 0x20
// Блок виду 1 (два слоти з тим самим заголовком у гравця pl): знаходить парний слот для e і міняє перші 32 байти
// кожного буфера місцями з хвостами 0x3F60/0x3FE0 буфера другого слота (e — другий, якщо в його заголовку side != 0);
// src обох тепер вказує на ці хвости, обидва дістають прапорець 0x20
void Blk_JoinPairBufs(BlkSlot* e, s32 pl) {
    BlkSlot* p;
    BlkSlot* q;
    BlkSlot* a;
    BlkSlot* b;
    u32 i;
    u32 last;
    s32 id;
    s32 side;

    if (!(e->flags & 0x20)) {
        p = &gBlkTbl->ent[gBlkTbl->range[pl].first];
        i = gBlkTbl->range[pl].first;
        id = *(s32*)e->src;
        side = e->src->side;
        last = gBlkTbl->range[pl].last;
        q = NULL;
        for (; i <= last; i++, p++) {
            if (p != e && (p->flags & 0x91) == 0x11 && *(s32*)p->src == id) {
                q = p;
                break;
            }
        }
        if (q != NULL) {
            a = side ? q : e;
            b = side ? e : q;
            Mem_Swap32(a->buf, b->buf + 0x3F60);
            Mem_Swap32(b->buf, b->buf + 0x3FE0);
            a->src = (BlkHdr*)(b->buf + 0x3F60);
            b->src = (BlkHdr*)(b->buf + 0x3FE0);
            a->flags |= 0x20;
            b->flags |= 0x20;
        }
    }
}

// Swaps the 32-byte headers at the start and at the end of the block; the true header is then at the end
// Міняє місцями 32-байтові заголовки на початку й наприкінці блока; справжній заголовок тоді в кінці
void Blk_SwapTail(BlkSlot* e) {
    u8* b = e->buf + 0x3FE0;

    Mem_Swap32(e->buf, b);
    e->src = (BlkHdr*)b;
    e->flags |= 0x20;
}

// Swaps 32 bytes
// Міняє місцями 32 байти
void Mem_Swap32(u8* a, u8* b) {
    u32 i;
    u8 t;

    for (i = 0; i < 32; i++) {
        t = *a;
        *a++ = *b;
        *b++ = t;
    }
}

// Whether position x lies in the range at p[1] for the player in the top 4 bits of p[0]
// Чи лежить позиція x у діапазоні p[1] для гравця зі старших 4 бітів p[0]
s32 BlkRange_Contains(u32* p, s32 x) {
    return Replay_CmpRangeFor(p[0] >> 28, (SegRange*)&p[1], x) == 0;
}

// Searches the slots of player pl for another occupied slot with the same source as e; -1 — none
// Шукає серед слотів гравця pl інший зайнятий слот із тим самим джерелом, що й e; -1 — немає
s32 Blk_FindSameSrc(BlkSlot* e, s32 pl) {
    s32 notFound = 1;
    s32 id = *(s32*)e->src;
    s32 sameKind = (u32)id >> 28 == 1;
    BlkSlot* p = &gBlkTbl->ent[gBlkTbl->range[pl].first];
    u32 i = gBlkTbl->range[pl].first;
    s32 side = e->src->side;
    u32 last = gBlkTbl->range[pl].last;

    for (; i <= last; i++, p++) {
        if (e != p && (p->flags & 0x91) == 0x11 && *(s32*)p->src == id
            && (!sameKind || p->src->side == side)) {
            notFound = 0;
            break;
        }
    }
    if (notFound) {
        return -1;
    }
    return i;
}

// Puts a block into the ring queue of new blocks
// Ставить блок у кільцеву чергу нових блоків
void Blk_QueuePush(BlkSlot* e) {
    BlkTbl* t = gBlkTbl;

    if (t->qCount == 64) {
        printf(gStrBlockListFull);
        return;
    }
    e->flags |= 0x80;
    t->queue[t->qWrite] = e;
    t->qWrite = (t->qWrite + 1) % 64;
    t->qCount++;
}

// Takes a block from the ring queue of new blocks; NULL if the queue is empty
// Бере блок із кільцевої черги нових блоків; NULL, якщо черга порожня
BlkSlot* Blk_QueuePop(void) {
    BlkTbl* t;
    BlkSlot* e;

    EnterCriticalSection();
    t = gBlkTbl;
    if (t->qCount == 0) {
        e = NULL;
    } else {
        e = t->queue[t->qRead];
        e->flags &= ~0x80;
        t->qRead = (t->qRead + 1) % 64;
        t->qCount--;
    }
    ExitCriticalSection();
    return e;
}

// For ready blocks (flags 0x11, type 0 or 8) of slot e (or all slots of player g if e is NULL) writes into dist the
// distance to the route range id (RouteRange): directly from the block's ranges or through neighbouring sections
// (negative — behind, +0x10000 — ahead, 0xFFFF0000 — not found)
// Для готових блоків (прапорці 0x11, тип 0 або 8) слота e (або всіх слотів гравця g, якщо e — NULL) записує в dist
// відстань до діапазону маршруту id (RouteRange): напряму з діапазонів блоку або через сусідні ділянки (від'ємна —
// позаду, +0x10000 — попереду, 0xFFFF0000 — не знайдено)
void Blk_UpdateRouteDist(s32 id, BlkSlot* e, s32 g) {
    u32 first;
    u32 last;
    u32 i;
    u32 k;
    s32 r;
    s32 key;
    RouteRange* q;
    TrackSeg* d;
    TrackSeg* f;
    TrackJunction* j;

    if (e == NULL) {
        first = gBlkTbl->range[g].first;
        last = gBlkTbl->range[g].last;
        e = &gBlkTbl->ent[first];
    } else {
        last = 0;
        first = 0;
    }
    d = TrackSeg_Get(id);
    for (i = first; i <= last; i++, e++) {
        if ((e->flags & 0x11) != 0x11) {
            continue;
        }
        k = e->src->kind;
        if (k != 0 && k != 8) {
            continue;
        }
        q = (RouteRange*)e->ranges;
        for (k = 0; k < 4; k++, q++) {
            if (q->id == id) {
                break;
            }
        }
        if (k < 4) {
            e->dist = q->lo >> 6;
        } else {
            q = (RouteRange*)e->ranges;
            key = q->id;
            f = TrackSeg_Get(key);
            j = TrackJunction_Get(d->prev);
            for (k = 0; k < j->count; k++) {
                if (j->links[k].seg == key) {
                    break;
                }
            }
            if (k < j->count) {
                if (j->links[k].dir > 0) {
                    r = q->lo;
                } else {
                    r = f->len - q->hi;
                }
                e->dist = -(r >> 6);
            } else {
                j = TrackJunction_Get(d->next);
                for (k = 0; k < j->count; k++) {
                    if (j->links[k].seg == key) {
                        break;
                    }
                }
                if (k < j->count) {
                    if (j->links[k].dir > 0) {
                        r = q->lo;
                    } else {
                        r = f->len - q->hi;
                    }
                    e->dist = (r >> 6) + 0x10000;
                } else {
                    e->dist = 0xFFFF0000;
                }
            }
        }
    }
}

// Does nothing: state 6 has no counter
// Нічого не робить: стан 6 не має лічильника
void Blk_CountStub(void) {
    Blk_CountInState(6);
}

// Number of blocks in state i; -1 — there is no counter
// Кількість блоків у стані i; -1 — лічильника немає
s32 Blk_CountInState(s32 i) {
    s32 r = -1;

    switch (i) {
        case 0:
            break;
        case 1:
            r = gBlkTbl->numFree;
            break;
        case 2:
            r = gBlkTbl->numReading;
            break;
        case 3:
            r = gBlkTbl->numInUse;
            break;
        case 7:
            r = gBlkTbl->numKind8;
            break;
        case 8:
            r = gBlkTbl->numKind10;
            break;
        case 4:
            r = gBlkTbl->numReady;
            break;
    }
    return r;
}

// Moves a slot between state counters: from — decrement, to — increment
// (0 — unk10, 1 — cnt2, 2 — unk14, 3 — cnt3)
// Переносить слот між лічильниками станів: from — зменшити, to — збільшити
// (0 — unk10, 1 — cnt2, 2 — unk14, 3 — cnt3)
void Blk_MoveState(s32 from, s32 to) {
    if (from == 0) {
        gBlkTbl->numFree--;
    } else if (from == 1) {
        gBlkTbl->cnt2--;
    } else if (from == 2) {
        gBlkTbl->numInUse--;
    } else if (from == 3) {
        gBlkTbl->cnt3--;
    }
    if (to == 0) {
        gBlkTbl->numFree++;
    } else if (to == 1) {
        gBlkTbl->cnt2++;
    } else if (to == 2) {
        gBlkTbl->numInUse++;
    } else if (to == 3) {
        gBlkTbl->cnt3++;
    }
}

// Blk_MoveState with interrupts off, if they are not off already
// Blk_MoveState із вимкненими перериваннями, якщо їх ще не вимкнено
void Blk_MoveStateSafe(s32 a, s32 b) {
    if (!gBlkInCS) {
        EnterCriticalSection();
    }
    Blk_MoveState(a, b);
    if (!gBlkInCS) {
        ExitCriticalSection();
    }
}

// Binds the second data block v to the resource (off[7])
// Прив'язує другий блок даних v до ресурсу (off[7])
s32 Ptx_SetAux(PtxHdr* P32* p, s32 v) {
    (*p)->off[7] = v;
    return 0;
}

// Attaches the loaded file f to slot o: from the (f[0] − 13)·2 halfwords after f[0] takes up to two numbers without bit
// 0x8000 (unk50) and up to two with it (unk58), skipping −1; puts the header h = f + f[0] words into unk4, takes from
// it unk48 and unk49, and converts the offsets h->off[] into pointers relative to f. The third argument (ptx passes 1)
// is not read. Returns 1.
// Підключає завантажений файл f до слота o: з (f[0] − 13)·2 півслів після f[0] бере до двох номерів без біта 0x8000
// (unk50) і до двох з ним (unk58), пропускаючи −1; заголовок h = f + f[0] слів кладе в unk4, з нього — unk48 і unk49, і
// перетворює зміщення h->off[] у покажчики від f. Третій аргумент (ptx передає 1) функція не читає. Повертає 1.
s32 Ptx_InitSlot(PtxSlot* o, s32* f, s32 unused) {
    PtxItem* item = (PtxItem*)&o->hdr;
    s16* e = (s16*)(f + 1);
    s32 nb = 0;
    s32 na = 0;
    s32 n = (f[0] - 13) * 2;
    s32 i;
    s32 v;
    PtxHdr* h;

    for (i = 0; i < n; i++, e++) {
        v = *e;
        if (v != -1) {
            if (v & 0x8000) {
                if (nb < 2) {
                    o->texKeys1[nb] = (u16)v;
                    nb++;
                }
            } else if (na < 2) {
                o->texKeys0[na] = (u16)v;
                na++;
            }
        }
    }
    h = (PtxHdr*)(f + f[0]);
    item->hdr = h;
    item->unk44 = h->numParts + 1;
    item->unk45 = h->numFixed + h->numParts * 2;
    item->hdr->off[1] = (s32)f + item->hdr->off[1];
    item->hdr->off[0] = (s32)f + item->hdr->off[0];
    item->hdr->off[2] = (s32)f + item->hdr->off[2];
    item->hdr->off[3] = (s32)f + item->hdr->off[3];
    item->hdr->off[4] = (s32)f + item->hdr->off[4];
    item->hdr->off[5] = (s32)f + item->hdr->off[5];
    item->hdr->off[6] = (s32)f + item->hdr->off[6];
    item->hdr->off[7] = (s32)f + item->hdr->off[7];
    return 1;
}

// Binds entry o (from gTexCache, see TexCache_StoreBuf) to the entries of row row in gPtxSlots
// that are waiting for its id
// Прив'язує запис o (з gTexCache, див. TexCache_StoreBuf) до записів рядка row у gPtxSlots,
// що чекають на його id
void Ptx_BindWaiting(TexCacheEnt* o, s32 which, s32 row) {
    s32 i;
    s32 j;
    s32 start = row * 12;
    s32 end = start + 12;

    if (which == 0) {
        for (i = start; i < end; i++) {
            for (j = 0; j < 2; j++) {
                if (gPtxSlots[i].texKeys0[j] == o->id) {
                    gPtxSlots[i].tex0[j] = o;
                }
            }
        }
    } else {
        for (i = start; i < end; i++) {
            for (j = 0; j < 2; j++) {
                if (gPtxSlots[i].texKeys1[j] == o->id) {
                    gPtxSlots[i].tex1[j] = o;
                }
            }
        }
    }
}

// Resolves the ids in unk50/unk58 of entry e into addresses of gTexCache entries (unk68/unk60)
// Розв'язує id у unk50/unk58 запису e в адреси записів gTexCache (unk68/unk60)
s32 Ptx_ResolveIds(PtxSlot* e, s32 g) {
    s32 i;
    s32 k;

    for (i = 0; i < 2; i++) {
        if (e->texKeys0[i] == -1) {
            break;
        }
        k = TexCache_Find(e->texKeys0[i], g);
        if (k != -1) {
            e->tex0[i] = &gTexCache[k];
        }
    }
    for (i = 0; i < 2; i++) {
        if (e->texKeys1[i] == -1) {
            break;
        }
        k = TexCache_Find(e->texKeys1[i], g);
        if (k != -1) {
            e->tex1[i] = &gTexCache[k];
        }
    }
    return 1;
}

// Removes found objects with key key from all entries of group g (bit 15: 0 — unk68, 1 — unk60)
// Прибирає з усіх записів групи g знайдені об'єкти з ключем key (біт 15: 0 — unk68, 1 — unk60)
s32 Ptx_DropKey(s32 key, s32 g) {
    s32 i;
    s32 j;
    s32 start = g * 12;
    s32 which = key >> 15;
    s32 end = start + 12;

    for (i = start; i < end; i++) {
        if (which == 0) {
            for (j = 0; j < 2; j++) {
                if (gPtxSlots[i].tex0[j] != NULL && gPtxSlots[i].tex0[j]->id == key) {
                    Ptx_UploadCluts(&gPtxSlots[i], which);
                    gPtxSlots[i].tex0[j] = NULL;
                }
            }
        } else {
            for (j = 0; j < 2; j++) {
                if (gPtxSlots[i].tex1[j] != NULL && gPtxSlots[i].tex1[j]->id == key) {
                    Ptx_UploadCluts(&gPtxSlots[i], which);
                    gPtxSlots[i].tex1[j] = NULL;
                }
            }
        }
    }
    return 1;
}
