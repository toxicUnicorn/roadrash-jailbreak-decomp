#ifndef PSYQ_H
#define PSYQ_H

#include "common.h"

// PsyQ functions that splat does not split off from the ones before them, so the linker knows them only by address
// Функції PsyQ, які splat не відокремлює від попередніх, тож лінкер знає їх лише за адресою
#define Mdec_Reset func_8004D7B4 // DecDCTReset
#define Cd_IntToLoc func_80046664 // CdIntToPos
void Mdec_Reset(s32 mode);
void Cd_IntToLoc(s32 sector, s32 loc);

// VRAM rectangle (PsyQ libgpu RECT)
// Прямокутник у VRAM (PsyQ libgpu RECT)
typedef struct {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 w;
    /* 0x6 */ s16 h;
} Rect16;

// GPU primitive header (PsyQ P_TAG): address of the next one in the ordering table and length
// Заголовок примітива GPU (PsyQ P_TAG): адреса наступного в таблиці впорядкування й довжина
typedef struct {
    u32 addr : 24;
    u32 len : 8;
} PTag;

// TIM image (PsyQ libgpu TIM_IMAGE)
// TIM-зображення (PsyQ libgpu TIM_IMAGE)
typedef struct {
    /* 0x00 */ u32 mode;
    /* 0x04 */ Rect16* crect;
    /* 0x08 */ u32* caddr;
    /* 0x0C */ Rect16* prect;
    /* 0x10 */ u32* paddr;
} TIM_IMAGE;

// Display environment (PsyQ libgpu DISPENV)
// Середовище відображення (PsyQ libgpu DISPENV)
typedef struct {
    /* 0x00 */ Rect16 disp;
    /* 0x08 */ Rect16 screen;
    /* 0x10 */ u8 isinter;
    /* 0x11 */ u8 isrgb24;
    /* 0x12 */ u8 pad0;
    /* 0x13 */ u8 pad1;
} DISPENV;

// Drawing environment (PsyQ libgpu DRAWENV)
// Середовище малювання (PsyQ libgpu DRAWENV)
typedef struct {
    /* 0x00 */ Rect16 clip;
    /* 0x08 */ s16 ofs[2];
    /* 0x0C */ Rect16 tw;
    /* 0x14 */ u16 tpage;
    /* 0x16 */ u8 dtd;
    /* 0x17 */ u8 dfe;
    /* 0x18 */ u8 isbg;
    /* 0x19 */ u8 r0;
    /* 0x1A */ u8 g0;
    /* 0x1B */ u8 b0;
    /* 0x1C */ u32 dr_env[16];
} DRAWENV;

DISPENV* GetDispEnv(DISPENV* env);
DRAWENV* GetDrawEnv(DRAWENV* env);
DRAWENV* SetDefDrawEnv(DRAWENV* env, s32 x, s32 y, s32 w, s32 h);
DISPENV* SetDefDispEnv(DISPENV* env, s32 x, s32 y, s32 w, s32 h);
void SetDrawArea(u32* p, Rect16* r); // p — DR_AREA (3 words) / p — DR_AREA (3 слова)
void SetDrawMode(u32* p, s32 dfe, s32 dtd, s32 tpage, Rect16* tw); // p — DR_MODE (3 words), tw — texture window or NULL / p — DR_MODE (3 слова), tw — вікно текстури або NULL
void ClearOTagR(u32* ot, s32 n);
s32 StoreImage(Rect16* r, void* p); // copy of a VRAM rectangle into memory p / копія прямокутника VRAM у пам'ять p
s32 MoveImage(Rect16* r, s32 x, s32 y);
void DrawPrim(void* p);

int OpenTIM(u32* addr);
TIM_IMAGE* ReadTIM(TIM_IMAGE* img);

// CD position (PsyQ CdlLOC), fields in BCD
// Позиція на CD (PsyQ CdlLOC), поля в BCD
typedef struct {
    /* 0x0 */ u8 minute;
    /* 0x1 */ u8 second;
    /* 0x2 */ u8 sector;
    /* 0x3 */ u8 track;
} CdlLOC;

// libcd: commands, states and status bits
// libcd: команди, стани й біти статусу
#define CdlNop 0x01
#define CdlSetloc 0x02
#define CdlReadN 0x06
#define CdlSetmode 0x0E
#define CdlGetTN 0x13

#define CdlDataReady 1
#define CdlComplete 2
#define CdlDiskError 5

#define CdlStatShellOpen 0x10

#define CdlModeSize1 0x20 // 2340-byte sector (with header) / сектор 2340 байтів (із заголовком)
#define CdlModeSpeed 0x80 // double speed / подвійна швидкість

typedef void (*CdlCB)(u8 status, u8* result);

int CdInit(void);
int CdStatus(void);
int CdSync(int mode, u8* result);
CdlCB CdSyncCallback(CdlCB func);
CdlCB CdReadyCallback(CdlCB func);
int CdControl(u8 com, u8* param, u8* result);
int CdControlF(u8 com, u8* param);
int CdControlB(u8 com, u8* param, u8* result);
int CdGetSector(void* madr, int size);
int CdDataSync(int mode);
int CdGetToc(CdlLOC* loc);

// GPU flat-shaded quad (PsyQ POLY_F4)
// Чотирикутник GPU з однотонною заливкою (PsyQ POLY_F4)
typedef struct {
    /* 0x00 */ PTag tag;
    /* 0x04 */ u8 r0;
    /* 0x05 */ u8 g0;
    /* 0x06 */ u8 b0;
    /* 0x07 */ u8 code;
    /* 0x08 */ s16 x0;
    /* 0x0A */ s16 y0;
    /* 0x0C */ s16 x1;
    /* 0x0E */ s16 y1;
    /* 0x10 */ s16 x2;
    /* 0x12 */ s16 y2;
    /* 0x14 */ s16 x3;
    /* 0x16 */ s16 y3;
} PolyF4;

// GPU textured quad (PsyQ POLY_FT4)
// Текстурований чотирикутник GPU (PsyQ POLY_FT4)
typedef struct {
    /* 0x00 */ PTag tag;
    /* 0x04 */ u8 r0;
    /* 0x05 */ u8 g0;
    /* 0x06 */ u8 b0;
    /* 0x07 */ u8 code;
    /* 0x08 */ s16 x0;
    /* 0x0A */ s16 y0;
    /* 0x0C */ u8 u0;
    /* 0x0D */ u8 v0;
    /* 0x0E */ u16 clut;
    /* 0x10 */ s16 x1;
    /* 0x12 */ s16 y1;
    /* 0x14 */ u8 u1;
    /* 0x15 */ u8 v1;
    /* 0x16 */ u16 tpage;
    /* 0x18 */ s16 x2;
    /* 0x1A */ s16 y2;
    /* 0x1C */ u8 u2;
    /* 0x1D */ u8 v2;
    /* 0x1E */ u16 pad1;
    /* 0x20 */ s16 x3;
    /* 0x22 */ s16 y3;
    /* 0x24 */ u8 u3;
    /* 0x25 */ u8 v3;
    /* 0x26 */ u16 pad2;
} PolyFT4;

// Four primitive vertices (PsyQ setXY4)
// Чотири вершини примітива (PsyQ setXY4)
#define setXY4(p, _x0, _y0, _x1, _y1, _x2, _y2, _x3, _y3)     ((p)->x0 = (_x0), (p)->y0 = (_y0), (p)->x1 = (_x1), (p)->y1 = (_y1),      (p)->x2 = (_x2), (p)->y2 = (_y2), (p)->x3 = (_x3), (p)->y3 = (_y3))

void AddPrim(void* ot, void* p);
void SetSemiTrans(void* p, s32 abe);

// Primitive header macros (PsyQ libgpu.h)
// Макроси заголовка примітива (PsyQ libgpu.h)
#define setlen(p, _len) (((PTag*)(p))->len = (u8)(_len))
#define setcode(p, _code) (((u8*)(p))[7] = (u8)(_code))
#define getcode(p) (((u8*)(p))[7])
#define setRGB0(p, _r0, _g0, _b0) ((p)->r0 = (_r0), (p)->g0 = (_g0), (p)->b0 = (_b0))
#define setPolyF4(p) (setlen(p, 5), setcode(p, 0x28))
#define setSemiTrans(p, abe) ((abe) ? setcode(p, getcode(p) | 2) : setcode(p, getcode(p) & ~2))
// Texture page (tp — color depth, abr — semi-transparency, x/y — in VRAM) and draw mode command 0xE1 (libgpu). With an
// s16 y the macro narrows both parts of y (sll 16 / sra 16), as in Img_DrawToOt; in the matching F and I functions the
// original narrows only y & 0x100, so the expanded expression with `(s16)(y & 0x100) >> 4` is kept there (replacing it
// with the macro breaks the match, 2026-10-30)
// Сторінка текстури (tp — глибина кольору, abr — напівпрозорість, x/y — у VRAM) і команда режиму малювання 0xE1
// (libgpu).
// З s16 y макрос звужує обидві частини y (sll 16 / sra 16), як у Img_DrawToOt; у функціях F та I, що вже збігаються,
// оригінал звужує лише y & 0x100, тому там лишено розгорнутий вираз з `(s16)(y & 0x100) >> 4` (заміна на макрос ламає
// збіг, 2026-10-30)
#define getTPage(tp, abr, x, y) ((((tp) & 0x3) << 7) | (((abr) & 0x3) << 5) | (((y) & 0x100) >> 4) | (((x) & 0x3FF) >> 6) | (((y) & 0x200) << 2))
#define _get_mode(dfe, dtd, tpage) ((0xE1000000) | ((dtd) ? 0x0200 : 0) | ((dfe) ? 0x0400 : 0) | ((tpage) & 0x9FF))

// libc PsyQ (src/psyq.c)
char* strrchr(const char* s, s32 c);

// Port states from PadGetState (PsyQ libpad.h)
// Стани порту з PadGetState (PsyQ libpad.h)
#define PadStateDiscon 0
#define PadStateFindPad 1
#define PadStateFindCTP1 2
#define PadStateStable 6

// PsyQ libpad (to be replaced in the PC port)
// PsyQ libpad (у ПК-порті — замінити)
s32 PadGetState(s32 port);
s32 PadSetAct(s32 port, u8* act, s32 n);
s32 PadSetActAlign(s32 port, u8* data);
s32 PadInfoMode(s32 port, s32 term, s32 offs); // term 2 — InfoModeCurExID

#endif /* PSYQ_H */
