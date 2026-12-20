#ifndef RACE_H
#define RACE_H

// Race state: menu settings and career progress, ENV.EN tuning and hazards, object pools, results (gamestate.c,
// results.c, modelvar.c)
// Стан гонки: налаштування меню й прогрес кар'єри, параметри ENV.EN і перешкоди, пули об'єктів, результати
// (gamestate.c, results.c, modelvar.c)
#include "common.h"
#include "game.h"
#include "main.h"
#include "route.h"

extern s32 gArrestsLeft; // arrests left to meet the quota (from gGameState->arrestQuota; ≤ 0 — quota met, place 0xFD) / арештів до виконання норми (з gGameState->arrestQuota; ≤ 0 — норму виконано, місце 0xFD)

extern Racer* P32 gPlayer2Racer; // second player's racer (NULL in a single-player game) / гонщик другого гравця (NULL у грі на одного)

// Menu settings and career progress, jukebox, volume (Settings_InitDefault; Menu_ApplyToGame carries them into the
// game)
// Налаштування меню й прогрес кар'єри, джукбокс, гучність (Settings_InitDefault; у гру переносить Menu_ApplyToGame)
typedef struct {
    /* 0x00 */ s32 mode; // game mode (0x20 — «Jail Break» campaign, the default) → gGameState->raceMode / режим гри (0x20 — кампанія «Jail Break», типовий) → gGameState->raceMode
    /* 0x04 */ s8 rank; // rank (difficulty gGameState->unk3A/unk3C) / звання (складність gGameState->unk3A/unk3C)
    /* 0x05 */ u8 optFlags; // bits 0x10, 0x20 → gGameState->raceFlags / біти 0x10, 0x20 → gGameState->raceFlags
    /* 0x06 */ s8 numPlayers;
    /* 0x07 */ s8 fugitive; // fugitive (string fugitive*6 + 0x129; course = fugitive + 0x26) / втікач (рядок fugitive*6 + 0x129; course = fugitive + 0x26)
    /* 0x08 */ s8 course; // track (Course_NameStrId) → gGameState->course / траса (Course_NameStrId) → gGameState->course
    /* 0x09 */ s8 opponents; // opponents on/off («Race Options») / суперники увімк./вимк. («Race Options»)
    /* 0x0A */ s8 traffic; // traffic on/off → gTrafficOn / трафік увімк./вимк. → gTrafficOn
    /* 0x0B */ s8 cops; // police on/off → gCopsOn / поліція увімк./вимк. → gCopsOn
    /* 0x0C */ s8 savedScreen; // saved screen (GameState_FromSave) / збережений екран (GameState_FromSave)
    /* 0x0D */ s8 savedItem; // saved item of screen returnScreen or savedScreen (gMenuScreens[screen]->sel) / збережений пункт екрана returnScreen або savedScreen (gMenuScreens[екран]->sel)
    /* 0x0E */ s8 quota; // arrest quota: gRankQuotas[rank] → gGameState->arrestQuota / норма арештів: gRankQuotas[rank] → gGameState->arrestQuota
    /* 0x0F */ s8 demoCourse; // random track 0x20–0x25 / випадкова траса 0x20–0x25
    /* 0x10 */ s8 returnScreen; // return screen (MS->next) / екран повернення (MS->next)
    /* 0x11 */ u8 qualified; // qualifications passed (of 9) → gGameState->qualified / кваліфікацій пройдено (з 9) → gGameState->qualified
    /* 0x12 */ u8 hotseatPlayers; // hotseat players (1–6) / гравців по черзі (1–6)
    /* 0x13 */ u8 curPlayer; // current player in gPlayerRecs / поточний гравець у gPlayerRecs
    /* 0x14 */ s8 surround; // 0 — mono, 1 — surround / 0 — моно, 1 — surround
    /* 0x15 */ s8 awardStep; // next campaign award 0..7 (Career_*) / наступна нагорода кампанії 0..7 (Career_*)
    /* 0x16 */ s8 newCareer; // screen 0x18 or 0x26 in Menu_ResetNewGame / екран 0x18 чи 0x26 у Menu_ResetNewGame
    /* 0x17 */ u8 viewLayout; // screen layout (Views_Select) / розкладка екранів (Views_Select)
    /* 0x18 */ s8 raceDone; // 1 after results (items with flag 0x400) / 1 після результатів (пункти з прапорцем 0x400)
    /* 0x19 */ u8 catchUp; // «catch up» — boosting stragglers (in G draftDist / draftDist2) / «catch up» — підганяння відсталих (у G draftDist / draftDist2)
    /* 0x1A */ u8 catchUpSaved; // previous catchUp value / попереднє значення catchUp
    /* 0x1B */ s8 unk1B;
    /* 0x1C */ u8 unk1C;
    /* 0x1D */ s8 bonusNitros; // extra nitros at the start (Hud_DrawNitroBar; cheat CMB — 4) / додаткові нітро на старті (Hud_DrawNitroBar; чит CMB — 4)
    /* 0x1E */ u8 pad1E[2];
    /* 0x20 */ s16 wins[3]; // wins in 1st, 2nd and 3rd place (Results_StoreP1); in the cop career [0] — by capture, [1] — by quota (Career_DrawRank) / перемоги на 1-му, 2-му й 3-му місці (Results_StoreP1); у кар'єрі поліцейського [0] — за захопленням, [1] — за нормою (Career_DrawRank)
    /* 0x26 */ u16 losses; // races outside the prize places / гонки поза призовими місцями
    /* 0x28 */ u16 busted;
    /* 0x2A */ u16 wrecked;
    /* 0x2C */ u16 unk2C[2]; // bytes +0x19, +0x1D of the first player's gPlayerRecs entry / байти +0x19, +0x1D запису gPlayerRecs першого гравця
    /* 0x30 */ u8 pad30[0xC];
    /* 0x3C */ u16 unk3C[2]; // the same for the second player / те саме для другого гравця
    /* 0x40 */ Rec8 rec[16];
    /* 0xC0 */ s8 songOn[0x12]; // songs in the jukebox playlist (MusSong_SetInPlaylist) / пісні в плейлисті джукбокса (MusSong_SetInPlaylist)
    /* 0xD2 */ u8 padD2[2];
    /* 0xD4 */ s32 chanVol[7]; // channel volumes (Snd_SetChannelVol) / гучність каналів (Snd_SetChannelVol)
    /* 0xF0 */ u8 coursesWon[9]; // one bit per track (course): won; menu items of type 4 hide such tracks / біт на трасу (course): виграно; пункти меню типу 4 приховують такі траси
    /* 0xF9 */ u8 pad9[3];
    /* 0xFC */ u8 fugitivesCaught[3]; // one bit per fugitive (fugitive, 18 total): caught; menu items of type 8 hide them / біт на втікача (fugitive, 18 шт.): спіймано; пункти меню типу 8 приховують їх
} SaveData;

extern SaveData gSave;

typedef struct {
    /* 0x0 */ s32 cap;
    /* 0x4 */ s32 count;
    /* 0x8 */ s32 base;
    /* 0xC */ s16* P32 tbl;
} IdMap;

extern IdMap gIdMaps[];

extern Racer* P32 gRacerTbl;

void Racer_StepMove(Racer* r);

// Parameters from the first 0xCC bytes of ENV.EN (gEnvTuning, EnvFile_Load): racer physics, hits, analog stick curve
// Параметри з перших 0xCC байтів ENV.EN (gEnvTuning, EnvFile_Load): фізика гонщиків, удари, крива аналогового стика
typedef struct {
    /* 0x00 */ s32 drag[16]; // drag by surface r+0x216 / опір за поверхнею r+0x216
    /* 0x40 */ s32 grip[16]; // grip by surface r+0x216 / зчеплення за поверхнею r+0x216
    /* 0x80 */ s32 gravity;
    /* 0x84 */ s32 brakeDrag; // speed braking (r+0x244) / гальмування швидкості (r+0x244)
    /* 0x88 */ s32 hitDistMin; // hit distance limits / межі відстані удару
    /* 0x8C */ s32 hitDistMax;
    /* 0x90 */ s32 slideSpdMin; // speed threshold for sliding and hitting / поріг швидкості для ковзання й удару
    /* 0x94 */ s32 nitroTime; // nitro duration (Racer_StepNitro) / тривалість нітро (Racer_StepNitro)
    /* 0x98 */ u16 curveY[6]; // axis 2 sensitivity curve (Pad_AnalogCurve) / крива чутливості осі 2 (Pad_AnalogCurve)
    /* 0xA4 */ u16 curveX[6]; // axis 1 sensitivity curve / крива чутливості осі 1
    /* 0xB0 */ u16 start; // dead zone / мертва зона
    /* 0xB2 */ u16 step; // curve segment width / ширина відрізка кривої
    /* 0xB4 */ s32 draftOppSpd; // minimum fraction of the opponent's speed (0xE0) for drafting behind him / мінімальна частка швидкості (0xE0) суперника, щоб їхати в його повітряному сліді (drafting)
    /* 0xB8 */ s32 draftSpd; // the same for the racer / те саме для гонщика
    /* 0xBC */ s32 draftDist2; // draft distance with gSave.catchUp enabled / відстань повітряного сліду (drafting) з увімкненим gSave.catchUp
    /* 0xC0 */ s32 draftDist;
    /* 0xC4 */ s32 draftK;
    /* 0xC8 */ s32 draftDamp;
} EnvTuning;

extern EnvTuning gEnvTuning;

// Hazard motion record (gHazardPathBuf, 0x138 bytes each): up to 7 path points
// Запис руху перешкоди (gHazardPathBuf, по 0x138 байтів): до 7 точок шляху
typedef struct Path138 {
    /* 0x000 */ s8 state; // < 0 — motion not set yet; 1 — no tilt (> 1 — angle from roll) / < 0 — рух ще не задано; 1 — без нахилу (> 1 — кут із roll)
    /* 0x001 */ s8 unk1; // 0 — base from player gPlayer1Racer, otherwise its own 0xF4 / 0 — база від гравця gPlayer1Racer, інакше — власна 0xF4
    /* 0x002 */ s8 unk2; // nonzero — direction only in the XZ plane / не нуль — напрям лише в площині XZ
    /* 0x003 */ u8 n; // number of points / кількість точок
    /* 0x004 */ s32 dur[7]; // segment durations / тривалості відрізків
    /* 0x020 */ s32 tan[7]; // parameter tangents / дотичні параметра
    /* 0x03C */ s32 key[7]; // parameter values / значення параметра
    /* 0x058 */ s32 p[3][7]; // points (x, y, z) / точки (x, y, z)
    /* 0x0AC */ s32 q[3][7]; // tangents / дотичні
    /* 0x100 */ s32 spd[7]; // speed / швидкість
    /* 0x11C */ s32 roll[7]; // tilt angle / кут нахилу
} Path138;

// The whole ENV.EN file (0x3258 bytes): parameters, hazard kind pairs, variants and paths
// Увесь файл ENV.EN (0x3258 байтів): параметри, пари видів перешкод, варіанти й шляхи
typedef struct {
    /* 0x000 */ EnvTuning tune; // copied to gEnvTuning (EnvFile_Load) / копіюється в gEnvTuning (EnvFile_Load)
    /* 0x0CC */ s8 n; // number of pairs / кількість пар
    /* 0x0CD */ s8 pair[8][2]; // hazard kind pairs (Hazard_PickPair) / пари видів перешкод (Hazard_PickPair)
    /* 0x0DD */ s8 nvar[6]; // number of variants for each kind / кількість варіантів для кожного виду
    /* 0x0E3 */ s8 var[6][10][3]; // variants: up to three path entry numbers, negative — end / варіанти: до трьох номерів записів path, від'ємний — кінець
    /* 0x197 */ u8 pad197;
    /* 0x198 */ Path138 path[40]; // = gHazardPaths
} EnvFile;

// Hazard start point in gHazardStarts (0x10 bytes; Hazard_SetupStarts, Hazard_UpdateAll)
// Точка старту перешкоди в gHazardStarts (0x10 байтів; Hazard_SetupStarts, Hazard_UpdateAll)
typedef struct {
    /* 0x0 */ s32 key;
    /* 0x4 */ s32 pos;
    /* 0x8 */ u8 kind;
    /* 0x9 */ s8 slot[3];
    /* 0xC */ s8 active; // G reads it via lb / G читає через lb
    /* 0xD */ u8 padD;
    /* 0xE */ s16 rad; // search radius (G: << 16) / радіус пошуку (G: << 16)
} MapStart;

// Track hazard requirement in gHazardPicks: kind (negative — end), variant (negative — fixed number -b), position
// Вимога траси до перешкод у gHazardPicks: вид (від'ємний — кінець), варіант (від'ємний — фіксований номер -b), позиція
typedef struct {
    /* 0x0 */ s8 kind;
    /* 0x1 */ s8 var;
    /* 0x2 */ s16 pos;
} MapPick;

extern MapPick gHazardPicks[2];

// Moving hazard (0x118 bytes; gHazardObjs — three entries): the start is the same as in Racer
// Рухома перешкода (0x118 байтів; gHazardObjs — три записи): початок такий самий, як у Racer
typedef struct {
    /* 0x000 */ u8 pad0[8];
    /* 0x008 */ s8 setIdx;
    /* 0x009 */ u8 pad9[0xAC - 0x9];
    /* 0x0AC */ u16 id; // 0 — free; 0xBD + slot (Hazard_Spawn) / 0 — вільний; 0xBD + слот (Hazard_Spawn)
    /* 0x0AE */ u8 padAE[0x114 - 0xAE];
    /* 0x114 */ Path138* P32 path; // motion record from gHazardPathBuf / запис руху з gHazardPathBuf
} Hazard118;

// Pool object gTraffic (0x200 bytes; kind 3 in RacerSub.unk0); id ≠ 0 — busy
// Об'єкт пулу gTraffic (0x200 байтів; вид 3 у RacerSub.unk0); id ≠ 0 — зайнятий
typedef struct {
    /* 0x000 */ s32 unk0;
    /* 0x004 */ void* P32 buf; // 0x18 bytes (ObjPools_AllocEntryBufs); NULL — entry not prepared (Traffic_Spawn skips it) / 0x18 байтів (ObjPools_AllocEntryBufs); NULL — запис не підготовлено (Traffic_Spawn його пропускає)
    /* 0x008 */ u8 pad8[0x60 - 0x8];
    /* 0x060 */ s32 unk60;
    /* 0x064 */ u8 pad64[0xAC - 0x64];
    /* 0x0AC */ u16 id; // RacerSub.unk0: (kind << 5) | index (Traffic_Spawn writes i + 0x60) / RacerSub.unk0: (вид << 5) | індекс (Traffic_Spawn пише i + 0x60)
    /* 0x0AE */ u8 padAE[0xB4 - 0xAE];
    /* 0x0B4 */ s32 unkB4;
    /* 0x0B8 */ u8 padB8[0x134 - 0xB8];
    /* 0x134 */ s32 unk134;
    /* 0x138 */ u8 pad138[0x140 - 0x138];
    /* 0x140 */ s16 unk140; // visibility flag, like Racer.active / ознака видимості, як Racer.active
    /* 0x142 */ u8 pad142[2];
    /* 0x144 */ s32 unk144; // distance along the track / відстань уздовж траси
    /* 0x148 */ u8 pad148[0x168 - 0x148];
    /* 0x168 */ RoutePos route;
    /* 0x174 */ u8 pad174[0x1BC - 0x174];
    /* 0x1BC */ s16 unk1BC[3]; // like Racer.rot[2] / як Racer.rot[2]
    /* 0x1C2 */ s16 dir[3];
    /* 0x1C8 */ s32 vel[3];
    /* 0x1D4 */ u8 pad1D4[0x1E0 - 0x1D4];
    /* 0x1E0 */ s32 speed;
    /* 0x1E4 */ u8 pad1E4[0x1FE - 0x1E4];
    /* 0x1FE */ u8 unk1FE;
    /* 0x1FF */ u8 target; // racer the object follows / гонщик, за яким іде об'єкт
} TrafficObj;

// Pool gTrafficPool: 16 TrafficObj objects (items is gTraffic)
// Пул gTrafficPool: 16 об'єктів TrafficObj (items — це gTraffic)
typedef struct {
    /* 0x00 */ s32 used; // used entries / зайнятих записів
    /* 0x04 */ s32 firstFree; // lowest free index / найменший вільний індекс
    /* 0x08 */ s32 last; // highest used index, -1 — none / найбільший зайнятий індекс, -1 — жодного
    /* 0x0C */ s32 numBufs; // entries with buf != NULL (ObjPools_AllocEntryBufs/FreeEntryBufs) / записів із buf != NULL (ObjPools_AllocEntryBufs/FreeEntryBufs)
    /* 0x10 */ TrafficObj items[16];
} ObjPool;

// The pool is declared as extern ObjPool only in I: in G, access via ObjPool changes codegen (ObjPool_Free), so s32[]
// is kept there
// Пул оголошено як extern ObjPool лише в I: у G доступ через ObjPool змінює кодогенерацію (ObjPool_Free), там лишено
// s32[]

// Pool object gPoolObj23C (0x23C bytes, 4 of them; kind 2 in RacerSub.unk0)
// Об'єкт пулу gPoolObj23C (0x23C байтів, 4 штуки; вид 2 у RacerSub.unk0)
typedef struct {
    /* 0x000 */ s32 unk0;
    /* 0x004 */ void* P32 buf; // 0x198 bytes (ObjPools_AllocEntryBufs) / 0x198 байтів (ObjPools_AllocEntryBufs)
    /* 0x008 */ u8 pad8[0xC - 0x8];
    /* 0x00C */ s32 unkC;
    /* 0x010 */ u8 pad10[4];
    /* 0x014 */ s32 unk14;
    /* 0x018 */ u8 pad18[0x60 - 0x18];
    /* 0x060 */ s32 unk60;
    /* 0x064 */ u8 pad64[0xAC - 0x64];
    /* 0x0AC */ u16 id; // 0 — free / 0 — вільний
    /* 0x0AE */ u8 padAE[0xB8 - 0xAE];
    /* 0x0B8 */ s32 unkB8;
    /* 0x0BC */ u8 padBC[4];
    /* 0x0C0 */ s32 unkC0;
    /* 0x0C4 */ u8 padC4[0x184 - 0xC4];
    /* 0x184 */ s32 unk184;
    /* 0x188 */ u8 pad188[0x21C - 0x188];
    /* 0x21C */ ModelInst* P32 inst; // instance from gInstPool / екземпляр із gInstPool
    /* 0x220 */ u8 pad220[0x223 - 0x220];
    /* 0x223 */ s8 resetMark;
    /* 0x224 */ u8 pad224[0x238 - 0x224];
    /* 0x238 */ u32 unk238;
} Kind2Obj;

// Pool gPoolObj23C (0x800D4B70): 4 Kind2Obj entries on the heap (Race_AllocBuffers), counters as in ObjPool
// Пул gPoolObj23C (0x800D4B70): 4 записи Kind2Obj у купі (Race_AllocBuffers), лічильники як в ObjPool
typedef struct {
    /* 0x00 */ s32 used;
    /* 0x04 */ s32 firstFree;
    /* 0x08 */ s32 last;
    /* 0x0C */ s32 numBufs;
    /* 0x10 */ Kind2Obj* P32 items; // NULL — pool not allocated / NULL — пул не виділено
} Pool23C;

// Pool object gPoolObj254 (0x254 bytes; kind 4 in RacerSub.unk0): a crate, barrel etc. (Props_Step); begins like Racer
// Об'єкт пулу gPoolObj254 (0x254 байти; вид 4 у RacerSub.unk0): ящик, бочка тощо (Props_Step); початок як у Racer
typedef struct {
    /* 0x000 */ ModelDef* P32 def;
    /* 0x004 */ u8 pad4[0xAC - 0x4];
    /* 0x0AC */ u16 id; // 0 — free / 0 — вільний
    /* 0x0AE */ u8 padAE[0xB4 - 0xAE];
    /* 0x0B4 */ s32 state; // 2 — the spin is kept when it tips onto a side / 2 — обертання лишається, коли об'єкт лягає на бік
    /* 0x0B8 */ s32 pos[3];
    /* 0x0C4 */ u8 padC4[0x124 - 0xC4];
    /* 0x124 */ s32 heading; // angle of rot[3] (4096 per circle) / кут rot[3] (4096 на коло)
    /* 0x128 */ s32 headingCos;
    /* 0x12C */ s32 headingSin;
    /* 0x130 */ u8 pad130[4];
    /* 0x134 */ s32 restHeight; // distance from the ground point to pos / відстань від точки ґрунту до pos
    /* 0x138 */ s32 height;
    /* 0x13C */ u8 pad13C[0x1B0 - 0x13C];
    /* 0x1B0 */ s16 rot[4][3]; // orientation 4.12 as in Racer; rot[3] — direction of travel / орієнтація 4.12, як у Racer; rot[3] — напрямок руху
    /* 0x1C8 */ s32 vel[3];
    /* 0x1D4 */ u8 pad1D4[0x1E0 - 0x1D4];
    /* 0x1E0 */ s32 speed;
    /* 0x1E4 */ s32 time; // sliding: braking timer; turning: the angle to stop at / ковзання: таймер гальмування; поворот: кут зупинки
    /* 0x1E8 */ s32 spin; // speed of angle / швидкість angle
    /* 0x1EC */ u8 pad1EC[0x1F8 - 0x1EC];
    /* 0x1F8 */ s32 ground[3]; // point of the ground under the object (Prop_SnapToGround) / точка ґрунту під об'єктом (Prop_SnapToGround)
    /* 0x204 */ s16 frame[3][3]; // frame on the ground; [1] — normal (Prop_BasisFromFrame) / базис на ґрунті; [1] — нормаль (Prop_BasisFromFrame)
    /* 0x216 */ u8 pad216[0x21C - 0x216];
    /* 0x21C */ s32 pitch; // 16.16 radians / 16.16, радіани
    /* 0x220 */ s32 pitchVel;
    /* 0x224 */ s32 roll;
    /* 0x228 */ s32 rollVel;
    /* 0x22C */ s32 angle; // angle about the axis / кут навколо осі
    union {
        struct {
            /* 0x230 */ s16 basis[3][3]; // orientation before pitch and roll / орієнтація до нахилів pitch і roll
            /* 0x242 */ u16 turnTime; // remaining time of pitchVel and rollVel / залишок часу дії pitchVel і rollVel
        } fall; // flag 2 / прапорець 2
        struct {
            /* 0x230 */ s16 from[4];
            /* 0x238 */ u8 pad238[4];
            /* 0x23C */ s16 to[4];
        } turn; // quaternions (flag 0x200) / кватерніони (прапорець 0x200)
    } ori;
    /* 0x244 */ s32 center[3]; // pos raised by half the height / pos, піднята на половину висоти
    /* 0x250 */ u32 flags;
} CrateObj;

// Pool gPoolObj254 (0x800CD6C8): CrateObj entries from items upward (items = gPropPoolMem)
// Пул gPoolObj254 (0x800CD6C8): записи CrateObj від items угору (items = gPropPoolMem)
typedef struct {
    /* 0x00 */ s32 used;
    /* 0x04 */ s32 firstFree;
    /* 0x08 */ s32 last;
    /* 0x0C */ CrateObj* P32 items;
} Pool254;

// Pool object gPoolObj1C4 (0x1C4 bytes; kind 5 in RacerSub.unk0)
// Об'єкт пулу gPoolObj1C4 (0x1C4 байти; вид 5 у RacerSub.unk0)
typedef struct {
    /* 0x000 */ ModelDef* P32 def; // unkE, bits 7–11 — type / unkE, біти 7–11 — тип
    /* 0x004 */ u8 pad4[0x1C0];
} SmallObj;

// Pool gPoolObj1C4 (0x800CE598): creation and freeing count entries from items downward (items − i·0x1C4, gRacerList[5]
// step is also −0x1C4), but Racer_JumpOffRamp and one more place in G count upward, as in the original
// Пул gPoolObj1C4 (0x800CE598): створення і звільнення рахують записи від items униз (items − i·0x1C4, крок
// gRacerList[5] теж −0x1C4), але Racer_JumpOffRamp і ще одне місце в G — угору, як в оригіналі
typedef struct {
    /* 0x00 */ s32 used;
    /* 0x04 */ s32 firstFree;
    /* 0x08 */ s32 last;
    /* 0x0C */ SmallObj* P32 items; // gPropPoolMem + 0x1ED4
} Pool1C4;

extern Pool23C gPoolObj23C;
extern Pool254 gPoolObj254;
extern Pool1C4 gPoolObj1C4;

typedef struct {
    /* 0x0 */ s32 id;
    /* 0x4 */ s32 slot;
    /* 0x8 */ s32 score;
    /* 0xC */ s32 time;
} RaceResult;

extern RaceResult gRaceResults[19]; // [0] is unused / [0] не використовується
extern RaceResult gRaceResultsFrom1[18]; // = &gRaceResults[1]

void IdMap_SetIfFree(s32 i, s32 k, s32 v);

s32 Results_HasRacer(RouteObj* o);
Racer* Race_FindLastRacer(void);

void Progress_ClearCoursesWon(void);
void Progress_ClearFugitivesCaught(void);

void Results_Record(s32 i, s32 x);

s32 Player_IsNear(u32 mode, FixVec3* pt, s32 player, s32 add, s32 far);

s32 Obj118_UpdateNearMask(s32 arg0, s32 id, s32 player);

void Results_FillUnfinished(void);

s32 Race_GetPlace(Racer* r, s32 mode);

void Obj_InitBox(Racer* r, s32 idx);
void Racer_ResetPhysics(Racer* r);

void Player_InitFromRacer(Racer* src, Player* p, s32 id, s32 a3, s32 a4, s32 a5);

#endif // RACE_H
