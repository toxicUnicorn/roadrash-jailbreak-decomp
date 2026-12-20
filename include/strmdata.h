#ifndef STRMDATA_H
#define STRMDATA_H

// Streamed race data: replays (race%d_%ld.stp), replay route sections and the track graph (replay.c, strmgrf.c)
// Потокові дані гонки: повтори (race%d_%ld.stp), ділянки маршруту для повтору й граф траси (replay.c,
// strmgrf.c)
#include "common.h"
#include "game.h"
#include "main.h"
#include "cdio.h"

// Segment of route `id`: positions from a to b (compared with gReplayCur->segId/unk44, see Replay_SetRoutePos)
// Відрізок маршруту з номером id: позиції від a до b (порівнюють із gReplayCur->segId/unk44, див. Replay_SetRoutePos)
typedef struct {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 a;
    /* 0x4 */ s16 b;
} SegRange;

// Route section for replay (0x20, tables gReplaySectionTbl by route id): forward and backward transition points, route
// segment range and up to 6 model keys (0xFFFF — end; bit 15, bits 10–14 and 0–9 — see Ptx_UpdateSectionModels)
// Ділянка маршруту для повтору (0x20, таблиці gReplaySectionTbl за id маршруту): точки переходу вперед і назад,
// відрізок маршруту range і до 6 ключів моделей (0xFFFF — кінець; біт 15, біти 10–14 і 0–9 — див.
// Ptx_UpdateSectionModels)
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 fwd;
    /* 0x08 */ s32 back;
    /* 0x0C */ SegRange range;
    /* 0x12 */ u16 keys[6];
    /* 0x1E */ u8 pad1E[2];
} ReplayJump;

extern ReplayJump* P32 gReplaySections[2]; // current section of each player / поточна ділянка кожного гравця
extern u32* P32 gReplaySectionTbl; // by route id — the first section (ReplayJump*) / за id маршруту — перша ділянка (ReplayJump*)

typedef struct {
    /* 0x00 */ s32 vramSlot;
    /* 0x04 */ s32 kind;
    /* 0x08 */ s32 id;
    /* 0x0C */ u8* P32 buf; // loaded texture data (TexCache_Save/Restore), NULL — none / завантажені дані текстури (TexCache_Save/Restore), NULL — немає
    /* 0x10 */ u8* P32 buf2; // lower half of the VRAM area (y + 0x80) / нижня половина області VRAM (y + 0x80)
    /* 0x14 */ s32 block;
    /* 0x18 */ SegRange ranges[4]; // end — id -1 (see Replay_CmpRange) / кінець — id -1 (див. Replay_CmpRange)
} TexCacheEnt;

extern TexCacheEnt gTexCache[];

void Replay_OpenFiles(void);

void Replay_CloseFiles(void);

void Replay_SetRoutePos(s32 id, s32 pos, s32 dir);

void Replay_OpenAll(void);

void Replay_StepAll(void);

u32 Racers_AnyNegScore(void);

typedef struct {
    /* 0x0 */ s32 segId;
    /* 0x4 */ s32 pos;
    /* 0x8 */ s32 dir;
} ReplayPos;

// Integer vector; Цілочисловий вектор
typedef struct {
    /* 0x0 */ s32 x;
    /* 0x4 */ s32 y;
    /* 0x8 */ s32 z;
} Vec3i;

// Replay record (race%d_%ld.stp files), one per player
// Запис повтору (файли race%d_%ld.stp), по одному на гравця
typedef struct {
    /* 0x00 */ s32 idx;
    /* 0x04 */ struct Racer* P32 racer; // racer the replay follows / гонщик, за яким іде повтор
    /* 0x08 */ Strm strm; // replay file stream / потік файлу повтору
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 segChanged;
    /* 0x30 */ s32 dirChanged;
    /* 0x34 */ s32 nextSeg;
    /* 0x38 */ s32 state; // 0 — read by the .TOC table, 1 — from the file start / 0 — читати за таблицею .TOC, 1 — з початку файлу
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 dir;
    /* 0x44 */ s32 pos;
    /* 0x48 */ s32 segId;
    /* 0x4C */ s32 unk4C;
    /* 0x50 */ ReplayPos stored;
    /* 0x5C */ struct TrackSeg* P32 seg;
    /* 0x60 */ s32 segLen;
    /* 0x64 */ s32 blockLeft;
    /* 0x68 */ s32 blockEnd;
    /* 0x6C */ s32 hasSpace;
    /* 0x70 */ u8 pad70[0x80 - 0x70];
} ReplayStrm;

// Fork branch: section and direction of travel along it
// Гілка розвилки: ділянка й напрям руху по ній
typedef struct {
    /* 0x0 */ s32 seg;
    /* 0x4 */ s32 dir;
} TrackLink;

// Track fork (node): node id and up to four branches
// Розвилка траси (вузол): id вузла й до чотирьох гілок
typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ u32 count;
    /* 0x08 */ TrackLink links[4];
} TrackJunction;

typedef struct TrackSeg {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u32 len;
    /* 0x08 */ s32 prev;
    /* 0x0C */ s32 next;
} TrackSeg;

// Data file header: table offsets, converted to pointers on load
// Заголовок файлу даних: зміщення таблиць, які під час завантаження перетворюють на вказівники
typedef struct {
    /* 0x00 */ u8 pad0[8];
    /* 0x08 */ s32 unk8;
    /* 0x0C */ u8 padC[0x14 - 0xC];
    /* 0x14 */ TrackJunction* P32 junctions;
    /* 0x18 */ TrackSeg* P32 segs;
} DataHdr;

extern ReplayStrm gReplays[];

extern volatile s32 D_80010000[];

s32 Replay_Open(char* name);

s32 Replay_CmpRange(s32 unused, SegRange* e);

void Replay_Select(s32 i);

extern u32 gReplayFileSize;

void Replay_OnBlockEvicted(u32 x, s32 g);

s32 Replay_CmpRangeFor(s32 a, SegRange* b, s32 i);

void Replay_SetRacer(s32 i, s32 v);
s32 Replay_PassRequest(u32 x, SegRange* ent, s32 arg);
void Strm_Init(Strm* s, s32 a, u32 base, s32 len);
void Replay_CheckSpace(void);
void Replay_UnloadPassed(void);
void ReplayPos_Clear(ReplayPos* v);
void ReplayPos_Store(ReplayPos* v);
s32 TrackData_Load(DataHdr* P32* out, char* name);
void Replay_ResetCur(void);
void Replay_Seek(s32 d);
void StreamGrf_Free(void);
TrackSeg* TrackSeg_Get(s32 i);
TrackJunction* TrackJunction_Get(s32 i);
s32 DataHdr_Relocate(DataHdr* h, s32 size);

#endif // STRMDATA_H
