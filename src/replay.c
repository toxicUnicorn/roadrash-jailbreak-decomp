#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "replay.h"

// .TOC table entry: route and offset–length pairs for two directions
// Запис таблиці .TOC: маршрут і пари зміщення–довжина для двох напрямків
typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ u32 off0;
    /* 0x08 */ s32 len0;
    /* 0x0C */ u32 off1;
    /* 0x10 */ s32 len1;
} TocEnt;

// STREAM<N>.TOC header (the same base as DataHdr)
// Заголовок STREAM<N>.TOC (та сама основа, що й DataHdr)
typedef struct {
    /* 0x00 */ u8 pad0[0xC];
    /* 0x0C */ s32 count;
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ TocEnt* P32 ents;
} TocHdr;


TocHdr* P32 gReplayToc;
s32 gReplayFd;
void* P32 gReplayBuf;
u32* P32 gReplaySectionTbl;
ReplayStrm* P32 gReplayCur;

extern s32 gReplayStart;
extern s32 gReplayPlayer;
u32 gReplayFileSize; // size of the stream file STREAM<N>.STR / розмір файлу потоку STREAM<N>.STR
extern char gFmtStreamFile[]; // "%s%d%s"
extern char gStrStream[]; // "STREAM"
extern char gExtToc[]; // ".TOC"
extern char gExtRls[]; // ".RLS"
extern char gExtStr[]; // ".STR"
s32 File_LoadReloc(char* name);

// Opens the replay files STREAM<N>.TOC/.RLS/.STR for N players
// Відкриває файли повтору STREAM<N>.TOC/.RLS/.STR для N гравців
void Replay_OpenFiles(void) {
    char name[16];

    sprintf(name, gFmtStreamFile, gStrStream, gGameState->numPlayers, gExtToc);
    TrackData_Load((DataHdr* P32*)&gReplayToc, name);
    sprintf(name, gFmtStreamFile, gStrStream, gGameState->numPlayers, gExtRls);
    if (!File_LoadReloc(name)) {
        gReplaySectionTbl = NULL;
    }
    gReplaySections[1] = NULL;
    gReplaySections[0] = NULL;
    sprintf(name, gFmtStreamFile, gStrStream, gGameState->numPlayers, gExtStr);
    gReplayFd = Strm_OpenFile(name);
    gReplayStart = 0;
    gReplayFileSize = File_SizeFd(gReplayFd);
    Replay_Select(0);
    Replay_ResetCur();
    Replay_Select(1);
    Replay_ResetCur();
    gReplayPlayer = 0;
}

// Binds track stream i to a racer
// Прив'язує потік траси i до гонщика
void Replay_SetRacer(s32 i, s32 v) {
    gReplays[i].racer = (Racer*)(u32)v;
}

// Sets route id, position pos and direction dir for all players in the replay
// Ставить усім гравцям у повторі маршрут id, позицію pos і напрям dir
void Replay_SetRoutePos(s32 id, s32 pos, s32 dir) {
    u32 i;
    TrackSeg* r;

    for (i = 0; i < gGameState->numPlayers; i++) {
        Replay_Select(i);
        gReplayCur->segId = id;
        gReplayCur->pos = pos;
        gReplayCur->dir = dir;
        gReplayCur->seg = TrackSeg_Get(gReplayCur->segId);
        gReplayCur->segLen = gReplayCur->seg->len >> 6;
        gReplayCur->nextSeg = gReplayCur->dir > 0 ? gReplayCur->seg->next : gReplayCur->seg->prev;
        ReplayPos_Store(&gReplayCur->stored);
    }
}

// Frees the stream buffers and closes the track file
// Звільняє буфери потоків і закриває файл траси
void Replay_CloseFiles(void) {
    if (gReplayToc != NULL) {
        Mem_Free(gReplayToc);
    }
    if (gReplayBuf != NULL) {
        Mem_Free(gReplayBuf);
        gReplayBuf = NULL;
        gReplaySectionTbl = NULL;
    }
    File_CloseFd(gReplayFd);
}

// Opens the track stream («race<players>_<course>.stp») for every player
// Відкриває потік траси («race<гравців>_<траса>.stp») для кожного гравця
void Replay_OpenAll(void) {
    char name[16];
    u32 i;

    sprintf(name, "race%d_%ld.stp", gGameState->numPlayers, gGameState->course);
    for (i = 0; i < gGameState->numPlayers; i++) {
        Replay_Select(i);
        Replay_Open(name);
    }
}

// Makes stream i current
// Робить потік i поточним
void Replay_Select(s32 i) {
    gReplayCur = &gReplays[i];
}

void Replay_UpdateRoute(void);
void Replay_HandleRequests(void);
void Replay_StreamUpdate(void);

// Frame step of the track streams of all players
// Крок потоків траси всіх гравців за кадр
void Replay_StepAll(void) {
    u32 i;

    for (i = 0; i < gGameState->numPlayers; i++) {
        Replay_Select(i);
        Replay_UpdateRoute();
        if (gReplayCur->segChanged != 0) {
            Blk_UpdateRouteDist(gReplayCur->segId, NULL, i);
        }
        Replay_HandleRequests();
        Replay_UnloadPassed();
        Replay_CheckSpace();
    }
    Replay_StreamUpdate();
}

// Stub: returns request x unchanged
// Заглушка: повертає запит x без змін
s32 Replay_PassRequest(u32 x, SegRange* ent, s32 arg) {
    return x;
}

// Empty in the original
// В оригіналі порожня
void Replay_OnBlockEvicted(u32 x, s32 g) {
}

// Whether any of the players (and their opponents) has a negative result of Obj_UpdateSection
// Чи є серед гравців (і їхніх суперників) хтось із від'ємним результатом Obj_UpdateSection
u32 Racers_AnyNegScore(void) {
    u32 r = (u32)Obj_UpdateSection(gPlayer1Racer) >> 31;

    r |= (u32)Obj_UpdateSection((Racer*)&gPlayers[0]) >> 31;
    if (gGameState->numPlayers == 2) {
        r |= (u32)Obj_UpdateSection(gPlayer2Racer) >> 31;
        r |= (u32)Obj_UpdateSection((Racer*)&gPlayers[1]) >> 31;
    }
    return r;
}

// Replay_CmpRange for player i (temporarily switches gReplayCur): 0 — inside, 1 — ahead, -1 — behind or not found
// Replay_CmpRange для гравця i (тимчасово перемикає gReplayCur): 0 — усередині, 1 — попереду, -1 — позаду або не
// знайдено
s32 Replay_CmpRangeFor(s32 unused, SegRange* b, s32 i) {
    s32 prev = gReplayCur->idx;
    s32 r;

    Replay_Select(i);
    r = Replay_CmpRange(unused, b);
    Replay_Select(prev);
    return r;
}


// If list l has an entry for the current route of stream idx, takes the position where the block ends and the distance
// to it
// Якщо у списку l є запис для поточного маршруту потоку idx, бере позицію кінця блока та відстань до неї
void Replay_ApplyEnt6List(SegRangeList* l, s32 idx) {
    ReplayStrm* r = &gReplays[idx];
    s32 i;
    s32 v;
    s32 d;

    for (i = 0; i < 4; i++) {
        if (l->ent[i].id == r->segId) {
            break;
        }
    }
    if (i < 4) {
        if (r->dir > 0) {
            v = l->ent[i].a;
        } else {
            v = l->ent[i].b;
        }
        r->blockEnd = v;
        if (r->dir > 0) {
            d = v - r->pos;
        } else {
            d = r->pos - v;
        }
        r->blockLeft = d;
    }
}

// Updates the replay state by the racer's route (only for a kind-0 route): id, position, direction,
// distance to the bound; near the section ends (40 units) toggles unk3C and sets event flags
// Оновлює стан повтору за маршрутом гонщика (лише для маршруту виду 0): id, позицію, напрям,
// відстань до межі; біля кінців ділянки (40 одиниць) перемикає unk3C і ставить прапорці подій
void Replay_UpdateRoute(void) {
    if (((u16*)&gReplayCur->racer->route.key)[1] != 0) {
        return;
    }
    gReplayCur->pos = ((s16*)&gReplayCur->racer->route.pos)[1];
    gReplayCur->segId = (u16)gReplayCur->racer->route.key;
    gReplayCur->dir = gReplayCur->racer->route.dir < 0 ? -1 : gReplayCur->racer->route.dir > 0;
    gReplayCur->blockLeft = gReplayCur->dir > 0 ? gReplayCur->blockEnd - gReplayCur->pos
                                              : gReplayCur->pos - gReplayCur->blockEnd;
    gReplayCur->segChanged = gReplayCur->segId != gReplayCur->stored.segId;
    gReplayCur->dirChanged = gReplayCur->stored.dir != gReplayCur->dir;
    if (gReplayCur->segChanged || gReplayCur->dirChanged) {
        gReplayCur->seg = TrackSeg_Get(gReplayCur->segId);
        gReplayCur->segLen = gReplayCur->seg->len >> 6;
        gReplayCur->nextSeg = gReplayCur->dir > 0 ? gReplayCur->seg->next : gReplayCur->seg->prev;
    }
    if (gReplayCur->unk3C) {
        if (gReplayCur->pos > 40 && gReplayCur->pos < gReplayCur->segLen - 40) {
            gReplayCur->unk3C = 0;
            gReplayCur->unk24 = 1;
        }
    } else if (gReplayCur->pos <= 40 || gReplayCur->pos >= gReplayCur->segLen - 40) {
        if (gReplayCur->segChanged || gReplayCur->dirChanged
            || (gReplayCur->pos - gReplayCur->stored.pos) * gReplayCur->dir >= 0) {
            gReplayCur->unk3C = 1;
            gReplayCur->unk28 = 1;
        }
    }
    ReplayPos_Store(&gReplayCur->stored);
}

// Stream over len bytes of file a from base
// Потік із len байтів файлу a від base
void Strm_Init(Strm* s, s32 a, u32 base, s32 len) {
    s->fd = a;
    s->pos = base;
    s->kind = 16;
    s->base = base;
    s->end = base + len;
    s->flags = 1;
}

// Lets the stream read on if there are free blocks and the file has not ended
// Дозволяє потоку читати далі, якщо є вільні блоки й файл не скінчився
void Replay_CheckSpace(void) {
    if (Blk_CountFree(gReplayCur->idx) && !(gReplayCur->strm.flags & 2)) {
        gReplayCur->hasSpace = 1;
    } else {
        gReplayCur->hasSpace = 0;
    }
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

s32 gReplayPlayer; // current replay player (0/1) / поточний гравець повтору (0/1)
s32 gReplayStart;

// If the current replay is inactive and the other one is active, switches to the other; then reads into the stream as
// many blocks as are missing up to five free slots, and remembers the stream position
// Якщо поточний повтор не активний, а інший активний, перемикається на інший; далі дочитує в потік стільки блоків,
// скільки бракує до п'яти вільних слотів, і запам'ятовує позицію потоку
void Replay_StreamUpdate(void) {
    s32 n;

    if (gReplays[gReplayPlayer].hasSpace == 0 && gReplays[gReplayPlayer ^ 1].hasSpace != 0) {
        gReplayPlayer ^= 1;
    }
    n = Clamp0(5 - gBlkTbl->numKind10, 5);
    Strm_QueueBlocks(&gReplays[gReplayPlayer].strm, n, 0, gReplayPlayer << 16);
    if (gReplays[gReplayPlayer].strm.pos != 0) {
        gReplayStart = gReplays[gReplayPlayer].strm.pos;
    }
}

// Unloads the blocks the player has left behind
// Вивантажує блоки, які гравець лишив позаду
void Replay_UnloadPassed(void) {
    Blk_UnloadPassed(gReplayCur->idx);
}

// No position
// Позиції немає
void ReplayPos_Clear(ReplayPos* v) {
    v->dir = 0;
    v->segId = -1;
    v->pos = -1;
}

// Stores the current position of the stream in v
// Зберігає поточну позицію потоку у v
void ReplayPos_Store(ReplayPos* v) {
    v->dir = gReplayCur->dir;
    v->segId = gReplayCur->segId;
    v->pos = gReplayCur->pos;
}

// Opens the replay stream: for unk38 == 0 — from table STREAM<N>.TOC by route unk48 (the
// offset–length pair depending on direction unk40), for 1 — from the start of the file
// Відкриває потік повтору: для unk38 == 0 — з таблиці STREAM<N>.TOC за маршрутом unk48 (пара
// зміщення–довжина залежно від напрямку unk40), для 1 — з початку файлу
void Replay_OpenStream(void) {
    s32 i;

    switch (gReplayCur->state) {
    case 0:
        for (i = 0; i < gReplayToc->count; i++) {
            if (gReplayToc->ents[i].id == gReplayCur->segId) {
                break;
            }
        }
        if (gReplayCur->dir > 0) {
            Strm_Init(&gReplayCur->strm, gReplayFd, gReplayToc->ents[i].off0, gReplayToc->ents[i].len0);
        } else {
            Strm_Init(&gReplayCur->strm, gReplayFd, gReplayToc->ents[i].off1, gReplayToc->ents[i].len1);
        }
        break;
    case 1:
        Strm_Init(&gReplayCur->strm, gReplayFd, 0, 0);
        break;
    }
    gReplayCur->blockLeft = 0;
    gReplayCur->blockEnd = (gReplayCur->dir < 1) << 16;
}

// Reads the whole stream file and converts table offsets into pointers; 1 — success
// Читає файл потоку цілком і перетворює зміщення таблиць на вказівники; 1 — успіх
s32 TrackData_Load(DataHdr* P32* out, char* name) {
    s32 fd = Strm_OpenFile(name);
    s32 size = File_SizeFd(fd);
    DataHdr* h = Mem_Alloc(size, 0);
    s32 n = File_ReadUnaligned(fd, (u8*)h, size, 0);

    File_CloseFd(fd);
    if (n < 0) {
        return 0;
    }
    *out = h;
    h->segs = (TrackSeg*)((u8*)h + (u32)h->segs);
    (*out)->junctions = (TrackJunction*)((u8*)h + (u32)(*out)->junctions);
    return 1;
}

ReplayJump* P32 gReplaySections[2];

// Handles the replay control requests (unk24, unk28, unk2C, unk30) and resets them
// Обробляє запити керування повтором (unk24, unk28, unk2C, unk30) і скидає їх
void Replay_HandleRequests(void) {
    if (gReplayCur->segChanged == 0 && gReplayCur->dirChanged == 0 && gReplayCur->unk28 == 0 && gReplayCur->unk24 == 0) {
        return;
    }
    switch (gReplayCur->state) {
        case 0:
            if (gReplayCur->dirChanged != 0) {
                Replay_OpenStream();
                if (gReplayCur->dir > 0) {
                    Replay_Seek(gReplaySections[gReplayCur->idx]->fwd);
                } else {
                    Replay_Seek(gReplaySections[gReplayCur->idx]->back);
                }
            } else if (gReplayCur->unk28 != 0) {
                gReplayCur->state = 1;
            } else if (gReplayCur->segChanged != 0) {
                gReplayCur->state = 1;
                gReplayCur->unk3C = 1;
            }
            break;
        case 1:
            if (gReplayCur->unk28 != 0) {
                gReplayCur->state = 0;
                Replay_OpenStream();
                return;
            }
            if (gReplayCur->unk24 != 0) {
                if (!(gReplayCur->strm.flags & 2)) {
                    gReplayCur->unk3C = 1;
                    return;
                }
                gReplayCur->state = 0;
                Replay_OpenStream();
            }
            break;
    }
    gReplayCur->unk24 = 0;
    gReplayCur->unk28 = 0;
    gReplayCur->dirChanged = 0;
    gReplayCur->segChanged = 0;
}

// Replay file header race%d_%ld.stp (0x28 bytes)
// Заголовок файлу повтору race%d_%ld.stp (0x28 байт)
typedef struct {
    /* 0x00 */ u8 pad0[0x14];
    /* 0x14 */ s32 off; // stream chunk / шматок потоку
    /* 0x18 */ s32 len;
    /* 0x1C */ u8 pad1C[0x24 - 0x1C];
    /* 0x24 */ s32 pos; // where to seek to / куди перемотати
} StpHdr;

// Opens the replay file of the current player, tries up to three times to fill the stream,
// then switches to the stream from the .TOC table; 0 — the file failed to open
// Відкриває файл повтору поточного гравця, до трьох разів пробує заповнити потік,
// далі переходить на потік за таблицею .TOC; 0 — файл не відкрився
s32 Replay_Open(char* name) {
    StpHdr h;
    s32 fd;
    s32 i;
    s32 key;

    fd = Strm_OpenFile(name);
    if (fd < 0 || File_ReadUnaligned(fd, (u8*)&h, sizeof(h), 0) < 0) {
        return 0;
    }
    Strm_Init(&gReplayCur->strm, fd, h.off, h.len);
    gReplayCur->state = 0;
    gReplayCur->unk20 = 1;
    key = gReplayCur->idx << 16;
    for (i = 0; i < 3; i++) {
        if (Strm_CheckEof(&gReplayCur->strm)) {
            break;
        }
        Strm_QueueBlocks(&gReplayCur->strm, 0x40, 0, key);
        Cd_WaitIdle(2);
        if (Cd_WaitIdle(2)) {
            Stream_Shutdown(2);
            Stream_Init();
        }
        Blk_ProcessNew();
    }
    gReplayCur->unk20 = 0;
    Strm_CheckEof(&gReplayCur->strm);
    File_CloseFd(fd);
    Replay_OpenStream();
    Replay_Seek(h.pos);
    return 1;
}

// Loads file name into a new buffer and converts the offset table after the 8-byte header
// (table size — in byte 4) into pointers
// Завантажує файл name у новий буфер і перетворює таблицю зміщень після 8-байтового заголовка
// (розмір таблиці — у байті 4) на вказівники
s32 File_LoadReloc(char* name) {
    s32 fd = Strm_OpenFile(name);
    s32 size;
    u8* buf;
    s32 n;
    u32* p;
    s32 i;
    s32 cnt;
    u32 base;

    if (fd < 0) {
        return 0;
    }
    size = File_SizeFd(fd);
    buf = Mem_Alloc(size, 0);
    n = File_ReadUnaligned(fd, buf, size, 0);
    File_CloseFd(fd);
    if (n < 0) {
        return 0;
    }
    p = (u32*)(buf + 8);
    gReplayBuf = buf;
    cnt = (u32)(buf[4] - 8) >> 2;
    gReplaySectionTbl = p;
    i = 0;
    if (cnt != 0) {
        base = (u32)buf;
        do {
            *p++ += base;
        } while (++i < cnt);
    }
    return 1;
}

// Resets the current stream
// Скидає поточний потік
void Replay_ResetCur(void) {
    gReplayCur->racer = NULL;
    gReplayCur->segChanged = 0;
    gReplayCur->unk3C = 0;
    gReplayCur->unk20 = 0;
    gReplayCur->segId = -1;
    gReplayCur->nextSeg = -1;
    gReplayCur->seg = NULL;
    gReplayCur->segLen = 0;
    gReplayCur->unk4C = 0;
    gReplayCur->unk28 = 0;
    gReplayCur->unk24 = 0;
    ReplayPos_Clear(&gReplayCur->stored);
    gReplayCur->blockLeft = 0;
    gReplayCur->blockEnd = 0;
    gReplayCur->hasSpace = 0;
}

// Moves the current stream to offset d, but not past its end
// Пересуває поточний потік на зміщення d, але не далі від кінця
void Replay_Seek(s32 d) {
    gReplayCur->strm.pos = gReplayCur->strm.base + d;
    if (gReplayCur->strm.end < gReplayCur->strm.pos) {
        gReplayCur->strm.pos = gReplayCur->strm.end;
    }
}

// Searches up to 4 segments e (end — id -1) for route gReplayCur->segId: 0 — position unk44 is inside the segment, 1 —
// the segment is still ahead in the direction of motion (unk40), -1 — passed or not found
// Шукає серед до 4 відрізків e (кінець — id -1) маршрут gReplayCur->segId: 0 — позиція unk44 усередині відрізка, 1 —
// відрізок ще попереду за напрямком руху (unk40), -1 — пройдено або не знайдено
s32 Replay_CmpRange(s32 unused, SegRange* e) {
    u32 i;
    s32 ret = -1;
    s16 id;

    i = 0;
    id = e->id;
    if (id != -1) {
        while (i < 4) {
            if (gReplayCur->segId == id) {
                break;
            }
            e++;
            i++;
            id = e->id;
            if (id == -1) {
                break;
            }
        }
    }
    if (i < 4 && gReplayCur->segId == e->id) {
        if (gReplayCur->pos >= e->a && gReplayCur->pos <= e->b) {
            ret = 0;
        } else if (gReplayCur->dir > 0) {
            ret = gReplayCur->pos < e->a ? 1 : -1;
        } else {
            ret = e->b < gReplayCur->pos ? 1 : -1;
        }
    } else {
        ret = -1;
    }
    return ret;
}
