#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "replay.h"
#include "gamestate.h"

s32 D_8005AED8; // request for func_800320AC / запит на func_800320AC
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
        j = Blk_FindSameSrc(e, ((u8*)&e->unk20)[2]);
        if (j < 0) {
            left[n] = e;
            n++;
            continue;
        }
        id = e->src->req;
        arg = e->unk20;
        Blk_Release(e);
        e = &gBlkTbl->ent[j];
        e->src->req = Replay_PassRequest(id, e->src->ent, arg);
        e->unk20 = arg;
    }
    for (i = 0; i < n; i++) {
        e = left[i];
        if (e->flags & 0x20) {
            continue;
        }
        pl = ((u8*)&e->unk20)[2];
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
        pl = ((u8*)&e->unk20)[2];
        if ((e->flags & 0x22) == 0x20) {
            Blk_InstallBlock(e, pl);
        }
    }
    func_800320CC(5);
    if (D_8005AED8) {
        D_8005AED8 = 0;
        func_800320AC();
    }
}

s32 func_80030810(u8* P32* a, s32* b) {
    if (gBlkTbl->unkA3C == 0 || gBlkTbl->unkA38 == 0) {
        return 0;
    }
    *a = gBlkTbl->unkA38;
    *b = gBlkTbl->numSlots << 14;
    return 1;
}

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
        gBlkTbl->unk4++;
        gBlkTbl->unk18--;
    } else if (e->flags & 8) {
        gBlkTbl->unk8++;
        gBlkTbl->unk1C--;
    }
    e->flags |= what;
    e->unk20 = arg;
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
        *c = e[0]->unk4;
        *d = e[1]->unk4;
        func_800322D0(3, 1);
        func_800322D0(3, 1);
        gBlkTbl->unk4 += 2;
        r = 1;
    } else {
        if (n == 1) {
            e[0]->flags = 0;
            func_800322D0(3, 0);
        }
        *a = NULL;
        *b = NULL;
        *c = -1;
        *d = -1;
    }
    return r;
}

void func_80030B7C(s32 i, s32 j) {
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
        *id = e->unk4;
        func_800322D0(3, 1);
        gBlkTbl->unk4++;
    } else {
        *buf = NULL;
        *id = -1;
    }
    return r;
}

void func_80030C8C(s32 i) {
    gBlkTbl->ent[i].cur = *(s32*)gBlkTbl->ent[i].src;
}

void func_80030CB8(s32 x, s32 g) {
    func_80023868(x >> 1, g);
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
            gBlkTbl->unk1C++;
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

void Blk_ReleaseNoCS(s32 i) {
    gBlkInCS = 1;
    Blk_ReleaseIdx(i);
    gBlkInCS = 0;
}

void Blk_ReleaseIdx(s32 i) {
    Blk_Release(&gBlkTbl->ent[i]);
}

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
// Кількість вільних слотів гравця k; в одиночній грі два перші вільні лишаються в запасі
#ifdef NON_MATCHING
// 4 mismatches: only kept/n (a3/a2) swapped. The shape as in Blk_UnloadPassed (first/last from gBlkTbl, without the
// local t) removed the i/e pair; kept = n = 0 gives the correct prologue. Declaration order, n = kept = 0, the continue
// form, the inverted condition do not help; permuter (5 min) — only hacks. Also (2026-10-30): initializers in
// declarations (4–6), `kept = n = 0` after e (4); permuter 15 min — only a variant that swaps kept and n (different
// semantics)
// 2026-10-31 (vars.py, 13 forms): types u32/s16/u8 for kept and n (4–6), continue forms (4); inverted condition
// `numPlayers != 1 || kept >= 2` — 3 (only the kept/n registers remain; a3/a2 in the original)
// Permuter 30 min (2026-10-31) from this form: best — only with do { n++; } while (0) (a forbidden trick)
// 2026-12-13: tried `numPlayers == 1 && kept < 2` / the inverted condition with 4 initialization orders and 2
// declaration orders (cc1 bench) — kept is always in a2, as before; 4
// 2026-12-13 (wave 5): greg dump — kept (7 refs/25 insns) has a higher priority than n (6/31) and takes a2; n = kept
// after e, kept = 0 / n = 0 separately, n = 0 in for, && with both orders — 3…6
// Checked against asm 2026-12-14: the logic matches.
// 4 розбіжності: лише kept/n (a3/a2) переставлено. Форма як у Blk_UnloadPassed (first/last з gBlkTbl, без локальної t)
// зняла пару i/e; kept = n = 0 дає правильний пролог. Порядок оголошень, n = kept = 0, continue-форма, обернена умова
// не допомагають; permuter (5 хв) — лише хаки. Також (2026-10-30): ініціалізатори в оголошеннях (4–6), `kept = n = 0`
// після e (4); permuter 15 хв — лише варіант, що міняє kept і n місцями (інша семантика)
// 2026-10-31 (vars.py, 13 форм): типи u32/s16/u8 для kept і n (4–6), continue-форми (4); обернена умова `numPlayers !=
// 1 || kept >= 2` — 3 (лишилися тільки регістри kept/n; a3/a2 в оригіналі)
// Permuter 30 хв (2026-10-31) від цієї форми: найкраще — лише з do { n++; } while (0) (заборонений прийом)
// 2026-12-13: спробувано `numPlayers == 1 && kept < 2` / обернену умову з 4 порядками ініціалізації й 2 порядками
// оголошень (стенд cc1) — kept завжди в a2, як і раніше; 4
// 2026-12-13 (хвиля 5): дамп greg — kept (7 звертань/25 insns) має пріоритет вищий за n (6/31) і бере a2; n = kept
// після e, kept = 0 / n = 0 окремо, n = 0 в for, && з обома порядками — 3…6
// Звірено з asm 2026-12-14: логіка збігається.
s32 Blk_CountFree(s32 g) {
    u32 first = gBlkTbl->range[g].first;
    u32 last = gBlkTbl->range[g].last;
    s32 kept;
    s32 n;
    u32 i;
    BlkSlot* e;

    kept = n = 0;
    e = &gBlkTbl->ent[first];
    for (i = first; i <= last; i++, e++) {
        if (e->flags == 0) {
            if (gGameState->numPlayers != 1 || kept >= 2) {
                n++;
            } else {
                kept++;
            }
        }
    }
    return n;
}
#else
INCLUDE_ASM("asm/nonmatchings/sae", Blk_CountFree);
#endif

void Blk_Activate(BlkSlot* e, s32 f) {
    e->flags = f | 4;
    func_800322D0(3, 2);
    switch (f) {
    case 0x10:
        gBlkTbl->unk18++;
        break;
    case 8:
        gBlkTbl->unk1C++;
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
        func_800322D0(1, 0);
        if (e->flags & 0x10) {
            gBlkTbl->unk4--;
        } else if (e->flags & 8) {
            gBlkTbl->unk8--;
        }
    } else {
        func_800322D0(2, 0);
        if (e->flags & 0x10) {
            gBlkTbl->unk18--;
        } else if (e->flags & 8) {
            gBlkTbl->unk1C--;
        }
    }
    if (refs) {
        e->flags = (e->flags - 0x1000) | 4;
        func_800322D0(0, 2);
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
        e->unk18 = NULL;
        e->buf = e->base;
        break;
    case 0:
    case 8:
        e->buf = e->base + 0x20;
        n = ((s32*)e->buf)[0] * 4 - 0x30;
        if (n > 0) {
            e->unk18 = e->buf + n;
        }
        break;
    default:
        e->unk18 = NULL;
        e->buf = e->base + 0x20;
        break;
    }
}

void Blk_ResetBuf(BlkSlot* e) {
    e->cur = -1;
    e->src = NULL;
    e->unk18 = NULL;
    e->buf = e->base;
}

INCLUDE_RODATA("asm/nonmatchings/sae", D_80010D2C);


extern Unk3478* P32 gReplayCur;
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
        func_800248E4(e->unk4, (s32)buf);
        r = 1;
    } else {
        src = e->src;
        end = e->unk18;
        req = Replay_PassRequest(src->req, src->ent, e->unk20);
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
                r = func_80032C6C((s32)buf, id, w, (s32)src->ent, arg);
            } else {
                r = 0;
            }
            break;
        case 1:
            if (e->flags & 0x20) {
                r = func_80032CC8((s32)buf, id, side, w, (s32)src->ent, arg);
            } else {
                r = 0;
            }
            break;
        case 9:
            r = Ptx_Register((s32)buf, id, kind, 0, 0, arg);
            break;
        case 0:
        case 8:
            Blk_UpdateRouteDist(gReplayCur->unk48, e, arg);
            r = Ptx_Register((s32)buf, id, kind, (s32)end, (s32)&e->dist, arg);
            break;
        case 3:
            r = TrkSlot_Load((s32)buf, id, arg);
            if (r == 3) {
                r = 1;
            }
            break;
        case 10:
            r = SfxBank_Load((s32*)buf, id, e->unk4);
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
                Replay_ApplyEnt6List((Ent6List*)e->src, arg);
                if (kind == 0 || kind == 8) {
                    if (id == D_800D6170.start->chkId) {
                        gActiveMark = D_800D6170.start;
                    } else if (id == D_800D6170.finish->chkId) {
                        gActiveMark = D_800D6170.finish;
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
            r = Pano_Unregister((Unk13828*)buf);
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
            func_80023868(src->req, arg);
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

void Blk_SwapTail(BlkSlot* e) {
    u8* b = e->buf + 0x3FE0;

    Mem_Swap32(e->buf, b);
    e->src = (BlkHdr*)b;
    e->flags |= 0x20;
}

void Mem_Swap32(u8* a, u8* b) {
    u32 i;
    u8 t;

    for (i = 0; i < 32; i++) {
        t = *a;
        *a++ = *b;
        *b++ = t;
    }
}

s32 func_80031BC8(u32* p, s32 x) {
    return Replay_CmpRangeFor(p[0] >> 28, (Ent6*)&p[1], x) == 0;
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
        printf(D_80010D2C);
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
        q = (RouteRange*)e->unk18;
        for (k = 0; k < 4; k++, q++) {
            if (q->id == id) {
                break;
            }
        }
        if (k < 4) {
            e->dist = q->lo >> 6;
        } else {
            q = (RouteRange*)e->unk18;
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

void func_800320AC(void) {
    func_800320CC(6);
}

s32 func_800320CC(s32 i) {
    s32 r = -1;

    switch (i) {
        case 0:
            break;
        case 1:
            r = gBlkTbl->unk10;
            break;
        case 2:
            r = gBlkTbl->unk8;
            break;
        case 3:
            r = gBlkTbl->unk14;
            break;
        case 7:
            r = gBlkTbl->unk1C;
            break;
        case 8:
            r = gBlkTbl->unk18;
            break;
        case 4:
            r = gBlkTbl->unk4;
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
        gBlkTbl->unk10--;
    } else if (from == 1) {
        gBlkTbl->cnt2--;
    } else if (from == 2) {
        gBlkTbl->unk14--;
    } else if (from == 3) {
        gBlkTbl->cnt3--;
    }
    if (to == 0) {
        gBlkTbl->unk10++;
    } else if (to == 1) {
        gBlkTbl->cnt2++;
    } else if (to == 2) {
        gBlkTbl->unk14++;
    } else if (to == 3) {
        gBlkTbl->cnt3++;
    }
}

void func_800322D0(s32 a, s32 b) {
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
// it unk48 and unk49, and converts the offsets h->off[] into pointers relative to f. Returns 1.
// Підключає завантажений файл f до слота o: з (f[0] − 13)·2 півслів після f[0] бере до двох номерів без біта 0x8000
// (unk50) і до двох з ним (unk58), пропускаючи −1; заголовок h = f + f[0] слів кладе в unk4, з нього — unk48 і unk49, і
// перетворює зміщення h->off[] у покажчики від f. Повертає 1.
#ifdef NON_MATCHING
// Only writing *(u16*)(h + 6) into the pointer parameter o gives a match (one variable in two roles: local-alloc then
// puts h in v1) — an artificial reuse, dangerous for the port. Here is the natural typed variant (PtxSlot*, PtxHdr*, a
// loop over off[2..7]). The third argument (ptx passes 1) is not read.
// Збіг дає лише запис *(u16*)(h + 6) у параметр-покажчик o (одна змінна у двох ролях: local-alloc тоді кладе h у v1) —
// штучне повторне використання, небезпечне для порту. Тут природний типізований варіант (PtxSlot*, PtxHdr*, цикл за
// off[2..7]). Третій аргумент (ptx передає 1) функція не читає.
s32 Ptx_InitSlot(PtxSlot* o, s32* f, s32 unused) {
    s16* e = (s16*)(f + 1);
    s32 na = 0;
    s32 nb = 0;
    s32 n = (f[0] - 13) * 2;
    s32 i;
    s32 v;
    PtxHdr* h;

    for (i = 0; i < n; i++, e++) {
        v = *e;
        if (v != -1) {
            if (v & 0x8000) {
                if (nb < 2) {
                    o->unk58[nb] = (u16)v;
                    nb++;
                }
            } else if (na < 2) {
                o->unk50[na] = (u16)v;
                na++;
            }
        }
    }
    h = (PtxHdr*)(f + f[0]);
    o->unk48 = h->unk6 + 1;
    o->unk49 = h->unk4 + h->unk6 * 2;
    o->unk4 = h;
    h->off[0] = (s32)f + h->off[0];
    h->off[1] = (s32)f + h->off[1];
    for (i = 2; i < 8; i++) {
        h->off[i] = (s32)f + h->off[i];
    }
    return 1;
}
#else
INCLUDE_ASM("asm/nonmatchings/sae", Ptx_InitSlot);
#endif

// Binds entry o (from D_800D9268, see TexCache_StoreBuf) to the entries of row row in gPtxSlots
// that are waiting for its id
// Прив'язує запис o (з D_800D9268, див. TexCache_StoreBuf) до записів рядка row у gPtxSlots,
// що чекають на його id
void Ptx_BindWaiting(Unk9268* o, s32 which, s32 row) {
    s32 i;
    s32 j;
    s32 start = row * 12;
    s32 end = start + 12;

    if (which == 0) {
        for (i = start; i < end; i++) {
            for (j = 0; j < 2; j++) {
                if (gPtxSlots[i].unk50[j] == o->id) {
                    gPtxSlots[i].unk68[j] = o;
                }
            }
        }
    } else {
        for (i = start; i < end; i++) {
            for (j = 0; j < 2; j++) {
                if (gPtxSlots[i].unk58[j] == o->id) {
                    gPtxSlots[i].unk60[j] = o;
                }
            }
        }
    }
}

// Resolves the ids in unk50/unk58 of entry e into addresses of D_800D9268 entries (unk68/unk60)
// Розв'язує id у unk50/unk58 запису e в адреси записів D_800D9268 (unk68/unk60)
s32 Ptx_ResolveIds(PtxSlot* e, s32 g) {
    s32 i;
    s32 k;

    for (i = 0; i < 2; i++) {
        if (e->unk50[i] == -1) {
            break;
        }
        k = TexCache_Find(e->unk50[i], g);
        if (k != -1) {
            e->unk68[i] = &D_800D9268[k];
        }
    }
    for (i = 0; i < 2; i++) {
        if (e->unk58[i] == -1) {
            break;
        }
        k = TexCache_Find(e->unk58[i], g);
        if (k != -1) {
            e->unk60[i] = &D_800D9268[k];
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
                if (gPtxSlots[i].unk68[j] != NULL && gPtxSlots[i].unk68[j]->id == key) {
                    Ptx_UploadCluts(&gPtxSlots[i], which);
                    gPtxSlots[i].unk68[j] = NULL;
                }
            }
        } else {
            for (j = 0; j < 2; j++) {
                if (gPtxSlots[i].unk60[j] != NULL && gPtxSlots[i].unk60[j]->id == key) {
                    Ptx_UploadCluts(&gPtxSlots[i], which);
                    gPtxSlots[i].unk60[j] = NULL;
                }
            }
        }
    }
    return 1;
}
