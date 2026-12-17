#ifndef STRMDATA_H
#define STRMDATA_H

// Streamed race data: replays (race%d_%ld.stp), replay route sections and the track graph (replay.c, strmgrf.c)
// Потокові дані гонки: повтори (race%d_%ld.stp), ділянки маршруту для повтору й граф траси (replay.c,
// strmgrf.c)
#include "common.h"
#include "game.h"
#include "main.h"
#include "cdio.h"

// Segment of route `id`: positions from a to b (compared with gReplayCur->unk48/unk44, see Replay_SetRoutePos)
// Відрізок маршруту з номером id: позиції від a до b (порівнюють із gReplayCur->unk48/unk44, див. Replay_SetRoutePos)
typedef struct {
    /* 0x0 */ s16 id;
    /* 0x2 */ s16 a;
    /* 0x4 */ s16 b;
} Ent6;

// Route section for replay (0x20, tables D_8005B518 by route id): forward and backward transition points, route segment
// range and up to 6 model keys (0xFFFF — end; bit 15, bits 10–14 and 0–9 — see Ptx_UpdateSectionModels)
// Ділянка маршруту для повтору (0x20, таблиці D_8005B518 за id маршруту): точки переходу вперед і назад, відрізок
// маршруту range і до 6 ключів моделей (0xFFFF — кінець; біт 15, біти 10–14 і 0–9 — див. Ptx_UpdateSectionModels)
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 fwd;
    /* 0x08 */ s32 back;
    /* 0x0C */ Ent6 range;
    /* 0x12 */ u16 keys[6];
    /* 0x1E */ u8 pad1E[2];
} ReplayJump;

extern ReplayJump* P32 D_8005B508[2]; // current section of each player / поточна ділянка кожного гравця
extern u32* P32 D_8005B518; // by route id — the first section (ReplayJump*) / за id маршруту — перша ділянка (ReplayJump*)

typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 id;
    /* 0x0C */ u8* P32 buf; // loaded texture data (TexCache_Save/Restore), NULL — none / завантажені дані текстури (TexCache_Save/Restore), NULL — немає
    /* 0x10 */ u8* P32 buf2; // lower half of the VRAM area (y + 0x80) / нижня половина області VRAM (y + 0x80)
    /* 0x14 */ s32 unk14;
    /* 0x18 */ Ent6 unk18[4]; // end — id -1 (see Replay_CmpRange) / кінець — id -1 (див. Replay_CmpRange)
} Unk9268;

extern Unk9268 D_800D9268[];

void Replay_OpenFiles(void);

void func_800236C0(void);

void Replay_SetRoutePos(s32 id, s32 pos, s32 dir);

void func_80023714(void);

void func_800237B8(void);

u32 Racers_AnyNegScore(void);

typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ s32 unk4;
    /* 0x8 */ s32 unk8;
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
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34;
    /* 0x38 */ s32 unk38; // 0 — read by the .TOC table, 1 — from the file start / 0 — читати за таблицею .TOC, 1 — з початку файлу
    /* 0x3C */ s32 unk3C;
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44;
    /* 0x48 */ s32 unk48;
    /* 0x4C */ s32 unk4C;
    /* 0x50 */ Vec3i unk50;
    /* 0x5C */ struct TrackSeg* P32 unk5C;
    /* 0x60 */ s32 unk60;
    /* 0x64 */ s32 unk64;
    /* 0x68 */ s32 unk68;
    /* 0x6C */ s32 unk6C;
    /* 0x70 */ u8 pad70[0x80 - 0x70];
} Unk3478;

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

extern Unk3478 gReplays[];

extern volatile s32 D_80010000[];

s32 Replay_Open(char* name);

s32 Replay_CmpRange(s32 unused, Ent6* e);

void Replay_Select(s32 i);

extern u32 D_8005B510;

void func_80023868(u32 x, s32 g);

s32 Replay_CmpRangeFor(s32 a, Ent6* b, s32 i);

void func_800235B0(s32 i, s32 v);
s32 Replay_PassRequest(u32 x, Ent6* ent, s32 arg);
void Strm_Init(Strm* s, s32 a, u32 base, s32 len);
void func_80023C4C(void);
void func_80023D7C(void);
void func_80023DA4(Vec3i* v);
void func_80023DB8(Vec3i* v);
s32 TrackData_Load(DataHdr* P32* out, char* name);
void func_80024354(void);
void Replay_Seek(s32 d);
void func_800245B4(void);
TrackSeg* TrackSeg_Get(s32 i);
TrackJunction* TrackJunction_Get(s32 i);
s32 DataHdr_Relocate(DataHdr* h, s32 size);

#endif // STRMDATA_H
