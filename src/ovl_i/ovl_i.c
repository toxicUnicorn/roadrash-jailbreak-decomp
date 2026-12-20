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

// Frees the two buffers of animation set p and the entry itself
// Звільняє два буфери набору анімацій p і сам запис
void DmPool_FreeEntry(u8* p) {
    if (p[1] & 1) {
        Mem_Free(*(void* P32*)(p + 8));
        Mem_Free(*(void* P32*)(p + 4));
        p[1] = 0;
        *(s16*)(p + 2) = 0;
        *(s32*)(p + 4) = 0;
        p[0] = 0;
    }
}

// Registers a model from an animation file under the next number
// Реєструє модель із файлу анімацій під наступним номером
s32 AnimModel_Register(u8* p) {
    u8 i;

    ModelHdr_RelocData(p);
    i = gAnimModelCount;
    p[0xE] = i;
    gAnimModelList[i] = p;
    gAnimModelCount++;
    return 0;
}

// Converts the offset in field 0x14 into a pointer from the start of p (0 — NULL)
// Зміщення в полі 0x14 перетворює на вказівник від початку p (0 — NULL)
void ModelHdr_RelocData(u8* p) {
    *(u8* P32*)(p + 0x14) = *(s32*)(p + 0x14) != 0 ? p + *(s32*)(p + 0x14) : NULL;
}

typedef struct {
    /* 0x0 */ u8 unk0;
    /* 0x1 */ u8 flags;
    /* 0x2 */ u16 count;
    /* 0x4 */ u8* P32* P32 list;
    /* 0x8 */ u8* P32 buf;
} DmHdr;

// Walks the "tag, length" chunks in buf, registers each "DMD3" (AnimModel_Register) in gAnimModelList and copies this
// list into hdr (count, list in a new memory block), marks hdr as used (flags | 1, freed by DmPool_FreeEntry) and
// returns 0
// Обходить фрагменти «тег, довжина» в buf, реєструє кожен «DMD3» (AnimModel_Register) у gAnimModelList і копіює цей
// список у hdr (count, list у новому блоці пам'яті), позначає hdr зайнятим (flags | 1, звільняє DmPool_FreeEntry) і
// повертає 0
s32 Dmd_ParseChunks(DmHdr* hdr, u8* buf, u32 size) {
    u8* p;
    s32 i;

    gAnimModelCount = 0;
    for (p = buf; (u32)(p - buf) < size;) {
        s32 len = *(s32*)(p + 4);

        if (*(s32*)(p) == 0x33444D44) {
            if (AnimModel_Register(p) == -1) {
                return -1;
            }
        }
        p += len;
    }
    hdr->flags |= 1;
    hdr->buf = buf;
    if (gAnimModelCount > 0) {
        hdr->count = gAnimModelCount;
        hdr->list = Mem_Alloc(gAnimModelCount * 4, 0);
        for (i = 0; i < hdr->count; i++) {
            hdr->list[i] = gAnimModelList[i];
        }
    } else {
        hdr->count = 0;
        hdr->list = NULL;
    }
    return 0;
}

// Frees set a and reduces the number of sets
// Звільняє набір a і зменшує кількість наборів
s32 DmPool_Remove(u8* p, s32 a) {
    DmPool_FreeEntry((u8*)(u32)a);
    *(s32*)(p + 0x14) -= 1;
    return 0;
}

// Pool of DMD headers: items — an array of cap entries, used — how many of them are occupied
// Пул заголовків DMD: items — масив із cap записів, used — скільки з них зайнято
typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ DmHdr* P32 items;
    /* 0x14 */ s32 used;
    /* 0x18 */ s32 cap;
} DmPool;

// Takes the first free header of the pool, loads file name and parses its DMD3 chunks into this header
// Займає перший вільний заголовок пулу, завантажує файл name і розбирає його фрагменти DMD3 у цей заголовок
DmHdr* DmPool_Load(DmPool* pool, char* name) {
    DmHdr* h = NULL;
    s32 i;
    u8* P32 buf; // written as a 32-bit pointer / записується як 32-бітний покажчик
    s32 size;

    for (i = 0; i < pool->cap; i++) {
        if (!(pool->items[i].flags & 1)) {
            h = &pool->items[i];
            pool->used++;
            break;
        }
    }
    buf = NULL;
    File_LoadAllocOnDevice(name, gFileDevice, (void* P32*)&buf, &size, 0);
    Dmd_ParseChunks(h, buf, size);
    return h;
}

// Remembers v as the first model set of range i, if there is none yet
// Запам'ятовує v як перший набір моделей діапазону i, якщо його ще немає
void ModelRange_SetFirst(s32 i, s32 v) {
    if (gModelRanges[i][1] == -1) {
        gModelRanges[i][1] = v;
    }
}

// PKTC block entry: group k (index into gModelRanges) and a pair of values
// Запис блоку PKTC: група k (індекс у gModelRanges) і пара значень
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
        ((PktcPair*)((E560*)gModelRanges)[e[i].k].unk4)[i].a = e[i].a;
        ((PktcPair*)((E560*)gModelRanges)[e[i].k].unk4)[i].b = e[i].b;
        ((E560*)gModelRanges)[e[i].k].unk0++;
    }
}

// Empties the model sets and their ranges
// Спорожнює набори моделей та їхні діапазони
void ModelSets_Init(void) {
    u8* p = gModelSetCounts;
    s32 i;

    IdMaps_Init();
    for (i = 0; i < 7; i++) {
        ((E560*)gModelRanges)[i].unk2 = -1;
        ((E560*)gModelRanges)[i].unk0 = 0;
        ((E560*)gModelRanges)[i].unk4 = p;
        p += D_8006B49C[i] * 4;
    }
    Mem_Set32(gModelSets, 0, sizeof(gModelSets));
}

// Frees all model sets
// Звільняє всі набори моделей
void ModelSets_FreeAll(void) {
    s32 i;

    for (i = 0; i < 50; i++) {
        if (gModelSets[i].id != 0) {
            ModelSet_Free(i);
        }
    }
    Mem_Set32(gModelSets, 0, sizeof(gModelSets));
}

// Frees model set i
// Звільняє набір моделей i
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

// Number of the set with id, -1 — none
// Номер набору з id, -1 — немає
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

// Finds the palette variant for set i by the key of its first model
// Знаходить варіант палітри для набору i за ключем його першої моделі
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

// Loads a «LECT» texture file; -1 — it could not be read
// Завантажує файл текстур «LECT»; -1 — його не вдалося прочитати
s32 ModelVar_LoadFile(char* name) {
    void* P32 buf = NULL;
    s32 size;

    if (File_LoadAllocOnDevice(name, gFileDevice, &buf, &size, 0) < 0) {
        return -1;
    }
    if (*(s32*)(buf) == 0x5443454C) {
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
    u8* buf = gBlkTbl->bufs;
    s32 cnt;
    s32 i;

    if (File_ReadFileDeviceToBuf(name, gFileDevice, buf, size) < 0) {
        return -1;
    }
    if (*(s32*)(buf) == 0x5443454C) {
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
    ModelRange_SetFirst((gModelSets[i].entries->def->info & 0x78) >> 3, i);
    IdMap_SetIfFree((gModelSets[i].entries->def->info & 0x78) >> 3, cnt, i);
    return i;
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", D_8005B5E8);

extern char gExtGeo[];
extern char gExtTex[];
extern char gFmtFileExt[];
extern char gExtMro[];
extern char gPathTraffic[];
extern char* P32 gBikeModelNames[];
s32 Models_Load(char* a, char* b);
u8* RiderModel_Name(s32 k, s32 i);

// Loads the model set for difficulty a (gBikeModelNames[a], a ≤ 2; in mode 0x2C — 3 or 4 by unk48[0]), then the player
// models from unk48 in 6–8 or 15–17 that are not yet loaded (ModelSet_Find(k + 100)). Returns the error code of
// Models_Load, otherwise 0 (the result of ModelFile_Read is discarded). For the match: ret from else, n before p
// Завантажує набір моделей для складності a (gBikeModelNames[a], a ≤ 2; у режимі 0x2C — 3 чи 4 за unk48[0]), потім
// моделі гравців з unk48 у 6–8 або 15–17, яких ще немає (ModelSet_Find(k + 100)). Повертає код помилки Models_Load,
// інакше 0 (результат ModelFile_Read відкидається). Для збігу: ret з else, n перед p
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
        a = gGameState->playerBike[0] < 9 ? 3 : 4;
    }
    sprintf(geo, "%s%s%s", gPathTraffic, (char*)gBikeModelNames[a], gExtGeo);
    sprintf(tex, "%s%s%s", gPathTraffic, (char*)gBikeModelNames[a], gExtTex);
    r = Models_Load(geo, tex);
    if (r != 0) {
        return r;
    }
    for (i = 0; i < n; i++) {
        k = gGameState->playerBike[i];
        if ((u32)(k - 6) < 3 || (u32)(k - 15) < 3) {
            if (ModelSet_Find(k + 100) == -1) {
                sprintf(p, gFmtFileExt, gPathModels, RiderModel_Name(0, gGameState->playerBike[i]), gExtMro);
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

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gExtGeo);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gExtTex);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gFmtFileExt);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gExtMro);

extern char gExtGeo[];
extern char gPathTraffic[];
extern char* P32 gPlayerCountSuffix[];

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
        sprintf(buf, "%s%s", gPathTraffic, "ped01a.geo");
        ok = Models_Load(buf, 0) == 0;
    }
    if ((*(s32*)&gGameState->raceMode & 0x18) == 8 && gGameState->raceMode != 0x2C) {
        sprintf(buf, "%s%s", gPathTraffic, "carSC.geo");
        sprintf(buf2, "%s%s", gPathTraffic, "carSC.tex");
        Models_Load(buf, buf2);
        return ok;
    }
    sprintf(buf, "%s%s%s%s%s", gPathTraffic, "car", num, (char*)gPlayerCountSuffix[np - 1], gExtGeo);
    if (Models_Load(buf, 0) == 0) {
        ok++;
    }
    return ok;
}

extern char gExtTex[];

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
    sprintf(geo, fmt, gPathTraffic, hz, num, gExtGeo);
    sprintf(tex, fmt, gPathTraffic, hz, num, gExtTex);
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

        switch (*(u32*)(p)) {
        case 0x504B5443:
            Pktc_Parse(p);
            break;
        case 0x5443454C:
            ModelVar_LoadTim(p);
            break;
        case 0x50424E4B:
            ResTex_Upload(p);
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
    u8* P32 buf; // written as a 32-bit pointer / записується як 32-бітний покажчик
    s32 size;
    s32 cnt;
    u8* p;
    s32 n;
    s32 i;
    s32 first;

    if (res != NULL) {
        if (File_LoadAllocOnDevice(res, gFileDevice, (void* P32*)&buf, &size, 0) < 0) {
            return -1;
        }
        Res_ParseChunks(buf, size);
        Mem_Free(buf);
    }
    if (mdl != NULL) {
        if (File_LoadAllocOnDevice(mdl, gFileDevice, (void* P32*)&buf, &size, 0) < 0) {
            return -1;
        }
        first = 1;
        for (p = buf; p - buf < size; p += n) {
            n = *(s32*)(p + 4);
            if (*(s32*)(p) == 0x33444D52) {
                i = Model_Register(&cnt, p, n, first);
                if (i < 0) {
                    Mem_Free(buf);
                    return -1;
                }
                ModelSet_InitVar(i);
                ModelRange_SetFirst((gModelSets[i].entries->def->info & 0x78) >> 3, i);
                IdMap_SetIfFree((gModelSets[i].entries->def->info & 0x78) >> 3, cnt, i);
                first = 0;
            }
        }
    }
    return 0;
}

// Takes a free set for id with p[0xC] variants; -1 — none
// Бере вільний набір для id з p[0xC] варіантами; -1 — вільних немає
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

// Adds description e as variant k of set id and turns its offsets into addresses
// Додає опис e як варіант k набору id і перетворює його зміщення на адреси
s32 ModelSet_AddDef(s32 id, ModelDef* e, s32 k) {
    s32 i;

    for (i = 0; i < 50; i++) {
        if (gModelSets[i].id == id) {
            gModelSets[i].entries[k].parts = Mem_Alloc(e->numBones << 2, 0);
            gModelSets[i].entries[k].def = e;
            e->unk20 = (u8*)e + (s32)e->unk20;
            e->groups = (u32*)((u8*)e + (s32)e->groups);
            if (e->normals != NULL) {
                e->normals = (u8*)e + (s32)e->normals;
            } else {
                e->normals = NULL;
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

// Adds part e to variant k of set id; after the last one the set is ready
// Додає частину e до варіанта k набору id; після останньої набір готовий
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
    *(u8* P32*)(p + 0x14) = *(s32*)(p + 0x14) != 0 ? p + *(s32*)(p + 0x14) : NULL;
}

// Sets the point of variant j of set a; -1 — there is no such set
// Задає точку варіанта j набору a; -1 — такого набору немає
s32 ModelSet_SetPoint(s32 a, s32 v, s32 j) {
    s32 k = ModelSet_Find(a);

    if (k != -1) {
        gModelSets[k].entries[j].point = (ModelPoint*)(u32)v;
        return 0;
    }
    return -1;
}

extern u8 gCamPool[];

// Sets camera i on buffer gCamPool (and camera 1 every time on gCamPool + 0x80): default parameters (0x4 = 0xED),
// identity view matrix, zero offset; then Gte_SetScreenDist(0xED) and Gte_SetCenter(0x180, 0xF0) for a 384×240 screen
// Ставить камеру i на буфер gCamPool (а камеру 1 щоразу на gCamPool + 0x80): типові параметри (0x4 = 0xED),
// одинична матриця view, нульовий зсув; далі Gte_SetScreenDist(0xED) і Gte_SetCenter(0x180, 0xF0) для екрана 384×240
void Cam_InitDefault(s32 i) {
    gCams[i] = (Cam*)gCamPool;
    gCams[1] = (Cam*)(gCamPool + 0x80);
    *(s32*)((u8*)gCams[i] + 0x0) = 0;
    gCams[i]->projH = 0xED;
    *(s32*)((u8*)gCams[i] + 0x8) = 0x28;
    *(s32*)((u8*)gCams[i] + 0xC) = 0x7FFF;
    *(s32*)((u8*)gCams[i] + 0x2C) = *(s32*)((u8*)gCams[i] + 0x30) = *(s32*)((u8*)gCams[i] + 0x34) = 0x40;
    gCams[i]->view.m[0][1] = 0;
    gCams[i]->view.m[0][2] = 0;
    gCams[i]->view.m[1][0] = 0;
    gCams[i]->view.m[1][2] = 0;
    gCams[i]->view.m[2][0] = 0;
    gCams[i]->view.m[2][1] = 0;
    gCams[i]->view.m[0][0] = 0x1000;
    gCams[i]->view.m[1][1] = 0x1000;
    gCams[i]->view.m[2][2] = 0x1000;
    gCams[i]->view.t[0] = 0;
    gCams[i]->view.t[1] = 0;
    gCams[i]->view.t[2] = 0;
    Gte_SetScreenDist(gCams[i]->projH);
    Gte_SetCenter(0x180, 0xF0);
}

// Empty in the original
// В оригіналі порожня
void RaceFree_Stub1(void) {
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

// Empties the pool of animation sets (10 entries)
// Спорожнює пул наборів анімацій (10 записів)
void DmPool_Init(u8* p) {
    s32 i;

    *(s32*)(p + 0x18) = 10;
    *(s32*)(p + 0x0) = 0;
    *(s32*)(p + 0x4) = 0;
    *(s32*)(p + 0xC) = 0;
    *(s32*)(p + 0x8) = 0;
    *(u8* P32*)(p + 0x10) = gDmPoolMem;
    *(s32*)(p + 0x14) = 0;
    for (i = 0; i < *(s32*)(p + 0x18); i++) {
        u8* e = *(u8* P32*)(p + 0x10) + i * 12;

        e[1] = 0;
        *(s16*)(e + 2) = 0;
        *(s32*)(e + 4) = 0;
        e[0] = 0;
    }
}

// Allocates n model instances with their event lists
// Виділяє n екземплярів моделей зі списками подій
void InstPool_Init(InstPool* p, s32 n) {
    s32 i;

    p->items = Mem_Alloc(n * 0x83C, 0);
    *(u8* P32*)((u8*)p + 4) = Mem_Alloc(n * 60, 0);
    p->capacity = n;
    p->count = 0;
    for (i = 0; i < p->capacity; i++) {
        ModelInst* e = (ModelInst*)((u8*)p->items + i * 0x83C);
        u8* q = *(u8* P32*)((u8*)p + 4) + i * 60;

        e->flags = 0;
        q[1] = 5;
        e->events = q;
        *(s32*)((u8*)e + 8) = 5;
        e->unk6E0 = -1;
        *(s32*)((u8*)e + 0x6DC) = 0;
        *(s32*)((u8*)e + 0x2C) = 0;
    }
}

// Instance pool o (gInstPool): frees buffers o+0 and o+4 and calls DmPool_Remove for entries o+0x10 (12 bytes each)
// with bit 0 in +1
// Пул екземплярів o (gInstPool): звільняє буфери o+0 і o+4 і викликає DmPool_Remove для записів o+0x10 (по 12 байтів) з
// бітом 0 у +1
void InstPool_Free(InstPool* o) {
    s32 i;

    for (i = 0; i < o->capacity; i++) {
    }
    Mem_Free((void*)o->items);
    Mem_Free(*(void* P32*)((u8*)o + 4));
    o->items = NULL;
    *(void* P32*)((u8*)o + 4) = NULL;
    for (i = 0; i < *(s32*)((u8*)o + 0x18); i++) {
        u8* e = *(u8* P32*)((u8*)o + 0x10) + i * 12;

        if (e[1] & 1) {
            DmPool_Remove((u8*)o, (s32)e);
        }
    }
}

// Empty in the original
// В оригіналі порожня
void RaceInit_Stub(void) {
}

// Allocates one buffer for all blocks (0x4000 bytes each), once
// Виділяє один раз спільний буфер для всіх блоків (по 0x4000 байтів)
void Blk_AllocBufs(void) {
    if (gBlkTbl->bufsReady == 0) {
        gBlkTbl->bufsReady = 1;
        gBlkTbl->bufs = (s32)Mem_Alloc(gBlkTbl->numSlots << 14, 0);
    }
}

// Resets all numSlots slots of gBlkTbl: slot i gets the i-th 16 KB block of buffer bufs
// Скидає всі numSlots слотів gBlkTbl: слот i дістає i-й блок на 16 КБ із буфера bufs
void Blk_ResetAll(void) {
    BlkSlot* e = gBlkTbl->ent;
    u8* base = (u8*)gBlkTbl->bufs;
    s32 i;

    for (i = 0; i < gBlkTbl->numSlots; i++, e++) {
        e->flags = 0;
        e->base = base;
        base += 0x4000;
        e->idx = i;
        e->buf = NULL;
        e->src = NULL;
        e->ranges = NULL;
        e->arg = 0;
    }
}

// Empties the queue of ready blocks
// Спорожнює чергу готових блоків
void Blk_QueueClear(void) {
    gBlkTbl->qRead = 0;
    gBlkTbl->qWrite = 0;
    gBlkTbl->qCount = 0;
}

// Allocation of the 32 gBlkTbl slots: one player — 0..0x1D for itself and 0x1E..0x1F shared (2 spare), two — 16 each;
// then resets the counters, Blk_AllocBufs, Blk_ResetAll and Blk_QueueClear
// Розподіл 32 слотів gBlkTbl: один гравець — 0..0x1D собі й 0x1E..0x1F спільні (2 у запасі), двоє — по 16 кожному; далі
// скидає лічильники, Blk_AllocBufs, Blk_ResetAll і Blk_QueueClear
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
    gBlkTbl->numReady = 0;
    gBlkTbl->numReading = 0;
    gBlkTbl->cnt3 = 0;
    gBlkTbl->numFree = gBlkTbl->numSlots;
    gBlkTbl->numInUse = 0;
    gBlkTbl->numKind10 = 0;
    gBlkTbl->nPassed = 0;
    gBlkTbl->nCur = 0;
    gBlkTbl->nAhead = 0;
    gBlkTbl->numKind8 = 0;
    Blk_AllocBufs();
    Blk_ResetAll();
    Blk_QueueClear();
}

// Allocates the streaming blocks
// Виділяє блоки для потокового читання
void Blk_Init(void) {
    Blk_Distribute();
}

// Frees the buffer of the blocks
// Звільняє буфер блоків
void Blk_FreeBufs(void) {
    if (gBlkTbl->bufs != 0) {
        Mem_Free((void*)gBlkTbl->bufs);
    }
    gBlkTbl->bufsReady = 0;
}

// Allocates one buffer for n entries and splits it into three tables: 16, 4 and 1 byte per entry. Returns the buffer
// (no caller uses it; the original keeps it in v0 up to the return).
// Виділяє один буфер на n записів і ділить його на три таблиці: по 16, 4 і 1 байту на запис. Повертає буфер
// (жоден виклик його не бере; оригінал тримає його у v0 до виходу).
u8* VertTbl_Alloc(s32 n) {
    u8* p;

    p = Mem_Alloc(n * 16 + n * 4 + n, 0);
    gVertCam = p;
    gVertSxy = (Point16*)(p + n * 16);
    gVertClip = (u8*)gVertSxy + n * 4;
    return p;
}

// Frees p
// Звільняє p
void VertTbl_FreeBuf(void* p) {
    Mem_Free(p);
}

// Empties the lists of visible objects and of object nodes
// Спорожнює списки видимих об'єктів і вузлів об'єктів
void ObjDraw_Init(void) {
    gVisibleList = 0;
    ObjDraw_InitStub();
    TrackObj_ListInit();
}

// Empty in the original
// В оригіналі порожня
void RaceFree_Stub2(void) {
}

// Frees the entries of pool p
// Звільняє записи пулу p
void ObjPool_FreeEntries(Racer* p) {
    Mem_Free((void*)p->bones);
}

extern s32 gNumPtxDraw[];
extern s32 gPtxCount;
extern s16 gStubClut;
extern s32 gNumVram0Slots;
extern s32 gNumVram1Slots;

// Resets slots gPtxSlots, ids in gPtxDrawIds, texture cache gTexCache and tables gVram0Slots/gVram1Slots (texture page
// from gVramLayout) for n players; gNumVram0Slots = 3 for one player, 2 for two.
// The inner loop of the first block uses a separate counter k (with a shared j the slot pointer and the counter swap
// registers); e = &gTexCache[i] in the loop over i — then &e->unk18 is computed from e, without a separate induction
// variable.
// Скидає слоти gPtxSlots, id у gPtxDrawIds, кеш текстур gTexCache і таблиці gVram0Slots/gVram1Slots (сторінка текстури
// з gVramLayout) для n гравців; gNumVram0Slots = 3 для одного гравця, 2 — для двох.
// Внутрішній цикл першого блоку — на окремому лічильнику k (зі спільним j покажчик слота й лічильник міняються
// регістрами); e = &gTexCache[i] у циклі за i — тоді &e->unk18 рахується від e, без окремої індукційної змінної.
void Ptx_ResetAll(s32 n) {
    s32 i;
    s32 j;
    s32 k;
    TexCacheEnt* e;

#ifdef PC_PORT
    Port_RoadReset();
#endif
    for (i = 0; i < 24; i++) {
        gPtxSlots[i].id = -1;
        for (k = 0; k < 2; k++) {
            gPtxSlots[i].tex0[k] = NULL;
            gPtxSlots[i].tex1[k] = NULL;
            gPtxSlots[i].texKeys0[k] = -1;
            gPtxSlots[i].texKeys1[k] = -1;
        }
        gPtxSlots[i].key = -1;
        gPtxSlots[i].flags = 0;
        gPtxSlots[i].ranges = 0;
        gPtxSlots[i].partFlags = 0;
    }
    for (i = 0; i < 12; i++) {
        for (j = 0; j < n; j++) {
            gPtxDrawIds[j].ids[i] = -1;
        }
    }
    gNumPtxDraw[j] = 0;
    for (i = 0; i < 48; i++) {
        e = &gTexCache[i];
        e->id = -1;
        e->buf = NULL;
        e->buf2 = NULL;
        e->vramSlot = -1;
        e->block = -1;
        Mem_Set32(e->ranges, -1, 0x18);
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < n; j++) {
            ((VramSlot*)gVram0Slots[j])[i].key = -1;
            ((VramSlot*)gVram0Slots[j])[i].val =
                ((((gVramLayout[n - 1].slot[j].page & 0xF) << 6) + ((i & 0xF) << 6)) & 0x3FF) >> 6;
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < n; j++) {
            ((VramSlot*)gVram1Slots[j])[i].key = -1;
            ((VramSlot*)gVram1Slots[j])[i].val =
                ((((gVramLayout[n - 1].slot[j + 2].page & 0xF) << 6) + (((i >> 1) & 0xF) << 6)) & 0x3FF) >> 6;
        }
    }
    gPtxCount = 0;
    gStubClut = 0x7800;
    gNumVram0Slots = n == 1 ? 3 : 2;
    gNumVram1Slots = 4;
}

// Prepares the road renderer: vertex tables, sections, noise texture
// Готує малювання дороги: таблиці вершин, секції, текстуру шуму
void Ptx_Init(void) {
    VertTbl_Alloc(0x4B0);
    Ptx_ResetAll(gGameState->numPlayers);
    NoiseTex_Generate(gGameState->numPlayers);
}

// Frees the vertex tables
// Звільняє таблиці вершин
void VertTbl_Free(void) {
    VertTbl_FreeBuf(gVertCam);
    gVertCam = NULL;
    gVertSxy = NULL;
    gVertClip = NULL;
}

// Empty in the original
// В оригіналі порожня
void ObjDraw_Stub(s32 a) {
}

// Only calls the empty ObjDraw_Stub
// Лише викликає порожню ObjDraw_Stub
void ObjDraw_InitStub(void) {
    ObjDraw_Stub(0);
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
        gTrackObjNodes[i].state = 0;
        gTrackObjNodes[i].next = -1;
    }
    gObjNodeFrame = 0;
}

// Resets the palette variants and loads the object textures
// Скидає варіанти палітр і завантажує текстури об'єктів
void ModelVar_LoadAll(void) {
    ModelVars_Reset(gGameState->numPlayers);
    ObjTex_Load(gGameState->numPlayers);
}

// Empty in the original
// В оригіналі порожня
void RaceFree_Stub3(void) {
}

// Uploads the picture of a resource chunk to VRAM and stores its number in gPlayerPalSlot
// Вивантажує картинку з блока ресурсу у VRAM і зберігає її номер у gPlayerPalSlot
s32 ResTex_Upload(u8* p) {
    Rect16 r[3]; // stack frame 0x30: the local buffer is larger than one Rect16, the rest is unused / кадр стеку 0x30: локальний буфер більший за один Rect16, решта не використовується
    u8* e;
    u8* t = (u8*)gTexLayouts;

    r[0].w = *(u16*)(p + 0xC);
    r[0].h = *(u16*)(p + 0xE);
    e = &t[(gGameState->numPlayers - 1) * 0xB0];
    r[0].x = *(u16*)(e + 0x70) + 0x280;
    r[0].y = 0x200 - r[0].h;
    LoadImage(&r[0], (u32*)(p + 0x14));
    gPlayerPalSlot[0] = *(s16*)(p + 8);
    return 0;
}

extern ModelVarTbl gModelVarTbl;

// Uploads 128×1 pixels of data to VRAM into slot n (x — from entry gTexLayouts for the current player count,
// y = 0x1FF - n / 3); n == -1 — the next slot from gModelVarTbl.cnt[4]. Returns n
// Вивантажує 128×1 пікселів data у VRAM у слот n (x — за записом gTexLayouts для поточної кількості гравців,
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
    t = (u8*)gTexLayouts;
    e = &t[(gGameState->numPlayers - 1) * 0xB0];
    r.x = *(u16*)(e + 0x70) + (n % e[0x74]) * e[0x76] + 0x280;
    r.y = 0x1FF - n / 3;
    LoadImage(&r, data);
    return n;
}

typedef struct {
    /* 0x00 */ u8 pad0[0xA];
    /* 0x0A */ s8 unkA;
    /* 0x0B */ u8 padB[0x24 - 0xB];
} Sel24;

// Render: palettes (CLUT) in VRAM. For each player by gGameState->playerBike[i] (0–8 → kind 0, 9–17 → kind 1, otherwise
// 2) uploads to VRAM (VramRow_Upload, slots from gPlayerPalSlot[0]) three rows of 0x100 bytes of data p + 0x14 chosen
// by color c, and writes entry gPlayerPals[i] = {kind, c, 3, first slot}; at the end — three shared rows from p +
// 0x1214 into slots 0x2B–0x2D. Returns 0.
// Рендер: палітри (CLUT) у VRAM. Для кожного гравця за gGameState->playerBike[i] (0–8 → вид 0, 9–17 → вид 1, інакше 2)
// вивантажує в VRAM (VramRow_Upload, слоти з gPlayerPalSlot[0]) три рядки по 0x100 байтів даних p + 0x14, обраних за
// кольором c, і пише запис gPlayerPals[i] = {вид, c, 3, перший слот}; наприкінці — три спільні рядки з p + 0x1214 у
// слоти 0x2B–0x2D. Повертає 0.
s32 PlayerPal_UploadRows(u8* p) {
    s32 n = gPlayerPalSlot[0];
    u8* data;
    u8* q;
    s32 i;
    s32 j;
    s32 k;
    s32 t;
    u8 kind;
    s32 c;
    s32 m;
    s32 row;

    gPlayerPals[1][3] = 0xFF;
    gPlayerPals[0][3] = 0xFF;
    data = p + 0x14;
    for (i = 0; i < gGameState->numPlayers; i++) {
        k = gGameState->playerBike[i];
        kind = 0;
        if (k >= 9) {
            kind = (u32)(k - 9) < 9 ? 1 : 2;
        }
        t = gPlayerPals[i][0] = kind;
        if (t != 2) {
            c = gGameState->numPlayers == 2 ? i : ((Sel24*)gPlayerRecs)[i].unkA;
            m = 3;
            row = c * 6;
            if (t == 1) {
                q = data + ((row + m) << 8);
            } else {
                q = data + (row << 8);
            }
            for (j = 0; j < m; j++) {
                VramRow_Upload((u32*)q, n);
                n++;
                q += 0x100;
            }
            gPlayerPals[i][0] = t;
            gPlayerPals[i][1] = c;
            gPlayerPals[i][2] = m;
            gPlayerPals[i][3] = n - m;
        }
        gPlayerPalSlot[0] = n;
    }
    n = 0x2B;
    q = data + 0x1200;
    for (j = 0; j < 3; j++) {
        VramRow_Upload((u32*)q, n);
        n++;
        q += 0x100;
    }
    return 0;
}

// Palette variant of player i; -1 — the model's own
// Варіант палітри гравця i; -1 — власний варіант моделі
s32 Player_PaletteVariant(s32 i) {
    return gPlayerPals[i][3];
}

extern s32 gMaxModelTex16[];
extern s32 gMaxModelTex256[];
void Tim_Load(TIM_IMAGE* img, u32* tim);
void DrawSync(s32 mode);


// Loads a model variant texture (TIM inside the file) into VRAM by the kind of the file: 1–3 and 4 — into slots
// gModelVarTbl.v/w (skips if the key already exists or the table is full), computes tpage and the CLUT row (pal), loads
// the palette; 5 and 6 — into fixed entries fixed[0]/[1]. At the end DrawSync(0). Render: VRAM layout (gVramLayout),
// tpage, CLUT.
// Завантажує текстуру варіанта моделі (TIM усередині файлу) у VRAM за видом файлу: 1–3 і 4 — у слоти gModelVarTbl.v/w
// (пропускає, якщо ключ уже є чи таблиця повна), рахує tpage і рядок CLUT (pal), завантажує палітру; 5 і 6 — у
// фіксовані записи fixed[0]/[1]. Наприкінці DrawSync(0). Рендер: розкладка VRAM (gVramLayout), tpage, CLUT.
void ModelVar_LoadTim(void* buf) {
    ModelVarFile* h = buf;
    Rect16 r;
    ModelVar* v;
    ModelVarTbl* s;
    s32 i;
    s32 cnt;
    s32 n;
    u32* tim;
    s32 np;

    tim = h->tim;
    np = gGameState->numPlayers;
    switch (h->kind) {
    case 1:
    case 2:
    case 3: {
        TIM_IMAGE img;

        for (i = 0; i < gModelVarTbl.cnt[0]; i++) {
            if (gModelVarTbl.v[i].key == h->key) {
                return;
            }
        }
        s = &gModelVarTbl;
        if (s->cnt[0] >= gMaxModelTex16[np - 1]) {
            return;
        }
        v = &gModelVarTbl.v[s->cnt[0]];
        Tim_Load(&img, tim);
        i = s->cnt[0] & 3;
        r.x = ((gVramLayout[np - 1].slot[14].page & 0xF) << 6) + (((s->cnt[0] >> 2) & 0xF) << 6);
        r.y = ((gVramLayout[np - 1].slot[14].page & 0x10) << 4) + gVramLayout[np - 1].slot[14].y + i * 60;
        r.w = 0x40;
        r.h = 0x3C;
        v->key = h->key;
        v->tpage = getTPage(1, 0, r.x, r.y);
        v->slot = i;
        v->clutX = 0;
        v->clutY = i * 60;
        v->texX = r.x;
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
        r.x = gTexLayouts[np - 1].slot[14].x +
              (n % gTexLayouts[np - 1].slot[14].cols) * gTexLayouts[np - 1].slot[14].w + 0x280;
        r.y = 0x1FF - n / 3;
        r.w = 0x80;
        r.h = 1;
        v->pal = (r.y << 6) | ((r.x >> 4) & 0x3F);
        if (n == 0x2E || n == 0x2F || n == 0x29) {
            LoadImage(&r, img.caddr);
        }
        break;
    }
    case 4: {
        TIM_IMAGE img;

        for (i = 0; i < gModelVarTbl.cnt[1]; i++) {
            if (gModelVarTbl.w[i].key == h->key) {
                return;
            }
        }
        s = &gModelVarTbl;

        if (s->cnt[1] >= gMaxModelTex256[np - 1]) {
            return;
        }
        v = &gModelVarTbl.w[s->cnt[1]];
        Tim_Load(&img, tim);
        cnt = s->cnt[1];
        i = cnt & 7;
        r.x = ((gVramLayout[np - 1].slot[11].page & 0xF) << 6) + (((cnt >> 3) & 0xF) << 6) + ((cnt & 1) << 5);
        r.y = ((gVramLayout[np - 1].slot[11].page & 0x10) << 4) + gVramLayout[np - 1].slot[11].y + ((i >> 1) << 6);
        r.w = 0x20;
        r.h = 0x40;
        v->key = h->key;
        v->tpage = getTPage(1, 0, r.x, r.y);
        v->slot = i;
        v->clutX = (cnt & 1) << 6;
        v->clutY = (i >> 1) << 6;
        v->texX = r.x;
        LoadImage(&r, img.paddr);
        s->cnt[1]++;
        r.x = gTexLayouts[np - 1].slot[14].x +
              (s->cnt[4] % gTexLayouts[np - 1].slot[14].cols) * gTexLayouts[np - 1].slot[14].w + 0x280;
        r.y = 0x1FF - s->cnt[4] / 3;
        r.w = 0x80;
        r.h = 1;
        v->pal = (r.y << 6) | ((r.x >> 4) & 0x3F);
        LoadImage(&r, img.caddr);
        s->cnt[4]++;
        break;
    }
    case 5:
        r.x = (gVramLayout[np - 1].slot[17].page & 0xF) << 6;
        r.y = ((gVramLayout[np - 1].slot[17].page & 0x10) << 4) + gVramLayout[np - 1].slot[17].y;
        r.w = 0x40;
        r.h = 0x20;
        v = &gModelVarTbl.fixed[0];
        v->key = h->key;
        v->tpage = getTPage(0, 0, r.x, r.y);
        v->slot = 0;
        v->clutX = gVramLayout[np - 1].slot[17].unk0 << 2;
        v->clutY = gVramLayout[np - 1].slot[17].y;
        v->texX = r.x;
        v->page.b.row = v->clutY + ((gVramLayout[np - 1].slot[17].page & 0x10) << 4) + 0x1F;
        v->page.val = (v->page.val & 0xFFF4) | 0xE;
        LoadImage(&r, tim);
        gModelVarTbl.cnt[2] = 1;
        break;
    case 6:
        r.x = (gVramLayout[np - 1].slot[4].page & 0xF) << 6;
        r.y = ((gVramLayout[np - 1].slot[4].page & 0x10) << 4) + gVramLayout[np - 1].slot[4].y;
        r.w = 0x40;
        r.h = 0xC0;
        v = &gModelVarTbl.fixed[1];
        v->key = h->key;
        v->tpage = getTPage(0, 0, r.x, r.y);
        v->slot = 0;
        v->clutX = gVramLayout[np - 1].slot[4].unk0 << 2;
        v->clutY = gVramLayout[np - 1].slot[4].y;
        v->texX = r.x;
        v->page.b.row = v->clutY + ((gVramLayout[np - 1].slot[4].page & 0x10) << 4) + 0xBF;
        v->page.val = (v->page.val & 0xFFF4) | 0xE;
        LoadImage(&r, tim);
        gModelVarTbl.cnt[3] = 1;
        break;
    }
    DrawSync(0);
}

// Loads the object textures "g_obj01.gtp" into VRAM and remembers their tpage
// Завантажує текстури об'єктів «g_obj01.gtp» у VRAM і запам'ятовує їхню tpage
s32 ObjTex_Load(s32 n) {
    Rect16 r;
    u32* P32 buf; // written as a 32-bit pointer / записується як 32-бітний покажчик
    s32 size;
    u8* e;
    u8* t;

    if (File_LoadAllocOnDevice("DATA\\g_obj01.gtp", gFileDevice, (void* P32*)&buf, &size, 0) < 0) {
        return -1;
    }
    t = (u8*)gVramLayout;
    e = &t[(n - 1) * 0x58];
    r.x = (e[0x22] & 0xF) << 6;
    r.y = gStubTex.y = ((e[0x22] & 0x10) << 4) + e[0x21];
    r.w = 0x40;
    r.h = 0x80;
    LoadImage(&r, buf);
    Mem_Free(buf);
    gStubTex.tpage = ((r.y & 0x100) >> 4) | ((r.x & 0x3FF) >> 6) | ((r.y & 0x200) << 2);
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

s32 Tim_LoadFile(char* name, void* P32* buf, TIM_IMAGE* img);
extern ModelVar* P32 gShadowTex;

// Loads TIM file name into VRAM into slot cnt[0] of the page from entry n of table gVramLayout (bytes 0x39/0x3A; slots
// 4 per column, step 60 rows) and fills model variant v[cnt[0]]: tpage, coordinates, pal = 0xFFFF; remembers it in
// gShadowTex. Returns 0, or -1 if the file failed to load
// Завантажує TIM-файл name у VRAM у слот cnt[0] сторінки з запису n таблиці gVramLayout (байти 0x39/0x3A; слоти по 4 у
// стовпці, крок 60 рядків) і заповнює варіант моделі v[cnt[0]]: tpage, координати, pal = 0xFFFF; запам'ятовує його в
// gShadowTex. Повертає 0 або -1, якщо файл не завантажився
s32 Tim_LoadToSlot(char* name, s32 n) {
    TIM_IMAGE img;
    Rect16 r;
    void* P32 buf;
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
    v->slot = k;
    v->clutX = 0;
    v->clutY = y;
    v->texX = r.x;
    LoadImage(&r, img.paddr);
    gShadowTex = v;
    s->cnt[0]++;
    v->pal = 0xFFFF;
    Mem_Free(buf);
    return 0;
}

// Resets the model variant table gModelVarTbl: counters to zero, the first gMaxModelTex16[n - 1] entries of v and
// gMaxModelTex256[n - 1] entries of w and both fixed are marked free (key 0xFF); loads DATA\RimA1.tim into the first
// slot of v (cnt[0] = 0) on the VRAM page for n players
// Скидає таблицю варіантів моделей gModelVarTbl: лічильники в нуль, перші gMaxModelTex16[n - 1] записів v і
// gMaxModelTex256[n - 1] записів w та обидва fixed позначає вільними (key 0xFF); завантажує DATA\RimA1.tim у перший
// слот v (cnt[0] = 0) на сторінці VRAM для n гравців
extern s32 gMaxModelTex16[];
extern s32 gMaxModelTex256[];

// Empties the palette variants and loads the wheel rim texture
// Спорожнює варіанти палітр і завантажує текстуру ободів
void ModelVars_Reset(s32 n) {
    ModelVarTbl* s = &gModelVarTbl;
    s32 i;

    s->cnt[0] = 0;
    s->cnt[1] = 0;
    s->cnt[2] = 0;
    s->cnt[3] = 0;
    s->cnt[4] = 0;
    gModelVars = s->fixed;
    for (i = 0; i < gMaxModelTex16[n - 1]; i++) {
        s->v[i].key = 0xFF;
    }
    for (i = 0; i < gMaxModelTex256[n - 1]; i++) {
        gModelVarTbl.w[i].key = 0xFF;
    }
    gModelVarTbl.fixed[0].key = 0xFF;
    gModelVarTbl.fixed[1].key = 0xFF;
    Tim_LoadToSlot("DATA\\RimA1.tim", n);
}

// Four random 4-bit texels, each with bit 1 set
// Чотири випадкові 4-бітні текселі, у кожному встановлено біт 1
u32 NoiseTex_RandomTexels(void) {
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

// Generates in VRAM (slot 21 from gVramLayout[n - 1]) a 4-bit 96×32 noise texture (nibble 1 every other one, the rest —
// 2/3 from the GetRCnt counter via NoiseTex_RandomTexels) and a 16-color palette next to it (the row above the texture)
// Генерує у VRAM (слот 21 з gVramLayout[n - 1]) 4-бітну текстуру шуму 96×32 (nibble 1 через один, решта — 2/3 з
// лічильника GetRCnt через NoiseTex_RandomTexels) і 16-кольорову палітру поруч (рядок над текстурою)
void NoiseTex_Generate(s32 n) {
    u32 buf[8];
    Rect16 r;
    s32 i;
    s32 j;
    s32 m;

    for (j = 0; j < 8; j++) {
        buf[j] = 0;
    }
    r.h = 8;
    r.w = 2;
    r.y = gVramLayout[n - 1].slot[21].y + ((gVramLayout[n - 1].slot[21].page & 0x10) << 4) + 2;
    for (m = 0; m < 4; m++) {
        for (j = 0; j < 24; j++) {
            r.x = ((gVramLayout[n - 1].slot[21].page & 0xF) << 6) + 8 + j * 2;
            for (i = 0; i < 4; i++) {
                buf[i] = (NoiseTex_RandomTexels() << 16) | 0x1111;
            }
            for (i = 4; i < 8; i++) {
                buf[i] = NoiseTex_RandomTexels() | 0x11110000;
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
    r.x = ((gVramLayout[n - 1].slot[21].page & 0xF) << 6) + 16;
    r.y = ((gVramLayout[n - 1].slot[21].page & 0x10) << 4) + gVramLayout[n - 1].slot[21].y;
    r.w = 16;
    r.h = 1;
    LoadImage(&r, buf);
}

// Number of the split-screen layout for the HUD; -1 — one player
// Номер розкладки поділеного екрана для HUD; -1 — один гравець
void Hud_SelectSplitLayout(void) {
    s32 v = Views_GetCur();
    s32 r = -1;

    if (gGameState->numPlayers == 2) {
        r = v;
    }
    gHudSplitMode = r;
}

// Copies each player's rectangle (entry 104 in gPlayerStrips[i], fields +0x18..) into gViewBoxes together with the
// center, passes the height of the first to Hud_SetScaleY and stores in gCopMsgWidths the Font_StrWidth results for
// strings gStrings[15..29]
// Копіює прямокутник кожного гравця (запис 104 у gPlayerStrips[i], поля +0x18..) у gViewBoxes разом із центром, передає
// висоту першого в Hud_SetScaleY і зберігає в gCopMsgWidths результати Font_StrWidth для рядків gStrings[15..29]
typedef struct {
    u16 x, y, w, h, cx, cy;
} ViewBox;
typedef struct {
    u8 pad[0x18];
    u16 x, y, w, h;
} ViewSrc;
extern ViewBox gViewBoxes[];
extern s32 gCopMsgWidths[];

void Hud_SetScaleY(s32 a);
// Viewport rectangles and their centres for the HUD, its vertical scale and the widths of 15 strings
// Прямокутники в'юпортів і їхні центри для HUD, його вертикальний масштаб і ширини 15 рядків
void Hud_InitViewBoxes(void) {
    s32 i;
    s32 j;
    ViewBox* d;
    ViewSrc* s;

    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        s = (ViewSrc*)&gPlayerStrips[i][104];
        d = &gViewBoxes[i];
        d->x = s->x;
        d->y = s->y;
        d->w = s->w;
        d->h = s->h;
        d->cx = s->x + (s->w >> 1);
        d->cy = s->y + (s->h >> 1);
    }
    Hud_SetScaleY(((ViewSrc*)&gPlayerStrips[0][104])->h << 16);
    for (j = 0; j < 15; j++) {
        gCopMsgWidths[j] = Font_StrWidth(gGameFont, gStrings[j + 15]);
    }
}

// Vertical scale of the HUD: viewport height a / 200
// Вертикальний масштаб HUD: висота в'юпорту a / 200
void Hud_SetScaleY(s32 a) {
    s32* p = &gMapScale;

    if (a > 0) {
        *p = Fix_Div(a, 0xC80000);
    } else {
        *p = -Fix_Div(-a, 0xC80000);
    }
}

// Dashboard texture entry in gHudTexRefs (8 bytes)
// Запис текстури панелі приладів у gHudTexRefs (8 байтів)
typedef struct {
    /* 0x00 */ u16 page;
    /* 0x02 */ u16 clut;
    /* 0x04 */ u8 x;
    /* 0x05 */ u8 y;
    /* 0x06 */ u16 unk6;
} TexRef;
typedef struct {
    u8 pad0[6];
    u16 a;
    u8 pad8[2];
    u16 b;
    u8 padC[4];
} AxisPairs;
extern s32 gHudHidden[];
extern s32 gNumDashRows;
extern TexRef gHudTexRefs[];
extern u8 gHudImageUv[][16];
extern s32 gHudRivals[2];
extern s32 gHudFrame;

// Strips_Alloc (I): allocates a buffer of Strip24 entries (110 per player, 0xF78 bytes) in gStripBuf, distributes it
// among the players (gPlayerStrips), resets tables gHudTexRefs/gHudImageUv and the entry fields, chooses gHudSplitMode
// for two players. Note: `e` is one variable in two roles (the Mem_Alloc result and the entry in the loop); without it
// GCC copies v0 into another register.
// Strips_Alloc (I): виділяє буфер записів Strip24 (110 на гравця, 0xF78 байтів) у gStripBuf, роздає його гравцям
// (gPlayerStrips), скидає таблиці gHudTexRefs/gHudImageUv і поля записів, вибирає gHudSplitMode для двох гравців.
// Примітка: `e` — одна змінна у двох ролях (результат Mem_Alloc і запис у циклі); без неї GCC копіює v0 в інший
// регістр.
void Strips_Alloc(void) {
    Strip24* p;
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
    p = (Strip24*)gStripBuf;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        gHudHidden[i] = 0;
        gPlayerStrips[i] = p;
        p = (Strip24*)((u8*)p + 0xF78);
    }
    gNumDashRows = 0;
    for (j = 0; j < 22; j++) {
        gHudTexRefs[j].clut = 0xFFFF;
        gHudTexRefs[j].page = 0xFFFF;
    }
    for (j = 0; j < 62; j++) {
        ((AxisPairs*)gHudImageUv[j])->a = 0xFFFF;
        ((AxisPairs*)gHudImageUv[j])->b = 0xFFFF;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = gPlayerStrips[i];
        for (j = 0; j < 110; j++) {
            e[j].unk14 = 0;
            e[j].unk1E = 0;
            e[j].unk1C = 0;
        }
    }
    gHudRivals[1] = 0;
    gHudRivals[0] = 0;
    gHudOn = 1;
    gHudFrame = 0;
    Hud_SelectSplitLayout();
    v = Views_GetCur();
    r = -1;
    if (gGameState->numPlayers == 2) {
        r = v;
    }
    gHudSplitMode = r;
}

// Loads the dashboard texture DASH1P.TEX (one player) or DASH2P.TEX into VRAM (0x3C0, 0), 0x40×0xD8.
// For the match: the names are static strings in the original's rodata order (2P, then 1P; GCC emits literals in the
// order branches are expanded); the variables for Blk_GetScratchBuf and the read are in a struct, and pad[2] (FAKE)
// only gives the frame the same 8 bytes after got as in the original (like unused[2] in Racer_PlaceNearRider in G).
// Завантажує текстуру приладів DASH1P.TEX (один гравець) чи DASH2P.TEX у VRAM (0x3C0, 0), 0x40×0xD8.
// Для збігу: назви — статичні рядки в порядку rodata оригіналу (2P, потім 1P; GCC виводить літерали в порядку
// розгортання гілок); змінні для Blk_GetScratchBuf і читання — у структурі, а pad[2] (FAKE) лише дає кадру ті 8 байтів
// після got, що й в оригіналі (як unused[2] у Racer_PlaceNearRider в G).
extern char gFmtPath[];
extern char gStrData[];

// Loads the dashboard texture for one or two players into VRAM
// Завантажує у VRAM текстуру приладової панелі для одного чи двох гравців
void Dash_LoadTex(void) {
    static const char tex2p[] = "DASH2P.TEX";
    static const char tex1p[] = "DASH1P.TEX";
    char name[0x80];
    Rect16 r;
    struct {
        u8* P32 buf; // load buffer (Blk_GetScratchBuf) / буфер завантаження (Blk_GetScratchBuf)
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
    sprintf(name, gFmtPath, gStrData, f);
    r.x = 0x3C0;
    r.w = 0x40;
    r.y = 0;
    r.h = 0x100;
    Blk_GetScratchBuf(&b.buf, &b.size);
    File_ReadFileDeviceToBuf(name, gFileDevice, b.buf, &b.got);
    r.h = 0xD8;
    LoadImage(&r, b.buf);
    DrawSync(0);
}

// Takes the palette and page from q and moves the texture coordinates by the offset in q
// Бере з q палітру та сторінку й зсуває координати текстури на зміщення з q
void HudSpr_SetTexture(u8* p, u8* q) {
    *(u16*)(p + 0xA) = *(u16*)(q);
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

// Frees the HUD entries
// Звільняє записи HUD
void Strips_Free(void) {
    gHudOn = 0;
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
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u8 r;
    /* 0x05 */ u8 g;
    /* 0x06 */ u8 b;
    /* 0x07 */ u8 pad7[0x18 - 0x7];
    /* 0x18 */ u16 x;
    /* 0x1A */ u16 y;
    /* 0x1C */ u16 w;
    /* 0x1E */ u16 h;
    /* 0x20 */ u8 kind; // kind from DASH*.CSV (0 — image) / вид із DASH*.CSV (0 — зображення)
    /* 0x21 */ s8 img; // index into gHudImageUv, negative — no image / індекс у gHudImageUv, від'ємний — без зображення
    /* 0x22 */ s16 flip;
} HudSpr;
extern s32 gNumDashRows;
extern TexRef gHudTexRefs[];
extern u8 gHudImageUv[][16];
extern Point16 gDashSpeedoPos[2];
extern Point16 gDashTimerPos[2];
extern Point16 gDashClockPos[2];
extern Point16 gDashPlacePos[2];
extern s32 gDashLoaded;

// Dashboard rectangle in gDashRects (0x20 bytes)
// Прямокутник панелі приладів у gDashRects (0x20 байтів)
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 x;
    /* 0x08 */ s32 y;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ u8 pad14[4];
    /* 0x18 */ s32 w;
    /* 0x1C */ s32 h;
} DashRect;
// Player entry in gPlayerGauges (0x48 bytes)
// Запис гравця в gPlayerGauges (0x48 байтів)
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 a[5];
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ s32 unk20;
    /* 0x24 */ s32 unk24;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 b[5];
    /* 0x40 */ s32 unk40;
    /* 0x44 */ s32 unk44;
} Dash48;
extern DashRect gDashRects[][7];
extern Dash48 gPlayerGauges[];
extern u16 gDashTexX;
extern u16 gDashTexY;

// Reads the dashboard layout CSV (name, e.g. DASH*.CSV): palette coordinates gDashTexX/BC, rectangles
// gDashRects and entries gPlayerGauges for each player, four points per player (gDashSpeedoPos/B2C8/B2C0/B238), texture
// entries gHudTexRefs, 62 image rectangles gHudImageUv (u/v of the corners) and 110 HUD elements each in
// gPlayerStrips[i]. Returns 1, or 0 if the file failed to load. Render: on-screen HUD coordinates (designed for 320
// px).
// Читає CSV розкладки панелі приладів (name, напр. DASH*.CSV): координати палітр gDashTexX/BC,
// прямокутники gDashRects і записи gPlayerGauges для кожного гравця, чотири точки на гравця
// (gDashSpeedoPos/B2C8/B2C0/B238), записи текстур gHudTexRefs, 62 прямокутники зображень gHudImageUv (u/v кутів) і по
// 110 елементів HUD у gPlayerStrips[i]. Повертає 1, або 0, якщо файл не завантажився. Рендер: координати HUD на екрані
// (розраховані на 320
// px).
s32 Dash_LoadLayout(char* name) {
    u16 out[5];
    u8* P32 buf; // written as a 32-bit pointer / записується як 32-бітний покажчик
    s32 size;
    u8* p;
    s32 n;
    s32 i;
    s32 j;
    DashRect* e;
    Dash48* d;
    u8* t;
    HudSpr* h;

    size = 0;
    if (File_LoadAllocOnDevice(name, gFileDevice, (void* P32*)&buf, &size, 0) == 0) {
        return 0;
    }
    if (buf == NULL) {
        return 0;
    }
    p = buf;
    n = Str_ParseCsvInts(p, (s16*)out);
    p += n;
    gDashTexX = out[0];
    gDashTexY = out[1];
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = gDashRects[i];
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
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = gDashRects[i];
        Mem_Set32(&e[1], 0, 0x20);
        e[1].x = out[0];
        e[1].y = out[1];
        e[1].w = out[2];
        e[1].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = gDashRects[i];
        Mem_Set32(&e[2], 0, 0x20);
        e[2].x = out[0];
        e[2].y = out[1];
        e[2].w = out[2];
        e[2].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = gDashRects[i];
        Mem_Set32(&e[5], 0, 0x20);
        e[5].x = out[0];
        e[5].y = out[1];
        e[5].w = out[2];
        e[5].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = gDashRects[i];
        Mem_Set32(&e[3], 0, 0x20);
        e[3].x = out[0];
        e[3].y = out[1];
        e[3].w = out[2];
        e[3].h = out[3];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        d = &gPlayerGauges[i];
        d->a[0] = out[0];
        d->a[1] = out[1];
        d->a[2] = out[2];
        d->a[3] = out[3];
        d->a[4] = out[4];
    }
    p += n;
    n = Str_ParseCsvInts(p, (s16*)out);
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        d = &gPlayerGauges[i];
        d->b[0] = out[0];
        d->b[1] = out[1];
        d->b[2] = out[2];
        d->b[3] = out[3];
        d->b[4] = out[4];
    }
    p += n;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        n = Str_ParseCsvInts(p, (s16*)out);
        p += n;
        gDashSpeedoPos[i].x = out[0];
        gDashSpeedoPos[i].y = out[1];
        n = Str_ParseCsvInts(p, (s16*)out);
        p += n;
        gDashTimerPos[i].x = out[0];
        gDashTimerPos[i].y = out[1];
        n = Str_ParseCsvInts(p, (s16*)out);
        p += n;
        gDashClockPos[i].x = out[0];
        gDashClockPos[i].y = out[1];
        n = Str_ParseCsvInts(p, (s16*)out);
        p += n;
        gDashPlacePos[i].x = out[0];
        gDashPlacePos[i].y = out[1];
    }
    n = Str_ParseCsvInts(p, (s16*)out);
    p += n;
    gNumDashRows = out[0];
    for (i = 0; i < gNumDashRows; i++) {
        n = Str_ParseCsvInts(p, (s16*)out);
        p += n;
        gHudTexRefs[i].x = out[0];
        gHudTexRefs[i].y = out[1];
        gHudTexRefs[i].unk6 = out[2];
    }
    for (i = 0; i < 0x3E; i++) {
        n = Str_ParseCsvInts(p, (s16*)out);
        p += n;
        t = gHudImageUv[i];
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
        *(u16*)(t) = out[4];
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (HudSpr*)gPlayerStrips[i];
        for (j = 0; j < 110; j++) {
            n = Str_ParseCsvInts(p, (s16*)out);
            h[j].x = out[0];
            h[j].y = out[1];
            h[j].img = -1;
            h[j].flip = 0;
            if (out[4] == 0) {
                h[j].img = out[2];
                h[j].flip = out[3] & 1;
            } else if (out[4] != 2) {
                h[j].flip = out[3] & 1;
            }
            h[j].kind = out[4];
            p += n;
        }
    }
    if (buf != NULL) {
        Mem_Free(buf);
    }
    return 1;
}

// For a texture entry (8 bytes), computes the texture page from the u coordinate and the CLUT address from its number k
// (column (k & 3)·64 from gDashTexX, row gDashTexY + k/4) and stores page and clut.
// Для запису текстури (8 байтів) рахує сторінку текстури з u-координати й адресу CLUT за її номером k (стовпець
// (k & 3)·64 від gDashTexX, рядок gDashTexY + k/4), пише page і clut.
void TexRef_SetPageClut(TexRef* p, s32 k) {
    Point16 r;
    u32 t;

    r.x = (p->x >> 2) + 0x3C0;
    t = p->y;
    r.y = t;
    t = r.x;
    p->page = (t & 0x3FF) >> 6;
    r.x = (gDashTexX + (k & 3) * 64) / 4 + 0x3C0;
    r.y = gDashTexY + (k >> 2);
    p->clut = GetClut(r.x, r.y);
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gFmtPath);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gStrData);

void TexRef_SetPageClut(TexRef* p, s32 k);
// If gHudOn ≠ 0, reads the dashboard description "DATA\DASH*.CSV" (one player or split S/H/V), sets up entries
// gHudTexRefs and gHudImageUv, assigns images to the 110 HUD elements of each player and shifts element groups 95..99,
// 84..93, 53..59 and 104 to the positions from gDashSpeedoPos, gDashTimerPos, gDashClockPos, gDashPlacePos. At the end
// sets gDashLoaded = 1
// Якщо gHudOn ≠ 0, читає опис панелі приладів «DATA\DASH*.CSV» (один гравець або розбиття S/H/V), налаштовує записи
// gHudTexRefs і gHudImageUv, ставить зображення 110 елементам HUD кожного гравця і зсуває групи елементів 95..99,
// 84..93, 53..59 та 104 до позицій із gDashSpeedoPos, gDashTimerPos, gDashClockPos, gDashPlacePos. Наприкінці ставить
// gDashLoaded = 1
void Dash_LoadCsv(void) {
    char path[0x80];
    HudSpr* s;
    s32 i;
    s32 j;
    s32 n;
    s32 dx;
    s32 dy;

    if (gHudOn == 0) {
        return;
    }
    if (gGameState->numPlayers == 1) {
        sprintf(path, gFmtPath, gStrData, "DASH1P.CSV");
    } else if (gHudSplitMode == 2) {
        sprintf(path, gFmtPath, gStrData, "DASH2PS.CSV");
    } else if (gHudSplitMode == 0) {
        sprintf(path, gFmtPath, gStrData, "DASH2PH.CSV");
    } else {
        sprintf(path, gFmtPath, gStrData, "DASH2PV.CSV");
    }
    Dash_LoadLayout(path);
    Dash_LoadTex();
    for (n = 0, j = 0; j < gNumDashRows; n++, j++) {
        TexRef_SetPageClut(&gHudTexRefs[j], n);
    }
    for (j = 0; j < 0x3E; j++) {
        HudSpr_SetTexture(gHudImageUv[j], (u8*)&gHudTexRefs[*(u16*)gHudImageUv[j]]);
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        s = (HudSpr*)gPlayerStrips[i];
        for (j = 0; j < 0x6E; j++) {
            if (s[j].img >= 0) {
                Sprite_SetImage((HudSprite*)(&s[j]), gHudImageUv[s[j].img]);
            }
        }
        if (gGameState->raceMode == 0x21 || ((gGameState->raceMode & 1) && gGameState->playerBike[i] >= 0x12)) {
            dx = gDashSpeedoPos[i].x - s[95].x;
            dy = gDashSpeedoPos[i].y - s[95].y;
            for (j = 95; j < 100; j++) {
                s[j].x += dx;
                s[j].y += dy;
            }
            if (gGameState->raceMode != 0x21) {
                dx = gDashTimerPos[i].x - s[84].x;
                dy = gDashTimerPos[i].y - s[84].y;
                for (j = 84; j < 94; j++) {
                    s[j].x += dx;
                    s[j].y += dy;
                }
                dx = gDashClockPos[i].x - s[53].x;
                dy = gDashClockPos[i].y - s[53].y;
                for (j = 53; j < 60; j++) {
                    s[j].x += dx;
                    s[j].y += dy;
                }
            }
            dx = gDashPlacePos[i].x - s[104].x;
            dy = gDashPlacePos[i].y - s[104].y;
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
    gDashLoaded = 1;
}

typedef struct {
    /* 0x00 */ u32 tag;
    /* 0x04 */ u32 code;
    /* 0x08 */ u8 pad8[4];
    /* 0x0C */ s32 unkC;
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ s32* P32 src;
    /* 0x18 */ u8 pad18[8];
    /* 0x20 */ s8 type;
    /* 0x21 */ u8 pad21;
    /* 0x22 */ s16 unk22;
} Fx24;
extern s32 gSplitNo;
extern s32 gRaceLength;
extern s32 gHudPrimsOff;
extern s32 gSplitFrames[4];
extern s32 gSplitDists[4];
extern u32* P32 gFrontOt[2];

// If gHudOn ≠ 0, resets counters gSplitFrames and thresholds gSplitDists (n·3, n·2, n, 0 from gRaceLength /
// 4); if gHudPrimsOff ≠ 0, for each player appends the 110 HUD elements from gPlayerStrips[i] to ordering table
// gFrontOt[i] (type 0 — sprite 0x64 with color 0x808080, 1 — tile 0x60, otherwise DR_MODE via SetDrawMode). Render:
// OT and HUD GPU primitives.
// Якщо gHudOn ≠ 0, скидає лічильники gSplitFrames і пороги gSplitDists (n·3, n·2, n, 0 від gRaceLength /
// 4); якщо gHudPrimsOff ≠ 0, для кожного гравця дописує 110 елементів HUD із gPlayerStrips[i] до таблиці впорядкування
// gFrontOt[i] (тип 0 — спрайт 0x64 з кольором 0x808080, 1 — плитка 0x60, інакше DR_MODE через SetDrawMode). Рендер:
// OT і GPU-примітиви HUD.
void Hud_LinkPrims(void) {
    s32 i;
    s32 n;
    s32 j;
    Fx24* e;

    if (gHudOn == 0) {
        return;
    }
    gSplitNo = 0;
    n = gRaceLength / 4;
    gSplitFrames[3] = 0;
    gSplitDists[3] = 0;
    for (j = 0; j < 3; j++) {
        gSplitDists[j] = n + (2 - j) * n;
        gSplitFrames[j] = 0;
    }
    // The number of players is not used below: the original computed it too, only the order of loads shows it
    // Кількість гравців далі не використовується: оригінал її теж обчислював, видно лише з порядку читань
    n = 0;
    if (gGameState != NULL) {
        n = gGameState->numPlayers;
    }
    if (gHudPrimsOff == 0) {
        return;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        e = (Fx24*)PHYS_ADDR((u32)&((Fx24*)gPlayerStrips[i])[109]);
        for (j = 109; j >= 0; j--) {
            if (e->type == 0) {
                e->tag = *gFrontOt[i] | 0x4000000;
                e->code = (e->unk22 << 25) | 0x64808080;
                e->unkC = e->src[1];
            } else if (e->type == 1) {
                e->tag = *gFrontOt[i] | 0x3000000;
                e->code = (e->unk22 << 25) | 0x60808080;
            } else {
                SetDrawMode(e, 1, 1, 0xF, 0);
                e->tag = *gFrontOt[i] | 0x2000000;
            }
            *gFrontOt[i] = (u32)e;
            e--;
        }
    }
}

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

typedef struct {
    s32 on;
} HudFlag;

extern s32 gRaceTimeLimit;
extern s32 gHudState[][0x16];
extern s32 gOdometer[];
extern DigitImg gTimerDigitUv[];
extern s32 gTrackRecords[][0x2C];
extern HudFlag gHudFlags[];

// Prepares the HUD of every player at race start: clears the dashboard rectangles, entry gPlayerGauges, state gHudState
// and distance gOdometer; gives the images from gTimerDigitUv to the digits of the four timers (elements 53, 60, 67, 74
// — five digits and two separators each) and to the frames; after Hud_LinkPrims colors the frame tiles, shows the
// record and lap times in the time modes and dims the record digits
// Готує HUD кожного гравця на початку гонки: очищає прямокутники панелі, запис gPlayerGauges, стан gHudState і відстань
// gOdometer; дає зображення з gTimerDigitUv цифрам чотирьох таймерів (елементи 53, 60, 67, 74 — по п'ять цифр і два
// роздільники) та рамкам; після Hud_LinkPrims фарбує плитки рамок, у режимах на час показує рекорд і час кола й
// приглушує цифри рекорду
void Hud_InitPlayers(void) {
    u8 c[4] = {0x63, 0x84, 0x94, 0x00};
    s32 i;
    s32 j;
    HudFlag* fl;
    s32* dist;
    s32* st;
    Dash48* d;
    DashRect* dr;
    HudSpr* h;

    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        dist = &gOdometer[i];
        st = gHudState[i];
        dr = gDashRects[i];
        h = (HudSpr*)gPlayerStrips[i];
        dr[0].unk0 = 0;
        dr[0].unk10 = 0;
        dr[0].unkC = 0;
        dr[3].unk0 = 0;
        dr[3].unk10 = 0;
        dr[3].unkC = 0;
        dr[4].unk0 = 0;
        dr[4].unk10 = 0;
        dr[4].unkC = 0;
        dr[1].unk0 = 0;
        dr[1].unk10 = 0;
        dr[1].unkC = 0;
        d = &gPlayerGauges[i];
        d->unk1C = 0x11;
        d->unk20 = 0x1E;
        d->unk40 = 0x1F;
        d->unk0 = 0;
        d->unk4 = 0;
        d->unk24 = 0;
        d->unk28 = 0;
        d->unk44 = 0x2C;
        st[0] = 0;
        st[1] = 0;
        st[2] = 0;
        st[3] = 0;
        *dist = 0;
        st[4] = 0;
        st[5] = 0;
        st[12] = 0;
        st[8] = 0;
        st[13] = 0;
        st[6] = 0;
        st[15] = 0;
        st[9] = 0;
        st[14] = 0;
        st[7] = 0;
        st[10] = 0;
        st[11] = 0;
        st[21] = -1;
        st[16] = 0;
        st[17] = -1;
        st[18] = -1;
        st[19] = -1;
        st[20] = -1;
        for (j = 0; j < 5; j++) {
            Sprite_SetImage((HudSprite*)&h[53 + j], (u8*)&gTimerDigitUv[0]);
            Sprite_SetImage((HudSprite*)&h[60 + j], (u8*)&gTimerDigitUv[0]);
            Sprite_SetImage((HudSprite*)&h[67 + j], (u8*)&gTimerDigitUv[0]);
            Sprite_SetImage((HudSprite*)&h[74 + j], (u8*)&gTimerDigitUv[0]);
        }
        Sprite_SetImage((HudSprite*)&h[58], (u8*)&gTimerDigitUv[10]);
        Sprite_SetImage((HudSprite*)&h[59], (u8*)&gTimerDigitUv[10]);
        Sprite_SetImage((HudSprite*)&h[65], (u8*)&gTimerDigitUv[10]);
        Sprite_SetImage((HudSprite*)&h[66], (u8*)&gTimerDigitUv[10]);
        Sprite_SetImage((HudSprite*)&h[72], (u8*)&gTimerDigitUv[10]);
        Sprite_SetImage((HudSprite*)&h[73], (u8*)&gTimerDigitUv[10]);
        Sprite_SetImage((HudSprite*)&h[25], (u8*)&gTimerDigitUv[56]);
        Sprite_SetImage((HudSprite*)&h[30], (u8*)&gTimerDigitUv[56]);
        Sprite_SetImage((HudSprite*)&h[39], (u8*)&gTimerDigitUv[56]);
        Sprite_SetImage((HudSprite*)&h[44], (u8*)&gTimerDigitUv[56]);
        Sprite_SetImage((HudSprite*)&h[104], (u8*)&gTimerDigitUv[13]);
        Sprite_SetImage((HudSprite*)&h[19], (u8*)&gTimerDigitUv[12]);
        Sprite_SetImage((HudSprite*)&h[22], (u8*)&gTimerDigitUv[12]);
        Sprite_SetImage((HudSprite*)&h[27], (u8*)&gTimerDigitUv[12]);
        Sprite_SetImage((HudSprite*)&h[33], (u8*)&gTimerDigitUv[12]);
        Sprite_SetImage((HudSprite*)&h[36], (u8*)&gTimerDigitUv[12]);
        Sprite_SetImage((HudSprite*)&h[41], (u8*)&gTimerDigitUv[12]);
    }
    Hud_LinkPrims();
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        h = (HudSpr*)gPlayerStrips[i];
        Prim_MakeTile((TileRect*)&h[19], c);
        Prim_MakeTile((TileRect*)&h[22], c);
        Prim_MakeTile((TileRect*)&h[27], c);
        Prim_MakeTile((TileRect*)&h[33], c);
        Prim_MakeTile((TileRect*)&h[36], c);
        Prim_MakeTile((TileRect*)&h[41], c);
        h[34].h = h[37].h = h[42].h = h[20].h = h[23].h = h[28].h = h[19].h;
        if ((gGameState->raceMode & 4) && gGameState->raceMode != 0x24) {
            Hud_DrawTime((gTrackRecords[gGameState->course - 0x38][3] << 8) / 300, (HudSprite*)&h[60], gTimerDigitUv);
            Hud_DrawTime((gTrackRecords[gGameState->course - 0x38][0] << 8) / 300, (HudSprite*)&h[67], gTimerDigitUv);
            Hud_DrawTime((gTrackRecords[gGameState->course - 0x38][0] << 8) / 300, (HudSprite*)&h[74], gTimerDigitUv);
        }
        if (gGameState->raceMode == 0x2C || gGameState->raceMode == 0x24) {
            Hud_DrawTime((gRaceTimeLimit << 8) / 300, (HudSprite*)&h[53], gTimerDigitUv);
        }
        for (j = 0; j < 5; j++) {
            h[67 + j].r = 0x80;
            h[67 + j].g = 0x80;
            h[67 + j].b = 0;
            h[74 + j].r = 0x81;
            h[74 + j].g = 0x80;
            h[74 + j].b = 0;
        }
        h[72].r = 0x80;
        h[72].g = 0x80;
        h[72].b = 0;
        h[73].r = 0x80;
        h[73].g = 0x80;
        h[73].b = 0;
        h[79].r = 0x80;
        h[79].g = 0x80;
        h[79].b = 0;
        h[80].r = 0x80;
        h[80].g = 0x80;
        h[80].b = 0;
        fl = &gHudFlags[i];
        fl->on = 0;
    }
    Hud_InitViewBoxes();
}


// Prepares the sky: the panorama for one player, otherwise the sky grid
// Готує небо: панораму для одного гравця, інакше сітку неба
void Sky_Init(void) {
    s32 n = gGameState->numPlayers;

    if (n == 1 && gPanoDisabled == 0) {
        Pano_InitDecoder(1);
    }
    if (gPanoDisabled != 0 || n == 2) {
        SkyGrid_Init(n);
    }
}

// Frees the panorama decoder
// Звільняє декодер панорами
void Pano_Free(void) {
    if (gGameState->numPlayers == 1 && gPanoDisabled == 0) {
        Vlc_Free();
        Mem_Free(gPanoState);
    }
}

// Frees the sky
// Звільняє небо
void Sky_Free(void) {
    Pano_Free();
    gSkyGridOn = 0;
    gSkyOn = 0;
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

extern s32 gPanoVramX;
extern s32 gPanoVramY;
void Pano_DecodeDone(void);
void DecDCTinSync(s32 a);
void DecDCToutSync(s32 a);
void DecDCToutCallback(void* f);


// Allocates and clears the panorama state gPanoState: empty slots and columns, the VRAM rectangle starts at the origin
// gPanoVramX/gPanoVramY; then resets the MDEC and installs the DecDCTout callback Pano_DecodeDone.
// Виділяє й очищає стан панорами gPanoState: порожні слоти й колонки, прямокутник VRAM починається від
// gPanoVramX/gPanoVramY; далі скидає MDEC і ставить обробник DecDCTout Pano_DecodeDone.
void Pano_Init(void) {
    gPanoState = Mem_Alloc(sizeof(PanoState), 1);
    bzero(gPanoState, sizeof(PanoState));
    gPanoState->size = sizeof(PanoState);
    gPanoState->prev = -1;
    gPanoState->scrollDir = 1;
    gPanoState->decodeState = 0;
    gPanoState->cur = 0;
    gPanoState->curStrip = 0;
    gPanoState->segLen = -1;
    gPanoState->numSlots = 0;
    gPanoState->seg = -1;
    gPanoState->pos = -1;
    gPanoState->ringIdx = 0;
    gPanoState->loX = gPanoVramX;
    gPanoState->loY = gPanoVramY;
    gPanoState->hiX = gPanoVramX;
    gPanoState->hiY = gPanoVramY;
    gPanoState->colEnd[0] = gPanoVramY + 0x100;
    gPanoState->colEnd[1] = gPanoVramY + 0x100;
    gPanoState->colEnd[2] = gPanoVramY + 0x100;
    gPanoState->colEnd[3] = gPanoVramY + 0x100;
    Mem_Set32(gPanoState->slots, 0, sizeof(gPanoState->slots));
    gPanoState->mode = 2;
    DecDCTinSync(0);
    DecDCToutSync(0);
    EnterCriticalSection();
    DecDCToutCallback(Pano_DecodeDone);
    ExitCriticalSection();
}

extern s32 gPanoVramX;
extern s32 gPanoVramY;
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
    t[0] = gPanoVramX;
    for (i = 0; i < 12; i++) {
        t[1] = gPanoVramY;
        m = (gPanoState->colEnd[(t[0] - gPanoVramX) / 64] - t[1]) / 16;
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

extern s32 gPanoVramX;
extern s32 gPanoVramY;
void Pano_Init(void);

// Prepares the MDEC panorama decoder for k players (VRAM layout gVramLayout, entries of 0x58 bytes): X/Y of the
// panorama area from bytes 0x25/0x26 into gPanoVramX/gPanoVramY, VLC tables (Pano_Init, Pano_BuildTiles) and start
// Готує декодер MDEC панорами для k гравців (розкладка VRAM gVramLayout, записи по 0x58 байтів): X/Y області панорами з
// байтів 0x25/0x26 у gPanoVramX/gPanoVramY, таблиці VLC (Pano_Init, Pano_BuildTiles) і запуск
void Pano_InitDecoder(s32 k) {
    u8* t = (u8*)gVramLayout;
    u8* e;

    k--;
    e = t + k * 0x58;

    gPanoVramX = (e[0x26] & 0xF) << 6;
    gPanoVramY = ((e[0x26] & 0x10) << 4) + e[0x25];
    Vlc_Init();
    Vlc_Build(0);
    Mdec_Reset(0);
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

extern ObjTex2C gObjTex[32];
extern char gFmtPath2[];
extern char gPathObjTex[];

// Loads the TIM textures of the 32 entries of gObjTex (file e->name, except empty ones and "dummy") into VRAM on the
// page of entry n - 1 of table gVramLayout: images — in 32×32 cells (8 per column), palettes — in rows below them;
// writes tpage (mode), u/v and clut. Entries with pal ≠ i take the clut of entry pal.
// Note: index m = n - 1 is computed in the loop body (loop.c hoists it after the path address — this makes the prologue
// match), p->w = 0x80 is written after p->y, and in p->y the page term comes before y.
// Завантажує TIM-текстури 32 записів gObjTex (файл e->name, крім порожніх і «dummy») у VRAM на сторінку запису n - 1
// таблиці gVramLayout: зображення — клітинками 32×32 (по 8 у стовпці), палітри — рядками під ними; записує tpage
// (mode), u/v і clut. Записи з pal ≠ i беруть clut запису pal.
// Примітка: індекс m = n - 1 рахується в тілі циклу (loop.c виносить його після адреси path — так збігається пролог),
// p->w = 0x80 записано після p->y, а в p->y доданок сторінки йде перед y.
void ObjTex_LoadAll(s32 n) {
    TIM_IMAGE img;
    char path[0x60];
    void* P32 buf;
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
        e = &gObjTex[i];
        if (strlen(e->name) == 0) {
            continue;
        }
        if (strncmp(e->name, "dummy", 5) == 0) {
            continue;
        }
        sprintf(path, gFmtPath2, gPathObjTex, e->name);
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
        e = &gObjTex[i];
        if (e->pal != i) {
            e->clut = gObjTex[e->pal].clut;
        }
    }
}

// Loads the textures of the sky grid and sets its columns
// Завантажує текстури сітки неба й задає її стовпці
void SkyGrid_Init(s32 n) {
    s32 i;
    s32 v;

    if (gSkyGridOn != 0) {
        ObjTex_LoadAll(n);
        for (i = 0, v = 0; i < 27; i++, v += 0x40) {
            gSkyGridCols.colX[i] = v;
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
// gRingMesh.uv (16 pixels wide each, the last — 15), calls Ring_BuildVerts and sets gBackdropOn = 1
// Вивантажує TIM із src + 0x14 у VRAM: зображення — на сторінку із запису n таблиці gVramLayout (slot[12]), палітру —
// на 0x3F рядків нижче; копіює слова заголовка src у gRingMesh, заповнює UV чотирьох смуг gRingMesh.uv (по 16 пікселів
// завширшки, остання — 15), викликає Ring_BuildVerts і ставить gBackdropOn = 1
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
    gBackdropOn = 1;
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

// Fullscreen quad 0x180×0xF0 in gSkyQuad (vertices in order 0, 1, 3, 2): paints the top vertices with color +0x28,
// the bottom ones with +0x2C; gSkyOn = 1
// Повноекранний чотирикутник 0x180×0xF0 у gSkyQuad (вершини в порядку 0, 1, 3, 2): верхні вершини фарбує кольором
// +0x28, нижні — +0x2C; gSkyOn = 1
void Screen_DrawGradient(void) {
    u8* g = gSkyQuad;
    Col611C4* s0;
    Col611C4* s1;
    Col611C4* d;

    gSkyOn = 1;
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
u8* TexBlk_Upload(TimBlk* t, TexLoad* d) {
    Rect16 r;
    TimBlk* c;
    u32 n;

    switch (((u8*)t)[0]) {
    case 0x23:
        break;
    case 0x40:
        d->x = t->x;
        d->y = *(u16*)((u8*)t + 0xE) & 0xFFF;
        d->w = t->w;
        d->h = t->h;
        d->tpage = (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
        d->u = (*(s32*)((u8*)t + 0xC) & 0xFFF) % 64 << 2;
        d->v = (*(s16*)((u8*)t + 0xE) & 0xFFF) % 256;
        r.x = d->x;
        r.y = d->y;
        r.w = (s16)d->w >> 2;
        r.h = d->h;
        LoadImage(&r, (u8*)t + 0x10);
        n = t->hdr >> 8;
        if (n != 0) {
            c = (TimBlk*)((u8*)t + n * 16);
            if (((u8*)c)[0] != 0x23) {
                return (u8*)t;
            }
            r.x = c->x;
            r.y = *(u16*)((u8*)c + 0xE) & 0xFFF;
            r.w = c->w;
            r.h = c->h;
            LoadImage(&r, (u8*)c + 0x10);
            d->clut = (*(u32*)((u8*)c + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)c + 0xC) >> 4 & 0x3F);
        }
        break;
    case 0x41:
    case 0x42:
        break;
    }
    return (u8*)t;
}

// Uploads font k to VRAM: coordinates x = gFontVramX, y = gFontVramY (then y shifts by the height), makes it current
// (gCurFont) and writes into it the texture page and u/v from TexBlk_Upload
// Вивантажує шрифт k у VRAM: координати x = gFontVramX, y = gFontVramY (далі y зсувається на висоту), робить його
// поточним (gCurFont) і записує в нього сторінку текстури й u/v з TexBlk_Upload
void Font_Upload(s8 k) {
    TexLoad d;
    FontSlot* f = &gFonts[k];

    ((TimBlk*)f->hdr)->x = gFontVramX;
    ((TimBlk*)f->hdr)->y = gFontVramY;
    gCurFont = f;
    gFontVramY += ((TimBlk*)f->hdr)->h;
    TexBlk_Upload((TimBlk*)f->hdr, &d);
    gCurFont->tpage = d.tpage;
    gCurFont->u = d.u;
    gCurFont->v = d.v;
    gCurFont->clut = 0;
    gCurFont->unk2 = 3;
}

// FontFile (struct below): font file header (0x20 bytes)
// Purpose: loads font name (path gFmtPath2 with directory gPathFonts) into a free one of the 4 gFonts slots (starting
// from the one after gLastFontSlot): split ≠ 0 — the header and the glyph table separately from the image (the image is
// only uploaded to VRAM and freed), otherwise the whole file; show — whether to upload to VRAM (Font_Upload or
// MenuFont_UploadInF in mode 2). Computes the largest glyph width and height. Returns the slot number (-1 — none/error,
// 0 — file not found without split). Render: font in VRAM.
// Matched 2026-12-16: every read/allocation failure closes the file and returns -1 on the spot (no shared goto fail),
// so CSE no longer knows buf == v0 and rereads it from the stack, as the original does. As in the original, a failed
// read leaks buf (and img): the PC port may want to free them.
// FontFile (структура нижче): заголовок файлу шрифту (0x20 байтів)
// Призначення: завантажує шрифт name (шлях gFmtPath2 з каталогом gPathFonts) у вільний із 4 слотів gFonts (спершу
// наступний за gLastFontSlot): split ≠ 0 — заголовок і таблиця гліфів окремо від зображення (зображення лише
// вивантажується у VRAM і звільняється), інакше файл цілком; show — чи вивантажувати у VRAM (Font_Upload або
// MenuFont_UploadInF у режимі 2). Рахує найбільші ширину й висоту гліфа. Повертає номер слота (-1 — немає/помилка, 0 —
// файл не знайдено без split). Рендер: шрифт у VRAM.
// Збіг 2026-12-16: кожна невдача читання чи виділення одразу закриває файл і повертає -1 (без спільного goto fail),
// тож CSE не знає, що buf == v0, і перечитує його зі стеку, як оригінал. Як і в оригіналі, невдале читання лишає buf
// (та img) невивільненими: у ПК-порті їх варто звільнити.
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
extern char gFmtPath2[];
// MenuFont_Upload of overlay F, which is loaded in mode 2; it is called by its address
// MenuFont_Upload з оверлею F, завантаженого в режимі 2; її викликають за адресою
#define MenuFont_UploadInF func_80066188
void MenuFont_UploadInF(s8 slot);

// Loads font name into a free slot and returns its number. split reads the header and the image apart, so the image
// memory can be freed at once; show uploads it to VRAM
// Завантажує шрифт name у вільний слот і повертає його номер. split читає заголовок і зображення окремо, щоб одразу
// звільнити пам'ять зображення; show вивантажує його у VRAM
s8 Font_Load(char* name, s32 show, s32 split) {
    char path[0x80];
    FontFile hdr;
    FontFile* P32 buf; // written as a 32-bit pointer / записується як 32-бітний покажчик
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
#ifdef PC_PORT
        // a bug of the original: before the first font there is no current one, and the write went to address 3
        // помилка оригіналу: до першого шрифту поточного немає, і запис ішов за адресою 3
        u16 clut = Clut_Upload(gFontClut, (s16)gFontVramX, (s16)gFontVramY);

        if (gCurFont != NULL) {
            gCurFont->clut = clut;
        }
#else
        gCurFont->clut = Clut_Upload(gFontClut, (s16)gFontVramX, (s16)gFontVramY);
#endif
        gFontVramY++;
    }
    i = gLastFontSlot + 1;
    if (i >= 4) {
        i = 0;
    }
    if (gFonts[i].used == 0) {
        slot = i;
    } else {
        for (i = 0; i < 4; i++) {
            if (gFonts[i].used == 0) {
                slot = i;
                break;
            }
        }
    }
    if (split != 0) {
        sprintf(path, gFmtPath2, gPathFonts, name);
        fd = File_OpenOnDevice(path, gFileDevice);
        if (fd < 0) {
            return -1;
        }
        if (File_ReadUnaligned(fd, (u8*)&hdr, 0x20, 0) != 0x20) {
            File_CloseFd(fd);
            return -1;
        }
        m = hdr.hdrSize;
        n = hdr.size - m;
        buf = Mem_Alloc(m, 1);
        if (buf == NULL) {
            File_CloseFd(fd);
            return -1;
        }
        *buf = hdr;
        size = m - 0x20;
        if (File_ReadUnaligned(fd, (u8*)buf + 0x20, size, 0) != size) {
            File_CloseFd(fd);
            return -1;
        }
        if ((img = Mem_Alloc(n, 1)) == NULL) {
            File_CloseFd(fd);
            return -1;
        }
        if (File_ReadUnaligned(fd, img, n, 0) != n) {
            File_CloseFd(fd);
            return -1;
        }
        File_CloseFd(fd);
        if (slot != -1) {
            gLastFontSlot = slot;
            gCurFont = &gFonts[slot];
            gCurFont->used = 1;
            gCurFont->file = buf;
            gCurFont->glyphs = (u8*)buf + buf->glyphs;
            gCurFont->hdr = img;
            if (gGameState->mode == 2) {
                MenuFont_UploadInF(slot);
            } else {
                Font_Upload(slot);
            }
            Mem_Free(img);
        }
    } else {
        sprintf(path, gFmtPath2, gPathFonts, name);
        if (File_LoadAllocOnDevice(path, gFileDevice, (void* P32*)&buf, &size, 0) < 0) {
            return 0;
        }
        if (slot != -1) {
            gLastFontSlot = slot;
            gCurFont = &gFonts[slot];
            gCurFont->used = 1;
            gCurFont->file = buf;
            gCurFont->glyphs = (u8*)buf + buf->glyphs;
            gCurFont->hdr = (u8*)buf + buf->hdrSize;
            if (show != 0) {
                if (gGameState->mode == 2) {
                    MenuFont_UploadInF(slot);
                } else {
                    Font_Upload(slot);
                }
            }
        }
    }
    if (gCurFont->used == 1) {
        gCurFont->maxW = 0;
        gCurFont->maxH = 0;
        for (i = 0; i < ((FontFile*)gCurFont->file)->count; i++) {
            g = gCurFont->glyphs + i * 11;
            if (g[3] > gCurFont->maxW) {
                gCurFont->maxW = g[3];
            }
            h = g[8];
            if (gCurFont->maxH < h) {
                gCurFont->maxH = h;
            }
        }
    }
    return slot;
}

// Zeroes gBackdropOn before GAME.BIN is read
// Обнуляє gBackdropOn перед читанням GAME.BIN
void GameBin_Reset(void) {
    gBackdropOn = 0;
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gFmtPath2);

// gamebin file section header
// Заголовок розділу файлу gamebin
typedef struct {
    /* 0x0 */ u16 ver;
    /* 0x2 */ u16 n;
    /* 0x4 */ s32 size;
} GameBinHdr;

void GameBin_HandleChunk(u16* p, u8* src);

// Reads data\gamebinN.dat (N — player count): the section table, the section of the current track and calls
// GameBin_HandleChunk for each data entry.
// Note: `val` is one variable in two roles (the number of bytes read and the entry offset in the loop); with a separate
// variable for the offset GCC loads tbl[i] into a0 instead of v0.
// Читає data\gamebinN.dat (N — кількість гравців): таблицю розділів, розділ поточної траси і для кожного запису даних
// викликає GameBin_HandleChunk.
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

    GameBin_Reset();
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
        GameBin_HandleChunk((u16*)(data + val), data + val + 4);
    }
    Mem_Free(data);
    Mem_Free(tbl);
}

// Hands a chunk of GAME.BIN to its handler by type *p
// Віддає блок GAME.BIN обробникові за типом *p
void GameBin_HandleChunk(u16* p, u8* src) {
    switch (*p) {
    case 0:
        break;
    case 1:
        SkyColors_Load((s32)p, src);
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
        Chunk6_Load((s32)p, src);
        break;
    case 8:
        ResChunk_LoadSolo(p, (s32)src);
        break;
    case 9:
        ResChunk_LoadOther(p, (s32)src);
        break;
    case 10:
        SkyGrid_Load(p, src);
        break;
    }
}

typedef struct {
    /* 0x0 */ s16 slot;
    /* 0x2 */ s16 unk2;
} PalSel;

extern s16 gRoadTpage;
extern PalSel gVramClears[12];
extern u16 gPalClutIds[12];

// Loads the palette file src: four TIM images (the first three go to VRAM slots 7, 6, 5 of the layout for the current
// player count; the page of the first one is kept in gRoadTpage), then 12 palettes of 16 colors into the grid cells
// chosen by gVramClears, with their CLUT ids in gPalClutIds. Offsets in the file become pointers in place
// Завантажує файл палітр src: чотири зображення TIM (перші три — у слоти VRAM 7, 6, 5 розкладки для поточної кількості
// гравців; сторінку першого збережено в gRoadTpage), далі 12 палітр по 16 кольорів у клітинки сітки, які обирає
// gVramClears, з їхніми CLUT у gPalClutIds. Зсуви у файлі на місці стають вказівниками
void Pal_LoadToVram(u16* p, u8* src) {
    Rect16 r;
    TIM_IMAGE img;
    s32 n = gGameState->numPlayers;
    s32* w = (s32*)src;
    s32 i;
    s32 k;
    s32 pal;

    for (i = 0, k = 7; i < 4; k--, i++) {
        w[i] += (s32)w;
        Tim_Load(&img, (u32*)(u32)w[i]);
        if (i != 3) {
            r.x = (gVramLayout[n - 1].slot[k].page & 0xF) << 6;
            r.y = gVramLayout[n - 1].slot[k].y + ((gVramLayout[n - 1].slot[k].page & 0x10) << 4);
            r.w = img.prect->w;
            r.h = img.prect->h;
            LoadImage(&r, img.paddr);
            if (i == 0) {
                gRoadTpage = (s16)(r.y & 0x100) >> 4 | (r.x & 0x3FF) >> 6 | (r.y & 0x200) << 2;
            }
        }
    }
    for (i = 0; i < 12; i++) {
        pal = ((s32*)src)[i + 8] += (s32)w;
        r.x = ((gVramLayout[n - 1].slot[gVramClears[i].slot].page & 0xF) << 6) +
              (gTexLayouts[n - 1].slot[gVramClears[i].slot].x +
               (s16)(i % gTexLayouts[n - 1].slot[gVramClears[i].slot].cols) *
                   gTexLayouts[n - 1].slot[gVramClears[i].slot].w);
        r.y = ((gVramLayout[n - 1].slot[gVramClears[i].slot].page & 0x10) << 4) +
              (gTexLayouts[n - 1].slot[gVramClears[i].slot].y +
               (s16)(i / gTexLayouts[n - 1].slot[gVramClears[i].slot].cols));
        r.w = 16;
        r.h = 1;
        LoadImage(&r, (u32*)(u32)pal);
        gPalClutIds[i] = (r.y << 6) | ((r.x >> 4) & 0x3F);
    }
}

typedef struct {
    /* 0x0 */ u8 u;
    /* 0x1 */ u8 v;
    /* 0x2 */ u16 nclut;
} TexPos;
extern TexPos gTexRectDefs[];
extern Rect16 gSunStripRect;

// Loads the file src of 11 texture rectangles into VRAM slot 13 of the layout for the current player count: position
// inside the page and palette count from gTexRectDefs, result in gTexRects (u/v/w/h in texels, texture page — the first
// one semi-transparent — and CLUT ids). Then clears the 32x1 strip gSunStripRect next to them
// Завантажує файл src з 11 текстурних прямокутників у слот VRAM 13 розкладки для поточної кількості гравців: місце на
// сторінці й кількість палітр — з gTexRectDefs, результат — у gTexRects (u/v/w/h у текселях, текстурна сторінка — перша
// напівпрозора — і CLUT). Далі очищає поруч смужку 32x1 gSunStripRect
void TexRects_Load(u16* p, u8* src) {
    Rect16 r;
    TIM_IMAGE img;
    s32 buf[16];
    s32* w;
    s32 n = gGameState->numPlayers;
    s32 i;
    s32 j;
    s32 k = 0;
    s32 pal;
    TexRect* e;

    for (i = 0; i < 11; i++) {
        e = &gTexRects[i];
        w = (s32*)src;
        w[i] += (s32)w;
        Tim_Load(&img, (u32*)(u32)w[i]);
        r.x = ((gVramLayout[n - 1].slot[13].page & 0xF) << 6) + gTexRectDefs[i].u;
        r.y = ((gVramLayout[n - 1].slot[13].page & 0x10) << 4) + gVramLayout[n - 1].slot[13].y + gTexRectDefs[i].v;
        r.w = img.prect->w;
        r.h = img.prect->h;
        e->u = gTexRectDefs[i].u * 4;
        e->v = ((gVramLayout[n - 1].slot[13].page & 0x10) << 4) + gVramLayout[n - 1].slot[13].y + gTexRectDefs[i].v;
        e->w = r.w * 4;
        e->h = img.prect->h;
        LoadImage(&r, img.paddr);
        if (i == 0) {
            e->tpage = ((r.y & 0x100) >> 4) | (s32)(((r.x & 0x3FF) >> 6) | 0x40U) | ((r.y & 0x200) << 2);
        } else {
            e->tpage = ((r.y & 0x100) >> 4) | ((r.x & 0x3FF) >> 6) | ((r.y & 0x200) << 2);
        }
        e->nclut = gTexRectDefs[i].nclut;
        for (j = 0; j < e->nclut; j++) {
            pal = ((s32*)src)[k + 22] += (s32)w;
            r.x = ((gVramLayout[n - 1].slot[13].page & 0xF) << 6) +
                  (gTexLayouts[n - 1].slot[13].x +
                   (k % gTexLayouts[n - 1].slot[13].cols) * gTexLayouts[n - 1].slot[13].w);
            r.y = ((gVramLayout[n - 1].slot[13].page & 0x10) << 4)
                  + (gTexLayouts[n - 1].slot[13].y + k / gTexLayouts[n - 1].slot[13].cols);
            r.w = 16;
            r.h = 1;
            LoadImage(&r, (u32*)(u32)pal);
            k++;
            e->clut[j] = (r.y << 6) | ((r.x >> 4) & 0x3F);
        }
    }
    gSunStripRect.x = ((gVramLayout[n - 1].slot[13].page & 0xF) << 6) + 12;
    gSunStripRect.y = ((gVramLayout[n - 1].slot[13].page & 0x10) << 4) + gVramLayout[n - 1].slot[13].y + 0x78;
    gSunStripRect.w = 0x20;
    gSunStripRect.h = 1;
    for (i = 15; i >= 0; i--) {
        buf[i] = 0;
    }
    LoadImage(&gSunStripRect, (u32*)buf);
}

// Takes the four colours of the screen gradient and draws it
// Бере чотири кольори градієнта екрана й малює його
void SkyColors_Load(s32 a, u8* c) {
    gSkyQuad[0x28] = c[0];
    gSkyQuad[0x29] = c[1];
    gSkyQuad[0x2A] = c[2];
    gSkyQuad[0x2C] = c[4];
    gSkyQuad[0x2D] = c[5];
    gSkyQuad[0x2E] = c[6];
    gSkyQuad[0x20] = c[8];
    gSkyQuad[0x21] = c[9];
    gSkyQuad[0x22] = c[0xA];
    gSkyQuad[0x24] = c[0xC];
    gSkyQuad[0x25] = c[0xD];
    gSkyQuad[0x26] = c[0xE];
    Screen_DrawGradient();
}

// Takes the fade tables (0x480 bytes) and the shade of objects; computes the shadow colour
// Бере таблиці затемнення (0x480 байтів) і затінення об'єктів; обчислює колір тіні
void SceneLight_SetFx(s32 a, u8* b) {
    SceneLight* d = &gSceneLight;
    u8* c = gFadeTables;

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

// Copies chunk 6 of GAME.BIN into gPathKeys
// Копіює блок 6 GAME.BIN у gPathKeys
void Chunk6_Load(s32 a, void* src) {
    Mem_Copy32(gPathKeys, src, 0x340);
}

// Resources for the modes without bits 0x18
// Ресурси для режимів без бітів 0x18
void ResChunk_LoadSolo(u16* p, s32 a) {
    s32 v = p[1] - 4;

    if (!(*(u32*)((u8*)gGameState + 4) & 0x18)) {
        Res_ParseChunks((u8*)(u32)a, v);
    }
}

// Resources for every mode except 8 (but with 0x2C)
// Ресурси для всіх режимів, крім 8 (але разом із 0x2C)
void ResChunk_LoadOther(u16* p, s32 a) {
    if ((*(u32*)&gGameState->raceMode & 0x18) != 8 || gGameState->raceMode == 0x2C) {
        Res_ParseChunks((u8*)(u32)a, p[1] - 4);
    }
}

// Takes the sky grid, if the chunk has the right size; otherwise there is none
// Бере сітку неба, якщо блок має правильний розмір; інакше сітки немає
void SkyGrid_Load(u16* p, void* src) {
    if (p[1] - 4 == 0x5F8) {
        Mem_Copy32(gSkyGrid, src, 0x5F8);
        gSkyGridOn = 1;
    } else {
        gSkyGridOn = 0;
    }
}

// gNearSnd entry (0x48 bytes)
// Запис gNearSnd (0x48 байтів)
typedef struct {
    /* 0x00 */ u8 pad0[0x14];
    /* 0x14 */ s32 pan;
    /* 0x18 */ u8 pad18[0x1C - 0x18];
    /* 0x1C */ s32 reverbPos;
    /* 0x20 */ u8 pad20[0x24 - 0x20];
    /* 0x24 */ s32 n0;
    /* 0x28 */ s32 n1;
    /* 0x2C */ u8 pad2C[0x48 - 0x2C];
} NearSndInit;

extern NearSndInit* P32 gNearSnd;
extern s32 gSndBank;
extern s32 gCommonSndBank;
extern s32 gAmbientBank;
extern void* P32 gSndBankBuf;
extern void* P32 gRaceSndBank;
extern void* P32 gSongSndBank;
extern Strm gSpeechStrm;
extern s32 gCountdownSnd;
extern s32 gMusicVolStep;

void AnimNoiz_ResetSlot(s32 i);
// Prepares race sound: resets the SPU, allocates entries gNearSnd, gEngineSnd and tables gNearSndChs (for one or two
// players), reads the header of "DATA\RASHNZ_E.DAT" and loads banks from it: the common one, gRaceSndBank, the bike
// sounds of the players (by unk48[i] / 9) and, in a mode with bit 1, random bank 6 or 7 (gSongSndBank). Opens the
// stream "DATA\AUDTAUNT.STR" (gSpeechStrm), resets slots gSndSlots and sets the music volume
// Готує звук гонки: скидає SPU, виділяє записи gNearSnd, gEngineSnd і таблиці gNearSndChs (на одного або двох
// гравців), читає заголовок «DATA\RASHNZ_E.DAT» і завантажує з нього банки: загальний, gRaceSndBank, звуки мотоциклів
// гравців (за unk48[i] / 9) і, у режимі з бітом 1, випадковий банк 6 або 7 (gSongSndBank). Відкриває потік
// «DATA\AUDTAUNT.STR» (gSpeechStrm), скидає слоти gSndSlots і задає гучність музики
void RaceSnd_Setup(void) {
    s32 h[8][3];
    s32 fd;
    u8* buf;
    s32 a;
    s32 b;
    s32 c;
    s32 i;

    a = gGameState->playerBike[0] / 9;
    c = 6;
    b = 0;
    Snd_SetReverbDepth(0, 0);
    Snd_ResetVoices();
    Snd_StopAll();
    Snd_ResetVoiceTables();
    if (gNearSnd == NULL) {
        gNearSnd = Mem_Alloc(gGameState->numPlayers * 0x48, 0);
        Mem_Set32(gNearSnd, 0, gGameState->numPlayers * 0x48);
    }
    if (gEngineSnd == NULL) {
        gEngineSnd = Mem_Alloc(gGameState->numPlayers * 0x84, 0);
        Mem_Set32(gEngineSnd, 0, gGameState->numPlayers * 0x84);
    }
    if (gNearSndChs[0] == 0) {
        gNearSndChs[0] = (s32)Mem_Alloc(0x160, 0);
        Mem_Set32((void*)(u32)gNearSndChs[0], 0, 0x160);
    }
    if (gGameState->numPlayers == 1) {
        gNearSnd[0].pan = 0x40;
        gNearSnd[0].n0 = 5;
        gNearSnd[0].n1 = 3;
        if (gGameState->raceMode == 0x21) {
            gNearSnd[0].n0--;
            gNearSnd[0].n1++;
        }
        AnimNoiz_ResetSlot(0);
    } else {
        if (gNearSndChs[1] == 0) {
            gNearSndChs[1] = (s32)Mem_Alloc(0x160, 0);
            Mem_Set32((void*)(u32)gNearSndChs[1], 0, 0x160);
        }
        gNearSnd[1].pan = 0x7F;
        gNearSnd[0].pan = 0;
        gNearSnd[0].n0 = 3;
        gNearSnd[0].n1 = 2;
        gNearSnd[1].n0 = 3;
        gNearSnd[1].n1 = 2;
        AnimNoiz_ResetSlot(0);
        AnimNoiz_ResetSlot(1);
    }
    fd = File_OpenOnDevice("DATA\\RASHNZ_E.DAT", gFileDevice);
    if (fd < 0) {
        return;
    }
    File_ReadUnaligned(fd, (u8*)h, 0x60, 0);
    if (gGameState->numPlayers == 1) {
        gSndBankBuf = Mem_Alloc(h[0][1], 0);
    } else {
        gSndBankBuf = Mem_Alloc(h[1][1], 0);
    }
    gRaceSndBank = Mem_Alloc(h[2][1], 0);
    gEngineSnd[0].buf = Mem_Alloc(h[a + 3][1], 0);
    if (gGameState->numPlayers == 2) {
        b = gGameState->playerBike[1] / 9;
        gEngineSnd[1].buf = Mem_Alloc(h[b + 3][1], 0);
    }
    c += (u8)GetRCnt(0xF2000002) >> 7;
    if (gGameState->raceMode & 1) {
        gSongSndBank = Mem_Alloc(h[c][1], 0);
    }
    buf = Mem_Alloc(0x40000, 0);
    if (gGameState->numPlayers == 1) {
        gSndBank = SndBank_LoadFd(fd, h[0], (SndBank* P32*)&gSndBankBuf, buf);
    } else {
        gSndBank = SndBank_LoadFd(fd, h[1], (SndBank* P32*)&gSndBankBuf, buf);
    }
    gCommonSndBank = SndBank_LoadFd(fd, h[2], (SndBank* P32*)&gRaceSndBank, buf);
    gEngineSnd[0].bank = SndBank_LoadFd(fd, h[a + 3], (SndBank* P32*)&gEngineSnd[0].buf, buf);
    if (gGameState->numPlayers == 2) {
        gEngineSnd[1].bank = SndBank_LoadFd(fd, h[b + 3], (SndBank* P32*)&gEngineSnd[1].buf, buf);
    }
    if (gGameState->raceMode & 1) {
        gAmbientBank = SndBank_LoadFd(fd, h[c], (SndBank* P32*)&gSongSndBank, buf);
    }
    gSpeechStrm.fd = File_OpenOnDevice("DATA\\AUDTAUNT.STR", gFileDevice);
    gSpeechStrm.pos = 0;
    gSpeechStrm.kind = 0x10;
    gSpeechStrm.base = 0;
    gSpeechStrm.end = File_SizeFd(gSpeechStrm.fd);
    gSpeechStrm.flags = 1;
    for (i = 0; i < 9; i++) {
        gSndSlots[i].bank = -1;
        gSndSlots[i].kind = -1;
        gSndSlots[i].state = 0;
    }
    Mem_Free(buf);
    Snd_SetReverb(1);
    File_CloseFd(fd);
    gCountdownSnd = 0;
    gMusicVolStep = 2;
    gAudioVol.music = (gMusicVolBase[0] * 7) >> 4;
}

// Reads a sound bank from the open file into buf, copies the header into *bank and waits until the SPU accepts it
// Читає банк звуків із відкритого файлу в buf, копіює заголовок у *bank і чекає, поки SPU його прийме
s32 SndBank_LoadFd(s32 fd, s32* h, SndBank* P32* bank, u8* buf) {
    s32 r = -1;
    s32 n = h[1] + h[2];

    if (*bank != NULL) {
        File_SeekFd(fd, h[0] + 0x60, 0);
        if (File_ReadUnaligned(fd, buf, n, 0) >= n) {
            Mem_Copy32(*bank, buf, h[1]);
            gSndBankUploaded = 0;
            r = Snd_LoadBank(*bank, (s32)(buf + h[1]), r, SndBank_OnUploaded, 0, 1);
            if (r > 0) {
                while (*(volatile s32*)&gSndBankUploaded == 0) {
                }
            }
        }
    }
    return r;
}

void EngineSnd_StopPlayer(s32 i);
// Frees the race's sound resources: samples and player buffers (gEngineSnd), tables gNearSndChs together with the
// sounds from gNearSnd, banks gSndSlots (except gSndBank), separate samples and buffers, closes file gSpeechStrm
// Звільняє звукові ресурси гонки: семпли й буфери гравців (gEngineSnd), таблиці gNearSndChs разом зі звуками з
// gNearSnd, банки gSndSlots (крім gSndBank), окремі семпли й буфери, закриває файл gSpeechStrm
void RaceSnd_Free(void) {
    s32 i;
    s32 j;

    if (gEngineSnd != NULL) {
        Snd_ReleaseSample(gEngineSnd[0].bank);
        Mem_Free(gEngineSnd[0].buf);
        if (gGameState->numPlayers == 2) {
            Snd_ReleaseSample(gEngineSnd[1].bank);
            Mem_Free(gEngineSnd[1].buf);
        }
        EngineSnd_StopPlayer(0);
        if (gGameState->numPlayers == 2) {
            EngineSnd_StopPlayer(1);
        }
        Mem_Free(gEngineSnd);
        gEngineSnd = NULL;
    }
    for (i = 0; i < 2; i++) {
        if (gNearSndChs[i] != 0 && gNearSnd != NULL) {
            for (j = 0; j < gNearSnd[i].n0 + gNearSnd[i].n1; j++) {
                NearSnd_Stop(j, i);
            }
            Mem_Free((void*)(u32)gNearSndChs[i]);
            gNearSndChs[i] = 0;
        }
    }
    if (gNearSnd != NULL) {
        Mem_Free(gNearSnd);
        gNearSnd = NULL;
    }
    for (i = 0; i < 9; i++) {
        if (gSndSlots[i].bank != gSndBank) {
            Snd_ReleaseSample(gSndSlots[i].bank);
            if (gSndSlots[i].buf != NULL) {
                Mem_Free(gSndSlots[i].buf);
            }
        }
        gSndSlots[i].bank = -1;
        gSndSlots[i].kind = -1;
        gSndSlots[i].state = 0;
        gSndSlots[i].buf = NULL;
    }
    Snd_ReleaseSample(gSndBank);
    Snd_ReleaseSample(gCommonSndBank);
    if (gAmbientBank >= 0) {
        Snd_ReleaseSample(gAmbientBank);
    }
    gSndBank = -1;
    gCommonSndBank = -1;
    gAmbientBank = -1;
    if (gSndBankBuf != NULL) {
        Mem_Free(gSndBankBuf);
        gSndBankBuf = NULL;
    }
    if (gRaceSndBank != NULL) {
        Mem_Free(gRaceSndBank);
        gRaceSndBank = NULL;
    }
    if (gSongSndBank != NULL) {
        Mem_Free(gSongSndBank);
        gSongSndBank = NULL;
    }
    File_CloseFd(gSpeechStrm.fd);
}


// Entry of the first table of ANIMNOIZ.DAT (12 bytes): ptr — offset from the start of the file, an address after
// loading
// Запис першої таблиці ANIMNOIZ.DAT (12 байтів): ptr — зміщення від початку файлу, після завантаження — адреса
typedef struct {
    /* 0x0 */ s32 unk0;
    /* 0x4 */ s32 count;
    /* 0x8 */ s32 ptr;
} AnimNoizEnt;

// Loads DATA\\ANIMNOIZ.DAT once (probably animation sounds: slots with a bank field are nearby) into gAnimNoiz and
// converts offsets into addresses: in the table of 12-byte entries (gSndLoops) and in the pointer table after it
// (gBikeSndIds; its size is in the entry that follows the first table); zero offsets stay zero
// Завантажує DATA\\ANIMNOIZ.DAT один раз (імовірно, звуки анімацій: поруч слоти з полем банку) у gAnimNoiz і
// перетворює зміщення на адреси: у таблиці 12-байтових записів (gSndLoops) і в таблиці покажчиків після неї
// (gBikeSndIds; її розмір — у записі, що йде за першою таблицею); нульові зміщення лишаються нульовими
void AnimNoiz_Load(void) {
    void* P32 buf;
    s32 size;
    s32 d;
    AnimNoizEnt* e;
    s32 q;
    s32 n;

    if (gAnimNoiz == NULL && File_LoadAllocOnDevice("DATA\\ANIMNOIZ.DAT", gFileDevice, &buf, &size, 0) > 0) {
        d = (s32)buf;
        n = ((AnimNoizEnt*)(u32)d)->count;
        gAnimNoiz = (void*)(u32)d;
        gSndLoops = d + 8;
        for (e = (AnimNoizEnt*)(u32)(d + 8); (s32)e < d + n + 8; e++) {
            if (e->ptr != 0) {
                e->ptr += (s32)gAnimNoiz;
            }
        }
        n = e->count;
        q = gBikeSndIds = (s32)e + 8;
        for (; q < (s32)e + n + 8; q += 4) {
            if (*(s32*)(u32)q != 0) {
                *(s32*)(u32)q += (s32)gAnimNoiz;
            }
        }
    }
}

// Frees buffer gAnimNoiz and resets its state
// Звільняє буфер gAnimNoiz і скидає його стан
void RaceSnd_FreeLoopBuf(void) {
    if (gAnimNoiz != NULL) {
        Mem_Free(gAnimNoiz);
        gAnimNoiz = NULL;
    }
    gBikeSndIds = 0;
    gSndLoops = 0;
}

// Stops all engine and skid sounds of player i
// Зупиняє всі звуки двигуна й заносу гравця i
void EngineSnd_StopPlayer(s32 i) {
    EngineSnd* e = (EngineSnd*)&gEngineSnd[i];

    if (e->started != 0) {
        Sfx_Stop(e->hEngine);
        Sfx_Stop((s32)e->hIdle);
        Sfx_Stop((s32)e->hLoopB);
        Sfx_Stop((s32)e->hLoopA);
        Sfx_Stop((s32)e->hLow);
        Sfx_Stop(e->hSkid1);
        Sfx_Stop(e->hSkid2);
        e->started = 0;
        Sfx_SetPitchLFO((s32)e->hLoopA, 0);
    }
}

// Stops all sounds of the race
// Зупиняє всі звуки гонки
void RaceSnd_Stop(void) {
    s32 i;

    if (gEngineSnd != NULL) {
        EngineSnd_StopPlayer(0);
        if (gGameState->numPlayers == 2) {
            EngineSnd_StopPlayer(1);
        }
    }
    for (i = 0; i < 8; i++) {
        if (gNearSndChs[0] != 0) {
            NearSnd_Stop(i, 0);
            if (gGameState->numPlayers == 2) {
                NearSnd_Stop(i, 1);
            }
        }
    }
    gLastPassSfxTime = gGameState->time;
    Snd_StopAll();
    Snd_ResetVoiceTables();
    RaceSnd_FreeLoopBuf();
}

// Resets sound slot i: fields of gEngineSnd[i] (unk10–unk28, bank) and gNearSnd[i].unk1C = -1, and the first s16 field
// of all n0 + n1 entries of table gNearSndChs[i] (step 0x2C) = 0xE0.
// Скидає слот звуку i: поля gEngineSnd[i] (unk10–unk28, bank) і gNearSnd[i].unk1C = -1, а перше поле s16 усіх
// n0 + n1 записів таблиці gNearSndChs[i] (крок 0x2C) = 0xE0.
void AnimNoiz_ResetSlot(s32 i) {
    s32 k = 0;
    s32 j = 0;
    EngineSnd* s = gEngineSnd;
    NearSndInit* c = gNearSnd;
    NearSndInit* d;
    s32* tbl;
    s32* t;
    s32 mark;

    s[i].hLow = -1;
    s[i].hEngine = -1;
    s[i].hIdle = -1;
    s[i].hSkid1 = -1;
    s[i].hSkid2 = -1;
    s[i].bank = -1;
    c[i].reverbPos = -1;
    d = &c[i];
    tbl = gNearSndChs;
    t = tbl + i;
    mark = 0xE0;
    for (; j < d->n0 + d->n1; j++) {
        *(s16*)(u32)(k + *t) = mark;
        k += 0x2C;
    }
}

// First part of loading: buffers and empty tables of the race modules
// Перша частина завантаження: буфери й порожні таблиці модулів гонки
void Race_InitModules(void) {
    s32 i;
    u8* p;

    gGameState->mode = 3;
    Sfx_Pause(1);
    SpuStrm_Pause(1);
    ((void (*)(s32))ModelVar_LoadAll)(0x100);
    ModelSets_Init();
    ObjDraw_Init();
    Ot_Alloc();
    Ptx_Init();
    Race_InitOT();
    Strips_Alloc();
    for (i = 0, p = gItemCounters; i < 6; i++, p += 36) {
        Mem_Set32(p, 0, 8);
    }
    Fonts_InitRace();
    Cheat_Reset();
    Frame_InitState();
    RaceInit_Stub();
    Blk_Init();
}

// Second part of loading: models, GAME.BIN, sky, sounds, dashboard, font and strings
// Друга частина завантаження: моделі, GAME.BIN, небо, звуки, приладова панель, шрифт і рядки
void Race_LoadData(void) {
    Models_LoadForLevel(gGameState->difficulty);
    GameBin_Load();
    RaceModels_Load(gGameState->course);
    Sky_Init();
    RaceSnd_Setup();
    Dash_LoadCsv();
    gGameFont = Font_Load("gamefont.pfn", 1, 1);
    StrTbl_Load("gamestrg.loc", 0);
    EnvFile_Load();
}

extern s32 gRaceTimerStart;
extern s32 gRaceTimeUnused;
extern s32 gRaceTimeLimit;
extern s32 gTimeLimitsB[];
extern s32 gTimeLimitsA[];
extern s32 gTimeLimitC;
extern s32 gTimeLimitD;
extern char gPathFight[];
extern char gPathRoad[];
u8* BinTbl_LoadReloc(char* name);
void StreamGrf_Load(void);
void HazardSfx_Select(s32 k);
void Hazard_SetupStarts(void);
void Race_Prepare(void);
// Prepares the race: resets the timers and sets the time limit gRaceTimeLimit (frames, × 300) by mode, loads the
// tables, the map and hazards, fills the instance pool, computes gGameState->numPads (1–2 per player depending on the
// model flags, with gDemoMode or above 2 — 4), places the players and cameras
// Готує гонку: скидає таймери й задає ліміт часу gRaceTimeLimit (кадри, × 300) за режимом, завантажує таблиці, карту й
// перешкоди, заповнює пул екземплярів, рахує gGameState->numPads (1–2 за гравця залежно від прапорців моделі, з
// gDemoMode або понад 2 — 4), розставляє гравців і камери
void Race_InitWorld(void) {
    s32 n;

    gRaceTimerStart = 0;
    gRaceTimeUnused = 0;
    gRaceTimeLimit = 0;
    gGameState->frame = 0;
    if (gGameState->raceMode & 1) {
        if (gGameState->raceMode & 0x10) {
            gRaceTimeLimit = gTimeLimitsB[gGameState->difficulty] * 300;
        } else {
            gRaceTimeLimit = gTimeLimitsA[gGameState->difficulty] * 300;
        }
    }
    if (gGameState->raceMode == 0x24) {
        gRaceTimeLimit = gGameState->timeLimit * 300;
    }
    if (gGameState->raceMode == 0x21) {
        gRaceTimeLimit = gTimeLimitC * 300;
    }
    if (gGameState->raceMode == 0x2C) {
        gRaceTimeLimit = gTimeLimitD * 300;
    }
    DmPool_Init((u8*)&gInstPool);
    gAnimGrps = (AnimGrp*)BinTbl_LoadReloc(gPathFight);
    StreamGrf_Load();
    TrkData_Load((s32)gPathRoad);
    Race_OpenStreams();
    Race_StartStreams();
    StartPos_Set(gRaceCfg.start->id, gRaceCfg.start->pos, gRaceCfg.start->dir);
    Race_Prepare();
    if (gGameState->raceMode & 0x10) {
        n = 1;
        HazardSfx_Select(0);
    } else {
        n = Hazard_PickPair();
        HazardSfx_Select(n);
    }
    Hazard_Load(n);
    InstPool_Init(&gInstPool, gNumPassengers + gHasPool23C * 4 + (gGameState->raceMode == 8 ? 2 : 1) +
                                  (gGameState->raceMode == 0x2C ? 4 : 0));
    if (gDemoMode != 0) {
        gGameState->numPads = 4;
    } else {
        gGameState->numPads =
            ((gPlayer1Racer->model->modelBits & 0x10) && !(gPlayer1Racer->partner->model->modelBits & 0x40)) + 1 +
            (gPlayer2Racer != NULL
                 ? ((gPlayer2Racer->model->modelBits & 0x10) && !(gPlayer2Racer->partner->model->modelBits & 0x40)) + 1
                 : 0);
        if (gGameState->numPads > 2) {
            gGameState->numPads = 4;
        }
    }
    if (!(gGameState->raceMode & 0x10)) {
        Hazard_SetupStarts();
    }
    Replay_SetRacer(0, (s32)gPlayer1Racer);
    Replay_SetRacer(1, (s32)gPlayer2Racer);
    SunFlare_Init();
    Cam_InitDefault(0);
    if (gGameState->numPlayers >= 2) {
        Cam_InitDefault(1);
    }
}

void TrkData_Unload(s32 a);
void LoadBar_LoadText(void);

void Fonts_FreeRace(void);
void RaceData_Free(void);
void RaceCfg_Free(void);
void Hazards_Free(void);
// Unloads the race: stops the players' channels, frees the resources of the track modules; in modes 2 and 5 prepares
// the loading bar
// Вивантажує гонку: зупиняє канали гравців, звільняє ресурси трасових модулів; у режимах 2 і 5 готує смугу завантаження
void Race_Unload(void) {
    u32 i;

    for (i = 0; i < gGameState->numPads; i++) {
        Pad_SetVibrationB(i, -1, 0);
        Pad_SetVibrationA(i, -1, 0);
    }
    Blk_FreeBufs();
    RaceFree_Stub1();
    Mem_Free(gAnimGrps);
    TrkData_Unload(0);
    RaceCfg_Free();
    Hazards_Free();
    RaceData_Free();
    InstPool_Free(&gInstPool);
    ModelSets_FreeAll();
    VertTbl_Free();
    Disp_FreeBufs();
    Strips_Free();
    Sky_Free();
    RaceFree_Stub2();
    RaceFree_Stub3();
    Fonts_FreeRace();
    Font_FreeStrings();
    RaceSnd_Stop();
    RaceSnd_Free();
    StreamGrf_Free();
    if (gGameState->mode == 5 || gGameState->mode == 2) {
        LoadBar_LoadText();
        LoadBar_Init(2);
        gPanoState->seg = -1;
        gPanoState->pos = -1;
    }
}

// Loads the race
// Завантажує гонку
void Race_Load(void) {
    gGameState->warmUp = 1;
    gHasPool23C = !(*(u32*)((u8*)gGameState + 4) & 0x18);
    Frame_ResetClock();
    Race_InitModules();
    Race_LoadData();
    Race_InitWorld();
    Hud_InitPlayers();
    Frame_InstallVSync();
}

// Resets the frame flags
// Скидає прапорці кадру
void Frame_InitState(void) {
    gHudOt = 0;
    gCreditWin = 1;
    gRecordMsg = 0;
}

// Prepares the font table and the place for fonts in VRAM
// Готує таблицю шрифтів і місце для них у VRAM
void Fonts_InitRace(void) {
    s32 i;

    if (gFontsLoaded == 0) {
        GameState* gs;

        gFontsLoaded = 1;
        for (i = 0; i < 4; i++) {
            gFonts[i].used = 0;
            gFonts[i].file = NULL;
        }
        gCurFont = 0;
        gLastFontSlot = 0;
        gClutNext = 0;
        gStrings = NULL;
        gStrTbl = 0;
        gs = gGameState;
        gFontVramX = (gVramLayout[gs->numPlayers - 1].slot[19].page & 0xF) << 6;
        {
            u8* e = (u8*)gVramLayout + (gs->numPlayers - 1) * 0x58;
            s32 hi = e[0x4E];
            s32 lo = e[0x4D];

            gFontClutX = 0x3C0;
            gFontClutY = 0x100;
            gFontVramY = lo + ((hi & 0x10) << 4);
        }
    }
}

// Frees the race fonts and strings
// Звільняє шрифти й рядки гонки
void Fonts_FreeRace(void) {
    s32 i;

    if (gFontsLoaded != 0) {
        for (i = 0; i < 4; i++) {
            Font_Free(i);
        }
        gCurFont = 0;
        gLastFontSlot = 0;
        gStrings = 0;
        gClutNext = 0;
    }
    Font_FreeStrings();
    gFontsLoaded = 0;
}

// Loads string table "<directory><name>" and converts offsets into pointers
// Завантажує таблицю рядків «<каталог><name>» і перетворює зміщення на вказівники
void StrTbl_Load(char* name, s32 a) {
    static const char fmt[8] = "%s%s\0\b\0("; // the tail after NUL is garbage from the original's rodata / хвіст після NUL — сміття з rodata оригіналу
    char path[0x80];
    s32 size;

    sprintf(path, fmt, gPathFonts, name);
    if (File_LoadAllocOnDevice(path, gFileDevice, (void* P32*)&gStrTbl, &size, 0) >= 0) {
        u8* b = (u8*)(u32)gStrTbl;
        void* P32* t = (void* P32*)(b + (*(s32*)(b + 0x10) + 0x10));
        s32 i;

        for (i = 0; i < *(s32*)(b + 0x20); i++) {
            t[i] = (u8*)t[i] + (s32)(b + *(s32*)(b + 0x10));
        }
        gStrings = t;
    }
}

extern s8 gDrawBufNo;
extern s32 gFrameShown;
extern u32 gSkyOts[2][2][5];
extern u32 gFlareOts[2][2];
extern u32 gHudOts[2][12];
extern u32* P32 gSkyOt;
extern u32* P32 gFlareOt;
extern u32* P32 gFrontOt[2];
extern u32* P32 gPlayerHudOt[2];

// Clears the ordering tables of both frame buffers and sets the pointers to the current buffer gDrawBufNo (0)
// Очищає таблиці впорядкування обох буферів кадру й налаштовує покажчики на поточний буфер gDrawBufNo (0)
void Race_InitOT(void) {
    s32 i;
    s32 j;
    u32* ot;

    gDrawBufNo = 0;
    gFrameShown = 0;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            ClearOTagR(gSkyOts[j][i], 5);
            ClearOTagR(&gFlareOts[j][i], 1);
        }
    }
    gSkyOt = gSkyOts[gDrawBufNo][0];
    gFlareOt = gFlareOts[gDrawBufNo];
    ClearOTagR(gHudOts[0], 12);
    ClearOTagR(gHudOts[1], 12);
    gDrawBuf = (DrawBuffer*)(ot = gHudOts[gDrawBufNo]);
    gFrontOt[0] = ot + 10;
    gFrontOt[1] = ot + 9;
    gPlayerHudOt[0] = ot + 8;
    gPlayerHudOt[1] = ot + 7;
}

// In mode 0x20 copies Rec8 entries into gRacerProfiles: [0] — from the first gPlayerRecs entry, [2..17] — from
// gSave.rec
// У режимі 0x20 копіює записи Rec8 у gRacerProfiles: [0] — із першого запису gPlayerRecs, [2..17] — з gSave.rec
void Career_RestoreRecs(void) {
    s32 i;
    PlayerRec* r;

    if (gSave.mode == 0x20) {
        r = gPlayerRecs;
        gRacerProfiles[0].rec.a = r->rec.a;
        gRacerProfiles[0].rec.b = r->rec.b;
        gRacerProfiles[0].rec.c = r->rec.c;
        gRacerProfiles[0].rec.d = r->rec.d;
        for (i = 0; i < 16; i++) {
            gRacerProfiles[i + 2].rec.a = gSave.rec[i].a;
            gRacerProfiles[i + 2].rec.b = gSave.rec[i].b;
            gRacerProfiles[i + 2].rec.c = gSave.rec[i].c;
            gRacerProfiles[i + 2].rec.d = gSave.rec[i].d;
        }
    }
}

// Name i from table k of rider files (9 bytes each)
// Назва i з таблиці k файлів гонщиків (по 9 байтів)
u8* RiderModel_Name(s32 k, s32 i) {
    u8* r = NULL;

    switch (k) {
        case 0:
            r = &gRiderModelNames[i * 9];
            break;
        case 1:
            r = &gRiderModelNames2[i * 9];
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

// Parses an integer from string s: *out = atoi(s); if the result is 0 and the string has no digit "0", returns NULL;
// otherwise returns a pointer to the character after the number. The minus sign and the first digit are skipped in
// separate branches: in the original the parsed value is still needed after strchr
// Розбирає ціле число з рядка s: *out = atoi(s); якщо вийшов 0, а цифри «0» у рядку немає, повертає NULL; інакше
// повертає покажчик на символ після числа. Мінус і перша цифра пропускаються в окремих гілках: в оригіналі розібране
// значення потрібне й після strchr
char* Str_ParseInt(char* s, s32* out) {
    s32 v;
    char* p;

    *out = atoi(s);
    v = *out;
    if (v == 0 && strchr(s, '0') == NULL) {
        return NULL;
    }
    p = s;
    while ((u8)(*p - '0') >= 10 && *p != '-') {
        p++;
    }
    if (v < 0) {
        p++;
    } else {
        p++;
    }
    while ((u8)(*p - '0') < 10) {
        p++;
    }
    return p;
}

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

// Remembers the profile of a police racer in gCopState
// Запам'ятовує профіль поліцейського в gCopState
void CopProfile_Store(Racer* r) {
    u8* d;

    if (r == NULL) {
        return;
    }
    if (r->id < gGameState->numPlayers) {
        return;
    }
    if ((r->slot->classRank & 0xF) != 2) {
        return;
    }
    d = (u8*)gCopState;
    d[0x13] = 1;
    d[0xC] = r->slot->stats[0];
    d[0xD] = r->slot->stats[1];
    d[0xF] = r->slot->stats[3];
    d[0xE] = r->slot->stats[2];
    d[0x10] = r->slot->mood;
    d[0x11] = r->slot->combo;
    d[0x12] = r->slot->unk24;
    d[0x16] = r->slot->weapon;
    *(u16*)(d + 0x14) = (u16)r->slot->weaponMask;
    *(s32*)(d + 8) = *(s32*)(*(u8* P32*)((u8*)r + 0x22C) + 0xE0);
    *(s32*)(d + 0x18) = 0;
}

// Copies three values of the global file at offset off into gClassSpeedScale
// Копіює три значення глобального файлу зі зміщення off у gClassSpeedScale
void Globals_LoadSpawnTimes(u8* p, s32 off) {
    Mem_Copy32(gClassSpeedScale, p + off, 0xC);
}

// gRacerClasses entry (0x24 bytes; in vlc.c the same array is described by fields 0x18..0x20)
// Запис gRacerClasses (0x24 байти; у vlc.c той самий масив описано полями 0x18..0x20)
typedef struct {
    u8 pad0[6];
    s8 unk6;
    s8 unk7;
    u8 pad8[0x13 - 0x8];
    s8 unk13;
    s8 unk14[2];
    s8 unk16[2];
    u8 pad18[0x24 - 0x18];
} RacerClass;
extern RacerClass gRacerClasses[];

extern u8 gMaxVisibleRivals[];
extern u8 gAttackWeights[];
extern u8 gPassTuning[];
extern s32 gTimeLimitC;
extern s32 gTimeLimitD;
extern u8 gRemountMin[];
extern u8 gRemountMax[];
extern u8 gApproachCfg[];
extern u16 gCheckpoints[];
extern u8 gBotAvoidDist[];
extern u8 gRivalStartFrames[];
extern u8 gStartBoostTime[];
extern u8 gBotPairGap[];
extern u8 gAiSpeedGap[];
extern u8 gHitDamageScale[];
extern u8 gAttackSpeedShare[];
extern u8 gHudRouteLimits[];
extern u8 gWaitSpeed[];
extern s32 gCopModeSpeed[];
extern s32 gWaitSpeedRolling[];
extern s32 gCopModeSpeedRolling[];
extern u8 gBlinkPeriod[];
extern u8 gBlinkStartDelay[];
extern u8 gBlinkMaxCount[];
extern s32 gTimeLimitsA[];
extern s32 gTimeLimitsB[];
extern u8 gRiderLossDist[];
extern u8 gHitRanges[];
extern u8 gGlobalsUnusedA[];
extern u8 gCopTimeLimits[];
extern u8 gCopSpawnDists[];
extern u8 gCopJunctionChance[];
extern u8 gCopSpeeds[];
extern u8 gGlobalsUnusedB[];
extern u8 gCopWaitLimits[];
extern u8 gCopStartLimits[];
extern u8 gBotPlaceGap[];
extern u8 gBotSlowTblA[];
extern u8 gBotSlowTblB[];
extern u8 gCopStartPlaces[];
extern u8 gAttitudeWeights[];
extern u8 gRelationWeights[];
extern u8 gRelationBits[];
extern u8 gWobbleTbl[];
extern u8 gWobbleIds[];
extern u8 gBotCatchUp[];
extern char gMsgSizeMismatch[];
extern char gMsgBadGlobals[];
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

    sprintf(path, "%sGLOBALS.BI", gPathGlobals);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        printf(gMsgCannotOpen, path);
    } else {
        if (File_ReadUnaligned(fd, buf, 0xAAC, 0) != 0xAAC) {
            printf(gMsgSizeMismatch, path);
        }
        File_CloseFd(fd);
    }
    p = buf;
    Mem_Copy32(gMaxVisibleRivals, p, 4);
    p += 4;
    Mem_Copy32(gAttackWeights, p, 8);
    p += 8;
    Mem_Copy32(gPassTuning, p, 80);
    p += 80;
    Mem_Copy32(gRacerClasses, p, 108);
    p += 108;
    Mem_Copy32(&gTimeLimitC, p, 4);
    p += 4;
    Mem_Copy32(&gTimeLimitD, p, 4);
    p += 4;
    Mem_Copy32(gRemountMin, p, 4);
    p += 4;
    Mem_Copy32(gRemountMax, p, 4);
    p += 4;
    Mem_Copy32(gApproachCfg, p, 4);
    p += 4;
    Mem_Copy32(gCheckpoints, p, 20);
    p += 20;
    Mem_Copy32(gBotAvoidDist, p, 12);
    p += 12;
    Mem_Copy32(gRivalStartFrames, p, 36);
    p += 36;
    Mem_Copy32(gStartBoostTime, p, 36);
    p += 36;
    Mem_Copy32(gBotPairGap, p, 36);
    p += 36;
    Mem_Copy32(gAiSpeedGap, p, 12);
    p += 12;
    Mem_Copy32(gHitDamageScale, p, 12);
    p += 12;
    Mem_Copy32(gAttackSpeedShare, p, 12);
    p += 12;
    Mem_Copy32(gHudRouteLimits, p, 12);
    p += 12;
    Mem_Copy32(gWaitSpeed, p, 12);
    p += 12;
    Mem_Copy32(gCopModeSpeed, p, 12);
    p += 12;
    Mem_Copy32(gWaitSpeedRolling, p, 12);
    p += 12;
    Mem_Copy32(gCopModeSpeedRolling, p, 12);
    p += 12;
    Mem_Copy32(gBlinkPeriod, p, 12);
    p += 12;
    Mem_Copy32(gBlinkStartDelay, p, 12);
    p += 12;
    Mem_Copy32(gBlinkMaxCount, p, 12);
    p += 12;
    Mem_Copy32(gTimeLimitsA, p, 12);
    p += 12;
    Mem_Copy32(gTimeLimitsB, p, 12);
    p += 12;
    Mem_Copy32(gRiderLossDist, p, 12);
    p += 12;
    Mem_Copy32(gHitRanges, p, 24);
    p += 24;
    Mem_Copy32(gGlobalsUnusedA, p, 24);
    p += 24;
    Mem_Copy32(gCopTimeLimits, p, 24);
    p += 24;
    Mem_Copy32(gCopSpawnDists, p, 12);
    p += 12;
    Mem_Copy32(gCopJunctionChance, p, 24);
    p += 24;
    Mem_Copy32(gCopSpeeds, p, 12);
    p += 12;
    Mem_Copy32(gGlobalsUnusedB, p, 12);
    p += 12;
    Mem_Copy32(gCopWaitLimits, p, 12);
    p += 12;
    Mem_Copy32(gCopStartLimits, p, 12);
    p += 12;
    Mem_Copy32(gBotPlaceGap, p, 12);
    p += 12;
    Mem_Copy32(gBotSlowTblA, p, 12);
    p += 12;
    Mem_Copy32(gBotSlowTblB, p, 12);
    p += 12;
    Mem_Copy32(gCopStartPlaces, p, 12);
    p += 12;
    if (gDemoMode != 0) {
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
    Mem_Copy32(gBotCatchUp, p + k, 0x3C);
    p += 0x780;
    Mem_Copy32(gAttitudeWeights, p, 8);
    p += 8;
    Mem_Copy32(gRelationWeights, p, 8);
    p += 8;
    Mem_Copy32(gRelationBits, p, 4);
    p += 4;
    Mem_Copy32(gWobbleTbl, p, 40);
    p += 40;
    Mem_Copy32(gWobbleIds, p, 20);
    p += 20;
    if (p != buf + 0xAAC) {
        printf(gMsgBadGlobals);
    }
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gMsgCannotOpen);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gMsgSizeMismatch);

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gMsgBadGlobals);

// Reads 0x6C0 bytes of "<directory>LEVEL<N>.BI" (N = gGameState->difficulty + 1) into buf of size size
// Читає 0x6C0 байтів «<каталог>LEVEL<N>.BI» (N = gGameState->difficulty + 1) у buf розміром size
void Level_LoadBi(u8* buf, s32 size) {
    char path[0x18];
    s32 fd;

    sprintf(path, "%sLEVEL%ld.BI", gPathGlobals, gGameState->difficulty + 1);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        printf(gMsgCannotOpen, path);
        return;
    }
    if (size < 0x6C0) {
        printf("Not enough memory for reading %s\n", path);
    } else {
        File_ReadUnaligned(fd, buf, 0x6C0, 0);
    }
    File_CloseFd(fd);
}

extern u8 gSaveOptFlags;
// Sets up entry r->slot (ObjSlotInfo) and the models of r: first default values, then, if tbl ≠ NULL and entry tbl[k
// * 64] has number k, reads bytes and blocks from it (Mem_Copy32), including the palette numbers in bits 12–17 of word
// 0x24 of r and r->model (checks offset 0x36). flag (by k and the game mode) enables fields 0x2C–0x30. Gives opponents
// of type 2 a random unk26 0..7
// Налаштовує запис r->slot (ObjSlotInfo) і моделі r: спершу типові значення, потім, якщо tbl ≠ NULL і запис tbl[k *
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
        if ((!(gGameState->raceMode & 0x20) && gGameState->raceMode != 1 && gGameState->raceMode != 8) ||
            (gSaveOptFlags & 8) || (gGameState->difficulty == 0 && (gGameState->raceFlags & 1))) {
            flag = 1;
        }
    }
    r->slot->nameStr = 0;
    r->slot->unk8 = 0x10000;
    r->model->mass = 0x4B0000;
    r->slot->stats[0] = r->slot->stats[1] = 0x80;
    r->slot->stats[3] = r->slot->stats[2] = 0x80;
    r->slot->mood = 0xFF;
    r->slot->combo = 0x70;
    r->slot->moodPeriod = 4;
    r->slot->unk45 = 0x7B;
    Mem_Set32(r->slot->attackCodes, 0x20, 8);
    r->slot->attack = 0x20;
    r->slot->unk24 = 0xFF;
    r->slot->unk46 = 0x1F;
    r->slot->unk47 = 0x1F;
    if (flag) {
        r->slot->weaponUses = 0;
        r->slot->weapon = 9;
        r->slot->weaponMask = 0x600;
        r->slot->weaponCounts = 0;
    }
    Mem_Set32(r->slot->attitude, 0, 0x14);
    if (tbl != NULL) {
        p = tbl + k * 64;
        if (k == (s8)*p) {
            p += 4;
            r->slot->nameStr = *p++;
            r->slot->classRank = *p++;
            c = *p++;
            r->slot->moodPeriod = *p++;
            Mem_Copy32(&r->slot->unk8, p, 4);
            p += 4;
            Mem_Copy32(&r->model->mass, p, 4);
            p += 4;
            Mem_Copy32(r->slot->stats, p, 4);
            p += 4;
            r->slot->mood = c;
            Mem_Copy32(r->slot->attitude, p, 0x14);
            p += 0x14;
            if (flag) {
                Mem_Copy8(&r->slot->weaponMask, p, 2);
                p += 2;
            } else {
                p += 2;
            }
            r->slot->unk24 = *p++;
            r->slot->unk45 = *p++;
            Mem_Copy32(r->slot->attackCodes, p, 8);
            p += 9;
            r->slot->combo = *p++;
            if (p != tbl + k * 64 + 0x36) {
                printf("ERROR: PALETTE IDs NOT AT THE EXPECTED OFFSET\n");
            }
            r->palette = *p++;
            r->model->palette = *p++;
            Mem_Copy32(&r->scale, p, 4);
            Mem_Copy32(&r->model->scale, p + 4, 4);
        }
    }
    r->slot->moodTime = 0;
    r->slot->finishTime = 0;
    r->slot->place = 0;
    r->slot->flags = 0;
    r->slot->unk25 = r->slot->unk24;
    r->slot->stats[3] = r->slot->stats[1];
    r->slot->stats[2] = r->slot->stats[1];
    r->slot->attack = r->slot->attackCodes[0];
    if (r->id >= gGameState->numPlayers && (r->slot->classRank & 0xF) == 2) {
        r->slot->nameStr = Rand_Next() & 7;
    }
}

extern u8 gAttitudeSlots[];
extern u8 gAttitudeOwners[];
#define CLAMP15(v) ((v) + ((((v) + 15) >> 31) & (-15 - (v))) + (((15 - (v)) >> 31) & (15 - (v))))
// Racer's attitude to the others (tentative name): updates bytes unk10[] of entry r->slot (one for each of the 18
// entries of gRacerProfiles). For a player (unkAC < numPlayers) outside a mode with bit 1 copies byte 0x24 of entry k *
// 8 +
// 2 into unk24 and unk25 if gAttitudeOwners there is not 0x1F.
// For the rest shifts the values for the players and for entries 2..17 by constants from gRacerClasses[k] (k — the low
// 4 bits of unk1), clamping them to -15..15, and in mode 0x2C sets 0, 15 or -15. At the end writes -0x80 into its own
// byte gAttitudeSlots[unkAC]
// Ставлення гонщика до інших (назва умовна): оновлює байти unk10[] запису r->slot (по одному на кожен із 18 записів
// gRacerProfiles). Для гравця (unkAC < numPlayers) поза режимом із бітом 1 копіює байт 0x24 запису k * 8 + 2 у unk24 і
// unk25, якщо gAttitudeOwners там не 0x1F.
// Для решти зсуває значення для гравців і для записів 2..17 на сталі з gRacerClasses[k] (k — молодші 4 біти unk1),
// обмежуючи їх до -15..15, а в режимі 0x2C ставить 0, 15 або -15. Наприкінці пише -0x80 у свій байт
// gAttitudeSlots[unkAC]
void Racer_AdjustGangAttitudes(Racer* r) {
    ObjSlotInfo* info;
    u32 i;
    s32 k;
    s32 m;

    i = 0;
    if (r->id < gGameState->numPlayers) {
        ObjSlotInfo* s;

        if (gGameState->raceMode & 1) {
            return;
        }
        s = r->slot;
        k = s->classRank & 0xF;
        if (gAttitudeOwners[k * 8 + 2] == 0x1F) {
            return;
        }
        s->unk25 = s->unk24 = gRacerProfiles[k * 8 + 2].unk24;
    } else {
        if (gGameState->raceMode & 4) {
            m = 1;
        } else {
            m = (gGameState->raceMode & 1) << 1;
        }
        do {
            info = r->slot;
            k = info->classRank & 0xF;
            if (k == (gRacerProfiles[i].classRank & 0xF)) {
                if (gGameState->raceMode == 0x2C) {
                    info->attitude[i] = 0;
                    continue;
                }
                if (m == 1) {
                    info->attitude[i] = 15;
                    continue;
                }
                info->attitude[i] = CLAMP15(info->attitude[i] + gRacerClasses[k].unk7);
            } else if ((gRacerProfiles[i].classRank & 0xF) != 2) {
                if (gGameState->raceMode == 0x2C) {
                    info->attitude[i] = 15;
                    continue;
                }
                info->attitude[i] = CLAMP15(info->attitude[i] + gRacerClasses[k].unk6);
            } else {
                info->attitude[i] = CLAMP15(info->attitude[i] + gRacerClasses[k].unk13);
            }
        } while (++i < gGameState->numPlayers);
        for (i = 2; m < 2 && i < 18; i++) {
            if (gGameState->raceMode == 0x2C) {
                r->slot->attitude[i] = -15;
            } else {
                if (k == (gRacerProfiles[i].classRank & 0xF)) {
                    r->slot->attitude[i] = CLAMP15(r->slot->attitude[i] + gRacerClasses[k].unk16[m]);
                } else {
                    r->slot->attitude[i] = CLAMP15(r->slot->attitude[i] + gRacerClasses[k].unk14[m]);
                }
            }
        }
    }
    r->slot->attitude[gAttitudeSlots[r->id]] = -0x80;
}

// Loads "name.bin" and converts the offsets in 40 entries into pointers
// Завантажує «name.bin» і перетворює зміщення в 40 записах на вказівники
u8* BinTbl_LoadReloc(char* name) {
    char buf[0x18];
    u8* P32 data; // written as a 32-bit pointer / записується як 32-бітний покажчик
    s32 size;
    E653* d;
    s32 i;

    sprintf(buf, "%s.bin", name);
    File_LoadAllocOnDevice(buf, gFileDevice, (void* P32*)&data, &size, 0);
    d = (E653*)data;
    {
        E653* e = d;
        E653* b = d;

        for (i = 0; i < 40; i++) {
            e[i].unk4 = (u32)(u8*)b + e[i].unk4;
            e[i].unk8 = (u32)(u8*)b + e[i].unk8;
        }
    }
    return (u8*)d;
}

// Five empty circular lists: both head pointers point to the head itself
// П'ять порожніх кільцевих списків: обидва вказівники голови показують на неї саму
void ListHeads_Init(void) {
    gRacersStopped[0] = gRacersStopped;
    gRacersStopped[1] = gRacersStopped;
    gRacersSliding[0] = gRacersSliding;
    gRacersSliding[1] = gRacersSliding;
    gRacersFalling[0] = gRacersFalling;
    gRacersFalling[1] = gRacersFalling;
    gRacersWrecked[0] = gRacersWrecked;
    gRacersWrecked[1] = gRacersWrecked;
    gRacersOnTrack[0] = gRacersOnTrack;
    gRacersOnTrack[1] = gRacersOnTrack;
}

// Reads LEVEL<n>.ph of the current level (0x540 bytes) into buf
// Читає LEVEL<n>.ph поточного рівня (0x540 байтів) у buf
void Level_LoadPh(u8* buf) {
    char path[0x80];
    s32 fd;

    sprintf(path, "%sLEVEL%ld.ph", gPathModels, gGameState->difficulty + 1);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        printf(gMsgCannotOpen, path);
        return;
    }
    File_ReadUnaligned(fd, buf, 0x540, 0);
    File_CloseFd(fd);
}

// Reads bike parameters («*.ph», 0x1C0 bytes)
// Читає параметри мотоцикла («*.ph», 0x1C0 байтів)
void BikeSpec_Load(char* name, BikeSpec* dst) {
    s32 fd = File_OpenOnDevice(name, gFileDevice);

    if (fd < 0) {
        printf(gMsgCannotOpen, name);
        return;
    }
    File_ReadUnaligned(fd, (u8*)dst, 0x1C0, 0);
    File_CloseFd(fd);
}

// Reads the environment file into gEnvFile
// Читає файл середовища в gEnvFile
void EnvFile_Read(char* name) {
    s32 fd = File_OpenOnDevice(name, gFileDevice);

    if (fd < 0) {
        printf(gMsgCannotOpen, name);
        return;
    }
    File_ReadUnaligned(fd, &gEnvFile, sizeof(EnvFile), 0);
    File_CloseFd(fd);
}

// Level of the player at the start: the more qualifications are passed, the smaller the number
// Рівень гравця на старті: що більше пройдено кваліфікацій, то менше число
s32 Player_StartRank(void) {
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
void Racer_AlignToSeg(Racer* r, RouteNode* seg, s32 dir) {
    s16 rot[9];
    s32 a;

    r->rot[2][0] = seg->r0[0];
    r->rot[2][1] = seg->r0[1];
    r->rot[2][2] = seg->r0[2];
    r->rot[2][0] = -r->rot[2][0];
    r->rot[2][1] = -r->rot[2][1];
    r->rot[2][2] = -r->rot[2][2];
    r->rot[0][0] = seg->r1[0];
    r->rot[0][1] = seg->r1[1];
    r->rot[0][2] = seg->r1[2];
    r->rot[1][0] = seg->dir[0];
    r->rot[1][1] = seg->dir[1];
    r->rot[1][2] = seg->dir[2];
    r->rot[1][0] = -r->rot[1][0];
    r->rot[1][1] = -r->rot[1][1];
    r->rot[1][2] = -r->rot[1][2];
    if (r->at.side < 0) {
        r->rot[2][0] = -r->rot[2][0];
        r->rot[2][1] = -r->rot[2][1];
        r->rot[2][2] = -r->rot[2][2];
        r->rot[0][0] = -r->rot[0][0];
        r->rot[0][1] = -r->rot[0][1];
        r->rot[0][2] = -r->rot[0][2];
    }
    a = 0xA0000;
    if (dir < 0) {
        if (r->at.side < 0) {
            a = -0xA0000;
        }
    } else if (r->at.side > 0) {
        a = -0xA0000;
    }
    Mat3_RotAxisS(seg->dir, Fix_Mul64(a, 0xB), rot);
    Mat3_MulS((s16*)((u8*)r + 0x1B0), rot, (s16*)((u8*)r + 0x1B0));
}

extern s32 gRollingStart;
extern s32 gPlayer1RouteDir;

// Places object r on the track: with probability 3/4 — at the current position 0x158 and rotates it by direction
// gPlayer1RouteDir (Racer_AlignToSeg), otherwise — at a position near object 0x174 (the edge depends on the sign of
// gPlayer1RouteDir); computes the world coordinates. 1 — the first variant
// Ставить об'єкт r на трасу: з імовірністю 3/4 — у поточну позицію 0x158 і повертає за напрямком gPlayer1RouteDir
// (Racer_AlignToSeg), інакше — у позицію біля об'єкта 0x174 (край залежить від знака gPlayer1RouteDir); рахує світові
// координати. 1 — перший варіант
s32 Racer_PlaceOnTrack(Racer* r) {
    s32 res = 0;
    s32 rnd = Rand_Next();
    RouteNode* seg = r->at.node;
    s32 pos;

    if (((rnd & 0x1000) >> 12) | (((u32)rnd >> 21) & 1)) {
        pos = r->at.side;
        gRollingStart = 0;
    } else {
        u8* t = (u8*)(u32)r->road[0];

        pos = *(s32*)(t + 4) >> 1;
        if (gPlayer1RouteDir < 0) {
            pos = *(s32*)(t + 0x50) - pos;
        } else {
            pos += *(s32*)(t + 0xD0);
        }
        gRollingStart = 1;
    }
    Vec3_AddScaledS(seg->org, seg->r1, r->at.along, &r->x);
    Vec3_AddScaledS(&r->x, seg->r0, pos, &r->x);
    r->at.side = pos;
    r->basePos[0] = r->x;
    r->basePos[1] = r->y;
    r->basePos[2] = r->z;
    if (gRollingStart == 0) {
        Racer_AlignToSeg(r, seg, gPlayer1RouteDir);
        res = 1;
    }
    gArrestsLeft = gGameState->arrestQuota;
    gCopState[6] |= 1 << gGameState->rival;
    return res;
}

extern s32 gRacerLastIdx;
extern s32 gNumRacers;

// Takes a racer entry while counter gPoolCounts[1] is less than gPoolCounts[0]: index id (negative — the next one after
// the last, gNumRacers) is written into 0xAC; if id < gNumRacers, increments gNumRacers and remembers the index in
// gRacerLastIdx.
// Pointer &gRacerTbl[k] without a separate variable: this way GCC adds the base in the same order as the original
// Бере запис гонщика, поки лічильник gPoolCounts[1] менший за gPoolCounts[0]: індекс id (від'ємний — наступний за
// останнім, gNumRacers) пише в 0xAC; якщо id < gNumRacers, збільшує gNumRacers і запам'ятовує індекс у gRacerLastIdx.
// Покажчик &gRacerTbl[k] без окремої змінної: так GCC додає базу в тому самому порядку, що й оригінал
Racer* Racer_Alloc(s32 id) {
    s32 k;

    if (gPoolCounts[1] < gPoolCounts[0]) {
        k = id;
        if (k < 0) {
            k = gNumRacers;
        }
        gRacerTbl[k].id = k;
        if (id < gNumRacers) {
            gNumRacers++;
            gRacerLastIdx = k;
        }
        gPoolCounts[1]++;
        return &gRacerTbl[k];
    }
    return NULL;
}

// Takes a free entry (0x274 bytes) from gPassengers while counter gPoolCounts[3] is less than gPoolCounts[2]:
// id < 0 — the next after gNumPassengers. Sets .id = id + 0x20 in it; NULL if there is no room
// Бере вільний запис (0x274 байти) із gPassengers, поки лічильник gPoolCounts[3] менший за gPoolCounts[2]:
// id < 0 — наступний за gNumPassengers. Ставить у ньому .id = id + 0x20; NULL, якщо місця немає
Passenger* Passenger_Alloc(s32 id) {
    s8* c = gPoolCounts;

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

extern char gPathAnim2[];
extern char gPathAnimJ3[];
extern char gPathAnim3[];
extern char gPathAnimB[];
extern char gPathAnim1[];
extern char gPathAnimW[];
extern char gPathAnimSb[];
extern char gPathAnimS1[];
extern char gPathAnimSw[];
extern char gPathAnimJ[];
extern char gPathAnimS[];
extern char gPathAnimP[];
extern u8 gRacerNameProfiles[];
extern Racer* P32 gLastSpawned;
extern s32 gLoadedBikes;
extern void* P32 gBikeSpecs;
extern u8 gAttitudeSlots[];
extern u8 gAttitudeOwners[];
extern u32 gCopStartFlags;

extern u8 gWeaponModels[];
extern char gPathWeapons[];
extern char gPathModels[];

void StartPos_Copy(void* dst);

// Creates a racer and its model at position pos {side offset, distance along the track, direction} (fl: 1 — player 1,
// 8 — player 2, 4 — given id in fl >> 4): the rider and bike kinds (slot in the table used or the player's choice), the
// profile and the bike file, the animations (for player 1), the place on the route. tbl — tables for ObjSlotInfo_Setup
// Створює гонщика та його модель у позиції pos {бічний зсув, відстань уздовж траси, напрямок} (fl: 1 — гравець 1,
// 8 — гравець 2, 4 — заданий id у fl >> 4): види їздця й мотоцикла (місце в таблиці used або вибір гравця), профіль і
// файл мотоцикла, анімації (для гравця 1), місце на маршруті. tbl — таблиці для ObjSlotInfo_Setup

// Palettes of the bike and the rider (and their colors) from the table tbl; done — mark that they are set
// Палітри мотоцикла та їздця (і їхні кольори) з таблиці tbl; done — позначка, що їх задано
#define RACER_TBL_PALETTE(r, tbl, done)                      \
    do {                                                     \
        (r)->palette = (tbl)[0x4B6];                           \
        (r)->model->palette = (tbl)[0x4B7];                    \
        Mem_Copy32(&(r)->scale, (tbl) + 0x4B8, 4);           \
        done = 1;                                            \
        Mem_Copy32(&(r)->model->scale, (tbl) + 0x4BC, 4);    \
    } while (0)

// Creates a racer and their model at pos (across, along the route, against it). tbl — profiles, slot — wanted profile,
// *used — those taken; fl: 1 — player 1, 8 — player 2, 4 — number fl >> 4, without the physics of a player. Chooses the
// profile, models, palette and bike parameters. NULL — no room
// Створює гонщика та його модель у місці pos (упоперек, уздовж маршруту, проти нього). tbl — профілі, slot — бажаний
// профіль, *used — уже зайняті; fl: 1 — гравець 1, 8 — гравець 2, 4 — номер fl >> 4. Вибирає профіль, моделі, палітру
// та параметри мотоцикла. NULL — немає місця
u8* Racer_Spawn(s32* pos, u8* tbl, u32 slot, u32* used, u32 fl) {
    char name[0x80];
    char ext[4];
    s32 at[8];
    s32 tp[3];
    s32 placed = 0;
    s32 same = 0;
    Racer* r;
    Racer* m;
    s32 lane;
    u32 prof;
    u32 v;
    u32 rider;
    s32 n = -1;
    s32 t1;
    s32 k;
    s32 d;
    RouteList* list;
    RouteNode* node;

    char* p;
    u8 b;

    if (fl & 4) {
        n = (s32)fl >> 4;
    }
    r = (Racer*)Racer_Alloc(n);
    r->listNext = (u8*)&r->listNext;
    if (r == NULL) {
        return NULL;
    }
    if (fl & 1) {
        gPlayer1Racer = r;
        gRacers[0] = r;
    }
    if (fl & 8) {
        gPlayer2Racer = r;
        gLastSpawned = r;
    }
    m = (Racer*)Passenger_Alloc(n);
    if (m == NULL) {
        return NULL;
    }
    m->rider = r;
    r->model = m;
    if (fl & 9) {
        slot = fl >> 3;
        slot &= 1;
        n = gGameState->playerBike[slot] / 9;
        if (n == 2) {
            v = 0x1A;
        } else if (gPlayerRecs[slot].alias > 0) {
            s32 alias = (gPlayerRecs[slot].alias - 1) * 2;
            u32 first = n + 0x16;

            v = alias + first;
        } else {
            v = n;
        }
    } else if (slot > 0x10) {
        v = ++slot;
    } else {
        do {
            n = (slot + 1) >> 1;
            prof = (slot + 1) & 1;
            while (*used & (1 << (n + prof * 10))) {
                n++;
            }
            if (n >= 9) {
                slot++;
            }
        } while (n >= 9);
        *used |= 1 << (n + prof * 10);
        gRacerNameProfiles[r->id] = prof;
        slot = n + prof * 8 + 1;
        if (gGameState->raceMode == 0x21) {
            prof = gPlayer1Racer->state < 9;
        } else if ((gGameState->raceMode & 1) && gNumRacers >= 3) {
            prof = 1;
            if ((gPlayer1Racer->slot->classRank & 0xF) != 2) {
                prof = gGameState->numPlayers < 2;
            }
            prof = gRacerTbl[prof].slot->classRank & 0xF;
        } else if ((gGameState->raceMode & 4) && gGameState->raceMode != 0x2C) {
            prof = gPlayer1Racer->slot->classRank & 0xF;
        }
        v = n + prof * 8 + 1;
    }
    gAttitudeSlots[r->id] = slot;
    gAttitudeOwners[slot] = r->id;
    r->slot = (ObjSlotInfo*)&gRacerProfiles[slot];
    ObjSlotInfo_Setup(tbl, v, r);
    if ((gGameState->raceMode == 0x21 || gGameState->raceMode == 0x2C) &&
        (r->slot->classRank & 0xF) != (gPlayer1Racer->slot->classRank & 0xF)) {
        RACER_TBL_PALETTE(r, tbl, same);
    }
    r->slot->nameStr = Racer_NameStrId(r);
    if ((fl & 9) && (!(gGameState->raceMode & 1) || gGameState->raceMode == 0x21)) {
        k = Player_PaletteVariant((fl ^ 1) & 1);
        if (k != -1) {
            r->palette = k;
            r->model->palette = k + 1;
        }
    }
    if (gGameState->raceMode & 8) {
        u8 snd;

        r->slot->weaponMask &= 0xFECD;
        snd = r->slot->weapon;
        if (snd == 4 || snd == 5 || snd == 1 || snd == 8) {
            r->slot->weapon = 9;
            r->slot->weaponUses = 0;
        }
    }
    if (fl & 9) {
        prof = gGameState->playerBike[(fl & 1) ^ 1];
        r->slot->classRank = prof / 9;
        n = Player_StartRank();
        r->slot->classRank |= n << 4;
        if (n < 2) {
            n = 8;
        }
        if ((fl & 8) && (r->slot->classRank & 0xF) == (gPlayer1Racer->slot->classRank & 0xF)) {
            if (n == 5 || n == 2) {
                n++;
            } else {
                n--;
            }
        }
        lane = 3;
        *used |= 1 << (n + r->slot->classRank * 10);
        if (fl & 8) {
            lane = 4;
        }
        strcpy(name, gPathModels);
        rider = prof;
        if (prof > 8 && (gGameState->raceMode & 8) && gGameState->monkey[r->id] != 1) {
            rider = prof - 9;
        }
        strcat(name, (char*)RiderModel_Name(0, rider));
    } else {
        lane = 0;
        b = r->slot->classRank;
        t1 = b & 0xF;
        k = 2;
        n = t1 + (-same & (k - t1));
        if (n < 2) {
            lane = !(b >> 4 < 2);
        }
        prof = n * 9 + lane * 3 + gGameState->difficulty;
        lane = t1;
    }
    r->spec = (BikeSpec*)((u8*)gBikeSpecs + lane * 0x1C0);
    if (!(gLoadedBikes & (u32)(1 << lane))) {
        n = strlen(name);
        name[n] = '.';
        strcpy(ext, "ph");
        name[n + 1] = 0;
        strcat(name, ext);
        BikeSpec_Load(name, r->spec);
    }
    if (fl & 9) {
        if (gGameState->raceMode & 1) {
            r->input |= 0x8000000;
        }
        if (gGameState->raceMode & 0x20) {
            r->spec->baseNitros = 0;
        }
        r->nitros = r->spec->baseNitros;
        r->nitros += gPlayerRecs[!(fl & 8) ? 0 : 1].nitroStock + gSave.bonusNitros;
    } else {
        r->input |= 0x8000000;
        if (fl & 4) {
            r->input |= 0x10000000;
        }
    }
    gLoadedBikes |= 1 << lane;
    r->state = Model_ApplyVariant(r, 2, prof, 1);
    Obj_InitBox(r, 0);
    r->mass = *(s32*)r->spec + r->model->mass;
    r->inst = NULL;
    same &= r->id < gGameState->numPlayers ? 0 : 1;
    {
        s32 h = 2;

        n = (r->slot->classRank & 0xF) + (-same & (h - (r->slot->classRank & 0xF)));
        v = r->slot->classRank >> 4;
        lane = h - ((0x1112222 >> (32 - v * 4)) & 0xF);
        if (n >= h) {
            lane = 0;
        }
    }
    m->state = Model_ApplyVariant(m, 1, n * 9 + lane * 3 + gGameState->difficulty, 1);
    Obj_InitBox(m, 0);
    Obj_AttachPart(r, m, 2, 0);
    if (fl & 1) {
        gAnimSets[1] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnim2);
        if (gGameState->raceMode == 0x2C) {
            gAnimSets[2] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimJ3);
        } else {
            gAnimSets[2] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnim3);
        }
        if (gGameState->raceMode & 8) {
            gAnimSets[4] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimSb);
            gAnimSets[0] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimS1);
            gAnimSets[3] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimSw);
            if (gGameState->raceMode == 0x2C) {
                gAnimSets[6] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimJ);
            } else {
                gAnimSets[6] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimS);
            }
        } else {
            gAnimSets[4] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimB);
            gAnimSets[0] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnim1);
            gAnimSets[3] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimW);
            gAnimSets[6] = 0;
        }
        if (gHasPool23C != 0) {
            gAnimSets[5] = (s32)DmPool_Load((DmPool*)&gInstPool, gPathAnimP);
        } else {
            gAnimSets[5] = 0;
        }
        p = strrchr(gPathWeapons, '.');
        if (p == NULL) {
            strcat(gPathWeapons, ".");
            strcat(gPathWeapons, ext);
        } else if (strncmp(p + 1, ext, 3) != 0) {
            strcpy(p + 1, ext);
        }
        for (n = 0; n < 8; n++) {
            Model_ApplyVariant(gWeaponModels + n * 0xAC, 5, 0, 1);
        }
        AnimNoiz_Load();
    }
    r->slot->flags |= -((fl & 9) && !(gGameState->raceMode & 1)) & 0x60;
    if (gGameState->raceMode == 0x21 && r->id < gGameState->numPlayers) {
        r->slot->classRank = (r->slot->classRank & 0xF0) | 2;
    }
    r->forkGrp = NULL;
    r->forkItem = NULL;
    if (ABS(pos[1]) < 0x83) {
        pos[1] = 0x83;
    }
    StartPos_Copy(&r->at);
    Mem_Copy32(&r->route, gPlayer1Route, 0xC);
    r->unk216 = 1;
    RoutePos_Advance(&r->route, tp, pos[1] - (pos[1] >> 7) - (pos[1] >> 6));
    list = (RouteList*)(u32)RouteList_ForPos(0, tp);
    if (list != NULL) {
        if (gPlayer1Route[0] == tp[0]) {
            pos[0] = -pos[0];
            pos[1] = -pos[1];
        }
        if (pos[2] == 1) {
            pos[0] = -pos[0];
            pos[1] = -pos[1];
        }
        if (RouteAt_Set(list, tp, &r->at) == 0) {
            r->at.along = 0;
            d = pos[0];
            r->active = 0;
            r->at.side = d - (d >> 7) - (d >> 6);
        } else {
            node = r->at.node;
            pos[0] = pos[0] - (pos[0] >> 7) - (pos[0] >> 6);
            Vec3_AddScaledS(node->org, node->r1, r->at.along, &r->x);
            Vec3_AddScaledS(&r->x, node->r0, pos[0], &r->x);
            r->at.side = pos[0];
            r->at.node = node;
            r->active = 1;
            r->basePos[0] = (&r->x)[0];
            r->basePos[1] = (&r->x)[1];
            r->basePos[2] = (&r->x)[2];
            r->prevPos[0] = (&r->x)[0];
            r->prevPos[1] = (&r->x)[1];
            r->prevPos[2] = (&r->x)[2];
            StartPos_Copy(at);
            placed = 0;
            if ((gGameState->raceMode & 1) && r->id < gGameState->numPlayers && (r->slot->classRank & 0xF) == 2) {
                gCopStartFlags |= 1;
                RoutePos_FromAt(r->rot[3], &r->at, &r->route);
                Route_UpdateMove(r, 1, 0, -1);
                placed = Racer_PlaceOnTrack(r);
            }
            if (placed == 0) {
                r->rot[0][0] = node->r0[0];
                r->rot[0][1] = node->r0[1];
                r->rot[0][2] = node->r0[2];
                r->rot[1][0] = node->dir[0];
                r->rot[1][1] = node->dir[1];
                r->rot[1][2] = node->dir[2];
                r->rot[1][0] = -r->rot[1][0];
                r->rot[1][1] = -r->rot[1][1];
                r->rot[1][2] = -r->rot[1][2];
                r->rot[2][0] = node->r1[0];
                r->rot[2][1] = node->r1[1];
                r->rot[2][2] = node->r1[2];
                if (gPlayer1Route[0] == tp[0] && gPlayer1Route[1] < 0) {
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
            r->baseRot[0][0] = r->rot[0][0];
            r->baseRot[0][1] = r->rot[0][1];
            r->baseRot[0][2] = r->rot[0][2];
            r->baseRot[1][0] = r->rot[1][0];
            r->baseRot[1][1] = r->rot[1][1];
            r->baseRot[1][2] = r->rot[1][2];
            r->baseRot[2][0] = r->rot[2][0];
            r->baseRot[2][1] = r->rot[2][1];
            r->baseRot[2][2] = r->rot[2][2];
            r->heading = Fix_Atan2(r->rot[2][0] << 4, r->rot[2][2] << 4);
            r->headCos = Trig_CosInl(r->heading);
            r->headSin = Trig_SinInl(r->heading);
            Vec3_AddScaledS(&r->x, r->baseRot[2], r->halfLength << 1, r->aimPoint);
            r->rot[3][0] = r->rot[2][0];
            r->rot[3][1] = r->rot[2][1];
            r->rot[3][2] = r->rot[2][2];
            r->sideDir[0] = r->rot[0][0];
            r->sideDir[1] = r->rot[0][1];
            r->sideDir[2] = r->rot[0][2];
            RoutePos_FromAt(r->rot[3], &r->at, &r->route);
            Route_UpdateMove(r, 1, 0, -1);
            Obj_UpdateZones(r, 1, -1);
        }
    } else {
        Mem_Copy32(&r->route, tp, 0xC);
        r->active = 0;
        Mem_Set32(&r->at, 0, 0x20);
        r->at.along = 0;
        d = pos[0];
        r->zoneList = 0;
        r->zoneRef = 0;
        r->road[0] = 0;
        r->u184.v = 0;
        r->at.side = d - (d >> 7) - (d >> 6);
    }
    r->targetSpeed = 0;
    Obj_SetRouteEnt((RouteEntObj*)&r->id, 0, 0);
    r->trackDist = Racer_TrackDist((u8*)&r->id);
    if ((gGameState->raceMode & 1) && placed == 0) {
        r->hits[0].type = 4;
    } else {
        r->hits[0].type = 1;
    }
    r->hits[0].id = 0xE0;
    r->numHits = 1;
    if (r->active != 0) {
        Mem_Copy32(&m->at, &r->at, 0x20);
        (&m->x)[0] = (&r->x)[0];
        (&m->x)[1] = (&r->x)[1];
        (&m->x)[2] = (&r->x)[2];
        m->prevPos[0] = (&m->x)[0];
        m->prevPos[1] = (&m->x)[1];
        m->prevPos[2] = (&m->x)[2];
    }
    m->active = r->active;
    m->rot[2][0] = r->rot[2][0];
    m->rot[2][1] = r->rot[2][1];
    m->rot[2][2] = r->rot[2][2];
    m->rot[1][0] = r->rot[1][0];
    m->rot[1][1] = r->rot[1][1];
    m->rot[1][2] = r->rot[1][2];
    m->rot[0][0] = r->rot[0][0];
    m->rot[0][1] = r->rot[0][1];
    m->rot[0][2] = r->rot[0][2];
    m->u238.anim.slot = -1;
    m->u238.anim.grp = 0x29;
    m->u238.anim.step = 0;
    m->modelBits = 0;
    m->spec = NULL;
    m->inst = NULL;
    if (gGameState->raceMode & 1) {
        m->u25C.animClass = 1;
    } else {
        m->u25C.animClass = 0;
    }
    m->anim = 0xE0;
    m->section = r->section = -1;
    if (gGameState->raceMode != 0x21 && (r->slot->classRank & 0xF) == 2 && (r->slot->weaponMask & 4)) {
        r->slot->weapon = 2;
    }
    if (r->id >= gGameState->numPlayers && (r->slot->classRank & 0xF) == 2) {
        CopProfile_Store(r);
        r->active = 0;
        r->botFlags |= 0x30;
    }
    r->voiceTime = 0;
    return (u8*)r;
}

extern u8 gRacerNameProfiles[];

// FESTRING line with the name or the phrase for racer r: players by alias and gang (mode 0x20) or number, police by
// difficulty with a random choice of 8, the others by the number n (unk26) and by the gang k of the first player in the
// mode raceMode.
// Рядок FESTRING з іменем чи фразою для гонщика r: гравці за псевдонімом і бандою (режим 0x20) або номером, поліція за
// складністю з випадковим вибором із 8, решта за номером n (unk26) і бандою k першого гравця в режимі raceMode.
s32 Racer_NameStrId(Racer* r) {
    ObjSlotInfo* s = r->slot;
    s32 n = s->nameStr;
    s32 res;
    s32 i;
    s32 v;
    s32 a;
    s32 k;
    u8 m;

    if (n >= 9) {
        n -= 8;
    }
    i = r->id;
    if (i < gGameState->numPlayers) {
        if (gGameState->raceMode & 0x20) {
            res = gPlayerRecs[i].alias;
            if (gPlayerRecs[i].gang == 0) {
                res += 0x6E;
            } else {
                res += 0x71;
            }
        } else if (gGameState->raceMode & 0x10) {
            if (gGameState->raceMode & 8) {
                res = i + 0x6C;
            } else {
                res = i + 0x1E;
            }
        } else {
            res = 0x5C;
        }
    } else if ((s->classRank & 0xF) == 2) {
        // res = the difficulty clamped to 0..2, then 0x42 + 8 lines per level + a random line
        // res = складність у межах 0..2, далі 0x42 + по 8 рядків на рівень + випадковий рядок
        a = Rand_Next() & 7;
        v = gGameState->difficulty;
        res = v >> 31;
        res = ~res;
        res &= v;
        v = 2 - v;
        i = (v >> 31) & v;
        res += i;
        res *= 8;
        res += 0x42;
        res += a;
        res = (u8)res;
    } else {
        m = gGameState->raceMode;
        if (m == 0x2C) {
            k = gPlayer1Racer->slot->classRank & 0xF;
            res = k == gRacerNameProfiles[i] ? -1 : 0;
            res = (res & (k == 0 ? -0x30 : -0x28)) + 0x52;
            res += n - 1;
        } else if (m == 0x21) {
            k = gPlayer1Racer->state < 9;
            if (gRacerNameProfiles[i] != k) {
                res = n + 0x51;
            } else {
                res = n + 0x49;
            }
        } else if (m == 0x24 || (m & 4)) {
            k = gPlayer1Racer->slot->classRank & 0xF;
            res = k == 0 ? 0x22 : 0x2A;
            if (gRacerNameProfiles[i] != k) {
                res += n + 0xF;
            } else {
                res += n - 1;
            }
        } else if (m & 1) {
            k = (gPlayer1Racer->slot->classRank & 0xF) == 2 ? 1 : gGameState->numPlayers < 2;
            k = gRacerTbl[k].slot->classRank & 0xF;
            res = k == 0 ? 0x22 : 0x2A;
            if (gRacerNameProfiles[i] != k) {
                res += n + 0xF;
            } else {
                res += n - 1;
            }
        } else if (gRacerNameProfiles[i] != 0) {
            res = n + 0x29;
        } else {
            res = n + 0x21;
        }
    }
    return res;
}

extern u8 gAttitudeSlots[];
extern u8 gAttitudeOwners[];
// Creates for racer r a linked partner racer n (Racer_Alloc, r->partner ↔ n->partner) with a passenger model
// (Passenger_Alloc), slot slot in gRacerProfiles, physics constants, a model variant by team and difficulty; the
// "monkey" markers (gGameState->monkey, sidecar) set bits of modelBits; copies the route of r, takes offsets
// halfWidth/134/138 from a racer in the same state and places n in front of r (Vec3_AddScaledS)
// Створює для гонщика r зв'язаного з ним напарника n (Racer_Alloc, r->partner ↔ n->partner) з моделлю пасажира
// (Passenger_Alloc), слотом slot у gRacerProfiles, фізичними сталими, варіантом моделі за командою й складністю;
// позначки «мавпи» (gGameState->monkey, коляска) ставлять біти modelBits; копіює маршрут r, бере зміщення
// halfWidth/134/138 у гонщика в такому самому стані й ставить n перед r (Vec3_AddScaledS)
void Racer_SpawnSidecar(Racer* r, s32 a, s32 slot, s32 id) {
    s32 t;
    Racer* n;
    Racer* m;
    Racer* e;
    s32 k;
    s32 i;
    s32 d;

    r->partner = (Racer*)Racer_Alloc(id);
    n = r->partner;
    n->partner = r;
    n->listNext = NULL;
    n->spec = r->spec;
    n->input = r->input;
    n->follow = NULL;
    Racer_ResetPhysics(n);
    m = (Racer*)Passenger_Alloc(id);
    n->model = m;
    m->rider = n;
    n->slot = (ObjSlotInfo*)&gRacerProfiles[slot];
    gAttitudeSlots[n->id] = slot;
    gAttitudeOwners[slot] = n->id;
    ObjSlotInfo_Setup((u8*)(u32)a, (r->slot->classRank & 0xF) + 0x14, n);
    n->halfWidth = 0x7333;
    n->halfLength = 0x8000;
    n->height = 0x1CCCC;
    n->hits[0].type = 1;
    n->hits[0].id = 0xE0;
    n->numHits = 1;
    n->mass = r->mass;
    if (gGameState->raceMode == 0x2C) {
        m->scale = 0x10000;
    }
    t = r == gPlayer2Racer;
    k = Player_PaletteVariant(t);
    if (k != -1) {
        m->palette = k + 2;
    }
    m->state = Model_ApplyVariant(m, 1, (r->slot->classRank & 0xF) * 9 + gGameState->difficulty, 1);
    Obj_InitBox(m, 0);
    *((u8*)m + 0x239) = 0x29;
    m->u25C.animClass = 1;
    *((s8*)m + 0x23B) = -1;
    m->spec = NULL;
    m->inst = NULL;
    *((u8*)m + 0x23A) = 0;
    m->modelBits = 0;
    m->flag18 = 1;
    m->active = r->active;
    m->anim = 0xE0;
    if (gGameState->monkey[r->id] != 0) {
        m->modelBits |= 0x20;
        r->model->modelBits |= 0x10;
        Obj_AttachPart(r, m, 2, 1);
    }
    if (gGameState->monkey[r->id] == 2) {
        m->modelBits |= 0x40;
    }
    Mem_Copy32(&n->at, &r->at, sizeof(RouteAt));
    Mem_Copy32(&n->route, &r->route, 0xC);
    Mem_Copy32(n->road, r->road, 0x38);
    n->trackDist = r->trackDist;
    n->active = r->active;
    if (gNumRacers >= 3) {
        i = 2;

        do {
            e = &gRacerTbl[(u16)i++];
            if ((e->state < 9) == (r->state < 9)) {
                r->halfLength = e->halfLength;
                i = gNumRacers;
                r->halfWidth = e->halfWidth;
                r->height = e->height;
            }
        } while (i < gNumRacers);
    } else {
        r->halfLength = 0xC000;
        r->halfWidth = 0x4000;
        r->height = 0x10000;
    }
    Vec3_AddScaledS(&r->x, r->rot[0], r->halfWidth + n->halfWidth, &n->x);
    n->basePos[0] = n->x;
    n->basePos[1] = n->y;
    n->basePos[2] = n->z;
    n->prevPos[0] = n->x;
    n->prevPos[1] = n->y;
    n->prevPos[2] = n->z;
    d = r->halfLength;
    t = -d;
    n->at.side += n->at.side > 0 ? d : t;
}

extern char gPathEnv[];

// Language code for the file name. Alignment 2 gives an lh+lb/sh+sb initializer copy, as in the original;
// the attribute works only on a file-level typedef (GCC 2.8 drops it on a typedef inside a function).
// Код мови для імені файлу. Вирівнювання 2 дає копію ініціалізатора lh+lb/sh+sb, як в оригіналі;
// атрибут діє лише на typedef рівня файлу (у typedef усередині функції GCC 2.8 його губить).
typedef char LangCode[3] ALIGNED(2);

// EnvFile_Load (ovl_i): opens file "<gPathEnv>.en" (EnvFile_Read) and copies 0xCC bytes of gEnvFile into gEnvTuning
// EnvFile_Load (ovl_i): відкриває файл «<gPathEnv>.en» (EnvFile_Read) і копіює 0xCC байтів gEnvFile у gEnvTuning
void EnvFile_Load(void) {
    char name[0x80];
    LangCode lang = "en";

    sprintf(name, "%s.%s", gPathEnv, lang);
    EnvFile_Read(name);
    Mem_Copy32(&gEnvTuning, &gEnvFile.tune, sizeof(EnvTuning));
}

extern char gCameraPath[];
extern char gPathCamera[];
extern s32 D_800CDBA0;
void CameraFile_Read(char* name);

// Builds in gCameraPath the name gPathCamera with suffix "2"/"S" (by player count and the state of racer
// gPlayer1Racer), reads file "<name>.ca" (CameraFile_Read) and initializes the players (Player_InitFromRacer) from a
// racer in gRacerTbl or from gPlayer1Racer / gPlayer2Racer
// Складає в gCameraPath ім'я gPathCamera із суфіксом «2»/«S» (за кількістю гравців і станом гонщика gPlayer1Racer),
// читає файл «<ім'я>.ca» (CameraFile_Read) і ініціалізує гравців (Player_InitFromRacer) за гонщиком із gRacerTbl або за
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

    gPlayers[0].view = gPlayers[0].userView;
    sprintf(gCameraPath, fmt, gPathCamera,
            gGameState->numPlayers == 2
                ? ((gPlayer1Racer->state - 6 < 3 || gPlayer1Racer->state - 15 < 3) ? suf2S : suf2)
                : ((gPlayer1Racer->state - 6 < 3 || gPlayer1Racer->state - 15 < 3) ? sufS : sufNone));
    r = 0;
    sprintf(name, fmtCa, gCameraPath);
    CameraFile_Read(name);
    D_800CDBA0 = 0;
    if (gDemoMode != 0) {
        r = *(u32*)(gPathKeys) > r;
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

// Resets the physics of all racers; nobody follows anybody
// Скидає фізику всіх гонщиків; ніхто ні за ким не їде
void Racers_ResetAll(void) {
    RacerList* l = gRacerList;
    s32 n = *l->lastIndex;
    Racer* r = l->first;

    for (; n >= 0; n--) {
        *(s32*)((u8*)r + 0x340) = 0;
        Racer_ResetPhysics(r);
        r = (Racer*)((u8*)r + l->stride);
    }
}

extern u8 gRacersSpawned;
extern s32 gFinishedCount;
extern s32 gLoadedBikes;
extern s32 gWeaponSlotMask;
extern void* P32 gBikeSpecs;
extern u8 gWeaponModels[];
// Cleans up after the race if gRacersSpawned ≠ 0: with bit 0x20 in gGameState->raceMode (except mode 5) caps nitroStock
// of the gPlayerRecs entry by player 1's remaining nitros, detaches the models and instances of the racers
// (ObjPool_FreeEntries, counter gInstPool) and of the eight entries of gWeaponModels, frees gPassengers, gRacerTbl,
// gBikeSpecs and resets the players' counters and pointers
// Прибирає після гонки, якщо gRacersSpawned ≠ 0: з бітом 0x20 у gGameState->raceMode (крім режиму 5) обмежує nitroStock
// запису gPlayerRecs залишком nitros гравця 1, від'єднує моделі й екземпляри гонщиків (ObjPool_FreeEntries, лічильник
// gInstPool) і восьми записів gWeaponModels, звільняє gPassengers, gRacerTbl, gBikeSpecs і скидає лічильники та
// покажчики гравців
void Race_Cleanup(void) {
    RacerList* l;
    Racer* r;
    ModelInst* m;
    s32 n;
    PlayerRec* p;
    s32 c;

    if (gRacersSpawned != 0) {
        if ((gGameState->raceMode & 0x20) && gGameState->mode != 5) {
            c = gPlayer1Racer->nitros;
            p = gPlayerRecs;
            if (p->nitroStock < c) {
                c = p->nitroStock;
            }
            p->nitroStock = c;
        }
        if (gPlayer1Racer->partner != NULL && gPlayer1Racer->listNext != 0) {
            ObjPool_FreeEntries(gPlayer1Racer->partner->model);
            gPlayer1Racer->partner->model->bones = NULL;
            m = gPlayer1Racer->partner->model->inst;
            if (m != NULL) {
                m->flags = 0;
                gInstPool.count--;
            }
        }
        if (gPlayer2Racer != NULL && gPlayer2Racer->partner != NULL && gPlayer2Racer->listNext != 0) {
            ObjPool_FreeEntries(gPlayer2Racer->partner->model);
            gPlayer2Racer->partner->model->bones = NULL;
            m = gPlayer2Racer->partner->model->inst;
            if (m != NULL) {
                m->flags = 0;
                gInstPool.count--;
            }
        }
        l = gRacerList;
        n = *l->lastIndex;
        r = l->first;
        for (; n >= 0; n--) {
            ObjPool_FreeEntries(r);
            r->bones = NULL;
            ObjPool_FreeEntries(r->model);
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
            ObjPool_FreeEntries((Racer*)(gWeaponModels + n * 0xAC));
        }
        Mem_Free(gPassengers);
        Mem_Free(gRacerTbl);
        Mem_Free(gBikeSpecs);
        Mem_Set32(gPoolCounts, 0, 4);
        gNumRacers = 0;
        gFinishedCount = 0;
        gLoadedBikes = 0;
        gWeaponSlotMask = 0;
        gRacersSpawned = 0;
        gPlayer2Racer = NULL;
        gRacers[1] = NULL;
        gPlayer1Racer = NULL;
        gRacers[0] = NULL;
    }
}

typedef struct {
    s32 pos;
    s32 side;
    s32 slot;
} Spawn12;

extern s32 gRaceLength;
extern Racer* P32 gLastSpawned;
extern u32 gCopStartFlags;
u8* Racer_Spawn(s32* pos, u8* tbl, u32 slot, u32* used, u32 fl);
void Racer_SpawnSidecar(Racer* r, s32 a, s32 slot, s32 id);

// Places above the base number of racers: none for two players, 2 for one (3 in mode 0x2C)
// Місця понад базову кількість гонщиків: для двох гравців немає, для одного — 2 (у режимі 0x2C — 3)
#define EXTRA_RACERS() ((gGameState->numPlayers == 1 ? -1 : 0) & (gGameState->raceMode == 0x2C ? 3 : 2))

// Creates the race's racers (once, gRacersSpawned): tables gRacerTbl/gPassengers for the needed number of entries,
// start places from rec (the first s32 — count, then 3 each: slot, offset, side), for modes with bit 8 — redistribution
// of places; Racer_Spawn for each, lists gRacersOnTrack (on the track) and gRacersStopped; without racers — players
// only; Racer_SpawnSidecar for players on bikes 6–8/15–17. Variables n and i have two roles each: n is first the number
// of Level_LoadPh entries, i — the number of table entries.
// Створює гонщиків гонки (один раз, gRacersSpawned): таблиці gRacerTbl/gPassengers на потрібну кількість записів, місця
// старту з rec (перший s32 — кількість, далі по 3: слот, зсув, бік), для режимів із бітом 8 — перерозподіл місць;
// Racer_Spawn для кожного, списки gRacersOnTrack (на трасі) і gRacersStopped; без гонщиків — лише гравці;
// Racer_SpawnSidecar для гравців на мотоциклах 6–8/15–17. Змінні n та i мають по дві ролі: n спершу — кількість записів
// Level_LoadPh, i — кількість записів таблиць.
void Race_SpawnRacers(u8* rec, s32 has) {
    Spawn12 tmp;
    Spawn12 sp[18];
    u8 tbl[0x800];
    u32 used = 0;
    s32 big = 0;
    s32* cfg;
    s32 n;
    s32 lim;
    s32 np;
    s32 i;
    s32 j;
    s32 k;
    s32 d;
    u32 v;
    Racer* r;
    u8* node;

    if (gRacersSpawned != 0) {
        return;
    }
    gPlayer2Racer = NULL;
    gRacers[1] = NULL;
    gPlayer1Racer = NULL;
    gRaceLength = 0;
    gCopStartFlags = 0;
    gRacers[0] = NULL;
    gCountdown = 0;
    Mem_Set32(gAttitudeOwners, 0x1F, 0x14);
    Mem_Set8(gAttitudeSlots, 0x1F, 0x12);
    n = 5;
    if (gGameState->numPlayers == 1) {
        n = 4;
    }
    gBikeSpecs = Mem_Alloc(n * 0x1C0, 0);
    ListHeads_Init();
    Level_LoadPh(gBikeSpecs);
    gLoadedBikes = (1 << (n - gGameState->numPlayers)) - 1;
    Level_LoadBi(tbl, 0x800);
    gLoadedBikes |= n << 24;
    cfg = (s32*)rec;
    n = 0;
    if (has) {
        n = *cfg++;
    }
    if (n > 0x12) {
        n = 0x12;
    }
    if (gGameState->raceMode & 4) {
        if ((u8)gGameState->unk38 == 0) {
            n = 1;
            if (gGameState->raceMode & 8) {
                n = 2;
            }
        } else if ((u8)gGameState->unk38 == 2) {
            n = 3;
            if (gGameState->raceMode & 8) {
                n = 4;
            }
        }
    }
    np = gGameState->numPlayers;
    lim = np;
    if (gGameState->raceMode & 8) {
        lim <<= 1;
    }
    i = lim < n ? n : lim;
    if (gGameState->raceMode & 8) {
        lim = ((np == 1 ? -1 : 0) & (gGameState->raceMode == 0x2C ? 3 : 2)) + 12;
        if (n < lim) {
            i += gGameState->numPlayers;
        }
        i = i < lim + gGameState->numPlayers ? i : lim + gGameState->numPlayers;
    }
    gPoolCounts[0] = i;
    gPoolCounts[2] = i;
    gRacerTbl = Mem_Alloc(i * sizeof(Racer), 0);
    gPassengers = Mem_Alloc(i * sizeof(Passenger), 0);
    Mem_Set32(gRacerTbl, 0, i * sizeof(Racer));
    Mem_Set32(gPassengers, 0, i * sizeof(Passenger));
    gRacerList[0].first = gRacerTbl;
    gRacerList[1].first = (Racer*)gPassengers;
    Mem_Set32(sp, 0xFF, sizeof(sp));
    for (i = 0; i < n; i++) {
        sp[i].slot = *cfg++;
        sp[i].pos = *cfg++;
        sp[i].side = *cfg++;
        big += sp[i].slot > 0x10;
    }
    if (gGameState->raceMode == 0x11) {
        if (gGameState->playerBike[1] > 0x11) {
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
        d = n - big - (10 + EXTRA_RACERS());
        if (d > 0) {
            n -= d;
            gFinishedCount = gGameState->numPlayers;
            for (i = gGameState->numPlayers; i < n; i++) {
                if (EXTRA_RACERS() + 10 > gFinishedCount) {
                    if (sp[i].slot < 0x11) {
                        j = -1;
                        do {
                            j++;
                        } while (sp[i + d + j].slot > 0x10);
                        sp[i].pos = sp[i + d + j].pos;
                        gFinishedCount++;
                        sp[i].side = sp[i + d + j].side;
                    }
                } else {
                    break;
                }
            }
            j = i;
            for (i++; i < n + d; i++) {
                if (sp[i].slot > 0x10) {
                    Mem_Copy32(&sp[j], &sp[i], sizeof(Spawn12));
                    j++;
                }
            }
        }
    }
    gFinishedCount = 0;
    for (i = 0; i < n; i++) {
        v = sp[i].slot;
        sp[i].slot = 0;
        r = (Racer*)Racer_Spawn(&sp[i].pos, tbl, v, &used, ((gGameState->numPlayers == 2 && i == 1) << 3) | (i == 0));
        gFinishedCount += (r->id < gGameState->numPlayers || (r->slot->classRank & 0xF) != 2) ? 1 : 0;
        if (r->active != 0) {
            *(void* P32*)gRacersStopped[1] = &r->listNext;
            r->listPrev = gRacersStopped[1];
            gRacersStopped[1] = &r->listNext;
            r->listNext = (u8*)gRacersStopped;
        } else {
            *(void* P32*)gRacersOnTrack[1] = &r->listNext;
            r->listPrev = gRacersOnTrack[1];
            gRacersOnTrack[1] = &r->listNext;
            r->listNext = (u8*)gRacersOnTrack;
        }
    }
    r = gRacerList[0].first;
    for (i = 0; i < gNumRacers; i++, r++) {
        r->slot->place = Race_GetPlace(r, 0);
        Racer_AdjustGangAttitudes(r);
    }
    if (gNumRacers == 0) {
        Mem_Set32(&tmp, 0, sizeof(tmp));
        for (i = 0; i < gGameState->numPlayers; i++) {
            tmp.pos = i << 17;
            r = (Racer*)Racer_Spawn(&tmp.pos, NULL, i, &used, i == 0 ? 1 : 8);
            *(void* P32*)gRacersStopped[1] = &r->listNext;
            r->listPrev = gRacersStopped[1];
            gRacersStopped[1] = &r->listNext;
            r->listNext = (u8*)gRacersStopped;
            r->slot->place = i + 1;
        }
        gFinishedCount = gGameState->numPlayers;
    }
    if (gPlayer1Racer->state - 6 < 3 || gPlayer1Racer->state - 0xF < 3) {
        Racer_SpawnSidecar(gPlayer1Racer, (s32)tbl, gGameState->numPlayers == 1 ? 1 : gPlayer1Racer->state < 9 ? 9 : 0x11, gNumRacers);
    }
    if (gPlayer2Racer != NULL) {
        if (gPlayer2Racer->state - 6 < 3 || gPlayer2Racer->state - 0xF < 3) {
            Racer_SpawnSidecar(gPlayer2Racer, (s32)tbl, gPlayer2Racer->state < 9 ? 8 : 0x10, gNumRacers + 1);
        }
    }
    gRaceLength = gPlayer1Racer->trackDist >> 12;
    gRacersSpawned = 1;
}

// Takes the hazard tables from the global file
// Бере таблиці небезпек із глобального файлу
void Globals_LoadHazards(s32 a, s32 b) {
    u8* d = (u8*)(u32)a;
    u8* s;
    s32 i;

    d += 0xDC;
    Mem_Copy32(gHazardPicks, d, 8);
    d += 8;
    Mem_Copy32(gHazardCount, d, 4);
    d += 4;
    for (i = 0, s = gHazardPoints; i < 3; i++) {
        Mem_Copy32(s, d, 0x10);
        d += 0x10;
        s += 0x10;
    }
}

// Animation table entries 0xE0–0xEC (set 5) and the six entries of gPassengerAnims
// Записи таблиці анімацій 0xE0–0xEC (набір 5) і шість записів gPassengerAnims
void AnimExtra_Init(void) {
    Mem_Set8(gAnimExtra, 0, 0x1A);
    gAnimExtra[0] = 0x5000;
    gAnimExtra[1] = 0x5001;
    gAnimExtra[2] = 0x5002;
    gAnimExtra[3] = 0x5003;
    gAnimExtra[4] = 0x5004;
    gAnimExtra[5] = 0x5005;
    gAnimExtra[6] = 0x5006;
    gAnimExtra[7] = 0x5007;
    gAnimExtra[8] = 0x5008;
    gAnimExtra[9] = 0x5009;
    gAnimExtra[10] = 0x500A;
    gAnimExtra[11] = 0x500B;
    gAnimExtra[12] = 0x500C;
    gPassengerAnims[0].a = 0x49;
    gPassengerAnims[0].b = 0;
    gPassengerAnims[0].c = 0;
    gPassengerAnims[1].a = 0xE6;
    gPassengerAnims[1].b = 0;
    gPassengerAnims[1].c = 0;
    gPassengerAnims[2].a = 0xE6;
    gPassengerAnims[2].b = 0;
    gPassengerAnims[2].c = 0;
    gPassengerAnims[3].a = 0x32;
    gPassengerAnims[3].b = 4;
    gPassengerAnims[3].c = 0;
    gPassengerAnims[4].a = 0x46;
    gPassengerAnims[4].b = 0;
    gPassengerAnims[4].c = 0;
    gPassengerAnims[5].a = 0x45;
    gPassengerAnims[5].b = 0;
    gPassengerAnims[5].c = 0;
}

// Empty in the original
// В оригіналі порожня
void AnimExtra_FreeStub(void) {
}

// Number of racers of class k; *out — how many of them are on the track
// Кількість гонщиків класу k; *out — скільки з них на трасі
s32 Racers_CountClass(s32 k, s32* out) {
    RacerList* l = gRacerList;
    s32 a = 0;
    s32 b = 0;
    s32 n = *l->lastIndex;
    Racer* r = l->first;

    for (; n >= 0; n--) {
        if ((r->slot->classRank & 0xF) == k) {
            a++;
            if (r->active != 0) {
                b++;
            }
        }
        r = (Racer*)((u8*)r + l->stride);
    }
    *out = b;
    return a;
}

// Counts the police and those of them on the track
// Рахує поліцейських і тих із них, хто на трасі
void Cops_Count(void) {
    s32 t;

    gCopState[1] = Racers_CountClass(2, &t);
    gCopState[0] = t;
}

// Frees the buffers of mode 0x2C
// Звільняє буфери режиму 0x2C
void RaceMode2C_Free(void) {
    if (gGameState->raceMode == 0x2C) {
        if (gStartObjs[1] != NULL) {
            Mem_Free(gStartObjs[1]);
        }
        if (gStartObjs[0] != NULL) {
            Mem_Free(gStartObjs[0]);
        }
        gStartObjs[1] = NULL;
        gStartObjs[0] = NULL;
        gNumStartObjs[1] = 0;
        gNumStartObjs[0] = 0;
    }
}

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gMsgStartListFailed);

// Escape scene position (12 bytes)
// Позиція сцени втечі (12 байтів)
typedef struct {
    /* 0x0 */ s32 a;
    /* 0x4 */ s32 b;
    /* 0x8 */ s32 c;
} EscPos;

extern char gPathStartList[];
extern char gMsgStartListFailed[];

// In mode 0x2C reads the escape scene positions from file "…JBA.…" (the name — from gPathStartList with three
// characters before the dot replaced): five group counters and entries of three words; for two sets (A, B) — the total
// count in gNumStartObjs and the entry array in gStartObjs. Both sets are read from one file
// У режимі 0x2C читає позиції сцен утечі з файлу «…JBA.…» (ім'я — з gPathStartList із заміною трьох символів перед
// крапкою): п'ять лічильників груп і записи по три слова; для двох наборів (A, B) — загальна кількість у gNumStartObjs
// і масив записів у gStartObjs. Обидва набори читаються з одного файлу
void Escape_LoadScenes(void) {
    char path[0x18];
    s32 data[0xA0];
    s32 cnt[5];
    void* P32 buf;
    s32 size;
    char* s;
    s32* p = NULL;
    s32 i;
    s32 j;
    s32 k;
    s32 m;

    gStartObjs[1] = NULL;
    gStartObjs[0] = NULL;
    gNumStartObjs[1] = 0;
    gNumStartObjs[0] = 0;
    if (gGameState->raceMode != 0x2C) {
        return;
    }
    strcpy(path, gPathStartList);
    s = strrchr(path, '.');
    if (s != NULL) {
        s -= 3;
    } else {
        printf(gMsgStartListFailed);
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
                gNumStartObjs[i] += cnt[j];
            }
            if (gNumStartObjs[i] != 0) {
                gStartObjs[i] = Mem_Alloc(gNumStartObjs[i] * 12, 0);
                Mem_Set32(gStartObjs[i], 0, gNumStartObjs[i] * 12);
            }
            for (k = 0, j = 0; j < 5; j++) {
                for (m = 0; m < cnt[j]; m++, k++) {
                    ((EscPos*)gStartObjs[i])[k].c = *p++;
                    ((EscPos*)gStartObjs[i])[k].a = *p++;
                    ((EscPos*)gStartObjs[i])[k].b = *p++;
                }
            }
        }
    }
}

// Allocates the object entries and loads the hazard tables, once
// Виділяє записи об'єктів і завантажує таблиці небезпек, один раз
void RaceObjs_Init(s32 a, s32 b) {
    if (gRaceObjsReady == 0) {
        if (gHasPool23C != 0) {
            AnimExtra_Init();
        }
        ObjPools_AllocEntryBufs();
        Cops_Count();
        Globals_LoadHazards(a, b);
        gRaceObjsReady = 1;
    }
}

// Undoes RaceObjs_Init
// Скасовує RaceObjs_Init
void RaceObjs_Free(void) {
    if (gRaceObjsReady != 0) {
        ObjPools_FreeEntryBufs();
        if (gHasPool23C != 0) {
            AnimExtra_FreeStub();
        }
        gRaceObjsReady = 0;
    }
}

// Racers_InitLists (ovl_i, race init: reset of 20 entries of gRacerProfiles keeping rec unless keep; filling the 7
// gRacerList lists). Matched (2026-10-30): in pools 2, 4–6 count is the pool header address, first is its word with the
// entry address ([4], [3], [3], [7]); the loop — index form gRacerProfiles[i]; l[3].first first (base gTraffic at the
// start).
// Racers_InitLists (ovl_i, ініціалізація гонки: скидання 20 записів gRacerProfiles зі збереженням rec, якщо не keep;
// заповнення 7 списків gRacerList). Збіглася (2026-10-30): у пулах 2, 4–6 count — адреса заголовка пулу, first — його
// слово з адресою записів ([4], [3], [3], [7]); цикл — індексна форма gRacerProfiles[i]; l[3].first першим (база
// gTraffic на початку).
extern u8 gPoolsReady;
extern s32 gTraffic[];
extern u8 gResElemStates[];
#ifndef PORT_64 // 64-bit port: size_t is 8 bytes, the C library declares it / 64-бітний порт: size_t має 8 байтів, оголошення дає бібліотека C
void* memset(void* p, s32 c, u32 n);
#endif

// Clears the racer profiles (some modes keep the Rec8 entries) and fills gRacerList: seven groups of objects
// Очищає профілі гонщиків (у деяких режимах лишає записи Rec8) і заповнює gRacerList: сім груп об'єктів
void Racers_InitLists(void) {
    Rec8 rec;
    s32 keep;
    s32 i;
    RacerList* l;

    memset(&rec, 0, sizeof(rec));
    if (gPoolsReady != 0) {
        return;
    }
    keep = 0;
    if ((!(gGameState->raceMode & 0x20) && gGameState->raceMode != 1 && gGameState->raceMode != 8) ||
        (gSaveOptFlags & 8) || (gGameState->difficulty == 0 && (gGameState->raceFlags & 1))) {
        keep = 1;
    }
    for (i = 0; i < 20; i++) {
        if (!keep) {
            Mem_Copy32(&rec, &gRacerProfiles[i].rec, 8);
        }
        Mem_Set32(&gRacerProfiles[i], 0, 0x48);
        if (!keep) {
            Mem_Copy32(&gRacerProfiles[i].rec, &rec, 8);
        }
        if (i == 1) {
            keep = gGameState->raceMode != 0x22 || (gGameState->raceFlags & 1);
        } else if (i == 0x11) {
            keep = 1;
        }
    }
    ObjPools_ResetAll();
    gPoolsReady = 1;
    l = gRacerList;
    l[3].first = (Racer*)gTraffic;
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
    l[3].count = gTraffic - 4;
    l[4].count = &gPoolObj254.used;
    l[5].count = &gPoolObj1C4.used;
    l[6].count = &gPoolObj118.used;
    l[0].lastIndex = &gRacerLastIdx;
    l[1].lastIndex = &gPassengerLastIdx;
    l[2].lastIndex = &gPoolObj23C.last;
    l[3].lastIndex = gTraffic - 2;
    l[4].lastIndex = &gPoolObj254.last;
    l[5].lastIndex = &gPoolObj1C4.last;
    l[6].lastIndex = &gPoolObj118.last;
    l[2].first = (Racer*)gPoolObj23C.items;
    l[4].first = (Racer*)gPoolObj254.items;
    l[5].first = (Racer*)gPoolObj1C4.items;
    l[6].first = (Racer*)gPoolObj118.items;
    Mem_Set32(gResElemStates, 0, 0x38);
}

extern ObjPool gTrafficPool;

typedef struct {
    s32 v;
    u8 pad[0x14];
} TexVec;

typedef struct {
    /* 0x000 */ s32 used;
    /* 0x004 */ TexVec e[18];
    /* 0x1B4 */ s32 unk1B4;
} SmallObjPool;

extern SmallObjPool gPropPool;

extern s32 gPool118Size;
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
} SpawnLimits;
extern SpawnLimits gSpawnLimits;
extern s32 gPropLimits[];
extern u8 gPropPoolMem[];
extern s32 gFinishedCount;
extern u8 gPoolsReady;

// Resets the object pools before the race: zeroes 16 entries of gTrafficPool and 4 entries of gPoolObj23C.items
// (keeping their buf), pool headers (used = 0, firstFree = 0, last = -1), settings gSpawnLimits/gPropLimits, racer and
// passenger counters.
// For the match: buf is a block-local variable of each loop (a function-wide one swaps s0/s1), the gPropLimits writes —
// in index order
// Скидає пули об'єктів перед гонкою: обнуляє 16 записів gTrafficPool і 4 записи gPoolObj23C.items (зберігаючи їхні
// buf), заголовки пулів (used = 0, firstFree = 0, last = -1), налаштування gSpawnLimits/gPropLimits, лічильники
// гонщиків і пасажирів.
// Для збігу: buf — локальна змінна блоку кожного циклу (зі спільною на всю функцію s0/s1 міняються місцями), записи
// gPropLimits — за порядком індексів
void ObjPools_ResetAll(void) {
    s32 i;
    s32 j;

    for (i = 0; i < 16; i++) {
        void* buf = gTrafficPool.items[i].buf;
        Mem_Set32(&gTrafficPool.items[i], 0, 0x200);
        gTrafficPool.items[i].buf = buf;
    }
    gTrafficPool.used = 0;
    gTrafficPool.firstFree = 0;
    gTrafficPool.last = -1;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        gSpawnLimits.unk4[i] = 16;
        gSpawnLimits.unkC[i] = 4;
    }
    gSpawnLimits.unk18 = 4;
    gSpawnLimits.unk14 = 16;
    gSpawnLimits.unk1C = 0xB4;
    gSpawnLimits.unk20 = 0x91;
    gSpawnLimits.unk24 = 100;
    gSpawnLimits.unk26 = 75;
    gSpawnLimits.unk28 = 50;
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
    gPropLimits[1] = 4;
    gPropLimits[2] = 10;
    gPropLimits[3] = 4;
    gPropLimits[4] = 10;
    gPropLimits[5] = 150;
    gPropLimits[6] = 300;
    gPropLimits[7] = 5;
#ifdef PC_PORT
    gPoolObj254.items = (CrateObj*)Port_PropPool(); // more of them, for the draw distance / їх більше, для дальності промальовування
    Mem_Set32(Port_PropPool(), 0, PORT_PROPSLOTS + PORT_PROPS * 2 * sizeof(TexVec));
    Port_PropReset();
#else
    gPoolObj254.items = (CrateObj*)gPropPoolMem;
#endif
    gPoolObj254.used = 0;
    gPoolObj254.firstFree = 0;
    gPoolObj254.last = -1;
#ifdef PC_PORT
    gPoolObj1C4.items = (SmallObj*)((u8*)Port_PropPool() + PORT_PROPSLOTS - 0x1C4);
#else
    gPoolObj1C4.items = (SmallObj*)(gPropPoolMem + 0x1ED4);
#endif
    gPoolObj1C4.used = 0;
    gPoolObj1C4.firstFree = 0;
    gPoolObj1C4.last = -1;
    for (j = 0; j < gPool118Size; j++) {
        Mem_Set32((u8*)gPoolObj118.items + j * 0x118, 0, 0x118);
    }
    gPoolObj118.used = 0;
    gPoolObj118.firstFree = 0;
    gPoolObj118.last = -1;
    gPropPool.unk1B4 = 0x2098;
    gPropPool.used = 0;
    gFinishedCount = 0;
    gNumRacers = 0;
    gNumPassengers = 0;
    gRacerLastIdx = -1;
    gPassengerLastIdx = -1;
    Mem_Set32(gPoolCounts, 0, 4);
    gPoolsReady = 0;
}

extern s32 gPool118Size;
typedef struct {
    /* 0x00 */ s32 n;
    /* 0x04 */ void* P32 buf;
    /* 0x08 */ s32 a[3];
    /* 0x14 */ s32 b[3];
} SlotQueueBufs;

extern SlotQueueBufs gSlotQueues[];

typedef struct {
    /* 0x0 */ s16 idx;
    /* 0x2 */ s16 unk2;
    /* 0x4 */ s32 unk4;
} Slot8;

// Allocates race buffers: table gPoolObj118.items (gPool118Size = 0x20 or 0x18 entries of 0x118 bytes — by bit 4 of
// gGameState->raceMode), player buffers in gSlotQueues (8-byte entries) and, if gHasPool23C ≠ 0, gPoolObj23C.items; the
// counterpart of ObjPools_Free
// Виділяє буфери гонки: таблицю gPoolObj118.items (gPool118Size = 0x20 або 0x18 записів по 0x118 байтів — за бітом 4
// gGameState->raceMode), буфери гравців у gSlotQueues (записи по 8 байтів) і, якщо gHasPool23C ≠ 0, gPoolObj23C.items;
// пара до ObjPools_Free
void Race_AllocBuffers(void) {
    s32 i;
    s32 j;

    gPoolObj118.items = NULL;
    gPoolObj118.maxIdx = 0;
    if (gGameState->raceMode & 0x10) {
        gPool118Size = 0x20;
    } else {
        gPool118Size = 0x18;
    }
    if ((gPoolObj118.items = Mem_Alloc(gPool118Size * 0x118, 0)) != NULL) {
        Mem_Set32(gPoolObj118.items, 0, gPool118Size * 0x118);
        gPoolObj118.maxIdx = gPool118Size - 1;
    }
    gSlotQueues[0].n = 0;
    gSlotQueues[0].buf = NULL;
    gSlotQueues[1].n = 0;
    gSlotQueues[1].buf = NULL;
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        gSlotQueues[i].n = gPool118Size;
        if ((gSlotQueues[i].buf = Mem_Alloc(gPool118Size * 8, 0)) != NULL) {
            for (j = 0; j < gPool118Size; j++) {
                ((Slot8*)gSlotQueues[i].buf)[j].idx = j;
                ((Slot8*)gSlotQueues[i].buf)[j].unk2 = -1;
                ((Slot8*)gSlotQueues[i].buf)[j].unk4 = -1;
            }
            for (j = 0; j < 3; j++) {
                gSlotQueues[i].a[j] = 0;
                gSlotQueues[i].b[j] = -1;
            }
        }
    }
    gPoolObj23C.items = NULL;
    gPoolObj23C.numBufs = 0;
    if (gHasPool23C != 0) {
        if ((gPoolObj23C.items = Mem_Alloc(0x8F0, 0)) != NULL) {
            Mem_Set32(gPoolObj23C.items, 0, 0x8F0);
            gPoolObj23C.numBufs = 3;
        }
    }
}

// Frees race buffers: table gPoolObj118.items (gPool118Size entries of 0x118 bytes), player buffers in gSlotQueues and
// gPoolObj23C.items
// Звільняє буфери гонки: таблицю gPoolObj118.items (gPool118Size записів по 0x118 байтів), буфери гравців у gSlotQueues
// і
// gPoolObj23C.items
void ObjPools_Free(void) {
    s32 i;
    s32 j;

    gPoolObj118.maxIdx = 0;
    if (gPoolObj118.items != NULL) {
        Mem_Set32(gPoolObj118.items, 0, gPool118Size * 0x118);
        Mem_Free(gPoolObj118.items);
        gPoolObj118.items = NULL;
    }
    for (i = 0; i < (s32)gGameState->numPlayers; i++) {
        gSlotQueues[i].n = gPool118Size;
        if (gSlotQueues[i].buf != NULL) {
            Mem_Free(gSlotQueues[i].buf);
            gSlotQueues[i].buf = NULL;
            gSlotQueues[i].n = 0;
        }
        for (j = 0; j < 3; j++) {
            gSlotQueues[i].a[j] = 0;
            gSlotQueues[i].b[j] = -1;
        }
    }
    gPoolObj23C.numBufs = 0;
    if (gPoolObj23C.items != NULL) {
        Mem_Set32(gPoolObj23C.items, 0, 0x8F0);
        Mem_Free(gPoolObj23C.items);
        gPoolObj23C.items = NULL;
    }
}

// Allocates pool buffers: 4 entries of gPoolObj23C.items (0x198 bytes each), 16 entries of gTrafficPool (0x18 each),
// counts successful allocations in the pool counters; resets 18 entries of gPropPool
// Виділяє буфери пулів: 4 записи gPoolObj23C.items (по 0x198 байтів), 16 записів gTrafficPool (по 0x18), рахує вдалі
// виділення в лічильниках пулів; скидає 18 записів gPropPool
void ObjPools_AllocEntryBufs(void) {
    Kind2Obj* e;
    TrafficObj* f;
    TexVec* p;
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
    for (i = 0, f = gTrafficPool.items; i < 16; i++, f++) {
        if ((f->buf = Mem_Alloc(0x18, 0)) != NULL) {
            f->unk0 = 0;
            f->unk60 = 0;
            gTrafficPool.numBufs++;
        }
    }
    gPropPool.unk1B4 = 0x2098;
    gPropPool.used = 0;
    for (i = 0, p = gPropPool.e; i < 18; i++, p++) {
        p->v = 0;
    }
}

extern s32 D_800CD6B4;
// Frees pool buffers gPoolObj23C.items and gTrafficPool, decrementing their counters, detaches instances inst (counter
// gInstPool), zeroes both pools and resets gPropPool
// Звільняє буфери пулів gPoolObj23C.items і gTrafficPool, зменшуючи їхні лічильники, від'єднує екземпляри inst
// (лічильник gInstPool), обнуляє обидва пули й скидає gPropPool
void ObjPools_FreeEntryBufs(void) {
    Kind2Obj* e;
    TrafficObj* f;
    TexVec* p;
    s32 i;

    if (gPoolObj23C.items != NULL) {
        for (i = 0, e = gPoolObj23C.items; i < 4; i++, e++) {
            if (e->buf != NULL) {
                gPoolObj23C.numBufs--;
                ObjPool_FreeEntries((u8*)e);
            }
            if (e->inst != NULL) {
                e->inst->flags = 0;
                gInstPool.count--;
            }
            e->inst = NULL;
        }
        Mem_Set32(gPoolObj23C.items, 0, 0x8F0);
    }
    for (i = 0, f = gTrafficPool.items; i < 16; i++, f++) {
        if (f->buf != NULL) {
            gTrafficPool.numBufs--;
            ObjPool_FreeEntries((u8*)f);
        }
    }
    Mem_Set32(gTrafficPool.items, 0, 0x2000);
    D_800CD6B4 = 0;
    gPropPool.unk1B4 = 0x2098;
    gPropPool.used = 0;
    for (i = 0, p = gPropPool.e; i < 18; i++, p++) {
        p->v = 0;
    }
}

// Reads the camera parameters into gCamSprings
// Читає параметри камер у gCamSprings
void CameraFile_Read(char* name) {
    s32 fd = File_OpenOnDevice(name, gFileDevice);

    if (fd < 0) {
        printf(gMsgCannotOpen, name);
        return;
    }
    File_ReadUnaligned(fd, gCamSprings, 0xE0, 0);
    File_CloseFd(fd);
}

// Sets flag gRacePrepActive
// Встановлює прапорець gRacePrepActive
void RacePrep_Begin(void) {
    if (gRacePrepActive == 0) {
        gRacePrepActive = 1;
    }
}

// Clears flag gRacePrepActive
// Знімає прапорець gRacePrepActive
void RacePrep_End(void) {
    gRacePrepActive = 0;
}

extern s32 gWaitSpeedRolling[];
extern s32 gCopModeSpeed[];
extern s32 gCopModeSpeedRolling[];
// Gives each racer value +0x39C from tables by gGameState->difficulty: a player of type 2 — from gWaitSpeedRolling if
// gRollingStart ≠ 0 (otherwise 0), the rest — from gCopModeSpeed or gCopModeSpeedRolling; copies it into +0x1E0 and
// +0x240 and via Vec3_ScaleS scales vector +0x1C2 into +0x1C8
// Задає кожному гонщику значення +0x39C з таблиць за gGameState->difficulty: гравцеві з типом 2 — з gWaitSpeedRolling,
// якщо gRollingStart ≠ 0 (інакше 0), решті — з gCopModeSpeed або gCopModeSpeedRolling; копіює його в +0x1E0 і +0x240 і
// через Vec3_ScaleS масштабує вектор +0x1C2 у +0x1C8
void Racers_InitStartSpeed(void) {
    RacerList* l = gRacerList;
    s32 n = *l->lastIndex;
    Racer* r = l->first;

    for (; n >= 0; n--) {
        if (r->id < gGameState->numPlayers && (r->slot->classRank & 0xF) == 2) {
            r->targetSpeed = gRollingStart != 0 ? gWaitSpeedRolling[gGameState->difficulty] : 0;
        } else if (gRollingStart == 0) {
            r->targetSpeed = gCopModeSpeed[gGameState->difficulty];
        } else {
            r->targetSpeed = gCopModeSpeedRolling[gGameState->difficulty];
        }
        r->speed = r->targetSpeed;
        r->fwdSpeed = r->targetSpeed;
        Vec3_ScaleS(r->speed, r->rot[3], r->vel);
        r = (Racer*)((u8*)r + l->stride);
    }
}

extern u16 gCheckpoints[];
extern s32 gRaceDir;
extern s32 gCopsOn;
extern s32 gRaceStage;
extern s32 gCopSpawnTimers[2];
extern s32 gTrafficLaneTimer;
extern s32 gCopWaitTime;
extern s32 gCopStartTime;
extern s32 gBlinkTimer;
extern s32 gRivalSpawnTimer;
extern s32 gSpawnTimer;
extern s32 gRaceClock;
extern s32 gCopTimers[2];
extern s32 gLastBustFrame;
extern u8 gLastTrafficKind;
void Race_SpawnRacers(u8* rec, s32 size);

// Prepares the race: allocates buffers, changes the extension of gPathStartList to ".BIN" (with letter A/B by player
// count before the dot), takes race entry gGameState->course (0x124 bytes) from the file, seeds the random number
// generator with the RCnt counter, passes the entry to the race setup functions and zeroes the counters
// Готує гонку: виділяє буфери, міняє розширення gPathStartList на «.BIN» (з літерою A/B за кількістю гравців перед
// крапкою), бере з файлу запис гонки gGameState->course (0x124 байти), засіває генератор випадкових чисел лічильником
// RCnt, передає запис функціям налаштування гонки й обнуляє лічильники
void Race_Prepare(void) {
    u8 rec[0x124];
    void* P32 buf = NULL;
    s32 size = 0;
    char* s;

    if (gGameState->raceMode == 0x2C) {
        gGameState->eventStage = 0;
        gRaceDir = gCheckpoints[3] < gCheckpoints[1] ? -1 : 1;
        gGameState->monkey[0] = 0;
        gCopsOn = 0;
    }
    Race_AllocBuffers();
    Racers_InitLists();
    RacePrep_Begin();
    s = strrchr(gPathStartList, '.');
    if (s != NULL) {
        *s = 0;
    } else {
        printf(gMsgStartListFailed);
    }
    strcat(gPathStartList, ".BIN");
    s[-1] = gGameState->numPlayers >= 2 ? 'B' : 'A';
    if (File_LoadAllocOnDevice(gPathStartList, gFileDevice, &buf, &size, 0) >= 0) {
        Mem_Copy32(rec, (u8*)buf + (gGameState->course - 1) * 0x124, 0x124);
        Mem_Free(buf);
        size = 0x124;
    } else {
        size = 0;
    }
    Rand_Seed((s32)((GetRCnt(0xF2000002) & 0xFF) * 3305) >> 6);
    Race_SpawnRacers(rec, size);
    Racers_ResetAll();
    CameraFile_Load();
    if (gGameState->raceMode & 1) {
        Racers_InitStartSpeed();
    }
    RaceObjs_Init((s32)rec, size);
    size -= 12;
    Globals_LoadSpawnTimes(rec, size);
    Escape_LoadScenes();
    gRaceStage = 0;
    gCopSpawnTimers[1] = 0;
    gTrafficLaneTimer = 0;
    gCopWaitTime = 0;
    gCopStartTime = 0;
    gBlinkTimer = 0;
    gRivalSpawnTimer = 0;
    gSpawnTimer = 0;
    gCopSpawnTimers[0] = 0;
    gRaceClock = 0;
    gCopTimers[1] = 0xFFFF0000;
    gCopTimers[0] = 0xFFFF0000;
    gLastBustFrame = -1;
    gLastTrafficKind = 0;
}

// Frees everything Race_Prepare made
// Звільняє все, що створила Race_Prepare
void RaceData_Free(void) {
    RaceMode2C_Free();
    RaceObjs_Free();
    Race_Cleanup();
    RacePrep_End();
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
s32 Cfg_FindRaceSection(u8* src, s32 size, s32 id, u8* P32* start, s32* len) {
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

INCLUDE_RODATA("asm/ovl_i/nonmatchings/ovl_i", gTagRaceInts);

extern char gTagRaceInts[];

// Parses the race settings from text src: zeroes gRaceCfg, finds the section of the current race (gGameState->course)
// and reads from it "[RACEINTS]" and the default density and frequency of traffic and reactive objects
// Розбирає налаштування гонки з тексту src: обнуляє gRaceCfg, знаходить розділ поточної гонки (gGameState->course) і
// читає з нього «[RACEINTS]» та типові щільність і частоту транспорту й реактивних об'єктів
void RaceCfg_Parse(u8* src, s32 size) {
    char line[0x80];
    char key[0x80];
    s32 v;
    u8* p;
    u8* start;
    s32 len;
    char* q;

    Mem_Set32(&gRaceCfg, 0, 0x28);
    gRaceCfg.text = src;
    gRaceCfg.textLen = size;
    if ((gRaceCfg.unk8 = Cfg_GetNumEntries(src, size)) > 0) {
        Cfg_FindRaceSection(src, size, gGameState->course, &gRaceCfg.text, &gRaceCfg.textLen);
    }
    start = gRaceCfg.text;
    len = gRaceCfg.textLen;
    for (p = start; p - start < len; p += strlen(line) + 1) {
        if (Str_CopyLine(line, 0x7F, p) == NULL) {
            break;
        }
        key[0] = 0;
        q = Str_NextWord(line, key);
        if (strncmp(key, gTagRaceInts, 10) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            gRaceCfg.count = v;
        } else if (strncmp(key, "[VEHICLE_DEFAULT_DENSITY]", 25) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            gRaceCfg.unkA = v;
        } else if (strncmp(key, "[VEHICLE_DEFAULT_RATE]", 22) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            gRaceCfg.unkC = v;
        } else if (strncmp(key, "[REACTIVE_DEFAULT_DENSITY]", 26) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            gRaceCfg.unkE = v;
        } else if (strncmp(key, "[REACTIVE_DEFAULT_RATE]", 23) == 0) {
            Cfg_ReadNumAfter(q, line, '=', &v);
            gRaceCfg.unk10 = v;
        }
    }
}

// Reference to a track section: id, unk4 of the section >> 6 (in the upper 16 bits) and two branches (-1 — none)
// Посилання на ділянку траси: id, unk4 ділянки >> 6 (у старших 16 бітах) і два розгалуження (-1 — немає)
typedef struct {
    s32 id;
    s32 pad4;
    s32 len;
    s16 prev;
    s16 next;
} SegRef;

// Fills p by section p->id (if the track is loaded and id is set)
// Заповнює p за ділянкою p->id (якщо траса завантажена і id задано)
void SegRef_Fill(SegRef* p) {
    TrackSeg* e;

    if (gRaceCfg.count != -1 && p->id != -1) {
        e = TrackSeg_Get(p->id);
        p->len = (e->len >> 6) << 16;
        p->prev = -1;
        p->next = -1;
        if (TrackJunction_Get(e->prev)) {
            p->prev = e->prev;
        }
        if (TrackJunction_Get(e->next)) {
            p->next = e->next;
        }
    }
}

// Parses race section src (RaceCfg_Parse) and builds the entry block gRaceCfg.unk0: "[START]" and "[FINISH]" (id,
// bound << 16, direction, section; "_CHECKER" — three more numbers), "[RMAGIC]" into unk4; after "[RACEINTS]" — one
// line for each of the count sections (0x78 bytes: id, bounds << 12, up to 4 SegRef references and 4 neighbors of each
// of two kinds). Pointer t is first used to lay out the block, then to walk the text
// Розбирає розділ гонки src (RaceCfg_Parse) і будує блок записів gRaceCfg.unk0: «[START]» і «[FINISH]» (id, межа <<
// 16, напрям, ділянка; «_CHECKER» — ще три числа), «[RMAGIC]» у unk4; після «[RACEINTS]» — по рядку на кожну з count
// ділянок (0x78 байтів: id, межі << 12, до 4 посилань SegRef і по 4 сусіди двох видів). Покажчик t спершу служить для
// розкладання блоку, потім — для проходу по тексту

// Reads the race file: [START], [FINISH], their checkers and the list of route entries ([RMAGIC] — its number). One
// extra entry is added for the start
// Читає файл гонки: [START], [FINISH], їхні клітчасті смуги та список записів маршруту ([RMAGIC] — його число). Для
// старту додає ще один запис
void RaceCfg_Load(u8* src, s32 size) {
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
    start = gRaceCfg.text;
    len = gRaceCfg.textLen;
    if (gRaceCfg.count != -1) {
        n = (gRaceCfg.count + 1) * 0x78;
        n += 0x38;
    } else {
        n = 0x1C;
    }
    blk = Mem_Alloc(n, 0);
    gRaceCfg.block = blk;
    if (blk == NULL) {
        BREAK_1_7(); // out of memory / немає пам'яті
    }
    t = (u8*)blk;
    gRaceCfg.start = (RaceMark*)t;
    t += 0x1C;
    Mem_Set32(blk, -1, 0x1C);
    if (gRaceCfg.count != -1) {
        gRaceCfg.finish = (RaceMark*)t;
        t += 0x1C;
        Mem_Set32(gRaceCfg.finish, -1, 0x1C);
        gRaceCfg.ents = (RouteEntry*)t;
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
            p = Cfg_ReadNumAfter(p, line, '=', &gRaceCfg.start->id);
            p = Cfg_ReadNumAfter(p, p, ' ', &v);
            gRaceCfg.start->pos = v << 16;
            p = Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.start->dir);
            Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.start->seg);
            e = (s32*)gRaceCfg.ents + gRaceCfg.count * 30;
            e[1] = -0x1000;
            e[2] = -0x1000;
            e[0] = -1;
            e[3] = 1;
            e[4] = 1;
            e[5] = gRaceCfg.start->id;
            e[6] = gRaceCfg.start->dir;
            SegRef_Fill((SegRef*)(e + 5));
            for (i = 0; i < 4; i++) {
                if (i > 0) {
                    Mem_Set32(e + 5 + i * 4, 0, 0x10);
                    e[5 + i * 4] = -1;
                }
                e[0x15 + i] = -1;
                e[0x19 + i] = -1;
            }
            id = gRaceCfg.start->id;
            *(u16*)(e + 0x1D) = 0xFFFF;
            *(s16*)((u8*)e + 0x76) = 0;
            e[0x15] = id;
            e[0x19] = gRaceCfg.start->seg;
            first = 0;
            if (gRaceCfg.count == -1) {
                return;
            }
        } else if (strncmp(key, "[FINISH]", 8) == 0) {
            p = Cfg_ReadNumAfter(p, line, '=', &gRaceCfg.finish->id);
            p = Cfg_ReadNumAfter(p, p, ' ', &v);
            gRaceCfg.finish->pos = v << 16;
            p = Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.finish->dir);
            Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.finish->seg);
        } else if (strncmp(key, "[START_CHECKER]", 15) == 0) {
            p = Cfg_ReadNumAfter(p, line, '=', &gRaceCfg.start->chkId);
            p = Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.start->chkPart);
            Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.start->chkFace);
        } else if (strncmp(key, "[FINISH_CHECKER]", 16) == 0) {
            p = Cfg_ReadNumAfter(p, line, '=', &gRaceCfg.finish->chkId);
            p = Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.finish->chkPart);
            Cfg_ReadNumAfter(p, p, ' ', &gRaceCfg.finish->chkFace);
        } else if (strncmp(key, "[RMAGIC]", 8) == 0) {
            Cfg_ReadNumAfter(p, line, '=', &gRaceCfg.magic);
        } else if (strncmp(key, "[GMAGIC]", 8) == 0) {
            Cfg_ReadNumAfter(p, line, '=', &v);
        } else if (strncmp(key, gTagRaceInts, 10) == 0) {
            inList = 1;
            left = gRaceCfg.count;
            e = (s32*)gRaceCfg.ents;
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

// Nobody has finished yet
// Ще ніхто не фінішував
void Finishers_Clear(void) {
    s32 i;

    for (i = 0; i < 18; i++) {
        gRaceResultsFrom1[i].id = -1;
        gRaceResultsFrom1[i].slot = -1;
        gRaceResultsFrom1[i].score = 0;
        gRaceResultsFrom1[i].time = 0;
    }
}

// Reads "<dir>grfN.txt" (N — player count) into the slot buffer
// Читає «<dir>grfN.txt» (N — кількість гравців) у буфер слотів
s32 Grf_Load(char* dir) {
    char path[0x80];
    s32 err = -1;
    s32 n = 0;
    u8* dst = (u8*)gBlkTbl->bufs;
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
    RaceCfg_Load(dst, n);
    Finishers_Clear();
    return 1;
}

// Frees the data of the race file
// Звільняє дані файлу гонки
void RaceCfg_Free(void) {
    if (*(void* P32*)&gRaceCfg != NULL) {
        Mem_Free(*(void* P32*)&gRaceCfg);
    }
}

// No track blocks are loaded
// Жодного блока траси не завантажено
void TrkSlots_ResetA(void) {
    s32 i;

    for (i = 0; i < 6; i++) {
        gTrkSlots[i].id = -1;
        gTrkSlots[i].side = 0;
        gTrkSlots[i].buf[0] = 0;
        gTrkSlots[i].buf[1] = 0;
    }
    gNumTrkSlots = 0;
    gLastTrkSlot = -1;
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
    gNumTrkSlots = 0;
    gLastTrkSlot = -1;
}

// No track blocks are loaded
// Жодного блока траси не завантажено
void TrkData_Reset(void) {
    gMapBufs[0] = 0;
    gMapBufs[1] = 0;
    TrkSlots_ResetA();
}

// Frees the track blocks
// Звільняє блоки траси
void TrkData_Free(void) {
    TrkSlots_ResetB();
    if (gMapBufs[0] != 0) {
        Mem_Free((void*)(u32)gMapBufs[0]);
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
    MapChunk* p = (MapChunk*)((u8*)(u32)buf);
    u8* end = (u8*)p + size;
    MapChunk* c;
    u32 n;

    for (; p < end; p = (MapChunk*)((u8*)p + c->size)) {
        c = p;
        n = c->size - 8;
        if (strncmp((char*)p, "MAP_", 4) == 0) {
            t = (IdTables*)((u8*)p + 8);
        } else if (strncmp((char*)p, "BTT_", 4) == 0) {
            t->tbl32 = (struct TrkEnt*)((u8*)p + 8);
            t->tbl32Count = n / 32;
        } else if (strncmp((char*)p, "BST_", 4) == 0) {
            t->ents = (RouteLinkEnt*)((u8*)p + 8);
            t->count = n / 8;
        } else if (strncmp((char*)p, "BIT_", 4) == 0) {
            t->tbl104 = (struct TrkLinks*)((u8*)p + 8);
            t->base = n / 104;
        } else if (strncmp((char*)p, "IPT_", 4) == 0) {
            t->list = (RouteGroup*)((u8*)p + 8);
            t->listCount = n / 12;
        } else if (strncmp((char*)p, "PDT_", 4) == 0) {
            t->items = (RouteGroup*)((u8*)p + 8);
            t->itemCount = n / 12;
        } else if (strncmp((char*)p, "GPDT", 4) == 0) {
            t->refs = (RouteGroup*)((u8*)p + 8);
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
    if (File_LoadAllocOnDevice(path, gFileDevice, (void* P32*)&gMapBufs[0], &size, 0) < 0) {
        BREAK_1_7(); // file not loaded / файл не завантажено
    }
    gIdTables = Map_ParseBlocks(gMapBufs[0], size);
    return 1;
}

// Loads the track map; always 1
// Завантажує мапу траси; завжди 1
s32 TrkMap_Load(s32 a) {
    Map_Load((char*)(u32)a);
    return 1;
}

// Loads the race file and the track map
// Завантажує файл гонки й мапу траси
s32 TrkData_Load(s32 a) {
    gTrkDataList = 0;
    Grf_Load((char*)(u32)a);
    TrkData_Reset();
    return (u8)TrkMap_Load(a) != 0;
}

// Frees the track data
// Звільняє дані траси
void TrkData_Unload(s32 a) {
    TrkData_Free();
}

// Race_InitWorld calls this function without a prototype (implicit declaration): with a prototype (u16 a) before the
// call I does not match
// Race_InitWorld викликає цю функцію без прототипу (неявне оголошення): з прототипом (u16 a) перед викликом I не
// збігається
void StartPos_Set(u16 a, s32 b, s32 c) {
    gPlayer1Route[2] = b;
    gPlayer1Route[0] = a;
    gPlayer1Route[1] = c;
    RouteAt_Set(RouteList_ForPos(0, gPlayer1Route), (RoutePos*)gPlayer1Route, (RouteAt*)gStartPos);
}

// Copies the route location of the start
// Копіює положення старту на маршруті
void StartPos_Copy(void* dst) {
    Mem_Copy32(dst, gStartPos, 0x20);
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

typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ s32 lo;
    /* 0x8 */ s32 hi;
    /* 0xC */ s16 var;
    /* 0xE */ s16 rad; // start radius (< 0 — take pos) / радіус старту (< 0 — узяти pos)
} MapPoint;
extern s32 gNextHazardPath;
extern s32 gNumHazardStarts;

// Sets up the hazards of the level: finds (or, if none was given, adds with variant -100) the picks gHazardPicks, for
// the two kinds of the current pair gEnvFile.pair collects the numbers of the needed paths in ids and, unless the pick
// gives a path itself, creates the start records gHazardStarts from the given points gHazardPoints (MapPoint) or player
// 1's position; then copies the paths into gHazardPathBuf and allocates the objects gHazardObjs.
// Готує небезпеки рівня: знаходить (або, якщо не задано, додає з варіантом -100) вибір gHazardPicks, для двох видів
// поточної пари gEnvFile.pair збирає в ids номери потрібних шляхів і, якщо вибір не задає шлях сам, створює записи
// старту gHazardStarts із заданих точок gHazardPoints (MapPoint) або позиції першого гравця; далі копіює шляхи в
// gHazardPathBuf і виділяє об'єкти gHazardObjs.
void Hazard_SetupStarts(void) {
    s32 ids[6];
    MapPick* e;
    MapStart* s;
    MapPoint* t;
    s32 pos;
    s32 i;
    s32 j;
    s32 k;
    s32 v;
    s32 n;
    s32 neg;
    s32 p;
    s32 m;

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
    gNextHazardPath = 0;
    gHazardStarts = Mem_Alloc(0x30, 0);
    gNumHazardStarts = 0;
    for (p = 0; p < 2; p++) {
        k = gEnvFile.pair[gHazardPairIdx][p];
        if ((u32)k >= 6) {
            break;
        }
        pos = 0;
        i = neg = 0;
        v = -1;
        for (; i < 2; i++) {
            if (gHazardPicks[i].kind < 0) {
                break;
            }
            e = gHazardPicks;
            if (e[i].kind == k) {
                neg = e[i].var < 0;
                v = ABS(e[i].var);
                pos = e[i].pos;
                break;
            }
        }
        if (neg) {
            if (v < 6) {
                e = gHazardPicks;
                ids[gNextHazardPath] = v;
                e[i].var = gNextHazardPath;
                gNextHazardPath++;
            }
            continue;
        }
        n = *(s32*)(gHazardCount);
        for (m = 0; m < n; m++) {
            s = &gHazardStarts[gNumHazardStarts];
            if (*(s32*)(gHazardCount) != 0) {
                t = &((MapPoint*)gHazardPoints)[m];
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
                s->slot[j] = gNextHazardPath;
                ids[gNextHazardPath] = gEnvFile.var[k][v][j];
                gNextHazardPath++;
            }
            gNumHazardStarts++;
        }
    }
    gHazardPathBuf = Mem_Alloc(0x750, 0);
    for (i = 0; i < gNextHazardPath; i++) {
        if (ids[i] < 40) {
            Mem_Copy32(&gHazardPathBuf[i], &gEnvFile.path[ids[i]], sizeof(Path138));
        } else {
            gHazardPathBuf[i].state = -1;
        }
    }
    for (; i < 6; i++) {
        gHazardPathBuf[i].state = 0;
    }
    gHazardsActive = 0;
    gHazardObjs = Mem_Alloc(0x348, 0);
    gHazardModels = Mem_Alloc(0x48, 0);
    for (p = 2; p >= 0; p--) {
        gHazardObjs[p].id = 0;
    }
}

// Frees the hazard objects and turns hazards off
// Звільняє об'єкти небезпек і вимикає їх
void Hazards_Free(void) {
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
    if (gHazardModels != NULL) {
        Mem_Free(gHazardModels);
        gHazardModels = NULL;
    }
    gHazardsActive = 0;
}
