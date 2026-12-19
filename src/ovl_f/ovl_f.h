#ifndef OVL_F_H
#define OVL_F_H

// Overlay F declarations: types, data and prototypes for ovl_f.c (included only by it)
// Оголошення оверлея F: типи, дані й прототипи для ovl_f.c (його підключає лише він)
#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "vlc.h"

// Prototypes of functions called before they are defined (otherwise an implicit int declaration)
// Прототипи функцій, які викликано раніше, ніж означено (інакше — неявне оголошення з int)
void MenuMusic_Stop(s32 reset);

// PsyQ (libspu, libgpu, libc)
void* SpuSetIRQCallback(void* f);
void* SpuSetTransferCallback(void* f);
#ifndef PORT_64 // 64-bit port: declared in common.h / 64-бітний порт: оголошено в common.h
void bzero(void* p, s32 n);
#endif
s32 DrawSync(s32 mode); // in PsyQ returns int (number of primitives in the queue); with void the F code does not match / у PsyQ повертає int (кількість примітивів у черзі); з void код F не збігається

// Memory card: state (0x11B8 bytes, see MemCard_StateSize) and the save file
// Карта пам'яті: стан (0x11B8 байтів, див. MemCard_StateSize) і файл збереження
extern u8* P32 gMemCard; // memory card state (McState: frames, block buffer, operation step) / стан карти пам'яті (McState: кадри, буфер блоку, крок операції)
extern char D_8005B66C[];
// Start of the card state: port (×16), state of 16 blocks (1 — file, 2 — free; see func_8005E720) and pointers to names
// (buffers from +0xC4, see MemCard_OpenState)
// Початок стану карти: порт (×16), стан 16 блоків (1 — файл, 2 — вільний; див. func_8005E720) і покажчики на назви
// (буфери з +0xC4, див. MemCard_OpenState)
typedef struct {
    /* 0x00 */ s32 port;
    /* 0x04 */ s32 used[16];
    /* 0x44 */ char* P32 names[16];
    /* 0x84 */ u8 pad84[0x914 - 0x84];
    /* 0x914 */ s32 frame[0x20]; // card frame (128 bytes): after 0x90C, words 0 and 1 are the frame number and checksum / кадр карти (128 байтів): за 0x90C слова 0 і 1 — номер кадру й контрольна сума
} McState;
extern u8 D_8005B678[]; // file name "BASLUS-01053ROADRASH" / назва файлу "BASLUS-01053ROADRASH"
// Save slot in gSaveFile (+0x854, 0x1E4 bytes): used 0 — empty; copies of gPlayerRecs and gSave, checksums
// Слот збереження у gSaveFile (+0x854, 0x1E4 байти): used 0 — порожній; копії gPlayerRecs і gSave, контрольні суми
typedef struct {
    /* 0x000 */ s32 used;
    /* 0x004 */ u8 rec[0xD8]; // copy of gPlayerRecs / копія gPlayerRecs
    /* 0x0DC */ u8 cfg[0x100]; // copy of gSave / копія gSave
    /* 0x1DC */ s32 sum; // entry checksums (Save_CalcChecksums) / контрольні суми запису (Save_CalcChecksums)
    /* 0x1E0 */ s32 xsum;
} SaveSlot;

// Memory card state and save file image (gSaveFileBuf, 0x2D7C bytes). 0x1B24 bytes from hdr are written to the card.
// Стан карти пам'яті й образ файлу збереження (gSaveFileBuf, 0x2D7C байти). На карту пишуть 0x1B24 байти від hdr.
typedef struct {
    /* 0x000 */ u8 card[8]; // card state (MemCard_Poll): [0] — present (1) / new or unformatted (2) / absent (0) / стан карти (MemCard_Poll): [0] — є (1) / нова чи не відформатована (2) / немає (0)
    /* 0x008 */ s16 state; // card menu step (MemCard_MenuStep) / крок меню карти (MemCard_MenuStep)
    /* 0x00A */ s16 prevState; // step to return to after a message / крок, до якого повернутися після повідомлення
    /* 0x00C */ s16 unkC;
    /* 0x00E */ s16 slot; // selected slot 0–9 / вибраний слот 0–9
    /* 0x010 */ s32 cardRes; // last card poll result / останній результат опитування карти
    /* 0x014 */ u8 pad14[0x20 - 0x14];
    /* 0x020 */ u8 hdr[0x200]; // start of the file on the card: header (D_80080E8C) / початок файлу на карті: заголовок (D_80080E8C)
    /* 0x220 */ s8 cardState[2]; // [0] — last saved slot, [1] — slot data reset (MemCard_ResetSlotData) / [0] — останній збережений слот, [1] — дані слотів скинуто (MemCard_ResetSlotData)
    /* 0x222 */ u8 pad222[2];
    /* 0x224 */ u8 slotData[0x630]; // copy of D_80053A88 / копія D_80053A88
    /* 0x854 */ SaveSlot slots[10];
    /* 0x1B3C */ u8 pad1B3C[0x1BC4 - 0x1B3C];
    /* 0x1BC4 */ u8 mcState[0x2D7C - 0x1BC4]; // MemCard_OpenState state / стан MemCard_OpenState
} SaveFile;

extern SaveFile* P32 gSaveFile; // memory card state and save file image / стан карти пам'яті й образ файлу збереження
extern volatile s32 D_8005ACAC;
s32 MemCard_IsBusy(void);
void MemCard_VSyncHandler(void);
void MemCard_CloseEvents(void);
void func_8005DF4C(void);
void MemCard_Start(void);
s32 MemCard_ReadFile(u8* name, void* buf, u32 size);
s32 MemCard_WriteFile(u8* name, void* buf, s32 size, s32 d);
void Save_CalcChecksums(s32 i, s32* a, s32* b);
void func_8005EA54(void);
void Save_InitDefault(void);

extern struct SndRing* P32 gSndRing; // streaming sound state (SndRing, 0x7B80 bytes) / стан потокового звуку (SndRing, 0x7B80 байтів)
extern u8* P32 D_800810E8;
extern s32 D_800810EC;
extern s32 D_800810F0;
extern volatile s32 D_800810D4;
extern u8* P32 D_8009C2D0;

// Stream read file descriptor (entries of 0x38 in D_8009C2D4)
// Опис файлу потокового читання (записи по 0x38 у D_8009C2D4)
typedef struct {
    /* 0x00 */ volatile s32 nsect; // file size in sectors / розмір файлу в секторах
    /* 0x04 */ volatile s32 unk4; // bytes already consumed / байтів уже спожито
    /* 0x08 */ volatile s32 unk8; // sectors already read / секторів уже прочитано
    /* 0x0C */ CdlLOC loc; // file start (as in CdlFILE) / початок файлу (як у CdlFILE)
    /* 0x10 */ s32 size; // size in bytes / розмір у байтах
    /* 0x14 */ char name[16];
    /* 0x24 */ CdlLOC pos; // next read position / позиція наступного читання
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ u8* P32 buf; // sector ring buffer / кільцевий буфер секторів
    /* 0x34 */ s32 unk34;
} StrmFile;

// CD command queue (D_8009C2D0): a ring of 48 words (3 per command), tail, head and count are also changed from
// interrupts; followed by the stream read state
// Черга команд CD (D_8009C2D0): кільце на 48 слів (по 3 на команду), tail, head і count змінюють і з переривань; далі —
// стан потокового читання
typedef struct {
    /* 0x000 */ volatile s32 unk0;
    /* 0x004 */ volatile s32 unk4;
    /* 0x008 */ volatile s32 buf[0x100];
    /* 0x408 */ volatile u32 tail;
    /* 0x40C */ volatile u32 head;
    /* 0x410 */ volatile s32 count;
    /* 0x414 */ volatile s32 unk414;
    /* 0x418 */ volatile s32 unk418;
    /* 0x41C */ volatile s32 unk41C;
    /* 0x420 */ s32 unk420;
    /* 0x424 */ volatile u32 retries;
    /* 0x428 */ volatile s32 unk428;
    /* 0x42C */ StrmFile* P32 cur; // file data is read from / файл, з якого читають дані
    /* 0x430 */ StrmFile* P32 next; // file the CD is reading / файл, який читає CD
    /* 0x434 */ s32 unk434;
    /* 0x438 */ s32 unk438;
    /* 0x43C */ s32 unk43C;
    /* 0x440 */ volatile s32 sect; // ring sectors consumed / спожито секторів кільця
    /* 0x444 */ volatile s32 ofs; // offset in the current sector / зсув у поточному секторі
    /* 0x448 */ volatile s32 unk448; // sectors read / прочитано секторів
    /* 0x44C */ volatile s32 unk44C; // current read limit / межа поточного читання
    /* 0x450 */ s32 unk450;
    /* 0x454 */ s32 unk454;
    /* 0x458 */ u32 extra[0x46]; // rest of the sector (0x118 bytes) after 0x800 data bytes / решта сектора (0x118 байтів) після 0x800 байтів даних
    /* 0x570 */ void (* P32 unk570)(void);
} CdQueue;

#define STRM ((CdQueue*)D_8009C2D0)

extern s32 D_800810C0[];
extern u32 D_8009C2E0;
s32 Math_MinS32(s32 left, s32 n);

extern volatile s32 D_80088C40;
extern volatile s32 D_80088C44;
extern u32 D_80088C50;
// Menu item slider (MenuState.slider)
// Повзунок пункту меню (MenuState.slider)
struct Slider {
    /* 0x0 */ s32 min;
    /* 0x4 */ s32 max;
    /* 0x8 */ s16 step;
    /* 0xA */ u8 padA;
    /* 0xB */ s8 chan; // sound channel (MenuSfx_PlayVol) / канал звуку (MenuSfx_PlayVol)
    /* 0xC */ s32 val;
};

// gMenuState menu state (MS is a pointer to it)
// Стан меню gMenuState (MS — покажчик на нього)
typedef struct {
    /* 0x00 */ s16 screen;
    /* 0x02 */ s16 next;
    /* 0x04 */ s16 pendingNext; // carried over to next (0x28 — after name entry) / переноситься в next (0x28 — після введення імені)
    /* 0x06 */ s8 songSelPos; // jukebox cursor (0..4) / курсор джукбокса (0..4)
    /* 0x07 */ u8 pad7;
    /* 0x08 */ s16 iter; // screen cycling counter / лічильник обходу екранів
    /* 0x0A */ u16 flags;
    /* 0x0C */ s16 idleStart; // idle start frame (D_80088C40) / кадр початку простою (D_80088C40)
    /* 0x0E */ u8 song; // menu song (MenuMusic_Play, gSave.songOn) / пісня меню (MenuMusic_Play, gSave.songOn)
    /* 0x0F */ s8 musicOn; // music is enabled / музику дозволено
    /* 0x10 */ s8 musicPlaying;
    /* 0x11 */ s8 otLayer; // layer of table D_8009CFC8 for menu text and sprites / шар таблиці D_8009CFC8 для тексту й спрайтів меню
    /* 0x12 */ s8 skipFrames; // frames to skip in the main loop / кадрів пропустити в головному циклі
    /* 0x13 */ u8 inputEvents; // button event bits per frame (1, 2, 4 … 0x80) / біти подій кнопок за кадр (1, 2, 4 … 0x80)
    /* 0x14 */ u8 itemMask; // an item is available if its byte 3 intersects the mask / пункт доступний, якщо його байт 3 перетинається з маскою
    /* 0x15 */ s8 inList; // 1 — inside Menu_HandleListButtons / 1 — усередині Menu_HandleListButtons
    /* 0x16 */ s8 player; // current player (index into gPads, gPlayerRecs) / поточний гравець (індекс gPads, gPlayerRecs)
    /* 0x17 */ u8 itemCount; // items in menus[0] (Menu_CountItems) / пунктів у menus[0] (Menu_CountItems)
    /* 0x18 */ s8 backScreen; // screen for "back" (D_8009C7B8) / екран для «назад» (D_8009C7B8)
    /* 0x19 */ s8 confirmYes; // choice in the confirmation dialog (menu 36) / вибір у діалозі підтвердження (меню 36)
    /* 0x1A */ s8 bgMain; // loaded background / завантажений фон
    /* 0x1B */ s8 bgAlt;
    /* 0x1C */ s16 msg; // line number (Results_StoreP1) / номер репліки (Results_StoreP1)
    /* 0x1E */ s8 inSubHandler; // 1 — inside Menu_HandleItemButtons / 1 — усередині Menu_HandleItemButtons
    /* 0x1F */ u8 recordTrack; // 0x38 + track number of the records table / 0x38 + номер траси таблиці рекордів
    /* 0x20 */ s8 cardFlag0; // memory card scenario flags / прапорці сценаріїв карти пам'яті
    /* 0x21 */ s8 cardFlag1;
    /* 0x22 */ s8 newGamePending; // call Menu_ResetNewGame / викликати Menu_ResetNewGame
    /* 0x23 */ u8 stage;
    /* 0x24 */ s16 scrollX;
    /* 0x26 */ s16 scrollY;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ u8* P32 pool; // menu pool for resources with flag 0x100 (MenuRes_Load) / пул меню для ресурсів із прапорцем 0x100 (MenuRes_Load)
    /* 0x34 */ u32 poolLeft;
    /* 0x38 */ s32 bars[3]; // current bar values / поточні значення смуг
    /* 0x44 */ s16 tally[22]; // results table counters ([7] and [15] are also step timers) / лічильники таблиць результатів ([7] і [15] — ще й таймери кроку)
    /* 0x70 */ s16 bonus[3]; // target values of tally[8..10] / цільові значення tally[8..10]
    /* 0x76 */ s8 tallyTimer;
    /* 0x77 */ u8 pad77;
    /* 0x78 */ s16 award[2]; // award line numbers (0x5F4–0x5F6) / номери реплік нагород (0x5F4–0x5F6)
    /* 0x7C */ struct Slider* P32 slider; // slider of the current item / повзунок поточного пункту
    /* 0x80 */ s32* P32 sliderOut; // where to write its value / куди записати його значення
    /* 0x84 */ u8* P32 curItem; // current screen item / поточний пункт екрана
    /* 0x88 */ u8* P32 prevItem;
    /* 0x8C */ u8 pad8C[8];
    /* 0x94 */ struct MenuDesc* P32 menus[4]; // [0] — menu of the current screen item (Menu_SelectForItem), [1..3] — mode menus (Menu_SelectForMode) / [0] — меню поточного пункту екрана (Menu_SelectForItem), [1..3] — меню режиму (Menu_SelectForMode)
    /* 0xA4 */ struct MenuItem* P32 prevMenuItem;
    /* 0xA8 */ struct MenuItem* P32 menuItem; // current item of menus[0] / поточний пункт menus[0]
    /* 0xAC */ s32 line; // line table entry / запис таблиці реплік
    /* 0xB0 */ u32 resultTag; // 300 or result tag ("LOSR", "WNNR"…) / 300 або тег результату («LOSR», «WNNR»…)
    /* 0xB4 */ s32 strmFd; // stream descriptor / дескриптор потоку
    /* 0xB8 */ s16 strmAudio; // stream sound: third argument of Strm_ParseBlocks; ≠ 0 — Strm_StopPlayback stops StrmSnd / звук потоку: третій аргумент Strm_ParseBlocks; ≠ 0 — Strm_StopPlayback зупиняє StrmSnd
} MenuState;
extern MenuState gMenuState;
#define MS (&gMenuState)

typedef s32 (*MenuScreenFn)(struct MenuScreen* m); // screen handler / обробник екрана
typedef void (*MenuItemFn)(u8* m, u8* e);

extern MenuScreenFn P32 D_8009D0C0[];
extern MenuScreenFn P32 D_8009CFD0[];
// Menu item resource (0x1C bytes)
// Ресурс пункту меню (0x1C байти)
typedef struct {
    /* 0x00 */ u16 type;
    /* 0x02 */ u16 id;
    /* 0x04 */ u8 data[0x18];
} MenuItemRes;

// Menu item (12 bytes)
// Пункт меню (12 байтів)
typedef struct MenuItem {
    /* 0x0 */ s8 type;
    /* 0x1 */ s8 id;
    /* 0x2 */ u8 flags; // 0x20 — digital controller only, 0x40 — analog only, 0x80 — multitap only / 0x20 — лише цифровий контролер, 0x40 — лише аналоговий, 0x80 — лише з мультитапом
    /* 0x3 */ u8 mask; // available if it intersects MS->itemMask / доступний, якщо перетинається з MS->itemMask
    /* 0x4 */ u8 pad4[2];
    /* 0x6 */ s16 numRes;
    /* 0x8 */ MenuItemRes* P32 res;
} MenuItem;

// Menu descriptor from table gMenuDescs
// Опис меню з таблиці gMenuDescs
typedef struct MenuDesc {
    /* 0x0 */ s8 count;
    /* 0x1 */ s8 kind; // value kind (1 — gang, 2 — nickname…; Menu_StoreSelection) / вид значення (1 — банда, 2 — прізвисько…; Menu_StoreSelection)
    /* 0x2 */ s8 menuNo; // handler number in D_8009CC40 / номер обробника D_8009CC40
    /* 0x3 */ s8 sel;
    /* 0x4 */ MenuItem* P32 items;
} MenuDesc;

extern struct MenuDesc* P32 gCurMenu; // current menu / поточне меню
extern s8 D_800D80DE;
extern s32 gMenuTexState[];
extern s32 D_800A0854;
extern u32 D_800A085C;
extern Rect16 D_80088C7C;
extern s32 D_800810A4;
extern s32 D_800810A8;
extern u8 D_800D80F4;
extern u8 D_80053A88[];
extern u8* P32 D_8009CFC8;
extern s32 gMenuFontSlots[3]; // menu fonts (gFonts slots): main, [1] and [2] — subtypes 3 and 2 (MenuFont_Attach) / шрифти меню (слоти gFonts): основний, [1] і [2] — підтипи 3 і 2 (MenuFont_Attach)
extern s32 D_800D6C0C;
extern s32 D_8008972C;
extern struct MenuDesc* P32 gMenuDescs[]; // menu descriptors (MenuDesc_InitTable) / описи меню (MenuDesc_InitTable)
extern SndBank* P32 D_800A0860; // menu sound bank (0x13C bytes) / банк звуків меню (0x13C байтів)
extern s32 D_800A0868;
extern volatile s32 D_800A0858;
extern s32 D_800A0830[];
extern s32 D_800D6C14;
extern u8* P32 D_800A0870[2];
extern volatile s32 D_800A0864;
extern s32 D_800A0878;
extern s32 D_80052638[];
extern s32 D_800D6C00[];
extern s32 D_800D6C20[];
extern s32 D_8005ACC0;
extern s32 D_8005ACC4;
extern s32 D_800A0B00;
extern s32 D_800A0B04;
extern u8 D_8009CCE8[];
extern u8 D_8009D1B0[];
extern u8* P32 D_8009CCE4;
extern s32 D_8009C2F0;
extern s32 D_8009C2F4;
extern struct MenuScreen* P32 * P32 gMenuScreens; // menu screen table (D_800A0880) / таблиця екранів меню (D_800A0880)
extern struct MenuScreen* P32 gActiveScreen; // current menu screen (Menu_Step, Menu_Show) / поточний екран меню (Menu_Step, Menu_Show)
extern s32 D_800810B8;
extern s32 D_800810B4;
extern s32 D_800810B0;
extern s32 D_800810AC;
extern u8* P32 D_8009C2D4;
extern s32 D_8009C2D8;
extern s32 D_8009C2DC;
extern CdlCB P32 D_800810E0;
extern CdlCB P32 D_800810E4;
extern volatile s32 D_8009D4DC;
extern u8* P32 D_800A0970[];
extern u8 gSaveFileBuf[];
extern u8 D_80080E8C[];
extern u8 D_8009C548[];
extern s32 D_800D81AC[];
// Header of a loaded string file: the offset table starts at +0x10 + unk10
// Заголовок завантаженого файлу рядків: таблиця зміщень починається з +0x10 + unk10
typedef struct {
    u8 pad0[0x10];
    s32 unk10;
    u8 pad14[0xC];
    s32 count;
} StrHdr;
typedef struct {
    s32 ofs;
} StrEnt;
extern StrHdr* P32 D_8005AE78;
extern u16 D_8005B54E;
extern u16 D_8005B548;
extern u16 D_8005B54A;
extern u16 D_8005B550;
extern u8 D_8009C6C8[];
extern s8 D_800D81DF; // = gPlayerRecs[0].bike (a separate symbol from splat; func_8007FD20 matches only this way) / = gPlayerRecs[0].bike (окремий символ від splat; func_8007FD20 збігається лише так)

typedef struct {
    u16 f0;
    u16 f2;
    s32 f4;
    u16 f8;
    u16 fA;
    u16 fC;
    u16 fE;
} LineRect;

void* VSyncCallback(void* f);
void* CdDataCallback(void* f);

void func_8004D7B4(s32 a);
void func_80046664(s32 a, s32 b);
s32 CdPosToInt(s32 a);
s32 Movie_AllocBuffers(void);
void func_8005F9B0(void);
void func_8005F9D8(void);
void func_8005FB1C(void);
void StrmSnd_Stop(void);
s32 CdQueue_PushNoIrq(u8 com, u8* param, u8* result);
s32 CdQueue_Push(s32 com, s32 param, s32 c);
void Cd_InstallCallbacks(s32 on);
void func_8006239C(void);
void func_80062440(void);
s32 Movie_Init(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f);
void func_80062D64(void);
void func_80063BFC(void);
void Menu_SetItemMask(s32 a);
void Menu_VSyncHandler(void);
void func_80065C38(void);
s32 Menu_CheckAnyKeySfx(struct MenuScreen* p);
s32 Menu_HandleButtons(s8* p, s32 a, s32 b);
struct MenuScreen;
s32 Menu_HandleListButtons(struct MenuScreen* a, struct MenuDesc* b, s32 c, s32 d);
void MenuItems_Dispatch(u8* p);
s32 MenuMovie_Stop(u8* p);
s32 Stream_Open(u8* p);
s32 Strm_ParseBlocks(s32 a, s32 b, s32 c, s32 d, s32 e);
// Picture descriptor for Img_DrawToOt
// Опис картинки для Img_DrawToOt
typedef struct {
    /* 0x0 */ u32 id;
    /* 0x4 */ u32 col;
    /* 0x8 */ s16 x;
    /* 0xA */ s16 y;
} ImgDesc;

s32 Img_DrawToOt(u16* m, ImgDesc* d, u8* c);
s32 MenuRes_Unload(s16 i, s32 b);
void func_80078EF4(void);
void func_80080C50(void);
void MemCard_ParseDir(void);
void DecDCTinSync(s32 a);
void DecDCToutSync(s32 a);
s32 DecDCToutCallback(s32 a);
s32 DecDCTinCallback(s32 a);
s32 Menu_FirstAvailItem(MenuDesc* p);
void Menu_StoreSelection(MenuDesc* p);
s16* Menu_LabelForId(u16 a);
s32 MenuRes_Load(s16 i, s32 b);
void func_8007E9D0(s32 a);
void MenuMusic_StartStream(u32 k);
void func_8007F028(s32 a, s32 b, s32 c);
void MenuMusic_Play(s32 a);
void func_80080CC8(void);
void Settings_InitDefault(void);
void func_80080544(void);
void Menu_Init(void);
void Menu_InitScreens(void);
void MenuScreens_ResetTo(s32 a);
void func_80080C04(void);
void Menu_Loop(void);
void Menu_ApplyToGame(void);
void func_80080220(void);
void Menu_InitDisplay(void);
void func_80065B10(void);
void MenuDesc_InitTable(void);
void MenuRes_Reset(void);
s16 MenuItem_FindMarked(struct MenuScreen* p);
s16 MenuItem_FindFirstAvail(u8* p, s32 unused);
void CdQueue_OnSync(u8 status);
void Strm_CdReadyCb(u8 status);
void Menu_NextItemSfx(MenuDesc* b);
void Menu_PrevItemSfx(MenuDesc* b);
s32 Prim_AddRectF4(u8* r, u32* ot);
void MenuTex_LoadFile(u8* p);
void MenuTex_Register(u8* p);
s8 MenuFont_Attach(u8* p);
void StrFile_Attach(u8* p);
void Frame_ClearVram(void);
void Disp_SetBgColor(s32 a, s32 r, s32 g, s32 b);
void SetDispMask(s32 a);
long _card_info(long chan);
s32 MemCard_OpenState(u32 port, u8* state);
void SndRing_Write(u8* buf, s32 b, s32 c);
void Menu_Goto(void);
void MemCard_OpenEvents(void);
void func_800602EC(void);
s32 Strm_Setup(s32 a, void (*fn)(void), s32 c, s32 d, s32 e);
s32 SndRing_Init(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g);
u8* Strm_WaitData(s32* p);
void Menu_ResetNewGame(s32 a);

// gSndRing streaming sound state (0x7B80 bytes, SndRing_Init): a data ring for two channels of 0x3C00 bytes each (pos —
// read, end — write) and a four-slot ring of SPU buffers of 0x300 bytes per channel (frame).
// volatile — fields shared with the SPU interrupt handlers (Strm_SpuIrq, func_8005FCE8)
// Стан потокового звуку gSndRing (0x7B80 байтів, SndRing_Init): кільце даних на два канали по 0x3C00 байтів (pos —
// читання, end — запис) і чотирислотове кільце SPU-буферів по 0x300 байтів на кожен канал (frame). volatile — поля,
// спільні з обробниками переривань SPU (Strm_SpuIrq, func_8005FCE8)
typedef struct SndRing {
    /* 0x0000 */ volatile u32 pos; // read / читання
    /* 0x0004 */ volatile u32 end; // write / запис
    /* 0x0008 */ volatile s32 playing; // sound is playing (Strm_StartSound) / звук грає (Strm_StartSound)
    /* 0x000C */ s32 unkC;
    /* 0x0010 */ u8 data[2][0x3C00];
    /* 0x7810 */ u8 ring[0x300]; // silence: ADPCM blocks with the repeat flag (SndRing_Init) / тиша: блоки ADPCM із прапорцем повтору (SndRing_Init)
    /* 0x7B10 */ u8 pad7B10[4];
    /* 0x7B14 */ void* P32 volatile prevIrqCb; // previous SPU IRQ and transfer callbacks (mode 1) / попередні колбеки IRQ і передавання SPU (режим 1)
    /* 0x7B18 */ void* P32 volatile prevXferCb;
    /* 0x7B1C */ volatile s32 mode;
    /* 0x7B20 */ volatile s32 ticking; // 1 — func_800600F8 counts ticks / 1 — func_800600F8 рахує такти
    /* 0x7B24 */ volatile s32 playPos;
    /* 0x7B28 */ volatile s32 ticks;
    /* 0x7B2C */ s32 last[4]; // data position for each slot / позиція даних для кожного слота
    /* 0x7B3C */ volatile s32 writePos; // position of the next 0x300 bytes / позиція наступних 0x300 байтів
    /* 0x7B40 */ volatile s32 irqCount; // slot halves played by the SPU / половин слотів, зіграних SPU
    /* 0x7B44 */ volatile s32 frame; // slots written / записаних слотів
    /* 0x7B48 */ volatile s32 xfer; // 0 — free, 1 — waiting for channel 1, 2 — channel 1 being written, 3 — start / 0 — вільно, 1 — чекає канал 1, 2 — пишеться канал 1, 3 — запуск
    /* 0x7B4C */ volatile s32 advance; // after channel 1, advance pos by 0x300 / після каналу 1 зсунути pos на 0x300
    /* 0x7B50 */ u8* P32 volatile pendBuf; // channel 1 data / дані каналу 1
    /* 0x7B54 */ volatile s32 pendPos;
    /* 0x7B58 */ volatile s32 hasData;
    /* 0x7B5C */ volatile s32 base[2]; // SPU buffer addresses of the channels / адреси буферів SPU каналів
    /* 0x7B64 */ volatile s32 voice[2]; // voices of the left and right channels / голоси лівого й правого каналів
    /* 0x7B6C */ volatile s32 reverb[2]; // saved voice reverb / збережена реверберація голосів
    /* 0x7B74 */ volatile s32 rateMode;
    /* 0x7B78 */ volatile s32 busy;
    /* 0x7B7C */ volatile s32 pitch;
} SndRing;

// Prototypes the 64-bit port needs: without them a P32 argument would be passed as 4 bytes to a callee that
// reads 8 (calls with no prototype in scope)
// Прототипи, потрібні 64-бітному порту: без них аргумент P32 передавався б 4 байтами функції, що читає 8
// (виклики без прототипу в області видимості)
s32 LoadImage(Rect16* r, u32* p);
s32 func_8006BF18(s32 a, struct MenuDesc* b, s32 i, s32 n);

#endif // OVL_F_H
