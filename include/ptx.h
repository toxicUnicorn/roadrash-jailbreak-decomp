#ifndef PTX_H
#define PTX_H

// PTX patches and textures: resource slots, the VRAM texture cache, palettes, texture placement in the VRAM grid
// (ptx.c, primbuf.c, sae.c)
// Патчі PTX і текстури: слоти ресурсів, кеш текстур у VRAM, палітри, розміщення текстур у сітці VRAM (ptx.c,
// primbuf.c, sae.c)
#include "common.h"
#include "game.h"
#include "main.h"
#include "fixmath.h"
#include "strmdata.h"
#include "route.h"

s32 TexCache_Drop(u32 key, s32 mode, s32 arg);

s32 TexCache_StoreBuf(u32 key, s32 buf, s32 kind, s32 half, s32 x, void* src, s32 g);

// Packs a number into a 16-bit key: bit 31 -> 15, bits 23..27 -> 10..14, bits 0..9
// Пакує номер у 16-бітний ключ: біт 31 -> 15, біти 23..27 -> 10..14, біти 0..9
#define PACK_KEY(x) ((((u32)(x) & 0x80000000) >> 16) | (((u32)(x) >> 13) & 0x7C00) | ((x) & 0x3FF))
// Inverse of PACK_KEY
// Зворотне до PACK_KEY
#define UNPACK_KEY(k) ((((k) & 0x8000) << 16) | (((k) & 0x7C00) << 13) | ((k) & 0x3FF))

// Resource subheader; after loading, the off[] fields become pointers
// Підзаголовок ресурсу; після завантаження поля off[] стають вказівниками
typedef struct PtxHdr {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u16 numFixed; // primitive groups of the first kind / груп примітивів першого виду
    /* 0x06 */ u16 numParts; // groups of the second kind / груп другого виду
    /* 0x08 */ s32 pos[3];
    /* 0x14 */ u8 pad14[0x20 - 0x14];
    /* 0x20 */ s32 off[8]; // offset from the resource start / зміщення від початку ресурсу
} PtxHdr;

typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ PtxHdr* P32 hdr;
    /* 0x08 */ s32 key;
    /* 0x0C */ u32 flags;
    /* 0x10 */ Mat mat; // rotation — Cam.view, t — position relative to the camera / поворот — Cam.view, t — положення щодо камери
    /* 0x30 */ s32 depth; // sort distance / відстань для сортування
    /* 0x34 */ s32 minZ; // nearest distance of the parts (PtxPart_Transform) / найближча відстань частин (PtxPart_Transform)
    /* 0x38 */ u32 partFlags; // flags, 4 bits each / прапорці по 4 біти
    /* 0x3C */ u8 pad3C[0x40 - 0x3C];
    /* 0x40 */ s32 dist; // second key for close depth values / друга ознака для близьких depth
    /* 0x44 */ s32 unk44;
    /* 0x48 */ u8 unk48;
    /* 0x49 */ u8 unk49;
    /* 0x4A */ u8 pad4A[2];
    /* 0x4C */ s32 ranges;
    /* 0x50 */ s32 texKeys0[2]; // id for which == 0 / id для which == 0
    /* 0x58 */ s32 texKeys1[2]; // id for which == 1 / id для which == 1
    /* 0x60 */ TexCacheEnt* P32 tex1[2]; // found gTexCache entries for unk58 / знайдені записи gTexCache для unk58
    /* 0x68 */ TexCacheEnt* P32 tex0[2]; // found gTexCache entries for unk50 / знайдені записи gTexCache для unk50
} PtxSlot;

// The part of a gPtxSlots entry starting at offset 0x04, which is what PtxItem_Cull receives
// Частина запису gPtxSlots від зміщення 0x04 — саме її отримує PtxItem_Cull
typedef struct {
    /* 0x00 */ PtxHdr* P32 hdr;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ u32 unk8;
    /* 0x0C */ Mat mat; // camera view; t — position relative to the camera / view камери; t — положення відносно камери
    /* 0x2C */ s32 depth;
    /* 0x30 */ s32 unk30;
    /* 0x34 */ u8 pad34[0x44 - 0x34];
    /* 0x44 */ u8 unk44; // PtxSlot.unk48
    /* 0x45 */ u8 unk45; // PtxSlot.unk49
} PtxItem;

void Ptx_UploadCluts(PtxSlot* e, s32 which);

extern PtxSlot gPtxSlots[];

// VRAM texture cache slot
// Слот кешу текстур у VRAM
typedef struct {
    /* 0x0 */ s32 key; // -1 — free / -1 — вільний
    /* 0x4 */ u16 val; // low 5 bits — number in gVramSlotIds / молодші 5 бітів — номер у gVramSlotIds
    /* 0x6 */ u16 hi;
} VramSlot;

extern VramSlot gVram0Slots[][3];

extern VramSlot gVram1Slots[][4];

// Part of PtxSlot from offset 4 (resource header and flags)
// Частина PtxSlot від зміщення 4 (заголовок ресурсу й прапорці)
typedef struct {
    /* 0x0 */ PtxHdr* P32 hdr;
    /* 0x4 */ s32 unk4;
    /* 0x8 */ s32 flags;
} PtxSlotTail;

s32 Ptx_SetAux(PtxHdr* P32* p, s32 v); // (*p)->off[7] = v
s32 TexCache_DropKind1(u32 x, s32 arg);
s32 TexCache_DropKind0(u32 x, s32 arg);
s32 Ptx_FindSlot(s32 id, s32 g);
s32 TexCache_StoreKind1(s32 a, u32 x, s32 c, s32 d, s32 e);
s32 TexCache_StoreKind0(s32 a, u32 x, s32 flag, s32 d, s32 e, s32 f);
s32 VramSlot_FindKey(s32 kind, s32 key, s32 g);
void VramSlot_Clear(s32 i, s32 kind, s32 g);
void PtxPrim_ClearLowUv(PtxSlotTail* unused, u16* p);
void PtxPrim_ClampCell(PtxSlotTail* unused, u8* p);
s32 PtxPrim_PackCell(PtxSlotTail* a, u8* p, s8* c);
u8 PtxSlot_HasTextures(PtxSlot* p);
void PtxPart_AddFlags(RouteMover* p, s32 i, u32 v);

s32 TexCache_Find(s32 id, s32 g);

void Ptx_AssignSlots(PtxSlot* e, s32 a, s32 g);

typedef struct {
    /* 0x00 */ s32 ids[12]; // gPtxSlots indices, -1 — empty / індекси gPtxSlots, -1 — порожньо
} PtxIdList;

extern PtxIdList gPtxDrawIds[2];

s32 Ptx_UpdateSectionModels(s32 g);

void Ptx_PrepareDraw(s32* count, s32 n, s32* ids, s32 pl);

void Ptx_SortByDepth(s32 n, s32* list, s32 g);

void Ptx_CalcVisibility(s32 n, PtxIdList* p, s32 g);

void PtxGrp_AssignSlots(s32 a, s32 g);
void PtxGrp_Prepare(s32 g);

// PTX primitive texture, filled by PtxTex_SetFromThreshold and PtxTex_SetFromLevel
// Текстура примітиву PTX, яку заповнюють PtxTex_SetFromThreshold і PtxTex_SetFromLevel
typedef struct {
    /* 0x0 */ u16 key; // bits 10..14 — kind (30 — placeholder palette) / біти 10..14 — вид (30 — палітра-заглушка)
    /* 0x2 */ u8 cell;
    /* 0x3 */ u8 pad3;
    /* 0x4 */ u16 uv;
    /* 0x6 */ u16 clut;
    /* 0x8 */ s8 dv;
} PtxTex;
void PtxTex_SetFromThreshold(PtxTex* t, s32* thr, TexCacheEnt* P32* tbl, s32 g);
void PtxTex_SetFromLevel(PtxTex* p, s32* lv, TexCacheEnt* P32* tbl, s32 g);

s32 Ptx_InitSlot(PtxSlot* o, s32* f, s32 unused);

s32 Ptx_DropKey(s32 key, s32 g);
s32 PtxGrp_Release(s32 id, s32 kind, s32 g);

// Texture placement in the VRAM grid (gTexLayouts, 8 bytes): start, step in cells and their count per row. The array
// itself is declared in the TUs that use it: TexGrid [][22] in the EXE, TexLayout [] in overlay I
// Розміщення текстури в сітці VRAM (gTexLayouts, 8 байтів): початок, крок по клітинках і їх кількість у рядку. Сам
// масив оголошено в TU, що ним користуються: TexGrid [][22] в EXE, TexLayout [] в оверлеї I
typedef struct {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ u8 cols;
    /* 0x5 */ u8 pad5;
    /* 0x6 */ u8 w;
    /* 0x7 */ u8 pad7;
} TexGrid;

// Texture placement for one player count: the same 22 slots as in VramLayout
// Розміщення текстур для однієї кількості гравців: ті самі 22 слоти, що й у VramLayout
typedef struct {
    /* 0x00 */ TexGrid slot[22];
} TexLayout;

// Block header in a texture file
// Заголовок блоку у файлі текстур
typedef struct {
    /* 0x00 */ u32 hdr; // type in the low byte, size in 16-byte blocks in the high bytes / тип у молодшому байті, у старших — розмір у 16-байтових блоках
    /* 0x04 */ u16 w;
    /* 0x06 */ u16 h;
    /* 0x08 */ u32 unk8;
    /* 0x0C */ u32 x : 12; // VRAM coordinates: x in bits 0–11 of word 0xC, y in bits 16–27 / координати у VRAM: x у бітах 0–11 слова 0xC, y у бітах 16–27
    u32 : 4;
    /* 0x0E */ u32 y : 12;
    u32 : 4;
} TimBlk;

#endif // PTX_H
