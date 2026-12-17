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


TocHdr* P32 D_8005B4F8;
s32 D_8005B4FC;
void* P32 D_8005AE30;
u32* P32 D_8005B518;
Unk3478* P32 gReplayCur;

extern s32 D_8005B514;
extern s32 D_8005B500;
u32 D_8005B510; // size of the stream file STREAM<N>.STR / розмір файлу потоку STREAM<N>.STR
extern char D_8005AE38[]; // "%s%d%s"
extern char D_8005AE40[]; // "STREAM"
extern char D_8005AE48[]; // ".TOC"
extern char D_8005AE50[]; // ".RLS"
extern char D_8005AE58[]; // ".STR"
s32 File_LoadReloc(char* name);

// Opens the replay files STREAM<N>.TOC/.RLS/.STR for N players
// Відкриває файли повтору STREAM<N>.TOC/.RLS/.STR для N гравців
void Replay_OpenFiles(void) {
    char name[16];

    sprintf(name, D_8005AE38, D_8005AE40, gGameState->numPlayers, D_8005AE48);
    TrackData_Load((DataHdr* P32*)&D_8005B4F8, name);
    sprintf(name, D_8005AE38, D_8005AE40, gGameState->numPlayers, D_8005AE50);
    if (!File_LoadReloc(name)) {
        D_8005B518 = NULL;
    }
    D_8005B508[1] = NULL;
    D_8005B508[0] = NULL;
    sprintf(name, D_8005AE38, D_8005AE40, gGameState->numPlayers, D_8005AE58);
    D_8005B4FC = Strm_OpenFile(name);
    D_8005B514 = 0;
    D_8005B510 = File_SizeFd(D_8005B4FC);
    Replay_Select(0);
    func_80024354();
    Replay_Select(1);
    func_80024354();
    D_8005B500 = 0;
}

void func_800235B0(s32 i, s32 v) {
    gReplays[i].racer = (Racer*)(u32)v;
}

// Sets route id, position pos and direction dir for all players in the replay
// Ставить усім гравцям у повторі маршрут id, позицію pos і напрям dir
void Replay_SetRoutePos(s32 id, s32 pos, s32 dir) {
    u32 i;
    TrackSeg* r;

    for (i = 0; i < gGameState->numPlayers; i++) {
        Replay_Select(i);
        gReplayCur->unk48 = id;
        gReplayCur->unk44 = pos;
        gReplayCur->unk40 = dir;
        gReplayCur->unk5C = TrackSeg_Get(gReplayCur->unk48);
        gReplayCur->unk60 = gReplayCur->unk5C->len >> 6;
        gReplayCur->unk34 = gReplayCur->unk40 > 0 ? gReplayCur->unk5C->next : gReplayCur->unk5C->prev;
        func_80023DB8(&gReplayCur->unk50);
    }
}

void func_800236C0(void) {
    if (D_8005B4F8 != NULL) {
        Mem_Free(D_8005B4F8);
    }
    if (D_8005AE30 != NULL) {
        Mem_Free(D_8005AE30);
        D_8005AE30 = NULL;
        D_8005B518 = NULL;
    }
    File_CloseFd(D_8005B4FC);
}

void func_80023714(void) {
    char name[16];
    u32 i;

    sprintf(name, "race%d_%ld.stp", gGameState->numPlayers, gGameState->course);
    for (i = 0; i < gGameState->numPlayers; i++) {
        Replay_Select(i);
        Replay_Open(name);
    }
}

void Replay_Select(s32 i) {
    gReplayCur = &gReplays[i];
}

void Replay_UpdateRoute(void);
void Replay_HandleRequests(void);
void Replay_StreamUpdate(void);

void func_800237B8(void) {
    u32 i;

    for (i = 0; i < gGameState->numPlayers; i++) {
        Replay_Select(i);
        Replay_UpdateRoute();
        if (gReplayCur->unk2C != 0) {
            Blk_UpdateRouteDist(gReplayCur->unk48, NULL, i);
        }
        Replay_HandleRequests();
        func_80023D7C();
        func_80023C4C();
    }
    Replay_StreamUpdate();
}

// Stub: returns request x unchanged
// Заглушка: повертає запит x без змін
s32 Replay_PassRequest(u32 x, Ent6* ent, s32 arg) {
    return x;
}

void func_80023868(u32 x, s32 g) {
}

// Whether any of the players (and their opponents) has a negative result of func_8008B99C
// Чи є серед гравців (і їхніх суперників) хтось із від'ємним результатом func_8008B99C
u32 Racers_AnyNegScore(void) {
    u32 r = (u32)func_8008B99C(gPlayer1Racer) >> 31;

    r |= (u32)func_8008B99C((Racer*)&gPlayers[0]) >> 31;
    if (gGameState->numPlayers == 2) {
        r |= (u32)func_8008B99C(gPlayer2Racer) >> 31;
        r |= (u32)func_8008B99C((Racer*)&gPlayers[1]) >> 31;
    }
    return r;
}

// Replay_CmpRange for player i (temporarily switches gReplayCur): 0 — inside, 1 — ahead, -1 — behind or not found
// Replay_CmpRange для гравця i (тимчасово перемикає gReplayCur): 0 — усередині, 1 — попереду, -1 — позаду або не
// знайдено
s32 Replay_CmpRangeFor(s32 unused, Ent6* b, s32 i) {
    s32 prev = gReplayCur->idx;
    s32 r;

    Replay_Select(i);
    r = Replay_CmpRange(unused, b);
    Replay_Select(prev);
    return r;
}


void Replay_ApplyEnt6List(Ent6List* l, s32 idx) {
    Unk3478* r = &gReplays[idx];
    s32 i;
    s32 v;
    s32 d;

    for (i = 0; i < 4; i++) {
        if (l->ent[i].id == r->unk48) {
            break;
        }
    }
    if (i < 4) {
        if (r->unk40 > 0) {
            v = l->ent[i].a;
        } else {
            v = l->ent[i].b;
        }
        r->unk68 = v;
        if (r->unk40 > 0) {
            d = v - r->unk44;
        } else {
            d = r->unk44 - v;
        }
        r->unk64 = d;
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
    gReplayCur->unk44 = ((s16*)&gReplayCur->racer->route.pos)[1];
    gReplayCur->unk48 = (u16)gReplayCur->racer->route.key;
    gReplayCur->unk40 = gReplayCur->racer->route.dir < 0 ? -1 : gReplayCur->racer->route.dir > 0;
    gReplayCur->unk64 = gReplayCur->unk40 > 0 ? gReplayCur->unk68 - gReplayCur->unk44
                                              : gReplayCur->unk44 - gReplayCur->unk68;
    gReplayCur->unk2C = gReplayCur->unk48 != gReplayCur->unk50.unk0;
    gReplayCur->unk30 = gReplayCur->unk50.unk8 != gReplayCur->unk40;
    if (gReplayCur->unk2C || gReplayCur->unk30) {
        gReplayCur->unk5C = TrackSeg_Get(gReplayCur->unk48);
        gReplayCur->unk60 = gReplayCur->unk5C->len >> 6;
        gReplayCur->unk34 = gReplayCur->unk40 > 0 ? gReplayCur->unk5C->next : gReplayCur->unk5C->prev;
    }
    if (gReplayCur->unk3C) {
        if (gReplayCur->unk44 > 40 && gReplayCur->unk44 < gReplayCur->unk60 - 40) {
            gReplayCur->unk3C = 0;
            gReplayCur->unk24 = 1;
        }
    } else if (gReplayCur->unk44 <= 40 || gReplayCur->unk44 >= gReplayCur->unk60 - 40) {
        if (gReplayCur->unk2C || gReplayCur->unk30
            || (gReplayCur->unk44 - gReplayCur->unk50.unk4) * gReplayCur->unk40 >= 0) {
            gReplayCur->unk3C = 1;
            gReplayCur->unk28 = 1;
        }
    }
    func_80023DB8(&gReplayCur->unk50);
}

void Strm_Init(Strm* s, s32 a, u32 base, s32 len) {
    s->unk0 = a;
    s->pos = base;
    s->unk8 = 16;
    s->base = base;
    s->end = base + len;
    s->flags = 1;
}

void func_80023C4C(void) {
    if (Blk_CountFree(gReplayCur->idx) && !(gReplayCur->strm.flags & 2)) {
        gReplayCur->unk6C = 1;
    } else {
        gReplayCur->unk6C = 0;
    }
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

s32 D_8005B500; // current replay player (0/1) / поточний гравець повтору (0/1)
s32 D_8005B514;

// If the current replay is inactive and the other one is active, switches to the other; then reads into the stream as
// many blocks as are missing up to five free slots, and remembers the stream position
// Якщо поточний повтор не активний, а інший активний, перемикається на інший; далі дочитує в потік стільки блоків,
// скільки бракує до п'яти вільних слотів, і запам'ятовує позицію потоку
void Replay_StreamUpdate(void) {
    s32 n;

    if (gReplays[D_8005B500].unk6C == 0 && gReplays[D_8005B500 ^ 1].unk6C != 0) {
        D_8005B500 ^= 1;
    }
    n = Clamp0(5 - gBlkTbl->unk18, 5);
    Strm_QueueBlocks(&gReplays[D_8005B500].strm, n, 0, D_8005B500 << 16);
    if (gReplays[D_8005B500].strm.pos != 0) {
        D_8005B514 = gReplays[D_8005B500].strm.pos;
    }
}

void func_80023D7C(void) {
    Blk_UnloadPassed(gReplayCur->idx);
}

void func_80023DA4(Vec3i* v) {
    v->unk8 = 0;
    v->unk0 = -1;
    v->unk4 = -1;
}

void func_80023DB8(Vec3i* v) {
    v->unk8 = gReplayCur->unk40;
    v->unk0 = gReplayCur->unk48;
    v->unk4 = gReplayCur->unk44;
}

// Opens the replay stream: for unk38 == 0 — from table STREAM<N>.TOC by route unk48 (the
// offset–length pair depending on direction unk40), for 1 — from the start of the file
// Відкриває потік повтору: для unk38 == 0 — з таблиці STREAM<N>.TOC за маршрутом unk48 (пара
// зміщення–довжина залежно від напрямку unk40), для 1 — з початку файлу
void Replay_OpenStream(void) {
    s32 i;

    switch (gReplayCur->unk38) {
    case 0:
        for (i = 0; i < D_8005B4F8->count; i++) {
            if (D_8005B4F8->ents[i].id == gReplayCur->unk48) {
                break;
            }
        }
        if (gReplayCur->unk40 > 0) {
            Strm_Init(&gReplayCur->strm, D_8005B4FC, D_8005B4F8->ents[i].off0, D_8005B4F8->ents[i].len0);
        } else {
            Strm_Init(&gReplayCur->strm, D_8005B4FC, D_8005B4F8->ents[i].off1, D_8005B4F8->ents[i].len1);
        }
        break;
    case 1:
        Strm_Init(&gReplayCur->strm, D_8005B4FC, 0, 0);
        break;
    }
    gReplayCur->unk64 = 0;
    gReplayCur->unk68 = (gReplayCur->unk40 < 1) << 16;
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

ReplayJump* P32 D_8005B508[2];

// Handles the replay control requests (unk24, unk28, unk2C, unk30) and resets them
// Обробляє запити керування повтором (unk24, unk28, unk2C, unk30) і скидає їх
void Replay_HandleRequests(void) {
    if (gReplayCur->unk2C == 0 && gReplayCur->unk30 == 0 && gReplayCur->unk28 == 0 && gReplayCur->unk24 == 0) {
        return;
    }
    switch (gReplayCur->unk38) {
        case 0:
            if (gReplayCur->unk30 != 0) {
                Replay_OpenStream();
                if (gReplayCur->unk40 > 0) {
                    Replay_Seek(D_8005B508[gReplayCur->idx]->fwd);
                } else {
                    Replay_Seek(D_8005B508[gReplayCur->idx]->back);
                }
            } else if (gReplayCur->unk28 != 0) {
                gReplayCur->unk38 = 1;
            } else if (gReplayCur->unk2C != 0) {
                gReplayCur->unk38 = 1;
                gReplayCur->unk3C = 1;
            }
            break;
        case 1:
            if (gReplayCur->unk28 != 0) {
                gReplayCur->unk38 = 0;
                Replay_OpenStream();
                return;
            }
            if (gReplayCur->unk24 != 0) {
                if (!(gReplayCur->strm.flags & 2)) {
                    gReplayCur->unk3C = 1;
                    return;
                }
                gReplayCur->unk38 = 0;
                Replay_OpenStream();
            }
            break;
    }
    gReplayCur->unk24 = 0;
    gReplayCur->unk28 = 0;
    gReplayCur->unk30 = 0;
    gReplayCur->unk2C = 0;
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
    gReplayCur->unk38 = 0;
    gReplayCur->unk20 = 1;
    key = gReplayCur->idx << 16;
    for (i = 0; i < 3; i++) {
        if (func_80023300(&gReplayCur->strm)) {
            break;
        }
        Strm_QueueBlocks(&gReplayCur->strm, 0x40, 0, key);
        Cd_WaitIdle(2);
        if (Cd_WaitIdle(2)) {
            func_800229F4(2);
            func_800229B0();
        }
        Blk_ProcessNew();
    }
    gReplayCur->unk20 = 0;
    func_80023300(&gReplayCur->strm);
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
    D_8005AE30 = buf;
    cnt = (u32)(buf[4] - 8) >> 2;
    D_8005B518 = p;
    i = 0;
    if (cnt != 0) {
        base = (u32)buf;
        do {
            *p++ += base;
        } while (++i < cnt);
    }
    return 1;
}

void func_80024354(void) {
    gReplayCur->racer = NULL;
    gReplayCur->unk2C = 0;
    gReplayCur->unk3C = 0;
    gReplayCur->unk20 = 0;
    gReplayCur->unk48 = -1;
    gReplayCur->unk34 = -1;
    gReplayCur->unk5C = NULL;
    gReplayCur->unk60 = 0;
    gReplayCur->unk4C = 0;
    gReplayCur->unk28 = 0;
    gReplayCur->unk24 = 0;
    func_80023DA4(&gReplayCur->unk50);
    gReplayCur->unk64 = 0;
    gReplayCur->unk68 = 0;
    gReplayCur->unk6C = 0;
}

void Replay_Seek(s32 d) {
    gReplayCur->strm.pos = gReplayCur->strm.base + d;
    if (gReplayCur->strm.end < gReplayCur->strm.pos) {
        gReplayCur->strm.pos = gReplayCur->strm.end;
    }
}

// Searches up to 4 segments e (end — id -1) for route gReplayCur->unk48: 0 — position unk44 is inside the segment, 1 —
// the segment is still ahead in the direction of motion (unk40), -1 — passed or not found
// Шукає серед до 4 відрізків e (кінець — id -1) маршрут gReplayCur->unk48: 0 — позиція unk44 усередині відрізка, 1 —
// відрізок ще попереду за напрямком руху (unk40), -1 — пройдено або не знайдено
s32 Replay_CmpRange(s32 unused, Ent6* e) {
    u32 i;
    s32 ret = -1;
    s16 id;

    i = 0;
    id = e->id;
    if (id != -1) {
        while (i < 4) {
            if (gReplayCur->unk48 == id) {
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
    if (i < 4 && gReplayCur->unk48 == e->id) {
        if (gReplayCur->unk44 >= e->a && gReplayCur->unk44 <= e->b) {
            ret = 0;
        } else if (gReplayCur->unk40 > 0) {
            ret = gReplayCur->unk44 < e->a ? 1 : -1;
        } else {
            ret = e->b < gReplayCur->unk44 ? 1 : -1;
        }
    } else {
        ret = -1;
    }
    return ret;
}
