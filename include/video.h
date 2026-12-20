#ifndef VIDEO_H
#define VIDEO_H

// Display and system: VSync and callbacks, screen layouts, frame buffers, the primitive buffer, GTE screen setup,
// VLC tables (sys.c, views.c, frame.c, primbuf.c, vlc.c)
// Екран і система: VSync і колбеки, розкладки екрана, буфери кадру, буфер примітивів, налаштування екрана GTE,
// таблиці VLC (sys.c, views.c, frame.c, primbuf.c, vlc.c)
#include "common.h"
#include "game.h"
#include "main.h"

void VSync_Remove(void);

s32 DrawSyncCallback(s32);

void InitGeom(void);

void ResetCallback(void);

void StopCallback(void);

// Screen layouts from the Views.vi file
// Розкладки екрана з файлу Views.vi
typedef struct {
    /* 0x00 */ s32 cur;
    /* 0x04 */ SplitLayout layouts[3];
} Views;

// Frame buffer (0x70 bytes): draw and display environments
// Буфер кадру (0x70 байтів): середовища малювання й відображення
typedef struct {
    /* 0x00 */ DRAWENV draw;
    /* 0x5C */ DISPENV disp;
} DispBuf;

typedef struct {
    /* 0x000 */ s32 unk0;
    /* 0x004 */ volatile u8 flipped; // frame shown (set by VSync) / кадр показано (ставить VSync)
    /* 0x005 */ u8 dispIdx;
    /* 0x006 */ u8 drawIdx;
    /* 0x007 */ u8 unk7;
    /* 0x008 */ s32 w; // frame size / розмір кадру
    /* 0x00C */ s32 h;
    /* 0x010 */ DispBuf buf[2];
    /* 0x0F0 */ u32 primBase;
    /* 0x0F4 */ u8 numOts; // number of buffers in unkF8 / кількість буферів у unkF8
    /* 0x0F5 */ u8 padF5[3];
    /* 0x0F8 */ u32* P32 ots[4]; // ordering tables / таблиці впорядкування
    /* 0x108 */ u32* P32 ot; // ordering table / таблиця впорядкування
    /* 0x10C */ u8* P32 primNext; // next free byte of the primitive buffer / наступний вільний байт буфера примітивів
} DispState;

extern DispState* P32 gDisp;
extern u8* P32 gPrimEnd; // primitive buffer limit (see PrimBuf_Alloc) / межа буфера примітивів (див. PrimBuf_Alloc)
extern s32 gOtSize; // ordering table size / розмір таблиці впорядкування
extern s32 gPrimFrame; // index into gPrimFrameStart (see PrimBuf_Flush) / індекс у gPrimFrameStart (див. PrimBuf_Flush)

typedef struct {
    /* 0x00 */ s32 unk0; // frame buffer busy / буфер кадру зайнятий
    /* 0x04 */ u8 pad4[0x40 - 0x4];
} Unk75D0;

extern s32 gFrameShownAt[4]; // frame (gVSyncCount) when the buffer was taken / кадр (gVSyncCount), коли буфер зайняли
extern Unk75D0 gSunPixels[4];
extern u8* P32 gPrimFrameStart[]; // start of each frame's primitives in the buffer ring / початок примітивів кожного кадру в кільці буфера
extern u8* P32 gPrimLast; // last block of the primitive buffer / останній блок буфера примітивів
extern volatile s32 gVSyncCount; // VSync counter / лічильник VSync
void* PrimBuf_Alloc(void* p, s32 size);

extern Views gViews;

void Frame_VSyncCb(void);

void EnterCriticalSection(void);

void ExitCriticalSection(void);

void ClearImage(Rect16* r, s32, s32, s32);

s32 Vlc_BuildTables(u8* a, u8* b, u16* vals);

void Vlc_Free(void);

extern s32 gGeomScreen;

void SetGeomScreen(s32);

void SetGeomOffset(s32, s32);

void VSync(s32 mode);

s32 GetRCnt(u32 spec);

s32 Sys_Init(s32 a, s32 b);
void Sys_Shutdown(void);
void VSync_Handler(void);
void VSync_Install(void);
s32 VSync_SetCb(void (*cb)(void));
void Views_Load(void);
void Views_SetCur(s32 i);
void Views_Select(s32 i);
void Frame_ResetClock(void);
void Vram_ClearRect(s32 x, s32 y, s32 w, s32 h);
void LoadBar_Finish(void);
void Frame_InstallVSync(void);
void PrimBuf_Rewind(void);
void Views_Reload(void);
void PrimBuf_Free(void);
void Disp_FreeBufs(void);
void Frame_ClearFlip(void);
void Frame_WaitFlip(void);
void Frame_Tick(void);
s32 Views_GetCur(void);

void Race_FrameStub(void);

void Vlc_Init(void);
void Vlc_Build(s32 arg);

void Gte_SetScreenDist(s32 x);
void Gte_SetCenter(s32 a, s32 b);

// Shared prototypes of EXE functions that used to be declared in several TUs (2026-10-30)
// Спільні прототипи функцій EXE, які раніше оголошувалися в кількох TU (2026-10-30)
void Disp_SetupBuffers(s32 unused, s32 y, s32 w, s32 h);
void Frame_Draw(u8 r, u8 g, u8 b, void* ot, s32 x0, s32 y0, s32 x1, s32 y1);
void LoadBar_Init(s32 mode);

#endif // VIDEO_H
