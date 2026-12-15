#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "trackobj.h"
#include "modelvar.h"
#include "trkload.h"
#include "gamestate.h"
#include "prim2d.h"
#include "ovl_i.h"

void func_8005BA9C(u8* p) {
    if (p[1] & 1) {
        Mem_Free(*(void**)(p + 8));
        Mem_Free(*(void**)(p + 4));
        p[1] = 0;
        *(s16*)(p + 2) = 0;
        *(s32*)(p + 4) = 0;
        p[0] = 0;
    }
}

s32 func_8005BAF8(u8* p) {
    u8 i;

    ModelHdr_RelocData(p);
    i = D_8006B890;
    p[0xE] = i;
    D_8006B6A0[i] = p;
    D_8006B890++;
    return 0;
}

// Converts the offset in field 0x14 into a pointer from the start of p (0 — NULL)
// Зміщення в полі 0x14 перетворює на вказівник від початку p (0 — NULL)
void ModelHdr_RelocData(u8* p) {
    *(u8**)(p + 0x14) = *(s32*)(p + 0x14) != 0 ? p + *(s32*)(p + 0x14) : NULL;
}

typedef struct {
    /* 0x0 */ u8 unk0;
    /* 0x1 */ u8 flags;
    /* 0x2 */ u16 count;
    /* 0x4 */ u8** list;
    /* 0x8 */ u8* buf;
} DmHdr;

// Walks the "tag, length" chunks in buf, registers each "DMD3" (func_8005BAF8) in D_8006B6A0 and copies this list into
// hdr (count, list in a new memory block), marks hdr as used (flags | 1, freed by func_8005BA9C) and returns 0
// Обходить фрагменти «тег, довжина» в buf, реєструє кожен «DMD3» (func_8005BAF8) у D_8006B6A0 і копіює цей список у hdr
// (count, list у новому блоці пам'яті), позначає hdr зайнятим (flags | 1, звільняє func_8005BA9C) і повертає 0
s32 Dmd_ParseChunks(DmHdr* hdr, u8* buf, u32 size) {
    u8* p;
    s32 i;

    D_8006B890 = 0;
    for (p = buf; (u32)(p - buf) < size;) {
        s32 len = *(s32*)(p + 4);

        if (*(s32*)p == 0x33444D44) {
            if (func_8005BAF8(p) == -1) {
                return -1;
            }
        }
        p += len;
    }
    hdr->flags |= 1;
    hdr->buf = buf;
    if (D_8006B890 > 0) {
        hdr->count = D_8006B890;
        hdr->list = Mem_Alloc(D_8006B890 * 4, 0);
        for (i = 0; i < hdr->count; i++) {
            hdr->list[i] = D_8006B6A0[i];
        }
    } else {
        hdr->count = 0;
        hdr->list = NULL;
    }
    return 0;
}

s32 func_8005BCA0(u8* p, s32 a) {
    func_8005BA9C((u8*)a);
    *(s32*)(p + 0x14) -= 1;
    return 0;
}

// Pool of DMD headers: items — an array of cap entries, used — how many of them are occupied
// Пул заголовків DMD: items — масив із cap записів, used — скільки з них зайнято
typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ DmHdr* items;
    /* 0x14 */ s32 used;
    /* 0x18 */ s32 cap;
} DmPool;

// Takes the first free header of the pool, loads file name and parses its DMD3 chunks into this header
// Займає перший вільний заголовок пулу, завантажує файл name і розбирає його фрагменти DMD3 у цей заголовок
DmHdr* DmPool_Load(DmPool* pool, char* name) {
    DmHdr* h = NULL;
    s32 i;
    u8* buf;
    s32 size;

    for (i = 0; i < pool->cap; i++) {
        if (!(pool->items[i].flags & 1)) {
            h = &pool->items[i];
            pool->used++;
            break;
        }
    }
    buf = NULL;
    File_LoadAllocOnDevice(name, gFileDevice, (void**)&buf, &size, 0);
    Dmd_ParseChunks(h, buf, size);
    return h;
}

void func_8005BD80(s32 i, s32 v) {
    if (D_800CE560[i][1] == -1) {
        D_800CE560[i][1] = v;
    }
}

// PKTC block entry: group k (index into D_800CE560) and a pair of values
// Запис блоку PKTC: група k (індекс у D_800CE560) і пара значень
typedef struct {
    s16 k;
    s16 pad2;
    u16 a;
    u16 b;
} PktcEnt;

typedef struct {
    u16 a;
    u16 b;
} PktcPair;

// PKTC block: pair i of each entry goes to position i of its group's list, group counter +1
// Блок PKTC: пара i кожного запису йде в позицію i списку його групи, лічильник групи +1
void Pktc_Parse(u8* p) {
    s32 i;
    s32 n = *(s32*)(p + 8);
    PktcEnt* e = (PktcEnt*)(p + 0xC);

    for (i = 0; i < n; i++) {
        ((PktcPair*)((E560*)D_800CE560)[e[i].k].unk4)[i].a = e[i].a;
        ((PktcPair*)((E560*)D_800CE560)[e[i].k].unk4)[i].b = e[i].b;
        ((E560*)D_800CE560)[e[i].k].unk0++;
    }
}

void func_8005BE40(void) {
    u8* p = D_800D4B88;
    s32 i;

    IdMaps_Init();
    for (i = 0; i < 7; i++) {
        ((E560*)D_800CE560)[i].unk2 = -1;
        ((E560*)D_800CE560)[i].unk0 = 0;
        ((E560*)D_800CE560)[i].unk4 = p;
        p += D_8006B49C[i] * 4;
    }
    Mem_Set32(gModelSets, 0, sizeof(gModelSets));
}

void ModelSets_FreeAll(void) {
    s32 i;

    for (i = 0; i < 50; i++) {
        if (gModelSets[i].id != 0) {
            ModelSet_Free(i);
        }
    }
    Mem_Set32(gModelSets, 0, sizeof(gModelSets));
}

void ModelSet_Free(s32 i) {
    s32 j;

    for (j = 0; j < gModelSets[i].count; j++) {
        Mem_Free(gModelSets[i].entries[j].parts);
    }
    Mem_Free(gModelSets[i].entries);
    if (gModelSets[i].extra != NULL) {
        Mem_Free(gModelSets[i].extra);
    }
    Mem_Set32(&gModelSets[i], 0, sizeof(ModelSet));
}

s32 ModelSet_Find(s32 id) {
    s32 i;

    for (i = 0; i < 50; i++) {
        if (gModelSets[i].id == id) {
            break;
        }
    }
    if (i == 50) {
        return -1;
    }
    return i;
}

void ModelSet_InitVar(s32 i) {
    s32 j;
    s32 r;
    ModelVar* e = gModelVars;
    s32 key = gModelSets[i].entries->def->key;

    for (j = 0; j < 34; j++, e++) {
        if (e->key == key) {
            break;
        }
    }
    if (j < 34) {
        r = j;
    } else {
        r = -1;
    }
    gModelSets[i].var = r;
}

s32 ModelSet_Alloc(s32 id, u8* p);
s32 ModelSet_AddDef(s32 id, ModelDef* e, s32 k);
s32 ModelSet_AddPart(s32 id, u8* e, s32 k, s32 m);
s32 ModelSet_SetPoint(s32 a, s32 v, s32 j);

// Registers a model from "tag, length, id" blocks: RMD3 — the model itself (ModelSet_Alloc, index into gModelSets),
// DOD3 — the object's next group (ModelSet_AddDef, only after RMD3), DPD3 — part of a group (ModelSet_AddPart), BBD3 —
// ModelSet_SetPoint.
// Buffer data stays with the model if keep; writes the model id from the RMD3 block into *cnt. Returns the index or -1
// Реєструє модель із блоків «тег, довжина, id»: RMD3 — сама модель (ModelSet_Alloc, індекс у gModelSets), DOD3 —
// наступна група об'єкта (ModelSet_AddDef, лише після RMD3), DPD3 — частина групи (ModelSet_AddPart), BBD3 —
// ModelSet_SetPoint.
// Буфер data лишається за моделлю, якщо keep; у *cnt записує id моделі з блоку RMD3. Повертає індекс або -1
s32 Model_Register(s32* cnt, u8* data, s32 size, s32 keep) {
    s32 id = 0;
    u8 have = 0;
    s32 grp = -1;
    s32 part = 0;
    u8* p = data;
    s32 idx = 0;

    while (p - data < size) {
        u32 tag = ((u32*)p)[0];
        s32 len = ((s32*)p)[1];
        s32 n = ((s32*)p)[2];

        switch (tag) {
        case 0x33444D52: // RMD3
            idx = ModelSet_Alloc(n, p);
            have = 1;
            if (idx == -1) {
                return -1;
            }
            id = n;
            p += 0x10;
            continue;
        case 0x33444F44: // DOD3
            grp++;
            part = 0;
            if (have) {
                if (ModelSet_AddDef(n, (ModelDef*)p, grp) == -1) {
                    return -1;
                }
            }
            break;
        case 0x33445044: // DPD3
            if (ModelSet_AddPart(n, p, grp, part) == -1) {
                return -1;
            }
            part++;
            break;
        case 0x33444242: // BBD3
            if (ModelSet_SetPoint(n, (s32)p, grp) == -1) {
                return -1;
            }
            break;
        }
        p += len;
    }
    if (keep) {
        gModelSets[idx].extra = data;
    } else {
        gModelSets[idx].extra = NULL;
    }
    *cnt = id;
    return idx;
}

s32 func_8005C298(char* name) {
    void* buf = NULL;
    s32 size;

    if (File_LoadAllocOnDevice(name, gFileDevice, &buf, &size, 0) < 0) {
        return -1;
    }
    if (*(s32*)buf == 0x5443454C) {
        ModelVar_LoadTim(buf);
    }
    Mem_Free(buf);
    return 0;
}

// Reads model file name into the slot buffer (gBlkTbl+0xA38); if it is a TCEL block — processes it and copies the rest
// into new memory. Registers the model (Model_Register) and its textures; returns the index into gModelSets or -1
// Читає файл моделі name у буфер слота (gBlkTbl+0xA38); якщо це блок TCEL — обробляє його й копіює решту в нову
// пам'ять. Реєструє модель (Model_Register) і її текстури; повертає індекс у gModelSets або -1
s32 ModelFile_Read(char* name, s32* size) {
    u8* buf = *(u8**)((u8*)gBlkTbl + 0xA38);
    s32 cnt;
    s32 i;

    if (File_ReadFileDeviceToBuf(name, gFileDevice, buf, size) < 0) {
        return -1;
    }
    if (*(s32*)buf == 0x5443454C) {
        s32 n = *size - *(s32*)(buf + 4);
        u8* m;

        ModelVar_LoadTim(buf);
        m = Mem_Alloc(n, 0);
        if (m == NULL) {
            return -1;
        }
        Mem_Copy32(m, buf + *(s32*)(buf + 4), n);
        i = Model_Register(&cnt, m, n, 1);
        if (i == -1) {
            return -1;
        }
    } else {
        i = Model_Register(&cnt, buf, *size, 1);
    }
    ModelSet_InitVar(i);
    func_8005BD80((gModelSets[i].entries->def->unkE & 0x78) >> 3, i);
    func_800303BC((gModelSets[i].entries->def->unkE & 0x78) >> 3, cnt, i);
    return i;
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B5E8);

extern char D_8005B630[];
extern char D_8005B638[];
extern char D_8005B640[];
extern char D_8005B648[];
extern char D_80052450[];
extern char* D_8006B4A4[];
s32 Models_Load(char* a, char* b);
u8* func_80064034(s32 k, s32 i);

// Loads the model set for difficulty a (D_8006B4A4[a], a ≤ 2; in mode 0x2C — 3 or 4 by unk48[0]), then the player
// models from unk48 in 6–8 or 15–17 that are not yet loaded (ModelSet_Find(k + 100)). Returns the error code of
// Models_Load, otherwise 0 (the result of ModelFile_Read is discarded). For the match: ret from else, n before p
// Завантажує набір моделей для складності a (D_8006B4A4[a], a ≤ 2; у режимі 0x2C — 3 чи 4 за unk48[0]), потім моделі
// гравців з unk48 у 6–8 або 15–17, яких ще немає (ModelSet_Find(k + 100)). Повертає код помилки Models_Load, інакше 0
// (результат ModelFile_Read відкидається). Для збігу: ret з else, n перед p
s32 Models_LoadForLevel(s32 a) {
    char geo[0x68];
    char tex[0x68];
    s32 size;
    s32 n = gGameState->numPlayers;
    char* p = geo;
    s32 r;
    s32 ret;
    s32 i;
    s32 k;

    if (a >= 3) {
        a = 2;
    }
    if (gGameState->raceMode == 0x2C) {
        a = gGameState->unk48[0] < 9 ? 3 : 4;
    }
    sprintf(geo, "%s%s%s", D_80052450, D_8006B4A4[a], D_8005B630);
    sprintf(tex, "%s%s%s", D_80052450, D_8006B4A4[a], D_8005B638);
    r = Models_Load(geo, tex);
    if (r != 0) {
        return r;
    }
    for (i = 0; i < n; i++) {
        k = gGameState->unk48[i];
        if ((u32)(k - 6) < 3 || (u32)(k - 15) < 3) {
            if (ModelSet_Find(k + 100) == -1) {
                sprintf(p, D_8005B640, D_8005243C, func_80064034(0, gGameState->unk48[i]), D_8005B648);
                r = ModelFile_Read(p, &size);
            }
        }
    }
    // Both branches give 0: the function always discards the ModelFile_Read error (as in the original)
    // Обидві гілки дають 0: помилку ModelFile_Read функція завжди відкидає (так в оригіналі)
    if (r != 0) {
        ret = 0;
    } else {
        ret = r;
    }
    return ret;
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B630);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B638);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B640);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B648);

extern char D_8005B630[];
extern char D_80052450[];
extern char* D_8006B4B8[];

// Race models: pedestrian ped01a.geo (when (gGameState->raceMode & 0x18) == 0), in mode 8 (except 0x2C) — only
// carSC.geo/.tex, otherwise cars "car<n:2><suffix by player count>…". Returns the number of successful loads
// (Models_Load returns 0 on success; carSC is not counted)
// Моделі гонки: пішохід ped01a.geo (коли (gGameState->raceMode & 0x18) == 0), у режимі 8 (крім 0x2C) — лише
// carSC.geo/.tex, інакше машини «car<n:2><суфікс за кількістю гравців>…». Повертає кількість успішних завантажень
// (Models_Load повертає 0 у разі успіху; carSC не враховується)
s32 RaceModels_Load(s32 n) {
    char num[4];
    char buf[100];
    char buf2[100];
    s32 ok = 0;
    s32 np = gGameState->numPlayers;

    num[2] = 0;
    num[0] = '0' + n / 10;
    num[1] = '0' + n % 10;
    if (!(*(s32*)&gGameState->raceMode & 0x18)) {
        sprintf(buf, "%s%s", D_80052450, "ped01a.geo");
        ok = Models_Load(buf, 0) == 0;
    }
    if ((*(s32*)&gGameState->raceMode & 0x18) == 8 && gGameState->raceMode != 0x2C) {
        sprintf(buf, "%s%s", D_80052450, "carSC.geo");
        sprintf(buf2, "%s%s", D_80052450, "carSC.tex");
        Models_Load(buf, buf2);
        return ok;
    }
    sprintf(buf, "%s%s%s%s%s", D_80052450, "car", num, D_8006B4B8[np - 1], D_8005B630);
    if (Models_Load(buf, 0) == 0) {
        ok++;
    }
    return ok;
}

extern char D_8005B638[];

// Loads the hazard model "<directory>hazard<n>.GEO" with textures "….TEX" (Models_Load); in mode (gGameState->raceMode
// & 0x18) == 8 always takes hazard0. Returns 1 if the model is loaded, otherwise 0
// Завантажує модель перешкоди «<каталог>hazard<n>.GEO» з текстурами «….TEX» (Models_Load); у режимі
// (gGameState->raceMode & 0x18) == 8 завжди бере hazard0. Повертає 1, якщо модель завантажено, інакше 0
s32 Hazard_Load(s32 n) {
    static const char fmt[] = "%s%s%s%s";
    static const char hz[8] = "hazard\0\t"; // the tail after NUL is garbage from the original's rodata / хвіст після NUL — сміття з rodata оригіналу
    s32 r = 0;
    char num[8];
    char geo[0x68];
    char tex[0x68];

    if ((GS_FLAGS_WORD(gGameState) & 0x18) == 8) {
        n = 0;
    }
    num[1] = 0;
    num[0] = n % 10 + '0';
    sprintf(geo, fmt, D_80052450, hz, num, D_8005B630);
    sprintf(tex, fmt, D_80052450, hz, num, D_8005B638);
    if (Models_Load(geo, tex) == 0) {
        r = 1;
    }
    return r;
}

// Walks the "tag, length" blocks in the buffer and passes the known ones (PKTC, TCEL, PBNK, PLST)
// to the corresponding handlers
// Обходить блоки «тег, довжина» у буфері й передає відомі (PKTC, TCEL, PBNK, PLST)
// відповідним обробникам
void Res_ParseChunks(u8* buf, s32 size) {
    u8* p;

    for (p = buf; p - buf < size;) {
        s32 len = *(s32*)(p + 4);

        switch (*(u32*)p) {
        case 0x504B5443:
            Pktc_Parse(p);
            break;
        case 0x5443454C:
            ModelVar_LoadTim(p);
            break;
        case 0x50424E4B:
            func_8005DA38(p);
            break;
        case 0x504C5354:
            PlayerPal_UploadRows(p);
            break;
        }
        p += len;
    }
}

// Loads resource file res (Res_ParseChunks, frees the buffer) and model file mdl: registers each RMD3 block as a model
// (Model_Register; keep = 1 only for the first) together with textures; the model buffer stays in memory. Returns 0 or
// -1
// Завантажує файл ресурсів res (Res_ParseChunks, буфер звільняє) і файл моделей mdl: кожен блок RMD3 реєструє як модель
// (Model_Register; keep = 1 лише для першої) разом із текстурами; буфер моделей лишається в пам'яті. Повертає 0 або -1
s32 Models_Load(char* mdl, char* res) {
    u8* buf;
    s32 size;
    s32 cnt;
    u8* p;
    s32 n;
    s32 i;
    s32 first;

    if (res != NULL) {
        if (File_LoadAllocOnDevice(res, gFileDevice, (void**)&buf, &size, 0) < 0) {
            return -1;
        }
        Res_ParseChunks(buf, size);
        Mem_Free(buf);
    }
    if (mdl != NULL) {
        if (File_LoadAllocOnDevice(mdl, gFileDevice, (void**)&buf, &size, 0) < 0) {
            return -1;
        }
        first = 1;
        for (p = buf; p - buf < size; p += n) {
            n = *(s32*)(p + 4);
            if (*(s32*)p == 0x33444D52) {
                i = Model_Register(&cnt, p, n, first);
                if (i < 0) {
                    Mem_Free(buf);
                    return -1;
                }
                ModelSet_InitVar(i);
                func_8005BD80((gModelSets[i].entries->def->unkE & 0x78) >> 3, i);
                func_800303BC((gModelSets[i].entries->def->unkE & 0x78) >> 3, cnt, i);
                first = 0;
            }
        }
    }
    return 0;
}

s32 ModelSet_Alloc(s32 id, u8* p) {
    s8 i;

    for (i = 0; i < 50; i++) {
        ModelSet* e = &gModelSets[i];

        if (e->id == 0) {
            e->id = id;
            e->count = p[0xC];
            e->entries = Mem_Alloc(e->count * 12, 0);
            Mem_Set32(e->entries, 0, 4);
            return i;
        }
    }
    return -1;
}

s32 ModelSet_AddDef(s32 id, ModelDef* e, s32 k) {
    s32 i;

    for (i = 0; i < 50; i++) {
        if (gModelSets[i].id == id) {
            gModelSets[i].entries[k].parts = Mem_Alloc(e->numBones << 2, 0);
            gModelSets[i].entries[k].def = e;
            e->unk20 = (u8*)e + (s32)e->unk20;
            e->groups = (u32*)((u8*)e + (s32)e->groups);
            if (e->unk28 != NULL) {
                e->unk28 = (u8*)e + (s32)e->unk28;
            } else {
                e->unk28 = NULL;
            }
            if (e->unk30 != NULL) {
                e->unk30 = (u8*)e + (s32)e->unk30;
            } else {
                e->unk30 = NULL;
            }
            if (e->unk2C != NULL) {
                e->unk2C = (u8*)e + (s32)e->unk2C;
            } else {
                e->unk2C = NULL;
            }
            return i;
        }
    }
    return -1;
}

s32 ModelSet_AddPart(s32 id, u8* e, s32 k, s32 m) {
    s32 i;
    ModelSet* t;

    for (i = 0; i < 50; i++) {
        if (gModelSets[i].id == id) {
            break;
        }
    }
    if (i == 50) {
        return -1;
    }
    ModelPart_RelocData(e);
    t = &gModelSets[i];
    t->entries[k].parts[e[0xD]] = e;
    if (k + 1 == t->count && m + 1 == t->entries[k].def->numBones) {
        t->ready = 1;
    }
    return 0;
}

// Same as ModelHdr_RelocData
// Те саме, що ModelHdr_RelocData
void ModelPart_RelocData(u8* p) {
    *(u8**)(p + 0x14) = *(s32*)(p + 0x14) != 0 ? p + *(s32*)(p + 0x14) : NULL;
}

s32 ModelSet_SetPoint(s32 a, s32 v, s32 j) {
    s32 k = ModelSet_Find(a);

    if (k != -1) {
        gModelSets[k].entries[j].point = (ModelPoint*)v;
        return 0;
    }
    return -1;
}

extern u8 D_800D82B0[];

// Sets camera i on buffer D_800D82B0 (and camera 1 every time on D_800D82B0 + 0x80): default parameters (0x4 = 0xED),
// identity view matrix, zero offset; then Gte_SetScreenDist(0xED) and Gte_SetCenter(0x180, 0xF0) for a 384×240 screen
// Ставить камеру i на буфер D_800D82B0 (а камеру 1 щоразу на D_800D82B0 + 0x80): типові параметри (0x4 = 0xED),
// одинична матриця view, нульовий зсув; далі Gte_SetScreenDist(0xED) і Gte_SetCenter(0x180, 0xF0) для екрана 384×240
void Cam_InitDefault(s32 i) {
    gCams[i] = (Cam*)D_800D82B0;
    gCams[1] = (Cam*)(D_800D82B0 + 0x80);
    *(s32*)((u8*)gCams[i] + 0x0) = 0;
    *(s32*)((u8*)gCams[i] + 0x4) = 0xED;
    *(s32*)((u8*)gCams[i] + 0x8) = 0x28;
    *(s32*)((u8*)gCams[i] + 0xC) = 0x7FFF;
    *(s32*)((u8*)gCams[i] + 0x2C) = *(s32*)((u8*)gCams[i] + 0x30) = *(s32*)((u8*)gCams[i] + 0x34) = 0x40;
    *(s16*)((u8*)gCams[i] + 0x5E) = 0;
    *(s16*)((u8*)gCams[i] + 0x60) = 0;
    *(s16*)((u8*)gCams[i] + 0x62) = 0;
    *(s16*)((u8*)gCams[i] + 0x66) = 0;
    *(s16*)((u8*)gCams[i] + 0x68) = 0;
    *(s16*)((u8*)gCams[i] + 0x6A) = 0;
    *(s16*)((u8*)gCams[i] + 0x5C) = 0x1000;
    *(s16*)((u8*)gCams[i] + 0x64) = 0x1000;
    *(s16*)((u8*)gCams[i] + 0x6C) = 0x1000;
    *(s32*)((u8*)gCams[i] + 0x70) = 0;
    *(s32*)((u8*)gCams[i] + 0x74) = 0;
    *(s32*)((u8*)gCams[i] + 0x78) = 0;
    Gte_SetScreenDist(*(s32*)((u8*)gCams[i] + 0x4));
    Gte_SetCenter(0x180, 0xF0);
}

void func_8005D010(void) {
}

// Seven id mapping tables: each takes its own part of gIdMapPool, base — the table's first id
// Сім таблиць відповідності id: кожна бере свою частину gIdMapPool, base — перший id таблиці
void IdMaps_Init(void) {
    s32 n = 0;
    s32 i;

    for (i = 0; i < 109; i++) {
        gIdMapPool[i] = -1;
    }
    gIdMaps[0].cap = 0;
    gIdMaps[0].count = 0;
    gIdMaps[0].base = 0;
    gIdMaps[0].tbl = NULL;
    gIdMaps[1].cap = 21;
    gIdMaps[1].count = 0;
    gIdMaps[1].base = 150;
    gIdMaps[1].tbl = &gIdMapPool[n];
    n += 21;
    gIdMaps[2].cap = 21;
    gIdMaps[2].count = 0;
    gIdMaps[2].base = 100;
    gIdMaps[2].tbl = &gIdMapPool[n];
    n += 21;
    gIdMaps[3].cap = 20;
    gIdMaps[3].count = 0;
    gIdMaps[3].base = 300;
    gIdMaps[3].tbl = &gIdMapPool[n];
    n += 20;
    gIdMaps[4].cap = 45;
    gIdMaps[4].count = 0;
    gIdMaps[4].base = 400;
    gIdMaps[4].tbl = &gIdMapPool[n];
    n += 45;
    gIdMaps[5].cap = 1;
    gIdMaps[5].count = 0;
    gIdMaps[5].base = 800;
    gIdMaps[5].tbl = &gIdMapPool[n];
    n += 1;
    gIdMaps[6].cap = 1;
    gIdMaps[6].count = 0;
    gIdMaps[6].base = 200;
    gIdMaps[6].tbl = &gIdMapPool[n];
}

void func_8005D130(u8* p) {
    s32 i;

    *(s32*)(p + 0x18) = 10;
    *(s32*)(p + 0x0) = 0;
    *(s32*)(p + 0x4) = 0;
    *(s32*)(p + 0xC) = 0;
    *(s32*)(p + 0x8) = 0;
    *(u8**)(p + 0x10) = D_800CF5D8;
    *(s32*)(p + 0x14) = 0;
    for (i = 0; i < *(s32*)(p + 0x18); i++) {
        u8* e = *(u8**)(p + 0x10) + i * 12;

        e[1] = 0;
        *(s16*)(e + 2) = 0;
        *(s32*)(e + 4) = 0;
        e[0] = 0;
    }
}

void func_8005D1A0(u8* p, s32 n) {
    s32 i;

    *(u8**)p = Mem_Alloc(n * 0x83C, 0);
    *(u8**)(p + 4) = Mem_Alloc(n * 60, 0);
    *(s32*)(p + 0xC) = n;
    *(s32*)(p + 8) = 0;
    for (i = 0; i < *(s32*)(p + 0xC); i++) {
        u8* e = *(u8**)p + i * 0x83C;
        u8* q = *(u8**)(p + 4) + i * 60;

        *(s32*)(e + 0x24) = 0;
        q[1] = 5;
        *(u8**)(e + 4) = q;
        *(s32*)(e + 8) = 5;
        *(s32*)(e + 0x6E0) = -1;
        *(s32*)(e + 0x6DC) = 0;
        *(s32*)(e + 0x2C) = 0;
    }
}

// Instance pool o (gInstPool): frees buffers o+0 and o+4 and calls func_8005BCA0 for entries o+0x10 (12 bytes each)
// with bit 0 in +1
// Пул екземплярів o (gInstPool): звільняє буфери o+0 і o+4 і викликає func_8005BCA0 для записів o+0x10 (по 12 байтів) з
// бітом 0 у +1
void InstPool_Free(u8* o) {
    s32 i;

    for (i = 0; i < *(s32*)(o + 0xC); i++) {
    }
    Mem_Free(*(void**)o);
    Mem_Free(*(void**)(o + 4));
    *(void**)o = NULL;
    *(void**)(o + 4) = NULL;
    for (i = 0; i < *(s32*)(o + 0x18); i++) {
        u8* e = *(u8**)(o + 0x10) + i * 12;

        if (e[1] & 1) {
            func_8005BCA0(o, (s32)e);
        }
    }
}

void func_8005D330(void) {
}

void func_8005D338(void) {
    if (gBlkTbl->unkA3C == 0) {
        gBlkTbl->unkA3C = 1;
        gBlkTbl->unkA38 = (s32)Mem_Alloc(gBlkTbl->numSlots << 14, 0);
    }
}

// Resets all numSlots slots of gBlkTbl: slot i gets the i-th 16 KB block of buffer unkA38
// Скидає всі numSlots слотів gBlkTbl: слот i дістає i-й блок на 16 КБ із буфера unkA38
void Blk_ResetAll(void) {
    BlkSlot* e = gBlkTbl->ent;
    u8* base = (u8*)gBlkTbl->unkA38;
    s32 i;

    for (i = 0; i < gBlkTbl->numSlots; i++, e++) {
        e->flags = 0;
        e->base = base;
        base += 0x4000;
        e->unk4 = i;
        e->buf = NULL;
        e->src = NULL;
        e->unk18 = NULL;
        e->unk20 = 0;
    }
}

void Blk_QueueClear(void) {
    gBlkTbl->qRead = 0;
    gBlkTbl->qWrite = 0;
    gBlkTbl->qCount = 0;
}

// Allocation of the 32 gBlkTbl slots: one player — 0..0x1D for itself and 0x1E..0x1F shared (2 spare), two — 16 each;
// then resets the counters, func_8005D338, Blk_ResetAll and Blk_QueueClear
// Розподіл 32 слотів gBlkTbl: один гравець — 0..0x1D собі й 0x1E..0x1F спільні (2 у запасі), двоє — по 16 кожному; далі
// скидає лічильники, func_8005D338, Blk_ResetAll і Blk_QueueClear
void Blk_Distribute(void) {
    if (gGameState->numPlayers == 1) {
        gBlkTbl->range[0].first = 0;
        gBlkTbl->range[0].last = 0x1D;
        gBlkTbl->range[1].first = gBlkTbl->range[1].last = 0;
        gBlkTbl->range[2].first = 0x1E;
        gBlkTbl->range[2].last = 0x1F;
        gBlkTbl->numSlots = 0x20;
        gBlkTbl->reserve = 2;
    } else {
        gBlkTbl->range[0].first = 0;
        gBlkTbl->range[0].last = 0xF;
        gBlkTbl->range[1].first = 0x10;
        gBlkTbl->range[1].last = 0x1F;
        gBlkTbl->range[2].first = gBlkTbl->range[2].last = 0;
        gBlkTbl->numSlots = 0x20;
        gBlkTbl->reserve = 0;
    }
    gBlkTbl->cnt2 = 0;
    gBlkTbl->unk4 = 0;
    gBlkTbl->unk8 = 0;
    gBlkTbl->cnt3 = 0;
    gBlkTbl->unk10 = gBlkTbl->numSlots;
    gBlkTbl->unk14 = 0;
    gBlkTbl->unk18 = 0;
    gBlkTbl->nPassed = 0;
    gBlkTbl->nCur = 0;
    gBlkTbl->nAhead = 0;
    gBlkTbl->unk1C = 0;
    func_8005D338();
    Blk_ResetAll();
    Blk_QueueClear();
}

void func_8005D500(void) {
    Blk_Distribute();
}

void func_8005D520(void) {
    if (gBlkTbl->unkA38 != 0) {
        Mem_Free((void*)gBlkTbl->unkA38);
    }
    gBlkTbl->unkA3C = 0;
}

#ifdef NON_MATCHING
// VertTbl_Alloc (ovl_i): 7 mismatches — the original computes the second address into a new register (v1), and lui
// takes a0.
// 2026-10-30: now 22 — after ba82491 (declarations in cddir.h instead of local extern void*) GCC keeps %hi(gVertCam) in
// s2 across the call; typed forms (Point16*) — the same 22.
// buf = Mem_Alloc(...) and computing from buf — the same 7; permuter (5 min) — only the hack new_var = &buf. Also did
// not help (2026-10-28): local p with +=, `n * 16 + base`, a/b for n·16 and n·4, ACB8 from ACB0, array u8[16]
// Allocates one buffer for n entries and splits it into three tables: 16, 4 and 1 byte per entry
// 2026-12-13: 22 → 7 with local p (pointer from Mem_Alloc): GCC no longer keeps %hi(gVertCam) in s2. The same as before
// remains: the original puts p + n·16 into a new register (v1) and leaves p in v0. Did not help: chained assignments, q
// = p + n·16, p += …, another write order (6–10)
// 2026-12-13 (wave 2): a/b for n·16 and n·4, p += n·16, q = p + n·16; q += n·4, gVertCam = p = …, via gVertCam without
// p (10, %hi in s2), q as Point16*, &p[n·16] — 6–10
// 2026-12-13 (wave 3): per the lreg dump local-alloc ties the sum p + n·16 to p (p dies in the addition) — hence v0; in
// the original the sum is in v1, i.e. p lives longer there or is not tied. Tried: p += n·16, a separate q (before and
// after the gVertCam write), chained gVertClip = (gVertSxy = …) + n·4, a/b with p += a; p += b, Point16* s and &s[n] —
// all 6
// 2026-12-13 (wave 6): gVertClip = p + n·16 + n·4, n·16 + p, p += n·16, &p[…], gVertCam + n·16 — 7…10
// 2026-12-13 (wave 7): p + (n·16 + n·4), p + n·20, &p[n·16 + n·4], &p[n·16] + n·4, (u8*)&gVertSxy[n], a/b with p + (a +
// b) — 7…19
// Checked against asm 2026-12-14: logic matches.
// VertTbl_Alloc (ovl_i): 7 розбіжностей — оригінал рахує другу адресу в новий регістр (v1), а lui бере a0.
// 2026-10-30: зараз 22 — після ba82491 (оголошення в cddir.h замість локальних extern void*) GCC тримає %hi(gVertCam) у
// s2 через виклик; типізовані форми (Point16*) — ті самі 22.
// buf = Mem_Alloc(...) і обчислення від buf — ті самі 7; permuter (5 хв) — лише хак new_var = &buf.
// Не допомогли також (2026-10-28): локальний p з +=, `n * 16 + base`, a/b для n·16 і n·4, ACB8 від ACB0, масив u8[16]
// Виділяє один буфер на n записів і ділить його на три таблиці: по 16, 4 і 1 байту на запис
// 2026-12-13: 22 → 7 з локальним p (покажчик з Mem_Alloc): GCC більше не тримає %hi(gVertCam) у s2. Лишилось те саме,
// що й раніше: оригінал кладе p + n·16 у новий регістр (v1), а p лишає у v0. Не допомогли: ланцюгові присвоєння, q = p
// + n·16, p += …, інший порядок записів (6–10)
// 2026-12-13 (хвиля 2): a/b для n·16 і n·4, p += n·16, q = p + n·16; q += n·4, gVertCam = p = …, через gVertCam без p
// (10, %hi у s2), q як Point16*, &p[n·16] — 6–10
// 2026-12-13 (хвиля 3): за дампом lreg local-alloc зв'язує суму p + n·16 з p (p вмирає в додаванні) — звідси v0; в
// оригіналі сума у v1, тобто p там живе довше або не зв'язується. Спробувано: p += n·16, окремий q (до й після запису
// gVertCam), ланцюгове gVertClip = (gVertSxy = …) + n·4, a/b з p += a; p += b, Point16* s і &s[n] — усі 6
// 2026-12-13 (хвиля 6): gVertClip = p + n·16 + n·4, n·16 + p, p += n·16, &p[…], gVertCam + n·16 — 7…10
// 2026-12-13 (хвиля 7): p + (n·16 + n·4), p + n·20, &p[n·16 + n·4], &p[n·16] + n·4, (u8*)&gVertSxy[n], a/b з p + (a +
// b) — 7…19
// Звірено з asm 2026-12-14: логіка збігається.
void VertTbl_Alloc(s32 n) {
    u8* p;

    p = Mem_Alloc(n * 16 + n * 4 + n, 0);
    gVertCam = p;
    gVertSxy = (Point16*)(p + n * 16);
    gVertClip = (u8*)gVertSxy + n * 4;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", VertTbl_Alloc);
#endif

void func_8005D5C4(void* p) {
    Mem_Free(p);
}

void func_8005D5E4(void) {
    D_8005B280 = 0;
    func_8005D968();
    TrackObj_ListInit();
}

void func_8005D610(void) {
}

void func_8005D618(u8* p) {
    Mem_Free(*(void**)(p + 4));
}

extern s32 D_8005B568[];
extern s32 gPtxCount;
extern s16 D_800D6162;
extern s32 D_8005AEE4;
extern s32 D_8005AEE8;

// Resets slots gPtxSlots, ids in D_800D9B80, texture cache D_800D9268 and tables D_800D7710/D_800D76D0 (texture page
// from gVramLayout) for n players; D_8005AEE4 = 3 for one player, 2 for two.
// The inner loop of the first block uses a separate counter k (with a shared j the slot pointer and the counter swap
// registers); e = &D_800D9268[i] in the loop over i — then &e->unk18 is computed from e, without a separate induction
// variable.
// Скидає слоти gPtxSlots, id у D_800D9B80, кеш текстур D_800D9268 і таблиці D_800D7710/D_800D76D0 (сторінка текстури з
// gVramLayout) для n гравців; D_8005AEE4 = 3 для одного гравця, 2 — для двох.
// Внутрішній цикл першого блоку — на окремому лічильнику k (зі спільним j покажчик слота й лічильник міняються
// регістрами); e = &D_800D9268[i] у циклі за i — тоді &e->unk18 рахується від e, без окремої індукційної змінної.
void Ptx_ResetAll(s32 n) {
    s32 i;
    s32 j;
    s32 k;
    Unk9268* e;

    for (i = 0; i < 24; i++) {
        gPtxSlots[i].id = -1;
        for (k = 0; k < 2; k++) {
            gPtxSlots[i].unk68[k] = NULL;
            gPtxSlots[i].unk60[k] = NULL;
            gPtxSlots[i].unk50[k] = -1;
            gPtxSlots[i].unk58[k] = -1;
        }
        gPtxSlots[i].unk8 = -1;
        gPtxSlots[i].unkC = 0;
        gPtxSlots[i].unk4C = 0;
        gPtxSlots[i].unk38 = 0;
    }
    for (i = 0; i < 12; i++) {
        for (j = 0; j < n; j++) {
            D_800D9B80[j].ids[i] = -1;
        }
    }
    D_8005B568[j] = 0;
    for (i = 0; i < 48; i++) {
        e = &D_800D9268[i];
        e->id = -1;
        e->buf = NULL;
        e->buf2 = NULL;
        e->unk0 = -1;
        e->unk14 = -1;
        Mem_Set32(e->unk18, -1, 0x18);
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < n; j++) {
            ((VramSlot*)D_800D7710[j])[i].key = -1;
            ((VramSlot*)D_800D7710[j])[i].val = ((((gVramLayout[n - 1].slot[j].page & 0xF) << 6) + ((i & 0xF) << 6)) & 0x3FF) >> 6;
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < n; j++) {
            ((VramSlot*)D_800D76D0[j])[i].key = -1;
            ((VramSlot*)D_800D76D0[j])[i].val = ((((gVramLayout[n - 1].slot[j + 2].page & 0xF) << 6) + (((i >> 1) & 0xF) << 6)) & 0x3FF) >> 6;
        }
    }
    gPtxCount = 0;
    D_800D6162 = 0x7800;
    D_8005AEE4 = n == 1 ? 3 : 2;
    D_8005AEE8 = 4;
}

void func_8005D8D0(void) {
    VertTbl_Alloc(0x4B0);
    Ptx_ResetAll(gGameState->numPlayers);
    NoiseTex_Generate(gGameState->numPlayers);
}

void func_8005D920(void) {
    func_8005D5C4(gVertCam);
    gVertCam = NULL;
    gVertSxy = NULL;
    gVertClip = NULL;
}

void func_8005D960(s32 a) {
}

void func_8005D968(void) {
    func_8005D960(0);
}

// Empty list of track objects: 20 free nodes without a successor
// Порожній список трасових об'єктів: 20 вільних вузлів без наступника
void TrackObj_ListInit(void) {
    s32 i;

    gTrackObjList.ent = gTrackObjNodes;
    gTrackObjList.unk4 = 0;
    gTrackObjList.unk8 = 0;
    gTrackObjList.unkC = 0;
    for (i = 0; i < 20; i++) {
        gTrackObjNodes[i].flags = 0;
        gTrackObjNodes[i].kind = 0;
        gTrackObjNodes[i].unk10 = 0;
        gTrackObjNodes[i].next = -1;
    }
    D_8005B360 = 0;
}

void ModelVar_LoadAll(void) {
    func_8005E848(gGameState->numPlayers);
    ObjTex_Load(gGameState->numPlayers);
}

void func_8005DA30(void) {
}

s32 func_8005DA38(u8* p) {
    Rect16 r[3]; // stack frame 0x30: the local buffer is larger than one Rect16, the rest is unused / кадр стеку 0x30: локальний буфер більший за один Rect16, решта не використовується
    u8* e;
    u8* t = D_80053254;

    r[0].w = *(u16*)(p + 0xC);
    r[0].h = *(u16*)(p + 0xE);
    e = &t[(gGameState->numPlayers - 1) * 0xB0];
    r[0].x = *(u16*)(e + 0x70) + 0x280;
    r[0].y = 0x200 - r[0].h;
    LoadImage(&r[0], (u32*)(p + 0x14));
    D_800D6118 = *(s16*)(p + 8);
    return 0;
}


extern ModelVarTbl gModelVarTbl;

// Uploads 128×1 pixels of data to VRAM into slot n (x — from entry D_80053254 for the current player count,
// y = 0x1FF - n / 3); n == -1 — the next slot from gModelVarTbl.cnt[4]. Returns n
// Вивантажує 128×1 пікселів data у VRAM у слот n (x — за записом D_80053254 для поточної кількості гравців,
// y = 0x1FF - n / 3); n == -1 — наступний слот із gModelVarTbl.cnt[4]. Повертає n
s32 VramRow_Upload(u32* data, s32 n) {
    Rect16 r;
    u8* e;
    u8* t;

    if (n == -1) {
        ModelVarTbl* s = &gModelVarTbl;

        n = s->cnt[4]++;
    }
    r.w = 0x80;
    r.h = 1;
    t = D_80053254;
    e = &t[(gGameState->numPlayers - 1) * 0xB0];
    r.x = *(u16*)(e + 0x70) + (n % e[0x74]) * e[0x76] + 0x280;
    r.y = 0x1FF - n / 3;
    LoadImage(&r, data);
    return n;
}

#ifdef NON_MATCHING
// PlayerPal_UploadRows (I): ~38 instructions — the original masks the type (andi 0xFF) after writing the byte, although
// the values are constants 0/1/2 (it seems the variable could be uninitialized on some path), and sets `m = 3` before
// computing c*3; the rest is a shift caused by this
// 2026-12-13: tried the type via s32 and u8 type = t (23 in the quick score, no andi), ternaries and if/else for the
// type (47) — GCC knows the value is 0–2 and does not mask; andi in the original points to a value of unknown range —
// 38
// 2026-12-13 (wave 2): 38 → 16 — the type is computed in s32 tt and only then u8 t = tt (loop registers matched), c3 =
// c * 3 shared by both branches, m = 3 before choosing c (then CSE does not substitute 3 into (c3 * 2 + m) << 8, as in
// the original). Remaining: andi 0xFF at t = tt (GCC knows via nonzero_bits that tt ∈ 0..2; the mask would mean tt is
// live on function entry), sllv instead of sll 1 (CSE takes 1 from the register of the comparison t == 1), li 3 before
// the branch merge, order of the loop tail. Did not help: three separate ifs for tt (77), else if (37), writing t and
// rereading D_8006B898[i][0] (50–72), m = 3 in both branches of the c choice (41)
// 2026-12-13 (wave 3): Ghidra: t = 0; if (k > 8) { t = 2; if (k - 9 < 9) t = 1; }, D_800D6118 is read at every step.
// Static inline u8 Kind_Of(k) gives andi 0xFF, but directly on the result (sb writes the masked v0, while the original
// writes raw v1) and shifts the s-registers — 39; inline returning s32 (16–18); parameter p in the role of t (22, andi
// moves to the comparisons) — 16
// Purpose: for each player by gGameState->unk48[i] (0–8 → kind 0, 9–17 → kind 1, otherwise 2) uploads to VRAM
// (VramRow_Upload, slots from D_800D6118) three rows of 0x100 bytes of data p + 0x14 chosen by color c, and writes
// entry D_8006B898[i] = {kind, c, 3, first slot}; at the end — three shared rows from p + 0x1214 into slots 0x2B–0x2D.
// Returns 0. Render: palettes (CLUT) in VRAM.
// Checked against asm 2026-12-14: logic matches.
// PlayerPal_UploadRows (I): ~38 інструкцій — оригінал маскує тип (andi 0xFF) після запису байта, хоча значення — сталі
// 0/1/2 (схоже, змінна могла бути неініціалізованою на якомусь шляху), і ставить `m = 3` перед обчисленням c*3; решта —
// зсув через це
// 2026-12-13: спробувано тип через s32 і u8 type = t (23 у швидкій оцінці, без andi), тернарні й if/else для типу (47)
// — GCC знає, що значення 0–2, і не маскує; andi в оригіналі вказує на значення невідомого діапазону — 38
// 2026-12-13 (хвиля 2): 38 → 16 — тип рахується в s32 tt і лише потім u8 t = tt (регістри циклу збіглися), c3 = c * 3
// спільне для обох гілок, m = 3 перед вибором c (тоді CSE не підставляє 3 у (c3 * 2 + m) << 8, як в оригіналі).
// Лишилось: andi 0xFF при t = tt (GCC за nonzero_bits знає, що tt ∈ 0..2; маска означала б, що tt живе на вході
// функції), sllv замість sll 1 (CSE бере 1 з регістра порівняння t == 1), li 3 до злиття гілок, порядок хвоста циклу.
// Не допомогли: три окремі if для tt (77), else if (37), запис t і перечитування D_8006B898[i][0] (50–72), m = 3 в обох
// гілках вибору c (41)
// 2026-12-13 (хвиля 3): Ghidra: t = 0; if (k > 8) { t = 2; if (k - 9 < 9) t = 1; }, D_800D6118 читається на кожному
// кроці. Static inline u8 Kind_Of(k) дає andi 0xFF, але одразу на результаті (sb пише замаскований v0, а в оригіналі —
// сирий v1) і зсуває s-регістри — 39; inline, що повертає s32 (16–18); параметр p у ролі t (22, andi переходить до
// порівнянь) — 16
// Призначення: для кожного гравця за gGameState->unk48[i] (0–8 → вид 0, 9–17 → вид 1, інакше 2) вивантажує в VRAM
// (VramRow_Upload, слоти з D_800D6118) три рядки по 0x100 байтів даних p + 0x14, обраних за кольором c, і пише запис
// D_8006B898[i] = {вид, c, 3, перший слот}; наприкінці — три спільні рядки з p + 0x1214 у слоти 0x2B–0x2D. Повертає 0.
// Рендер: палітри (CLUT) у VRAM.
// Звірено з asm 2026-12-14: логіка збігається.
typedef struct {
    /* 0x00 */ u8 pad0[0xA];
    /* 0x0A */ s8 unkA;
    /* 0x0B */ u8 padB[0x24 - 0xB];
} Sel24;

s32 PlayerPal_UploadRows(u8* p) {
    s32 n = D_800D6118;
    u8* data;
    u8* q;
    s32 i;
    s32 j;
    s32 k;
    u8 t;
    s32 tt;
    s32 c;
    s32 m;
    s32 c3;

    D_8006B898[1][3] = 0xFF;
    D_8006B898[0][3] = 0xFF;
    data = p + 0x14;
    for (i = 0; i < gGameState->numPlayers; i++) {
        k = gGameState->unk48[i];
        tt = 0;
        if (k >= 9) {
            tt = (u32)(k - 9) < 9 ? 1 : 2;
        }
        t = tt;
        D_8006B898[i][0] = t;
        if (t != 2) {
            m = 3;
            c = gGameState->numPlayers == 2 ? i : ((Sel24*)gPlayerRecs)[i].unkA;
            c3 = c * 3;
            if (t == 1) {
                q = data + ((c3 * 2 + m) << 8);
            } else {
                q = data + (c3 << 9);
            }
            for (j = 0; j < m; j++) {
                VramRow_Upload((u32*)q, n);
                n++;
                q += 0x100;
            }
            D_8006B898[i][0] = t;
            D_8006B898[i][1] = c;
            D_8006B898[i][2] = m;
            D_8006B898[i][3] = n - m;
        }
        D_800D6118 = n;
    }
    for (j = 0, q = data + 0x1200, n = 0x2B; j < 3; j++) {
        VramRow_Upload((u32*)q, n);
        n++;
        q += 0x100;
    }
    return 0;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", PlayerPal_UploadRows);
#endif

s32 func_8005DD9C(s32 i) {
    return D_8006B898[i][3];
}

#ifdef NON_MATCHING
// ModelVar_LoadTim (I): the original reads gGameState->numPlayers after p[0xC] (ours: the scheduler hoists it above the
// prologue), the diff does not line up due to the shift; the rest is not yet verified
// Purpose: loads a model variant texture from TIM (p + 0x18) into VRAM by kind p[0xC]: 1–3 and 4 — into slots
// gModelVarTbl.v/w (skips if key p[0x10] already exists or the table is full), computes tpage and the CLUT row (pal),
// loads the palette; 5 and 6 — into fixed entries fixed[0]/[1]. At the end DrawSync(0). Render: VRAM layout
// (gVramLayout), tpage, CLUT.
// Checked against asm 2026-12-14: logic matches.
// ModelVar_LoadTim (I): оригінал читає gGameState->numPlayers після p[0xC] (у нас планувальник піднімає його над
// прологом), через зсув diff не сходиться; решта ще не вивірена
// Призначення: завантажує текстуру варіанта моделі з TIM (p + 0x18) у VRAM за видом p[0xC]: 1–3 і 4 — у слоти
// gModelVarTbl.v/w (пропускає, якщо ключ p[0x10] уже є чи таблиця повна), рахує tpage і рядок CLUT (pal), завантажує
// палітру; 5 і 6 — у фіксовані записи fixed[0]/[1]. Наприкінці DrawSync(0). Рендер: розкладка VRAM (gVramLayout),
// tpage, CLUT.
// Звірено з asm 2026-12-14: логіка збігається.
extern s32 D_8005AE08[];
extern s32 D_8005AE10[];
void Tim_Load(TIM_IMAGE* img, u32* tim);
void DrawSync(s32 mode);
void ModelVar_LoadTim(void* buf) {
    u8* p = buf;
    Rect16 r;
    ModelVarTbl* s;
    ModelVar* v;
    u8* e;
    u8* t;
    u32* tim;
    s32 np;
    s32 i;
    s32 k;
    s32 m;
    s32 n;
    s32 y;

    np = gGameState->numPlayers;
    tim = (u32*)(p + 0x18);
    switch (p[0xC]) {
    case 1:
    case 2:
    case 3: {
        TIM_IMAGE img;

        for (i = 0; i < gModelVarTbl.cnt[0]; i++) {
            if (gModelVarTbl.v[i].key == *(u16*)(p + 0x10)) {
                return;
            }
        }
        s = &gModelVarTbl;
        if (s->cnt[0] >= D_8005AE08[np - 1]) {
            return;
        }
        v = &s->v[s->cnt[0]];
        Tim_Load(&img, tim);
        e = (u8*)&gVramLayout[np - 1];
        k = s->cnt[0] & 3;
        r.x = ((e[0x3A] & 0xF) << 6) + ((s->cnt[0] << 4) & 0x3C0);
        r.w = 0x40;
        r.h = 0x3C;
        y = k * 60;
        r.y = e[0x39] + ((e[0x3A] & 0x10) << 4) + y;
        v->key = p[0x10];
        v->unk1 = k;
        v->unk2 = 0;
        v->unk3 = y;
        v->tpage = 0x80 | (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk6 = r.x;
        LoadImage(&r, img.paddr);
        s->cnt[0]++;
        if (v->key == 0x74) {
            n = 0x2F;
        } else if (v->key == 0x95) {
            n = 0x2E;
        } else if (v->key == 0x97) {
            n = 0x29;
        } else {
            n = s->cnt[4];
        }
        t = &D_80053254[(np - 1) * 0xB0];
        r.w = 0x80;
        r.h = 1;
        r.y = 0x1FF - n / 3;
        r.x = *(u16*)(t + 0x70) + (n % t[0x74]) * t[0x76] + 0x280;
        v->pal = (r.y << 6) | ((r.x >> 4) & 0x3F);
        if (n == 0x2E || n == 0x2F || n == 0x29) {
            LoadImage(&r, img.caddr);
        }
        break;
    }
    case 4: {
        TIM_IMAGE img;

        for (i = 0; i < gModelVarTbl.cnt[1]; i++) {
            if (gModelVarTbl.w[i].key == *(u16*)(p + 0x10)) {
                return;
            }
        }
        s = &gModelVarTbl;
        np--;
        if (s->cnt[1] >= D_8005AE10[np]) {
            return;
        }
        v = &s->w[s->cnt[1]];
        Tim_Load(&img, tim);
        e = (u8*)&gVramLayout[np];
        k = s->cnt[1] & 7;
        m = s->cnt[1] & 1;
        r.x = ((e[0x2E] & 0xF) << 6) + ((s->cnt[1] << 3) & 0x3C0) + (m << 5);
        r.w = 0x20;
        r.h = 0x40;
        y = (k >> 1) << 6;
        r.y = e[0x2D] + ((e[0x2E] & 0x10) << 4) + y;
        v->key = p[0x10];
        v->unk1 = k;
        v->unk2 = m << 6;
        v->unk3 = y;
        v->tpage = 0x80 | (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk6 = r.x;
        LoadImage(&r, img.paddr);
        s->cnt[1]++;
        t = &D_80053254[np * 0xB0];
        n = s->cnt[4];
        r.w = 0x80;
        r.h = 1;
        r.y = 0x1FF - n / 3;
        r.x = *(u16*)(t + 0x70) + (n % t[0x74]) * t[0x76] + 0x280;
        v->pal = (r.y << 6) | ((r.x >> 4) & 0x3F);
        LoadImage(&r, img.caddr);
        s->cnt[4]++;
        break;
    }
    case 5:
        e = (u8*)&gVramLayout[np - 1];
        r.x = (e[0x46] & 0xF) << 6;
        r.w = 0x40;
        r.h = 0x20;
        r.y = e[0x45] + ((e[0x46] & 0x10) << 4);
        v = &gModelVarTbl.fixed[0];
        v->key = p[0x10];
        v->tpage = (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk1 = 0;
        v->unk2 = e[0x44] << 2;
        v->unk6 = r.x;
        v->unk3 = e[0x45];
        v->unk4 = (v->unk4 & 0xE004) | (((v->unk3 + ((e[0x46] & 0x10) << 4) + 0x1F) & 0x1FF) << 4) | 0xE;
        LoadImage(&r, tim);
        gModelVarTbl.cnt[2] = 1;
        break;
    case 6:
        e = (u8*)&gVramLayout[np - 1];
        r.x = (e[0x12] & 0xF) << 6;
        r.w = 0x40;
        r.h = 0xC0;
        r.y = e[0x11] + ((e[0x12] & 0x10) << 4);
        v = &gModelVarTbl.fixed[1];
        v->key = p[0x10];
        v->tpage = (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
        v->unk1 = 0;
        v->unk2 = e[0x10] << 2;
        v->unk6 = r.x;
        v->unk3 = e[0x11];
        v->unk4 = (v->unk4 & 0xE004) | (((v->unk3 + ((e[0x12] & 0x10) << 4) + 0xBF) & 0x1FF) << 4) | 0xE;
        LoadImage(&r, tim);
        gModelVarTbl.cnt[3] = 1;
        break;
    }
    DrawSync(0);
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", ModelVar_LoadTim);
#endif

// Loads the object textures "g_obj01.gtp" into VRAM and remembers their tpage
// Завантажує текстури об'єктів «g_obj01.gtp» у VRAM і запам'ятовує їхню tpage
s32 ObjTex_Load(s32 n) {
    Rect16 r;
    u32* buf;
    s32 size;
    u8* e;
    u8* t;

    if (File_LoadAllocOnDevice("DATA\\g_obj01.gtp", gFileDevice, (void**)&buf, &size, 0) < 0) {
        return -1;
    }
    t = (u8*)gVramLayout;
    e = &t[(n - 1) * 0x58];
    r.x = (e[0x22] & 0xF) << 6;
    r.y = D_800D6160.y = ((e[0x22] & 0x10) << 4) + e[0x21];
    r.w = 0x40;
    r.h = 0x80;
    LoadImage(&r, buf);
    Mem_Free(buf);
    D_800D6160.tpage = ((r.y & 0x100) >> 4) | ((r.x & 0x3FF) >> 6) | ((r.y & 0x200) << 2);
    return 0;
}

// Branchless clamp to 0..31
// Обмеження 0..31 без розгалужень
#define CLAMP31(v) ((v) + (((v) >> 31) & -(v)) + (((31 - (v)) >> 31) & (31 - (v))))

// Darkens the 16 colors of palette p (15-bit) by k in each channel, keeps the transparency bit
// Затемнює 16 кольорів палітри p (15 бітів) на k у кожному каналі, біт прозорості зберігає
void Pal_Darken(u16* p, s32 k) {
    s32 i;
    u16 c;

    for (i = 0; i < 16; i++) {
        c = p[i];
        p[i] = (c & 0x8000) | (CLAMP31(((c >> 10) & 0x1F) - k) << 10) | (CLAMP31(((c >> 5) & 0x1F) - k) << 5) |
             CLAMP31((c & 0x1F) - k);
    }
}

s32 Tim_LoadFile(char* name, void** buf, TIM_IMAGE* img);
extern ModelVar* D_8005B348;

// Loads TIM file name into VRAM into slot cnt[0] of the page from entry n of table gVramLayout (bytes 0x39/0x3A; slots
// 4 per column, step 60 rows) and fills model variant v[cnt[0]]: tpage, coordinates, pal = 0xFFFF; remembers it in
// D_8005B348. Returns 0, or -1 if the file failed to load
// Завантажує TIM-файл name у VRAM у слот cnt[0] сторінки з запису n таблиці gVramLayout (байти 0x39/0x3A; слоти по 4 у
// стовпці, крок 60 рядків) і заповнює варіант моделі v[cnt[0]]: tpage, координати, pal = 0xFFFF; запам'ятовує його в
// D_8005B348. Повертає 0 або -1, якщо файл не завантажився
s32 Tim_LoadToSlot(char* name, s32 n) {
    TIM_IMAGE img;
    Rect16 r;
    void* buf;
    ModelVarTbl* s = &gModelVarTbl;
    ModelVar* v = &gModelVarTbl.v[gModelVarTbl.cnt[0]];
    u8* e;
    u8* t;
    s32 k;
    s32 y;

    if (Tim_LoadFile(name, &buf, &img) != 0) {
        return -1;
    }
    t = (u8*)gVramLayout;
    e = &t[(n - 1) * 0x58];
    r.x = ((e[0x3A] & 0xF) << 6) + (s->cnt[0] >> 2 & 0xF) * 64;
    k = s->cnt[0] & 3;
    y = k * 60;
    r.y = e[0x39] + ((e[0x3A] & 0x10) << 4) + y;
    r.w = img.prect->w;
    r.h = img.prect->h;
    v->key = 0xFF;
    v->tpage = 0x80 | (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
    v->unk1 = k;
    v->unk2 = 0;
    v->unk3 = y;
    v->unk6 = r.x;
    LoadImage(&r, img.paddr);
    D_8005B348 = v;
    s->cnt[0]++;
    v->pal = 0xFFFF;
    Mem_Free(buf);
    return 0;
}

// Resets the model variant table gModelVarTbl: counters to zero, the first D_8005AE08[n - 1] entries of v and
// D_8005AE10[n - 1] entries of w and both fixed are marked free (key 0xFF); loads DATA\RimA1.tim into the first slot of
// v (cnt[0] = 0) on the VRAM page for n players
// Скидає таблицю варіантів моделей gModelVarTbl: лічильники в нуль, перші D_8005AE08[n - 1] записів v і D_8005AE10[n -
// 1] записів w та обидва fixed позначає вільними (key 0xFF); завантажує DATA\RimA1.tim у перший слот v (cnt[0] = 0) на
// сторінці VRAM для n гравців
extern s32 D_8005AE08[];
extern s32 D_8005AE10[];

void func_8005E848(s32 n) {
    ModelVarTbl* s = &gModelVarTbl;
    s32 i;

    s->cnt[0] = 0;
    s->cnt[1] = 0;
    s->cnt[2] = 0;
    s->cnt[3] = 0;
    s->cnt[4] = 0;
    gModelVars = s->fixed;
    for (i = 0; i < D_8005AE08[n - 1]; i++) {
        s->v[i].key = 0xFF;
    }
    for (i = 0; i < D_8005AE10[n - 1]; i++) {
        gModelVarTbl.w[i].key = 0xFF;
    }
    gModelVarTbl.fixed[0].key = 0xFF;
    gModelVarTbl.fixed[1].key = 0xFF;
    Tim_LoadToSlot("DATA\\RimA1.tim", n);
}

u32 func_8005E930(void) {
    u32 v = 0;
    s32 i;

    for (i = 0; i < 4; i++) {
        v <<= 4;
        while (!(v & 2)) {
            v |= ((u32)GetRCnt(0xF2000002) & 0xFF) >> 6;
        }
    }
    return v & 0xFFFF;
}

#ifdef NON_MATCHING
// NoiseTex_Generate (I): registers — the original keeps k in s6, the outer loop counter in fp, the table entry in s7,
// the buffer in s5 and sets r.h = 8 via s2; logic matches
// 2026-12-13 (wave 5): 50 → 45 — func_8005E930 returns u32 (v & 0xFFFF): no andi at the call; at the end a separate
// variable p = n - 1 (the original computes n - 1 without folding -1 into the address). Remaining: loop.c hoists m and
// k*2 out of the loop, and k*2 + k (the original only k*2 at 0x38(sp)) — hence registers s6/s7/fp; r.h = 8 via s2;
// order of the r.w/r.h writes at the end
// Purpose: generates in VRAM (slot 21 from gVramLayout[n - 1]) a 4-bit 96×32 noise texture (nibble 1 every other one,
// the rest — 2/3 from the GetRCnt counter via func_8005E930) and a 16-color palette next to it (the row above the
// texture). Render: procedural texture, VRAM.
// Checked against asm 2026-12-14: logic matches.
// NoiseTex_Generate (I): регістри — оригінал тримає k у s6, лічильник зовнішнього циклу в fp, запис таблиці в s7, буфер
// у s5 і ставить r.h = 8 через s2; логіка збігається
// 2026-12-13 (хвиля 5): 50 → 45 — func_8005E930 повертає u32 (v & 0xFFFF): у виклику немає andi; у кінці окрема змінна
// p = n - 1 (оригінал рахує n - 1, не згортаючи -1 в адресу). Лишилось: loop.c виносить із циклу за m і k*2, і k*2 + k
// (в оригіналі лише k*2 у 0x38(sp)) — звідси регістри s6/s7/fp; r.h = 8 через s2; порядок записів r.w/r.h у кінці
// Призначення: генерує в VRAM (слот 21 з gVramLayout[n - 1]) 4-бітну текстуру шуму 96×32 (nibble 1 через один, решта —
// 2/3 з лічильника GetRCnt через func_8005E930) і 16-кольорову палітру поруч (рядок над текстурою). Рендер: процедурна
// текстура, VRAM.
// Звірено з asm 2026-12-14: логіка збігається.
void NoiseTex_Generate(s32 n) {
    u32 buf[8];
    Rect16 r;
    s32 i;
    s32 j;
    s32 k;
    s32 m;
    s32 x;
    s32 p;

    for (j = 7; j >= 0; j--) {
        buf[j] = 0;
    }
    r.h = 8;
    r.w = 2;
    k = n - 1;
    r.y = gVramLayout[k].slot[21].y + ((gVramLayout[k].slot[21].page & 0x10) << 4) + 2;
    for (m = 0; m < 4; m++) {
        for (j = 0, x = 8; j < 24; j++, x += 2) {
            r.x = ((gVramLayout[k].slot[21].page & 0xF) << 6) + x;
            for (i = 0; i < 4; i++) {
                buf[i] = (func_8005E930() << 16) | 0x1111;
            }
            for (i = 4; i < 8; i++) {
                buf[i] = func_8005E930() | 0x11110000;
            }
            LoadImage(&r, buf);
        }
        r.y += 8;
    }
    buf[0] = 0x10000;
    buf[1] = 0x6F7B739C;
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = 0;
    buf[5] = 0;
    buf[6] = 0;
    buf[7] = 0;
    p = n - 1;
    r.x = ((gVramLayout[p].slot[21].page & 0xF) << 6) + 16;
    r.w = 16;
    r.h = 1;
    r.y = gVramLayout[p].slot[21].y + ((gVramLayout[p].slot[21].page & 0x10) << 4);
    LoadImage(&r, buf);
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", NoiseTex_Generate);
#endif

void func_8005EBDC(void) {
    s32 v = Views_GetCur();
    s32 r = -1;

    if (gGameState->numPlayers == 2) {
        r = v;
    }
    D_8005AD14 = r;
}

// Copies each player's rectangle (entry 104 in gPlayerStrips[i], fields +0x18..) into D_800D63E8 together with the
// center, passes the height of the first to func_8005ED4C and stores in D_800D6120 the Font_StrWidth results for
// strings D_8005B544[15..29]
// Копіює прямокутник кожного гравця (запис 104 у gPlayerStrips[i], поля +0x18..) у D_800D63E8 разом із центром, передає
// висоту першого в func_8005ED4C і зберігає в D_800D6120 результати Font_StrWidth для рядків D_8005B544[15..29]
typedef struct {
    u16 x, y, w, h, cx, cy;
} ViewBox;
typedef struct {
    u8 pad[0x18];
    u16 x, y, w, h;
} ViewSrc;
extern ViewBox D_800D63E8[];
extern s32 D_800D6120[];

void func_8005ED4C(s32 a);
void func_8005EC20(void) {
    s32 i;
    s32 j;
    ViewBox* d;
    ViewSrc* s;

    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        s = (ViewSrc*)&gPlayerStrips[i][104];
        d = &D_800D63E8[i];
        d->x = s->x;
        d->y = s->y;
        d->w = s->w;
        d->h = s->h;
        d->cx = s->x + (s->w >> 1);
        d->cy = s->y + (s->h >> 1);
    }
    func_8005ED4C(((ViewSrc*)&gPlayerStrips[0][104])->h << 16);
    for (j = 0; j < 15; j++) {
        D_800D6120[j] = Font_StrWidth(D_8005AD2C, D_8005B544[j + 15]);
    }
}

void func_8005ED4C(s32 a) {
    s32* p = &D_8005B234;

    if (a > 0) {
        *p = Fix_Div(a, 0xC80000);
    } else {
        *p = -Fix_Div(-a, 0xC80000);
    }
}

typedef struct {
    u16 a, b;
    u8 pad4[4];
} Unk49B0;
typedef struct {
    u8 pad0[6];
    u16 a;
    u8 pad8[2];
    u16 b;
    u8 padC[4];
} Unk45D0;
extern s32 D_8005B288[];
extern s32 D_8005B388;
extern u8 D_800D49B0[][8];
extern u8 D_800D45D0[][16];
extern s32 D_8005AD0C[2];
extern s32 D_8005ACDC;

// Strips_Alloc (I): allocates a buffer of Strip24 entries (110 per player, 0xF78 bytes) in gStripBuf, distributes it
// among the players (gPlayerStrips), resets tables D_800D49B0/D_800D45D0 and the entry fields, chooses D_8005AD14 for
// two players. Note: `e` is one variable in two roles (the Mem_Alloc result and the entry in the loop); without it GCC
// copies v0 into another register.
// Strips_Alloc (I): виділяє буфер записів Strip24 (110 на гравця, 0xF78 байтів) у gStripBuf, роздає його гравцям
// (gPlayerStrips), скидає таблиці D_800D49B0/D_800D45D0 і поля записів, вибирає D_8005AD14 для двох гравців. Примітка:
// `e` — одна змінна у двох ролях (результат Mem_Alloc і запис у циклі); без неї GCC копіює v0 в інший регістр.
void Strips_Alloc(void) {
    u8* p;
    Strip24* e;
    s32 i;
    s32 j;
    s32 v;
    s32 r;

#ifdef PC_PORT
    Port_HudClear(); // the old dashboard ranges / старі діапазони панелі приладів
#endif
    gStripBuf = e = Mem_Alloc(gGameState->numPlayers * 0xF78, 0);
    if (gStripBuf == NULL) {
        return;
    }
    p = gStripBuf;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        D_8005B288[i] = 0;
        gPlayerStrips[i] = (Strip24*)p;
        p += 0xF78;
    }
    D_8005B388 = 0;
    for (j = 0; j < 22; j++) {
        ((Unk49B0*)D_800D49B0[j])->b = 0xFFFF;
        ((Unk49B0*)D_800D49B0[j])->a = 0xFFFF;
    }
    for (j = 0; j < 62; j++) {
        ((Unk45D0*)D_800D45D0[j])->a = 0xFFFF;
        ((Unk45D0*)D_800D45D0[j])->b = 0xFFFF;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = gPlayerStrips[i];
        for (j = 0; j < 110; j++) {
            e[j].unk14 = 0;
            e[j].unk1E = 0;
            e[j].unk1C = 0;
        }
    }
    D_8005AD0C[1] = 0;
    D_8005AD0C[0] = 0;
    D_8005ACD8 = 1;
    D_8005ACDC = 0;
    func_8005EBDC();
    v = Views_GetCur();
    r = -1;
    if (gGameState->numPlayers == 2) {
        r = v;
    }
    D_8005AD14 = r;
}

// Loads the dashboard texture DASH1P.TEX (one player) or DASH2P.TEX into VRAM (0x3C0, 0), 0x40×0xD8.
// For the match: the names are static strings in the original's rodata order (2P, then 1P; GCC emits literals in the
// order branches are expanded); the variables for func_80030810 and the read are in a struct, and pad[2] (FAKE) only
// gives the frame the same 8 bytes after got as in the original (like unused[2] in func_80099D48 in G).
// Завантажує текстуру приладів DASH1P.TEX (один гравець) чи DASH2P.TEX у VRAM (0x3C0, 0), 0x40×0xD8.
// Для збігу: назви — статичні рядки в порядку rodata оригіналу (2P, потім 1P; GCC виводить літерали в порядку
// розгортання гілок); змінні для func_80030810 і читання — у структурі, а pad[2] (FAKE) лише дає кадру ті 8 байтів
// після got, що й в оригіналі (як unused[2] у func_80099D48 в G).
extern char D_8005B6F8[];
extern char D_8005B700[];

void Dash_LoadTex(void) {
    static const char tex2p[] = "DASH2P.TEX";
    static const char tex1p[] = "DASH1P.TEX";
    char name[0x80];
    Rect16 r;
    struct {
        u8* buf; // load buffer (func_80030810) / буфер завантаження (func_80030810)
        s32 size;
        s32 got; // bytes read / прочитано байтів
        s32 pad[2]; // FAKE: only for the frame size / FAKE: лише для розміру кадру
    } b;
    const char* f;

    if (gGameState->numPlayers == 1) {
        f = tex1p;
    } else {
        f = tex2p;
    }
    sprintf(name, D_8005B6F8, D_8005B700, f);
    r.x = 0x3C0;
    r.w = 0x40;
    r.y = 0;
    r.h = 0x100;
    func_80030810(&b.buf, &b.size);
    File_ReadFileDeviceToBuf(name, gFileDevice, b.buf, &b.got);
    r.h = 0xD8;
    LoadImage(&r, b.buf);
    DrawSync(0);
}

void func_8005EFFC(u8* p, u8* q) {
    *(u16*)(p + 0xA) = *(u16*)q;
    *(u16*)(p + 6) = *(u16*)(q + 2);
    p[4] += q[4];
    p[5] += q[5];
    p[8] += q[4];
    p[9] += q[5];
    p[0xC] += q[4];
    p[0xD] += q[5];
    p[0xE] += q[4];
    p[0xF] += q[5];
}

void func_8005F0B8(void) {
    D_8005ACD8 = 0;
    if (gStripBuf != NULL) {
        Mem_Free(gStripBuf);
        gPlayerStrips[0] = NULL;
        gStripBuf = NULL;
        gPlayerStrips[1] = NULL;
    }
}

// Parses the string "...,a,b,c,d,e" (ending — \r): writes the numbers after the first five commas into out, fills the
// missing ones with zeros; returns the string length including \r\n
// Розбирає рядок «...,a,b,c,d,e» (кінець — \r): числа після перших п'яти ком пише в out,
// яких бракує — заповнює нулями; повертає довжину рядка разом із \r\n
s32 Str_ParseCsvInts(u8* s, s16* out) {
    u8* tok[5];
    s32 n = 0;
    s32 len = 0;
    s32 i;

    while (*s != '\r' && len < 80) {
        if (*s == ',') {
            tok[n++] = s + 1;
            *s = 0;
        }
        s++;
        len++;
    }
    len += 2;
    for (i = 0; i < 5; i++) {
        if (i >= n) {
            out[i] = 0;
        } else {
            out[i] = atoi((char*)tok[i]);
        }
    }
    return len;
}

// HUD element (0x24 bytes) in the gPlayerStrips objects
// Елемент HUD (0x24 байти) в об'єктах gPlayerStrips
typedef struct {
    /* 0x00 */ u8 pad0[0x18];
    /* 0x18 */ u16 x;
    /* 0x1A */ u16 y;
    /* 0x1C */ u8 pad1C[4];
    /* 0x20 */ u8 kind; // kind from DASH*.CSV (0 — image) / вид із DASH*.CSV (0 — зображення)
    /* 0x21 */ s8 img; // index into D_800D45D0, negative — no image / індекс у D_800D45D0, від'ємний — без зображення
    /* 0x22 */ s16 flip;
} HudSpr;
extern s32 D_8005B388;
extern u8 D_800D49B0[][8];
extern u8 D_800D45D0[][16];
extern Point16 D_8005B258[2];
extern Point16 D_8005B2C8[2];
extern Point16 D_8005B2C0[2];
extern Point16 D_8005B238[2];
extern s32 D_8005ACE0;

// Dashboard rectangle in D_800D6198 (0x20 bytes)
// Прямокутник панелі приладів у D_800D6198 (0x20 байтів)
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 x;
    /* 0x08 */ s32 y;
    /* 0x0C */ u8 padC[0xC];
    /* 0x18 */ s32 w;
    /* 0x1C */ s32 h;
} DashRect;
// Player entry in D_800D6358 (0x48 bytes)
// Запис гравця в D_800D6358 (0x48 байтів)
typedef struct {
    /* 0x00 */ u8 pad0[8];
    /* 0x08 */ s32 a[5];
    /* 0x1C */ u8 pad1C[0x2C - 0x1C];
    /* 0x2C */ s32 b[5];
    /* 0x40 */ u8 pad40[8];
} Dash48;
extern DashRect D_800D6198[][7];
extern Dash48 D_800D6358[];
extern u16 D_8005B2B4;
extern u16 D_8005B2BC;

#ifdef NON_MATCHING
// Dash_LoadLayout (I): in the loops over D_800D6198 the original keeps one pointer (a0 → s0, +0xE0), ours GCC makes
// separate givs for &e[4], &e[6] and takes an extra s-register; the rest is not verified
// Purpose: reads the dashboard layout CSV (name, e.g. DASH*.CSV): palette coordinates D_8005B2B4/BC, rectangles
// D_800D6198 and entries D_800D6358 for each player, four points per player (D_8005B258/B2C8/B2C0/B238), texture
// entries D_800D49B0, 62 image rectangles D_800D45D0 (u/v of the corners) and 110 HUD elements each in
// gPlayerStrips[i]. Returns 1, or 0 if the file failed to load. Render: on-screen HUD coordinates (designed for 320
// px).
// Checked against asm 2026-12-14: logic matches.
// Dash_LoadLayout (I): у циклах по D_800D6198 оригінал тримає один покажчик (a0 → s0, +0xE0), у нас GCC робить окремі
// giv для &e[4], &e[6] і бере зайвий s-регістр; далі не вивірено
// Призначення: читає CSV розкладки панелі приладів (name, напр. DASH*.CSV): координати палітр D_8005B2B4/BC,
// прямокутники D_800D6198 і записи D_800D6358 для кожного гравця, чотири точки на гравця (D_8005B258/B2C8/B2C0/B238),
// записи текстур D_800D49B0, 62 прямокутники зображень D_800D45D0 (u/v кутів) і по 110 елементів HUD у
// gPlayerStrips[i]. Повертає 1, або 0, якщо файл не завантажився. Рендер: координати HUD на екрані (розраховані на 320
// px).
// Звірено з asm 2026-12-14: логіка збігається.
s32 Dash_LoadLayout(char* name) {
    u16 out[5];
    u8* buf;
    s32 size;
    u8* p;
    s32 n;
    s32 i;
    DashRect* e;
    Dash48* d;
    u8* t;
    HudSpr* s;
    HudSpr* h;

    size = 0;
    if (File_LoadAllocOnDevice(name, gFileDevice, (void**)&buf, &size, 0) == 0) {
        return 0;
    }
    if (buf == NULL) {
        return 0;
    }
    p = buf;
    p += Str_ParseCsvInts(p, (s16*)out);
    D_8005B2B4 = out[0];
    D_8005B2BC = out[1];
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = D_800D6198[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[0], 0, 0x20);
        e[0].x = out[0];
        e[0].y = out[1];
        e[0].w = out[2];
        e[0].h = out[3];
        Mem_Set32(&e[4], 0, 0x20);
        e[4].x = out[0];
        e[4].y = out[1];
        e[4].w = out[2];
        e[4].h = out[3];
        Mem_Set32(&e[6], 0, 0x20);
        e[6].x = out[0];
        e[6].y = out[1];
        e[6].w = out[2];
        e[6].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = D_800D6198[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[1], 0, 0x20);
        e[1].x = out[0];
        e[1].y = out[1];
        e[1].w = out[2];
        e[1].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = D_800D6198[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[2], 0, 0x20);
        e[2].x = out[0];
        e[2].y = out[1];
        e[2].w = out[2];
        e[2].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = D_800D6198[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[5], 0, 0x20);
        e[5].x = out[0];
        e[5].y = out[1];
        e[5].w = out[2];
        e[5].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, e = D_800D6198[0]; i < (s32)gGameState->numPlayers; i++, e += 7) {
        Mem_Set32(&e[3], 0, 0x20);
        e[3].x = out[0];
        e[3].y = out[1];
        e[3].w = out[2];
        e[3].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, d = D_800D6358; i < (s32)gGameState->numPlayers; i++, d++) {
        d->a[0] = out[0];
        d->a[1] = out[1];
        d->a[2] = out[2];
        d->a[3] = out[3];
        d->a[4] = out[4];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0, d = D_800D6358; i < (s32)gGameState->numPlayers; i++, d++) {
        d->b[0] = out[0];
        d->b[1] = out[1];
        d->b[2] = out[2];
        d->b[3] = out[3];
        d->b[4] = out[4];
    }
    p += n;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        p += Str_ParseCsvInts(p, (s16*)out);
        D_8005B258[i].x = out[0];
        D_8005B258[i].y = out[1];
        p += Str_ParseCsvInts(p, (s16*)out);
        D_8005B2C8[i].x = out[0];
        D_8005B2C8[i].y = out[1];
        p += Str_ParseCsvInts(p, (s16*)out);
        D_8005B2C0[i].x = out[0];
        D_8005B2C0[i].y = out[1];
        p += Str_ParseCsvInts(p, (s16*)out);
        D_8005B238[i].x = out[0];
        D_8005B238[i].y = out[1];
    }
    p += Str_ParseCsvInts(p, (s16*)out);
    D_8005B388 = out[0];
    for (i = 0; i < D_8005B388; i++) {
        p += Str_ParseCsvInts(p, (s16*)out);
        D_800D49B0[i][4] = out[0];
        D_800D49B0[i][5] = out[1];
        *(u16*)&D_800D49B0[i][6] = out[2];
    }
    for (i = 0; i < 0x3E; i++) {
        p += Str_ParseCsvInts(p, (s16*)out);
        t = D_800D45D0[i];
        t[4] = out[0];
        t[5] = out[1];
        t[8] = out[0] + out[2] - 1;
        t[9] = out[1];
        t[0xC] = out[0];
        t[0xD] = out[1] + out[3] - 1;
        t[0xE] = out[0] + out[2] - 1;
        t[0xF] = out[1] + out[3] - 1;
        t[2] = out[2];
        t[3] = out[3];
        *(u16*)t = out[4];
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (HudSpr*)gPlayerStrips[i];
        for (s = h; s < h + 110; s++) {
            n = Str_ParseCsvInts(p, (s16*)out);
            s->x = out[0];
            s->img = -1;
            s->flip = 0;
            s->y = out[1];
            if (out[4] == 0) {
                s->img = out[2];
            }
            if (out[4] != 2) {
                s->flip = out[3] & 1;
            }
            s->kind = out[4];
            p += n;
        }
    }
    if (buf != NULL) {
        Mem_Free(buf);
    }
    return 1;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Dash_LoadLayout);
#endif

#ifdef NON_MATCHING
// TexRef_SetPageClut (ovl_i): 14 mismatches — only register allocation in the second computation of x (k&3 and
// D_8005B2B4).
// Needs extern u16 D_8005B2B4, D_8005B2BC. Struct TexRef is needed so that the read of D_8005B2B4 comes before the
// write of p->page.
// 2026-12-13: tried a separate variable x = D_8005B2B4 + (k & 3) * 64 at the start (14), x = (k & 3) * 64 and x +=
// D_8005B2B4 (14–17), another order of the r.x/r.y/p->page writes (14–18) — 14
// 2026-12-13 (wave 2): ((k & 3) * 64 + D_8005B2B4), (s32) cast, << 6, x at the start, x in a block, the first r.x via a
// block variable — 13–17
// 2026-12-13 (wave 3): per the lreg dump the sum is a global pseudo (division by 4 with correction gives two branches),
// so only the local-alloc order decides: in the original %hi(D_8005B2B4) is in v0, the value in a1, (k & 3) * 64 in a0.
// Tried: t = (k & 3) * 64 separately (D + t — 17, t + D — 14, t at the start — 17), t = D; t += … (13), u16/s16 x =
// D_8005B2B4 with both term orders (13–16) — 13
// Purpose: for a texture entry (8 bytes) computes the texture page from the u coordinate (0x3C0 + x/4) and the CLUT for
// palette k (column (k & 3)·64 from D_8005B2B4, row D_8005B2BC + k/4), writes page and clut. Render: tpage/CLUT.
// Checked against asm 2026-12-14: logic matches.
// TexRef_SetPageClut (ovl_i): 14 розбіжностей — лише розподіл регістрів у другому обчисленні x (k&3 і D_8005B2B4).
// Потрібні extern u16 D_8005B2B4, D_8005B2BC. Структура TexRef потрібна, щоб читання D_8005B2B4 йшло до запису p->page.
// 2026-12-13: спробувано окрему змінну x = D_8005B2B4 + (k & 3) * 64 на початку (14), x = (k & 3) * 64 і x +=
// D_8005B2B4 (14–17), інший порядок записів r.x/r.y/p->page (14–18) — 14
// 2026-12-13 (хвиля 2): ((k & 3) * 64 + D_8005B2B4), (s32)-каст, << 6, x на початку, x у блоці, перший r.x через змінну
// блоку — 13–17
// 2026-12-13 (хвиля 3): за дампом lreg сума — глобальний pseudo (ділення на 4 з поправкою дає дві гілки), тож вирішує
// лише порядок local-alloc: в оригіналі %hi(D_8005B2B4) у v0, значення в a1, (k & 3) * 64 у a0. Спробувано: t = (k & 3)
// * 64 окремо (D + t — 17, t + D — 14, t на початку — 17), t = D; t += … (13), u16/s16 x = D_8005B2B4 з обома порядками
// доданків (13–16) — 13
// Призначення: для запису текстури (8 байтів) рахує сторінку текстури з u-координати (0x3C0 + x/4) і CLUT для палітри k
// (стовпець (k & 3)·64 від D_8005B2B4, рядок D_8005B2BC + k/4), пише page і clut. Малювання: tpage/CLUT.
// Звірено з asm 2026-12-14: логіка збігається.
typedef struct {
    u16 page;
    u16 clut;
    u8 x;
    u8 y;
} TexRef;

// 2026-12-13 (wave 6): the first r.x via a block variable (s32/s16/u16), (u16) cast in page — 14
// 2026-12-13 (хвиля 6): перший r.x через змінну блоку (s32/s16/u16), (u16)-каст у page — 14
void TexRef_SetPageClut(u8* q, s32 k) {
    TexRef* p = (TexRef*)q; // D_800D49B0 entry (8 bytes) / запис D_800D49B0 (8 байтів)
    Point16 r;

    r.x = (p->x >> 2) + 0x3C0;
    r.y = p->y;
    p->page = (r.x & 0x3FF) >> 6;
    r.x = (D_8005B2B4 + (k & 3) * 64) / 4 + 0x3C0;
    r.y = D_8005B2BC + (k >> 2);
    p->clut = GetClut(r.x, r.y);
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", TexRef_SetPageClut);
#endif

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B6F8);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B700);

void TexRef_SetPageClut(u8* q, s32 k);
// If D_8005ACD8 ≠ 0, reads the dashboard description "DATA\DASH*.CSV" (one player or split S/H/V), sets up entries
// D_800D49B0 and D_800D45D0, assigns images to the 110 HUD elements of each player and shifts element groups 95..99,
// 84..93, 53..59 and 104 to the positions from D_8005B258, D_8005B2C8, D_8005B2C0, D_8005B238. At the end sets
// D_8005ACE0 = 1
// Якщо D_8005ACD8 ≠ 0, читає опис панелі приладів «DATA\DASH*.CSV» (один гравець або розбиття S/H/V), налаштовує записи
// D_800D49B0 і D_800D45D0, ставить зображення 110 елементам HUD кожного гравця і зсуває групи елементів 95..99, 84..93,
// 53..59 та 104 до позицій із D_8005B258, D_8005B2C8, D_8005B2C0, D_8005B238. Наприкінці ставить D_8005ACE0 = 1
void Dash_LoadCsv(void) {
    char path[0x80];
    HudSpr* s;
    s32 i;
    s32 j;
    s32 n;
    s32 dx;
    s32 dy;

    if (D_8005ACD8 == 0) {
        return;
    }
    if (gGameState->numPlayers == 1) {
        sprintf(path, D_8005B6F8, D_8005B700, "DASH1P.CSV");
    } else if (D_8005AD14 == 2) {
        sprintf(path, D_8005B6F8, D_8005B700, "DASH2PS.CSV");
    } else if (D_8005AD14 == 0) {
        sprintf(path, D_8005B6F8, D_8005B700, "DASH2PH.CSV");
    } else {
        sprintf(path, D_8005B6F8, D_8005B700, "DASH2PV.CSV");
    }
    Dash_LoadLayout(path);
    Dash_LoadTex();
    for (n = 0, j = 0; j < D_8005B388; n++, j++) {
        TexRef_SetPageClut(D_800D49B0[j], n);
    }
    for (j = 0; j < 0x3E; j++) {
        func_8005EFFC(D_800D45D0[j], D_800D49B0[*(u16*)D_800D45D0[j]]);
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        s = (HudSpr*)gPlayerStrips[i];
        for (j = 0; j < 0x6E; j++) {
            if (s[j].img >= 0) {
                Sprite_SetImage((Unk13AF8*)(&s[j]), D_800D45D0[s[j].img]);
            }
        }
        if (gGameState->raceMode == 0x21 || ((gGameState->raceMode & 1) && gGameState->unk48[i] >= 0x12)) {
            dx = D_8005B258[i].x - s[95].x;
            dy = D_8005B258[i].y - s[95].y;
            for (j = 95; j < 100; j++) {
                s[j].x += dx;
                s[j].y += dy;
            }
            if (gGameState->raceMode != 0x21) {
                dx = D_8005B2C8[i].x - s[84].x;
                dy = D_8005B2C8[i].y - s[84].y;
                for (j = 84; j < 94; j++) {
                    s[j].x += dx;
                    s[j].y += dy;
                }
                dx = D_8005B2C0[i].x - s[53].x;
                dy = D_8005B2C0[i].y - s[53].y;
                for (j = 53; j < 60; j++) {
                    s[j].x += dx;
                    s[j].y += dy;
                }
            }
            dx = D_8005B238[i].x - s[104].x;
            dy = D_8005B238[i].y - s[104].y;
            s[104].x += dx;
            s[104].y += dy;
        }
#ifdef PC_PORT
        // the dashboard elements are HUD in a wide frame (one player) / елементи панелі приладів — це HUD у широкому
        // кадрі (один гравець)
        if (gGameState->numPlayers == 1) {
            for (j = 0; j < 0x6E; j++) {
                Port_HudStatic(&s[j], &s[j + 1], s[j].x, s[j].x + *(u16*)((u8*)&s[j] + 0x1C));
            }
        }
#endif
    }
    D_8005ACE0 = 1;
}

#ifdef NON_MATCHING
// Hud_LinkPrims (I): 6 instructions — in the original the gGameState pointer is read before the D_8005AD20 check (in
// the same block), ours — after; the rest matches
// Permuter (900 s, 420 → 290, 2026-10-30): only dead code `e->src++; e->src--;` — not applied
// Did not help: a local GameState* at the start (broke it), the D_8005AD20 condition as an enclosing if (6)
// 2026-12-13: tried (standalone cc1) an enclosing if, while with i = 0 before the check, the condition D_8005AD20 &&
// numPlayers > 0 — gGameState is still loaded after the check; a local gs gives the right order but keeps %hi in an
// s-register — 6
// 2026-12-13 (wave 2): local gs = gGameState before the D_8005AD20 check and gs = gGameState in the loop step (the
// order is right, but gs in v0, D_8005AD20 in v1 and the loads interleaved), the same in a block, via comma in the
// condition, volatile read of D_8005AD20 — 6
// 2026-12-13 (wave 3): the cause — sched1 puts lw gGameState into the delay of lw D_8005AD20, and then local-alloc
// gives gs the wrong register. Both reads volatile (order preserved) — 6 → 2 (the loop step remains: in the original
// the first check takes gs in v1, and the step rereads gGameState into v0); an unused gs = gGameState before the check
// (CSE does not pick it up) and an enclosing if (gs->numPlayers > 0) — 6–8. Volatile is a hack, not applied
// Purpose: if D_8005ACD8 ≠ 0, resets counters D_800D9C40 and thresholds D_800D5F60 (q·3, q·2, q, 0 from D_8005B244 /
// 4); if D_8005AD20 ≠ 0, for each player appends the 110 HUD elements from gPlayerStrips[i] to ordering table
// D_8005B5A0[i] (type 0 — sprite 0x64 with color 0x808080, 1 — tile 0x60, otherwise DR_MODE via SetDrawMode). Render:
// OT and HUD GPU primitives.
// Checked against asm 2026-12-14: logic matches.
// Hud_LinkPrims (I): 6 інструкцій — в оригіналі вказівник gGameState читається ще до перевірки D_8005AD20 (у тому
// самому блоці), у нас — після; решта збігається
// Permuter (900 с, 420 → 290, 2026-10-30): лише мертвий код `e->src++; e->src--;` — не застосовано
// Не допомогли: локальний GameState* на початку (зламав), умова D_8005AD20 як зовнішній if (6)
// 2026-12-13: спробувано (окремий cc1) зовнішній if, while з i = 0 перед перевіркою, умову D_8005AD20 && numPlayers > 0
// — gGameState однаково завантажується після перевірки; локальний gs дає правильний порядок, але тримає %hi у
// s-регістрі — 6
// 2026-12-13 (хвиля 2): локальний gs = gGameState перед перевіркою D_8005AD20 і gs = gGameState у кроці циклу (порядок
// правильний, але gs у v0, D_8005AD20 у v1 і завантаження переплетені), те саме в блоці, через кому в умові,
// volatile-читання D_8005AD20 — 6
// 2026-12-13 (хвиля 3): причина — sched1 ставить lw gGameState у затримку lw D_8005AD20, і тоді local-alloc дає gs не
// той регістр. Обидва читання volatile (порядок зберігається) — 6 → 2 (лишився крок циклу: в оригіналі перша перевірка
// бере gs у v1, а крок перечитує gGameState у v0); невикористаний gs = gGameState перед перевіркою (CSE не підхоплює) і
// зовнішній if (gs->numPlayers > 0) — 6–8. Volatile — хак, не застосовано
// Призначення: якщо D_8005ACD8 ≠ 0, скидає лічильники D_800D9C40 і пороги D_800D5F60 (q·3, q·2, q, 0 від D_8005B244 /
// 4); якщо D_8005AD20 ≠ 0, для кожного гравця дописує 110 елементів HUD із gPlayerStrips[i] до таблиці впорядкування
// D_8005B5A0[i] (тип 0 — спрайт 0x64 з кольором 0x808080, 1 — плитка 0x60, інакше DR_MODE через SetDrawMode). Рендер:
// OT і GPU-примітиви HUD.
// Звірено з asm 2026-12-14: логіка збігається.
typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ u32 code;
    /* 0x08 */ u8 pad8[4];
    /* 0x0C */ s32 unkC;
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ s32* src;
    /* 0x18 */ u8 pad18[8];
    /* 0x20 */ s8 type;
    /* 0x21 */ u8 pad21;
    /* 0x22 */ s16 unk22;
} Fx24;
extern s32 D_8005ACD4;
extern s32 D_8005B244;
extern s32 D_8005AD20;
extern s32 D_800D9C40[4];
extern s32 D_800D5F60[4];
extern u32* D_8005B5A0[2];

// 2026-12-13 (wave 6): the original reads gGameState before the D_8005AD20 check (CSE for the first loop check); gs =
// gGameState before the check with gs->numPlayers in the condition — 60 (gs becomes an s-register), without it — 6
// 2026-12-13 (хвиля 6): оригінал читає gGameState ще до перевірки D_8005AD20 (CSE для першої перевірки циклу); gs =
// gGameState до перевірки з gs->numPlayers в умові — 60 (gs стає s-регістром), без цього — 6
void Hud_LinkPrims(void) {
    s32 q;
    s32 i;
    s32 j;
    Fx24* e;

    if (D_8005ACD8 == 0) {
        return;
    }
    D_8005ACD4 = 0;
    q = D_8005B244 / 4;
    D_800D9C40[3] = 0;
    D_800D5F60[3] = 0;
    for (j = 0; j < 3; j++) {
        D_800D5F60[j] = q + (2 - j) * q;
        D_800D9C40[j] = 0;
    }
    if (D_8005AD20 == 0) {
        return;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = (Fx24*)PHYS_ADDR((u32)&((Fx24*)gPlayerStrips[i])[109]);
        for (j = 109; j >= 0; j--) {
            if (e->type == 0) {
                e->tag = *D_8005B5A0[i] | 0x4000000;
                e->code = (e->unk22 << 25) | 0x64808080;
                e->unkC = e->src[1];
            } else if (e->type == 1) {
                e->tag = *D_8005B5A0[i] | 0x3000000;
                e->code = (e->unk22 << 25) | 0x60808080;
            } else {
                SetDrawMode(e, 1, 1, 0xF, 0);
                e->tag = *D_8005B5A0[i] | 0x2000000;
            }
            *D_8005B5A0[i] = (u32)e;
            e--;
        }
    }
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Hud_LinkPrims);
#endif

// Screen rectangle with a ready GPU fill packet (TILE)
// Прямокутник екрана з готовим GPU-пакетом заливки (TILE)
typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ u32 code; // 0x60 | semi-transparency (bit 25) | color / 0x60 | напівпрозорість (біт 25) | колір
    /* 0x08 */ u32 xy;
    /* 0x0C */ u32 wh;
    /* 0x10 */ u8 pad10[8];
    /* 0x18 */ u16 x;
    /* 0x1A */ u16 y;
    /* 0x1C */ u16 w;
    /* 0x1E */ u16 h;
    /* 0x20 */ u8 pad20[2];
    /* 0x22 */ s16 abr;
} TileRect;

// TILE code (0x60) with color rgb; a separate function so that GCC does not move 0x60000000 to (abr << 25)
// Код TILE (0x60) з кольором rgb; окрема функція, щоб GCC не переносив 0x60000000 до (abr << 25)
static inline u32 Tile_Code(u8* rgb) {
    return (rgb[2] << 16) | (rgb[1] << 8) | rgb[0] | 0x60000000;
}

// Builds a TILE packet for rectangle t with color rgb
// Будує пакет TILE для прямокутника t кольором rgb
void Prim_MakeTile(TileRect* t, u8* rgb) {
    s32 abr;

    abr = t->abr << 25;
    t->code = abr | Tile_Code(rgb);
    t->xy = t->x | (t->y << 16);
    t->wh = t->w | (t->h << 16);
}

#ifdef NON_MATCHING
// Hud_InitPlayers (ovl_i, HUD init for the players: reset of D_800D6198/D_800D6358/D_800D4A60, sprite images
// Sprite_SetImage, record time Hud_DrawTime (·256/300), digit colors): first draft, 365/385.
// The original keeps D_800D4620 and D_800D4620 + 0xA0 in fp/s7, and offsets i·0xE0/0x48/0x58 on the stack (frame 0x50).
// Checked against asm 2026-12-14: logic matches.
// Hud_InitPlayers (ovl_i, ініціалізація HUD гравців: скидання D_800D6198/D_800D6358/D_800D4A60, зображення спрайтів
// Sprite_SetImage, час рекорду Hud_DrawTime (·256/300), кольори цифр): перша чернетка, 365/385.
// Оригінал тримає D_800D4620 і D_800D4620 + 0xA0 у fp/s7, а зсуви i·0xE0/0x48/0x58 — у стеку (кадр 0x50).
// Звірено з asm 2026-12-14: логіка збігається.
extern s32 D_8005ACC8;
extern s32 D_800D4A60[][0x16];
extern s32 D_8005B380[];
extern u8 D_800D4620[];
extern u8 D_800D46E0[];
extern s32 D_80053A88[][0x2C];
extern s32 D_8005ACE4[];

#define SPR(o) ((HudSpr*)(h + (o)))

void Hud_InitPlayers(void) {
    u8 c[4] = { 0x63, 0x84, 0x94, 0x00 };
    s32 i;
    s32 j;
    u8* h;
    u8* img = D_800D4620;
    u8* mini = img + 0xA0;
    s32 v;
    s32* dr;
    s32* pr;

    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (u8*)gPlayerStrips[i];
        dr = (s32*)D_800D6198[i]; // 7 DashRect rectangles of 8 words each / 7 прямокутників DashRect по 8 слів
        pr = (s32*)&D_800D6358[i]; // Dash48 as an array of words / Dash48 як масив слів
        dr[0] = 0;
        dr[4] = 0;
        dr[3] = 0;
        dr[0x18] = 0;
        dr[0x1C] = 0;
        dr[0x1B] = 0;
        dr[0x20] = 0;
        dr[0x24] = 0;
        dr[0x23] = 0;
        dr[8] = 0;
        dr[0xC] = 0;
        dr[0xB] = 0;
        pr[7] = 0x11;
        pr[8] = 0x1E;
        pr[0x10] = 0x1F;
        pr[0] = 0;
        pr[1] = 0;
        pr[9] = 0;
        pr[0xA] = 0;
        pr[0x11] = 0x2C;
        D_800D4A60[i][0] = 0;
        D_800D4A60[i][1] = 0;
        D_800D4A60[i][2] = 0;
        D_800D4A60[i][3] = 0;
        D_8005B380[i] = 0;
        D_800D4A60[i][4] = 0;
        D_800D4A60[i][5] = 0;
        D_800D4A60[i][0xC] = 0;
        D_800D4A60[i][8] = 0;
        D_800D4A60[i][0xD] = 0;
        D_800D4A60[i][6] = 0;
        D_800D4A60[i][0xF] = 0;
        D_800D4A60[i][9] = 0;
        D_800D4A60[i][0xE] = 0;
        D_800D4A60[i][7] = 0;
        D_800D4A60[i][0xA] = 0;
        D_800D4A60[i][0xB] = 0;
        D_800D4A60[i][0x15] = -1;
        D_800D4A60[i][0x10] = 0;
        D_800D4A60[i][0x11] = -1;
        D_800D4A60[i][0x12] = -1;
        D_800D4A60[i][0x13] = -1;
        D_800D4A60[i][0x14] = -1;
        for (j = 0; j < 5; j++) {
            Sprite_SetImage(SPR(0x774 + j * 0x24), img);
            Sprite_SetImage(SPR(0x870 + j * 0x24), img);
            Sprite_SetImage(SPR(0x96C + j * 0x24), img);
            Sprite_SetImage(SPR(0xA68 + j * 0x24), img);
        }
        Sprite_SetImage(SPR(0x828), mini);
        Sprite_SetImage(SPR(0x84C), mini);
        Sprite_SetImage(SPR(0x924), mini);
        Sprite_SetImage(SPR(0x948), mini);
        Sprite_SetImage(SPR(0xA20), mini);
        Sprite_SetImage(SPR(0xA44), mini);
        Sprite_SetImage(SPR(0x384), mini + 0x2E0);
        Sprite_SetImage(SPR(0x438), mini + 0x2E0);
        Sprite_SetImage(SPR(0x57C), mini + 0x2E0);
        Sprite_SetImage(SPR(0x630), mini + 0x2E0);
        Sprite_SetImage(SPR(0xEA0), mini + 0x30);
        Sprite_SetImage(SPR(0x2AC), D_800D46E0);
        Sprite_SetImage(SPR(0x318), D_800D46E0);
        Sprite_SetImage(SPR(0x3CC), D_800D46E0);
        Sprite_SetImage(SPR(0x4A4), D_800D46E0);
        Sprite_SetImage(SPR(0x510), D_800D46E0);
        Sprite_SetImage(SPR(0x5C4), D_800D46E0);
    }
    Hud_LinkPrims();
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (u8*)gPlayerStrips[i];
        Prim_MakeTile((TileRect*)(h + 0x2AC), c);
        Prim_MakeTile((TileRect*)(h + 0x318), c);
        Prim_MakeTile((TileRect*)(h + 0x3CC), c);
        Prim_MakeTile((TileRect*)(h + 0x4A4), c);
        Prim_MakeTile((TileRect*)(h + 0x510), c);
        Prim_MakeTile((TileRect*)(h + 0x5C4), c);
        v = *(u16*)(h + 0x2CA);
        *(u16*)(h + 0x40E) = v;
        *(u16*)(h + 0x35A) = v;
        *(u16*)(h + 0x2EE) = v;
        *(u16*)(h + 0x606) = v;
        *(u16*)(h + 0x552) = v;
        *(u16*)(h + 0x4E6) = v;
        if ((gGameState->raceMode & 4) && gGameState->raceMode != 0x24) {
            Hud_DrawTime((D_80053A88[gGameState->course - 0x38][3] << 8) / 300, h + 0x870, D_800D4620);
            Hud_DrawTime((D_80053A88[gGameState->course - 0x38][0] << 8) / 300, h + 0x96C, D_800D4620);
            Hud_DrawTime((D_80053A88[gGameState->course - 0x38][0] << 8) / 300, h + 0xA68, D_800D4620);
        }
        if (gGameState->raceMode == 0x2C || gGameState->raceMode == 0x24) {
            Hud_DrawTime((D_8005ACC8 << 8) / 300, h + 0x774, D_800D4620);
        }
        for (j = 0; j < 5; j++) {
            h[0x96C + j * 0x24 + 4] = 0x80;
            h[0x96C + j * 0x24 + 5] = 0x80;
            h[0x96C + j * 0x24 + 6] = 0;
            h[0xA68 + j * 0x24 + 4] = 0x81;
            h[0xA68 + j * 0x24 + 5] = 0x80;
            h[0xA68 + j * 0x24 + 6] = 0;
        }
        h[0xA24] = 0x80;
        h[0xA25] = 0x80;
        h[0xA26] = 0;
        h[0xA48] = 0x80;
        h[0xA49] = 0x80;
        h[0xA4A] = 0;
        h[0xB20] = 0x80;
        h[0xB21] = 0x80;
        h[0xB22] = 0;
        h[0xB44] = 0x80;
        h[0xB45] = 0x80;
        h[0xB46] = 0;
        D_8005ACE4[i] = 0;
    }
    func_8005EC20();
}

#undef SPR
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Hud_InitPlayers);
#endif

void func_8006068C(void) {
    s32 n = gGameState->numPlayers;

    if (n == 1 && gPanoDisabled == 0) {
        Pano_InitDecoder(1);
    }
    if (gPanoDisabled != 0 || n == 2) {
        func_80060EFC(n);
    }
}

void func_800606FC(void) {
    if (gGameState->numPlayers == 1 && gPanoDisabled == 0) {
        Vlc_Free();
        Mem_Free(gPanoState);
    }
}

void func_80060754(void) {
    func_800606FC();
    D_8005AD24 = 0;
    D_8005AD28 = 0;
}

// Fills tpage, clut and the UV of the sprite's four corners from texture description t
// Заповнює tpage, clut і UV чотирьох кутів спрайта за описом текстури t
void TexUV_Set(u8* s, s32 mode, s32* t, s32 cx, s32 cy) {
    s32 sh = 2 - (mode & 7);

    *(u16*)(s + 6) = GetTPage(mode & 7, 0, t[0], t[1]);
    *(u16*)(s + 2) = GetClut(cx, cy);
    s[0] = (t[0] & 0x3F) << sh;
    s[0xA] = (t[0] & 0x3F) << sh;
    s[4] = s[0] + (t[2] << sh) - 1;
    s[8] = s[0xA] + (t[2] << sh) - 1;
    s[1] = t[1];
    s[5] = t[1];
    s[0xB] = s[1] + ((u8*)t)[0xC];
    s[9] = s[5] + ((u8*)t)[0xC];
}

// Same as TexUV_Set, but the UV are shifted by one corner: the texture is rotated by a quarter turn
// Те саме, що TexUV_Set, але UV зсунуто на один кут: текстуру повернуто на чверть оберту
void TexUV_SetRot90(u8* s, s32 mode, s32* t, s32 cx, s32 cy) {
    s32 sh = 2 - (mode & 7);

    *(u16*)(s + 6) = GetTPage(mode & 7, 0, t[0], t[1]);
    *(u16*)(s + 2) = GetClut(cx, cy);
    s[8] = (t[0] & 0x3F) << sh;
    s[0xA] = (t[0] & 0x3F) << sh;
    s[4] = s[8] + (t[2] << sh) - 1;
    s[0] = s[0xA] + (t[2] << sh) - 1;
    s[1] = t[1];
    s[0xB] = t[1];
    s[5] = s[1] + ((u8*)t)[0xC] - 1;
    s[9] = s[0xB] + ((u8*)t)[0xC] - 1;
}

#ifdef NON_MATCHING
// Pano_Init (I): 23 instructions (2026-10-30; was 31) — the order of PanoState field writes after bzero was found by
// ordperm.py (trying permutations in the preprocessed TU, 7 restarts — nothing better); permuter (600 s) — only hacks.
// The original loads D_8005B394/D_8005B390 (lhu) right after bzero, before the writes to m; local s16 x, y read before
// m = gPanoState or between the writes (2026-10-30) give the same code (31)
// 2026-12-13 (wave 2): extern s32 D_8005B390[] in the whole TU (D_8005B390[0]) — 27, because array reads are not merged
// and happen twice; with local x/y (s32 or s16) and D_8005B390[1] instead of D_8005B394 — 20–21
// 2026-12-13 (wave 4): 20 → 4 — the order of field writes found by hill climbing (i_scr/hill.py: swaps and moves of
// lines, ~140 rounds of 24 variants). Remaining: D_8005B390 (lhu a3) is loaded before the prev/unk20 writes, in the
// original — after; variable y with a shared register for y and y + 0x100 gives 26
// 2026-12-13 (wave 5): the "4" from wave 4 was 17 — fast.py did not compare sh/sw offsets (i_scr/fast5.py counts them).
// Reading D_8005B390/394 via a struct (PanoOrg, u16 v) into variables x/y: x is read after the prev/unk20 writes, as in
// the original; hill climbing (hill5) — 7 (length 61 vs 62): li 0x3048 and addiu a0 (argument of Mem_Set32) come
// earlier in the original; all writes via gPanoState-> without m put li 0x3048 in place (11 before climbing, 9 after)
// 2026-12-13 (wave 6): writes prev/size/unk20 — between the reads of y and x (global reads do not move across writes to
// m), the rest after x; climbing from the natural field order (11) — 6 (qd, with offsets): remaining li 0x3048 before
// lui y (ours has %hi y in v1, not in a2) and the position of sw unk18 (volatile) before cur/unk14/unk4
// Checked against asm 2026-12-14: logic matches.
// Pano_Init (I): 23 інструкції (2026-10-30; було 31) — порядок записів полів PanoState після bzero знайдено ordperm.py
// (перебір перестановок у препроцесованому TU, 7 перезапусків — кращого немає); permuter (600 с) — лише хаки. Оригінал
// завантажує D_8005B394/D_8005B390 (lhu) одразу після bzero, ще до записів у m; локальні s16 x, y, прочитані до m =
// gPanoState або між записами (2026-10-30), дають той самий код (31)
// 2026-12-13 (хвиля 2): extern s32 D_8005B390[] у всьому TU (D_8005B390[0]) — 27, бо читання масиву не об’єднуються і
// йдуть двічі; з локальними x/y (s32 чи s16) і D_8005B390[1] замість D_8005B394 — 20–21
// 2026-12-13 (хвиля 4): 20 → 4 — порядок записів полів знайдено сходженням (i_scr/hill.py: обміни й перенесення рядків,
// ~140 раундів по 24 варіанти). Лишилось: D_8005B390 (lhu a3) завантажується перед записами prev/unk20, в оригіналі —
// після; змінна y зі спільним регістром для y і y + 0x100 дає 26
// 2026-12-13 (хвиля 5): «4» з хвилі 4 було 17 — fast.py не порівнював зміщення sh/sw (i_scr/fast5.py рахує їх). Читання
// D_8005B390/394 через структуру (PanoOrg, u16 v) у змінні x/y: x читається після записів prev/unk20, як в оригіналі;
// сходження (hill5) — 7 (довжина 61 проти 62): li 0x3048 і addiu a0 (аргумент Mem_Set32) в оригіналі раніше; усі записи
// через gPanoState-> без m ставлять li 0x3048 на місце (11 до сходження, 9 після)
// 2026-12-13 (хвиля 6): записи prev/size/unk20 — між читаннями y і x (читання глобальних не переходять через записи в
// m), решта після x; сходження від природного порядку полів (11) — 6 (qd, з зміщеннями): лишилось li 0x3048 перед lui y
// (у нас %hi y у v1, а не в a2) і місце sw unk18 (volatile) перед cur/unk14/unk4
// Звірено з asm 2026-12-14: логіка збігається.
extern s32 D_8005B390;
extern s32 D_8005B394;
#ifdef PC_PORT
// On PC this is code, not data: the pointer must lead to a C function of the port
// На ПК це код, а не дані: вказівник має вести на C-функцію порту
void func_80013AE4(void);
#define D_80013AE4 func_80013AE4
#else
extern u8 D_80013AE4[];
#endif
void DecDCTinSync(s32 a);
void DecDCToutSync(s32 a);
void DecDCToutCallback(void* f);

typedef struct { u16 v; } PanoOrg;
void Pano_Init(void) {
    PanoState* m;
    s32 x;
    s32 y;

    gPanoState = Mem_Alloc(sizeof(PanoState), 1);
    bzero(gPanoState, sizeof(PanoState));
    m = gPanoState;
    y = ((PanoOrg*)&D_8005B394)->v;
    m->size = sizeof(PanoState);
    m->prev = -1;
    m->unk20 = 1;
    x = ((PanoOrg*)&D_8005B390)->v;
    m->unk4 = -1;
    m->cur = 0;
    m->unk14 = 0;
    m->unk18 = 0;
    m->numSlots = 0;
    m->loX = x;
    m->seg = -1;
    m->loY = y;
    m->hiY = y;
    m->colEnd[0] = y + 0x100;
    m->colEnd[1] = y + 0x100;
    m->pos = -1;
    m->colEnd[2] = y + 0x100;
    m->colEnd[3] = y + 0x100;
    m->unk24 = 0;
    m->hiX = x;
    Mem_Set32(m->slots, 0, sizeof(m->slots));
    gPanoState->mode = 2;
    DecDCTinSync(0);
    DecDCToutSync(0);
    EnterCriticalSection();
    DecDCToutCallback(D_80013AE4);
    ExitCriticalSection();
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Pano_Init);
#endif

extern s32 D_8005B390;
extern s32 D_8005B394;
// Lays out the 12 panorama columns into 16×16 tiles (TexUV_SetRot90 from +0x2744): the column's lower bound is colEnd,
// writes the tile count into nTiles
// Розкладає 12 стовпців панорами на плитки 16×16 (TexUV_SetRot90 від +0x2744): нижня межа стовпця — colEnd, кількість
// плиток пише в nTiles
void Pano_BuildTiles(void) {
    s32 rect[4];
    s32 n = 0;
    s32 i;
    s32 j;
    s32 m;
    s32* t = rect;
    u8* s;

    t[2] = 16;
    t[3] = 16;
    s = (u8*)gPanoState + 0x2744; // inside out / усередині out
    t[0] = D_8005B390;
    for (i = 0; i < 12; i++) {
        t[1] = D_8005B394;
        m = (gPanoState->colEnd[(t[0] - D_8005B390) / 64] - t[1]) / 16;
        for (j = 0; j < m; j++) {
            TexUV_SetRot90(s, 2, t, 0, 0);
            s += 0xC;
            t[1] += t[3];
            n++;
        }
        t[0] += t[2];
    }
    gPanoState->nTiles = n;
}

extern s32 D_8005B390;
extern s32 D_8005B394;
void func_8004D7B4(s32 a);
void Pano_Init(void);

// Prepares the MDEC panorama decoder for k players (VRAM layout gVramLayout, entries of 0x58 bytes): X/Y of the
// panorama area from bytes 0x25/0x26 into D_8005B390/D_8005B394, VLC tables (Pano_Init, Pano_BuildTiles) and start
// Готує декодер MDEC панорами для k гравців (розкладка VRAM gVramLayout, записи по 0x58 байтів): X/Y області панорами з
// байтів 0x25/0x26 у D_8005B390/D_8005B394, таблиці VLC (Pano_Init, Pano_BuildTiles) і запуск
void Pano_InitDecoder(s32 k) {
    u8* t = (u8*)gVramLayout;
    u8* e;

    k--;
    e = t + k * 0x58;

    D_8005B390 = (e[0x26] & 0xF) << 6;
    D_8005B394 = ((e[0x26] & 0x10) << 4) + e[0x25];
    Vlc_Init();
    Vlc_Build(0);
    func_8004D7B4(0);
    Pano_Init();
    Pano_BuildTiles();
}

// Object texture entry (0x2C bytes)
// Запис текстури об'єкта (0x2C байти)
typedef struct {
    /* 0x00 */ u8 u;
    /* 0x01 */ u8 v;
    /* 0x02 */ u16 clut;
    /* 0x04 */ u32 mode;
    /* 0x08 */ s32 pal; // entry whose palette is taken / запис, чию палітру беремо
    /* 0x0C */ char name[0x20];
} ObjTex2C;

extern ObjTex2C D_800D5144[32];
extern char D_8005B744[];
extern char D_800524A0[];

// Loads the TIM textures of the 32 entries of D_800D5144 (file e->name, except empty ones and "dummy") into VRAM on the
// page of entry n - 1 of table gVramLayout: images — in 32×32 cells (8 per column), palettes — in rows below them;
// writes tpage (mode), u/v and clut. Entries with pal ≠ i take the clut of entry pal.
// Note: index m = n - 1 is computed in the loop body (loop.c hoists it after the path address — this makes the prologue
// match), p->w = 0x80 is written after p->y, and in p->y the page term comes before y.
// Завантажує TIM-текстури 32 записів D_800D5144 (файл e->name, крім порожніх і «dummy») у VRAM на сторінку запису n - 1
// таблиці gVramLayout: зображення — клітинками 32×32 (по 8 у стовпці), палітри — рядками під ними; записує tpage
// (mode), u/v і clut. Записи з pal ≠ i беруть clut запису pal.
// Примітка: індекс m = n - 1 рахується в тілі циклу (loop.c виносить його після адреси path — так збігається пролог),
// p->w = 0x80 записано після p->y, а в p->y доданок сторінки йде перед y.
void ObjTex_LoadAll(s32 n) {
    TIM_IMAGE img;
    char path[0x60];
    void* buf;
    s32 k;
    s32 c;
    s32 i;
    ObjTex2C* e;
    Rect16* p;
    s32 x;
    s32 y;
    s32 m;

    k = 0;
    c = 0;
    i = 0;
    for (; i < 32; i++) {
        e = &D_800D5144[i];
        if (strlen(e->name) == 0) {
            continue;
        }
        if (strncmp(e->name, "dummy", 5) == 0) {
            continue;
        }
        sprintf(path, D_8005B744, D_800524A0, e->name);
        if (Tim_LoadFile(path, &buf, &img) != 0) {
            continue;
        }
        m = n - 1;
        p = img.prect;
        p->x = ((gVramLayout[m].slot[20].page & 0xF) << 6) + (k >> 3) * 32;
        p->y = gVramLayout[m].slot[20].y + ((gVramLayout[m].slot[20].page & 0x10) << 4) + (k & 7) * 32;
        LoadImage(p, img.paddr);
        x = (gVramLayout[m].slot[20].page & 0xF) << 6;
        y = ((gVramLayout[m].slot[20].page & 0x10) << 4) + gVramLayout[m].slot[20].y;
        e->mode = 0xE1000200 | (0x80 | ((y & 0x100) >> 4) | ((x & 0x3FF) >> 6) | ((y & 0x200) << 2));
        e->u = p->x << 1;
        e->v = p->y;
        k++;
        if (e->pal == i) {
            p = img.crect;
            p->x = (gVramLayout[m].slot[20].page & 0xF) << 6;
            p->y = ((gVramLayout[m].slot[20].page & 0x10) << 4) + gVramLayout[m].slot[20].y + c * 32 + 0x1F;
            p->w = 0x80;
            c++;
            LoadImage(p, img.caddr);
            e->clut = (p->y << 6) | ((p->x >> 4) & 0x3F);
        }
        Mem_Free(buf);
    }
    for (i = 0; i < 32; i++) {
        e = &D_800D5144[i];
        if (e->pal != i) {
            e->clut = D_800D5144[e->pal].clut;
        }
    }
}

void func_80060EFC(s32 n) {
    s32 i;
    s32 v;

    if (D_8005AD24 != 0) {
        ObjTex_LoadAll(n);
        for (i = 0, v = 0; i < 27; i++, v += 0x40) {
            gSkyGridCols.unkA[i] = v;
        }
        Hud_UpdateViewportCenters();
    }
}

void Tim_Load(TIM_IMAGE* img, u32* tim);
void Ring_BuildVerts(void);
// Sky ring (global BSS of the EXE, not of the overlay: G reads the strip UVs for drawing): header from TIM, strip UVs
// and vertices
// Кільце неба (глобальний BSS EXE, не оверлея: G читає UV смуг для малювання): заголовок із TIM, UV смуг і вершини
typedef struct {
    /* 0x00 */ s32 step; // y step between the column's points / крок y між точками стовпця
    /* 0x04 */ s32 y; // y of the first point / y першої точки
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ u8 uv[4][12]; // UV of the four strips (TexUV_Set) / UV чотирьох смуг (TexUV_Set)
    /* 0x44 */ SVec16 v[25][2];
} Ring43F8;
extern Ring43F8 gRingMesh;

// Uploads the TIM from src + 0x14 to VRAM: the image — to the page from entry n of table gVramLayout (slot[12]), the
// palette — 0x3F rows lower; copies the header words of src into gRingMesh, fills the UV of the four strips
// gRingMesh.uv (16 pixels wide each, the last — 15), calls Ring_BuildVerts and sets D_8005B308 = 1
// Вивантажує TIM із src + 0x14 у VRAM: зображення — на сторінку із запису n таблиці gVramLayout (slot[12]), палітру —
// на 0x3F рядків нижче; копіює слова заголовка src у gRingMesh, заповнює UV чотирьох смуг gRingMesh.uv (по 16 пікселів
// завширшки, остання — 15), викликає Ring_BuildVerts і ставить D_8005B308 = 1
void Tim_Upload(u8* src, s32 n) {
    s32 r[4];
    TIM_IMAGE img;
    VramLayout* t;
    s32 i;
    s32 k;
    Rect16* p;
    Rect16* c;

    Tim_Load(&img, (u32*)(src + 0x14));
    t = gVramLayout;
    k = n - 1;
    p = img.prect;
    p->x = (t[k].slot[12].page & 0xF) << 6;
    p->y = t[k].slot[12].y + ((t[k].slot[12].page & 0x10) << 4);
    LoadImage(p, img.paddr);
    c = img.crect;
    c->x = (t[k].slot[12].page & 0xF) << 6;
    c->y = t[k].slot[12].y + ((t[k].slot[12].page & 0x10) << 4) + 0x3F;
    LoadImage(c, img.caddr);
    gRingMesh.step = *(s32*)(src + 4);
    gRingMesh.y = *(s32*)(src + 8);
    gRingMesh.unkC = *(s32*)(src + 0xC);
    gRingMesh.unk10 = *(s32*)(src + 0x10);
    for (i = 0; i < 4; i++) {
        r[2] = i == 3 ? 15 : 16;
        r[3] = 0x3E;
        r[0] = ((t[k].slot[12].page & 0xF) << 6) + i * 16;
        r[1] = ((t[k].slot[12].page & 0x10) << 4) + t[k].slot[12].y;
        TexUV_Set(gRingMesh.uv[i], 8, r, c->x, c->y);
    }
    Ring_BuildVerts();
    D_8005B308 = 1;
}

// Builds the vertex ring gRingMesh — 25 columns of 2 points (sin/cos of angle a with step 0xAA00, the last column
// closes the ring at start), y grows by step.
// The sin/cos table — via pointers ps/pc computed after j = 0 (then loop.c hoists the table address out of the outer
// loop after the v/y bases); (p++)->y places p++ right after the second lh.
// Будує кільце вершин gRingMesh — 25 стовпців по 2 точки (sin/cos кута a з кроком 0xAA00, останній стовпець замикає
// кільце на start), y зростає на step.
// Таблиця sin/cos — через покажчики ps/pc, обчислені після j = 0 (тоді loop.c виносить адресу таблиці з зовнішнього
// циклу після баз v/y); (p++)->y ставить p++ одразу за другим lh.
void Ring_BuildVerts(void) {
    s32 step;
    s32 start;
    s32 da;
    s32 a;
    s32 i;
    s32 j;
    s32 y;
    s32 k;
    SVec16* p;
    s16* ps;
    s16* pc;

    start = 0;
    a = start;
    da = 0xAA00;
    step = gRingMesh.step;
    for (i = 0; i < 25; i++) {
        if (i == 24) {
            a = start;
        } else {
            a &= 0xFFF00;
        }
        k = (a >> 8) & 0xFFF;
        p = gRingMesh.v[i];
        y = gRingMesh.y;
        j = 0;
        ps = &((s16*)gSinCosTbl)[k << 1];
        pc = &((s16*)gSinCosTbl)[(k << 1) | 1];
        for (; j < 2; j++) {
            s32 sn;
            s32 cs;
            sn = *ps;
            p->x = sn;
            cs = *pc;
            p->z = cs;
            (p++)->y = y;
            y += step;
        }
        a += da;
    }
}

typedef struct {
    u8 r, g, b, cd;
} Col611C4;

// Fullscreen quad 0x180×0xF0 in D_800523D0 (vertices in order 0, 1, 3, 2): paints the top vertices with color +0x28,
// the bottom ones with +0x2C; D_8005AD28 = 1
// Повноекранний чотирикутник 0x180×0xF0 у D_800523D0 (вершини в порядку 0, 1, 3, 2): верхні вершини фарбує кольором
// +0x28, нижні — +0x2C; D_8005AD28 = 1
void Screen_DrawGradient(void) {
    u8* g = D_800523D0;
    Col611C4* s0;
    Col611C4* s1;
    Col611C4* d;

    D_8005AD28 = 1;
    *(s16*)(g + 0x0) = 0;
    *(s16*)(g + 0x2) = 0;
    *(s16*)(g + 0x4) = 0x180;
    *(s16*)(g + 0x6) = 0;
    *(s16*)(g + 0xC) = 0;
    *(s16*)(g + 0xE) = 0xF0;
    *(s16*)(g + 0x8) = 0x180;
    *(s16*)(g + 0xA) = 0xF0;
    s0 = (Col611C4*)(g + 0x28);
    s1 = (Col611C4*)(g + 0x2C);
    d = (Col611C4*)(g + 0x10);
    d[0].r = s0->r;
    d[0].g = s0->g;
    d[0].b = s0->b;
    d[1].r = s0->r;
    d[1].g = s0->g;
    d[1].b = s0->b;
    d[3].r = s1->r;
    d[3].g = s1->g;
    d[3].b = s1->b;
    d[2].r = s1->r;
    d[2].g = s1->g;
    d[2].b = s1->b;
}

typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ u16 x;
    /* 0x12 */ u16 y;
    /* 0x14 */ u16 w;
    /* 0x16 */ u16 h;
    /* 0x18 */ u16 u;
    /* 0x1A */ u16 v;
    /* 0x1C */ u16 tpage;
    /* 0x1E */ u16 clut;
    /* 0x20 */ u8 pad20[8]; // size 0x28 — from the Font_Upload stack frame / розмір 0x28 — з кадру стеку Font_Upload
} TexLoad;

// Image block 0x40 in a texture file: VRAM coordinates, texture page and u/v within it, upload (LoadImage); if it is
// followed by palette block 0x23 — uploads the palette too and computes clut. Returns t
// Блок зображення 0x40 у файлі текстур: координати у VRAM, сторінка текстури й u/v у ній, вивантаження (LoadImage);
// якщо за ним іде блок палітри 0x23 — вивантажує й палітру та рахує clut. Повертає t
u8* TexBlk_Upload(u8* t, TexLoad* d) {
    Rect16 r;
    u8* c;
    u32 n;

    switch (t[0]) {
    case 0x23:
        break;
    case 0x40:
        d->x = ((TimBlk*)t)->x;
        d->y = *(u16*)(t + 0xE) & 0xFFF;
        d->w = *(u16*)(t + 4);
        d->h = *(u16*)(t + 6);
        d->tpage = (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
        d->u = (*(s32*)(t + 0xC) & 0xFFF) % 64 << 2;
        d->v = (*(s16*)(t + 0xE) & 0xFFF) % 256;
        r.x = d->x;
        r.y = d->y;
        r.w = (s16)d->w >> 2;
        r.h = d->h;
        LoadImage(&r, t + 0x10);
        n = *(u32*)t >> 8;
        if (n != 0) {
            c = t + n * 16;
            if (c[0] != 0x23) {
                return t;
            }
            r.x = ((TimBlk*)c)->x;
            r.y = *(u16*)(c + 0xE) & 0xFFF;
            r.w = *(u16*)(c + 4);
            r.h = *(u16*)(c + 6);
            LoadImage(&r, c + 0x10);
            d->clut = (*(u32*)(c + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(c + 0xC) >> 4 & 0x3F);
        }
        break;
    case 0x41:
    case 0x42:
        break;
    }
    return t;
}

// Uploads font k to VRAM: coordinates x = D_8005B54E, y = D_8005B550 (then y shifts by the height), makes it current
// (D_8005B554) and writes into it the texture page and u/v from TexBlk_Upload
// Вивантажує шрифт k у VRAM: координати x = D_8005B54E, y = D_8005B550 (далі y зсувається на висоту), робить його
// поточним (D_8005B554) і записує в нього сторінку текстури й u/v з TexBlk_Upload
void Font_Upload(s8 k) {
    TexLoad d;
    FontSlot* f = &gFonts[k];

    ((TimBlk*)f->hdr)->x = D_8005B54E;
    ((TimBlk*)f->hdr)->y = D_8005B550;
    D_8005B554 = f;
    D_8005B550 += ((TimBlk*)f->hdr)->h;
    TexBlk_Upload(f->hdr, &d);
    D_8005B554->tpage = d.tpage;
    D_8005B554->u = d.u;
    D_8005B554->v = d.v;
    D_8005B554->clut = 0;
    D_8005B554->unk2 = 3;
}

#ifdef NON_MATCHING
// Font_Load (I): 19 instructions — after copying the header (*buf = hdr) the original rereads buf from the stack for
// File_ReadUnaligned(buf + 0x20), ours GCC takes it from v0; permuter found only a hack with an extra read of buf
// 2026-12-13: 21 → 19 — arguments of Clut_Upload as (s16), as in ovl_f (the original loads lh). The reread of buf from
// the stack is produced by wrapping buf/size in a local struct, but then GCC rereads buf also after the writes to
// D_8005B554 (21); size = … before *buf = hdr — 15 in the quick score, but with a different order and an extra move
// 2026-12-13 (wave 2): memcpy/__builtin_memcpy instead of *buf = hdr (19), size = … before the copy (15, but the size
// write before the copy and an extra move), buf/size in a local struct (21: rereads buf also after the writes to
// D_8005B554). The reread of buf in the original is before the copy, i.e. it is not aliasing: CSE does not know that
// buf == v0 — 19
// FontFile (struct below): font file header (0x20 bytes)
// 2026-12-13 (wave 4): mechanism: buffer on the stack (ADDRESSOF); CSE substitutes v0 for the read of buf after the
// copy, and for __builtin_memcpy the read stays until lreg (sched1 hoists it above the copy), but reload_cse_regs again
// replaces lw with move a1,v0 — in the original there seems to be a block boundary (label) between sw v0,184(sp) and
// the read. else branch first (buf already in memory) — 157; 19
// Purpose: loads font name (path D_8005B744 with directory D_80052478) into a free one of the 4 gFonts slots (starting
// from the one after D_8005B540): split ≠ 0 — the header and the glyph table separately from the image (the image is
// only uploaded to VRAM and freed), otherwise the whole file; show — whether to upload to VRAM (Font_Upload or
// func_80066188 in mode 2). Computes the largest glyph width and height. Returns the slot number (-1 — none/error, 0 —
// file not found without split). Render: font in VRAM.
// Checked against asm 2026-12-14: logic matches.
// Font_Load (I): 19 інструкцій — оригінал після копіювання заголовка (*buf = hdr) перечитує buf зі стеку для
// File_ReadUnaligned(buf + 0x20), у нас GCC бере його з v0; permuter знайшов лише хак із зайвим читанням buf
// 2026-12-13: 21 → 19 — аргументи Clut_Upload як (s16), як у ovl_f (оригінал завантажує через lh). Повторне читання buf
// зі стеку дає обгортка buf/size у локальну структуру, але тоді GCC перечитує buf і після записів у D_8005B554 (21);
// size = … перед *buf = hdr — 15 у швидкій оцінці, але з іншим порядком і зайвим move
// 2026-12-13 (хвиля 2): memcpy/__builtin_memcpy замість *buf = hdr (19), size = … перед копією (15, але запис size до
// копії і зайвий move), buf/size у локальній структурі (21: перечитує buf і після записів у D_8005B554). Перечитування
// buf в оригіналі стоїть до копії, тобто це не аліасинг: CSE не знає, що buf == v0 — 19
// FontFile (структура нижче): заголовок файлу шрифту (0x20 байтів)
// 2026-12-13 (хвиля 4): механізм: буфер на стеку (ADDRESSOF); CSE підставляє v0 замість читання buf після копії, а для
// __builtin_memcpy читання лишається до lreg (sched1 піднімає його вище копії), але reload_cse_regs знову замінює lw на
// move a1,v0 — в оригіналі між sw v0,184(sp) і читанням, схоже, межа блоку (мітка). else-гілка першою (buf уже в
// пам’яті) — 157; 19
// Призначення: завантажує шрифт name (шлях D_8005B744 з каталогом D_80052478) у вільний із 4 слотів gFonts (спершу
// наступний за D_8005B540): split ≠ 0 — заголовок і таблиця гліфів окремо від зображення (зображення лише
// вивантажується у VRAM і звільняється), інакше файл цілком; show — чи вивантажувати у VRAM (Font_Upload або
// func_80066188 у режимі 2). Рахує найбільші ширину й висоту гліфа. Повертає номер слота (-1 — немає/помилка, 0 — файл
// не знайдено без split). Рендер: шрифт у VRAM.
// Звірено з asm 2026-12-14: логіка збігається.
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s32 size; // file size / розмір файлу
    /* 0x08 */ u16 pad8;
    /* 0x0A */ u16 count; // glyph count / кількість гліфів
    /* 0x0C */ u8 padC[8];
    /* 0x14 */ s32 glyphs; // glyph table offset (11 bytes each) / зміщення таблиці гліфів (по 11 байтів)
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ s32 hdrSize; // image offset / зміщення зображення
} FontFile;
extern char D_8005B744[];
void func_80066188(s8 slot);
s8 Font_Load(char* name, s32 show, s32 split) {
    char path[0x80];
    FontFile hdr;
    FontFile* buf;
    s32 size;
    u8* img;
    s32 fd;
    s32 n;
    s32 m;
    s32 i;
    s8 slot;
    u8* g;
    s8 h;

    slot = -1;
    if (gClutNext == 0) {
        D_8005B554->clut = Clut_Upload(D_80053A68, (s16)D_8005B54E, (s16)D_8005B550);
        D_8005B550++;
    }
    i = D_8005B540 + 1;
    if (i >= 4) {
        i = 0;
    }
    if (gFonts[i].unk0 == 0) {
        slot = i;
    } else {
        for (i = 0; i < 4; i++) {
            if (gFonts[i].unk0 == 0) {
                slot = i;
                break;
            }
        }
    }
    if (split != 0) {
        sprintf(path, D_8005B744, D_80052478, name);
        fd = File_OpenOnDevice(path, gFileDevice);
        if (fd < 0) {
            return -1;
        }
        if (File_ReadUnaligned(fd, (u8*)&hdr, 0x20, 0) != 0x20) {
            goto fail;
        }
        m = hdr.hdrSize;
        n = hdr.size - m;
        buf = Mem_Alloc(m, 1);
        if (buf == NULL) {
            goto fail;
        }
        *buf = hdr;
        size = m - 0x20;
        if (File_ReadUnaligned(fd, (u8*)buf + 0x20, size, 0) != size) {
            goto fail;
        }
        if ((img = Mem_Alloc(n, 1)) == NULL) {
            goto fail;
        }
        if (File_ReadUnaligned(fd, img, n, 0) != n) {
        fail:
            File_CloseFd(fd);
            return -1;
        }
        File_CloseFd(fd);
        if (slot != -1) {
            D_8005B540 = slot;
            D_8005B554 = &gFonts[slot];
            D_8005B554->unk0 = 1;
            D_8005B554->unk4 = buf;
            D_8005B554->unk8 = (u8*)buf + buf->glyphs;
            D_8005B554->hdr = img;
            if (gGameState->mode == 2) {
                func_80066188(slot);
            } else {
                Font_Upload(slot);
            }
            Mem_Free(img);
        }
    } else {
        sprintf(path, D_8005B744, D_80052478, name);
        if (File_LoadAllocOnDevice(path, gFileDevice, (void**)&buf, &size, 0) < 0) {
            return 0;
        }
        if (slot != -1) {
            D_8005B540 = slot;
            D_8005B554 = &gFonts[slot];
            D_8005B554->unk0 = 1;
            D_8005B554->unk4 = buf;
            D_8005B554->unk8 = (u8*)buf + buf->glyphs;
            D_8005B554->hdr = (u8*)buf + buf->hdrSize;
            if (show != 0) {
                if (gGameState->mode == 2) {
                    func_80066188(slot);
                } else {
                    Font_Upload(slot);
                }
            }
        }
    }
    if (D_8005B554->unk0 == 1) {
        D_8005B554->maxW = 0;
        D_8005B554->maxH = 0;
        for (i = 0; i < ((FontFile*)D_8005B554->unk4)->count; i++) {
            g = D_8005B554->unk8 + i * 11;
            if (g[3] > D_8005B554->maxW) {
                D_8005B554->maxW = g[3];
            }
            h = g[8];
            if (D_8005B554->maxH < h) {
                D_8005B554->maxH = h;
            }
        }
    }
    return slot;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Font_Load);
#endif

void func_80061994(void) {
    D_8005B308 = 0;
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B744);

// gamebin file section header
// Заголовок розділу файлу gamebin
typedef struct {
    /* 0x0 */ u16 ver;
    /* 0x2 */ u16 n;
    /* 0x4 */ s32 size;
} GameBinHdr;

void func_80061C24(u16* p, u8* src);

// Reads data\gamebinN.dat (N — player count): the section table, the section of the current track and calls
// func_80061C24 for each data entry.
// Note: `val` is one variable in two roles (the number of bytes read and the entry offset in the loop); with a separate
// variable for the offset GCC loads tbl[i] into a0 instead of v0.
// Читає data\gamebinN.dat (N — кількість гравців): таблицю розділів, розділ поточної траси і для кожного запису даних
// викликає func_80061C24.
// Примітка: `val` — одна змінна у двох ролях (кількість прочитаних байтів і зміщення запису в циклі); з окремою змінною
// для зміщення GCC завантажує tbl[i] у a0 замість v0.
void GameBin_Load(void) {
    static const char fmt[24] = "data\\gamebin%d.dat";
    char path[0x400];
    GameBinHdr hdr;
    struct {
        GameBinHdr h;
        s32 pad;
    } sec;
    s32 fd;
    s32 size;
    s32* tbl;
    u8* data;
    s32 ver;
    s32 i;
    s32 val;

    func_80061994();
    sprintf(path, fmt, gGameState->numPlayers);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        return;
    }
    if (File_ReadUnaligned(fd, (u8*)&hdr, 8, 0) != 8 || (ver = hdr.ver) != 0x103 || hdr.n < gGameState->course) {
        File_CloseFd(fd);
        return;
    }
    size = hdr.n * 4;
    tbl = Mem_Alloc(size, 1);
    if (tbl == NULL) {
        File_CloseFd(fd);
        return;
    }
    if (File_ReadUnaligned(fd, (u8*)tbl, size, 0) != size) {
        File_CloseFd(fd);
        Mem_Free(tbl);
        return;
    }
    if (tbl[gGameState->course - 1] == 0x7FFFFFFF) {
        File_CloseFd(fd);
        Mem_Free(tbl);
        return;
    }
    File_SeekFd(fd, tbl[gGameState->course - 1], 1);
    size = 12;
    if (File_ReadUnaligned(fd, (u8*)&sec, size, 0) != size) {
        File_CloseFd(fd);
        Mem_Free(tbl);
        return;
    }
    Mem_Free(tbl);
    if (sec.h.ver != ver) {
        File_CloseFd(fd);
        return;
    }
    {
        s32 len = sec.h.n * 4;
        tbl = Mem_Alloc(len, 1);
        if (tbl == NULL) {
            File_CloseFd(fd);
            return;
        }
        if ((val = File_ReadUnaligned(fd, (u8*)tbl, len, 0)) != len) {
            File_CloseFd(fd);
            Mem_Free(tbl);
            return;
        }
        size = sec.h.size - 12 - val;
    }
    data = Mem_Alloc(size, 1);
    if (data == NULL) {
        Mem_Free(tbl);
        File_CloseFd(fd);
        return;
    }
    if (File_ReadUnaligned(fd, data, size, 0) != size) {
        File_CloseFd(fd);
        Mem_Free(tbl);
        return;
    }
    File_CloseFd(fd);
    for (i = 0; i < sec.h.n; i++) {
        val = tbl[i];
        func_80061C24((u16*)(data + val), data + val + 4);
    }
    Mem_Free(data);
    Mem_Free(tbl);
}

void func_80061C24(u16* p, u8* src) {
    switch (*p) {
    case 0:
        break;
    case 1:
        func_80062384((s32)p, src);
        break;
    case 7:
        SceneLight_SetFx((s32)p, src);
        break;
    case 2:
        Light_Setup(p, src);
        break;
    case 3:
        Tim_Upload(src, gGameState->numPlayers);
        break;
    case 4:
        Pal_LoadToVram(p, src);
        break;
    case 5:
        TexRects_Load(p, src);
        break;
    case 6:
        func_800626E4((s32)p, src);
        break;
    case 8:
        func_8006270C(p, (s32)src);
        break;
    case 9:
        func_80062750(p, (s32)src);
        break;
    case 10:
        func_800627A8(p, src);
        break;
    }
}

#ifdef NON_MATCHING
// Pal_LoadToVram (I): 50 structural mismatches (2026-10-29, from Ghidra; was 67). The second loop — with pointers over
// D_8006B4EC and off, two-dimensional arrays [n][...] (the original computes n·11 in the loop), the new off[8] goes
// straight into LoadImage (pal). Remaining: register allocation and order in the second loop body; the first loop with
// a pointer is worse; the slot for r.y is read separately into slot (like sVar1 in Ghidra), so sel++ is in the body
// after it
// VramPage (struct below): VRAM page in a gVramLayout entry (an entry is 22 such elements, 0x58 bytes)
// 2026-12-13 (wave 5): 75. The original computes n*11 in the second loop every time (loop.c does not hoist: "not
// desirable"), while ours hoists the multiplication chain (s4/s3) and s8 appears; src in the original is in two
// registers (s4 for "+ src", s7 for o). off[i] += (s32)off with o = src — 76, without o — 127
// Checked against asm 2026-12-14: logic matches.
// Pal_LoadToVram (I): 50 структурних розбіжностей (2026-10-29, з Ghidra; було 67). Другий цикл — вказівниками по
// D_8006B4EC і off, двовимірні масиви [n][...] (оригінал рахує n·11 у циклі), нове off[8] одразу йде в LoadImage (pal).
// Лишилося: розподіл регістрів і порядок у тілі другого циклу; перший цикл із вказівником гірший; слот для r.y
// читається окремо в slot (як sVar1 у Ghidra), тому sel++ — у тілі після нього
// VramPage (структура нижче): сторінка VRAM у записі gVramLayout (запис — 22 такі елементи, 0x58 байтів)
// 2026-12-13 (хвиля 5): 75. Оригінал рахує n*11 у другому циклі щоразу (loop.c не виносить: «not desirable»), а в нас
// ланцюг множення винесено (s4/s3) і з'являється s8; src в оригіналі — у двох регістрах (s4 для «+ src», s7 для o).
// off[i] += (s32)off з o = src — 76, без o — 127
// Звірено з asm 2026-12-14: логіка збігається.
typedef struct {
    /* 0x0 */ u8 unk0;
    /* 0x1 */ u8 y;
    /* 0x2 */ u8 page;
    /* 0x3 */ u8 unk3;
} VramPage;

// Palette slot in D_80053254 (8 bytes): start in VRAM, column count and step
// Слот палітр у D_80053254 (8 байтів): початок у VRAM, кількість стовпців і крок
typedef struct {
    /* 0x0 */ u16 x;
    /* 0x2 */ u16 y;
    /* 0x4 */ u8 cols;
    /* 0x5 */ u8 pad5;
    /* 0x6 */ u8 step;
    /* 0x7 */ u8 pad7;
} PalSlot;

typedef struct {
    /* 0x0 */ s16 slot;
    /* 0x2 */ s16 unk2;
} PalSel;

extern s16 D_8005B370;
extern PalSel D_8006B4EC[12];
extern u16 gPalClutIds[12];

void Pal_LoadToVram(u16* p, u8* src) {
    Rect16 r;
    TIM_IMAGE img;
    s32* off = (s32*)src;
    s32 n = gGameState->numPlayers;
    s32 i;
    s32 k;
    u8* t = (u8*)gVramLayout;
    VramPage* e;
    PalSel* sel;
    PalSlot* ps;
    s32* o;
    u32* pal;
    s32 slot;

    for (i = 0, k = 7; i < 4; i++, k--) {
        off[i] += (s32)src;
        Tim_Load(&img, (u32*)off[i]);
        if (i != 3) {
            e = (VramPage*)&t[(n - 1) * 0x58 + k * 4];
            r.x = (e->page & 0xF) << 6;
            r.y = e->y + ((e->page & 0x10) << 4);
            r.w = img.prect->w;
            r.h = img.prect->h;
            LoadImage(&r, img.paddr);
            if (i == 0) {
                D_8005B370 = (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
            }
        }
    }
    n--;
    for (i = 0, sel = D_8006B4EC, o = off; i < 12; i++) {
        pal = (u32*)(o[8] += (s32)src);
        r.x = ((gVramLayout[n].slot[sel->slot].page & 0xF) << 6) + ((PalSlot(*)[22])D_80053254)[n][sel->slot].x +
              (s16)(i % ((PalSlot(*)[22])D_80053254)[n][sel->slot].cols) * ((PalSlot(*)[22])D_80053254)[n][sel->slot].step;
        slot = sel->slot;
        o++;
        sel++;
        r.w = 16;
        r.h = 1;
        r.y = ((gVramLayout[n].slot[slot].page & 0x10) << 4) + ((PalSlot(*)[22])D_80053254)[n][slot].y +
              (s16)(i / ((PalSlot(*)[22])D_80053254)[n][slot].cols);
        LoadImage(&r, pal);
        gPalClutIds[i] = (r.y << 6) | ((r.x >> 4) & 0x3F);
    }
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Pal_LoadToVram);
#endif

#ifdef NON_MATCHING
// TexRects_Load (I): 243 instructions (the count matches) — register and spill allocation (the original keeps src,
// numPlayers, (n-1)*11, i*4, i*0x1C on the stack); permuter (900 s) — 8595 → 5645
// TexPos (struct below): texture location within the page and palette count
// Checked against asm 2026-12-14: logic matches.
// TexRects_Load (I): 243 інструкції (кількість збігається) — розподіл регістрів і спілів (оригінал тримає src,
// numPlayers, (n-1)*11, i*4, i*0x1C на стеку); permuter (900 с) — 8595 → 5645
// TexPos (структура нижче): розташування текстури в сторінці й кількість палітр
// Звірено з asm 2026-12-14: логіка збігається.
typedef struct {
    /* 0x0 */ u8 u;
    /* 0x1 */ u8 v;
    /* 0x2 */ u16 nclut;
} TexPos;
extern TexPos D_8006B4C0[];
extern Rect16 D_8005B398;
void TexRects_Load(u16* p, u8* src) {
    Rect16 r;
    TIM_IMAGE img;
    s32 buf[16];
    s32* w;
    u8* t;
    TexRect* e;
    s32 n;
    s32 i;
    s32 j;
    s32 k;

    k = 0;
    w = (s32*)src;
    n = gGameState->numPlayers;
    t = (u8*)&gVramLayout[n - 1];
    for (i = 0; i < 11; i++) {
        w[i] += (s32)src;
        e = &gTexRects[i];
        Tim_Load(&img, (u32*)w[i]);
        r.x = D_8006B4C0[i].u + ((t[0x36] & 0xF) << 6);
        r.y = D_8006B4C0[i].v + (t[0x35] + ((t[0x36] & 0x10) << 4));
        r.w = img.prect->w;
        r.h = img.prect->h;
        e->u = D_8006B4C0[i].u * 4;
        e->v = ((t[0x36] & 0x10) << 4) + t[0x35] + D_8006B4C0[i].v;
        e->w = r.w * 4;
        e->h = img.prect->h;
        LoadImage(&r, img.paddr);
        if (i == 0) {
            e->tpage = ((r.y & 0x100) >> 4) | ((r.x & 0x3FF) >> 6) | 0x40 | ((r.y & 0x200) << 2);
        } else {
            e->tpage = ((r.y & 0x100) >> 4) | ((r.x & 0x3FF) >> 6) | ((r.y & 0x200) << 2);
        }
        e->nclut = D_8006B4C0[i].nclut;
        for (j = 0; j < e->nclut; j++) {
            ((s32*)src)[k + 22] += (s32)src;
            r.x = ((t[0x36] & 0xF) << 6) + (*(u16*)&D_80053254[(n - 1) * 0xB0 + 0x68] +
                                             (k % D_80053254[(n - 1) * 0xB0 + 0x6C]) * D_80053254[(n - 1) * 0xB0 + 0x6E]);
            r.y = ((t[0x36] & 0x10) << 4) + (*(u16*)&D_80053254[(n - 1) * 0xB0 + 0x6A] + k / D_80053254[(n - 1) * 0xB0 + 0x6C]);
            r.w = 16;
            r.h = 1;
            LoadImage(&r, (u32*)((s32*)src)[k++ + 22]);
            e->clut[j] = (r.y << 6) | ((r.x >> 4) & 0x3F);
        }
    }
    t = (u8*)&gVramLayout[n - 1];
    D_8005B398.x = ((t[0x36] & 0xF) << 6) + 12;
    D_8005B398.w = 0x20;
    D_8005B398.h = 1;
    D_8005B398.y = t[0x35] + ((t[0x36] & 0x10) << 4) + 0x78;
    for (i = 15; i >= 0; i--) {
        buf[i] = 0;
    }
    LoadImage(&D_8005B398, (u32*)buf);
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", TexRects_Load);
#endif

void func_80062384(s32 a, u8* c) {
    D_800523D0[0x28] = c[0];
    D_800523D0[0x29] = c[1];
    D_800523D0[0x2A] = c[2];
    D_800523D0[0x2C] = c[4];
    D_800523D0[0x2D] = c[5];
    D_800523D0[0x2E] = c[6];
    D_800523D0[0x20] = c[8];
    D_800523D0[0x21] = c[9];
    D_800523D0[0x22] = c[0xA];
    D_800523D0[0x24] = c[0xC];
    D_800523D0[0x25] = c[0xD];
    D_800523D0[0x26] = c[0xE];
    Screen_DrawGradient();
}

void SceneLight_SetFx(s32 a, u8* b) {
    SceneLight* d = &gSceneLight;
    u8* c = D_800D4CA8;

    d->fxCol = *(s32*)(b + 0x480);
    d->shade = *(u16*)(b + 0x484) - 0x100;
    d->shadeInv = 0x100 - d->shade;
    Mem_Copy32(c, b, 0x480);
    d->shadowCol = ((0xFF - c[2]) / 6 << 16) | ((0xFF - c[1]) / 6 << 8) | ((0xFF - c[0]) / 6);
}

s32 Fix_Mul64(s32 a, s32 b);

// Sets up the scene light gSceneLight from entry src: direction by angles src+0x1C and src+0x20 (×11, sine table),
// light vector lv = direction × −100 (Vec3_ScaleS, >> 10), the position, fraction unk30 and the coordinates scaled by
// it, color from bytes 2, 6 and 0xA
// Налаштовує світло сцени gSceneLight із запису src: напрямок за кутами src+0x1C і src+0x20 (×11, таблиця синусів),
// вектор світла lv = напрямок × −100 (Vec3_ScaleS, >> 10), позицію, частку unk30 і масштабовані нею координати, колір
// із байтів 2, 6 і 0xA
void Light_Setup(u16* p, u8* src) {
    SceneLight* d = &gSceneLight;
    s16* t;
    s32 tmp[3];
    s32 a;
    s32 b;
    s16* lv;

    a = *(s32*)(src + 0x1C) * 11;
    b = *(s32*)(src + 0x20) * 11;
    t = (s16*)gSinCosTbl;
    d->dir.x = -t[(a & 0xFFF) << 1];
    d->dir.z = -t[((a & 0xFFF) << 1) | 1];
    d->dir.y = t[((b / 4) & 0xFFF) << 1];
    Vec3_ScaleS(-100 << 16, &d->dir.x, tmp);
    d->lv.x = tmp[0] >> 10;
    lv = &d->lv.x; // separate pointer to lv: direct d->lv.y/.z breaks the match (the original keeps the address in a register) / окремий покажчик на lv: з d->lv.y/.z напряму збіг ламається (оригінал тримає адресу в регістрі)
    lv[1] = tmp[1] >> 10;
    lv[2] = tmp[2] >> 10;
    d->dir.y = t[(b & 0xFFF) << 1];
    d->sunAzim = a;
    d->sunElev = b / 4;
    d->flags = *(s32*)(src + 0x18);
    d->pos[0] = *(s32*)(src + 0);
    d->pos[1] = *(s32*)(src + 4);
    d->pos[2] = *(s32*)(src + 8);
    d->unk30 = *(s32*)(src + 0xC);
    d->unk34[0] = Fix_Mul64(0x10000 - d->unk30, *(s32*)(src + 0));
    d->unk34[1] = Fix_Mul64(0x10000 - d->unk30, *(s32*)(src + 4));
    d->unk34[2] = Fix_Mul64(0x10000 - d->unk30, *(s32*)(src + 8));
    d->col[1] = *(s32*)(src + 0x10);
    d->col[2] = *(s32*)(src + 0x14);
    d->col[0] = (src[0xA] << 16) | (src[6] << 8) | src[2];
}

void func_800626E4(s32 a, void* src) {
    Mem_Copy32(D_800D83B0, src, 0x340);
}

void func_8006270C(u16* p, s32 a) {
    s32 v = p[1] - 4;

    if (!(*(u32*)((u8*)gGameState + 4) & 0x18)) {
        Res_ParseChunks((u8*)a, v);
    }
}

void func_80062750(u16* p, s32 a) {
    if ((*(u32*)&gGameState->raceMode & 0x18) != 8 || gGameState->raceMode == 0x2C) {
        Res_ParseChunks((u8*)a, p[1] - 4);
    }
}

void func_800627A8(u16* p, void* src) {
    if (p[1] - 4 == 0x5F8) {
        Mem_Copy32(gSkyGrid, src, 0x5F8);
        D_8005AD24 = 1;
    } else {
        D_8005AD24 = 0;
    }
}

// D_8005B40C entry (0x48 bytes)
// Запис D_8005B40C (0x48 байтів)
typedef struct {
    /* 0x00 */ u8 pad0[0x14];
    /* 0x14 */ s32 unk14;
    /* 0x18 */ u8 pad18[0x1C - 0x18];
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ u8 pad20[0x24 - 0x20];
    /* 0x24 */ s32 n0;
    /* 0x28 */ s32 n1;
    /* 0x2C */ u8 pad2C[0x48 - 0x2C];
} Unk40C;

extern Unk40C* D_8005B40C;
extern s32 gSndBank;
extern s32 D_8005B420;
extern s32 D_8005B3FC;
extern void* D_8005B3F8;
extern void* D_8005B418;
extern void* D_8005B3F0;
extern Strm D_800D6858;
extern s32 D_8005B438;
extern s32 D_8005B3E8;

void AnimNoiz_ResetSlot(s32 i);
// Prepares race sound: resets the SPU, allocates entries D_8005B40C, D_8005B42C and tables D_8005B410 (for one or two
// players), reads the header of "DATA\RASHNZ_E.DAT" and loads banks from it: the common one, D_8005B418, the bike
// sounds of the players (by unk48[i] / 9) and, in a mode with bit 1, random bank 6 or 7 (D_8005B3F0). Opens the stream
// "DATA\AUDTAUNT.STR" (D_800D6858), resets slots D_800D6AA0 and sets the music volume
// Готує звук гонки: скидає SPU, виділяє записи D_8005B40C, D_8005B42C і таблиці D_8005B410 (на одного або двох
// гравців), читає заголовок «DATA\RASHNZ_E.DAT» і завантажує з нього банки: загальний, D_8005B418, звуки мотоциклів
// гравців (за unk48[i] / 9) і, у режимі з бітом 1, випадковий банк 6 або 7 (D_8005B3F0). Відкриває потік
// «DATA\AUDTAUNT.STR» (D_800D6858), скидає слоти D_800D6AA0 і задає гучність музики
void RaceSnd_Setup(void) {
    s32 h[8][3];
    s32 fd;
    u8* buf;
    s32 a;
    s32 b;
    s32 c;
    s32 i;

    a = gGameState->unk48[0] / 9;
    c = 6;
    b = 0;
    Snd_SetReverbDepth(0, 0);
    Snd_ResetVoices();
    Snd_StopAll();
    Snd_ResetVoiceTables();
    if (D_8005B40C == NULL) {
        D_8005B40C = Mem_Alloc(gGameState->numPlayers * 0x48, 0);
        Mem_Set32(D_8005B40C, 0, gGameState->numPlayers * 0x48);
    }
    if (D_8005B42C == NULL) {
        D_8005B42C = Mem_Alloc(gGameState->numPlayers * 0x84, 0);
        Mem_Set32(D_8005B42C, 0, gGameState->numPlayers * 0x84);
    }
    if (D_8005B410[0] == 0) {
        D_8005B410[0] = (s32)Mem_Alloc(0x160, 0);
        Mem_Set32((void*)D_8005B410[0], 0, 0x160);
    }
    if (gGameState->numPlayers == 1) {
        D_8005B40C[0].unk14 = 0x40;
        D_8005B40C[0].n0 = 5;
        D_8005B40C[0].n1 = 3;
        if (gGameState->raceMode == 0x21) {
            D_8005B40C[0].n0--;
            D_8005B40C[0].n1++;
        }
        AnimNoiz_ResetSlot(0);
    } else {
        if (D_8005B410[1] == 0) {
            D_8005B410[1] = (s32)Mem_Alloc(0x160, 0);
            Mem_Set32((void*)D_8005B410[1], 0, 0x160);
        }
        D_8005B40C[1].unk14 = 0x7F;
        D_8005B40C[0].unk14 = 0;
        D_8005B40C[0].n0 = 3;
        D_8005B40C[0].n1 = 2;
        D_8005B40C[1].n0 = 3;
        D_8005B40C[1].n1 = 2;
        AnimNoiz_ResetSlot(0);
        AnimNoiz_ResetSlot(1);
    }
    fd = File_OpenOnDevice("DATA\\RASHNZ_E.DAT", gFileDevice);
    if (fd < 0) {
        return;
    }
    File_ReadUnaligned(fd, (u8*)h, 0x60, 0);
    if (gGameState->numPlayers == 1) {
        D_8005B3F8 = Mem_Alloc(h[0][1], 0);
    } else {
        D_8005B3F8 = Mem_Alloc(h[1][1], 0);
    }
    D_8005B418 = Mem_Alloc(h[2][1], 0);
    D_8005B42C[0].buf = Mem_Alloc(h[a + 3][1], 0);
    if (gGameState->numPlayers == 2) {
        b = gGameState->unk48[1] / 9;
        D_8005B42C[1].buf = Mem_Alloc(h[b + 3][1], 0);
    }
    c += (u8)GetRCnt(0xF2000002) >> 7;
    if (gGameState->raceMode & 1) {
        D_8005B3F0 = Mem_Alloc(h[c][1], 0);
    }
    buf = Mem_Alloc(0x40000, 0);
    if (gGameState->numPlayers == 1) {
        gSndBank = SndBank_LoadFd(fd, h[0], (SndBank**)&D_8005B3F8, buf);
    } else {
        gSndBank = SndBank_LoadFd(fd, h[1], (SndBank**)&D_8005B3F8, buf);
    }
    D_8005B420 = SndBank_LoadFd(fd, h[2], (SndBank**)&D_8005B418, buf);
    D_8005B42C[0].bank = SndBank_LoadFd(fd, h[a + 3], (SndBank**)&D_8005B42C[0].buf, buf);
    if (gGameState->numPlayers == 2) {
        D_8005B42C[1].bank = SndBank_LoadFd(fd, h[b + 3], (SndBank**)&D_8005B42C[1].buf, buf);
    }
    if (gGameState->raceMode & 1) {
        D_8005B3FC = SndBank_LoadFd(fd, h[c], (SndBank**)&D_8005B3F0, buf);
    }
    D_800D6858.unk0 = File_OpenOnDevice("DATA\\AUDTAUNT.STR", gFileDevice);
    D_800D6858.pos = 0;
    D_800D6858.unk8 = 0x10;
    D_800D6858.base = 0;
    D_800D6858.end = File_SizeFd(D_800D6858.unk0);
    D_800D6858.flags = 1;
    for (i = 0; i < 9; i++) {
        D_800D6AA0[i].bank = -1;
        D_800D6AA0[i].kind = -1;
        D_800D6AA0[i].unk8 = 0;
    }
    Mem_Free(buf);
    Snd_SetReverb(1);
    File_CloseFd(fd);
    D_8005B438 = 0;
    D_8005B3E8 = 2;
    gAudioVol.music = (D_80052640[0] * 7) >> 4;
}

// Reads a sound bank from the open file into buf, copies the header into *bank and waits until the SPU accepts it
// Читає банк звуків із відкритого файлу в buf, копіює заголовок у *bank і чекає, поки SPU його прийме
s32 SndBank_LoadFd(s32 fd, s32* h, SndBank** bank, u8* buf) {
    s32 r = -1;
    s32 n = h[1] + h[2];

    if (*bank != NULL) {
        File_SeekFd(fd, h[0] + 0x60, 0);
        if (File_ReadUnaligned(fd, buf, n, 0) >= n) {
            Mem_Copy32(*bank, buf, h[1]);
            D_8005B3E0 = 0;
            r = Snd_LoadBank(*bank, (s32)(buf + h[1]), r, func_80016464, 0, 1);
            if (r > 0) {
                while (*(volatile s32*)&D_8005B3E0 == 0) {
                }
            }
        }
    }
    return r;
}

void func_800632B4(s32 i);
// Frees the race's sound resources: samples and player buffers (D_8005B42C), tables D_8005B410 together with the sounds
// from D_8005B40C, banks D_800D6AA0 (except gSndBank), separate samples and buffers, closes file D_800D6858
// Звільняє звукові ресурси гонки: семпли й буфери гравців (D_8005B42C), таблиці D_8005B410 разом зі звуками з
// D_8005B40C, банки D_800D6AA0 (крім gSndBank), окремі семпли й буфери, закриває файл D_800D6858
void RaceSnd_Free(void) {
    s32 i;
    s32 j;

    if (D_8005B42C != NULL) {
        Snd_ReleaseSample(D_8005B42C[0].bank);
        Mem_Free(D_8005B42C[0].buf);
        if (gGameState->numPlayers == 2) {
            Snd_ReleaseSample(D_8005B42C[1].bank);
            Mem_Free(D_8005B42C[1].buf);
        }
        func_800632B4(0);
        if (gGameState->numPlayers == 2) {
            func_800632B4(1);
        }
        Mem_Free(D_8005B42C);
        D_8005B42C = NULL;
    }
    for (i = 0; i < 2; i++) {
        if (D_8005B410[i] != 0 && D_8005B40C != NULL) {
            for (j = 0; j < D_8005B40C[i].n0 + D_8005B40C[i].n1; j++) {
                NearSnd_Stop(j, i);
            }
            Mem_Free((void*)D_8005B410[i]);
            D_8005B410[i] = 0;
        }
    }
    if (D_8005B40C != NULL) {
        Mem_Free(D_8005B40C);
        D_8005B40C = NULL;
    }
    for (i = 0; i < 9; i++) {
        if (D_800D6AA0[i].bank != gSndBank) {
            Snd_ReleaseSample(D_800D6AA0[i].bank);
            if (D_800D6AA0[i].buf != NULL) {
                Mem_Free(D_800D6AA0[i].buf);
            }
        }
        D_800D6AA0[i].bank = -1;
        D_800D6AA0[i].kind = -1;
        D_800D6AA0[i].unk8 = 0;
        D_800D6AA0[i].buf = NULL;
    }
    Snd_ReleaseSample(gSndBank);
    Snd_ReleaseSample(D_8005B420);
    if (D_8005B3FC >= 0) {
        Snd_ReleaseSample(D_8005B3FC);
    }
    gSndBank = -1;
    D_8005B420 = -1;
    D_8005B3FC = -1;
    if (D_8005B3F8 != NULL) {
        Mem_Free(D_8005B3F8);
        D_8005B3F8 = NULL;
    }
    if (D_8005B418 != NULL) {
        Mem_Free(D_8005B418);
        D_8005B418 = NULL;
    }
    if (D_8005B3F0 != NULL) {
        Mem_Free(D_8005B3F0);
        D_8005B3F0 = NULL;
    }
    File_CloseFd(D_800D6858.unk0);
}

#ifdef NON_MATCHING
// AnimNoiz_Load (I): ~50 instructions — the original compares pointers as s32 (slt) and keeps copies of d/e/end in
// different registers; the permuter gets nowhere near a match
// 2026-12-13: 52 → 12. The copies of e/d (move after addiu) come from the chained assignment e = D_8005B408 = d + 8,
// and the copies of the loop bounds from a bound expression in the condition (d + n + 8), which loop.c hoists out of
// the loop. Remaining: the original also keeps a copy of d for the first loop body (move a0,v1) and computes the body
// pointer from it (d + 0x10), hence registers v1/a0/a2 in the header
// 2026-12-13 (wave 2): body via s32* f, ((s32*)e)[2], struct Ent12 { a, b, ptr } with += d or += D_8005B428, b = d in
// the body, e = d + 8 separately from D_8005B408, bound from D_8005B428 — 11–20; in the original the body giv is
// computed from the copy of d (d + 0x10), ours from e
// 2026-12-13 (wave 3): in the first loop a write via a struct (MEM_IN_STRUCT) and += D_8005B428 or += (s32)buf — loop.c
// hoists the read out of the loop, but CSE2 reduces it to d, and the result is the same (11); in the body *(s32*)(e +
// 8) += (s32)buf — 20
// Purpose: loads DATA\ANIMNOIZ.DAT once (probably animation sounds: slots with a bank field are nearby) into D_8005B428
// and converts offsets into addresses: in the table of 12-byte entries (D_8005B408, field +8) and in the next pointer
// table (D_8005B3E4); zero offsets stay zero.
// Checked against asm 2026-12-14: logic matches.
// AnimNoiz_Load (I): ~50 інструкцій — оригінал порівнює вказівники як s32 (slt) і тримає копії d/e/end у різних
// регістрах; permuter до збігу й близько не доходить
// 2026-12-13: 52 → 12. Копії e/d (move після addiu) дає ланцюгове присвоєння e = D_8005B408 = d + 8, а копії меж циклу
// — межа, записана в умові виразом (d + n + 8), який loop.c виносить із циклу. Лишилось: оригінал тримає ще й копію d
// для тіла першого циклу (move a0,v1) і рахує вказівник тіла від неї (d + 0x10), звідси регістри v1/a0/a2 у заголовку
// 2026-12-13 (хвиля 2): тіло через s32* f, ((s32*)e)[2], структура Ent12 { a, b, ptr } з += d чи += D_8005B428, b = d у
// тілі, e = d + 8 окремо від D_8005B408, межа від D_8005B428 — 11–20; в оригіналі giv тіла рахується від копії d (d +
// 0x10), у нас від e
// 2026-12-13 (хвиля 3): у першому циклі запис через структуру (MEM_IN_STRUCT) і += D_8005B428 чи += (s32)buf — loop.c
// виносить читання з циклу, але CSE2 зводить його до d, і результат той самий (11); у тілі *(s32*)(e + 8) += (s32)buf —
// 20
// Призначення: один раз завантажує DATA\ANIMNOIZ.DAT (певно, звуки анімацій: поруч слоти з полем bank) у D_8005B428 і
// перетворює зміщення на адреси: у таблиці записів по 12 байтів (D_8005B408, поле +8) і в наступній таблиці покажчиків
// (D_8005B3E4); нульові зміщення лишає нулями.
// Звірено з asm 2026-12-14: логіка збігається.
void AnimNoiz_Load(void) {
    void* buf;
    s32 size;
    s32 d;
    s32 e;
    s32 n;

    if (D_8005B428 == NULL && File_LoadAllocOnDevice("DATA\\ANIMNOIZ.DAT", gFileDevice, &buf, &size, 0) > 0) {
        d = (s32)buf;
        n = *(s32*)(d + 4);
        D_8005B428 = (void*)d;
        e = D_8005B408 = d + 8;
        for (; e < d + n + 8; e += 12) {
            if (*(s32*)(e + 8) != 0) {
                *(s32*)(e + 8) += d;
            }
        }
        n = *(s32*)(e + 4);
        d = D_8005B3E4 = e + 8;
        for (; d < e + n + 8; d += 4) {
            if (*(s32*)d != 0) {
                *(s32*)d += (s32)D_8005B428;
            }
        }
    }
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", AnimNoiz_Load);
#endif

void func_8006326C(void) {
    if (D_8005B428 != NULL) {
        Mem_Free(D_8005B428);
        D_8005B428 = NULL;
    }
    D_8005B3E4 = 0;
    D_8005B408 = 0;
}

void func_800632B4(s32 i) {
    u8* e = (u8*)&D_8005B42C[i];

    if (e[4] != 0) {
        Sfx_Stop(*(s32*)(e + 0x14));
        Sfx_Stop(*(s32*)(e + 0x18));
        Sfx_Stop(*(s32*)(e + 0x20));
        Sfx_Stop(*(s32*)(e + 0x1C));
        Sfx_Stop(*(s32*)(e + 0x10));
        Sfx_Stop(*(s32*)(e + 0x24));
        Sfx_Stop(*(s32*)(e + 0x28));
        e[4] = 0;
        Sfx_SetPitchLFO(*(s32*)(e + 0x1C), 0);
    }
}

void func_8006335C(void) {
    s32 i;

    if (D_8005B42C != NULL) {
        func_800632B4(0);
        if (gGameState->numPlayers == 2) {
            func_800632B4(1);
        }
    }
    for (i = 0; i < 8; i++) {
        if (D_8005B410[0] != 0) {
            NearSnd_Stop(i, 0);
            if (gGameState->numPlayers == 2) {
                NearSnd_Stop(i, 1);
            }
        }
    }
    D_8005B41C = gGameState->unkC;
    Snd_StopAll();
    Snd_ResetVoiceTables();
    func_8006326C();
}

#ifdef NON_MATCHING
// AnimNoiz_ResetSlot (ovl_i): 20 mismatches — registers in the loop: in the original d is in a1 (a copy from v0 after
// the c[i].unk1C write), j in a2, k in a3, 0xE0 in t0; ours has d in a2, and 0xE0 occupies a1. permuter (600 s) — only
// new_var = 0xE0 (60).
// 2026-12-13: tried d = &c[i] before t (21; move a1,v0 appears as in the original, but d in a2, 0xE0 in a1), c += i
// (46), without t (32), declaration order (no change) — 20
// 2026-12-13 (wave 2): d, k/j, t as block variables (19), c = &c[i] or c += i, s += i (44–50) — 19
// 2026-12-13 (wave 4): greg dump: order 89(d) 82(j) 81(k) 90(t) 147(0xE0); d conflicts with a1 because sched1 puts t =
// &D_8005B410[i] between the loads of n0/n1 and the addition, and n1 takes a1 (v1 is busy with the D_8005B410 base).
// Without this conflict the allocation would be as in the original. Order of t/d/the write, (d = &c[i])->unk1C, j = k =
// 0, c[i].n0 in the condition, t in the for — 19–30
// Purpose: resets sound slot i: fields of D_8005B42C[i] (unk10–unk28, bank) = -1, D_8005B40C[i].unk1C = -1, and for all
// n0 + n1 entries of table D_8005B410[i] (step 0x2C) sets the first s16 field to 0xE0.
// Checked against asm 2026-12-14: logic matches.
// AnimNoiz_ResetSlot (ovl_i): 20 розбіжностей — регістри в циклі: в оригіналі d у a1 (копія з v0 після запису
// c[i].unk1C), j у a2, k у a3, 0xE0 у t0; у нас d у a2, а 0xE0 займає a1. permuter (600 с) — лише new_var = 0xE0 (60).
// 2026-12-13: спробувано d = &c[i] перед t (21; з'являється move a1,v0 як в оригіналі, але d у a2, 0xE0 у a1), c += i
// (46), без t (32), порядок оголошень (без змін) — 20
// 2026-12-13 (хвиля 2): d, k/j, t як змінні блоку (19), c = &c[i] чи c += i, s += i (44–50) — 19
// 2026-12-13 (хвиля 4): дамп greg: порядок 89(d) 82(j) 81(k) 90(t) 147(0xE0); d конфліктує з a1, бо sched1 ставить t =
// &D_8005B410[i] між завантаженнями n0/n1 і додаванням, і n1 бере a1 (v1 зайнятий базою D_8005B410). Без цього
// конфлікту розподіл був би як в оригіналі. Порядок t/d/запису, (d = &c[i])->unk1C, j = k = 0, c[i].n0 в умові, t у for
// — 19–30
// Призначення: скидає звуковий слот i: поля D_8005B42C[i] (unk10–unk28, bank) = -1, D_8005B40C[i].unk1C = -1, і для
// всіх n0 + n1 записів таблиці D_8005B410[i] (крок 0x2C) ставить перше s16-поле 0xE0.
// Звірено з asm 2026-12-14: логіка збігається.
void AnimNoiz_ResetSlot(s32 i) {
    s32 k = 0;
    s32 j = 0;
    Unk84* s = D_8005B42C;
    Unk40C* c = D_8005B40C;
    Unk40C* d;
    s32* t;

    s[i].unk10 = -1;
    s[i].unk14 = -1;
    s[i].unk18 = -1;
    s[i].unk24 = -1;
    s[i].unk28 = -1;
    s[i].bank = -1;
    c[i].unk1C = -1;
    t = &D_8005B410[i];
    d = &c[i];
    for (; j < d->n0 + d->n1; j++) {
        *(s16*)(k + *t) = 0xE0;
        k += 0x2C;
    }
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", AnimNoiz_ResetSlot);
#endif

void func_80063500(void) {
    s32 i;
    u8* p;

    gGameState->mode = 3;
    Sfx_Pause(1);
    SpuStrm_Pause(1);
    ((void (*)(s32))ModelVar_LoadAll)(0x100);
    func_8005BE40();
    func_8005D5E4();
    Ot_Alloc();
    func_8005D8D0();
    Race_InitOT();
    Strips_Alloc();
    for (i = 0, p = D_800D81F0; i < 6; i++, p += 36) {
        Mem_Set32(p, 0, 8);
    }
    func_80063C20();
    func_8002D2E0();
    func_80063C00();
    func_8005D330();
    func_8005D500();
}

void func_800635D0(void) {
    Models_LoadForLevel(gGameState->difficulty);
    GameBin_Load();
    RaceModels_Load(gGameState->course);
    func_8006068C();
    RaceSnd_Setup();
    Dash_LoadCsv();
    D_8005AD2C = Font_Load("gamefont.pfn", 1, 1);
    StrTbl_Load("gamestrg.loc", 0);
    EnvFile_Load();
}

extern s32 D_8005ACD0;
extern s32 D_8005ACCC;
extern s32 D_8005ACC8;
extern s32 D_80053090[];
extern s32 D_80053084[];
extern s32 D_8005ADE0;
extern s32 D_8005ADE4;
extern char D_800524DC[];
extern char D_80052400[];
u8* BinTbl_LoadReloc(char* name);
void StreamGrf_Load(void);
void HazardSfx_Select(s32 k);
void Hazard_SetupStarts(void);
void Race_Prepare(void);
// Prepares the race: resets the timers and sets the time limit D_8005ACC8 (frames, × 300) by mode, loads the tables,
// the map and hazards, fills the instance pool, computes gGameState->numPads (1–2 per player depending on the model
// flags, with D_8005B220 or above 2 — 4), places the players and cameras
// Готує гонку: скидає таймери й задає ліміт часу D_8005ACC8 (кадри, × 300) за режимом, завантажує таблиці, карту й
// перешкоди, заповнює пул екземплярів, рахує gGameState->numPads (1–2 за гравця залежно від прапорців моделі, з
// D_8005B220 або понад 2 — 4), розставляє гравців і камери
void Race_InitWorld(void) {
    s32 n;

    D_8005ACD0 = 0;
    D_8005ACCC = 0;
    D_8005ACC8 = 0;
    gGameState->frame = 0;
    if (gGameState->raceMode & 1) {
        if (gGameState->raceMode & 0x10) {
            D_8005ACC8 = D_80053090[gGameState->difficulty] * 300;
        } else {
            D_8005ACC8 = D_80053084[gGameState->difficulty] * 300;
        }
    }
    if (gGameState->raceMode == 0x24) {
        D_8005ACC8 = gGameState->unk8 * 300;
    }
    if (gGameState->raceMode == 0x21) {
        D_8005ACC8 = D_8005ADE0 * 300;
    }
    if (gGameState->raceMode == 0x2C) {
        D_8005ACC8 = D_8005ADE4 * 300;
    }
    func_8005D130((u8*)&gInstPool);
    D_8005AD4C = (AnimGrp*)BinTbl_LoadReloc(D_800524DC);
    StreamGrf_Load();
    func_8006AC6C((s32)D_80052400);
    func_80022F78();
    func_80023020();
    func_8006ACD0(D_800D6170.start->id, D_800D6170.start->pos, D_800D6170.start->dir);
    Race_Prepare();
    if (gGameState->raceMode & 0x10) {
        n = 1;
        HazardSfx_Select(0);
    } else {
        n = Hazard_PickPair();
        HazardSfx_Select(n);
    }
    Hazard_Load(n);
    func_8005D1A0((u8*)&gInstPool, gNumPassengers + D_8005B254 * 4 + (gGameState->raceMode == 8 ? 2 : 1) +
                                       (gGameState->raceMode == 0x2C ? 4 : 0));
    if (D_8005B220 != 0) {
        gGameState->numPads = 4;
    } else {
        gGameState->numPads = ((gPlayer1Racer->model->unk23C & 0x10) && !(gPlayer1Racer->unk358->model->unk23C & 0x40)) + 1 + (gPlayer2Racer != NULL ? ((gPlayer2Racer->model->unk23C & 0x10) && !(gPlayer2Racer->unk358->model->unk23C & 0x40)) + 1 : 0);
        if (gGameState->numPads > 2) {
            gGameState->numPads = 4;
        }
    }
    if (!(gGameState->raceMode & 0x10)) {
        Hazard_SetupStarts();
    }
    func_800235B0(0, (s32)gPlayer1Racer);
    func_800235B0(1, (s32)gPlayer2Racer);
    SunFlare_Init();
    Cam_InitDefault(0);
    if (gGameState->numPlayers >= 2) {
        Cam_InitDefault(1);
    }
}

void func_8006ACB0(s32 a);
void LoadBar_LoadText(void);

void func_80063D24(void);
void func_80069AC8(void);
void func_8006A8D0(void);
void func_8006B3FC(void);
// Unloads the race: stops the players' channels, frees the resources of the track modules; in modes 2 and 5 prepares
// the loading bar
// Вивантажує гонку: зупиняє канали гравців, звільняє ресурси трасових модулів; у режимах 2 і 5 готує смугу завантаження
void func_80063A20(void) {
    u32 i;

    for (i = 0; i < gGameState->numPads; i++) {
        Pad_SetVibrationB(i, -1, 0);
        Pad_SetVibrationA(i, -1, 0);
    }
    func_8005D520();
    func_8005D010();
    Mem_Free(D_8005AD4C);
    func_8006ACB0(0);
    func_8006A8D0();
    func_8006B3FC();
    func_80069AC8();
    InstPool_Free((u8*)&gInstPool);
    ModelSets_FreeAll();
    func_8005D920();
    func_8001C298();
    func_8005F0B8();
    func_80060754();
    func_8005D610();
    func_8005DA30();
    func_80063D24();
    Font_FreeStrings();
    func_8006335C();
    RaceSnd_Free();
    func_800245B4();
    if (gGameState->mode == 5 || gGameState->mode == 2) {
        LoadBar_LoadText();
        LoadBar_Init(2);
        gPanoState->seg = -1;
        gPanoState->pos = -1;
    }
}

void func_80063B90(void) {
    gGameState->unk3 = 1;
    D_8005B254 = !(*(u32*)((u8*)gGameState + 4) & 0x18);
    func_8001B6A8();
    func_80063500();
    func_800635D0();
    Race_InitWorld();
    Hud_InitPlayers();
    func_8001BDB0();
}

void func_80063C00(void) {
    D_8005B598 = 0;
    D_8005AF55 = 1;
    D_8005AF54 = 0;
}

void func_80063C20(void) {
    s32 i;

    if (D_8005AE74 == 0) {
        GameState* gs;

        D_8005AE74 = 1;
        for (i = 0; i < 4; i++) {
            gFonts[i].unk0 = 0;
            gFonts[i].unk4 = NULL;
        }
        D_8005B554 = 0;
        D_8005B540 = 0;
        gClutNext = 0;
        D_8005B544 = NULL;
        D_8005AE78 = 0;
        gs = gGameState;
        D_8005B54E = (gVramLayout[gs->numPlayers - 1].slot[19].page & 0xF) << 6;
        {
            u8* e = (u8*)gVramLayout + (gs->numPlayers - 1) * 0x58;
            s32 hi = e[0x4E];
            s32 lo = e[0x4D];

            D_8005B548 = 0x3C0;
            D_8005B54A = 0x100;
            D_8005B550 = lo + ((hi & 0x10) << 4);
        }
    }
}

void func_80063D24(void) {
    s32 i;

    if (D_8005AE74 != 0) {
        for (i = 0; i < 4; i++) {
            Font_Free(i);
        }
        D_8005B554 = 0;
        D_8005B540 = 0;
        D_8005B544 = 0;
        gClutNext = 0;
    }
    Font_FreeStrings();
    D_8005AE74 = 0;
}

// Loads string table "<directory><name>" and converts offsets into pointers
// Завантажує таблицю рядків «<каталог><name>» і перетворює зміщення на вказівники
void StrTbl_Load(char* name, s32 a) {
    static const char fmt[8] = "%s%s\0\b\0("; // the tail after NUL is garbage from the original's rodata / хвіст після NUL — сміття з rodata оригіналу
    char path[0x80];
    s32 size;

    sprintf(path, fmt, D_80052478, name);
    if (File_LoadAllocOnDevice(path, gFileDevice, (void**)&D_8005AE78, &size, 0) >= 0) {
        u8* b = (u8*)D_8005AE78;
        void** t = (void**)(b + (*(s32*)(b + 0x10) + 0x10));
        s32 i;

        for (i = 0; i < *(s32*)(b + 0x20); i++) {
            t[i] = (u8*)t[i] + (s32)(b + *(s32*)(b + 0x10));
        }
        D_8005B544 = t;
    }
}

extern s8 D_8005B58C;
extern s32 D_8005B588;
extern u32 D_800D9BE0[2][2][5];
extern u32 D_800D9C30[2][2];
extern u32 D_800D9C50[2][12];
extern u32* D_8005B59C;
extern u32* D_8005B5A8;
extern u32* D_8005B5A0[2];
extern u32* D_8005B590[2];

// Clears the ordering tables of both frame buffers and sets the pointers to the current buffer D_8005B58C (0)
// Очищає таблиці впорядкування обох буферів кадру й налаштовує покажчики на поточний буфер D_8005B58C (0)
void Race_InitOT(void) {
    s32 i;
    s32 j;
    u32* ot;

    D_8005B58C = 0;
    D_8005B588 = 0;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            ClearOTagR(D_800D9BE0[j][i], 5);
            ClearOTagR(&D_800D9C30[j][i], 1);
        }
    }
    D_8005B59C = D_800D9BE0[D_8005B58C][0];
    D_8005B5A8 = D_800D9C30[D_8005B58C];
    ClearOTagR(D_800D9C50[0], 12);
    ClearOTagR(D_800D9C50[1], 12);
    D_8005B5AC = (DrawBuffer*)(ot = D_800D9C50[D_8005B58C]);
    D_8005B5A0[0] = ot + 10;
    D_8005B5A0[1] = ot + 9;
    D_8005B590[0] = ot + 8;
    D_8005B590[1] = ot + 7;
}

// In mode 0x20 copies Rec8 entries into D_800D5758: [0] — from the first gPlayerRecs entry, [2..17] — from gSave.rec
// У режимі 0x20 копіює записи Rec8 у D_800D5758: [0] — із першого запису gPlayerRecs, [2..17] — з gSave.rec
void func_80063FA0(void) {
    s32 i;
    PlayerRec* r;

    if (gSave.mode == 0x20) {
        r = gPlayerRecs;
        D_800D5758[0].rec.a = r->rec.a;
        D_800D5758[0].rec.b = r->rec.b;
        D_800D5758[0].rec.c = r->rec.c;
        D_800D5758[0].rec.d = r->rec.d;
        for (i = 0; i < 16; i++) {
            D_800D5758[i + 2].rec.a = gSave.rec[i].a;
            D_800D5758[i + 2].rec.b = gSave.rec[i].b;
            D_800D5758[i + 2].rec.c = gSave.rec[i].c;
            D_800D5758[i + 2].rec.d = gSave.rec[i].d;
        }
    }
}

u8* func_80064034(s32 k, s32 i) {
    u8* r = NULL;

    switch (k) {
        case 0:
            r = &D_8006B51C[i * 9];
            break;
        case 1:
            r = &D_8006B5DC[i * 9];
            break;
    }
    return r;
}

// Copies one line from src to dst: up to n characters, up to '\r', '\n' or the end of the string
// (strncpy takes len + 1 bytes, so the line terminator also ends up in dst)
// Копіює з src у dst один рядок: до n символів, до '\r', '\n' або кінця рядка
// (strncpy бере len + 1 байт, тож у dst потрапляє і символ кінця рядка)
char* Str_CopyLine(char* dst, s32 n, u8* src) {
    u8* p;
    s32 len;

    if (src == NULL || *src == 0) {
        return NULL;
    }
    p = src;
    while (p != NULL && p - src < n && *p != 0 && *p != '\r' && *p != '\n') {
        p++;
    }
    len = p - src;
    strncpy(dst, (char*)src, len + 1);
    dst[len + 1] = 0;
    return dst;
}

#ifdef NON_MATCHING
// Str_ParseInt (ovl_i): 10 mismatches — in the original the atoi result is copied into s0 (`move s0,v0` after the *out
// write) and checked from there; ours — straight from v0.
// 2026-12-13: tried (standalone cc1) if ((*out = atoi(s)) == 0 …), *out == 0, return (char*)v — v is still in v0: in
// the original v lives across the strchr call (s0), i.e. it is probably used later — 10
// 2026-12-13 (wave 2): result in variable p (NULL/else), nested if (v == 0), s instead of p in the loops, *out = v =
// atoi, if ((*out = atoi(s)) == 0 …), p = (char*)atoi — 10–21; per Ghidra v is not used after strchr, so s0 for v
// remains a mystery
// 2026-12-13 (wave 3): s0 for v means v lives across the strchr call (otherwise global-alloc would give v0). Tried:
// return (char*)v in the NULL branch (and with v = 0), nested if, v = strchr(…) in the same variable (as a separate if
// and in the condition), strchr first (20) — 10
// 2026-12-13 (wave 6): in the original v takes the s0 of parameter out (out is dead after *out = v); out = (s32*)v in
// the role of v, return (char*)v in the NULL branch — 10
// 2026-12-13 (wave 7): if (v == 0) { p = strchr; if (p == NULL) return p; }, *out = atoi; v = *out, v = 0; return
// (char*)v, everything via p = NULL and if (v || strchr), inline wrappers of atoi+*out and of the check — 10 (qd 4…18)
// Purpose: parses an integer from string s: *out = atoi(s); if the result is 0 and the string has no digit "0" —
// returns NULL; otherwise returns a pointer to the character after the number (skips everything up to the first digit
// or "-", then the digits).
// Checked against asm 2026-12-14: logic matches.
// Str_ParseInt (ovl_i): 10 розбіжностей — в оригіналі результат atoi копіюється в s0 (`move s0,v0` після запису *out) і
// перевіряється звідти; у нас — одразу з v0.
// 2026-12-13: спробувано (окремий cc1) if ((*out = atoi(s)) == 0 …), *out == 0, return (char*)v — v однаково у v0: в
// оригіналі значення v потрібне й після виклику strchr (s0), тобто, певно, використовується далі — 10
// 2026-12-13 (хвиля 2): результат у змінній p (NULL/else), вкладений if (v == 0), s замість p у циклах, *out = v =
// atoi, if ((*out = atoi(s)) == 0 …), p = (char*)atoi — 10–21; за Ghidra v не використовується після strchr, тож s0 для
// v лишається загадкою
// 2026-12-13 (хвиля 3): s0 для v означає, що значення v потрібне й після виклику strchr (інакше global-alloc дав би
// v0). Спробувано: return (char*)v у гілці NULL (і з v = 0), вкладений if, v = strchr(…) у тій самій змінній (окремим
// if і в умові), strchr першим (20) — 10
// 2026-12-13 (хвиля 6): в оригіналі v бере s0 параметра out (out мертвий після *out = v); out = (s32*)v у ролі v,
// return (char*)v у гілці NULL — 10
// 2026-12-13 (хвиля 7): if (v == 0) { p = strchr; if (p == NULL) return p; }, *out = atoi; v = *out, v = 0; return
// (char*)v, усе через p = NULL і if (v || strchr), inline-обгортки atoi+*out і перевірки — 10 (qd 4…18)
// Призначення: розбирає ціле число з рядка s: *out = atoi(s); якщо вийшов 0, а цифри «0» у рядку немає — повертає NULL;
// інакше повертає покажчик на символ після числа (пропускає все до першої цифри чи «-», потім цифри).
// Звірено з asm 2026-12-14: логіка збігається.
char* Str_ParseInt(char* s, s32* out) {
    s32 v;
    char* p;

    v = atoi(s);
    *out = v;
    if (v == 0 && strchr(s, '0') == NULL) {
        return NULL;
    }
    p = s;
    while ((u8)(*p - '0') >= 10 && *p != '-') {
        p++;
    }
    p++;
    while ((u8)(*p - '0') < 10) {
        p++;
    }
    return p;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Str_ParseInt);
#endif

// Parses the number "[-]integer[.fraction]" from string s into 16.16 format (*out); returns a pointer past the number.
// The fraction divisor is taken from the number of significant digits, so leading zeros are lost ("1.05" gives 1.5)
// Розбирає число «[-]ціле[.дріб]» з рядка s у формат 16.16 (*out); повертає вказівник за числом. Дільник дробу береться
// за кількістю значущих цифр, тож провідні нулі губляться («1.05» дає 1.5)
char* Str_ParseFixed(char* s, s32* out) {
    s32 v;
    s32 d;
    char* minus = strchr(s, '-');
    char* p = Str_ParseInt(s, &v);
    s32 neg = 0;

    *out = v << 16;
    if (minus != NULL && v == 0) {
        neg = (s32)minus < (s32)p;
    }
    if (p != NULL && *p == '.') {
        p = Str_ParseInt(p + 1, &v);
        if (v > 99999999) {
            d = 1000000000;
        } else if (v > 9999999) {
            d = 100000000;
        } else if (v > 999999) {
            d = 10000000;
        } else if (v > 99999) {
            d = 1000000;
        } else if (v > 9999) {
            d = 100000;
        } else if (v > 999) {
            d = 10000;
        } else if (v > 99) {
            d = 1000;
        } else if (v > 9) {
            d = 100;
        } else {
            d = 10;
        }
        if (*out < 0 || neg) {
            *out -= (v << 16) / d;
        } else {
            *out += (v << 16) / d;
        }
    }
    return p;
}

// Skips spaces, tabs and \r at the start of str and copies the next word into out (with a terminating zero); returns
// the position past the character after the word, or NULL if there is no word
// Пропускає пробіли, табуляції й \r на початку str і копіює наступне слово в out (із нулем у кінці); повертає позицію
// за символом після слова або NULL, якщо слова немає
char* Str_NextWord(char* str, char* out) {
    char* s;
    char* e;
    s32 n;

    if (str == NULL) {
        return NULL;
    }
    s = str;
    while (*s != 0 && (*s == '\r' || *s == '\t' || *s == ' ')) {
        s++;
    }
    if (*s == 0) {
        return NULL;
    }
    e = s + 1;
    while (*e != 0 && *e != '\r' && *e != '\t' && *e != ' ') {
        e++;
    }
    n = e - s;
    strncpy(out, s, n);
    out[n] = 0;
    return e + 1;
}

void func_800644C8(u8* r) {
    u8* d;

    if (r == NULL) {
        return;
    }
    if (*(u16*)(r + 0xAC) < gGameState->numPlayers) {
        return;
    }
    if (((*(u8**)(r + 0x43C))[1] & 0xF) != 2) {
        return;
    }
    d = (u8*)D_800D86F0;
    d[0x13] = 1;
    d[0xC] = (*(u8**)(r + 0x43C))[0xC];
    d[0xD] = (*(u8**)(r + 0x43C))[0xD];
    d[0xF] = (*(u8**)(r + 0x43C))[0xF];
    d[0xE] = (*(u8**)(r + 0x43C))[0xE];
    d[0x10] = (*(u8**)(r + 0x43C))[2];
    d[0x11] = (*(u8**)(r + 0x43C))[0x3D];
    d[0x12] = (*(u8**)(r + 0x43C))[0x24];
    d[0x16] = (*(u8**)(r + 0x43C))[0x2E];
    *(u16*)(d + 0x14) = *(u16*)(*(u8**)(r + 0x43C) + 0x2C);
    *(s32*)(d + 8) = *(s32*)(*(u8**)(r + 0x22C) + 0xE0);
    *(s32*)(d + 0x18) = 0;
}

void func_800645E4(u8* p, s32 off) {
    Mem_Copy32(D_80052FA0, p + off, 0xC);
}

// D_80052EE4 entry (0x24 bytes; in vlc.c the same array is described by fields 0x18..0x20)
// Запис D_80052EE4 (0x24 байти; у vlc.c той самий масив описано полями 0x18..0x20)
typedef struct {
    u8 pad0[6];
    s8 unk6;
    s8 unk7;
    u8 pad8[0x13 - 0x8];
    s8 unk13;
    s8 unk14[2];
    s8 unk16[2];
    u8 pad18[0x24 - 0x18];
} Unk2EE4;
extern Unk2EE4 D_80052EE4[];

extern u8 D_8005ADC0[];
extern u8 D_8005ADC4[];
extern u8 D_80052F50[];
extern s32 D_8005ADE0;
extern s32 D_8005ADE4;
extern u8 D_8005ADE8[];
extern u8 D_8005ADEC[];
extern u8 D_8005ADF0[];
extern u16 D_80053174[];
extern u8 D_80053018[];
extern u8 D_80052FAC[];
extern u8 D_80052FD0[];
extern u8 D_80052FF4[];
extern u8 D_80053024[];
extern u8 D_80053188[];
extern u8 D_80053194[];
extern u8 D_800531A0[];
extern u8 D_80053030[];
extern s32 D_8005303C[];
extern s32 D_80053048[];
extern s32 D_80053054[];
extern u8 gBlinkPeriod[];
extern u8 gBlinkStartDelay[];
extern u8 gBlinkMaxCount[];
extern s32 D_80053084[];
extern s32 D_80053090[];
extern u8 D_8005309C[];
extern u8 D_800530A8[];
extern u8 D_800530C0[];
extern u8 D_800530FC[];
extern u8 D_80053114[];
extern u8 D_80053120[];
extern u8 D_80053138[];
extern u8 D_800530D8[];
extern u8 D_800530E4[];
extern u8 D_800530F0[];
extern u8 D_80053144[];
extern u8 D_80053150[];
extern u8 D_8005315C[];
extern u8 D_80053168[];
extern u8 D_8005ADCC[];
extern u8 D_8005ADD4[];
extern u8 D_8005ADDC[];
extern u8 D_800531E8[];
extern u8 D_80053210[];
extern u8 D_800531AC[];
extern char D_8005B820[];
extern char D_8005B83C[];
// Reads GLOBALS.BI (0xAAC bytes) and distributes it among the global settings tables; from block 0x780 takes one row of
// 0x3C by mode (k: 0–7) and gGameState->rankTier. For the match: the choice of 2/7 is written branchless as (-(x & 1) &
// -5) + 7 (the ternary operator gives a branch), the sum in else — via a separate variable t, and k is reused for the
// row offset
// Читає GLOBALS.BI (0xAAC байтів) і розкладає його по глобальних таблицях налаштувань; з блоку 0x780 бере один рядок
// 0x3C за режимом (k: 0–7) і gGameState->rankTier. Для збігу: вибір 2/7 записано без розгалуження (-(x & 1) & -5) + 7
// (тернарний оператор дає розгалуження), сума в else — через окрему змінну t, а k повторно використано для зміщення
// рядка
void Globals_Load(void) {
    char path[0x18];
    u8 buf[0xAAC];
    u8* p;
    s32 fd;
    s32 k;
    s32 t;

    sprintf(path, "%sGLOBALS.BI", D_80052464);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        printf(D_8005B804, path);
    } else {
        if (File_ReadUnaligned(fd, buf, 0xAAC, 0) != 0xAAC) {
            printf(D_8005B820, path);
        }
        File_CloseFd(fd);
    }
    p = buf;
    Mem_Copy32(D_8005ADC0, p, 4);
    p += 4;
    Mem_Copy32(D_8005ADC4, p, 8);
    p += 8;
    Mem_Copy32(D_80052F50, p, 80);
    p += 80;
    Mem_Copy32(D_80052EE4, p, 108);
    p += 108;
    Mem_Copy32(&D_8005ADE0, p, 4);
    p += 4;
    Mem_Copy32(&D_8005ADE4, p, 4);
    p += 4;
    Mem_Copy32(D_8005ADE8, p, 4);
    p += 4;
    Mem_Copy32(D_8005ADEC, p, 4);
    p += 4;
    Mem_Copy32(D_8005ADF0, p, 4);
    p += 4;
    Mem_Copy32(D_80053174, p, 20);
    p += 20;
    Mem_Copy32(D_80053018, p, 12);
    p += 12;
    Mem_Copy32(D_80052FAC, p, 36);
    p += 36;
    Mem_Copy32(D_80052FD0, p, 36);
    p += 36;
    Mem_Copy32(D_80052FF4, p, 36);
    p += 36;
    Mem_Copy32(D_80053024, p, 12);
    p += 12;
    Mem_Copy32(D_80053188, p, 12);
    p += 12;
    Mem_Copy32(D_80053194, p, 12);
    p += 12;
    Mem_Copy32(D_800531A0, p, 12);
    p += 12;
    Mem_Copy32(D_80053030, p, 12);
    p += 12;
    Mem_Copy32(D_8005303C, p, 12);
    p += 12;
    Mem_Copy32(D_80053048, p, 12);
    p += 12;
    Mem_Copy32(D_80053054, p, 12);
    p += 12;
    Mem_Copy32(gBlinkPeriod, p, 12);
    p += 12;
    Mem_Copy32(gBlinkStartDelay, p, 12);
    p += 12;
    Mem_Copy32(gBlinkMaxCount, p, 12);
    p += 12;
    Mem_Copy32(D_80053084, p, 12);
    p += 12;
    Mem_Copy32(D_80053090, p, 12);
    p += 12;
    Mem_Copy32(D_8005309C, p, 12);
    p += 12;
    Mem_Copy32(D_800530A8, p, 24);
    p += 24;
    Mem_Copy32(D_800530C0, p, 24);
    p += 24;
    Mem_Copy32(D_800530FC, p, 24);
    p += 24;
    Mem_Copy32(D_80053114, p, 12);
    p += 12;
    Mem_Copy32(D_80053120, p, 24);
    p += 24;
    Mem_Copy32(D_80053138, p, 12);
    p += 12;
    Mem_Copy32(D_800530D8, p, 12);
    p += 12;
    Mem_Copy32(D_800530E4, p, 12);
    p += 12;
    Mem_Copy32(D_800530F0, p, 12);
    p += 12;
    Mem_Copy32(D_80053144, p, 12);
    p += 12;
    Mem_Copy32(D_80053150, p, 12);
    p += 12;
    Mem_Copy32(D_8005315C, p, 12);
    p += 12;
    Mem_Copy32(D_80053168, p, 12);
    p += 12;
    if (D_8005B220 != 0) {
        k = (-(gGameState->raceMode & 1) & -5) + 7;
    } else if ((gGameState->raceMode & 4) && gGameState->raceMode != 0x2C) {
        k = 6;
    } else {
        t = (gGameState->raceMode & 1) << 1;
        if (gGameState->raceMode & 8) {
            t += 4;
        }
        k = t + (gGameState->numPlayers == 2);
    }
    k = (gGameState->rankTier + k * 4) * 60;
    Mem_Copy32(D_800531AC, p + k, 0x3C);
    p += 0x780;
    Mem_Copy32(D_8005ADCC, p, 8);
    p += 8;
    Mem_Copy32(D_8005ADD4, p, 8);
    p += 8;
    Mem_Copy32(D_8005ADDC, p, 4);
    p += 4;
    Mem_Copy32(D_800531E8, p, 40);
    p += 40;
    Mem_Copy32(D_80053210, p, 20);
    p += 20;
    if (p != buf + 0xAAC) {
        printf(D_8005B83C);
    }
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B804);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B820);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B83C);

// Reads 0x6C0 bytes of "<directory>LEVEL<N>.BI" (N = gGameState->difficulty + 1) into buf of size size
// Читає 0x6C0 байтів «<каталог>LEVEL<N>.BI» (N = gGameState->difficulty + 1) у buf розміром size
void Level_LoadBi(u8* buf, s32 size) {
    char path[0x18];
    s32 fd;

    sprintf(path, "%sLEVEL%ld.BI", D_80052464, gGameState->difficulty + 1);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        printf(D_8005B804, path);
        return;
    }
    if (size < 0x6C0) {
        printf("Not enough memory for reading %s\n", path);
    } else {
        File_ReadUnaligned(fd, buf, 0x6C0, 0);
    }
    File_CloseFd(fd);
}

extern u8 D_800D80DD;
// Sets up entry r->unk43C (ObjSlotInfo) and the models of r: first default values, then, if tbl ≠ NULL and entry tbl[k
// * 64] has number k, reads bytes and blocks from it (Mem_Copy32), including the palette numbers in bits 12–17 of word
// 0x24 of r and r->model (checks offset 0x36). flag (by k and the game mode) enables fields 0x2C–0x30. Gives opponents
// of type 2 a random unk26 0..7
// Налаштовує запис r->unk43C (ObjSlotInfo) і моделі r: спершу типові значення, потім, якщо tbl ≠ NULL і запис tbl[k *
// 64] має номер k, читає з нього байти й блоки (Mem_Copy32), зокрема номери палітр у бітах 12–17 слова 0x24 r і
// r->model (зміщення 0x36 перевіряє). flag (за k і режимом гри) вмикає поля 0x2C–0x30. Суперникам із типом 2 дає
// випадковий unk26 0..7
void ObjSlotInfo_Setup(u8* tbl, s32 k, Racer* r) {
    s32 flag;
    u8* p;
    u8 c;

    if (k >= 2 && k < 18) {
        flag = 0;
        if (gGameState->raceMode != 0x22 || (gGameState->raceFlags & 1)) {
            flag = 1;
        }
    } else if (k >= 2 && k < 20) {
        flag = 1;
    } else {
        flag = 0;
        if ((!(gGameState->raceMode & 0x20) && gGameState->raceMode != 1 && gGameState->raceMode != 8) || (D_800D80DD & 8) ||
            (gGameState->difficulty == 0 && (gGameState->raceFlags & 1))) {
            flag = 1;
        }
    }
    r->unk43C->unk26 = 0;
    r->unk43C->unk8 = 0x10000;
    r->model->unk13C = 0x4B0000;
    r->unk43C->unkC[0] = r->unk43C->unkC[1] = 0x80;
    r->unk43C->unkC[3] = r->unk43C->unkC[2] = 0x80;
    r->unk43C->unk2 = 0xFF;
    r->unk43C->unk3D = 0x70;
    r->unk43C->unk3 = 4;
    r->unk43C->unk45 = 0x7B;
    Mem_Set32(r->unk43C->unk34, 0x20, 8);
    r->unk43C->unk3C = 0x20;
    r->unk43C->unk24 = 0xFF;
    r->unk43C->unk46 = 0x1F;
    r->unk43C->unk47 = 0x1F;
    if (flag) {
        r->unk43C->unk2F = 0;
        r->unk43C->unk2E = 9;
        r->unk43C->unk2C = 0x600;
        r->unk43C->unk30 = 0;
    }
    Mem_Set32(r->unk43C->unk10, 0, 0x14);
    if (tbl != NULL) {
        p = tbl + k * 64;
        if (k == (s8)*p) {
            p += 4;
            r->unk43C->unk26 = *p++;
            r->unk43C->unk1 = *p++;
            c = *p++;
            r->unk43C->unk3 = *p++;
            Mem_Copy32(&r->unk43C->unk8, p, 4);
            p += 4;
            Mem_Copy32(&r->model->unk13C, p, 4);
            p += 4;
            Mem_Copy32(r->unk43C->unkC, p, 4);
            p += 4;
            r->unk43C->unk2 = c;
            Mem_Copy32(r->unk43C->unk10, p, 0x14);
            p += 0x14;
            if (flag) {
                Mem_Copy8(&r->unk43C->unk2C, p, 2);
                p += 2;
            } else {
                p += 2;
            }
            r->unk43C->unk24 = *p++;
            r->unk43C->unk45 = *p++;
            Mem_Copy32(r->unk43C->unk34, p, 8);
            p += 9;
            r->unk43C->unk3D = *p++;
            if (p != tbl + k * 64 + 0x36) {
                printf("ERROR: PALETTE IDs NOT AT THE EXPECTED OFFSET\n");
            }
            r->unk12 = *p++;
            r->model->unk12 = *p++;
            Mem_Copy32(&r->unk4C, p, 4);
            Mem_Copy32(&r->model->unk4C, p + 4, 4);
        }
    }
    r->unk43C->unk4 = 0;
    r->unk43C->unk28 = 0;
    r->unk43C->place = 0;
    r->unk43C->unk0 = 0;
    r->unk43C->unk25 = r->unk43C->unk24;
    r->unk43C->unkC[3] = r->unk43C->unkC[1];
    r->unk43C->unkC[2] = r->unk43C->unkC[1];
    r->unk43C->unk3C = r->unk43C->unk34[0];
    if (r->unkAC >= gGameState->numPlayers && (r->unk43C->unk1 & 0xF) == 2) {
        r->unk43C->unk26 = Rand_Next() & 7;
    }
}

extern u8 D_800D38B0[];
extern u8 D_800D38C8[];
#define CLAMP15(v) ((v) + ((((v) + 15) >> 31) & (-15 - (v))) + (((15 - (v)) >> 31) & (15 - (v))))
// Racer's attitude to the others (tentative name): updates bytes unk10[] of entry r->unk43C (one for each of the 18
// entries of D_800D5758). For a player (unkAC < numPlayers) outside a mode with bit 1 copies byte 0x24 of entry k * 8 +
// 2 into unk24 and unk25 if D_800D38C8 there is not 0x1F.
// For the rest shifts the values for the players and for entries 2..17 by constants from D_80052EE4[k] (k — the low 4
// bits of unk1), clamping them to -15..15, and in mode 0x2C sets 0, 15 or -15. At the end writes -0x80 into its own
// byte D_800D38B0[unkAC]
// Ставлення гонщика до інших (назва умовна): оновлює байти unk10[] запису r->unk43C (по одному на кожен із 18 записів
// D_800D5758). Для гравця (unkAC < numPlayers) поза режимом із бітом 1 копіює байт 0x24 запису k * 8 + 2 у unk24 і
// unk25, якщо D_800D38C8 там не 0x1F.
// Для решти зсуває значення для гравців і для записів 2..17 на сталі з D_80052EE4[k] (k — молодші 4 біти unk1),
// обмежуючи їх до -15..15, а в режимі 0x2C ставить 0, 15 або -15. Наприкінці пише -0x80 у свій байт D_800D38B0[unkAC]
void Racer_AdjustGangAttitudes(Racer* r) {
    ObjSlotInfo* info;
    u32 i;
    s32 k;
    s32 m;

    i = 0;
    if (r->unkAC < gGameState->numPlayers) {
        ObjSlotInfo* s;

        if (gGameState->raceMode & 1) {
            return;
        }
        s = r->unk43C;
        k = s->unk1 & 0xF;
        if (D_800D38C8[k * 8 + 2] == 0x1F) {
            return;
        }
        s->unk25 = s->unk24 = D_800D5758[k * 8 + 2].unk24;
    } else {
        if (gGameState->raceMode & 4) {
            m = 1;
        } else {
            m = (gGameState->raceMode & 1) << 1;
        }
        do {
            info = r->unk43C;
            k = info->unk1 & 0xF;
            if (k == (D_800D5758[i].unk1 & 0xF)) {
                if (gGameState->raceMode == 0x2C) {
                    info->unk10[i] = 0;
                    continue;
                }
                if (m == 1) {
                    info->unk10[i] = 15;
                    continue;
                }
                info->unk10[i] = CLAMP15(info->unk10[i] + D_80052EE4[k].unk7);
            } else if ((D_800D5758[i].unk1 & 0xF) != 2) {
                if (gGameState->raceMode == 0x2C) {
                    info->unk10[i] = 15;
                    continue;
                }
                info->unk10[i] = CLAMP15(info->unk10[i] + D_80052EE4[k].unk6);
            } else {
                info->unk10[i] = CLAMP15(info->unk10[i] + D_80052EE4[k].unk13);
            }
        } while (++i < gGameState->numPlayers);
        for (i = 2; m < 2 && i < 18; i++) {
            if (gGameState->raceMode == 0x2C) {
                r->unk43C->unk10[i] = -15;
            } else {
                if (k == (D_800D5758[i].unk1 & 0xF)) {
                    r->unk43C->unk10[i] = CLAMP15(r->unk43C->unk10[i] + D_80052EE4[k].unk16[m]);
                } else {
                    r->unk43C->unk10[i] = CLAMP15(r->unk43C->unk10[i] + D_80052EE4[k].unk14[m]);
                }
            }
        }
    }
    r->unk43C->unk10[D_800D38B0[r->unkAC]] = -0x80;
}

// Loads "name.bin" and converts the offsets in 40 entries into pointers
// Завантажує «name.bin» і перетворює зміщення в 40 записах на вказівники
u8* BinTbl_LoadReloc(char* name) {
    char buf[0x18];
    u8* data;
    s32 size;
    u8* d;
    s32 i;

    sprintf(buf, "%s.bin", name);
    File_LoadAllocOnDevice(buf, gFileDevice, (void**)&data, &size, 0);
    d = data;
    {
        E653* e = (E653*)d;
        u8* b = d;

        for (i = 0; i < 40; i++) {
            e[i].unk4 = (u32)b + e[i].unk4;
            e[i].unk8 = (u32)b + e[i].unk8;
        }
    }
    return d;
}

// Five empty circular lists: both head pointers point to the head itself
// П'ять порожніх кільцевих списків: обидва вказівники голови показують на неї саму
void ListHeads_Init(void) {
    D_8005B298[0] = D_8005B298;
    D_8005B298[1] = D_8005B298;
    D_8005B350[0] = D_8005B350;
    D_8005B350[1] = D_8005B350;
    D_8005B2D8[0] = D_8005B2D8;
    D_8005B2D8[1] = D_8005B2D8;
    D_8005B378[0] = D_8005B378;
    D_8005B378[1] = D_8005B378;
    D_8005B270[0] = D_8005B270;
    D_8005B270[1] = D_8005B270;
}

// Reads LEVEL<n>.ph of the current level (0x540 bytes) into buf
// Читає LEVEL<n>.ph поточного рівня (0x540 байтів) у buf
void Level_LoadPh(u8* buf) {
    char path[0x80];
    s32 fd;

    sprintf(path, "%sLEVEL%ld.ph", D_8005243C, gGameState->difficulty + 1);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        printf(D_8005B804, path);
        return;
    }
    File_ReadUnaligned(fd, buf, 0x540, 0);
    File_CloseFd(fd);
}

void func_80065558(char* name, u8* dst) {
    s32 fd = File_OpenOnDevice(name, gFileDevice);

    if (fd < 0) {
        printf(D_8005B804, name);
        return;
    }
    File_ReadUnaligned(fd, dst, 0x1C0, 0);
    File_CloseFd(fd);
}

void func_800655D4(char* name) {
    s32 fd = File_OpenOnDevice(name, gFileDevice);

    if (fd < 0) {
        printf(D_8005B804, name);
        return;
    }
    File_ReadUnaligned(fd, &gEnvFile, sizeof(EnvFile), 0);
    File_CloseFd(fd);
}

s32 func_80065648(void) {
    s32 sh = gGameState->rankTier * 4;
    s32 v = gGameState->qualified / ((0x8532 >> sh) & 0xF);
    s32 m = (0x123 >> sh) & 0xF;

    if (v < m) {
        m = v;
    }
    return ((0x148 >> sh) & 0xF) - m;
}

// Sets the orientation of object r by segment seg: rows of matrix 0x1B0 — segment vectors (negated by the sign of
// position 0x158), then a rotation by ±0xA0000·0xB around axis seg+8 depending on direction dir
// Задає орієнтацію об'єкта r за сегментом seg: рядки матриці 0x1B0 — вектори сегмента (із мінусами за знаком позиції
// 0x158), далі поворот на ±0xA0000·0xB навколо осі seg+8 залежно від напрямку dir
void Racer_AlignToSeg(Racer* r, u8* seg, s32 dir) {
    s16 rot[9];
    s32 a;

    *(s16*)((u8*)r + 0x1BC) = *(s16*)(seg + 2);
    *(s16*)((u8*)r + 0x1BE) = *(s16*)(seg + 4);
    *(s16*)((u8*)r + 0x1C0) = *(s16*)(seg + 6);
    *(s16*)((u8*)r + 0x1BC) = -*(s16*)((u8*)r + 0x1BC);
    *(s16*)((u8*)r + 0x1BE) = -*(s16*)((u8*)r + 0x1BE);
    *(s16*)((u8*)r + 0x1C0) = -*(s16*)((u8*)r + 0x1C0);
    *(s16*)((u8*)r + 0x1B0) = *(s16*)(seg + 0xE);
    *(s16*)((u8*)r + 0x1B2) = *(s16*)(seg + 0x10);
    *(s16*)((u8*)r + 0x1B4) = *(s16*)(seg + 0x12);
    *(s16*)((u8*)r + 0x1B6) = *(s16*)(seg + 8);
    *(s16*)((u8*)r + 0x1B8) = *(s16*)(seg + 0xA);
    *(s16*)((u8*)r + 0x1BA) = *(s16*)(seg + 0xC);
    *(s16*)((u8*)r + 0x1B6) = -*(s16*)((u8*)r + 0x1B6);
    *(s16*)((u8*)r + 0x1B8) = -*(s16*)((u8*)r + 0x1B8);
    *(s16*)((u8*)r + 0x1BA) = -*(s16*)((u8*)r + 0x1BA);
    if (r->at.unk10 < 0) {
        *(s16*)((u8*)r + 0x1BC) = -*(s16*)((u8*)r + 0x1BC);
        *(s16*)((u8*)r + 0x1BE) = -*(s16*)((u8*)r + 0x1BE);
        *(s16*)((u8*)r + 0x1C0) = -*(s16*)((u8*)r + 0x1C0);
        *(s16*)((u8*)r + 0x1B0) = -*(s16*)((u8*)r + 0x1B0);
        *(s16*)((u8*)r + 0x1B2) = -*(s16*)((u8*)r + 0x1B2);
        *(s16*)((u8*)r + 0x1B4) = -*(s16*)((u8*)r + 0x1B4);
    }
    a = 0xA0000;
    if (dir < 0) {
        if (r->at.unk10 < 0) {
            a = -0xA0000;
        }
    } else if (r->at.unk10 > 0) {
        a = -0xA0000;
    }
    Mat3_RotAxisS((s16*)(seg + 8), Fix_Mul64(a, 0xB), rot);
    Mat3_MulS((s16*)((u8*)r + 0x1B0), rot, (s16*)((u8*)r + 0x1B0));
}

extern s32 D_8005B2B0;
extern s32 D_800CF57C;

// Places object r on the track: with probability 3/4 — at the current position 0x158 and rotates it by direction
// D_800CF57C (Racer_AlignToSeg), otherwise — at a position near object 0x174 (the edge depends on the sign of
// D_800CF57C); computes the world coordinates. 1 — the first variant
// Ставить об'єкт r на трасу: з імовірністю 3/4 — у поточну позицію 0x158 і повертає за напрямком D_800CF57C
// (Racer_AlignToSeg), інакше — у позицію біля об'єкта 0x174 (край залежить від знака D_800CF57C); рахує світові
// координати. 1 — перший варіант
s32 Racer_PlaceOnTrack(Racer* r) {
    s32 res = 0;
    s32 rnd = Rand_Next();
    u8* seg = (u8*)r->at.node;
    s32 pos;

    if (((rnd & 0x1000) >> 12) | (((u32)rnd >> 21) & 1)) {
        pos = r->at.unk10;
        D_8005B2B0 = 0;
    } else {
        u8* t = (u8*)r->unk174[0];

        pos = *(s32*)(t + 4) >> 1;
        if (D_800CF57C < 0) {
            pos = *(s32*)(t + 0x50) - pos;
        } else {
            pos += *(s32*)(t + 0xD0);
        }
        D_8005B2B0 = 1;
    }
    Vec3_AddScaledS((s32*)(seg + 0x14), (s16*)(seg + 0xE), r->at.unk14, &r->x);
    Vec3_AddScaledS(&r->x, (s16*)(seg + 2), pos, &r->x);
    r->at.unk10 = pos;
    r->unk1F8[0] = r->x;
    r->unk1F8[1] = r->y;
    r->unk1F8[2] = r->z;
    if (D_8005B2B0 == 0) {
        Racer_AlignToSeg(r, seg, D_800CF57C);
        res = 1;
    }
    gArrestsLeft = gGameState->arrestQuota;
    D_800D86F0[6] |= 1 << gGameState->rival;
    return res;
}

extern s32 gRacerLastIdx;
extern s32 gNumRacers;

// Takes a racer entry while counter D_8005B2B8[1] is less than D_8005B2B8[0]: index id (negative — the next one after
// the last, gNumRacers) is written into 0xAC; if id < gNumRacers, increments gNumRacers and remembers the index in
// gRacerLastIdx.
// Pointer &gRacerTbl[k] without a separate variable: this way GCC adds the base in the same order as the original
// Бере запис гонщика, поки лічильник D_8005B2B8[1] менший за D_8005B2B8[0]: індекс id (від'ємний — наступний за
// останнім, gNumRacers) пише в 0xAC; якщо id < gNumRacers, збільшує gNumRacers і запам'ятовує індекс у gRacerLastIdx.
// Покажчик &gRacerTbl[k] без окремої змінної: так GCC додає базу в тому самому порядку, що й оригінал
Racer* Racer_Alloc(s32 id) {
    s32 k;

    if (D_8005B2B8[1] < D_8005B2B8[0]) {
        k = id;
        if (k < 0) {
            k = gNumRacers;
        }
        gRacerTbl[k].unkAC = k;
        if (id < gNumRacers) {
            gNumRacers++;
            gRacerLastIdx = k;
        }
        D_8005B2B8[1]++;
        return &gRacerTbl[k];
    }
    return NULL;
}

// Takes a free entry (0x274 bytes) from gPassengers while counter D_8005B2B8[3] is less than D_8005B2B8[2]:
// id < 0 — the next after gNumPassengers. Sets .id = id + 0x20 in it; NULL if there is no room
// Бере вільний запис (0x274 байти) із gPassengers, поки лічильник D_8005B2B8[3] менший за D_8005B2B8[2]:
// id < 0 — наступний за gNumPassengers. Ставить у ньому .id = id + 0x20; NULL, якщо місця немає
Passenger* Passenger_Alloc(s32 id) {
    s8* c = D_8005B2B8;

    if (c[3] < c[2]) {
        if (id < 0) {
            id = gNumPassengers;
        }
        gPassengerLastIdx = id;
        gPassengers[id].id = id + 0x20;
        gNumPassengers++;
        c[3]++;
        return &gPassengers[id];
    }
    return NULL;
}

#ifdef NON_MATCHING
// Racer_Spawn (I): draft from Ghidra pseudocode, 200 structural mismatches out of 1250 instructions (2026-10-28), the
// length already matches. Building from C needs the symbol func_80066188 = 0x80066188 (an address inside the function:
// it is called by Font_Load, shared with F) — add it to the linker when the function matches. The `fl & 9` branches
// first (Ghidra inverts them); "ph" is copied via struct Ext3 in a block (temporarily); parameter slot becomes the
// entry index (as in the original: the same s0), the argument of ObjSlotInfo_Setup is a separate variable who; the slot
// loop via goto retry
// Creates a racer and its model (fl: 1 — player 1, 8 — player 2, 4 — given id in fl >> 4): a slot in table used,
// profile and gang, model file name, animations (for player 1), position on the route pos (section, offset, direction)
// Checked against asm 2026-12-14: logic matches (the order of the d == 0 / d ≠ 0 blocks in the build differs, the
// content is the same).
// Racer_Spawn (I): чернетка з псевдокоду Ghidra, 200 структурних розбіжностей з 1250 інструкцій (2026-10-28), довжина
// вже збігається. Для збірки з C потрібен символ func_80066188 = 0x80066188 (адреса всередині функції: її викликає
// Font_Load, спільна з F) — додати в лінкер, коли функція збіжеться. Гілки `fl & 9` — першими (Ghidra їх обертає); "ph"
// копіюється структурою Ext3 у блоці (тимчасово); параметр slot стає індексом запису (як в оригіналі: той самий s0),
// аргумент ObjSlotInfo_Setup — окрема змінна who; цикл слота через goto retry
// Створює гонщика і його модель (fl: 1 — гравець 1, 8 — гравець 2, 4 — заданий id у fl >> 4): слот у таблиці used,
// профіль і банду, ім'я файлу моделі, анімації (для гравця 1), положення на маршруті pos (ділянка, зсув, напрям)
// Звірено з asm 2026-12-14: логіка збігається (порядок блоків d == 0 / d ≠ 0 у збірці інший, зміст той самий).
extern char D_80052E44[];
extern char D_80052E6C[];
extern char D_80052E58[];
extern char D_80052E80[];
extern char D_80052E1C[];
extern char D_80052DF4[];
extern char D_80052E94[];
extern char D_80052E30[];
extern char D_80052E08[];
extern char D_80052ED0[];
extern char D_80052EBC[];
extern char D_80052EA8[];
extern u8 D_8006B8A0[];
extern Racer* D_8005B26C;
extern s32 D_8005AD40;
extern void* D_8005B248;
extern u8 D_800D38B0[];
extern u8 D_800D38C8[];
extern u32 D_8005AD48;

extern u8 D_800CF018[];
extern char D_80052DE0[];
extern char D_8005243C[];

typedef struct {
    char s[3];
} Ext3;

void func_8006AD24(void* dst);
u8* Racer_Spawn(s32* pos, u8* tbl, u32 slot, u32* used, u32 fl) {
    char name[0x80];
    char ext[4];
    s32 at[8];
    s32 tp[3];
    s32 placed;
    s32 same;
    s32 id;
    Racer* r;
    Racer* m;
    u32 col;
    u32 row;
    u32 lane;
    u32 who;
    s32 t;
    u32 prof;
    u32 grp;
    u32 v;
    s32 i;
    s32 n;
    s32 d;
    u8* s;
    u8* q;
    char* p;
    u8 b;

    same = 0;
    id = -1;
    placed = 0;
    if (fl & 4) {
        id = (s32)fl >> 4;
    }
    r = (Racer*)Racer_Alloc(id);
    r->listNext = (u8*)r + 0x440;
    if (r == NULL) {
        return NULL;
    }
    if (fl & 1) {
        gPlayer1Racer = (Racer*)r;
        gRacers[0] = (Racer*)r;
    }
    if (fl & 8) {
        gPlayer2Racer = (Racer*)r;
        D_8005B26C = (Racer*)r;
    }
    m = (Racer*)Passenger_Alloc(id);
    if (m == NULL) {
        return NULL;
    }
    *(u8**)((u8*)m + 0x254) = r;
    *(u8**)((u8*)r + 0x354) = m;
    if (fl & 9) {
        slot = (fl >> 3) & 1;
        t = gGameState->unk48[slot] / 9;
        if (t == 2) {
            who = 0x1A;
        } else if (gPlayerRecs[slot].alias > 0) {
            who = (gPlayerRecs[slot].alias - 1) * 2 + t + 0x16;
        } else {
            who = t;
        }
    } else if (slot > 0x10) {
        who = ++slot;
    } else {
    retry:
        col = (slot + 1) >> 1;
        row = (slot + 1) & 1;
        while (*used & (1 << (col + row * 10))) {
            col++;
        }
        if ((s32)col >= 9) {
            slot++;
            goto retry;
        }
        *used |= 1 << (col + row * 10);
        D_8006B8A0[r->unkAC] = row;
        slot = col + row * 8 + 1;
        if (gGameState->raceMode == 0x21) {
            row = *(u32*)((u8*)gPlayer1Racer + 0xB4) < 9;
        } else {
            if ((gGameState->raceMode & 1) && gNumRacers >= 3) {
                row = 1;
                if ((gPlayer1Racer->unk43C->unk1 & 0xF) != 2) {
                    row = gGameState->numPlayers < 2;
                }
                row = (gRacerTbl)[row].unk43C->unk1 & 0xF;
            } else if ((gGameState->raceMode & 4) && gGameState->raceMode != 0x2C) {
                row = gPlayer1Racer->unk43C->unk1 & 0xF;
            }
        }
        who = col + row * 8 + 1;
    }
    D_800D38B0[r->unkAC] = slot;
    D_800D38C8[slot] = r->unkAC;
    *(Unk48**)((u8*)r + 0x43C) = &D_800D5758[slot];
    ObjSlotInfo_Setup(tbl, who, (Racer*)r);
    if ((gGameState->raceMode == 0x21 || gGameState->raceMode == 0x2C) &&
        (((ObjSlotInfo*)((u8*)r->unk43C))->unk1 & 0xF) != (gPlayer1Racer->unk43C->unk1 & 0xF)) {
        same = 1;
        *(u32*)((u8*)r + 0x24) = (*(u32*)((u8*)r + 0x24) & 0xFFFC0FFF) | ((tbl[0x4B6] & 0x3F) << 12);
        *(u32*)(((u8*)r->model) + 0x24) =
            (*(u32*)(((u8*)r->model) + 0x24) & 0xFFFC0FFF) | ((tbl[0x4B7] & 0x3F) << 12);
        Mem_Copy32((u8*)r + 0x4C, tbl + 0x4B8, 4);
        Mem_Copy32(((u8*)r->model) + 0x4C, tbl + 0x4BC, 4);
    }
    (((u8*)r->unk43C))[0x26] = Racer_NameStrId((Racer*)r);
    if ((fl & 9) && (!(gGameState->raceMode & 1) || gGameState->raceMode == 0x21)) {
        v = func_8005DD9C((fl ^ 1) & 1);
        if (v != -1) {
            *(u32*)((u8*)r + 0x24) = (*(u32*)((u8*)r + 0x24) & 0xFFFC0FFF) | ((v & 0x3F) << 12);
            *(u32*)(((u8*)r->model) + 0x24) =
                (*(u32*)(((u8*)r->model) + 0x24) & 0xFFFC0FFF) | (((v + 1) & 0x3F) << 12);
        }
    }
    if (gGameState->raceMode & 8) {
        *(u16*)(((u8*)r->unk43C) + 0x2C) &= 0xFECD;
        b = (((u8*)r->unk43C))[0x2E];
        if ((u32)(b - 4) < 2 || b == 1 || b == 8) {
            (((u8*)r->unk43C))[0x2E] = 9;
            (((u8*)r->unk43C))[0x2F] = 0;
        }
    }
    if (fl & 9) {
        prof = gGameState->unk48[(fl & 1) ^ 1];
        (((u8*)r->unk43C))[1] = prof / 9;
        n = func_80065648();
        (((u8*)r->unk43C))[1] |= n << 4;
        if (n < 2) {
            n = 8;
        }
        if ((fl & 8) && ((((u8*)r->unk43C))[1] & 0xF) == (gPlayer1Racer->unk43C->unk1 & 0xF)) {
            if (n == 5 || n == 2) {
                n++;
            } else {
                n--;
            }
        }
        lane = 3;
        *used |= 1 << (n + (((u8*)r->unk43C))[1] * 10);
        if (fl & 8) {
            lane = 4;
        }
        strcpy(name, D_8005243C);
        v = prof;
        if (prof > 8 && (gGameState->raceMode & 8) && gGameState->monkey[r->unkAC] != 1) {
            v = prof - 9;
        }
        strcat(name, (char*)func_80064034(0, v));
    } else {
        b = (((u8*)r->unk43C))[1];
        lane = b & 0xF;
        n = lane + (-same & (2 - lane));
        grp = 0;
        if (n < 2) {
            grp = !(b >> 4 < 2);
        }
        prof = n * 9 + grp * 3 + gGameState->difficulty;
    }
    *(u8**)((u8*)r + 0x22C) = (u8*)D_8005B248 + lane * 0x1C0;
    if (!((1 << lane) & D_8005AD40)) {
        n = strlen(name);
        name[n] = '.';
        *(Ext3*)ext = *(Ext3*)"ph";
        name[n + 1] = 0;
        strcat(name, ext);
        func_80065558(name, ((u8*)r->unk22C));
    }
    if (fl & 9) {
        if (gGameState->raceMode & 1) {
            r->unk230 |= 0x8000000;
        }
        if (gGameState->raceMode & 0x20) {
            ((Racer*)r)->unk22C->baseNitros = 0;
        }
        i = 0;
        b = ((Racer*)r)->unk22C->baseNitros;
        ((u8*)r)[0x350] = b;
        if (fl & 8) {
            i = 1;
        }
        ((u8*)r)[0x350] = b + gPlayerRecs[i].nitroStock + gSave.bonusNitros;
    } else {
        r->unk230 |= 0x8000000;
        if (fl & 4) {
            r->unk230 |= 0x10000000;
        }
    }
    D_8005AD40 |= 1 << lane;
    r->state = Model_ApplyVariant(r, 2, prof, 1);
    func_80012FC8(r, 0);
    *(u32*)((u8*)r + 0x21C) = 0;
    r->unk13C = *((s32*)r->unk22C) + *(s32*)(((u8*)r->model) + 0x13C);
    if (r->unkAC < gGameState->numPlayers) {
        same = 0;
    }
    b = (((u8*)r->unk43C))[1];
    lane = b & 0xF;
    same = lane + (-same & (2 - lane));
    n = 2 - ((0x1112222 >> ((b >> 4) * -4 + 32)) & 0xF);
    if (same > 1) {
        n = 0;
    }
    m->state = Model_ApplyVariant(m, 1, same * 9 + n * 3 + gGameState->difficulty, 1);
    func_80012FC8(m, 0);
    func_80012838(r, m, 2, 0);
    if (fl & 1) {
        D_800CE190[1] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052E44);
        D_800CE190[2] = (s32)DmPool_Load((DmPool*)&gInstPool, gGameState->raceMode == 0x2C ? D_80052E6C : D_80052E58);
        if (!(gGameState->raceMode & 8)) {
            D_800CE190[4] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052E80);
            D_800CE190[0] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052E1C);
            D_800CE190[3] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052DF4);
            D_800CE190[6] = 0;
        } else {
            D_800CE190[4] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052E94);
            D_800CE190[0] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052E30);
            D_800CE190[3] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052E08);
            D_800CE190[6] = (s32)DmPool_Load((DmPool*)&gInstPool, gGameState->raceMode == 0x2C ? D_80052ED0 : D_80052EBC);
        }
        if (D_8005B254 == 0) {
            D_800CE190[5] = 0;
        } else {
            D_800CE190[5] = (s32)DmPool_Load((DmPool*)&gInstPool, D_80052EA8);
        }
        p = strrchr(D_80052DE0, '.');
        if (p == NULL) {
            strcat(D_80052DE0, ".");
            strcat(D_80052DE0, ext);
        } else if (strncmp(p + 1, ext, 3) != 0) {
            strcpy(p + 1, ext);
        }
        q = D_800CF018;
        for (i = 0; i < 8; i++) {
            Model_ApplyVariant(q, 5, 0, 1);
            q += 0xAC;
        }
        AnimNoiz_Load();
    }
    b = 0;
    if (fl & 9) {
        b = (gGameState->raceMode & 1) ^ 1;
    }
    **(u8**)((u8*)r + 0x43C) |= -b & 0x60;
    if (gGameState->raceMode == 0x21 && r->unkAC < gGameState->numPlayers) {
        (((u8*)r->unk43C))[1] = ((((u8*)r->unk43C))[1] & 0xF0) | 2;
    }
    *(s32*)((u8*)r + 0x3B4) = 0;
    *(s32*)((u8*)r + 0x3B8) = 0;
    if (ABS(pos[1]) < 0x83) {
        pos[1] = 0x83;
    }
    func_8006AD24((u8*)r + 0x148);
    Mem_Copy32((u8*)r + 0x168, D_800CF578, 0xC);
    ((u8*)r)[0x216] = 1;
    d = pos[1];
    RoutePos_Advance((RoutePos*)((u8*)r + 0x168), tp, d - (d >> 7) - (d >> 6));
    d = func_80039DFC(0, tp);
    if (d == 0) {
        Mem_Copy32((u8*)r + 0x168, tp, 0xC);
        r->unk140 = 0;
        Mem_Set32((u8*)r + 0x148, 0, 0x20);
        r->at.unk14 = 0;
        d = pos[0];
        r->unk1EC = 0;
        r->unk1F0 = 0;
        r->unk174[0] = 0;
        r->u184.v = 0;
    } else {
        if (D_800CF578[0] == tp[0]) {
            pos[0] = -pos[0];
            pos[1] = -pos[1];
        }
        if (pos[2] == 1) {
            pos[0] = -pos[0];
            pos[1] = -pos[1];
        }
        if (func_8003A700(d, tp, (u8*)r + 0x148)) {
            s = ((u8*)r->at.node);
            d = pos[0];
            pos[0] = d - (d >> 7) - (d >> 6);
            Vec3_AddScaledS((s32*)(s + 0x14), (s16*)(s + 0xE), r->at.unk14, (s32*)((u8*)r + 0xB8));
            Vec3_AddScaledS((s32*)((u8*)r + 0xB8), (s16*)(s + 2), pos[0], (s32*)((u8*)r + 0xB8));
            *(u8**)((u8*)r + 0x154) = s;
            r->unk140 = 1;
            r->at.unk10 = pos[0];
            r->unk1F8[0] = r->x;
            r->unk1F8[1] = r->y;
            r->unk1F8[2] = r->z;
            r->unk1D4[0] = r->x;
            r->unk1D4[1] = r->y;
            r->unk1D4[2] = r->z;
            func_8006AD24(at);
            placed = 0;
            if ((gGameState->raceMode & 1) && r->unkAC < gGameState->numPlayers &&
                ((((u8*)r->unk43C))[1] & 0xF) == 2) {
                D_8005AD48 |= 1;
                RoutePos_FromAt((u8*)r + 0x1C2, (u8*)r + 0x148, (u8*)r + 0x168);
                Route_UpdateMove(r, 1, 0, -1);
                placed = Racer_PlaceOnTrack((Racer*)r);
            }
            if (placed == 0) {
                r->rot[0][0] = *(s16*)(s + 2);
                r->rot[0][1] = *(s16*)(s + 4);
                r->rot[0][2] = *(s16*)(s + 6);
                r->rot[1][0] = *(s16*)(s + 8);
                r->rot[1][1] = *(s16*)(s + 0xA);
                r->rot[1][2] = *(s16*)(s + 0xC);
                r->rot[1][0] = -r->rot[1][0];
                r->rot[1][2] = -r->rot[1][2];
                r->rot[1][1] = -r->rot[1][1];
                r->rot[2][0] = *(s16*)(s + 0xE);
                r->rot[2][1] = *(s16*)(s + 0x10);
                r->rot[2][2] = *(s16*)(s + 0x12);
                if (D_800CF578[0] == tp[0] && D_800CF578[1] < 0) {
                    r->rot[2][0] = -r->rot[2][0];
                    r->rot[2][1] = -r->rot[2][1];
                    r->rot[2][2] = -r->rot[2][2];
                    r->rot[0][0] = -r->rot[0][0];
                    r->rot[0][1] = -r->rot[0][1];
                    r->rot[0][2] = -r->rot[0][2];
                }
                if (pos[2] == 1) {
                    r->rot[2][0] = -r->rot[2][0];
                    r->rot[2][1] = -r->rot[2][1];
                    r->rot[2][2] = -r->rot[2][2];
                    r->rot[0][0] = -r->rot[0][0];
                    r->rot[0][1] = -r->rot[0][1];
                    r->rot[0][2] = -r->rot[0][2];
                }
            }
            r->unk204[0][0] = r->rot[0][0];
            r->unk204[0][1] = r->rot[0][1];
            r->unk204[0][2] = r->rot[0][2];
            r->unk204[1][0] = r->rot[1][0];
            r->unk204[1][1] = r->rot[1][1];
            r->unk204[1][2] = r->rot[1][2];
            r->unk204[2][0] = r->rot[2][0];
            r->unk204[2][1] = r->rot[2][1];
            r->unk204[2][2] = r->rot[2][2];
            v = Fix_Atan2(r->rot[2][0] << 4, r->rot[2][2] << 4);
            r->unk124 = v;
            r->unk128 = *(s16*)((u8*)gSinCosTbl + (((v & 0xFFF) << 2) | 2)) << 4;
            r->unk12C = ((s16*)gSinCosTbl)[((u32)r->unk124 & 0xFFF) * 2] << 4;
            Vec3_AddScaledS((s32*)((u8*)r + 0xB8), (s16*)((u8*)r + 0x210), r->unk134 << 1, (s32*)((u8*)r + 0x370));
            r->rot[3][0] = r->rot[2][0];
            r->rot[3][1] = r->rot[2][1];
            r->rot[3][2] = r->rot[2][2];
            r->unk32E[0] = r->rot[0][0];
            r->unk32E[1] = r->rot[0][1];
            r->unk32E[2] = r->rot[0][2];
            RoutePos_FromAt((u8*)r + 0x1C2, (u8*)r + 0x148, (u8*)r + 0x168);
            Route_UpdateMove(r, 1, 0, -1);
            func_8003DF54(r, 1, -1);
            goto done;
        }
        r->at.unk14 = 0;
        d = pos[0];
        r->unk140 = 0;
    }
    r->at.unk10 = d - (d >> 7) - (d >> 6);
done:
    r->unk39C = 0;
    Obj_SetRouteEnt((Unk3AF9C*)((u8*)r + 0xAC), 0, 0);
    r->unk144 = Racer_TrackDist((u8*)r + 0xAC);
    *(u16*)((u8*)r + 0x3BC) = (gGameState->raceMode & 1) && placed == 0 ? 4 : 1;
    *(u16*)((u8*)r + 0x3BE) = 0xE0;
    ((u8*)r)[0x3B2] = 1;
    if (r->unk140 != 0) {
        Mem_Copy32((u8*)m + 0x148, (u8*)r + 0x148, 0x20);
        m->x = r->x;
        m->y = r->y;
        m->z = r->z;
        m->unk1D4[1] = m->y;
        m->unk1D4[0] = m->x;
        m->unk1D4[2] = m->z;
    }
    m->unk140 = r->unk140;
    m->rot[2][0] = r->rot[2][0];
    m->rot[2][1] = r->rot[2][1];
    m->rot[2][2] = r->rot[2][2];
    m->rot[1][0] = r->rot[1][0];
    m->rot[1][1] = r->rot[1][1];
    m->rot[1][2] = r->rot[1][2];
    m->rot[0][0] = r->rot[0][0];
    m->rot[0][1] = r->rot[0][1];
    m->rot[0][2] = r->rot[0][2];
    ((u8*)m)[0x23B] = 0xFF;
    m->u238.anim.grp = 0x29;
    m->u238.anim.step = 0;
    m->unk23C = 0;
    *(s32*)((u8*)m + 0x22C) = 0;
    *(s32*)((u8*)m + 0x21C) = 0;
    if (!(gGameState->raceMode & 1)) {
        m->u25C.rpm = 0;
    } else {
        m->u25C.rpm = 1;
    }
    m->anim = 0xE0;
    r->unkB0 = -1;
    m->unkB0 = -1;
    if (gGameState->raceMode != 0x21) {
        s = ((u8*)r->unk43C);
        if ((s[1] & 0xF) == 2 && (*(u16*)(s + 0x2C) & 4)) {
            s[0x2E] = 2;
        }
    }
    if (r->unkAC >= gGameState->numPlayers && ((((u8*)r->unk43C))[1] & 0xF) == 2) {
        func_800644C8(r);
        r->unk140 = 0;
        r->unk3A0 |= 0x30;
    }
    *(s16*)((u8*)r + 0x366) = 0;
    return (u8*)r;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Racer_Spawn);
#endif


#ifdef NON_MATCHING
// Racer_NameStrId (ovl_i, string number with the name/phrase for racer r by mode gGameState->raceMode): 152/184. The
// original keeps the result in a1 with a single return, the "+ n" tails are shared (crossjump); ours has a different
// allocation.
// 2026-12-13 (wave 5): 62 — a merged with res (like a1 in the original: res = k == 0 ? 0x22 : 0x2A; res = res - 1 + n):
// the result is now in v1 with move v0 at the end (a1 in the original), n and s have swapped registers (a2/a3); res +=
// 0xF; res += n, n + (res + 0xF), s and n via assignments — the same 62–63
// Checked against asm 2026-12-14: logic matches.
// Racer_NameStrId (ovl_i, номер рядка з іменем/фразою для гонщика r за режимом gGameState->raceMode): 152/184. Оригінал
// тримає результат в a1 з одним return, хвости «+ n» спільні (crossjump); у нас інший розподіл.
// 2026-12-13 (хвиля 5): 62 — a злито з res (як a1 в оригіналі: res = k == 0 ? 0x22 : 0x2A; res = res - 1 + n):
// результат тепер у v1 з move v0 наприкінці (в оригіналі a1), n і s помінялися регістрами (a2/a3); res += 0xF; res +=
// n, n + (res + 0xF), s і n присвоєннями — ті самі 62–63
// Звірено з asm 2026-12-14: логіка збігається.
extern u8 D_8006B8A0[];

s32 Racer_NameStrId(Racer* r) {
    ObjSlotInfo* s = r->unk43C;
    s32 n = *((u8*)s + 0x26);
    s32 res;
    u16 id;
    s32 v;
    s32 a;
    s32 k;
    s32 j;
    u8 m;

    if (n >= 9) {
        n -= 8;
    }
    id = r->unkAC;
    if (id < gGameState->numPlayers) {
        if (gGameState->raceMode & 0x20) {
            if (gPlayerRecs[id].gang == 0) {
                res = gPlayerRecs[id].alias + 0x6E;
            } else {
                res = gPlayerRecs[id].alias + 0x71;
            }
        } else if (gGameState->raceMode & 0x10) {
            if (gGameState->raceMode & 8) {
                res = id + 0x6C;
            } else {
                res = id + 0x1E;
            }
        } else {
            res = 0x5C;
        }
    } else if ((s->unk1 & 0xF) == 2) {
        a = Rand_Next() & 7;
        v = gGameState->difficulty;
        v = CLAMP0(v, 2);
        res = (u8)(v * 8 + 0x42 + a);
    } else {
        m = gGameState->raceMode;
        if (m == 0x2C) {
            k = gPlayer1Racer->unk43C->unk1 & 0xF;
            res = ((k == D_8006B8A0[id] ? -1 : 0) & (k == 0 ? -0x30 : -0x28)) + 0x52;
            res = res - 1 + n;
        } else if (m == 0x21) {
            if (D_8006B8A0[id] != (*(u32*)((u8*)gPlayer1Racer + 0xB4) < 9)) {
                res = n + 0x51;
            } else {
                res = n + 0x49;
            }
        } else if (m == 0x24 || (m & 4)) {
            k = gPlayer1Racer->unk43C->unk1 & 0xF;
            res = k == 0 ? 0x22 : 0x2A;
            if (D_8006B8A0[id] != k) {
                res = res + 0xF + n;
            } else {
                res = res - 1 + n;
            }
        } else if (m & 1) {
            j = (gPlayer1Racer->unk43C->unk1 & 0xF) == 2 ? 1 : gGameState->numPlayers < 2;
            k = gRacerTbl[j].unk43C->unk1 & 0xF;
            res = k == 0 ? 0x22 : 0x2A;
            if (D_8006B8A0[id] != k) {
                res = res + 0xF + n;
            } else {
                res = res - 1 + n;
            }
        } else if (D_8006B8A0[id] != 0) {
            res = n + 0x29;
        } else {
            res = n + 0x21;
        }
    }
    return res;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Racer_NameStrId);
#endif

#ifdef NON_MATCHING
// Racer_SpawnSidecar (I): 11 instructions — order of lw gGameState / lhu r->unkAC before the unk8[2 + unkAC] checks,
// order of copies in the loop prologue and registers in n->unk158 ± r->unk134; needs s32 func_8005DD9C; permuter (600
// s) — 175
// 2026-12-13: tried the cnt/i order, cnt = gNumRacers before n->unk144 (79), if/else instead of a ternary (9–10), <= 0
// ? nd : d (8), ?: of r->unk134 (21), declaration order d/nd, i/cnt — 7
// 2026-12-13 (2): tried d/nd, e, cnt as block-local variables (7–8), nd = -d; if (x > 0) nd = d; x += nd (10), result
// in nd via if/else or ?: (10) — 7
// 2026-12-13 (wave 2): tail as x > 0 ? x + d : x + nd, if/else with +=/-=, k = x, an expression in a block, without
// d/nd (7–20); cnt = gNumRacers before i = 2, in the loop body, before the if, e = gRacerTbl; e += i (8–30) — 7
// 2026-12-13 (wave 3): per the greg dump the tail is a matter of global-alloc order: x (n->at.unk10) comes before the
// result and nd and takes a0 (preferences 4 5); in the original x is a1, the result and nd are a0. Tried: nd/i/cnt/k in
// the role of -d (11–20), a separate x before or after d with if/else (9–10), result in nd (10), (c ? d : nd) + x (8) —
// 7
// Purpose: creates for racer r a linked partner racer n (Racer_Alloc, r->unk358 ↔ n->unk358) with a passenger model
// (Passenger_Alloc), slot slot in D_800D5758, physics constants, a model variant by team and difficulty; the "monkey"
// markers (gGameState->monkey, sidecar) set bits of unk23C; copies the route of r, takes offsets unk130/134/138 from a
// racer in the same state and places n in front of r (Vec3_AddScaledS).
// Checked against asm 2026-12-14: logic matches.
// Racer_SpawnSidecar (I): 11 інструкцій — порядок lw gGameState / lhu r->unkAC перед перевірками unk8[2 + unkAC],
// порядок копій у пролозі циклу й регістри в n->unk158 ± r->unk134; потребує s32 func_8005DD9C; permuter (600 с) — 175
// 2026-12-13: спробувано порядок cnt/i, cnt = gNumRacers до n->unk144 (79), if/else замість тернарного (9–10), <= 0 ?
// nd : d (8), ?: від r->unk134 (21), порядок оголошень d/nd, i/cnt — 7
// 2026-12-13 (2): спробувано d/nd, e, cnt як локальні змінні блоку (7–8), nd = -d; if (x > 0) nd = d; x += nd (10),
// результат у nd через if/else чи ?: (10) — 7
// 2026-12-13 (хвиля 2): хвіст як x > 0 ? x + d : x + nd, if/else з +=/-=, k = x, вираз у блоці, без d/nd (7–20); cnt =
// gNumRacers до i = 2, у тілі циклу, до if, e = gRacerTbl; e += i (8–30) — 7
// 2026-12-13 (хвиля 3): за дампом greg хвіст — питання порядку global-alloc: x (n->at.unk10) іде раніше за результат і
// nd і бере a0 (переваги 4 5); в оригіналі x — a1, результат і nd — a0. Спробувано: nd/i/cnt/k у ролі -d (11–20),
// окрема x до чи після d з if/else (9–10), результат у nd (10), (c ? d : nd) + x (8) — 7
// Призначення: створює для гонщика r пов'язаного гонщика-напарника n (Racer_Alloc, r->unk358 ↔ n->unk358) з
// моделлю-пасажиром (Passenger_Alloc), слотом slot у D_800D5758, фізичними сталими, варіантом моделі за командою й
// складністю; позначки «мавпи» (gGameState->monkey, коляска) ставлять біти unk23C; копіює маршрут r, бере зсуви
// unk130/134/138 від гонщика того самого стану й ставить n перед r (Vec3_AddScaledS).
// Звірено з asm 2026-12-14: логіка збігається.
extern u8 D_800D38B0[];
extern u8 D_800D38C8[];
void Racer_SpawnSidecar(Racer* r, s32 a, s32 slot, s32 id) {
    Racer* n;
    Racer* m;
    Racer* e;
    s32 k;
    s32 i;
    s32 cnt;
    s32 d;
    s32 nd;

    r->unk358 = (Racer*)Racer_Alloc(id);
    n = r->unk358;
    n->unk358 = r;
    n->listNext = NULL;
    n->unk22C = r->unk22C;
    n->unk230 = r->unk230;
    n->unk340 = NULL;
    Racer_ResetPhysics(n);
    m = (Racer*)Passenger_Alloc(id); // passenger in the racer model list: Passenger has the same prefix as Racer / пасажир у списку моделей гонщиків: Passenger має той самий префікс, що й Racer
    n->model = m;
    m->rider = n;
    n->unk43C = (ObjSlotInfo*)&D_800D5758[slot];
    D_800D38B0[n->unkAC] = slot;
    D_800D38C8[slot] = n->unkAC;
    ObjSlotInfo_Setup(a, (r->unk43C->unk1 & 0xF) + 0x14, n);
    n->unk130 = 0x7333;
    n->unk134 = 0x8000;
    n->unk138 = 0x1CCCC;
    n->hits[0].type = 1;
    n->hits[0].id = 0xE0;
    n->numHits = 1;
    n->unk13C = r->unk13C;
    if (gGameState->raceMode == 0x2C) {
        m->unk4C = 0x10000;
    }
    k = func_8005DD9C(r == gPlayer2Racer);
    if (k != -1) {
        m->unk12 = k + 2;
    }
    m->state = Model_ApplyVariant(m, 1, (r->unk43C->unk1 & 0xF) * 9 + gGameState->difficulty, 1);
    func_80012FC8(m, 0);
    *((u8*)m + 0x239) = 0x29;
    m->u25C.animClass = 1;
    *((s8*)m + 0x23B) = -1;
    m->unk22C = NULL;
    m->inst = NULL;
    *((u8*)m + 0x23A) = 0;
    m->unk23C = 0;
    m->flag18 = 1;
    *(s16*)((u8*)m + 0x140) = r->unk140;
    m->anim = 0xE0;
    if (gGameState->monkey[r->unkAC] != 0) {
        m->unk23C |= 0x20;
        r->model->unk23C |= 0x10;
        func_80012838(r, m, 2, 1);
    }
    if (gGameState->monkey[r->unkAC] == 2) {
        m->unk23C |= 0x40;
    }
    Mem_Copy32(&n->at, &r->at, sizeof(RouteAt));
    Mem_Copy32(&n->route, &r->route, 0xC);
    Mem_Copy32(n->unk174, r->unk174, 0x38);
    n->unk144 = r->unk144;
    n->unk140 = r->unk140;
    if (gNumRacers >= 3) {
        i = 2;
        cnt = gNumRacers;
        do {
            e = &gRacerTbl[(u16)i++];
            if ((e->state < 9) == (r->state < 9)) {
                r->unk134 = e->unk134;
                i = gNumRacers;
                r->unk130 = e->unk130;
                r->unk138 = e->unk138;
            }
        } while (i < cnt);
    } else {
        r->unk134 = 0xC000;
        r->unk130 = 0x4000;
        r->unk138 = 0x10000;
    }
    Vec3_AddScaledS(&r->x, r->rot[0], r->unk130 + n->unk130, &n->x);
    n->unk1F8[0] = n->x;
    n->unk1F8[1] = n->y;
    n->unk1F8[2] = n->z;
    n->unk1D4[0] = n->x;
    n->unk1D4[1] = n->y;
    n->unk1D4[2] = n->z;
    d = r->unk134;
    nd = -d;
    n->at.unk10 += n->at.unk10 > 0 ? d : nd;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Racer_SpawnSidecar);
#endif

extern char D_800524B4[];

// Language code for the file name. Alignment 2 gives an lh+lb/sh+sb initializer copy, as in the original;
// the attribute works only on a file-level typedef (GCC 2.8 drops it on a typedef inside a function).
// Код мови для імені файлу. Вирівнювання 2 дає копію ініціалізатора lh+lb/sh+sb, як в оригіналі;
// атрибут діє лише на typedef рівня файлу (у typedef усередині функції GCC 2.8 його губить).
typedef char LangCode[3] ALIGNED(2);

// EnvFile_Load (ovl_i): opens file "<D_800524B4>.en" (func_800655D4) and copies 0xCC bytes of gEnvFile into gEnvTuning
// EnvFile_Load (ovl_i): відкриває файл «<D_800524B4>.en» (func_800655D4) і копіює 0xCC байтів gEnvFile у gEnvTuning
void EnvFile_Load(void) {
    char name[0x80];
    LangCode lang = "en";

    sprintf(name, "%s.%s", D_800524B4, lang);
    func_800655D4(name);
    Mem_Copy32(&gEnvTuning, &gEnvFile.tune, sizeof(EnvTuning));
}

extern char D_800D4C20[];
extern char D_800524C8[];
extern s32 D_800CDBA0;
void func_80069618(char* name);

// Builds in D_800D4C20 the name D_800524C8 with suffix "2"/"S" (by player count and the state of racer gPlayer1Racer),
// reads file "<name>.ca" (func_80069618) and initializes the players (Player_InitFromRacer) from a racer in gRacerTbl
// or from gPlayer1Racer / gPlayer2Racer
// Складає в D_800D4C20 ім'я D_800524C8 із суфіксом «2»/«S» (за кількістю гравців і станом гонщика gPlayer1Racer), читає
// файл «<ім'я>.ca» (func_80069618) і ініціалізує гравців (Player_InitFromRacer) за гонщиком із gRacerTbl або за
// gPlayer1Racer / gPlayer2Racer
void CameraFile_Load(void) {
    static const char fmt[] = "%s%s";
    static const char suf2S[] = "2S";
    static const char suf2[] = "2";
    static const char sufS[] = "S";
    static const char sufNone[] = "";
    static const char fmtCa[] = "%s.ca";
    char name[0x80];
    s32 r;
    Racer* e;

    gPlayers[0].unk21C = gPlayers[0].unk220;
    sprintf(D_800D4C20, fmt, D_800524C8,
            gGameState->numPlayers == 2
                ? ((gPlayer1Racer->state - 6 < 3 || gPlayer1Racer->state - 15 < 3) ? suf2S : suf2)
                : ((gPlayer1Racer->state - 6 < 3 || gPlayer1Racer->state - 15 < 3) ? sufS : sufNone));
    r = 0;
    sprintf(name, fmtCa, D_800D4C20);
    func_80069618(name);
    D_800CDBA0 = 0;
    if (D_8005B220 != 0) {
        r = *(u32*)D_800D83B0 > r;
    }
    if (gGameState->raceMode & 1) {
        e = &gRacerTbl[gGameState->rival];
    } else {
        e = NULL;
    }
    Player_InitFromRacer(e != NULL ? e : gPlayer1Racer, &gPlayers[0], 0x9F, 0, r, 1);
    gPlayers[0].unk2C = 0;
    if (gPlayer2Racer != NULL) {
        Player_InitFromRacer(e != NULL ? e : gPlayer2Racer, &gPlayers[1], 0x9E, 0, r, 1);
        gPlayers[0].unk30 = 0x8000;
        gPlayers[1].unk2C = 0x8000;
        gPlayers[1].unk30 = 0;
        gPlayers[1].flags |= 0x1000000;
    }
}

void func_80067784(void) {
    RacerList* l = gRacerList;
    s32 n = *l->lastIndex;
    Racer* r = l->first;

    for (; n >= 0; n--) {
        *(s32*)((u8*)r + 0x340) = 0;
        Racer_ResetPhysics(r);
        r = (Racer*)((u8*)r + l->stride);
    }
}

extern u8 D_8005AD30;
extern s32 D_8005B1FC;
extern s32 D_8005AD40;
extern s32 D_8005AD50;
extern void* D_8005B248;
extern u8 D_800CF018[];
// Cleans up after the race if D_8005AD30 ≠ 0: with bit 0x20 in gGameState->raceMode (except mode 5) caps nitroStock of
// the gPlayerRecs entry by player 1's remaining nitros, detaches the models and instances of the racers (func_8005D618,
// counter gInstPool) and of the eight entries of D_800CF018, frees gPassengers, gRacerTbl, D_8005B248 and resets the
// players' counters and pointers
// Прибирає після гонки, якщо D_8005AD30 ≠ 0: з бітом 0x20 у gGameState->raceMode (крім режиму 5) обмежує nitroStock
// запису gPlayerRecs залишком nitros гравця 1, від'єднує моделі й екземпляри гонщиків (func_8005D618, лічильник
// gInstPool) і восьми записів D_800CF018, звільняє gPassengers, gRacerTbl, D_8005B248 і скидає лічильники та покажчики
// гравців
void Race_Cleanup(void) {
    RacerList* l;
    Racer* r;
    ModelInst* m;
    s32 n;
    PlayerRec* p;
    s32 c;

    if (D_8005AD30 != 0) {
        if ((gGameState->raceMode & 0x20) && gGameState->mode != 5) {
            c = gPlayer1Racer->nitros;
            p = gPlayerRecs;
            if (p->nitroStock < c) {
                c = p->nitroStock;
            }
            p->nitroStock = c;
        }
        if (gPlayer1Racer->unk358 != NULL && gPlayer1Racer->listNext != 0) {
            func_8005D618((u8*)gPlayer1Racer->unk358->model);
            gPlayer1Racer->unk358->model->bones = NULL;
            m = gPlayer1Racer->unk358->model->inst;
            if (m != NULL) {
                m->flags = 0;
                gInstPool.count--;
            }
        }
        if (gPlayer2Racer != NULL && gPlayer2Racer->unk358 != NULL && gPlayer2Racer->listNext != 0) {
            func_8005D618((u8*)gPlayer2Racer->unk358->model);
            gPlayer2Racer->unk358->model->bones = NULL;
            m = gPlayer2Racer->unk358->model->inst;
            if (m != NULL) {
                m->flags = 0;
                gInstPool.count--;
            }
        }
        l = gRacerList;
        n = *l->lastIndex;
        r = l->first;
        for (; n >= 0; n--) {
            func_8005D618((u8*)r);
            r->bones = NULL;
            func_8005D618((u8*)r->model);
            r->model->bones = NULL;
            if (r->inst != NULL) {
                r->inst->flags = 0;
                gInstPool.count--;
            }
            if (r->model->inst != NULL) {
                r->model->inst->flags = 0;
                gInstPool.count--;
            }
            r = (Racer*)((u8*)r + l->stride);
        }
        for (n = 0; n < 8; n++) {
            func_8005D618(D_800CF018 + n * 0xAC);
        }
        Mem_Free(gPassengers);
        Mem_Free(gRacerTbl);
        Mem_Free(D_8005B248);
        Mem_Set32(D_8005B2B8, 0, 4);
        gNumRacers = 0;
        D_8005B1FC = 0;
        D_8005AD40 = 0;
        D_8005AD50 = 0;
        D_8005AD30 = 0;
        gPlayer2Racer = NULL;
        gRacers[1] = NULL;
        gPlayer1Racer = NULL;
        gRacers[0] = NULL;
    }
}

#ifdef NON_MATCHING
// Race_SpawnRacers (I): draft from Ghidra, 94 structural mismatches out of 604 (2026-10-28)
// Creates the race's racers (once, D_8005AD30): tables gRacerTbl/models for cnt entries, start places from rec (the
// first s32 — count, then 3 each: slot, offset, side), for 2 players — redistribution of places; Racer_Spawn for each,
// lists D_8005B270 (on the track) and D_8005B298; without racers — players only; Racer_SpawnSidecar for players on
// bikes 6–8/15–17
// Spawn12 (struct below) — racer start place: offset along the section, lateral offset and the desired slot (0x11+ — no
// slot)
// Checked against asm 2026-12-14: logic matches (min for cnt in the original via sltu — the same for small positive
// values).
// Race_SpawnRacers (I): чернетка з Ghidra, 94 структурні розбіжності з 604 (2026-10-28)
// Створює гонщиків гонки (один раз, D_8005AD30): таблиці gRacerTbl/моделей на cnt записів, місця старту з rec (перший
// s32 — кількість, далі по 3: слот, зсув, бік), для 2 гравців — перерозподіл місць; Racer_Spawn для кожного, списки
// D_8005B270 (на трасі) і D_8005B298; без гонщиків — лише гравці; Racer_SpawnSidecar для гравців на мотоциклах
// 6–8/15–17
// Spawn12 (структура нижче) — місце старту гонщика: зсув уздовж ділянки, бічний зсув і бажаний слот (0x11+ — без слота)
// Звірено з asm 2026-12-14: логіка збігається (min для cnt в оригіналі через sltu — для малих додатних значень те
// саме).
typedef struct {
    s32 pos;
    s32 side;
    s32 slot;
} Spawn12;

extern s32 D_8005B244;
extern Racer* D_8005B26C;
extern u32 D_8005AD48;
u8* Racer_Spawn(s32* pos, u8* tbl, u32 slot, u32* used, u32 fl);
void Racer_SpawnSidecar(Racer* r, s32 a, s32 slot, s32 id);

void Race_SpawnRacers(u8* rec, s32 has) {
    s32* cfg = (s32*)rec;
    Spawn12 tmp;
    Spawn12 sp[18];
    u8 tbl[0x800];
    u32 used;
    s32 n;
    s32 lim;
    s32 cnt;
    s32 big;
    s32 i;
    s32 j;
    s32 k;
    s32 x;
    s32 m;
    u32 v;
    u8 fl;
    u8* r;
    Spawn12* s;
    Spawn12* d;

    big = 0;
    used = 0;
    if (D_8005AD30 != 0) {
        return;
    }
    gPlayer2Racer = NULL;
    gRacers[1] = NULL;
    gPlayer1Racer = NULL;
    D_8005B244 = 0;
    D_8005AD48 = 0;
    gRacers[0] = NULL;
    D_8005B230 = 0;
    Mem_Set32(D_800D38C8, 0x1F, 0x14);
    Mem_Set8(D_800D38B0, 0x1F, 0x12);
    k = 5;
    if (gGameState->numPlayers == 1) {
        k = 4;
    }
    D_8005B248 = Mem_Alloc(k * 0x1C0, 0);
    ListHeads_Init();
    Level_LoadPh(D_8005B248);
    D_8005AD40 = (1 << (k - gGameState->numPlayers)) - 1;
    Level_LoadBi(tbl, 0x800);
    n = 0;
    D_8005AD40 |= k << 24;
    if (has) {
        n = *cfg++;
    }
    if (n > 0x12) {
        n = 0x12;
    }
    fl = gGameState->raceMode;
    if (fl & 4) {
        if ((u8)gGameState->unk38 == 0) {
            n = 1;
            if (fl & 8) {
                n = 2;
            }
        } else if ((u8)gGameState->unk38 == 2) {
            n = 3;
            if (fl & 8) {
                n = 4;
            }
        }
    }
    v = gGameState->numPlayers;
    fl = gGameState->raceMode;
    lim = v;
    if (fl & 8) {
        lim = v << 1;
    }
    cnt = n;
    if (n <= lim) {
        cnt = lim;
    }
    if (fl & 8) {
        x = v == 1 ? -1 : 0;
        m = x & 2;
        if (fl == 0x2C) {
            m = x & 3;
        }
        if (n < m + 12) {
            cnt += gGameState->numPlayers;
        }
        if (m + 12 + gGameState->numPlayers <= cnt) {
            cnt = m + 12 + gGameState->numPlayers;
        }
    }
    D_8005B2B8[0] = cnt;
    D_8005B2B8[2] = D_8005B2B8[0];
    gRacerTbl = Mem_Alloc(cnt * 0x448, 0);
    gPassengers = Mem_Alloc(cnt * sizeof(Passenger), 0);
    Mem_Set32(gRacerTbl, 0, cnt * 0x448);
    Mem_Set32(gPassengers, 0, cnt * sizeof(Passenger));
    gRacerList[0].first = gRacerTbl;
    gRacerList[1].first = (Racer*)gPassengers;
    Mem_Set32(sp, 0xFF, 0xD8);
    for (i = 0, s = sp; i < n; i++, s++) {
        s->slot = *cfg++;
        s->pos = *cfg++;
        s->side = *cfg++;
        big += !(s->slot < 0x11);
    }
    if (gGameState->raceMode == 0x11) {
        if (gGameState->unk48[1] > 0x11) {
            tmp.pos = sp[0].pos;
            tmp.side = sp[0].side;
            sp[0].pos = sp[1].pos;
            sp[0].side = sp[1].side;
            sp[1].pos = tmp.pos;
            sp[1].side = tmp.side;
        }
    } else if ((gGameState->raceMode & 4) && (u8)gGameState->unk38 == 2) {
        sp[1].slot = 0x11;
        sp[2].slot = 0x12;
    } else if (gGameState->raceMode & 8) {
        x = gGameState->numPlayers == 1 ? -1 : 0;
        if (gGameState->raceMode == 0x2C) {
            x &= 3;
        } else {
            x &= 2;
        }
        big = n - big - 10 - x;
        if (big > 0) {
            n -= big;
            i = gGameState->numPlayers;
            D_8005B1FC = i;
            for (s = &sp[i], k = i + big; i < n; i++, s++, k++) {
                x = gGameState->numPlayers == 1 ? -1 : 0;
                m = x & 2;
                if (gGameState->raceMode == 0x2C) {
                    m = x & 3;
                }
                if (m + 10 <= D_8005B1FC) {
                    break;
                }
                if (s->slot < 0x11) {
                    j = 0;
                    while (sp[k + j].slot > 0x10) {
                        j++;
                    }
                    s->pos = sp[k + j].pos;
                    D_8005B1FC++;
                    s->side = sp[k + j].side;
                }
            }
            for (j = i + 1, s = &sp[j], d = &sp[i]; j < n + big; j++, s++) {
                if (s->slot > 0x10) {
                    Mem_Copy32(d, s, 0xC);
                    d++;
                }
            }
        }
    }
    D_8005B1FC = 0;
    for (i = 0; i < n; i++) {
        v = sp[i].slot;
        sp[i].slot = 0;
        r = Racer_Spawn(&sp[i].pos, tbl, v, &used, ((gGameState->numPlayers == 2 && i == 1) << 3) | (i == 0));
        k = 0;
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers || ((*(u8**)(r + 0x43C))[1] & 0xF) != 2) {
            k = 1;
        }
        D_8005B1FC += k;
        if (*(s16*)(r + 0x140) == 0) {
            *(void**)D_8005B270[1] = r + 0x440;
            *(void**)(r + 0x444) = D_8005B270[1];
            D_8005B270[1] = r + 0x440;
            *(void***)(r + 0x440) = D_8005B270;
        } else {
            *(void**)D_8005B298[1] = r + 0x440;
            *(void**)(r + 0x444) = D_8005B298[1];
            D_8005B298[1] = r + 0x440;
            *(void***)(r + 0x440) = D_8005B298;
        }
    }
    for (i = 0, r = (u8*)gRacerList[0].first; i < gNumRacers; i++, r += 0x448) {
        (*(u8**)(r + 0x43C))[0x27] = Race_GetPlace((Racer*)r, 0);
        Racer_AdjustGangAttitudes((Racer*)r);
    }
    if (gNumRacers == 0) {
        Mem_Set32(&tmp, 0, 0xC);
        for (v = 0; v < gGameState->numPlayers; v++) {
            tmp.pos = v * 0x20000;
            r = Racer_Spawn(&tmp.pos, NULL, v, &used, v == 0 ? 1 : 8);
            *(void**)D_8005B298[1] = r + 0x440;
            *(void**)(r + 0x444) = D_8005B298[1];
            D_8005B298[1] = r + 0x440;
            *(void***)(r + 0x440) = D_8005B298;
            (*(u8**)(r + 0x43C))[0x27] = v + 1;
        }
        D_8005B1FC = gGameState->numPlayers;
    }
    v = *(u32*)((u8*)gPlayer1Racer + 0xB4);
    if (v - 6 < 3 || v - 0xF < 3) {
        if (gGameState->numPlayers == 1) {
            k = 1;
        } else {
            k = 0x11;
            if (v < 9) {
                k = 9;
            }
        }
        Racer_SpawnSidecar((u8*)gPlayer1Racer, tbl, k, gNumRacers);
    }
    if (gPlayer2Racer != NULL) {
        v = *(u32*)((u8*)gPlayer2Racer + 0xB4);
        k = 0x10;
        if (v - 6 < 3 || v - 0xF < 3) {
            if (v < 9) {
                k = 8;
            }
            Racer_SpawnSidecar((u8*)gPlayer2Racer, tbl, k, gNumRacers + 1);
        }
    }
    D_8005AD30 = 1;
    D_8005B244 = *(s32*)((u8*)gPlayer1Racer + 0x144) >> 12;
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Race_SpawnRacers);
#endif

void func_80068470(s32 a, s32 b) {
    u8* d = (u8*)a;
    u8* s;
    s32 i;

    d += 0xDC;
    Mem_Copy32(gHazardPicks, d, 8);
    d += 8;
    Mem_Copy32(D_8006B8B4, d, 4);
    d += 4;
    for (i = 0, s = D_8006EB10; i < 3; i++) {
        Mem_Copy32(s, d, 0x10);
        d += 0x10;
        s += 0x10;
    }
}

void func_80068500(void) {
    Mem_Set8(D_800D5F40, 0, 0x1A);
    D_800D5F40[0] = 0x5000;
    D_800D5F40[1] = 0x5001;
    D_800D5F40[2] = 0x5002;
    D_800D5F40[3] = 0x5003;
    D_800D5F40[4] = 0x5004;
    D_800D5F40[5] = 0x5005;
    D_800D5F40[6] = 0x5006;
    D_800D5F40[7] = 0x5007;
    D_800D5F40[8] = 0x5008;
    D_800D5F40[9] = 0x5009;
    D_800D5F40[10] = 0x500A;
    D_800D5F40[11] = 0x500B;
    D_800D5F40[12] = 0x500C;
    D_800D5730[0].a = 0x49;
    D_800D5730[0].b = 0;
    D_800D5730[0].c = 0;
    D_800D5730[1].a = 0xE6;
    D_800D5730[1].b = 0;
    D_800D5730[1].c = 0;
    D_800D5730[2].a = 0xE6;
    D_800D5730[2].b = 0;
    D_800D5730[2].c = 0;
    D_800D5730[3].a = 0x32;
    D_800D5730[3].b = 4;
    D_800D5730[3].c = 0;
    D_800D5730[4].a = 0x46;
    D_800D5730[4].b = 0;
    D_800D5730[4].c = 0;
    D_800D5730[5].a = 0x45;
    D_800D5730[5].b = 0;
    D_800D5730[5].c = 0;
}

void func_8006860C(void) {
}

s32 func_80068614(s32 k, s32* out) {
    RacerList* l = gRacerList;
    s32 a = 0;
    s32 b = 0;
    s32 n = *l->lastIndex;
    u8* r = (u8*)l->first;

    for (; n >= 0; n--) {
        if (((*(u8**)(r + 0x43C))[1] & 0xF) == k) {
            a++;
            if (*(s16*)(r + 0x140) != 0) {
                b++;
            }
        }
        r += l->stride;
    }
    *out = b;
    return a;
}

void func_80068684(void) {
    s32 t;

    D_800D86F0[1] = func_80068614(2, &t);
    D_800D86F0[0] = t;
}

void func_800686B8(void) {
    if (gGameState->raceMode == 0x2C) {
        if (D_8005B340[1] != NULL) {
            Mem_Free(D_8005B340[1]);
        }
        if (D_8005B340[0] != NULL) {
            Mem_Free(D_8005B340[0]);
        }
        D_8005B340[1] = NULL;
        D_8005B340[0] = NULL;
        D_8005B208[1] = 0;
        D_8005B208[0] = 0;
    }
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B918);

// Escape scene position (12 bytes)
// Позиція сцени втечі (12 байтів)
typedef struct {
    /* 0x0 */ s32 a;
    /* 0x4 */ s32 b;
    /* 0x8 */ s32 c;
} EscPos;

extern char D_80052414[];
extern char D_8005B918[];

// In mode 0x2C reads the escape scene positions from file "…JBA.…" (the name — from D_80052414 with three characters
// before the dot replaced): five group counters and entries of three words; for two sets (A, B) — the total count in
// D_8005B208 and the entry array in D_8005B340. Both sets are read from one file
// У режимі 0x2C читає позиції сцен утечі з файлу «…JBA.…» (ім'я — з D_80052414 із заміною трьох символів перед
// крапкою): п'ять лічильників груп і записи по три слова; для двох наборів (A, B) — загальна кількість у D_8005B208 і
// масив записів у D_8005B340. Обидва набори читаються з одного файлу
void Escape_LoadScenes(void) {
    char path[0x18];
    s32 data[0xA0];
    s32 cnt[5];
    void* buf;
    s32 size;
    char* s;
    s32* p = NULL;
    s32 i;
    s32 j;
    s32 k;
    s32 m;

    D_8005B340[1] = NULL;
    D_8005B340[0] = NULL;
    D_8005B208[1] = 0;
    D_8005B208[0] = 0;
    if (gGameState->raceMode != 0x2C) {
        return;
    }
    strcpy(path, D_80052414);
    s = strrchr(path, '.');
    if (s != NULL) {
        s -= 3;
    } else {
        printf(D_8005B918);
    }
    s[0] = 'J';
    s[1] = 'B';
    for (i = 0; i < 2; i++) {
        s[2] = 'A' + i;
        if (i == 0) {
            printf("Opening %s to read escape scene positions\n", path);
            if (File_LoadAllocOnDevice(path, gFileDevice, &buf, &size, 0) >= 0) {
                Mem_Copy32(data, buf, size);
                Mem_Free(buf);
            } else {
                size = 0;
            }
            p = data;
        }
        if (size != 0) {
            for (j = 0; j < 5; j++) {
                cnt[j] = *p++;
                D_8005B208[i] += cnt[j];
            }
            if (D_8005B208[i] != 0) {
                D_8005B340[i] = Mem_Alloc(D_8005B208[i] * 12, 0);
                Mem_Set32(D_8005B340[i], 0, D_8005B208[i] * 12);
            }
            for (k = 0, j = 0; j < 5; j++) {
                for (m = 0; m < cnt[j]; m++, k++) {
                    ((EscPos*)D_8005B340[i])[k].c = *p++;
                    ((EscPos*)D_8005B340[i])[k].a = *p++;
                    ((EscPos*)D_8005B340[i])[k].b = *p++;
                }
            }
        }
    }
}

void func_800689D0(s32 a, s32 b) {
    if (D_8005AD31 == 0) {
        if (D_8005B254 != 0) {
            func_80068500();
        }
        ObjPools_AllocEntryBufs();
        func_80068684();
        func_80068470(a, b);
        D_8005AD31 = 1;
    }
}

void func_80068A50(void) {
    if (D_8005AD31 != 0) {
        ObjPools_FreeEntryBufs();
        if (D_8005B254 != 0) {
            func_8006860C();
        }
        D_8005AD31 = 0;
    }
}

// func_80068AA4 (ovl_i, race init: reset of 20 entries of D_800D5758 keeping rec unless keep; filling the 7 gRacerList
// lists). Matched (2026-10-30): in pools 2, 4–6 count is the pool header address, first is its word with the entry
// address ([4], [3], [3], [7]); the loop — index form D_800D5758[i]; l[3].first first (base D_800CF660 at the start).
// func_80068AA4 (ovl_i, ініціалізація гонки: скидання 20 записів D_800D5758 зі збереженням rec, якщо не keep;
// заповнення 7 списків gRacerList). Збіглася (2026-10-30): у пулах 2, 4–6 count — адреса заголовка пулу, first — його
// слово з адресою записів ([4], [3], [3], [7]); цикл — індексна форма D_800D5758[i]; l[3].first першим (база D_800CF660
// на початку).
extern u8 D_8005AD32;
extern s32 D_800CF660[];
extern u8 D_800D43C0[];
void* memset(void* p, s32 c, u32 n);

void func_80068AA4(void) {
    Rec8 rec;
    s32 keep;
    s32 i;
    RacerList* l;

    memset(&rec, 0, sizeof(rec));
    if (D_8005AD32 != 0) {
        return;
    }
    keep = 0;
    if ((!(gGameState->raceMode & 0x20) && gGameState->raceMode != 1 && gGameState->raceMode != 8) || (D_800D80DD & 8)
        || (gGameState->difficulty == 0 && (gGameState->raceFlags & 1))) {
        keep = 1;
    }
    for (i = 0; i < 20; i++) {
        if (!keep) {
            Mem_Copy32(&rec, &D_800D5758[i].rec, 8);
        }
        Mem_Set32(&D_800D5758[i], 0, 0x48);
        if (!keep) {
            Mem_Copy32(&D_800D5758[i].rec, &rec, 8);
        }
        if (i == 1) {
            keep = gGameState->raceMode != 0x22 || (gGameState->raceFlags & 1);
        } else if (i == 0x11) {
            keep = 1;
        }
    }
    ObjPools_ResetAll();
    D_8005AD32 = 1;
    l = gRacerList;
    l[3].first = (Racer*)D_800CF660;
    l[0].stride = 0x448;
    l[1].stride = 0x274;
    l[2].stride = 0x23C;
    l[3].stride = 0x200;
    l[4].stride = 0x254;
    l[5].stride = -0x1C4;
    l[6].stride = 0x118;
    l[0].count = &gNumRacers;
    l[1].count = &gNumPassengers;
    l[2].count = &gPoolObj23C.used;
    l[3].count = D_800CF660 - 4;
    l[4].count = &gPoolObj254.used;
    l[5].count = &gPoolObj1C4.used;
    l[6].count = &gPoolObj118.used;
    l[0].lastIndex = &gRacerLastIdx;
    l[1].lastIndex = &gPassengerLastIdx;
    l[2].lastIndex = &gPoolObj23C.last;
    l[3].lastIndex = D_800CF660 - 2;
    l[4].lastIndex = &gPoolObj254.last;
    l[5].lastIndex = &gPoolObj1C4.last;
    l[6].lastIndex = &gPoolObj118.last;
    l[2].first = (Racer*)gPoolObj23C.items;
    l[4].first = (Racer*)gPoolObj254.items;
    l[5].first = (Racer*)gPoolObj1C4.items;
    l[6].first = (Racer*)gPoolObj118.items;
    Mem_Set32(D_800D43C0, 0, 0x38);
}

extern ObjPool D_800CF650;

typedef struct {
    s32 v;
    u8 pad[0x14];
} Ent18;

typedef struct {
    /* 0x000 */ s32 unk0;
    /* 0x004 */ Ent18 e[18];
    /* 0x1B4 */ s32 unk1B4;
} Pool1660;

extern Pool1660 D_800D1660;

extern s32 D_8005B214;
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4[2];
    /* 0x0C */ s32 unkC[2];
    /* 0x14 */ s32 unk14;
    /* 0x18 */ s32 unk18;
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s16 unk24;
    /* 0x26 */ s16 unk26;
    /* 0x28 */ s16 unk28;
} Unk8710;
extern Unk8710 D_800D8710;
extern s32 D_800D8740[];
extern u8 D_800D1818[];
extern s32 D_8005B1FC;
extern u8 D_8005AD32;

// Resets the object pools before the race: zeroes 16 entries of D_800CF650 and 4 entries of gPoolObj23C.items (keeping
// their buf), pool headers (used = 0, firstFree = 0, last = -1), settings D_800D8710/D_800D8740, racer and passenger
// counters.
// For the match: buf is a block-local variable of each loop (a function-wide one swaps s0/s1), the D_800D8740 writes —
// in index order
// Скидає пули об'єктів перед гонкою: обнуляє 16 записів D_800CF650 і 4 записи gPoolObj23C.items (зберігаючи їхні buf),
// заголовки пулів (used = 0, firstFree = 0, last = -1), налаштування D_800D8710/D_800D8740, лічильники гонщиків і
// пасажирів.
// Для збігу: buf — локальна змінна блоку кожного циклу (зі спільною на всю функцію s0/s1 міняються місцями), записи
// D_800D8740 — за порядком індексів
void ObjPools_ResetAll(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 16; i++) {
        void* buf = D_800CF650.items[i].buf;
        Mem_Set32(&D_800CF650.items[i], 0, 0x200);
        D_800CF650.items[i].buf = buf;
    }
    D_800CF650.used = 0;
    D_800CF650.firstFree = 0;
    D_800CF650.last = -1;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        D_800D8710.unk4[i] = 16;
        D_800D8710.unkC[i] = 4;
    }
    D_800D8710.unk18 = 4;
    D_800D8710.unk14 = 16;
    D_800D8710.unk1C = 0xB4;
    D_800D8710.unk20 = 0x91;
    D_800D8710.unk24 = 100;
    D_800D8710.unk26 = 75;
    D_800D8710.unk28 = 50;
    if (gPoolObj23C.items != NULL) {
        for (i = 0; i < 4; i++) {
            void* buf = gPoolObj23C.items[i].buf;
            Mem_Set32(&gPoolObj23C.items[i], 0, 0x23C);
            gPoolObj23C.items[i].buf = buf;
        }
    }
    gPoolObj23C.used = 0;
    gPoolObj23C.firstFree = 0;
    gPoolObj23C.last = -1;
    D_800D8740[1] = 4;
    D_800D8740[2] = 10;
    D_800D8740[3] = 4;
    D_800D8740[4] = 10;
    D_800D8740[5] = 150;
    D_800D8740[6] = 300;
    D_800D8740[7] = 5;
    gPoolObj254.items = (Obj254*)D_800D1818;
    gPoolObj254.used = 0;
    gPoolObj254.firstFree = 0;
    gPoolObj254.last = -1;
    gPoolObj1C4.items = (Obj1C4*)(D_800D1818 + 0x1ED4);
    gPoolObj1C4.used = 0;
    gPoolObj1C4.firstFree = 0;
    gPoolObj1C4.last = -1;
    for (j = 0; j < D_8005B214; j++) {
        Mem_Set32((u8*)gPoolObj118.items + j * 0x118, 0, 0x118);
    }
    gPoolObj118.used = 0;
    gPoolObj118.firstFree = 0;
    gPoolObj118.last = -1;
    D_800D1660.unk1B4 = 0x2098;
    D_800D1660.unk0 = 0;
    D_8005B1FC = 0;
    gNumRacers = 0;
    gNumPassengers = 0;
    gRacerLastIdx = -1;
    gPassengerLastIdx = -1;
    Mem_Set32(D_8005B2B8, 0, 4);
    D_8005AD32 = 0;
}

extern s32 D_8005B214;
typedef struct {
    /* 0x00 */ s32 n;
    /* 0x04 */ void* buf;
    /* 0x08 */ s32 a[3];
    /* 0x14 */ s32 b[3];
} Unk5CF8;

extern Unk5CF8 D_800D5CF8[];

typedef struct {
    /* 0x0 */ s16 idx;
    /* 0x2 */ s16 unk2;
    /* 0x4 */ s32 unk4;
} Slot8;

// Allocates race buffers: table gPoolObj118.items (D_8005B214 = 0x20 or 0x18 entries of 0x118 bytes — by bit 4 of
// gGameState->raceMode), player buffers in D_800D5CF8 (8-byte entries) and, if D_8005B254 ≠ 0, gPoolObj23C.items; the
// counterpart of ObjPools_Free
// Виділяє буфери гонки: таблицю gPoolObj118.items (D_8005B214 = 0x20 або 0x18 записів по 0x118 байтів — за бітом 4
// gGameState->raceMode), буфери гравців у D_800D5CF8 (записи по 8 байтів) і, якщо D_8005B254 ≠ 0, gPoolObj23C.items;
// пара до ObjPools_Free
void Race_AllocBuffers(void) {
    s32 i;
    s32 j;

    gPoolObj118.items = NULL;
    gPoolObj118.maxIdx = 0;
    if (gGameState->raceMode & 0x10) {
        D_8005B214 = 0x20;
    } else {
        D_8005B214 = 0x18;
    }
    if ((gPoolObj118.items = Mem_Alloc(D_8005B214 * 0x118, 0)) != NULL) {
        Mem_Set32(gPoolObj118.items, 0, D_8005B214 * 0x118);
        gPoolObj118.maxIdx = D_8005B214 - 1;
    }
    D_800D5CF8[0].n = 0;
    D_800D5CF8[0].buf = NULL;
    D_800D5CF8[1].n = 0;
    D_800D5CF8[1].buf = NULL;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        D_800D5CF8[i].n = D_8005B214;
        if ((D_800D5CF8[i].buf = Mem_Alloc(D_8005B214 * 8, 0)) != NULL) {
            for (j = 0; j < D_8005B214; j++) {
                ((Slot8*)D_800D5CF8[i].buf)[j].idx = j;
                ((Slot8*)D_800D5CF8[i].buf)[j].unk2 = -1;
                ((Slot8*)D_800D5CF8[i].buf)[j].unk4 = -1;
            }
            for (j = 0; j < 3; j++) {
                D_800D5CF8[i].a[j] = 0;
                D_800D5CF8[i].b[j] = -1;
            }
        }
    }
    gPoolObj23C.items = NULL;
    gPoolObj23C.numBufs = 0;
    if (D_8005B254 != 0) {
        if ((gPoolObj23C.items = Mem_Alloc(0x8F0, 0)) != NULL) {
            Mem_Set32(gPoolObj23C.items, 0, 0x8F0);
            gPoolObj23C.numBufs = 3;
        }
    }
}

// Frees race buffers: table gPoolObj118.items (D_8005B214 entries of 0x118 bytes), player buffers in D_800D5CF8 and
// gPoolObj23C.items
// Звільняє буфери гонки: таблицю gPoolObj118.items (D_8005B214 записів по 0x118 байтів), буфери гравців у D_800D5CF8 і
// gPoolObj23C.items
void ObjPools_Free(void) {
    s32 i;
    s32 j;

    gPoolObj118.maxIdx = 0;
    if (gPoolObj118.items != NULL) {
        Mem_Set32(gPoolObj118.items, 0, D_8005B214 * 0x118);
        Mem_Free(gPoolObj118.items);
        gPoolObj118.items = NULL;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        D_800D5CF8[i].n = D_8005B214;
        if (D_800D5CF8[i].buf != NULL) {
            Mem_Free(D_800D5CF8[i].buf);
            D_800D5CF8[i].buf = NULL;
            D_800D5CF8[i].n = 0;
        }
        for (j = 0; j < 3; j++) {
            D_800D5CF8[i].a[j] = 0;
            D_800D5CF8[i].b[j] = -1;
        }
    }
    gPoolObj23C.numBufs = 0;
    if (gPoolObj23C.items != NULL) {
        Mem_Set32(gPoolObj23C.items, 0, 0x8F0);
        Mem_Free(gPoolObj23C.items);
        gPoolObj23C.items = NULL;
    }
}

// Allocates pool buffers: 4 entries of gPoolObj23C.items (0x198 bytes each), 16 entries of D_800CF650 (0x18 each),
// counts successful allocations in the pool counters; resets 18 entries of D_800D1660
// Виділяє буфери пулів: 4 записи gPoolObj23C.items (по 0x198 байтів), 16 записів D_800CF650 (по 0x18), рахує вдалі
// виділення в лічильниках пулів; скидає 18 записів D_800D1660
void ObjPools_AllocEntryBufs(void) {
    Obj23C* e;
    Obj200* f;
    Ent18* p;
    s32 i;

    if (gPoolObj23C.items != NULL) {
        for (i = 0, e = gPoolObj23C.items; i < 4; i++, e++) {
            if ((e->buf = Mem_Alloc(0x198, 0)) != NULL) {
                e->unk0 = 0;
                e->unk60 = 0;
                e->inst = NULL;
                gPoolObj23C.numBufs++;
            }
        }
    }
    for (i = 0, f = D_800CF650.items; i < 16; i++, f++) {
        if ((f->buf = Mem_Alloc(0x18, 0)) != NULL) {
            f->unk0 = 0;
            f->unk60 = 0;
            D_800CF650.numBufs++;
        }
    }
    D_800D1660.unk1B4 = 0x2098;
    D_800D1660.unk0 = 0;
    for (i = 0, p = D_800D1660.e; i < 18; i++, p++) {
        p->v = 0;
    }
}

extern s32 D_800CD6B4;
// Frees pool buffers gPoolObj23C.items and D_800CF650, decrementing their counters, detaches instances inst (counter
// gInstPool), zeroes both pools and resets D_800D1660
// Звільняє буфери пулів gPoolObj23C.items і D_800CF650, зменшуючи їхні лічильники, від'єднує екземпляри inst (лічильник
// gInstPool), обнуляє обидва пули й скидає D_800D1660
void ObjPools_FreeEntryBufs(void) {
    Obj23C* e;
    Obj200* f;
    Ent18* p;
    s32 i;

    if (gPoolObj23C.items != NULL) {
        for (i = 0, e = gPoolObj23C.items; i < 4; i++, e++) {
            if (e->buf != NULL) {
                gPoolObj23C.numBufs--;
                func_8005D618((u8*)e);
            }
            if (e->inst != NULL) {
                e->inst->flags = 0;
                gInstPool.count--;
            }
            e->inst = NULL;
        }
        Mem_Set32(gPoolObj23C.items, 0, 0x8F0);
    }
    for (i = 0, f = D_800CF650.items; i < 16; i++, f++) {
        if (f->buf != NULL) {
            D_800CF650.numBufs--;
            func_8005D618((u8*)f);
        }
    }
    Mem_Set32(D_800CF650.items, 0, 0x2000);
    D_800CD6B4 = 0;
    D_800D1660.unk1B4 = 0x2098;
    D_800D1660.unk0 = 0;
    for (i = 0, p = D_800D1660.e; i < 18; i++, p++) {
        p->v = 0;
    }
}

void func_80069618(char* name) {
    s32 fd = File_OpenOnDevice(name, gFileDevice);

    if (fd < 0) {
        printf(D_8005B804, name);
        return;
    }
    File_ReadUnaligned(fd, D_800CD7B8, 0xE0, 0);
    File_CloseFd(fd);
}

void func_8006968C(void) {
    if (D_8005AD34 == 0) {
        D_8005AD34 = 1;
    }
}

void func_800696AC(void) {
    D_8005AD34 = 0;
}

extern s32 D_80053048[];
extern s32 D_8005303C[];
extern s32 D_80053054[];
// Gives each racer value +0x39C from tables by gGameState->difficulty: a player of type 2 — from D_80053048 if
// D_8005B2B0 ≠ 0 (otherwise 0), the rest — from D_8005303C or D_80053054; copies it into +0x1E0 and +0x240 and via
// Vec3_ScaleS scales vector +0x1C2 into +0x1C8
// Задає кожному гонщику значення +0x39C з таблиць за gGameState->difficulty: гравцеві з типом 2 — з D_80053048, якщо
// D_8005B2B0 ≠ 0 (інакше 0), решті — з D_8005303C або D_80053054; копіює його в +0x1E0 і +0x240 і через Vec3_ScaleS
// масштабує вектор +0x1C2 у +0x1C8
void Racers_InitStartSpeed(void) {
    RacerList* l = gRacerList;
    s32 n = *l->lastIndex;
    u8* r = (u8*)l->first;

    for (; n >= 0; n--) {
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers && ((*(u8**)(r + 0x43C))[1] & 0xF) == 2) {
            *(s32*)(r + 0x39C) = D_8005B2B0 != 0 ? D_80053048[gGameState->difficulty] : 0;
        } else if (D_8005B2B0 == 0) {
            *(s32*)(r + 0x39C) = D_8005303C[gGameState->difficulty];
        } else {
            *(s32*)(r + 0x39C) = D_80053054[gGameState->difficulty];
        }
        *(s32*)(r + 0x1E0) = *(s32*)(r + 0x39C);
        *(s32*)(r + 0x240) = *(s32*)(r + 0x39C);
        Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
        r += l->stride;
    }
}

extern u16 D_80053174[];
extern s32 D_8005B2E8;
extern s32 D_8005ACC0;
extern s32 D_8005B2A8;
extern s32 D_8005B2A0[2];
extern s32 gTrafficLaneTimer;
extern s32 D_8005B290;
extern s32 D_8005B2EC;
extern s32 gBlinkTimer;
extern s32 D_8005B210;
extern s32 D_8005B318;
extern s32 D_8005B30C;
extern s32 D_8005B368[2];
extern s32 D_8005B284;
extern u8 D_8005B358;
void Race_SpawnRacers(u8* rec, s32 size);

// Prepares the race: allocates buffers, changes the extension of D_80052414 to ".BIN" (with letter A/B by player count
// before the dot), takes race entry gGameState->course (0x124 bytes) from the file, seeds the random number generator
// with the RCnt counter, passes the entry to the race setup functions and zeroes the counters
// Готує гонку: виділяє буфери, міняє розширення D_80052414 на «.BIN» (з літерою A/B за кількістю гравців перед
// крапкою), бере з файлу запис гонки gGameState->course (0x124 байти), засіває генератор випадкових чисел лічильником
// RCnt, передає запис функціям налаштування гонки й обнуляє лічильники
void Race_Prepare(void) {
    u8 rec[0x124];
    void* buf = NULL;
    s32 size = 0;
    char* s;

    if (gGameState->raceMode == 0x2C) {
        gGameState->unk39 = 0;
        D_8005B2E8 = D_80053174[3] < D_80053174[1] ? -1 : 1;
        gGameState->monkey[0] = 0;
        D_8005ACC0 = 0;
    }
    Race_AllocBuffers();
    func_80068AA4();
    func_8006968C();
    s = strrchr(D_80052414, '.');
    if (s != NULL) {
        *s = 0;
    } else {
        printf(D_8005B918);
    }
    strcat(D_80052414, ".BIN");
    s[-1] = gGameState->numPlayers >= 2 ? 'B' : 'A';
    if (File_LoadAllocOnDevice(D_80052414, gFileDevice, &buf, &size, 0) >= 0) {
        Mem_Copy32(rec, (u8*)buf + (gGameState->course - 1) * 0x124, 0x124);
        Mem_Free(buf);
        size = 0x124;
    } else {
        size = 0;
    }
    Rand_Seed((s32)((GetRCnt(0xF2000002) & 0xFF) * 3305) >> 6);
    Race_SpawnRacers(rec, size);
    func_80067784();
    CameraFile_Load();
    if (gGameState->raceMode & 1) {
        Racers_InitStartSpeed();
    }
    func_800689D0((s32)rec, size);
    size -= 12;
    func_800645E4(rec, size);
    Escape_LoadScenes();
    D_8005B2A8 = 0;
    D_8005B2A0[1] = 0;
    gTrafficLaneTimer = 0;
    D_8005B290 = 0;
    D_8005B2EC = 0;
    gBlinkTimer = 0;
    D_8005B210 = 0;
    D_8005B318 = 0;
    D_8005B2A0[0] = 0;
    D_8005B30C = 0;
    D_8005B368[1] = 0xFFFF0000;
    D_8005B368[0] = 0xFFFF0000;
    D_8005B284 = -1;
    D_8005B358 = 0;
}

void func_80069AC8(void) {
    func_800686B8();
    func_80068A50();
    Race_Cleanup();
    func_800696AC();
    ObjPools_ResetAll();
    ObjPools_Free();
}

// Reads a number from string line after separator sep (0 — from the start) into *out; returns the position past the
// separator, s if line or out is empty, NULL if there is no separator
// Читає число з рядка line після роздільника sep (0 — з початку) у *out; повертає позицію за роздільником, s — якщо
// line або out порожні, NULL — якщо роздільника немає
char* Cfg_ReadNumAfter(char* s, char* line, s32 sep, s32* out) {
    *out = 0;
    if (s != NULL) {
        if (line == NULL || out == NULL) {
            return s;
        }
        if ((u8)sep != 0) {
            s = strchr(line, (u8)sep);
            if (s != NULL) {
                s++;
                Str_ParseInt(s, out);
            }
        } else {
            s = line;
            Str_ParseInt(s, out);
        }
    }
    return s;
}

// Finds the line "[NUM_ENTRIES]=N" in the text and returns N (0 if absent)
// Шукає рядок «[NUM_ENTRIES]=N» у тексті й повертає N (0, якщо його немає)
s32 Cfg_GetNumEntries(u8* src, s32 size) {
    char line[0x80];
    char key[0x80];
    s32 v = 0;
    u8* p;

    for (p = src; p - src < size; p += strlen(line) + 1) {
        char* q;

        if (Str_CopyLine(line, 0x7F, p) == NULL) {
            break;
        }
        key[0] = 0;
        Str_NextWord(line, key);
        if (strncmp(key, "[NUM_ENTRIES]", 13) == 0 && (q = strchr(line, '=')) != NULL) {
            Str_ParseInt(q + 1, &v);
            break;
        }
    }
    return v;
}

// Searches text src for a section from "[BEGIN]" to "[END]" whose "[RACEID]" equals id: if found — *start and *len
// (section start and length) and 1, otherwise 0
// Шукає в тексті src розділ від «[BEGIN]» до «[END]», у якому «[RACEID]» дорівнює id: якщо знайдено — *start і *len
// (початок і довжина розділу) та 1, інакше 0
s32 Cfg_FindRaceSection(u8* src, s32 size, s32 id, u8** start, s32* len) {
    char line[0x80];
    char key[0x80];
    s32 v;
    u8* p;
    u8* begin = NULL;
    u8* end = NULL;
    s32 found = 0;
    char* q;

    for (p = src; p - src < size; p += strlen(line) + 1) {
        if (Str_CopyLine(line, 0x7F, p) == NULL) {
            break;
        }
        key[0] = 0;
        q = Str_NextWord(line, key);
        if (strncmp(key, "[BEGIN]", 7) == 0) {
            begin = p;
        } else if (strncmp(key, "[RACEID]", 8) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            if (v == id) {
                found = 1;
            }
        } else if (strncmp(key, "[END]", 5) == 0 && found) {
            end = p;
            break;
        }
    }
    if (begin == NULL) {
        return 0;
    }
    if (end == NULL) {
        return 0;
    }
    *start = begin;
    *len = end - begin;
    return 1;
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B984);

extern char D_8005B984[];

// Parses the race settings from text src: zeroes D_800D6170, finds the section of the current race (gGameState->course)
// and reads from it "[RACEINTS]" and the default density and frequency of traffic and reactive objects
// Розбирає налаштування гонки з тексту src: обнуляє D_800D6170, знаходить розділ поточної гонки (gGameState->course) і
// читає з нього «[RACEINTS]» та типові щільність і частоту транспорту й реактивних об'єктів
void RaceCfg_Parse(u8* src, s32 size) {
    char line[0x80];
    char key[0x80];
    s32 v;
    u8* p;
    u8* start;
    s32 len;
    char* q;

    Mem_Set32(&D_800D6170, 0, 0x28);
    D_800D6170.text = src;
    D_800D6170.textLen = size;
    if ((D_800D6170.unk8 = Cfg_GetNumEntries(src, size)) > 0) {
        Cfg_FindRaceSection(src, size, gGameState->course, &D_800D6170.text, &D_800D6170.textLen);
    }
    start = D_800D6170.text;
    len = D_800D6170.textLen;
    for (p = start; p - start < len; p += strlen(line) + 1) {
        if (Str_CopyLine(line, 0x7F, p) == NULL) {
            break;
        }
        key[0] = 0;
        q = Str_NextWord(line, key);
        if (strncmp(key, D_8005B984, 10) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            D_800D6170.count = v;
        } else if (strncmp(key, "[VEHICLE_DEFAULT_DENSITY]", 25) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            D_800D6170.unkA = v;
        } else if (strncmp(key, "[VEHICLE_DEFAULT_RATE]", 22) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            D_800D6170.unkC = v;
        } else if (strncmp(key, "[REACTIVE_DEFAULT_DENSITY]", 26) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            D_800D6170.unkE = v;
        } else if (strncmp(key, "[REACTIVE_DEFAULT_RATE]", 23) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            D_800D6170.unk10 = v;
        }
    }
}

// Reference to a track section: id, unk4 of the section >> 6 (in the upper 16 bits) and two branches (-1 — none)
// Посилання на ділянку траси: id, unk4 ділянки >> 6 (у старших 16 бітах) і два розгалуження (-1 — немає)
typedef struct {
    s32 id;
    s32 pad4;
    s32 unk8;
    s16 unkC;
    s16 unkE;
} SegRef;

// Fills p by section p->id (if the track is loaded and id is set)
// Заповнює p за ділянкою p->id (якщо траса завантажена і id задано)
void SegRef_Fill(SegRef* p) {
    TrackSeg* e;

    if (D_800D6170.count != -1 && p->id != -1) {
        e = TrackSeg_Get(p->id);
        p->unk8 = (e->len >> 6) << 16;
        p->unkC = -1;
        p->unkE = -1;
        if (TrackJunction_Get(e->prev)) {
            p->unkC = e->prev;
        }
        if (TrackJunction_Get(e->next)) {
            p->unkE = e->next;
        }
    }
}

// Parses race section src (RaceCfg_Parse) and builds the entry block D_800D6170.unk0: "[START]" and "[FINISH]" (id,
// bound << 16, direction, section; "_CHECKER" — three more numbers), "[RMAGIC]" into unk4; after "[RACEINTS]" — one
// line for each of the count sections (0x78 bytes: id, bounds << 12, up to 4 SegRef references and 4 neighbors of each
// of two kinds). Pointer t is first used to lay out the block, then to walk the text
// Розбирає розділ гонки src (RaceCfg_Parse) і будує блок записів D_800D6170.unk0: «[START]» і «[FINISH]» (id, межа <<
// 16, напрям, ділянка; «_CHECKER» — ще три числа), «[RMAGIC]» у unk4; після «[RACEINTS]» — по рядку на кожну з count
// ділянок (0x78 байтів: id, межі << 12, до 4 посилань SegRef і по 4 сусіди двох видів). Покажчик t спершу служить для
// розкладання блоку, потім — для проходу по тексту

void func_8006A0C8(u8* src, s32 size) {
    char line[0x80];
    char key[0x80];
    s32 v;
    s32 seg;
    s32 id;
    s32 sub;
    s32 l1;
    s32 l2;
    s32 inList;
    s32 left;
    u8* start;
    s32 len;
    s32* e;
    s32* blk;
    s32* q;
    s32 first;
    s32 i;
    s32 n;
    char* p;
    u8* t;

    e = NULL;
    first = 1;
    inList = 0;
    left = 0;
    if (src == NULL) {
        return;
    }
    RaceCfg_Parse(src, size);
    start = D_800D6170.text;
    len = D_800D6170.textLen;
    if (D_800D6170.count != -1) {
        n = (D_800D6170.count + 1) * 0x78;
        n += 0x38;
    } else {
        n = 0x1C;
    }
    blk = Mem_Alloc(n, 0);
    D_800D6170.unk0 = blk;
    if (blk == NULL) {
        BREAK_1_7(); // out of memory / немає пам'яті
    }
    t = (u8*)blk;
    D_800D6170.start = (RaceMark*)t;
    t += 0x1C;
    Mem_Set32(blk, -1, 0x1C);
    if (D_800D6170.count != -1) {
        D_800D6170.finish = (RaceMark*)t;
        t += 0x1C;
        Mem_Set32(D_800D6170.finish, -1, 0x1C);
        D_800D6170.ents = (Ent120*)t;
    }
    for (t = start; t - start < len; t += strlen(line) + 1) {
        if (Str_CopyLine(line, 0x7F, t) == NULL) {
            return;
        }
        key[0] = 0;
        p = Str_NextWord(line, key);
        if (strncmp(key, "[START]", 7) == 0) {
            if (!first) {
                return;
            }
            p = Cfg_ReadNumAfter(p, line, '=', &D_800D6170.start->id);
            p = Cfg_ReadNumAfter(p, p, ' ', &v);
            D_800D6170.start->pos = v << 16;
            p = Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.start->dir);
            Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.start->seg);
            e = (s32*)D_800D6170.ents + D_800D6170.count * 30;
            e[1] = -0x1000;
            e[2] = -0x1000;
            e[0] = -1;
            e[3] = 1;
            e[4] = 1;
            e[5] = D_800D6170.start->id;
            e[6] = D_800D6170.start->dir;
            SegRef_Fill((SegRef*)(e + 5));
            for (i = 0; i < 4; i++) {
                if (i > 0) {
                    Mem_Set32(e + 5 + i * 4, 0, 0x10);
                    e[5 + i * 4] = -1;
                }
                e[0x15 + i] = -1;
                e[0x19 + i] = -1;
            }
            id = D_800D6170.start->id;
            *(u16*)(e + 0x1D) = 0xFFFF;
            *(s16*)((u8*)e + 0x76) = 0;
            e[0x15] = id;
            e[0x19] = D_800D6170.start->seg;
            first = 0;
            if (D_800D6170.count == -1) {
                return;
            }
        } else if (strncmp(key, "[FINISH]", 8) == 0) {
            p = Cfg_ReadNumAfter(p, line, '=', &D_800D6170.finish->id);
            p = Cfg_ReadNumAfter(p, p, ' ', &v);
            D_800D6170.finish->pos = v << 16;
            p = Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.finish->dir);
            Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.finish->seg);
        } else if (strncmp(key, "[START_CHECKER]", 15) == 0) {
            p = Cfg_ReadNumAfter(p, line, '=', &D_800D6170.start->chkId);
            p = Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.start->chkPart);
            Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.start->chkFace);
        } else if (strncmp(key, "[FINISH_CHECKER]", 16) == 0) {
            p = Cfg_ReadNumAfter(p, line, '=', &D_800D6170.finish->chkId);
            p = Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.finish->chkPart);
            Cfg_ReadNumAfter(p, p, ' ', &D_800D6170.finish->chkFace);
        } else if (strncmp(key, "[RMAGIC]", 8) == 0) {
            Cfg_ReadNumAfter(p, line, '=', &D_800D6170.unk4);
        } else if (strncmp(key, "[GMAGIC]", 8) == 0) {
            Cfg_ReadNumAfter(p, line, '=', &v);
        } else if (strncmp(key, D_8005B984, 10) == 0) {
            inList = 1;
            left = D_800D6170.count;
            e = (s32*)D_800D6170.ents;
        } else if (inList == 1) {
            Mem_Set32(e, -1, 0x78);
            p = Cfg_ReadNumAfter(p, key, 0, e);
            if (*e != -1) {
                p = Cfg_ReadNumAfter(p, line, ' ', &v);
                e[1] = v << 12;
                p = Cfg_ReadNumAfter(p, p, ' ', &v);
                e[3] = 0;
                e[2] = v << 12;
                for (i = 0; i < 4; i++) {
                    p = Cfg_ReadNumAfter(p, p, ' ', &seg);
                    p = Cfg_ReadNumAfter(p, p, ' ', &sub);
                    if (seg != -1) {
                        *(s32*)((u8*)e + (e[3] << 4) + 0x14) = seg;
                        *(s32*)((u8*)e + (e[3] << 4) + 0x18) = sub;
                        SegRef_Fill(&((SegRef*)(e + 5))[e[3]]);
                        e[3]++;
                    }
                }
                e[4] = 0;
                for (i = 0; i < 4; i++) {
                    p = Cfg_ReadNumAfter(p, p, ' ', &l1);
                    if (l1 != -1) {
                        *(s32*)((u8*)e + (e[4] << 2) + 0x54) = l1;
                        e[4]++;
                    }
                }
                for (i = 0, q = e; i < 4; i++) {
                    p = Cfg_ReadNumAfter(p, p, ' ', &l2);
                    if (l2 != -1) {
                        q[0x19] = l2;
                        q++;
                    }
                }
                *(s16*)(e + 0x1D) = 0;
                *(s16*)((u8*)e + 0x76) = 0;
                e += 30;
                if (--left != 0) {
                    continue;
                }
            }
            inList = 0;
        }
    }
}

void func_8006A7C0(void) {
    s32 i;

    for (i = 0; i < 18; i++) {
        D_800D5DA8[i].id = -1;
        D_800D5DA8[i].slot = -1;
        D_800D5DA8[i].unk8 = 0;
        D_800D5DA8[i].unkC = 0;
    }
}

// Reads "<dir>grfN.txt" (N — player count) into the slot buffer
// Читає «<dir>grfN.txt» (N — кількість гравців) у буфер слотів
s32 Grf_Load(char* dir) {
    char path[0x80];
    s32 err = -1;
    s32 n = 0;
    u8* dst = (u8*)gBlkTbl->unkA38;
    s32 len = gBlkTbl->numSlots << 14;
    s32 fd;

    sprintf(path, "%sgrf%1d.txt", dir, gGameState->numPlayers);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd >= 0) {
        n = File_ReadUnaligned(fd, dst, len, n);
        File_CloseFd(fd);
        err = 0;
    }
    if (err < 0) {
        BREAK_1_7(); // file not read / файл не прочитано
    }
    func_8006A0C8(dst, n);
    func_8006A7C0();
    return 1;
}

void func_8006A8D0(void) {
    if (*(void**)&D_800D6170 != NULL) {
        Mem_Free(*(void**)&D_800D6170);
    }
}

void TrkSlots_ResetA(void) {
    s32 i;

    for (i = 0; i < 6; i++) {
        gTrkSlots[i].id = -1;
        gTrkSlots[i].side = 0;
        gTrkSlots[i].buf[0] = 0;
        gTrkSlots[i].buf[1] = 0;
    }
    D_8005B320 = 0;
    D_8005B31C = -1;
}

// Same as TrkSlots_ResetA
// Те саме, що TrkSlots_ResetA
void TrkSlots_ResetB(void) {
    s32 i;

    for (i = 0; i < 6; i++) {
        gTrkSlots[i].id = -1;
        gTrkSlots[i].side = 0;
        gTrkSlots[i].buf[0] = 0;
        gTrkSlots[i].buf[1] = 0;
    }
    D_8005B320 = 0;
    D_8005B31C = -1;
}

void func_8006A98C(void) {
    D_8005B338[0] = 0;
    D_8005B338[1] = 0;
    TrkSlots_ResetA();
}

void func_8006A9B8(void) {
    TrkSlots_ResetB();
    if (D_8005B338[0] != 0) {
        Mem_Free((void*)D_8005B338[0]);
    }
}

// Map file block: a 4-character tag and the size including the header
// Блок файлу карти: тег із 4 символів і розмір разом із заголовком
typedef struct {
    /* 0x0 */ char tag[4];
    /* 0x4 */ u32 size;
} MapChunk;

// Parses the map file blocks (buf, size bytes): header MAP_ is the IdTables tables, the other blocks (BTT_, BST_, BIT_,
// IPT_, PDT_, GPDT) give them data pointers and entry counts. Returns the tables or NULL
// Розбирає блоки файлу карти (buf, size байтів): заголовок MAP_ — це таблиці IdTables, решта блоків (BTT_, BST_, BIT_,
// IPT_, PDT_, GPDT) дають їм вказівники на дані й кількість записів. Повертає таблиці або NULL
IdTables* Map_ParseBlocks(s32 buf, s32 size) {
    IdTables* t = NULL;
    u8* p = (u8*)buf;
    u8* end = p + size;
    MapChunk* c;
    u32 n;

    for (; p < end; p += c->size) {
        c = (MapChunk*)p;
        n = c->size - 8;
        if (strncmp(p, "MAP_", 4) == 0) {
            t = (IdTables*)(p + 8);
        } else if (strncmp(p, "BTT_", 4) == 0) {
            t->tbl32 = (struct Unk39A08*)(p + 8);
            t->tbl32Count = n / 32;
        } else if (strncmp(p, "BST_", 4) == 0) {
            t->ents = (Ent8*)(p + 8);
            t->count = n / 8;
        } else if (strncmp(p, "BIT_", 4) == 0) {
            t->tbl104 = (struct Ent104*)(p + 8);
            t->base = n / 104;
        } else if (strncmp(p, "IPT_", 4) == 0) {
            t->list = (Ent12*)(p + 8);
            t->listCount = n / 12;
        } else if (strncmp(p, "PDT_", 4) == 0) {
            t->items = (Ent12*)(p + 8);
            t->itemCount = n / 12;
        } else if (strncmp(p, "GPDT", 4) == 0) {
            t->refs = (Ent12*)(p + 8);
            t->refCount = n / 12;
        }
    }
    return t;
}

// Loads "<dir><players>.MAP"; the tail of the string is garbage from the original's rodata
// Завантажує «<dir><гравців>.MAP»; хвіст рядка — сміття з rodata оригіналу
s32 Map_Load(char* dir) {
    char path[0x80];
    s32 size;

    sprintf(path, "%s%d.MAP\0e\004", dir, gGameState->numPlayers);
    if (File_LoadAllocOnDevice(path, gFileDevice, (void**)&D_8005B338[0], &size, 0) < 0) {
        BREAK_1_7(); // file not loaded / файл не завантажено
    }
    gIdTables = Map_ParseBlocks(D_8005B338[0], size);
    return 1;
}

s32 func_8006AC4C(s32 a) {
    Map_Load((char*)a);
    return 1;
}

s32 func_8006AC6C(s32 a) {
    D_8005AD54 = 0;
    Grf_Load((char*)a);
    func_8006A98C();
    return (u8)func_8006AC4C(a) != 0;
}

void func_8006ACB0(s32 a) {
    func_8006A9B8();
}

// Race_InitWorld calls this function without a prototype (implicit declaration): with a prototype (u16 a) before the
// call I does not match
// Race_InitWorld викликає цю функцію без прототипу (неявне оголошення): з прототипом (u16 a) перед викликом I не
// збігається
void func_8006ACD0(u16 a, s32 b, s32 c) {
    D_800CF578[2] = b;
    D_800CF578[0] = a;
    D_800CF578[1] = c;
    func_8003A700(func_80039DFC(0, D_800CF578), (RoutePos*)D_800CF578, (RouteAt*)D_800CF588);
}

void func_8006AD24(void* dst) {
    Mem_Copy32(dst, D_800CF588, 0x20);
}

extern s32 gHazardPairIdx;

// Picks a random pair of hazard kinds from gEnvFile (ENV.EN) (count at +0xCC, pairs from +0xCD) and writes its number
// into gHazardPairIdx; if gHazardPicks has values set (up to two, negative — end), searches cyclically for the first
// pair that contains all of them.
// Returns the first element of the chosen pair, clamped to the range 1..5
// Вибирає випадкову пару видів перешкод з gEnvFile (ENV.EN) (кількість у +0xCC, пари з +0xCD) і записує її номер у
// gHazardPairIdx; якщо в gHazardPicks задано значення (до двох, від'ємне — кінець), по колу шукає першу пару, що
// містить їх усі. Повертає перший елемент вибраної пари, обмежений проміжком 1..5
s32 Hazard_PickPair(void) {
    s32 n;
    s32 i;
    s32 j;
    s32 k;
    s32 m;
    s32 v;

    if (gEnvFile.n == 0) {
        gHazardPairIdx = 0;
    } else {
        gHazardPairIdx = Rand_Next() % gEnvFile.n;
    }
    if (gHazardPicks[0].kind >= 0) {
        for (i = 0; i < 2; i++) {
            if (gHazardPicks[i].kind < 0) {
                break;
            }
        }
        n = i;
        k = gHazardPairIdx + 1;
        if (k == gEnvFile.n) {
            k = 0;
        }
        if (k != gHazardPairIdx) {
            do {
                m = 0;
                for (i = 0; i < n; i++) {
                    for (j = 0; j < 2; j++) {
                        if (gHazardPicks[i].kind == gEnvFile.pair[k][j]) {
                            m++;
                            break;
                        }
                    }
                }
                if (m == n) {
                    gHazardPairIdx = k;
                    break;
                }
                k = k + 1 == gEnvFile.n ? 0 : k + 1;
            } while (k != gHazardPairIdx);
        }
    }
    v = gEnvFile.pair[gHazardPairIdx][0];
    return v + (((v - 1) >> 31) & (1 - v)) + (((5 - v) >> 31) & (5 - v));
}

#ifdef NON_MATCHING
// Hazard_SetupStarts (I): ~260 instructions — the structure matches, but the original keeps more values on the stack
// (frame 0x70 vs 0x68: n, &nvar[k], k*16, &ids, t1) and allocates s-registers differently; permuter (900 s) — 3320 →
// 1775
// MapPoint (struct below): given point D_8006EB10 (0x10 bytes)
// Checked against asm 2026-12-14: logic matches.
// Hazard_SetupStarts (I): ~260 інструкцій — структура збігається, але оригінал тримає на стеку більше значень (кадр
// 0x70 проти 0x68: n, &nvar[k], k*16, &ids, t1) і інакше розподіляє s-регістри; permuter (900 с) — 3320 → 1775
// MapPoint (структура нижче): задана точка D_8006EB10 (0x10 байтів)
// Звірено з asm 2026-12-14: логіка збігається.
typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ s32 lo;
    /* 0x8 */ s32 hi;
    /* 0xC */ s16 var;
    /* 0xE */ s16 rad; // start radius (< 0 — take pos) / радіус старту (< 0 — узяти pos)
} MapPoint;
extern s32 D_8005B260;
extern s32 D_8005B2AC;
void Hazard_SetupStarts(void) {
    s32 ids[6];
    MapPick* e;
    MapStart* s;
    MapPoint* t;
    s32 i;
    s32 j;
    s32 k;
    s32 v;
    s32 n;
    s32 neg;
    s32 p;
    s32 m;
    s32 pos;

    for (i = 0; i < 2; i++) {
        if (gHazardPicks[i].kind < 0) {
            break;
        }
    }
    if (i < 2) {
        gHazardPicks[i].kind = 9;
        gHazardPicks[i].var = -100;
        gHazardPicks[i].pos = 0;
    }
    D_8005B260 = 0;
    gHazardStarts = Mem_Alloc(0x30, 0);
    D_8005B2AC = 0;
    for (p = 0; p < 2; p++) {
        k = gEnvFile.pair[gHazardPairIdx][p];
        if ((u32)k >= 6) {
            break;
        }
        neg = 0;
        pos = 0;
        v = -1;
        for (i = 0, e = gHazardPicks; i < 2; i++, e++) {
            if (e->kind < 0) {
                break;
            }
            if (e->kind == k) {
                neg = e->var < 0;
                v = ABS(e->var);
                pos = e->pos;
                break;
            }
        }
        if (neg) {
            if (v < 6) {
                ids[D_8005B260] = v;
                gHazardPicks[i].var = D_8005B260;
                D_8005B260++;
            }
            continue;
        }
        n = *(s32*)D_8006B8B4;
        for (m = 0; m < n; m++) {
            s = &gHazardStarts[D_8005B2AC];
            if (*(s32*)D_8006B8B4 != 0) {
                t = &((MapPoint*)D_8006EB10)[m];
            } else {
                t = NULL;
            }
            if (k == 0) {
                s->kind = 9;
            } else {
                s->kind = 0;
            }
            s->active = 1;
            s->rad = (t != NULL && t->rad >= 0) ? t->rad : pos;
            if (t != NULL) {
                s->key = t->key;
                s->pos = ((t->lo >> 16) + Rand_Next() % ((t->hi - t->lo) >> 16)) << 16;
            } else {
                s->key = gPlayer1Racer->route.key;
                s->pos = gPlayer1Racer->route.pos;
            }
            i = gEnvFile.nvar[k];
            if (t != NULL && t->var >= 0) {
                v = t->var;
            }
            if (v < 0 || v >= i) {
                v = Rand_Next() % i;
            }
            for (j = 0; j < 3; j++) {
                if (gEnvFile.var[k][v][j] < 0) {
                    s->slot[j] = -1;
                    break;
                }
                s->slot[j] = D_8005B260;
                ids[D_8005B260++] = gEnvFile.var[k][v][j];
            }
            D_8005B2AC++;
        }
    }
    gHazardPathBuf = Mem_Alloc(0x750, 0);
    for (i = 0; i < D_8005B260; i++) {
        if (ids[i] < 40) {
            Mem_Copy32(&gHazardPathBuf[i], &gEnvFile.path[ids[i]], sizeof(Path138));
        } else {
            gHazardPathBuf[i].unk0 = -1;
        }
    }
    for (; i < 6; i++) {
        gHazardPathBuf[i].unk0 = 0;
    }
    gHazardsActive = 0;
    gHazardObjs = Mem_Alloc(0x348, 0);
    D_8005B250 = Mem_Alloc(0x48, 0);
    for (i = 2; i >= 0; i--) {
        gHazardObjs[i].id = 0;
    }
}
#else
INCLUDE_ASM("asm/ovl_i/nonmatchings/ovl_i", Hazard_SetupStarts);
#endif

void func_8006B3FC(void) {
    if (gHazardStarts != NULL) {
        Mem_Free(gHazardStarts);
        gHazardStarts = NULL;
    }
    if (gHazardPathBuf != NULL) {
        Mem_Free(gHazardPathBuf);
        gHazardPathBuf = NULL;
    }
    if (gHazardObjs != NULL) {
        Mem_Free(gHazardObjs);
        gHazardObjs = NULL;
    }
    if (D_8005B250 != NULL) {
        Mem_Free(D_8005B250);
        D_8005B250 = NULL;
    }
    gHazardsActive = 0;
}
