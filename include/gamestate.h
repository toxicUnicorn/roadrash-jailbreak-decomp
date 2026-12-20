#ifndef GAMESTATE_H
#define GAMESTATE_H

// gamestate.c types also needed by other TUs (gamestate.c function prototypes)
// Типи gamestate.c, потрібні й іншим TU (прототипи функцій gamestate.c)
#include "common.h"
#include "game.h"
#include "cddir.h"


// Panorama vertex: track segment id and height bounds
// Вершина панорами: id ділянки траси й межі по висоті
typedef struct {
    /* 0x0 */ s16 seg;
    /* 0x2 */ s16 y0;
    /* 0x4 */ s16 y1;
} PanoVert;

typedef struct ResElemLists ResElemLists;

// Slot of a registered 'PANO' object: obj — data, verts — 4 vertices, key — identifier (Pano_SelectSlot)
// Слот зареєстрованого об'єкта 'PANO': obj — дані, verts — 4 вершини, key — ідентифікатор (Pano_SelectSlot)
typedef struct {
    /* 0x0 */ ResElemLists* P32 obj;
    /* 0x4 */ PanoVert* P32 verts;
    /* 0x8 */ s32 key;
} PanoSlot;

// Panorama state (gPanoState): 110 strips, two per ent entry
// Стан панорами (gPanoState): 110 смуг, по дві на кожен запис ent
typedef struct {
    /* 0x000 */ s32 size; // state size (0x3048, Pano_Init) / розмір стану (0x3048, Pano_Init)
    /* 0x004 */ s32 segLen;
    /* 0x008 */ s32 seg;
    /* 0x00C */ s32 pos;
    /* 0x010 */ s16 cur;
    /* 0x012 */ s16 prev;
    /* 0x014 */ s16 curStrip;
    /* 0x016 */ s16 mode; // DecDCTin mode / режим DecDCTin
    /* 0x018 */ volatile s32 decodeState; // state probably polled by a callback (VSync/CD); volatile is evident from the nop in the jr slot / стан, який, імовірно, опитує колбек (VSync/CD); volatile видно з nop у слоті jr
    /* 0x01C */ s16 loaded;
    /* 0x01E */ s16 pending;
    /* 0x020 */ s16 scrollDir;
    /* 0x022 */ s16 numSlots; // number of loaded slots blocks / кількість завантажених блоків slots
    /* 0x024 */ s16 ringIdx;
    /* 0x026 */ s16 ringSize;
    /* 0x028 */ s16 nTiles; // tiles in the ring (Pano_BuildTiles) / плиток у кільці (Pano_BuildTiles)
    /* 0x02A */ s16 prevCol0;
    /* 0x02C */ s16 ringTop;
    /* 0x02E */ s16 ringBottom;
    /* 0x030 */ s16 col0;
    /* 0x032 */ s16 col1;
    /* 0x034 */ s16 ringLo; // first and last loaded ring columns out of 110 (count/acc) / перший і останній завантажені стовпці кільця з 110 (count/acc)
    /* 0x036 */ s16 ringHi;
    /* 0x038 */ s16 loX; // VRAM position of the ringLo column data (written from here going backwards) / позиція у VRAM даних стовпця ringLo (з неї пишуть, ідучи назад)
    /* 0x03A */ s16 loY;
    /* 0x03C */ s16 hiX; // VRAM position after the ringHi column data (written here going forwards) / позиція у VRAM за даними стовпця ringHi (сюди пишуть, ідучи вперед)
    /* 0x03E */ s16 hiY;
    /* 0x040 */ s16 colEnd[4]; // lower Y bound in VRAM for 64-pixel columns from gPanoVramX / нижня межа Y у VRAM для стовпців по 64 пікселі від gPanoVramX
    /* 0x048 */ u8 first[110];
    /* 0x0B6 */ u8 count[110];
    /* 0x124 */ s16 acc[110];
    /* 0x200 */ s16 total[110];
    /* 0x2DC */ s32* P32 chunk; // current compressed block (ent + 8) / поточний стиснений блок (ent + 8)
    /* 0x2E0 */ u8 pad2E0[4];
    /* 0x2E4 */ PanoSlot slots[20];
    /* 0x3D4 */ u8 pad3D4[4];
    // 0x3D8–0x4C3: 59 pointers to block sections (seg0, bits, unk3E0, …, ent), Pano_SelectSlot fills them in sequence
    // 0x3D8–0x4C3: 59 покажчиків на розділи блоку (seg0, bits, unk3E0, …, ent), Pano_SelectSlot заповнює їх підряд
    /* 0x3D8 */ u8* P32 seg0;
    /* 0x3DC */ u8* P32 bits;
    /* 0x3E0 */ u8* P32 unk3E0;
    /* 0x3E4 */ u8* P32 unk3E4;
    /* 0x3E8 */ u8* P32 ent[55];
    /* 0x4C4 */ u32 out[(0x3048 - 0x4C4) / 4]; // decompressed block (DecDCTout); from 0x2744 — TexUV tiles (Pano_BuildTiles) / розпакований блок (DecDCTout); з 0x2744 — плитки TexUV (Pano_BuildTiles)
} PanoState;
extern PanoState* P32 gPanoState;

typedef struct {
    /* 0x00 */ u8 pad0[8];
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ u8* P32 src;
    /* 0x18 */ s32 unk18;
    /* 0x1C */ union {
        struct {
            s16 w;
            s16 h;
        } s;
        s32 wh;
    } size;
    /* 0x20 */ s8 kind;
} HudSprite;

// Blinking: state stays set for `on` frames, then cleared for `off` frames
// Блимання: state увімкнено протягом on кадрів, потім вимкнено протягом off кадрів
typedef struct {
    /* 0x00 */ s32 last; // frame of the last toggle / кадр останнього перемикання
    /* 0x04 */ s32 on;
    /* 0x08 */ s32 off;
    /* 0x0C */ s32 count;
    /* 0x10 */ s32 state;
    /* 0x14 */ s32 start;
    /* 0x18 */ s32 delay;
    /* 0x1C */ s32 len;
} Blink;

#define MAGIC_PANO 0x50414E4F // 'PANO'

typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 padC;
    /* 0x10 */ ResElemLists* P32 obj;
} PanoInfo;

typedef struct {
    /* 0x0 */ s32 magic;
    /* 0x4 */ s32 pad4;
    /* 0x8 */ PanoInfo info;
} PanoHdr;

struct ResElemLists {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ u16 unk4;
    /* 0x6 */ u8 pad6[2];
    /* 0x8 */ s32 unk8;
    /* 0xC */ PanoHdr hdr;
};

// Resource array elements; so far only the fields copied by Res_CopyStateToOther are known
// Елементи масивів ресурсу; поки відомі лише поля, які копіює Res_CopyStateToOther
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u16 unk4;
    /* 0x06 */ u8 pad6[0x44 - 0x6];
} ResElem44;

typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u16 unk4;
    /* 0x06 */ u8 pad6[0x4C - 0x6];
} ResElem4C;

typedef struct {
    /* 0x00 */ u8 pad0[2];
    /* 0x02 */ u16 type; // 50 — special entry (its data is copied by ResElem_StoreForPlayer) / 50 — особливий запис (його дані копіює ResElem_StoreForPlayer)
    /* 0x04 */ u16 state;
    /* 0x06 */ u8 pad6[2];
    /* 0x08 */ s32 unk8;
    /* 0x0C */ u8 padC[2];
    /* 0x0E */ u16 unkE;
    /* 0x10 */ u16 unk10;
    /* 0x12 */ u16 unk12;
    /* 0x14 */ s32 unk14;
    /* 0x18 */ s32 unk18;
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ u8 pad20[0x40 - 0x20];
} ResElem40;

typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s16 id; // > 0 — entry number for Obj118_UpdateNearMask / > 0 — номер запису для Obj118_UpdateNearMask
    /* 0x06 */ u8 pad6[0x58 - 0x6];
} ResElem58;

// Resource header: counts and arrays. In the file, offsets from the start of the header
// are stored instead of pointers; Res_RelocateOffsets converts them
// Заголовок ресурсу: кількості й масиви. У файлі замість вказівників лежать зміщення від
// початку заголовка, їх перетворює Res_RelocateOffsets
typedef struct {
    /* 0x00 */ u16 counts[5];
    /* 0x0A */ u8 padA[0x24 - 0xA];
    /* 0x24 */ union {
        s32 offsets[5];
        struct {
            ResElem44* P32 a0;
            ResElem4C* P32 a1;
            ResElem40* P32 a2;
            ResElem58* P32 a3;
            ResElem40* P32 a4;
        } p;
    } tbl;
} ResHdr;

// Part of the PtxSlot slot from 0x4: resource (PtxHdr, off[0] after loading — ResHdr*) and id
// Частина слота PtxSlot від 0x4: ресурс (PtxHdr, off[0] після завантаження — ResHdr*) і id
typedef struct {
    /* 0x0 */ PtxHdr* P32 res;
    /* 0x4 */ s32 id;
} PtxRes;

typedef struct PartOwner PartOwner;

typedef struct {
    /* 0x0 */ PartOwner* P32 obj;
    /* 0x4 */ s32 arg;
} PartSlot;

struct PartOwner {
    /* 0x00 */ u8 pad0[0x34];
    /* 0x34 */ PartOwner* P32 owner;
    /* 0x38 */ PartSlot slots[2];
    /* 0x48 */ u8 unk48;
};

typedef struct {
    /* 0x000 */ u16 id; // 0 — free; otherwise 0xC0 + index / 0 — вільний; інакше 0xC0 + індекс
    /* 0x002 */ u8 unk2;
    /* 0x003 */ u8 mask; // one bit per player / біт на кожного гравця
    /* 0x004 */ s32 key;
    /* 0x008 */ u8 pad8[0xC - 0x8];
    /* 0x00C */ FixVec3 pos;
    /* 0x018 */ u8 pad18[0x94 - 0x18];
    /* 0x094 */ s16 unk94; // cleared when freed / скидається під час звільнення
    /* 0x096 */ u8 pad96[0x118 - 0x96];
} Obj118;

// Pool of kind-6 objects (0x800CD6A8; gRacerList[6]): gPool118Size Obj118 entries on the heap (Race_AllocBuffers in I)
// Пул об'єктів виду 6 (0x800CD6A8; gRacerList[6]): gPool118Size записів Obj118 у купі (Race_AllocBuffers в I)
typedef struct {
    /* 0x00 */ s32 used;
    /* 0x04 */ s32 firstFree;
    /* 0x08 */ s32 last;
    /* 0x0C */ s32 maxIdx; // gPool118Size − 1
    /* 0x10 */ s32 sideCount[3]; // active entries for side 0, side 1 and both (SlotQueues_Rebuild) / активних записів для сторони 0, сторони 1 і обох (SlotQueues_Rebuild)
    /* 0x1C */ Obj118* P32 items; // NULL — pool not allocated (the EXE also has a separate symbol D_800CD6C4) / NULL — пул не виділено (у EXE є й окремий символ D_800CD6C4)
} Pool118;
extern Pool118 gPoolObj118;

typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ u16 unk10;
    /* 0x12 */ u16 unk12;
    /* 0x14 */ u16 unk14;
    /* 0x16 */ u16 unk16;
    /* 0x18 */ s32 unk18;
} ResElemState;

// Digit image for the timer
// Зображення цифри для таймера
typedef struct {
    /* 0x0 */ u8 pad0[2];
    /* 0x2 */ u8 w;
    /* 0x3 */ u8 h;
    /* 0x4 */ s32 unk4;
    /* 0x8 */ u8 pad8[0x10 - 0x8];
} DigitImg;

// gamestate.c functions called by other TUs
// Функції gamestate.c, які викликають інші TU
void Blink_Update(Blink* b);
s32 Hud_DrawTime(s32 t, HudSprite* spr, DigitImg* digits);
s32 Model_SetVariant(Racer* r, s32 idx);
s32 Pano_Register(u8* buf, PanoVert* verts, s32 c);
s32 Pano_Unregister(ResElemLists* obj);
void Res_RelocateOffsets(PtxRes* arg0, s32 arg1);
void Sprite_SetImage(HudSprite* o, u8* src);
void Obj_AttachPart(PartOwner* owner, PartOwner* obj, s32 arg, s32 i);
void ResElem_StoreForPlayer(ResElem40* src, s32 arg1, s32 idx);
void RoutePos_Advance(RoutePos* start, RoutePos* pos, s32 delta);
PtxSlot* PtxSlot_FindOther(s32 id, s32 arg1);

#endif // GAMESTATE_H
