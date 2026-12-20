#ifndef GAME_H
#define GAME_H

#include "common.h"
#include "psyq.h"

// Overlay bits for Overlay_Load and the gLoadedOverlays masks
// Біти оверлеїв для Overlay_Load і маски gLoadedOverlays
#define OVL_I 0x02 // rashcdi.bin
#define OVL_G 0x04 // rashcdg.bin, race / rashcdg.bin, гонка
#define OVL_R 0x08 // rashcdr.bin, not on the disc / rashcdr.bin, на диску немає
#define OVL_F 0x10 // rashcdf.bin, menu / rashcdf.bin, меню

// Game state, pointed to by gGameState (the structure itself lives in gGameStateData)
// Стан гри, на нього вказує gGameState (сама структура лежить у gGameStateData)
typedef struct {
    /* 0x00 */ s8 mode; // 0 — exit, 2 — menu (Menu_Loop); 3 and 5 are also used / 0 — вихід, 2 — меню (Menu_Loop); бувають ще 3 і 5
    /* 0x01 */ s8 resumeMode;
    /* 0x02 */ s8 pauseRequest;
    /* 0x03 */ s8 warmUp;
    /* 0x04 */ u8 raceMode; // game mode = gSave.mode (Menu_ApplyModeFlags: 4, 8, 0x10, 0x11, 0x18); for mode == 0x20 — by rank: 0x22 (0, 2, 4), 0x24 (1), 0x21 (3), 0x2C (5). Bit 0x10 — two-player split screen (menu items 27, 28, 30); bit 0x20 — the «Jail Break» campaign (FESTRING string 0x2B: ranks, gangs, nitro stock between races) / режим гри = gSave.mode (Menu_ApplyModeFlags: 4, 8, 0x10, 0x11, 0x18); за mode == 0x20 — за rank: 0x22 (0, 2, 4), 0x24 (1), 0x21 (3), 0x2C (5). Біт 0x10 — гра вдвох на розділеному екрані (пункти меню 27, 28, 30); біт 0x20 — кампанія «Jail Break» (рядок FESTRING 0x2B: звання, банди, запас нітро між гонками)
    /* 0x05 */ s8 raceFlags; // bit 0 — optFlags & 0x10, bit 1 — optFlags & 0x20 (Menu_ApplyToGame) / біт 0 — optFlags & 0x10, біт 1 — optFlags & 0x20 (Menu_ApplyToGame)
    /* 0x06 */ u8 rival; // opponent racer number in the mode with bit 0 of raceMode / номер гонщика-суперника в режимі з бітом 0 raceMode
    /* 0x07 */ u8 arrestQuota; // arrest quota in the cop game (default 3; by rank — gRankQuotas; GAMESTRG «Quota:», «Arrests:») / норма арештів у грі за поліцейського (типово 3; за званням — gRankQuotas; GAMESTRG «Quota:», «Arrests:»)
    /* 0x08 */ u16 timeLimit;
    /* 0x0A */ u8 monkey[2]; // monkey (passenger) of player i: 0 — none, 1 — human (controllers 2 and 3; blocks the menu if it does not respond), 2 — AI (Rivals_StepMood) / мавпа (пасажир) гравця i: 0 — немає, 1 — людина (контролери 2 і 3; блокує меню, якщо не відповідає), 2 — ШІ (Rivals_StepMood)
    /* 0x0C */ s32 time;
    /* 0x10 */ s32 frame; // frame counter / лічильник кадрів
    /* 0x14 */ s32 prevTime; // unkC on the previous frame (Pad_Frame) / unkC на попередньому кадрі (Pad_Frame)
    /* 0x18 */ s32 dtRaw; // frames since the previous step / кадрів від попереднього кроку
    /* 0x1C */ s32 dt; // the same, clamped to 30 / те саме, обмежене 30
    /* 0x20 */ s32 tickTime; // frames since the previous Frame_Tick call / кадрів від попереднього виклику Frame_Tick
    /* 0x24 */ s32 savedSp; // stack during InstPool_Step with the stack in scratchpad (main.c) / стек на час InstPool_Step зі стеком у scratchpad (main.c)
    /* 0x28 */ s16 stall;
    /* 0x2A */ s16 stallOver;
    /* 0x2C */ s32 stallTime;
    /* 0x30 */ u32 numPlayers;
    /* 0x34 */ u32 numPads; // controllers to poll (Pad_Poll) / контролерів для опитування (Pad_Poll)
    /* 0x38 */ s8 unk38;
    /* 0x39 */ u8 eventStage; // 1 or 2 — string in gCheckpoints (Player1_StepApproach) / 1 чи 2 — рядок у gCheckpoints (Player1_StepApproach)
    /* 0x3A */ s16 rankTier; // 0..3 by rank (Menu_ApplyToGame); SaveSlot_Restore and GameState_FromSave write the raw rank here / 0..3 за званням (Menu_ApplyToGame); SaveSlot_Restore і GameState_FromSave пишуть сюди сирий rank
    /* 0x3C */ s32 difficulty; // difficulty level 0..2 (Menu_ApplyToGame reduces rank 0..5; «LEVEL%ld» = difficulty + 1); SaveSlot_Restore and GameState_FromSave write the raw rank / рівень складності 0..2 (rank 0..5 зводить Menu_ApplyToGame; «LEVEL%ld» = difficulty + 1); SaveSlot_Restore і GameState_FromSave пишуть сирий rank
    /* 0x40 */ s32 course; // track (gSave.course) / траса (gSave.course)
    /* 0x44 */ s32 qualified; // qualifications passed (gSave.qualified) / кваліфікацій пройдено (gSave.qualified)
    /* 0x48 */ s32 playerBike[2]; // player choice; divided by 9 it is the index into gEngineTunes / вибір гравця; поділений на 9 — індекс у gEngineTunes
    /* 0x50 */ s8 pad50[8];
    /* 0x58 */ s32 unk58;
    /* 0x5C */ s32 unk5C;
    /* 0x60 */ s32 unk60;
    /* 0x64 */ s32 loadTicks; // reset to zero every 60 frames / обнуляється раз на 60 кадрів
} GameState;

// Word at gs+4 (raceMode and the three bytes after it). raceMode is usually read as a byte, but Racers_UpdateFrame
// checks bits 0x18 via lw: this happens when the original accessed these flags as a word
// Слово за адресою gs+4 (raceMode і три байти за ним). Зазвичай raceMode читають як байт, але Racers_UpdateFrame
// перевіряє біти 0x18 через lw: так виходить, коли оригінал звертався до цих прапорців як до слова
#define GS_FLAGS_WORD(gs) (*(u32*)&(gs)->raceMode)


// Racer object; its model has the same type (field model)
// Об'єкт гонщика; той самий тип має і його модель (поле model)
typedef struct ModelInst ModelInst;

// Model description, pointed to by Racer.def
// Опис моделі, на нього вказує Racer.def
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ u16 numFixedParts; // parts drawn always; their face groups come first / частини, які малюють завжди; їхні групи граней ідуть першими
    /* 0x06 */ u16 numParts; // parts switched by the 4-bit masks (Model_DrawPartsMasked) / частини, які вмикають 4-бітові маски (Model_DrawPartsMasked)
    /* 0x08 */ s32 modelId; // model id (Model_InitVariants: 300, 0x13B, 0x135 — fixed palettes) / id моделі (Model_InitVariants: 300, 0x13B, 0x135 — сталі палітри)
    /* 0x0C */ u8 padC[2];
    /* 0x0E */ u16 info; // bits 3-6: variety, bits 12-15: vertex shift / біти 3-6: різновид, біти 12-15: зсув для вершин
    /* 0x10 */ s32 sectMargin;
    /* 0x14 */ u8 pad14[0x18 - 0x14];
    /* 0x18 */ u16 numBones;
    /* 0x1A */ u8 pad1A[2];
    /* 0x1C */ s32 key; // variant key for gModelVars (ModelSet_InitVar) / ключ варіанта для gModelVars (ModelSet_InitVar)
    // 0x20–0x30: in the file — offsets from the start of the description, ModelSet_AddDef turns them into pointers (0 —
    // NULL for 0x28–0x30)
    // 0x20–0x30: у файлі — зміщення від початку опису, ModelSet_AddDef перетворює їх на вказівники (0 — NULL для
    // 0x28–0x30)
    /* 0x20 */ u8* P32 unk20;
    /* 0x24 */ u32* P32 groups; // groups of two words: first entry << 3 and entry count (ModelGrp_TransformClip) / групи по два слова: перший запис << 3 і кількість записів (ModelGrp_TransformClip)
    /* 0x28 */ u8* P32 normals; // normals or face groups (FaceGroup) / нормалі або групи граней (FaceGroup)
    /* 0x2C */ u8* P32 unk2C;
    /* 0x30 */ u8* P32 unk30;
    /* 0x34 */ u8* P32 data; // entries of 8 bytes / записи по 8 байтів
    /* 0x38 */ u8* P32 faces; // textured faces of 5 (triangle) or 6 (quad) words / текстуровані грані по 5 (трикутник) або 6 (чотирикутник) слів
    /* 0x3C */ u8* P32 facesG; // the same for Gouraud faces / те саме для граней із гуро-тонуванням
} ModelDef;

// Model bone: values and a 3x3 rotation matrix (4096 = 1.0)
// Кістка моделі: значення й матриця обертання 3x3 (4096 = 1.0)
typedef struct {
    /* 0x00 */ u8* P32 part; // model part (DPD3 block) from ModelSetEntry.parts / частина моделі (блок DPD3) з ModelSetEntry.parts
    /* 0x04 */ s16 m[3][3];
    /* 0x16 */ s16 pad16;
} Bone;

typedef struct {
    /* 0x00 */ u8 pad0[0x18];
    /* 0x18 */ s16 x;
    /* 0x1A */ s16 y;
    /* 0x1C */ s16 z;
} ModelPoint;

typedef struct {
    /* 0x0 */ ModelDef* P32 def;
    /* 0x4 */ u8* P32* P32 parts; // model parts (DPD3 blocks) by bone number; copied into Bone.part / частини моделі (блоки DPD3) за номером кістки; копіюються в Bone.part
    /* 0x8 */ ModelPoint* P32 point;
} ModelSetEntry;

// Model variant set (Racer.sets)
// Набір варіантів моделі (Racer.sets)
typedef struct {
    /* 0x0 */ s32 id; // 0 — free entry / 0 — вільний запис
    /* 0x4 */ u8 count;
    /* 0x5 */ u8 pad5;
    /* 0x6 */ u8 ready; // all parts loaded (ModelSet_AddPart) / завантажено всі частини (ModelSet_AddPart)
    /* 0x7 */ s8 var; // default palette variant (ModelVar_Select) / типовий варіант палітри (ModelVar_Select)
    /* 0x8 */ ModelSetEntry* P32 entries;
    /* 0xC */ u8* P32 extra; // model file data, if it must be kept (written by Model_Register, freed by ModelSet_Free) / дані файлу моделі, якщо їх треба зберегти (пише Model_Register, звільняє ModelSet_Free)
} ModelSet;

// Racer hit history entry (Racer.hits, count in Racer.numHits)
// Запис історії ударів гонщика (Racer.hits, кількість у Racer.numHits)
typedef struct {
    /* 0x0 */ u16 type; // 0x10 — Pad_Frame calls Anim_StepEvents instead of Player_ReadAttack / 0x10 — Pad_Frame викликає Anim_StepEvents замість Player_ReadAttack
    /* 0x2 */ u16 id;
    /* 0x4 */ u16 power;
    /* 0x6 */ u16 time; // frame gGameState->frame / 30 with flags 0xC000 / кадр gGameState->frame / 30 з прапорцями 0xC000
} HitHist;

// Racer state in the race (Racer.slot): slot number (low 4 bits of unk1) and state code
// (5 — just created), finishing place
// Стан гонщика в заїзді (Racer.slot): номер слота (молодші 4 біти unk1) і код стану
// (5 — щойно створений), місце на фініші
typedef struct ObjSlotInfo {
    /* 0x00 */ u8 flags;
    /* 0x01 */ u8 classRank;
    /* 0x02 */ u8 mood;
    /* 0x03 */ u8 moodPeriod;
    /* 0x04 */ s32 moodTime;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ u8 stats[4];
    /* 0x10 */ s8 attitude[18]; // one byte per each of the 18 entries of gRacerProfiles (Racer_AdjustGangAttitudes) / по байту на кожен із 18 записів gRacerProfiles (Racer_AdjustGangAttitudes)
    /* 0x22 */ u8 pad22[2];
    /* 0x24 */ u8 unk24;
    /* 0x25 */ u8 unk25;
    /* 0x26 */ u8 nameStr; // name tag string index in table gStrings (Hud_DrawNameTags in overlay G) / індекс рядка-підпису в таблиці gStrings (Hud_DrawNameTags в оверлеї G)
    /* 0x27 */ u8 place; // 1..18 — place (index into gRaceResults), >= 0xF8 — special values / 1..18 — місце (індекс у gRaceResults), >= 0xF8 — особливі значення
    /* 0x28 */ s32 finishTime; // > 0 — finished (in Results_Record goes to RaceResult.unkC) / > 0 — фінішував (у Results_Record іде в RaceResult.unkC)
    /* 0x2C */ s16 weaponMask;
    /* 0x2E */ u8 weapon; // low 4 bits — sound number / молодші 4 біти — номер для звуку
    /* 0x2F */ u8 weaponUses;
    /* 0x30 */ s32 weaponCounts;
    /* 0x34 */ u8 attackCodes[8];
    /* 0x3C */ u8 attack;
    /* 0x3D */ u8 combo;
    /* 0x3E */ u8 pad3E[2];
    /* 0x40 */ u16 hitBy; // argument of Racers_MarkHit (Racer_ReactToHit) / аргумент Racers_MarkHit (Racer_ReactToHit)
    /* 0x42 */ u8 pad42[2];
    /* 0x44 */ u8 unk44; // bit 0 — crossed the lap marker backwards (Track_UpdateDists) / біт 0 — перетнув позначку кола назад (Track_UpdateDists)
    /* 0x45 */ u8 unk45;
    /* 0x46 */ u8 unk46;
    /* 0x47 */ u8 unk47;
} ObjSlotInfo;

typedef struct BikeSpec {
    /* 0x000 */ u8 pad0[0xC];
    /* 0x00C */ s32 maxBrakeForce; // Racer.maxBrake at the start = maxBrakeForce * g / mass / Racer.maxBrake на старті = maxBrakeForce * g / mass
    /* 0x010 */ s32 mass;
    /* 0x014 */ s32 gearRatios[10];
    /* 0x03C */ u8 pad3C[0xB0 - 0x3C];
    /* 0x0B0 */ s32 unkB0;
    /* 0x0B4 */ s32 redline;
    /* 0x0B8 */ s32 unkB8;
    /* 0x0BC */ s32 maxTorque;
    /* 0x0C0 */ s32 leanGrip; // tyre grip per unit of lean (Racer_SlipInl) / зчеплення шин на одиницю нахилу (Racer_SlipInl)
    /* 0x0C4 */ s32 brakeSlip; // slip added by the brake (Racer_SlipInl) / ковзання від гальма (Racer_SlipInl)
    /* 0x0C8 */ s32 driveSlip; // slip added by the throttle (Racer_SlipInl) / ковзання від газу (Racer_SlipInl)
    /* 0x0CC */ s32 unkCC;
    /* 0x0D0 */ s32 unkD0;
    /* 0x0D4 */ s32 unkD4;
    /* 0x0D8 */ s32 unkD8;
    /* 0x0DC */ s32 unkDC;
    /* 0x0E0 */ s32 topSpeed; // speed / швидкість
    /* 0x0E4 */ s32 maxSteer; // limit of the steering angle 0x27C / межа кута керма 0x27C
    /* 0x0E8 */ s32 maxYawRate; // limit of Racer.yawRate / межа Racer.yawRate
    /* 0x0EC */ s32 extraSteer; // extra steering angle at the unk12C limit (Steer_UpdateList) / додатковий кут керма на межі unk12C (Steer_UpdateList)
    /* 0x0F0 */ s32 unkF0;
    /* 0x0F4 */ s32 unkF4;
    /* 0x0F8 */ s32 unkF8[4];
    /* 0x108 */ s32 unk108;
    /* 0x10C */ s32 unk10C;
    /* 0x110 */ s32 unk110;
    /* 0x114 */ u8 pad114[4];
    /* 0x118 */ s32 unk118;
    /* 0x11C */ s32 unk11C;
    /* 0x120 */ s32 unk120;
    /* 0x124 */ s32 unk124;
    /* 0x128 */ s32 steerLo; // steering angle limits for the coefficient u260.bike.steerRatio (Steer_UpdateList) / межі кута керма для коефіцієнта u260.bike.steerRatio (Steer_UpdateList)
    /* 0x12C */ s32 steerHi;
    /* 0x130 */ s32 unk130;
    /* 0x134 */ s32 unk134;
    /* 0x138 */ s32 unk138;
    /* 0x13C */ s32 unk13C;
    /* 0x140 */ s32 unk140;
    /* 0x144 */ s32 unk144;
    /* 0x148 */ s32 unk148;
    /* 0x14C */ s32 unk14C;
    /* 0x150 */ s32 unk150;
    /* 0x154 */ s32 driveRise; // how fast Racer.driveForce follows the throttle, share of maxDrive per second / як швидко Racer.driveForce іде за газом, частка maxDrive за секунду
    /* 0x158 */ s32 driveFall;
    /* 0x15C */ s32 brakeRise; // the same for the brake force at Racer+0x254 / те саме для сили гальма за Racer+0x254
    /* 0x160 */ s32 brakeFall;
    /* 0x164 */ s32 speedLo; // the parameters below are linear between speeds speedLo and speedHi: value at Lo, at Hi, slope / параметри нижче лінійні між швидкостями speedLo і speedHi: значення на Lo, на Hi, нахил
    /* 0x168 */ s32 speedHi;
    /* 0x16C */ s32 steerBackLo; // rate at which the handlebar returns to the centre (Racer_UpdateTurn) / швидкість повернення керма до центру (Racer_UpdateTurn)
    /* 0x170 */ s32 steerBackHi;
    /* 0x174 */ s32 steerBackSlope;
    /* 0x178 */ s32 turnAccelLo; // yaw acceleration (Racer.yawAccel) in a turn / прискорення повороту (Racer.yawAccel) у віражі
    /* 0x17C */ s32 turnAccelHi;
    /* 0x180 */ s32 turnAccelSlope;
    /* 0x184 */ s32 steerGainLo; // handlebar gain (Racer_Steer) / чутливість керма (Racer_Steer)
    /* 0x188 */ s32 steerGainHi;
    /* 0x18C */ s32 steerGainSlope;
    /* 0x190 */ s32 unk190;
    /* 0x194 */ s32 unk194;
    /* 0x198 */ s32 unk198;
    /* 0x19C */ u8 pad19C[0x1BD - 0x19C];
    /* 0x1BD */ u8 baseNitros; // bike nitro (zeroed in the Jail Break campaign, raceMode & 0x20: there nitro comes from the nitroStock reserve) / нітро мотоцикла (у кампанії Jail Break, raceMode & 0x20, обнуляються: там нітро — із запасу nitroStock)
    /* 0x1BE */ u8 pad1BE[2];
} BikeSpec;

// Route position: key — type (high 16 bits: 0 — segment, 1 — fork) and id, dir — direction of travel,
// pos — position from the start of the segment (16.16).
// key is built from RouteEnt.hi and the low half of RouteEnt.lo (RoutePos_FromAt).
// In the racer object it lives at 0x168 (Racer.route, RacerSub.route, RouteMover.route)
// Позиція на маршруті: key — тип (старші 16 бітів: 0 — ділянка, 1 — розвилка) і id, dir — напрям руху,
// pos — позиція від початку ділянки (16.16).
// key складають із RouteEnt.hi і молодшої половини RouteEnt.lo (RoutePos_FromAt).
// В об'єкті гонщика лежить за 0x168 (Racer.route, RacerSub.route, RouteMover.route)
typedef struct {
    /* 0x0 */ u32 key;
    /* 0x4 */ s32 dir;
    /* 0x8 */ s32 pos;
} RoutePos;

// Route location (a copy of RouteAtRaw with typed fields)
// Положення на маршруті (копія RouteAtRaw з типізованими полями)
typedef struct RouteAt {
    /* 0x00 */ struct RouteList* P32 list;
    /* 0x04 */ struct RouteEnt* P32 route;
    /* 0x08 */ struct RouteSeg* P32 seg;
    /* 0x0C */ struct RouteNode* P32 node;
    /* 0x10 */ s32 side;
    /* 0x14 */ s32 along;
    /* 0x18 */ struct RouteGroup* P32 grp; // group from the gIdTables->list list for the fork (NULL — none) / група зі списку gIdTables->list для розгалуження (NULL — немає)
    /* 0x1C */ struct RouteGroup* P32 item; // its element that leads to the current segment / її елемент, що веде на поточну ділянку
} RouteAt;

// GTE matrix: 4.12 rotation and translation
// Матриця GTE: поворот 4.12 і зсув
typedef struct {
    /* 0x00 */ s16 m[3][3];
    /* 0x14 */ s32 t[3];
} Mat;

typedef struct Racer {
    /* 0x000 */ ModelDef* P32 def;
    /* 0x004 */ Bone* P32 bones;
    /* 0x008 */ s8 setIdx; // current variant in sets / поточний варіант у sets
    /* 0x009 */ u8 drawFlags;
    /* 0x00A */ s8 variant[2]; // model variant for each player (Model_SetVariant) / варіант моделі для кожного гравця (Model_SetVariant)
    /* 0x00C */ s32 pos[3]; // position >> 10 (Obj_PrepareDraw) / позиція >> 10 (Obj_PrepareDraw)
    /* 0x018 */ u8 pad18[4];
    /* 0x01C */ s16 modelOfs[3]; // offset of the position in the model's axes (bit 2 in unk9; Obj_IsVisible) / зсув позиції в осях моделі (біт 2 в unk9; Obj_IsVisible)
    /* 0x022 */ u8 pad22[2];
    /* 0x024 */ u32 flags0 : 5;
    /* 0x024 */ u32 shade : 2; // 1 — no shadow (Obj_IsVisible) / 1 — без тіні (Obj_IsVisible)
    /* 0x024 */ u32 hasShadow : 1; // the shadow is drawn in this frame / тінь малюється в цьому кадрі
    /* 0x024 */ u32 flags8 : 3;
    /* 0x024 */ u32 flag11 : 1;
    /* 0x024 */ u32 palette : 6; // bits 12–17: Racer_SpawnSidecar writes Player_PaletteVariant() + 2 here / біти 12–17: Racer_SpawnSidecar пише сюди Player_PaletteVariant() + 2
    /* 0x024 */ u32 flag18 : 1;
    /* 0x024 */ u32 flags19 : 8;
    /* 0x024 */ u32 flag27 : 1; // linked into the object lists (ObjNode_RemoveAll on freeing) / є у списках об'єктів (при звільненні ObjNode_RemoveAll)
    /* 0x024 */ u32 flags28 : 4;
    /* 0x028 */ s32 sectMargin;
    /* 0x02C */ s32 playerDist[2]; // approximate distance to each player, >> 10 (Obj_UpdatePlayerDist) / наближена відстань до кожного гравця, >> 10 (Obj_UpdatePlayerDist)
    /* 0x034 */ struct Racer* P32 owner; // the object this one is a part of, or NULL / об'єкт, частиною якого є цей, або NULL
    struct {
        /* 0x0 */ struct Racer* P32 obj;
        /* 0x4 */ s32 unk4;
    } parts[2]; // 0x038

    /* 0x048 */ s8 kind; // 3 — matrix in m, otherwise in bones[0].m / 3 — матриця в m, інакше в bones[0].m
    /* 0x049 */ u8 pad49[0x4C - 0x49];
    /* 0x04C */ s32 scale;
    /* 0x050 */ s32 viewPos[3]; // position in camera space (Obj_IsVisible) / позиція в просторі камери (Obj_IsVisible)
    /* 0x05C */ u8 pad5C[4];
    /* 0x060 */ ModelSet* P32 sets;
    /* 0x064 */ s32* P32 lodBounds;
    /* 0x068 */ s16 m[3][3]; // own rotation matrix (kind 3) / власна матриця обертання (вид 3)
    /* 0x07A */ u8 pad7A[0x88 - 0x7A];
    /* 0x088 */ Mat viewM; // copy of the matrix for drawing (Obj_IsVisible) / копія матриці для малювання (Obj_IsVisible)
    /* 0x0A8 */ struct Racer* P32 nextVisible; // list gVisibleList / список gVisibleList
    /* 0x0AC */ u16 id;
    /* 0x0AE */ u8 padAE[0xB0 - 0xAE];
    /* 0x0B0 */ s32 section;
    /* 0x0B4 */ u32 state;
    /* 0x0B8 */ s32 x;
    /* 0x0BC */ s32 y;
    /* 0x0C0 */ s32 z;
    /* 0x0C4 */ u8 padC4[0xF4 - 0xC4]; // for obstacle objects, the box vertices are here (Obj_UpdateBox: 8 × s32[3]) / в об'єктів-перешкод тут вершини коробки (Obj_UpdateBox: 8 × s32[3])
    /* 0x0F4 */ s32 nextPos[3]; // next position / наступна позиція
    /* 0x100 */ s32 groundNode; // route node (RouteNode*) / вузол маршруту (RouteNode*)
    /* 0x104 */ s32 groundDist2; // distance to the plane with normal groundNormal2 / відстань до площини з нормаллю groundNormal2
    /* 0x108 */ u8 pad108[4];
    /* 0x10C */ s16 groundNormal[3]; // road contact normal (4.12, Racer_CollideGround) / нормаль контакту з дорогою (4.12, Racer_CollideGround)
    /* 0x112 */ s16 groundNormal2[3]; // second contact vector (4.12; Racer_CollideGround) / другий вектор контакту (4.12; Racer_CollideGround)
    /* 0x118 */ s32 groundPoint[3]; // point of the road plane under nextPos / точка площини дороги під nextPos
    /* 0x124 */ s32 heading; // direction-of-travel angle (Fix_Atan2 of baseRot[2]) / кут напрямку руху (Fix_Atan2 від baseRot[2])
    /* 0x128 */ s32 headCos;
    /* 0x12C */ s32 headSin;
    /* 0x130 */ s32 halfWidth;
    /* 0x134 */ s32 halfLength;
    /* 0x138 */ s32 height;
    /* 0x13C */ s32 mass;
    /* 0x140 */ s16 active;
    /* 0x142 */ u8 pad142[2];
    /* 0x144 */ s32 trackDist; // distance along the track / відстань уздовж траси
    /* 0x148 */ RouteAt at; // route location / положення на маршруті
    /* 0x168 */ RoutePos route; // for kind 0, id — segment direction (Route_FindDir) / для виду 0 id — напрямок ділянки (Route_FindDir)
    /* 0x174 */ s32 road[4]; // 0x174–0x1AB are copied as one block (Mem_Copy32, 0x38) / 0x174–0x1AB копіюють одним блоком (Mem_Copy32, 0x38)
    /* 0x184 */ union {
        s32 v;
        u32 flags; // bit 0 — on a surface, 0x10 — sliding, 0x40; bits 8–19 and 20+ — codes / біт 0 — на поверхні, 0x10 — ковзання, 0x40; біти 8–19 і 20+ — коди
    } u184;
    /* 0x188 */ s32 unk188[9];
    /* 0x1AC */ struct RouteEntry* P32 routeEnt; // current route entry (RouteEntry, cddir.h) / поточний запис маршруту (RouteEntry, cddir.h)
    /* 0x1B0 */ s16 rot[4][3]; // orientation 4.12 (like Player.rot); rot[3] — copy of rot[2] (Model_StartSlide) / орієнтація 4.12 (як Player.rot); rot[3] — копія rot[2] (Model_StartSlide)
    /* 0x1C8 */ s32 vel[3]; // velocity (x, y, z) / швидкість (x, y, z)
    /* 0x1D4 */ s32 prevPos[3];
    /* 0x1E0 */ s32 speed; // speed magnitude (Vlc_Follow) / модуль швидкості (Vlc_Follow)
    /* 0x1E4 */ s32 accel;
    /* 0x1E8 */ s32 yawRate;
    /* 0x1EC */ s32 zoneList;
    /* 0x1F0 */ s32 zoneRef;
    /* 0x1F4 */ u8 pad1F4[0x1F8 - 0x1F4];
    /* 0x1F8 */ s32 basePos[3]; // position (16.16) / позиція (16.16)
    /* 0x204 */ s16 baseRot[3][3]; // previous rot[0..2]; [2] — direction of travel (4.12) / попередня rot[0..2]; [2] — напрямок руху (4.12)
    /* 0x216 */ s8 unk216; // index into gNodeTexNos (like TrackObj.unk216) / індекс у gNodeTexNos (як TrackObj.unk216)
    /* 0x217 */ s8 unk217;
    /* 0x218 */ s32 unk218;
    /* 0x21C */ ModelInst* P32 inst;
    /* 0x220 */ u16 anim; // animation (index into gAnimDefs; Racer_SetAnim) / анімація (індекс у gAnimDefs; Racer_SetAnim)
    /* 0x222 */ u8 unk222;
    /* 0x223 */ s8 resetMark; // < 0 — reset to the start (Objs_ResetMarked) / < 0 — скинути на старт (Objs_ResetMarked)
    /* 0x224 */ s32 animStart; // gGameState->frame at the moment of Racer_SetAnim / кадр gGameState->frame на момент Racer_SetAnim
    /* 0x228 */ u32 moveFlags; // bit 26 — see Racer_UpdateMountState / біт 26 — див. Racer_UpdateMountState
    /* 0x22C */ BikeSpec* P32 spec;
    /* 0x230 */ u32 input;
    /* 0x234 */ u32 rideFlags; // bit 9 — nitro on / біт 9 — нітро ввімкнено
    /* 0x238 */ union {
        u32 flags; // state flags (bits 9–10 — airborne/falling) / прапорці стану (біти 9–10 — у повітрі/падіння)
        struct {
            u8 phase; // in a model: current phase of animation events (Anim_StepEvents) / у моделі: поточна фаза анімаційних подій (Anim_StepEvents)
            u8 grp; // in a model: group in gAnimGrps / у моделі: група в gAnimGrps
            u8 step; // in a model: position in the animQueue queue (RacerModel_StepAnimQueue) / у моделі: позиція в черзі animQueue (RacerModel_StepAnimQueue)
            s8 slot; // in a model: node index in gWeaponModels (0xAC each) / у моделі: індекс вузла в gWeaponModels (по 0xAC)
        } anim;
    } u238;
    /* 0x23C */ u8 modelBits;
    /* 0x23D */ u8 animDone; // in a model: bits of animation event steps already marked / у моделі: біти вже позначених кроків анімаційних подій
    /* 0x23E */ u8 animQueue[2]; // in a model: queue of animation codes (0x3F — end); the index may go past 0x240 / у моделі: черга кодів анімацій (0x3F — кінець); індекс може виходити за 0x240
    /* 0x240 */ s32 fwdSpeed;
    /* 0x244 */ s32 unk244; // for a racer on foot, 0x244–0x24C — the point near the bike he walks to (Rider_WalkToBike) / у пішого гонщика 0x244–0x24C — точка біля мотоцикла, куди він іде (Rider_WalkToBike)
    /* 0x248 */ s32 yawAccel; // yaw acceleration; on foot — WALK_Y / прискорення повороту; пішки — WALK_Y
    /* 0x24C */ s32 driveForce; // drive acceleration from the throttle; on foot — WALK_Z / прискорення від газу; пішки — WALK_Z
    /* 0x250 */ s32 maxDrive; // limit of driveForce (from BikeSpec.maxTorque) / межа driveForce (з BikeSpec.maxTorque)
    /* 0x254 */ struct Racer* P32 rider; // who is riding (for a bike); Racer_ResetPhysics zeroes it / хто керує (для мотоцикла); Racer_ResetPhysics обнуляє
    /* 0x258 */ s32 maxBrake; // limit of the brake force (Racer+0x254 of a bike) / межа сили гальма (Racer+0x254 у мотоцикла)
    /* 0x25C */ union {
        u32 animClass; // in a model (group 1): animation class from field [1] of the gAnimDefs entry (0–4; Racer_SetAnim) / у моделі (група 1): клас анімації за полем [1] запису gAnimDefs (0–4; Racer_SetAnim)
        s32 rpm; // in a racer (group 0): engine RPM, 16.16 (engine sound pitch) / у гонщика (група 0): оберти двигуна, 16.16 (висота звуку двигуна)
    } u25C;
    // 0x260–0x2CF: in a racer this is physics (bike, Racer_ResetPhysics), in a model object at 0x354 — a chain of model
    // ids (mdl)
    // 0x260–0x2CF: у гонщика тут фізика (bike, Racer_ResetPhysics), в об'єкта-моделі за 0x354 — ланцюжок id моделей
    // (mdl)
    union {
        struct {
            /* 0x260 */ u16 unk260; // number of steps in path (Anim_FindPath) / кількість кроків у path (Anim_FindPath)
            /* 0x262 */ u16 path[55]; // path model ids, except the last / id моделей шляху, крім останнього
        } mdl;
        struct {
            /* 0x260 */ s32 unk260;
            /* 0x264 */ u8 pad264[4];
            /* 0x268 */ s32 pitch;
            /* 0x26C */ s32 pitchAccel;
            /* 0x270 */ s32 pitchRate;
            /* 0x274 */ s32 prevPitch;
            /* 0x278 */ s32 pitchTime;
            /* 0x27C */ s32 steerAngle;
            /* 0x280 */ s32 steerRate;
            /* 0x284 */ s32 steerTarget;
            /* 0x288 */ s32 botLean; // smoothed lean angle without 0x29C (Steer_UpdateList, for bots) / згладжений кут нахилу без 0x29C (Steer_UpdateList, для ботів)
            /* 0x28C */ s32 lean;
            /* 0x290 */ s32 leanRate;
            /* 0x294 */ s32 leanTarget;
            /* 0x298 */ s32 leanStart;
            /* 0x29C */ s32 slopeLean, steerRatio, slideAngle, slideRate, slideAccel, slideStart, unk2B4, unk2B8, unk2BC, nitroTimer, unk2C4, steerTime, unk2CC;
        } bike;
    } u260;
    /* 0x2D0 */ s32 knockAccel; // sideways push after a hit; while it is nonzero the rider does not steer / бічний поштовх після удару; поки не нуль, гонщик не кермує
    /* 0x2D4 */ s32 moveTime, movePeriod, gravSide, gravUp, gravFwd, prevYawRate, unk2EC, unk2F0, unk2F4, slopeForce, unk2FC, rideHeight, unk304, unk308, unk30C;
    /* 0x310 */ s32 frontPos[3];
    /* 0x31C */ s16 leanSide[3]; // three 4.12 vectors (Racer_ResetMotion: lean basis); Racer_Move writes s32 x/y/z − basePos here (raw access) / три вектори 4.12 (Racer_ResetMotion: базис нахилу); Racer_Move пише сюди s32 x/y/z − basePos (сирим доступом)
    /* 0x322 */ s16 leanUp[3];
    /* 0x328 */ s16 leanFwd[3];
    /* 0x32E */ s16 sideDir[3]; // side vector: baseRot[1] × rot[3] (Steer_UpdateList) or the obstacle normal (4.12) / бічний вектор: baseRot[1] × rot[3] (Steer_UpdateList) або нормаль перешкоди (4.12)
    /* 0x334 */ s16 wallDir[3];
    /* 0x33A */ s16 unk33A;
    /* 0x33C */ struct RouteNode* P32 markNode; // route node with a marker (Route_AdvanceTo) / вузол маршруту з позначкою (Route_AdvanceTo)
    /* 0x340 */ struct FollowObj* P32 follow; // whom the object follows (Vlc_Follow) / за ким іде об'єкт (Vlc_Follow)
    /* 0x344 */ s16 wheel[6];
    /* 0x350 */ s8 nitros; // nitro charges («Nitros:»; bit 0x200 in rideFlags — nitro on) / заряди нітро («Nitros:»; біт 0x200 у rideFlags — нітро ввімкнено)
    /* 0x351 */ s8 gear; // gear / передача
    /* 0x352 */ u8 nearDist;
    /* 0x353 */ u8 nearRank; // number of racers on screen with a smaller nearDist (Rivals_StepMood) / кількість гонщиків на екрані з меншим nearDist (Rivals_StepMood)
    /* 0x354 */ struct Racer* P32 model;
    /* 0x358 */ struct Racer* P32 partner;
    /* 0x35C */ s32 crashSpeed; // speed before bouncing off an obstacle (Racer_CollideObstacle) / швидкість до відскоку від перешкоди (Racer_CollideObstacle)
    /* 0x360 */ s16 crashDir[3]; // direction before the bounce (copy of rot[3]) / напрямок до відскоку (копія rot[3])
    /* 0x366 */ s16 voiceTime; // unkC >> 8 at the last voice line (Sfx_PlayVoice) / unkC >> 8 під час останньої репліки (Sfx_PlayVoice)
    /* 0x368 */ s16 unk368;
    /* 0x36A */ u8 pad36A[2];
    /* 0x36C */ s16 unk36C;
    /* 0x36E */ s16 unk36E;
    /* 0x370 */ s32 aimPoint[8]; // [0..2] — point the bot steers to, [3..5] — its offset or velocity / [0..2] — точка, куди кермує бот, [3..5] — її зсув або швидкість
    /* 0x390 */ u32 hitSet;
    /* 0x394 */ s32 unk394;
    /* 0x398 */ s32 targetSpeedSq;
    /* 0x39C */ s32 targetSpeed;
    /* 0x3A0 */ u8 botFlags; // bit 4 — excluded from selection (Cop_FindFree), bit 5 — set by Obj_CheckVisible / біт 4 — вилучений із вибору (Cop_FindFree), біт 5 — ставить Obj_CheckVisible
    /* 0x3A1 */ u8 pad3A1[0x3A4 - 0x3A1];
    /* 0x3A4 */ s32 unk3A4;
    /* 0x3A8 */ u8 pad3A8[0x3B0 - 0x3A8];
    /* 0x3B0 */ s16 unk3B0;
    /* 0x3B2 */ s8 numHits; // number of hits entries / кількість записів hits
    /* 0x3B3 */ s8 forkChoice; // remembered fork choice (Route_ChooseBranch), -1 — none / запам'ятований вибір розгалуження (Route_ChooseBranch), -1 — немає
    /* 0x3B4 */ struct RouteGroup* P32 forkGrp; // for which fork (RouteAt.unk18) / для якого розгалуження (RouteAt.unk18)
    /* 0x3B8 */ struct RouteGroup* P32 forkItem; // RouteAt.item (Route_ChooseBranch)
    /* 0x3BC */ HitHist hits[16];
    /* 0x43C */ ObjSlotInfo* P32 slot;
    /* 0x440 */ u8* P32 listNext; // state list node (gRacersOnTrack…; Racer_MoveToListEnd): next, prev — node addresses / вузол списку стану (gRacersOnTrack…; Racer_MoveToListEnd): next, prev — адреси вузлів
    /* 0x444 */ u8* P32 listPrev; // gRacerTbl stride — 0x448 / крок gRacerTbl — 0x448
} Racer;

// A racer on foot keeps the point near the bike he walks to in these fields (Rider_WalkToBike)
// Гонщик пішки тримає в цих полях точку біля мотоцикла, до якої йде (Rider_WalkToBike)
#define WALK_X unk244
#define WALK_Y yawAccel
#define WALK_Z driveForce

// Node of a doubly linked racer state list (Racer.listNext/listPrev); the list head has the same layout
// Вузол двобічно зв'язаного списку станів гонщиків (Racer.listNext/listPrev); голова списку має такий самий вигляд
typedef struct RacerNode {
    /* 0x0 */ struct RacerNode* P32 next;
    /* 0x4 */ struct RacerNode* P32 prev;
} RacerNode;

// Racer by node n of its list (the node is the Racer.listNext/listPrev pair, see RacerNode)
// Гонщик за вузлом n його списку (вузол — пара Racer.listNext/listPrev, див. RacerNode)
#define RACER_FROM_NODE(n) ((Racer*)((u8*)(n) - 0x440))
// Object number id (Racer.id) is a human racer: group 1 and the number within it is less than the player count.
// Comparison via `&` without a branch, as in the original
// Номер об'єкта id (Racer.id) — гонщик-людина: група 1 і номер у ній менший за кількість гравців.
// Порівняння через `&` без розгалуження, як в оригіналі
#define RACER_IS_HUMAN(id) ((((id) >> 5) == 1) & (((id) & 0x1F) < (s32)gGameState->numPlayers))

// Passenger (monkey) — an entry of the gPassengers array (0x274 bytes; group 1 of gRacerList, starts like Racer)
// Пасажир (мавпа) — запис масиву gPassengers (0x274 байти; група 1 gRacerList, початок як у Racer)
typedef struct {
    /* 0x000 */ u8 pad0[0xC];
    /* 0x00C */ s32 pos[3]; // starting position >> 10 / стартова позиція >> 10
    /* 0x018 */ u8 pad18[0xAC - 0x18];
    /* 0x0AC */ u16 id; // 0x20 + number (group 1 in gRacerList) / 0x20 + номер (група 1 у gRacerList)
    /* 0x0AE */ u8 padAE[0xB8 - 0xAE];
    /* 0x0B8 */ s32 x;
    /* 0x0BC */ s32 y;
    /* 0x0C0 */ s32 z;
    /* 0x0C4 */ u8 padC4[0x1E0 - 0xC4];
    /* 0x1E0 */ s32 speed;
    /* 0x1E4 */ u8 pad1E4[0x220 - 0x1E4];
    /* 0x220 */ u16 anim; // animation, like Racer.anim (Coll_RacerVsRacer checks 0x48–0x49) / анімація, як Racer.anim (Coll_RacerVsRacer перевіряє 0x48–0x49)
    /* 0x222 */ u8 pad222;
    /* 0x223 */ s8 resetMark; // < 0 — reset to the start (Objs_ResetMarked) / < 0 — скинути на старт (Objs_ResetMarked)
    /* 0x224 */ u8 pad224[4];
    /* 0x228 */ u32 moveFlags;
    /* 0x22C */ u8 pad22C[0x254 - 0x22C];
    /* 0x254 */ Racer* P32 rider; // the racer it sits behind / гонщик, за яким сидить
    /* 0x258 */ u8 pad258[4];
    /* 0x25C */ u32 animClass; // animation class, like Racer.u25C.animClass / клас анімації, як Racer.u25C.animClass
    /* 0x260 */ u8 pad260[0x274 - 0x260];
} Passenger;
extern Passenger* P32 gPassengers; // passengers (monkeys); allocated by Race_SpawnRacers, taken by Passenger_Alloc / пасажири (мавпи); виділяє Race_SpawnRacers, бере Passenger_Alloc

// Event entry (12 bytes) in a model's event list (the list pointer is at o+4)
// Запис події (12 байтів) у списку подій моделі (вказівник на список — o+4)
typedef struct AnimEv {
    u8 id;
    u8 kind;
    u8 flags;
    u8 arg;
    s16 c;
    s16 d;
    s32 f;
} AnimEv;

// Header of an animation clip
// Заголовок анімаційного кліпу
typedef struct {
    /* 0x00 */ u8 pad0[0xE];
    /* 0x0E */ u8 id;
    /* 0x0F */ u8 padF;
    /* 0x10 */ u16 numFrames;
    /* 0x12 */ u16 frameTime; // 0 — 10 / 0 — 10
} AnimClip;

// Model instance in the InstPool pool
// Екземпляр моделі в пулі InstPool
struct ModelInst {
    /* 0x000 */ Racer* P32 model;
    /* 0x004 */ struct AnimEv* P32 events; // list of numEvents animation events / список із numEvents подій анімації
    /* 0x008 */ s32 numEvents;
    /* 0x00C */ s32 curEvent;
    /* 0x010 */ u32 time; // frame of the clip / кадр кліпу
    /* 0x014 */ s32 loops; // repetitions left, 0xFFFF — endless / лишилося повторів, 0xFFFF — без кінця
    /* 0x018 */ s32 frameTime; // duration of a frame in units of dt / тривалість кадру в одиницях dt
    /* 0x01C */ s32 frameFrac; // time since the frame began / час від початку кадру
    /* 0x020 */ s32 blendTime; // the same for blending with the next frame / те саме для змішування з наступним кадром
    /* 0x024 */ u32 flags; // 0 — free / 0 — вільний
    /* 0x028 */ s32 animSet;
    /* 0x02C */ AnimClip* P32 clip;
    /* 0x030 */ s16 unk30;
    /* 0x032 */ u8 pad32[0x6DC - 0x32];
    /* 0x6DC */ struct SndEv* P32 ev; // next animation sound event / наступна звукова подія анімації
    /* 0x6E0 */ s32 unk6E0;
    /* 0x6E4 */ u8 pad6E4[0x83C - 0x6E4];
};

// Model instance pool
// Пул екземплярів моделей
typedef struct {
    /* 0x0 */ ModelInst* P32 items;
    /* 0x4 */ s32 unk4;
    /* 0x8 */ s32 count;
    /* 0xC */ s32 capacity;
} InstPool;

// Racer list: first element, stride between elements and a pointer to (count - 1)
// Список гонщиків: перший елемент, крок між елементами та вказівник на (кількість - 1)
typedef struct {
    /* 0x0 */ Racer* P32 first;
    /* 0x4 */ s32 stride;
    /* 0x8 */ s32* P32 count; // element counter (gNumRacers, gNumPassengers, …) / лічильник елементів (gNumRacers, gNumPassengers, …)
    /* 0xC */ s32* P32 lastIndex;
} RacerList;

// The first fields are the same as in Strm (cddir.c)
// Перші поля ті самі, що й у Strm (cddir.c)
typedef struct {
    /* 0x00 */ s32 fd; // current file: fd0 or fd1 / поточний файл: fd0 або fd1
    /* 0x04 */ u32 pos;
    /* 0x08 */ s32 unk8;
    /* 0x0C */ s32 base;
    /* 0x10 */ u32 end;
    /* 0x14 */ u32 flags;
    /* 0x18 */ s32 fd0;
    /* 0x1C */ s32 fd1;
    /* 0x20 */ s32 starved;
    /* 0x24 */ u32 state;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 songEnd;
    /* 0x30 */ s32 curBlock;
    /* 0x34 */ s32 nextSong;
} MusicStrm;


// Player; the gPlayers array, one per player on screen
// Гравець; масив gPlayers, по одному на кожного гравця на екрані
typedef struct {
    /* 0x000 */ u8 pad0[0x24];
    /* 0x024 */ u32 unk24;
    /* 0x028 */ u8 pad28[4];
    /* 0x02C */ s32 unk2C;
    /* 0x030 */ s32 unk30;
    /* 0x034 */ u8 pad34[0xAC - 0x34];
    /* 0x0AC */ u16 id;
    /* 0x0AE */ u8 padAE[2];
    /* 0x0B0 */ s32 section;
    /* 0x0B4 */ u32 state;
    /* 0x0B8 */ FixVec3 pos;
    /* 0x0C4 */ u8 padC4[0x130 - 0xC4];
    /* 0x130 */ s32 unk130;
    /* 0x134 */ s32 unk134;
    /* 0x138 */ s32 unk138;
    /* 0x13C */ s32 yawTime;
    /* 0x140 */ s16 unk140;
    /* 0x142 */ u8 pad142[0x148 - 0x142];
    /* 0x148 */ s32 at[8];
    /* 0x168 */ u16 routeId; // low half of RacerSub.route.key (RacerSub lives at 0xAC) / молодша половина RacerSub.route.key (RacerSub лежить з 0xAC)
    /* 0x16A */ u8 pad16A[0x170 - 0x16A];
    /* 0x170 */ s32 routePos; // = RacerSub.route.pos
    /* 0x174 */ s32 unk174[14];
    /* 0x1AC */ u8 pad1AC[0x1B0 - 0x1AC];
    /* 0x1B0 */ s16 rot[3][3]; // orientation 4.12, the camera matrix is built from it; rot[2] — forward / орієнтація 4.12, з неї будують матрицю камери; rot[2] — уперед
    /* 0x1C2 */ u8 pad1C2[0x1C8 - 0x1C2];
    /* 0x1C8 */ s32 yawRate; // speed of followYaw over the last second (Camera_FollowRacer) / швидкість followYaw за останню секунду (Camera_FollowRacer)
    /* 0x1CC */ u8 pad1CC[0x1D4 - 0x1CC];
    /* 0x1D4 */ s32 prevPos[3]; // pos at the previous step (16.16) / pos на попередньому кроці (16.16)
    /* 0x1E0 */ u8 pad1E0[0x1E4 - 0x1E0];
    /* 0x1E4 */ s32 yawTurn; // turn of followYaw accumulated over unk13C / поворот followYaw, накопичений за час unk13C
    /* 0x1E8 */ u8 pad1E8[0x1EC - 0x1E8];
    /* 0x1EC */ s32 unk1EC;
    /* 0x1F0 */ s32 unk1F0;
    /* 0x1F4 */ u8 pad1F4[0x21C - 0x1F4];
    /* 0x21C */ s32 view;
    /* 0x220 */ s32 userView;
    /* 0x224 */ u32 flags;
    /* 0x228 */ u32 viewFlags;
    /* 0x22C */ s32 aim[3]; // point the camera looks at (Cam_UpdateAim) / точка, на яку дивиться камера (Cam_UpdateAim)
    /* 0x238 */ Racer* P32 src; // racer it was created from / гонщик, з якого створено
    /* 0x23C */ s32 followPos[3]; // point between the racer and its model (Camera_FollowRacer) / точка між гонщиком і його моделлю (Camera_FollowRacer)
    /* 0x248 */ s32 followBlend; // 0 — followPos at the racer, 0x10000 — at the model / 0 — followPos біля гонщика, 0x10000 — біля моделі
    /* 0x24C */ s16 followRot[3][3]; // matrix of followYaw and followPitch / матриця followYaw і followPitch
    /* 0x25E */ u8 pad25E[2];
    /* 0x260 */ s32 followYaw; // direction of travel (4096 per circle) / напрямок руху (4096 на коло)
    /* 0x264 */ s32 followPitch;
    /* 0x268 */ s32 pitchSpring;
    /* 0x26C */ s32 yawSpring;
    /* 0x270 */ u8 pad270[0x294 - 0x270];
    /* 0x294 */ s32 unk294;
    /* 0x298 */ u8 pad298[0x2D0 - 0x298];
    /* 0x2D0 */ s32 unk2D0;
    /* 0x2D4 */ s32 unk2D4;
    /* 0x2D8 */ u8 pad2D8[0x2DC - 0x2D8];
    /* 0x2DC */ s32 unk2DC;
    /* 0x2E0 */ s32 unk2E0;
    /* 0x2E4 */ s32 unk2E4; // racer's 0x1CC / 8, clamped to 0..3 (Racer_LandJump) / 0x1CC гонщика / 8, обмежене 0..3 (Racer_LandJump)
    /* 0x2E8 */ union {
        s32 yaw; // camera yaw (4096 per turn) / поворот камери (4096 на коло)
        u16 lo; // low half (Cam_SetupPlayer copies only it) / молодша половина (Cam_SetupPlayer копіює лише її)
    } u2E8;
    /* 0x2EC */ s32 pitch; // camera pitch / нахил камери
    /* 0x2F0 */ s32* P32 objPos; // position of the object the camera follows (Cop_Arrest) / позиція об'єкта, за яким стежить камера (Cop_Arrest)
    /* 0x2F4 */ s16* P32 objActive; // its field 0x140 / його поле 0x140
    /* 0x2F8 */ u8 pad2F8[0x304 - 0x2F8];
    /* 0x304 */ s32 specialView;
    /* 0x308 */ s32 unk308; // 8 — the camera follows object 0x2F0 / 8 — камера стежить за об'єктом 0x2F0
    /* 0x30C */ u8 pad30C[0x314 - 0x30C];
    /* 0x314 */ s32 unk314;
    /* 0x318 */ s32 unk318;
    /* 0x31C */ u8 pad31C[0x324 - 0x31C];
    /* 0x324 */ s32 unk324[3]; // target point instead of the racer (flag 0x400000) / точка-ціль замість гонщика (прапорець 0x400000)
    /* 0x330 */ u8 pad330[0x45C - 0x330];
    /* 0x45C */ s32 unk45C;
    /* 0x460 */ s32 shiftForce; // strength of the shift in Camera_ShiftPoint (0 — none) / сила зсуву в Camera_ShiftPoint (0 — немає)
    /* 0x464 */ s32 shiftDist; // smoothed shift distance / згладжена відстань зсуву
    /* 0x468 */ s32 shiftLimit; // smoothed limit of shiftDist / згладжена межа shiftDist
} Player;


typedef struct {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
} Point16;

// s16 vector padded to 8 bytes (SVECTOR format for the GTE)
// Вектор s16 з доповненням до 8 байтів (формат SVECTOR для GTE)
typedef struct {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 z;
    /* 0x6 */ s16 pad;
} SVec16;

// Scene light and sun (0x54 bytes): Light_Setup (I) sets the directions, angles and colors of the sun, 0x0C and
// 0x40–0x48 — SceneLight_SetFx (I); read by shadows, track object shading, the sky and the sun glare
// Світло сцени й сонце (0x54 байти): напрямки, кути й кольори сонця задає Light_Setup (I), 0x0C і 0x40–0x48 —
// SceneLight_SetFx (I); читають тіні, затінення об'єктів траси, небо й відблиск сонця
typedef struct {
    /* 0x00 */ u32 col[3]; // [0] — sun disc color, [1] — of the glow around it, [2] — of the first glare spot / [0] — колір диска сонця, [1] — сяйва навколо, [2] — першої плями відблиску
    /* 0x0C */ u32 shadowCol; // color subtracted by the shadow (B−F): (255 − c) / 6 per channel from gFadeTables / колір, що його віднімає тінь (B−F): (255 − c) / 6 за каналами з gFadeTables
    /* 0x10 */ SVec16 lv; // light vector (direction × −100); Marker_Draw also draws the sun there / вектор світла (напрямок × −100); там само Marker_Draw малює сонце
    /* 0x18 */ s32 flags; // bits 0–2 — sun glare look / біти 0–2 — вигляд відблиску сонця
    /* 0x1C */ s32 pos[3];
    /* 0x28 */ SVec16 dir; // light direction from the sun for shadows: (−sin a, sin b, −cos a), not normalized / напрямок світла від сонця для тіней: (−sin a, sin b, −cos a), ненормований
                          // (lv is computed from the elevation b/4, so lv and dir are not exactly opposite)
                          // (lv рахують за висотою b/4, тож lv і dir не точно протилежні)
    /* 0x30 */ s32 unk30;
    /* 0x34 */ s32 unk34[3];
    /* 0x40 */ u32 fxCol; // effect POLY_FT4 color (Pano_Draw, G) / колір POLY_FT4 ефекту (Pano_Draw, G)
    /* 0x44 */ u16 shade; // track object shading (TrackObj_Draw: shade >> shift) / затінення об'єктів траси (TrackObj_Draw: shade >> зсув)
    /* 0x46 */ u8 pad46[2];
    /* 0x48 */ s32 shadeInv; // 0x100 − shade
    /* 0x4C */ s32 sunAzim; // sun azimuth / азимут сонця
    /* 0x50 */ s32 sunElev; // sun elevation / висота сонця
} SceneLight;

extern SceneLight gSceneLight;

// Two-player screen layout: viewport rectangles and offsets of their centers
// Розкладка екрана на двох гравців: прямокутники в'юпортів і зсуви їхніх центрів
typedef struct {
    /* 0x00 */ Rect16 viewport[2];
    /* 0x10 */ Point16 offset[2];
} SplitLayout;

// 8-byte entry (u16, two bytes, s32): in gRacerProfiles (+0x2C), in gSave (+0x40) and gPlayerRecs
// 8-байтовий запис (u16, два байти, s32): у gRacerProfiles (+0x2C), у gSave (+0x40) і gPlayerRecs
typedef struct {
    /* 0x0 */ u16 a;
    /* 0x2 */ u8 b;
    /* 0x3 */ u8 c;
    /* 0x4 */ s32 d;
} Rec8;

// Player entry in gPlayerRecs (0x24 bytes, six entries)
// Запис гравця в gPlayerRecs (0x24 байти, шість записів)
typedef struct {
    /* 0x00 */ s32 time; // 0x7FFFFFFF — empty; from +0x28 of the racer entry (Results_SavePlayer) / 0x7FFFFFFF — порожнє; з +0x28 запису гонщика (Results_SavePlayer)
    /* 0x04 */ u8 pad4[2];
    /* 0x06 */ s8 prevBike;
    /* 0x07 */ s8 bike; // bike (Bike_NameStrId) / мотоцикл (Bike_NameStrId)
    /* 0x08 */ s8 padLayout; // controller layout (Pad_SetLayout; 3, 4 — analog) / розкладка контролера (Pad_SetLayout; 3, 4 — аналогові)
    /* 0x09 */ s8 gang; // gang (Gang_NameStrId) / банда (Gang_NameStrId)
    /* 0x0A */ s8 alias; // gang alias (Alias_NameStrId) / прізвисько в банді (Alias_NameStrId)
    /* 0x0B */ u8 padB;
    /* 0x0C */ Rec8 rec; // copy of the gRacerProfiles entry (Results_StoreP1) / копія запису gRacerProfiles (Results_StoreP1)
    /* 0x14 */ u8 nitroStock; // nitro stock between races («Nitro Pack!» / «Lost Nitros!»; refilled up to gNitroCap, «Nitro topped off!»; Pack is added while stock <= cap, so the stock may exceed it) / запас нітро між гонками («Nitro Pack!» / «Lost Nitros!»; поповнення до gNitroCap, «Nitro topped off!»; Pack додається, поки stock <= cap, тож запас може її перевищити)
    /* 0x15 */ s8 monkey; // who controls the monkey (passenger): 0 — nobody, 1 — human, 2 — AI (strings 0xC6/0xC4/0xC5) / хто керує мавпою (пасажиром): 0 — ніхто, 1 — людина, 2 — ШІ (рядки 0xC6/0xC4/0xC5)
    /* 0x16 */ s8 wins; // wins in the two-player game (Results_Draw2P) / перемоги в грі вдвох (Results_Draw2P)
    /* 0x17 */ s8 vibration;
    /* 0x18 */ u8 tally[8]; // counters [b + c·4]; [1] and [5] are copied into gSave (Results_StoreP1); result tables read +2/+6 as u16 / лічильники [b + c·4]; [1] і [5] копіюються в gSave (Results_StoreP1); таблиці результатів читають +2/+6 як u16
    /* 0x20 */ s32 place; // finishing place; 250–255 — race not finished (Results_StoreP1) / місце на фініші; 250–255 — гонку не завершено (Results_StoreP1)
} PlayerRec;

typedef struct {
    /* 0x00 */ u8 pad0;
    /* 0x01 */ u8 classRank; // low 4 bits — like ObjSlotInfo.unk1 / молодші 4 біти — як ObjSlotInfo.unk1
    /* 0x02 */ u8 pad2[0x24 - 0x2];
    /* 0x24 */ u8 unk24;
    /* 0x25 */ u8 pad25[2];
    /* 0x27 */ u8 place;
    /* 0x28 */ u8 pad28[4];
    /* 0x2C */ Rec8 rec;
    /* 0x34 */ u8 pad34[0x48 - 0x34];
} RacerProfile;

typedef struct {
    /* 0x00 */ u16 px[0x1A]; // pixels from VRAM (in SunFlare_ReadVram — a 5x5 square) / пікселі з VRAM (у SunFlare_ReadVram — квадрат 5x5)
} SunPixels;

// Sun glare (lens effect) spot: lies on the segment between the marker and its mirror
// image relative to the screen center
// Пляма відблиску сонця (лінзового ефекту): лежить на відрізку між позначкою та її дзеркальним
// відображенням щодо центру екрана
typedef struct {
    /* 0x0 */ s32 t; // position on the segment a → mirror point (16.16) / положення на відрізку a → дзеркальна точка (16.16)
    /* 0x4 */ s32 size; // size (16.16, multiplied by gSunFlare.spotScale) / розмір (16.16, множиться на gSunFlare.spotScale)
    /* 0x8 */ u8 col[4];
    /* 0xC */ u8 kind;
    /* 0xD */ u8 padD[3];
} GlowSpot;

// Sun glare for each player: SunFlare_Init, the on-screen marker and the pixels around it from VRAM
// (if the sun is covered, VRAM there is not white), Sun_DrawFlare draws the halo and spots
// Відблиск сонця для кожного гравця: SunFlare_Init, позначка на екрані й пікселі навколо неї з VRAM
// (якщо сонце закрите, VRAM там не білий), Sun_DrawFlare малює ореол і плями
typedef struct {
    /* 0x00 */ s32 dir[2][4]; // direction to the point in the player's camera space / напрямок на точку в просторі камери гравця
    /* 0x20 */ Point16 pos[2]; // on-screen sun marker / позначка сонця на екрані
    /* 0x28 */ SunPixels vram[2]; // 5x5 square around the marker (SunFlare_ReadVram) / квадрат 5x5 навколо позначки (SunFlare_ReadVram)
    /* 0x90 */ s32 spotScale; // spot scale (size multiplier, 16.16) / масштаб плям (множник size, 16.16)
    /* 0x94 */ GlowSpot* P32 spots; // glare spots (gGlowSpots) / плями відблиску (gGlowSpots)
    /* 0x98 */ u8 visible[2]; // glare drawn in this frame / відблиск намальовано в цьому кадрі
} SunFlare;

typedef struct {
    /* 0x0 */ u32 tag;
    /* 0x4 */ u32 code[1];
} DR_TPAGE;

typedef struct {
    /* 0x00 */ u8 pad0[0x8];
    /* 0x08 */ u32 otStatus; // ordering table for race status messages / таблиця впорядкування для написів про стан гонки
    /* 0x0C */ u32 otMenuText; // ordering table for menu text / таблиця впорядкування для тексту меню
    /* 0x10 */ u32 unk10;
    /* 0x14 */ u32 otPause; // ordering table for the pause menu (PauseMenu_*) / таблиця впорядкування для меню паузи (PauseMenu_*)
    /* 0x18 */ u32 unk18;
    /* 0x1C */ u8 pad1C[0x2C - 0x1C];
    /* 0x2C */ u32 ot[1];
} DrawBuffer;

// VRAM layout (gVramLayout in the EXE): for each player count, 22 slots of 4 bytes (0x58 bytes per entry).
// page: bits 0–3 — X/64, bit 4 — Y +256; y — row. Known slots: 12 — Tim_Upload image, 19 — menu font, 20 — track object
// textures, 21 — track palettes.
// Розкладка VRAM (gVramLayout в EXE): для кожної кількості гравців 22 слоти по 4 байти (0x58 байтів на запис). page:
// біти 0–3 — X/64, біт 4 — Y +256; y — рядок. Відомі слоти: 12 — зображення Tim_Upload, 19 — шрифт меню, 20 — текстури
// об'єктів траси, 21 — палітри траси.
typedef struct {
    /* 0x0 */ u8 unk0;
    /* 0x1 */ u8 y;
    /* 0x2 */ u8 page;
    /* 0x3 */ u8 unk3;
} VramCell;
typedef struct {
    /* 0x00 */ VramCell slot[22];
} VramLayout;
extern VramLayout gVramLayout[];

// HUD entry (0x24 bytes): 110 entries per player (0xF78 bytes) in the shared buffer gStripBuf (Strips_Alloc in I).
// Other struct descriptions of the same entry in I: HudSpr, Fx24, ViewSrc (entry 104 — viewport rectangle).
// Запис HUD (0x24 байти): на кожного гравця 110 записів (0xF78 байтів) у спільному буфері gStripBuf (Strips_Alloc в I).
// Інші описи того самого запису в I: HudSpr, Fx24, ViewSrc (запис 104 — прямокутник в'юпорту).
typedef struct {
    /* 0x00 */ u8 pad0[0x14];
    /* 0x14 */ s32 unk14;
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ s16 unk1C;
    /* 0x1E */ s16 unk1E;
    /* 0x20 */ u8 pad20[4];
} Strip24;
extern Strip24* P32 gPlayerStrips[2]; // HUD entries of each player / записи HUD кожного гравця
extern void* P32 gStripBuf; // HUD entry buffer of both players (Mem_Alloc) / буфер записів HUD обох гравців (Mem_Alloc)

#endif /* GAME_H */
