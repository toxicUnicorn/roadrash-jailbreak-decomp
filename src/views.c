#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

s32 LoadImage(Rect16* r, u32* p);
s32 OpenEvent(u32 desc, s32 spec, s32 mode, s32 (*func)(void));
s32 EnableEvent(s32 ev);
s32 SetRCnt(u32 spec, u16 target, s32 mode);
s32 ResetRCnt(u32 spec);
s32 StartRCnt(u32 spec);

extern s32 gTickSavedGp; // $gp saved by the counter handler / $gp, збережений обробником лічильника
extern s32 gTickEvent; // counter 2 event / подія лічильника 2
extern volatile s32 gTicks; // lower 16 bits of the tick counter / молодші 16 біт лічильника тиків
extern volatile s32 gTicksHi; // gTicks overflow / переповнення gTicks

SplitLayout* P32 gCurLayout; // current layout / поточна розкладка
s32 D_8005B458;
s32 D_8005AD8C;
volatile s32 gLoadBarMode;
volatile s32 gLoadBarFast;
volatile s32 gLoadBarPos;
volatile s32 gLoadBarBase;
volatile s32 D_8005B464; // counter 0..3 that LoadBar_Draw increments each time the bar wraps to the start / лічильник 0..3, що його збільшує LoadBar_Draw щоразу, коли смуга повертається на початок
volatile s32 D_8005B46C; // VSync counter / лічильник VSync
Unk5B470* P32 gDisp;

// Reads the screen layouts from Views.vi
// Читає розкладки екрана з Views.vi
void Views_Load(void) {
    char path[0x400];
    s32 fd;

    sprintf(path, "%sViews.vi", D_80052464);
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        printf("Cannot open %s for reading\n", path);
    } else {
        File_ReadUnaligned(fd, (u8*)&gViews, sizeof(Views), 0);
        File_CloseFd(fd);
    }
}

void Views_SetCur(s32 i) {
    gViews.cur = i;
}

void Views_Select(s32 i) {
    gViews.cur = i;
    gCurLayout = &gViews.layouts[i];
}

void func_8001B6A8(void) {
    D_8005B458 = 0;
    D_8005AD8C = 0;
    gGameState->unkC = 0;
    gGameState->frame = 0;
}

void func_8001B6C4(s32 x, s32 y, s32 w, s32 h) {
    Rect16 r;

    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    ClearImage(&r, 0, 0, 0);
}

s32 DrawSync(s32 mode);
DRAWENV* PutDrawEnv(DRAWENV* env);
DISPENV* PutDispEnv(DISPENV* env);
void EngineSnd_VSyncUpdate(void);
void Pad_Poll(void);
void LoadBar_Draw(void);
extern s32 D_8005B588; // 1 — a frame is ready for the first DrawOTag / 1 — є готовий кадр для першого DrawOTag
extern u32* P32 D_8005B59C;

// VSync handler: counts frames, swaps the buffers after drawing finishes
// Обробник VSync: рахує кадри, після завершення малювання перемикає буфери
void Frame_VSyncCb(void) {
    D_8005B46C++;
    gGameState->unkC += 5;
    gGameState->unk64++;
    if (!gDisp->unk4 && DrawSync(1) == 0) {
        PutDrawEnv(&gDisp->buf[gDisp->drawIdx].draw);
        PutDispEnv(&gDisp->buf[gDisp->dispIdx].disp);
        gDisp->drawIdx = 1 - gDisp->drawIdx;
        gDisp->dispIdx = 1 - gDisp->dispIdx;
        gDisp->unk4 = 1;
        if (D_8005B588 == 1) {
            D_8005B588 = 2;
            DrawOTag(D_8005B59C + 4);
        }
    }
    EngineSnd_VSyncUpdate();
    if (gGameState->unk64 & 1) {
        Pad_Poll();
    }
    if (gLoadBarMode != 0) {
        LoadBar_Draw();
    }
}

#ifdef PC_PORT
static double gLoadBarStart; // PortClock_Seconds at LoadBar_Init / PortClock_Seconds на момент LoadBar_Init
int gPortLoadScreenY = -1;   // VRAM y of the buffer with the track map (LoadScreen_Step), -1: none / y у VRAM буфера з картою траси (LoadScreen_Step), -1 — немає
static s32 gLoadBarBgSaved;  // the map under the bar is saved (LoadBar_Draw) / карту під смугою збережено (LoadBar_Draw)
static u16 gLoadTxt[140 * 20]; // pixels of LOADTXT.TIM (LoadBar_LoadText) / пікселі LOADTXT.TIM (LoadBar_LoadText)
static s32 gLoadTxtOk;         // gLoadTxt is loaded / gLoadTxt завантажено
#endif

void LoadBar_Finish(void) {
    s32 n;

    if (gLoadBarMode != 0) {
#ifdef PC_PORT
        {
            // Loading is instant on PC, so the loading screen (track map, bar) is kept for at least 2 s, as on the PS1
            // На ПК завантаження миттєве, тож екран завантаження (карта траси, смуга) лишається щонайменше 2 с,
            // як на PS1
            while (PortClock_Seconds() - gLoadBarStart < 2.0) {
                PORT_IDLE();
            }
        }
#endif
        gLoadBarFast = 1;
        n = gLoadBarMode == 1 ? 0x106 : 0x88;
        while (gLoadBarPos < gLoadBarBase + n - 1) {
            PORT_IDLE();
        }
    }
    gLoadBarFast = 0;
    gLoadBarMode = 0;
#ifdef PC_PORT
    gPortLoadScreenY = -1;
#endif
}

// Bar offset from the start, clamped to 0..w without branches (each access is a new volatile read)
// Відступ смуги від початку, обмежений 0..w без розгалужень (кожне звертання — нове читання volatile)
#define MAX0(x) ((x) + (((x) >> 31) & -(x)))
#define MIN0(x) (((x) >> 31) & (x))
#define BAR_D (gLoadBarPos - gLoadBarBase)
// In fast mode the position grows by 9 without wrapping to the start, so the length is clamped to w
// У швидкому режимі позиція росте на 9 без повернення на початок, тож довжину обмежено w
#define BAR_LEN(w) (MAX0(BAR_D) + MIN0((w) - BAR_D))

#ifdef PC_PORT
// The small "Loading" window of bar 2 (restart or quit from the pause menu). The PS1 copies the caption from the
// shown buffer, where LoadBar_LoadText put it. On the PC the last race frame is read back from OpenGL into VRAM
// later and covers the caption, so the window would never appear: the caption is put into the shown buffer from
// its own copy each time, the bar goes over it, and that buffer is shown.
// Маленьке віконце «Loading» смуги 2 (рестарт або вихід з меню паузи). PS1 копіює напис з показаного буфера, куди
// його поклала LoadBar_LoadText. На ПК останній кадр гонки зчитується з OpenGL у VRAM пізніше й затуляє напис, тож
// віконце так і не з'являлося: напис щоразу кладемо в показаний буфер з власної копії, поверх нього — смугу, і
// показуємо цей буфер.
static void LoadBar_ShowSmall(void) {
    DISPENV disp;
    Rect16 r;

    s32 k = Port_HudScale(); // a wide frame: the window is narrowed around its middle / широкий кадр: віконце звужуємо довкола його середини
    s32 w = (140 * k + 0x800) >> 12;
    s32 x = 192 - w / 2;

    GetDispEnv(&disp);
    r.x = disp.disp.x + x;
    r.y = disp.disp.y + 200;
    r.w = w;
    r.h = 20;
    if (w == 140) {
        LoadImage(&r, (u32*)gLoadTxt);
    } else {
        static u16 sNarrow[140 * 20];
        s32 i, j;
        for (j = 0; j < 20; j++) {
            for (i = 0; i < w; i++) {
                sNarrow[j * w + i] = gLoadTxt[j * 140 + i * 140 / w];
            }
        }
        LoadImage(&r, (u32*)sNarrow);
    }
    PsyX_BlendRectVRAM(disp.disp.x + 192 + (((124 - 192) * k) >> 12), disp.disp.y + 213, (BAR_LEN(136) * k) >> 12, 5,
                       200, 200, 200);
    PsyX_ShowScreen16(disp.disp.x, disp.disp.y, disp.disp.w, disp.disp.h);
}
#endif

// Draws the loading bar: every tenth frame (in fast mode — every frame) advances the position, restores the saved bar
// background from VRAM and draws over it a semi-transparent grey rectangle of length BAR_LEN
// Малює смугу завантаження: кожен десятий кадр (у швидкому режимі — щокадру) просуває позицію, повертає збережений фон
// смуги з VRAM і поверх нього малює напівпрозорий сірий прямокутник довжини BAR_LEN
void LoadBar_Draw(void) {
    PolyF4 prim;
    PolyF4* p;
    Rect16 r0;
    Rect16 r1;
    Rect16 a; // bar background / фон смуги
    Rect16 b; // fill / заповнення
    DISPENV disp;
    DRAWENV draw;

    if (gLoadBarMode == 1) {
        a.x = 61;
        a.y = 216;
        a.w = 262;
        a.h = 9;
        b.x = 61;
        b.y = 216;
        b.w = 262;
        b.h = 8;
    } else {
        a.x = 122;
        a.y = 200;
        a.w = 140;
        a.h = 20;
        b.x = 124;
        b.y = 213;
        b.w = 136;
        b.h = 5;
    }
    if (gLoadBarFast == 0 && gGameState->unk64 % 10 != 0) {
        return;
    }
    if (gLoadBarFast == 0 && gLoadBarPos >= gLoadBarBase + b.w) {
        gLoadBarPos = gLoadBarBase;
        D_8005B464 = (D_8005B464 + 1) & 3;
    } else {
        gLoadBarPos += 1 + (-gLoadBarFast & 8); // +9 in fast mode (gLoadBarFast — 0 or 1) / +9 у швидкому режимі (gLoadBarFast — 0 або 1)
    }
#ifdef PC_PORT
    if (gLoadBarMode == 2 && gLoadTxtOk) {
        LoadBar_ShowSmall(); // from its own copy, nothing goes into the draw buffer / з власної копії, у буфер малювання нічого не йде
        return;
    }
#endif
    GetDispEnv(&disp);
    GetDrawEnv(&draw);
    r0.x = a.x + draw.clip.x;
    r0.y = a.y + draw.clip.y - (a.h << 1); // the background copy that LoadBar_Init put 2·h higher / копія фону, яку LoadBar_Init поклала на 2·h вище
    r0.w = a.w;
    r0.h = a.h;
    r1.x = a.x + draw.clip.x;
    r1.y = a.y + draw.clip.y;
    r1.w = a.w;
    r1.h = a.h;
    MoveImage(&r0, r1.x, r1.y);
    p = &prim;
    setPolyF4(p);
    setRGB0(p, 200, 200, 200);
    setSemiTrans(p, 1);
    setXY4(p, b.x, b.y, b.x + BAR_LEN(b.w), b.y, b.x, b.y + b.h, b.x + BAR_LEN(b.w), b.y + b.h);
#ifdef PC_PORT
    if (gPortLoadScreenY >= 0) {
        // The track map of the loading screen (LoadScreen_Step): the bar is drawn in the map's buffer, over the piece
        // of the map saved on the first call, and that buffer is shown
        // Карта траси на екрані завантаження (LoadScreen_Step): смугу малюємо в буфері карти, поверх фрагмента карти,
        // збереженого під час першого виклику, і показуємо цей буфер
        static u16 sBarBg[262 * 20];
        Rect16 bg;
        bg.x = a.x;
        bg.y = a.y + gPortLoadScreenY;
        bg.w = a.w;
        bg.h = a.h;
        if (!gLoadBarBgSaved) {
            StoreImage(&bg, (u32*)sBarBg);
            gLoadBarBgSaved = 1;
        } else {
            LoadImage(&bg, (u32*)sBarBg);
        }
        PsyX_BlendRectVRAM(b.x, b.y + gPortLoadScreenY, BAR_LEN(b.w), b.h, 200, 200, 200);
        PsyX_ShowScreen16(0, gPortLoadScreenY, 0x180, 0xF0);
        return;
    }
    {
        // The PS1 shows VRAM as it is, so the bar drawn into the shown buffer is seen at once. The PC window only
        // changes with a new frame, and there is none while loading: the bar goes straight into VRAM and the shown
        // buffer is put on the screen from there.
        // PS1 показує VRAM як є, тож смугу, намальовану в показаний буфер, видно одразу. Вікно на ПК змінюється
        // лише з новим кадром, а під час завантаження його немає: смуга йде просто у VRAM, а показаний буфер
        // виводиться на екран звідти.
        PsyX_BlendRectVRAM(b.x + draw.ofs[0], b.y + draw.ofs[1], BAR_LEN(b.w), b.h, 200, 200, 200);
        MoveImage(&r1, a.x, a.y + disp.disp.y);
        PsyX_ShowScreen16(disp.disp.x, disp.disp.y, disp.disp.w, disp.disp.h);
    }
#else
    DrawPrim(p);
    MoveImage(&r1, a.x, a.y + disp.disp.y);
#endif
}

// Loads the «loading» caption into VRAM (two copies, one per frame buffer)
// Завантажує у VRAM напис «завантаження» (два примірники, по одному на буфер кадру)
void LoadBar_LoadText(void) {
    Rect16 r;
    TIM_IMAGE img;
    void* buf = NULL;

    if (Tim_LoadFile("DATA\\LOADTXT.TIM", &buf, &img) == 0) {
#ifdef PC_PORT
        memcpy(gLoadTxt, img.paddr, sizeof(gLoadTxt)); // for LoadBar_ShowSmall / для LoadBar_ShowSmall
        gLoadTxtOk = 1;
#else
        r.x = 122;
        r.y = 200;
        r.w = 140;
        r.h = 20;
        LoadImage(&r, img.paddr);
        r.y = 456;
        LoadImage(&r, img.paddr);
#endif
    }
    DrawSync(0);
    if (buf != NULL) {
        Mem_Free(buf);
    }
}

void LoadBar_LoadPreload(void) {
    Rect16 r;
    TIM_IMAGE img;
    void* buf = NULL;

    if (Tim_LoadFile("DATA\\PRELOAD.TIM", &buf, &img) == 0) {
        r.x = 160;
        r.y = 200;
        r.w = 66;
        r.h = 14;
        LoadImage(&r, img.paddr);
        r.y = 456;
        LoadImage(&r, img.paddr);
    }
    DrawSync(0);
    if (buf != NULL) {
        Mem_Free(buf);
    }
}


// Prepares the loading bar: copies its background into VRAM and sets the position (1 — a wide bar)
// Готує смугу завантаження: копіює її фон у VRAM і задає позицію (1 — широка смуга)
void LoadBar_Init(s32 mode) {
    DISPENV disp;
    DRAWENV draw;
    Rect16 r;

    GetDispEnv(&disp);
    GetDrawEnv(&draw);
    if (mode == 1) {
        gLoadBarPos = 61;
        gLoadBarBase = 61;
        r.x = 61;
        r.w = 262;
        r.h = 9;
        r.y = disp.disp.y + 216;
        MoveImage(&r, draw.clip.x + 61, draw.clip.y + 198);
    } else {
        gLoadBarPos = 124;
        gLoadBarBase = 124;
        r.x = 122;
        r.w = 140;
        r.h = 20;
        r.y = disp.disp.y + 200;
#ifdef PC_PORT
        // LoadBar_ShowSmall has its own copy of the caption; this one, 40 rows higher, would be seen as a second
        // window once the buffers swap
        // LoadBar_ShowSmall має власну копію напису; цю, на 40 рядків вище, після перемикання буферів було б видно
        // як друге віконце
        if (!gLoadTxtOk)
#endif
        MoveImage(&r, draw.clip.x + 122, draw.clip.y + 160);
    }
    D_8005B464 = 0;
#ifdef PC_PORT
    {
        gLoadBarStart = PortClock_Seconds();
        gLoadBarBgSaved = 0;
        // the first VSync during unloading may come seconds later: show the window at once
        // перший VSync під час вивантаження може прийти за кілька секунд: показуємо віконце одразу
        if (mode == 2 && gLoadTxtOk) {
            LoadBar_ShowSmall();
        }
    }
#endif
    gLoadBarMode = mode;
    gLoadBarFast = 0;
}

void func_8001BDB0(void) {
    EnterCriticalSection();
    VSync_Install();
    VSync_SetCb(Frame_VSyncCb);
    ExitCriticalSection();
}

void func_8001BDEC(void) {
    gDisp->primNext = (u8*)PHYS_ADDR(gDisp->unkF0);
}

extern Unk5B470 D_800D6CB8;

// Sets up two w×h frame buffers (one above the other in VRAM); on screen — from row y
// Налаштовує два буфери кадру w×h (один над одним у VRAM); на екрані — з рядка y
void Disp_SetupBuffers(s32 unused, s32 y, s32 w, s32 h) {
    s32 i;
    s32 vy;
    s32 one;
    DispBuf* b;
    DISPENV* d;

    DrawSync(0);
    VSync(0);
    gDisp = &D_800D6CB8;
    D_800D6CB8.w = w;
    D_800D6CB8.h = h;
    b = D_800D6CB8.buf;
    for (vy = 0, i = 0, one = 1; i < 2; i++, b++, vy += 256) {
        d = &b->disp;
        SetDefDrawEnv(&b->draw, 0, vy, gDisp->w, gDisp->h);
        SetDefDispEnv(d, 0, vy, gDisp->w, gDisp->h);
        b->draw.dtd = one;
        b->draw.dfe = 0;
        b->disp.screen.h = h;
        b->disp.screen.y = y;
        b->draw.isbg = 0;
        b->draw.r0 = 0;
        b->draw.g0 = 0;
        b->draw.b0 = 0;
    }
}

void Disp_SetBgColor(s32 isbg, u8 r, u8 g, u8 b) {
    DispBuf* d;
    s32 i;

    DrawSync(0);
    VSync(0);
    if (gDisp != NULL) {
        for (i = 0, d = gDisp->buf; i < 2; i++, d++) {
            d->draw.isbg = isbg;
            d->draw.r0 = r;
            d->draw.g0 = g;
            d->draw.b0 = b;
        }
    }
}

// Rereads Views.vi, keeping the current layout
// Перечитує Views.vi, зберігши поточну розкладку
void Views_Reload(void) {
    s32 cur = gViews.cur;

    Views_Load();
    Views_SetCur(cur);
    gCurLayout = &gViews.layouts[gViews.cur];
}

extern s16 D_8005AD84[]; // primitive buffer size (in 60-byte blocks) by the number of players / розмір буфера примітивів (у 60-байтових блоках) за кількістю гравців
void ResetGraph(s32);
void SetGraphDebug(s32);
void SetDispMask(s32);

// Initial display setup: the state of D_800D6CB8 as gDisp, graphics and 384×240 frame buffers, a primitive buffer of
// D_8005AD84[players - 1] blocks of 60 bytes (both gPrimFrameStart entries — from its start, the gPrimLast/gPrimEnd
// limit — the last block)
// Початкове налаштування відображення: стан D_800D6CB8 як gDisp, графіка й буфери кадру 384×240, буфер примітивів на
// D_8005AD84[гравців - 1] блоків по 60 байт (обидва записи gPrimFrameStart — з його початку, межа gPrimLast/gPrimEnd —
// останній блок)
void Disp_Init(void) {
    u8* p;

    gDisp = &D_800D6CB8;
    gDisp->unkF0 = 0;
    D_8005B46C = 0;
    ResetGraph(0);
    func_8001B6C4(0, 0, 0x400, 0x200);
    gDisp->dispIdx = 0;
    gDisp->drawIdx = 1;
    gDisp->unk7 = 0;
    gDisp->unk4 = 1;
    gDisp->primNext = (u8*)PHYS_ADDR(gDisp->unkF0);
    Disp_SetupBuffers(0, 0, 0x180, 0xF0);
    SetGraphDebug(0);
    gDisp->unk0 = 0;
    SetDispMask(1);
    func_8001BDEC();
    DrawSync(0);
#ifdef PC_PORT
    // the port's bigger buffer (Port_PrimBuffer) for the draw distance / більший буфер порту (Port_PrimBuffer) для
    // дальності промальовування
    {
        unsigned n;

        p = Port_PrimBuffer(&n);
        if (p == NULL) {
            n = D_8005AD84[gGameState->numPlayers - 1];
            p = Mem_Alloc(n * 60, 0);
        }
        gDisp->unkF0 = (u32)p;
        p += n * 60 - 60;
    }
#else
    p = Mem_Alloc(D_8005AD84[gGameState->numPlayers - 1] * 60, 0);
    gDisp->unkF0 = (u32)p;
    p += D_8005AD84[gGameState->numPlayers - 1] * 60 - 60;
#endif
    gPrimLast = (u8*)PHYS_ADDR((u32)p);
    gPrimFrameStart[0] = (u8*)PHYS_ADDR(gDisp->unkF0);
    gDisp->primNext = gPrimFrameStart[1] = (u8*)PHYS_ADDR(gDisp->unkF0);
    gPrimEnd = gPrimLast;
}

void func_8001C178(void) {
    if (gDisp->unkF0 != 0) {
#ifdef PC_PORT
        unsigned n;

        if ((void*)gDisp->unkF0 != Port_PrimBuffer(&n)) { // the port's buffer is not from the heap / буфер порту не з купи
            Mem_Free((void*)gDisp->unkF0);
        }
#else
        Mem_Free((void*)gDisp->unkF0);
#endif
    }
}

// Allocates the ordering tables: 2 for one player, 4 for two
// Виділяє таблиці впорядкування: 2 для одного гравця, 4 для двох
void Ot_Alloc(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        D_800D75C0[i] = 0;
        D_800D75D0[i].unk0 = 0;
    }
    if (gGameState->numPlayers == 1) {
        gDisp->unkF4 = 2;
    } else {
        gDisp->unkF4 = 4;
    }
    for (i = 0; i < gDisp->unkF4; i++) {
        gDisp->unkF8[i] = Mem_Alloc(0x1450, 0);
    }
    gDisp->ot = gDisp->unkF8[0];
    D_8005AE00 = 0;
    ClearOTagR(gDisp->ot, 0x514);
}

void func_8001C298(void) {
    s32 i;

    for (i = 0; i < gDisp->unkF4; i++) {
        if (gDisp->unkF8[i] != NULL) {
            Mem_Free(gDisp->unkF8[i]);
        }
    }
}

// DR_AREA primitive (drawing area x, y, w, h) into table ot
// Примітив DR_AREA (область малювання x, y, w, h) у таблицю ot
void Prim_AddDrArea(s32 x, s32 y, s32 w, s32 h, s32 unused4, s32 unused5, u32* ot) {
    Rect16 r;
    u32* p;

    if (gDisp->primNext + 0xC >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0xC);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext += 0xC;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    SetDrawArea(p, &r);
    ((PTag*)p)->addr = ((PTag*)ot)->addr;
    ((PTag*)ot)->addr = (u32)p;
}

void Frame_ClearFlip(void) {
    gDisp->unk4 = 0;
}

void Frame_WaitFlip(void) {
    while (gDisp->unk4 == 0) {
        PORT_IDLE();
    }
}

// Once per frame: counts how many frames have passed since the previous call
// Раз на кадр: рахує, скільки кадрів минуло від попереднього виклику
void Frame_Tick(void) {
    s32 t = gGameState->unkC;

    if (++D_8005AD8C == 60) {
        D_8005AD8C = 0;
        gGameState->unk64 = 0;
    }
    gGameState->unk20 = (u8)(gGameState->mode - 3) < 2 ? 0 : t - D_8005B458;
    D_8005B458 = t;
}

s32 Views_GetCur(void) {
    return gViews.cur;
}

void Pad_SetLayout(PadCtl* p, s32 i) {
    p->layout = gPadLayouts[i];
    p->layoutId = i + 1;
}


void Pad_Init(void) {
    s32 i;
    s32 v;

    Mem_Set32(gPads, 0, sizeof(PadCtl));
    Pad_SetLayout(&gPads[0], 0);
    v = 30;
    for (i = PADK_NUM - 1; i >= 0; i--) {
        gPads[0].ent[i].since = v;
    }
    for (i = 1; i < 4; i++) {
        Mem_Copy32(&gPads[i], &gPads[0], sizeof(PadCtl));
    }
    EnterCriticalSection();
    Mem_Copy32(gPadsLive, gPads, sizeof(gPads));
    ExitCriticalSection();
}

void func_8001C590(void) {
    s32 i;

    PadInitDirect((u8*)D_800D70E0, (u8*)D_800D70E0 + 0x24);
    for (i = 3; i >= 0; i--) {
        D_800D7428[i].unk0 = i;
    }
    D_800D7428[1].unk8 = 1;
    D_800D7428[0].unk8 = 1;
    PadStartCom();
    Pad_Init();
}

#ifdef NON_MATCHING
// 91 structural mismatches (2026-10-29): GCC builds the pointers in the button loop differently; gGameState->monkey[i -
// 2] — the flag of controllers 2 and 3
// 91 структурна розбіжність (2026-10-29): GCC інакше будує вказівники в циклі кнопок; gGameState->monkey[i - 2] —
// прапорець контролерів 2 і 3
extern s32 D_8005B478;
extern u32 gPadKeyMasks[PADK_NUM]; // button masks (the 16th — 0x400, R3, not polled) / маски кнопок (16-та — 0x400, R3, не опитується)
void Pad_UpdateVibration(s32 i, s32 b);

// Polls the controllers: moves the responses from D_800D70E0 (via multitap — 8 bytes each from offset 2)
// into gPadsLive, switches the layout when the type changes, counts presses and repeats of 15 buttons
// (for analog — also 4 extreme axis positions)
// Checked against asm 2026-12-14: the logic matches.
// Опитує контролери: переносить відповіді з D_800D70E0 (через мультитап — по 8 байтів із зсуву 2)
// у gPadsLive, міняє розкладку, коли змінюється тип, рахує натискання й повтори 15 кнопок
// (для аналогового — ще 4 крайні положення осей)
// Звірено з asm 2026-12-14: логіка збігається.
void Pad_Poll(void) {
    PadCtl* p = gPadsLive;
    s32 tap;
    s32 n;
    s32 i;
    s32 j;
    u8* raw;
    u8 buf[8];
    u32 mask[PADK_NUM];
    s32 cnt;
    s32 t;
    s32 old;

    D_8005B478 = 0;
    tap = (D_800D70E0[1] >> 4) == 8;
    n = gGameState->numPads;
    if (!tap && n >= 3) {
        n = 2;
        if (D_8005B220 == 0) {
            D_8005B478 = 1;
        }
    }
    for (i = 0; i < n; i++, p++) {
        p->analog = 0;
        p->time = gGameState->unkC;
        if (tap) {
            for (j = 0; j < 8; j++) {
                buf[j] = D_800D70E0[2 + i * 8 + j];
            }
            raw = buf;
        } else {
            raw = &D_800D70E0[i * 0x24];
        }
        p->buttons = ~*(u32*)raw;
        if ((p->buttons & 0xFF) == 0) {
            if (D_8005B220 == 0 && (i < 2 || gGameState->monkey[i - 2] == 1)) {
                D_8005B478 = 1;
            }
            p->noPad = 1;
            p->buttons = 0;
        } else {
            p->noPad = 0;
            t = (~p->buttons & 0xFF00) >> 8;
            old = p->type;
            p->type = t;
            if (old != t) {
                switch (t) {
                    case 0x73:
                        if (p->layoutId == 1 || p->layoutId == 2) {
                            Pad_SetLayout(p, 3);
                        } else {
                            Pad_SetLayout(p, 4);
                        }
                        break;
                    case 0x41:
                        if (p->layoutId == 4 || p->layoutId == 1) {
                            Pad_SetLayout(p, 0);
                        } else {
                            Pad_SetLayout(p, 2);
                        }
                        break;
                }
            }
            switch (p->type) {
                case 0x41:
                    break;
                case 0x73:
                    p->analog = 1;
                    break;
                default:
                    p->type = 0;
                    break;
            }
            p->axis[0] = raw[7];
            p->axis[1] = raw[5];
            p->axis[2] = raw[6];
            p->buttons = (p->buttons >> 24) | ((p->buttons >> 8) & 0xFF00);
        }
        for (j = 0; j < PADK_NUM_BUTTONS; j++) {
            mask[j] = p->buttons & gPadKeyMasks[j];
        }
        if (p->analog) {
            mask[PADK_AX1_MIN] = p->axis[1] == 0;
            mask[PADK_AX1_MAX] = p->axis[1] == 0xFF;
            mask[PADK_AX0_MIN] = p->axis[0] == 0;
            mask[PADK_AX0_MAX] = p->axis[0] == 0xFF;
            cnt = PADK_NUM;
        } else {
            cnt = PADK_NUM_BUTTONS;
        }
        for (j = 0; j < cnt; j++) {
            if (mask[j]) {
                if (p->ent[j].timer <= 0) {
                    p->ent[j].timer = p->time;
                    if (p->ent[j].since < 11) {
                        p->ent[j].pressed = 2;
                    } else {
                        p->ent[j].pressed = 1;
                    }
                    p->ent[j].since = 0;
                    p->ent[j].held = 0;
                    p->ent[j].firstRep = 1;
                } else {
                    if (p->ent[j].firstRep >= 0) {
                        if ((p->ent[j].firstRep != 0 && p->ent[j].held >= 31)
                            || (p->ent[j].firstRep == 0 && p->ent[j].held >= 3)) {
                            p->ent[j].firstRep = 0;
                            p->ent[j].pressed = -1;
                            p->ent[j].held = 0;
                        }
                    }
                    p->ent[j].held++;
                }
            } else {
                p->ent[j].firstRep = 0;
                if (p->ent[j].timer > 0) {
                    p->ent[j].timer -= p->time;
                }
            }
            if (p->ent[j].since < 31) {
                p->ent[j].since++;
            }
        }
        Pad_UpdateVibration(i, tap);
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/views", Pad_Poll);
#endif


// Sensitivity curve of the analog stick: x (0..255, centre 0x7F) → -0x10000..0x10000 by
// the piecewise-linear table tbl[6] (the last element is read when tbl == end)
// Крива чутливості аналогового джойстика: x (0..255, центр 0x7F) → -0x10000..0x10000 за
// кусково-лінійною таблицею tbl[6] (останній елемент читається, коли tbl == end)
s32 Pad_AnalogCurve(s32 x, u16* tbl) {
    s32 d = x - 0x7F;
    s32 ad = d;
    s32 v;
    s32 step;
    u16* end;
    s32 diff;
    s32 base;

    if (d < 0) {
        ad = 1 - d;
    }
    if (gEnvTuning.start < ad) {
        step = gEnvTuning.step;
        v = gEnvTuning.start + step;
        end = tbl + 4;
        while (v < ad && tbl < end) {
            v += step;
            tbl++;
        }
        diff = tbl[1] - tbl[0];
        base = tbl[0];
        if (tbl < end) {
            v = base + (ad - (v - step)) * diff / step;
        } else {
            {
                s32 t = v - 0x80;
                step -= t;
            }
            if (ad < 0x80) {
                s32 u = ad - 0x80;

                v = base + (u + step) * diff / step;
            } else {
                v = 0x10000;
            }
        }
        x = v;
        if (d < 0) {
            x = -x;
        }
        return x;
    }
    return 0;
}

#ifdef NON_MATCHING
typedef struct {
    /* 0x0 */ s32 x;
    /* 0x4 */ s32 y;
} Unk540;

extern s32 D_800D6DD0[4]; // frames without throttle (idle vibration) / кадрів без газу (вібрація холостого ходу)
extern Unk540 D_800CE540[4]; // player's analog axes (Pad_AnalogCurve) / аналогові осі гравця (Pad_AnalogCurve)
extern s32 D_8005AF50;
extern s32 D_8005AD90;
extern s32 D_8005B478;
extern s32 D_8005AD18[];
extern u16 D_800541D4[][4];
s32 func_800C2218(PadCtl* p, Racer* r, s32 k);
void func_800C2348(PadCtl* p, Racer* r);
void Anim_StepEvents(PadCtl* p, Racer* r);
void func_8008A998(u8* r, u32 k);

// Whether button k (mapped through p->layout) is held; in layout 2, while it is held, Down forces 0 and Up forces 1
// Чи утримується кнопка k (за розкладкою p->layout); у розкладці 2, поки її утримують, Down дає 0, а Up — 1
static inline s32 Pad_Held(PadCtl* p, s32 k) {
    if (p->layoutId == 2 && p->ent[p->layout[k]].timer > 0) {
        if (p->ent[PADK_DOWN].timer > 0) {
            return 0;
        }
        if (p->ent[PADK_UP].timer > 0) {
            return 1;
        }
    }
    return p->ent[p->layout[k]].timer > 0;
}

// Once per frame: takes the controller state, switches the game mode (pause, quit) and converts
// each player's buttons into the racer flags (unk230), the model flags (unk228) and vibration
// Checked against asm 2026-12-14: the logic matches.
// Раз на кадр: забирає стан контролерів, перемикає режим гри (пауза, вихід) і переводить
// кнопки кожного гравця в прапорці гонщика (unk230), моделі (unk228) і вібрацію
// Звірено з asm 2026-12-14: логіка збігається.
#ifdef PC_PORT
u8 gPortAnalogSteer[4]; // port.h
static u8 sPortNitro[4]; // MODERN: a nitro asked for, bit 4 not yet taken / MODERN: нітро запитано, біт 4 ще не забрано
#endif
void Pad_Frame(void) {
    PadCtl* p;
    Racer* r;
    Racer* m;
    Player* pl;
    PadKey* e;
    s32 changed;
    s32 n;
    s32 i;
    s32 j;
    s32 t;
    u32 on;
    u32 set;
    u32 clr;
    u32 b;
    u32 hb;
    u32 bits;
    s32 a;
    s32 c;
    s32 w;
    s32 spd; // |unk2A4| / unk22C->unkCC (16.16)
    s32 lvl; // vibration strength / сила вібрації
    s32 slow;
    s32 k;
    u16 id;

    EnterCriticalSection();
#ifdef PC_PORT
    for (i = 0; i < 4; i++) {
        gPortAnalogSteer[i] = 0; // set again below for a race / нижче ставиться знову для гонки
    }
#endif
    Mem_Copy32(gPads, gPadsLive, sizeof(gPads));
    n = gGameState->numPads;
    for (i = 0; i < n; i++) {
        for (j = 0; j < 19; j++) {
            e = &gPadsLive[i].ent[j];
            t = e->timer;
            e->pressed = 0;
            if (t < 0) {
                t = 0;
            }
            e->timer = t;
        }
    }
#ifdef PC_PORT
    // MODERN (port/src/input_pc.c) sends the buttons of the default digital layout, row 0, whichever the player
    // chose in the game's options; gPads is a copy made each frame, so the choice itself stays in gPadsLive
    // MODERN (port/src/input_pc.c) надсилає кнопки типової цифрової розкладки, рядка 0, хоч би яку гравець вибрав
    // у налаштуваннях гри; gPads — копія, зроблена на кожному кадрі, тож сам вибір лишається в gPadsLive
    if (Port_ControlsGet() == CONTROLS_MODERN) {
        for (i = 0; i < n; i++) {
            if (gPads[i].layoutId <= 3 && PsyX_Pad_GetController(i) != NULL) { // a pad, not the keyboard / пад, не клавіатура
                Pad_SetLayout(&gPads[i], 0);
            }
        }
    }
#endif
    if (gGameState->mode == 2) {
        ExitCriticalSection();
        return;
    }
    if (gGameState->mode == 1 && D_8005B478 != 0) {
        gGameState->mode = 3;
        changed = 1;
    } else {
        changed = 0;
        for (i = 0; i < gGameState->numPads; i++) {
            p = &gPads[i];
            if (p->ent[p->layout[1]].pressed != 0) {
                // mode == 1 && unk3 == 0 as one word (the original reads a word; for the port — via the fields)
                // mode == 1 && unk3 == 0 одним словом (оригінал читає word; для порту — через поля)
                if ((*(u32*)gGameState & 0xFF0000FF) == 1) {
                    gGameState->mode = 3;
                    changed = 1;
                    D_8005AD90 = i;
                } else if (gGameState->mode == 6) {
                    D_8005AF50 = 1;
                }
            }
        }
    }
    if (gGameState->unk3 != 0) {
        gGameState->mode = 1;
        changed = 1;
    }
    if (gGameState->mode == 1) {
        if (changed) {
            if (gGameState->unk2 != 0) {
                gGameState->dt = 15;
                gGameState->dtRaw = 15;
            } else {
                gGameState->dt = 0;
                gGameState->dtRaw = 0;
            }
        } else {
            gGameState->dtRaw = gGameState->unkC - gGameState->unk14;
        }
    } else {
        gGameState->dt = 0;
        gGameState->dtRaw = 0;
    }
    gGameState->unk14 = gGameState->unkC;
    if (D_8005B220 != 0) {
        if (gPads[0].buttons != 0 || gPads[1].buttons != 0 || gPads[2].buttons != 0 ||
            gPads[3].buttons != 0) {
            gGameState->mode = 2;
        }
        return;
    }
    ExitCriticalSection();
    if (changed) {
        Sfx_Pause(gGameState->mode == 3);
    }
    n = gGameState->numPads;
    if ((D_800D70E0[1] >> 4) != 8 && n > 2) {
        n = 2;
    }
    for (i = 0; i < n; i++) {
        p = &gPads[i];
        switch (i) {
        case 0:
            pl = &gPlayers[0];
            r = gPlayer1Racer;
            on = !(gPlayer1Racer->unk230 & 0x8000000);
            break;
        case 1:
            if (gPlayer2Racer != NULL) {
                r = gPlayer2Racer;
                pl = &gPlayers[1];
                on = !(gPlayer2Racer->unk230 & 0x8000000);
            } else {
                pl = NULL;
                on = !(gPlayer1Racer->unk230 & 0x8000000);
                r = gPlayer1Racer->unk358;
            }
            break;
        case 2:
            pl = NULL;
            r = gPlayer1Racer->unk358;
            on = 0;
            if (!(gPlayer1Racer->unk230 & 0x8000000)) {
                on = gGameState->monkey[0] == 1;
            }
            break;
        default:
            pl = NULL;
            r = gPlayer2Racer->unk358;
            on = 0;
            if (!(gPlayer2Racer->unk230 & 0x8000000)) {
                on = gGameState->monkey[1] == 1;
            }
            break;
        }
#ifdef PC_PORT
        gPortAnalogSteer[i] = 0;
#endif
        if ((gGameState->mode == 1) & on) {
            if (p->analog) {
                D_800CE540[i].x = Pad_AnalogCurve(p->axis[1], gEnvTuning.curveX);
                D_800CE540[i].y = Pad_AnalogCurve(p->axis[2], gEnvTuning.curveY);
            }
#ifdef PC_PORT
            // MODERN (port/src/input_pc.c): the left stick steers and the triggers drive as an analog pad's do (y — the
            // steering, Ai_Steer; x — the throttle and the brake, Racers_UpdatePhysics); the buttons stay digital
            // MODERN (port/src/input_pc.c): лівий стик кермує, а курки дають газ, як в аналогового пада (y — кермо,
            // Ai_Steer; x — газ і гальмо, Racers_UpdatePhysics); кнопки лишаються цифровими
            else {
                int steer, pedal;
                if (Port_PadAnalog(i, &steer, &pedal)) {
                    gPortAnalogSteer[i] = 1;
                    D_800CE540[i].x = Pad_AnalogCurve(pedal, gEnvTuning.curveX);
                    D_800CE540[i].y = Pad_AnalogCurve(steer, gEnvTuning.curveY);
                }
            }
#endif
            m = r->model;
            if (m->unk140 != 0) {
                if (m->u25C.animClass < 2) {
                    clr = 0;
                    set = 0;
                    if (p->analog) {
                        set = p->ent[PADK_AX1_MIN].pressed > 0;
                        if (p->ent[PADK_AX1_MAX].pressed > 0) {
                            set |= 0x20;
                        }
                        if (p->ent[PADK_AX0_MAX].pressed > 1) {
                            set |= 4;
                        }
                        c = 0;
                        if (p->ent[PADK_AX1_MIN].pressed > 1) {
                            c = 1;
                            if (r->nitros > 0) {
                                set |= 0xC;
                            } else {
                                c = 0;
                            }
                        }
                        if (p->ent[PADK_AX1_MAX].pressed > 1 && p->ent[PADK_AX0_MAX].timer > 0) {
                            set |= 0x400;
                        }
                    } else {
                        k = p->ent[p->layout[3]].timer > 0;
                        hb = (r->unk230 >> 1) & 1;
                        if (hb == 0) {
                            set = -k & 3;
                        }
                        clr = ~-k & 2;
                        k = p->ent[p->layout[4]].timer > 0;
                        hb = (r->unk230 >> 6) & 1;
                        if (hb == 0) {
                            set |= -k & 0x60;
                        }
                        if (!k) {
                            clr |= 0x40;
                        }
                        a = Pad_Held(p, 5);
                        hb = (r->unk230 >> 8) & 1;
                        bits = 0;
                        if (hb == 0) {
                            bits = -a & 0x180;
                        }
                        if (!a) {
                            set |= bits + hb * 0x80;
                        } else {
                            set |= bits;
                        }
                        b = Pad_Held(p, 6);
                        hb = (r->unk230 >> 9) & 1;
                        bits = 0;
                        clr |= ~-a & 0x100;
                        if (hb == 0) {
                            bits = -b & 0x280;
                        }
                        if (!b) {
                            set |= bits + hb * 0x80;
                        } else {
                            set |= bits;
                        }
                        clr |= ~-b & 0x200;
                        if (p->ent[p->layout[3]].pressed > 1) {
                            set |= 4;
                        }
                        c = p->ent[p->layout[7]].timer > 0;
                        if (c && p->ent[p->layout[4]].pressed > 1) {
                            set |= 0x400;
                        }
#ifdef PC_PORT
                        // MODERN controls (port/src/input_pc.c): L3, the pad's A, with the throttle held starts the
                        // nitro as Down with a second throttle press does (bit 4). Bit 8, Down's, stays while A is
                        // held and until the race code has taken bit 4, or a late bit 4 alone would be a wheelie
                        // Керування MODERN (port/src/input_pc.c): L3, тобто A на паді, за утримуваного газу вмикає
                        // нітро, як Down із другим натисканням газу (біт 4). Біт 8 від Down тримається, поки A
                        // утримується і поки код гонки не забрав біт 4, інакше пізній біт 4 сам дав би віллі
                        if (Port_ControlsGet() == CONTROLS_MODERN) {
                            if (!(r->unk230 & 4)) {
                                sPortNitro[i] = 0;
                            }
                            if (p->ent[PADK_L3].pressed > 0 && r->nitros > 0 && p->ent[p->layout[3]].timer > 0) {
                                set |= 4;
                                sPortNitro[i] = 1;
                            }
                            if (sPortNitro[i] || p->ent[PADK_L3].timer > 0) {
                                c = 1;
                            }
                        }
                        // MODERN's analog control (gPortAnalogSteer): as with an analog pad, the race code keeps the
                        // held throttle and brake (2, 0x40, Racers_UpdatePhysics) and the direction (0x80, 0x100,
                        // 0x200, Ai_Steer); here only the presses (1, 0x20)
                        // Аналогове керування MODERN (gPortAnalogSteer): як з аналоговим падом, утримувані газ і
                        // гальмо (2, 0x40, Racers_UpdatePhysics) та напрямок (0x80, 0x100, 0x200, Ai_Steer) веде код
                        // гонки; тут лише натискання (1, 0x20)
                        if (gPortAnalogSteer[i]) {
                            set &= ~0x3E3;
                            clr &= ~0x342;
                            if (p->ent[p->layout[3]].pressed > 0) {
                                set |= 1;
                            }
                            if (p->ent[p->layout[4]].pressed > 0) {
                                set |= 0x20;
                            }
                        }
#endif
                    }
                    if (!c) {
                        clr |= 8;
                    }
                    r->unk230 = (c << 3) | (r->unk230 & ~clr) | set;
                    if ((r->hits + r->numHits - 1)->type != 0x10) {
                        func_800C2348(p, r);
                    } else {
                        Anim_StepEvents(p, r);
                    }
                    if (r->model->anim != 0 && !(r->unk43C->unk0 & 0x40)) {
                        if (r->listNext == 0) {
                            id = r->unk358->unkAC;
                        } else {
                            id = r->unkAC;
                        }
                        D_8005AD18[id] |= func_800C2218(p, r, -1);
                    }
                    j = 0;
                    if (gGameState->numPlayers > 1) {
                        j = i != 0;
                    }
                    if ((gGameState->raceMode & 1) && gGameState->unk48[j] > 0x11 && p->ent[PADK_DOWN].timer > 0 &&
                        p->ent[PADK_TRIANGLE].pressed != 0) {
                        Sfx_PlayWorld(0, 0, 0x6B, 0);
                        func_80018260();
                        if (r->model->anim != 0 && !(r->unk43C->unk0 & 0x40)) {
                            if (r->listNext == 0) {
                                id = r->unk358->unkAC;
                            } else {
                                id = r->unkAC;
                            }
                            D_8005AD18[id] |= func_800C2218(p, r, 1);
                        }
                    }
                    if (p->ent[p->layout[8]].pressed > 0) {
                        Sfx_PlayVoice(r->unkAC, 0);
                    }
                    if (p->ent[p->layout[8]].timer > 0) {
                        r->model->unk228 |= 0x800000;
                    } else {
                        r->model->unk228 &= ~0x800000;
                    }
                } else if (r->unk43C->unk28 == 0) {
                    if (D_800541D4[m->anim][1] == 8) {
                        clr = ((p->ent[PADK_UP].timer > 0) | (p->ent[PADK_CROSS].timer > 0)) << 8;
                        if (p->ent[PADK_LEFT].timer > 0) {
                            clr |= 0x200;
                        }
                        set = ((p->ent[PADK_DOWN].timer > 0) | (p->ent[PADK_SQUARE].timer > 0)) << 7;
                        if (p->ent[PADK_RIGHT].timer > 0) {
                            set |= 0x400;
                        }
                        clr |= set;
                        w = 0;
                        if (clr != 0 || (p->analog && (D_800CE540[i].x != 0 || D_800CE540[i].y != 0))) {
                            w = 1;
                        }
#ifdef PC_PORT
                        if (gPortAnalogSteer[i] && (D_800CE540[i].x != 0 || D_800CE540[i].y != 0)) { // as for the analog pad / як для аналогового пада
                            w = 1;
                        }
#endif
                        if (p->ent[PADK_TRIANGLE].timer <= 0) {
                            m->unk228 &= ~0x1000;
                        }
                    } else {
                        clr = 0;
                        w = 0;
                    }
                    if (p->ent[PADK_TRIANGLE].pressed > 0) {
                        clr |= 0x1000;
                        gPadsLive[i].ent[PADK_TRIANGLE].firstRep = -1;
                        gPadsLive[i].ent[PADK_TRIANGLE].pressed = 1;
                    }
                    m->unk228 = (m->unk228 & ~0xF80) | clr | (-w & 0x1000800);
                }
                if (pl != NULL) {
                    if (p->ent[p->layout[0]].pressed != 0 && pl->unk304 == 0) {
                        Sfx_PlayWorld(0, 0, 0x6B, 0);
                        func_8008A998((u8*)pl, (pl->unk21C + 1) & 3);
                    }
                    if (p->ent[p->layout[2]].timer > 0) {
                        if ((u32)pl->unk21C < 4 && !(pl->flags & 1)) {
                            pl->flags |= 7;
                        }
                    } else if (pl->flags & 1) {
                        pl->flags = (pl->flags & ~1) | 6;
                    }
                }
            }
            if (D_8005B220 == 0) {
                if (D_800D7428[i].until[1] != 0) {
                    goto idle;
                }
                slow = r->speed <= 0x23C35;
                spd = 0;
                if (r->u260.bike.unk2A4 != 0) {
                    t = ABS(r->u260.bike.unk2A4);
                    spd = FIX_DIV_SIGNED(t, r->unk22C->unkCC);
                }
                if (r->u260.bike.unk2BC > 0x11FFF) {
                    if (spd < 0x8000) {
                        spd = 0x8000;
                    }
                }
                if (r->unk140 != 0 && r->model->u25C.animClass < 2) {
                    if (spd == 0 && (!(r->u184.flags & 1) || slow) && (r->state > 8 || !slow)) {
                        goto off;
                    }
                    if (spd != 0) {
                        lvl = spd * 0x91 / 0x10000 + 0x6E;
                        D_800D6DD0[i] = 0;
                    } else {
                        lvl = 0;
                        if (slow) {
                            lvl = 50;
                            if (++D_800D6DD0[i] > 600) {
                                lvl = 0;
                            }
                        }
                    }
                    if (r->u184.flags & 1) {
                        t = Fix_Mul64(r->speed, 0x78000) >> 16;
                        if (t > 0x96) {
                            t = 0x96;
                        }
                        D_800D6DD0[i] = 0;
                        lvl = t < lvl ? lvl : t;
                    }
                    Pad_SetVibrationB(i, -1, lvl);
                } else {
                off:
                    Pad_SetVibrationB(i, -1, 0);
                    D_800D6DD0[i] = 0;
                }
            }
        } else {
            Pad_SetVibrationB(i, -1, 0);
            Pad_SetVibrationA(i, -1, 0);
        idle:
            D_800D6DD0[i] = 0;
        }
    }
}
#else
INCLUDE_ASM("asm/nonmatchings/views", Pad_Frame);
#endif


s32 D_8005AD90; // current input device / поточний пристрій вводу
extern s16* P32 D_8005B558; // menu: [0] — item count, [1] — current item / меню: [0] — кількість пунктів, [1] — поточний

s32 D_8005B478; // Start is blocked in the menu (a controller is missing) / Start у меню заблоковано (бракує контролера)

// Like Pad_MenuInput, but items are scrolled with Up/Down, and Start works only when D_8005B478 == 0
// Як Pad_MenuInput, але пункти гортають Up/Down, а Start діє, лише якщо D_8005B478 == 0
s32 Pad_MenuInputVert(void) {
    s32 r = 2;
    PadCtl* p = &gPads[D_8005AD90];

    if (p->ent[PADK_START].pressed > 0 && D_8005B478 == 0) {
        r = 7;
    } else if (p->ent[PADK_UP].pressed) {
        if (--D_8005B558[1] < 0) {
            D_8005B558[1] = D_8005B558[0] - 1;
        }
        r = 5;
    } else if (p->ent[PADK_DOWN].pressed) {
        if (++D_8005B558[1] >= D_8005B558[0]) {
            D_8005B558[1] = 0;
        }
        r = 5;
    } else if (p->ent[PADK_CROSS].pressed > 0) {
        r = 4;
    } else if (p->ent[PADK_TRIANGLE].pressed > 0) {
        r = 6;
    }
    return r;
}

// Button handling in the menu: 7 — Start, 5 — previous/next item via Left/Right (wrapping), 4 — ×, 6 — △, 2 — nothing
// Обробка кнопок у меню: 7 — Start, 5 — пункт назад/вперед через Left/Right (по колу), 4 — ×, 6 — △, 2 — нічого
s32 Pad_MenuInput(void) {
    s32 r = 2;
    PadCtl* p = &gPads[D_8005AD90];

    if (p->ent[PADK_START].pressed > 0) {
        r = 7;
    } else if (p->ent[PADK_LEFT].pressed) {
        if (--D_8005B558[1] < 0) {
            D_8005B558[1] = D_8005B558[0] - 1;
        }
        r = 5;
    } else if (p->ent[PADK_RIGHT].pressed) {
        if (++D_8005B558[1] >= D_8005B558[0]) {
            D_8005B558[1] = 0;
        }
        r = 5;
    } else if (p->ent[PADK_CROSS].pressed > 0) {
        r = 4;
    } else if (p->ent[PADK_TRIANGLE].pressed > 0) {
        r = 6;
    }
    return r;
}

void Pad_SetVibrationA(s32 i, s32 t, s32 arg2) {
    Unk7428* e = &D_800D7428[i];

    if (e->unk8 != 0 && t >= 0) {
        e->act[0] = 1;
        if (t == -1) {
            e->until[0] = 0;
        } else {
            e->until[0] = gGameState->unkC + t;
        }
    } else {
        e->act[0] = 0;
        e->until[0] = 0;
    }
}

void Pad_SetVibrationB(s32 i, s32 t, s32 flag) {
    Unk7428* e = &D_800D7428[i];

    if (e->unk8 != 0 && flag != 0) {
        e->act[1] = flag;
        if (t == -1) {
            e->until[1] = 0;
        } else {
            e->until[1] = gGameState->unkC + t;
        }
    } else {
        e->act[1] = 0;
        e->until[1] = 0;
    }
}

void Pad_SetVibration(s32 i, s32 t1, s32 t2, s32 flag) {
    Pad_SetVibrationA(i, t1, 1);
    Pad_SetVibrationB(i, t2, flag);
}

u8 D_8005AD94[8]; // vibration motor layout (PadSetActAlign); the definition itself, not extern — with extern the EXE does not match (ld warns about alignment 4 versus 8, this is harmless) / розкладка моторів вібрації (PadSetActAlign); саме визначення, не extern — з extern EXE не збігається (ld попереджає про вирівнювання 4 проти 8, це нешкідливо)

// Updates the vibration of controller i (for i == 1 first sets port 1 or 16 by b): turns off the motors whose time has
// expired; depending on the port state (PadGetState) resets or sets up the motors (state 6 — layout D_8005AD94); for
// an already set-up controller, if PadInfoMode returns 0, sets the first motor to 0x40 and the second to 1 while the
// first motor's time is still running, otherwise to 0
// Оновлює вібрацію контролера i (для i == 1 спершу ставить порт 1 або 16 за b): вимикає мотори, час яких минув; за
// станом порту (PadGetState) скидає або налаштовує мотори (стан 6 — розкладка D_8005AD94); для вже налаштованого
// контролера, якщо PadInfoMode повертає 0, ставить першому мотору 0x40, а другому — 1, поки час першого не минув,
// інакше 0
void Pad_UpdateVibration(s32 i, s32 b) {
    Unk7428* e;
    s32 port;
    s32 st;
    s32 k;

    if (i == 1) {
        if (b == 0) {
            D_800D7428[1].unk0 = 16;
        } else {
            D_800D7428[1].unk0 = i;
        }
    }
    e = &D_800D7428[i];
    port = e->unk0;
    for (k = 0; k < 2; k++) {
        if (e->until[k] != 0 && e->until[k] < gGameState->unkC) {
            e->act[k] = 0;
            e->until[k] = 0;
        }
    }
    st = PadGetState(port);
    if (st == PadStateDiscon) {
        e->unk4 = 0;
        return;
    }
    if (st == PadStateFindPad) {
        e->unk4 = 0;
        for (k = 0; k < 2; k++) {
            e->act[k] = 0;
        }
        for (k = 0; k < 2; k++) {
            e->until[k] = 0;
        }
    }
    if (e->unk4 == 0) {
        PadSetAct(port, e->act, 2);
        if (st == PadStateFindCTP1) {
            e->unk4 = st;
        } else if (st == PadStateStable) {
            if (PadSetActAlign(port, D_8005AD94) != 0) {
                e->unk4 = 1;
            }
        }
    } else if (PadInfoMode(port, 2, 0) == 0) {
        if (e->until[0] != 0) {
            e->act[0] = 0x40;
            e->act[1] = 1;
        } else {
            e->act[0] = 0x40;
            e->act[1] = 0;
        }
    }
}

// Counter 2 handler: runs with the game's $gp (gSavedGp), because the BIOS calls it with its own $gp
// Обробник лічильника 2: працює з $gp гри (gSavedGp), бо BIOS викликає його зі своїм $gp
s32 Tick_Handler(void) {
#ifndef PC_PORT // no $gp on PC / $gp на ПК немає
    __asm__ volatile("sw\t$gp, gTickSavedGp\n\tnop\n\tlui\t$gp, %hi(gSavedGp)\n\tlw\t$gp, %lo(gSavedGp)($gp)\n\tnop");
#endif
    if (gTicks == 0xFFFF) {
        gTicks = 0;
        gTicksHi++;
    } else {
        gTicks++;
    }
#ifndef PC_PORT // no $gp on PC / $gp на ПК немає
    __asm__ volatile("lui\t$gp, %hi(gTickSavedGp)\n\tlw\t$gp, %lo(gTickSavedGp)($gp)\n\tnop");
#endif
    return 0;
}

void Tick_Install(void) {
    EnterCriticalSection();
    gTickEvent = OpenEvent(0xF2000002, 2, 0x1000, Tick_Handler);
    if (EnableEvent(gTickEvent) == 0) {
        BREAK_1_7();
        return;
    }
    SetRCnt(0xF2000002, 0xFFFF, 0x1000);
    ResetRCnt(0xF2000002);
    StartRCnt(0xF2000002);
    ExitCriticalSection();
    gTicks = 0;
    gTicksHi = 0;
}

void func_8001E084(void) {
}

void* Mem_Copy8(void* dst, void* src, s32 size) {
    u8* d = dst;
    u8* s = src;

    for (; size != 0; size--) {
        *d++ = *s++;
    }
    return dst;
}

void* Mem_Copy32(void* dst, void* src, s32 size) {
    u32* d = dst;
    u32* s = src;

    for (; size != 0; size -= 4) {
        *d++ = *s++;
    }
    return dst;
}

void* Mem_Set8(void* dst, s32 c, s32 size) {
    u8* d = dst;

    for (; size != 0; size--) {
        *d++ = c;
    }
    return dst;
}

void* Mem_Set32(void* dst, u32 c, s32 size) {
    u32* d = dst;
    u32 v = c | (c << 8) | (c << 16) | (c << 24);

    for (; size != 0; size -= 4) {
        *d++ = v;
    }
    return dst;
}
