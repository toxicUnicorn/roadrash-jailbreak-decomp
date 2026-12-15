// PC port: the interface between the port's files (port/src/*.c), the patched PsyCross and the PC_PORT blocks
// of the game code. All prototypes are kept in this one place, so that a changed signature causes a compile
// error instead of linking silently against a stale declaration.
// ПК-порт: інтерфейс між файлами порту (port/src/*.c), PsyCross із нашою латкою і блоками PC_PORT у коді гри.
// Усі прототипи зібрано в одному місці, щоб зміна сигнатури спричиняла помилку компіляції, а не лінкувалася
// непомітно зі старим оголошенням.
#ifndef RRJ_PORT_H
#define RRJ_PORT_H

#define RRJ_VERSION "0.1.1-alpha"

// ---- timer_pc.c: clock, "interrupt" emulation at the game's wait points
// ---- timer_pc.c: годинник, імітація «переривань» у точках очікування гри
double PortClock_Seconds(void);
void PortTimer_Start(int id, double hz, long (*fn)(void));
void PortTimer_Stop(int id);
int Port_VBlankPump(void); // 1 if the game's VSync handler was called / 1, якщо викликано обробник VSync гри
void Port_Idle(void);
void Port_Spin(void);
void Port_TimerInit(void); // before PsyX_Initialise / до PsyX_Initialise
int PsyX_DeferIrq(void (*fn)(void)); // 0 if the queue was full / 0, якщо черга повна
void Port_VBlankSignal(void); // called by the PsyCross vblank thread / викликає потік VSync PsyCross
int Port_WaitVBlank(double seconds); // game thread: sleeps until the next vblank or the timeout / потік гри: спить до наступного VSync або до тайм-ауту
extern unsigned long gPortGameThread; // SDL_ThreadID of the game (and OpenGL) / SDL_ThreadID потоку гри (і OpenGL)
extern double gPortIdleTime, gPortSpinTime; // RRJ_FPS statistics / статистика RRJ_FPS

// ---- cd_pc.c: the "interrupt" lock (PsyQ EnterCriticalSection), recursive; and the CD drive
// ---- cd_pc.c: замок «переривань» (EnterCriticalSection PsyQ), рекурсивний; і CD-привід
void PortIrq_Lock(void);
void PortIrq_Unlock(void);
int PortIrq_HeldByMe(void);
void PortCd_Open(const char* path);

// ---- api_pc.c: libapi events / події libapi
void Port_DeliverEvent(unsigned int desc, int spec);

// ---- main_pc.c: startup, player data folder
// ---- main_pc.c: запуск, тека даних гравця
extern char gPortDataDir[260]; // Documents\My Games\Road Rash Jailbreak (MAX_PATH)
void Port_Break(const char* file, int line);
void Port_PrintStack(unsigned long ebp, int max); // prints the EBP frame chain to the log / друкує ланцюжок кадрів EBP у журнал

// ---- plat_win32.c: OS services (a port to another OS replaces that file)
// ---- plat_win32.c: служби ОС (порт на іншу ОС замінює цей файл)
int Plat_ReplaceFile(const char* src, const char* dst);
int Plat_PathKind(const char* path); // 1 — file, 2 — directory, 0 — does not exist / 1 — файл, 2 — тека, 0 — не існує
int Plat_DeleteFile(const char* path);
typedef struct PlatEvent PlatEvent; // auto-reset event / подія з автоскиданням
PlatEvent* Plat_EventCreate(void);
void Plat_EventSet(PlatEvent* ev);
int Plat_EventWait(PlatEvent* ev, double seconds); // precise; seconds < 0 — no limit / точне; seconds < 0 — без обмеження

// ---- debug_pc.c: developer diagnostics switched on by environment variables (see port/README.md)
// ---- debug_pc.c: діагностика для розробників, яку вмикають змінні середовища (див. port/README.md)
void Port_ShotCheck(void);
void Port_StateLog(void);
void Port_TraceMode(const char* tag);
void Port_DebugStart(void);
void Port_Log(const char* msg); // writes one line to rrj.log / пише один рядок у rrj.log

// ---- gpu_pc.c: end of frame (shows the other buffer)
// ---- gpu_pc.c: кінець кадру (показ іншого буфера)
void Port_FrameShown(double presentSeconds);

// ---- functions added to PsyCross by our patch
// ---- функції, які наша латка додає до PsyCross
int PsyX_TakeVBlanks(void);
void PsyX_UpdateInput(void);
void PsyX_EndScene(void);
void PsyX_MDEC_Update(void);
void PsyX_ShowScreen16(int x, int y, int w, int h);
void PsyX_BlendRectVRAM(int x, int y, int w, int h, int r, int g, int b);
void FlushSplits(void);

// ---- PC_PORT blocks of the game code / блоки PC_PORT у коді гри
extern int gPortLoadScreenY; // src/views.c: VRAM y of the track-map loading screen, -1 — none / y у VRAM екрана завантаження з картою, -1 — немає

// PsyQ DISPENV/DRAWENV fields that the port reads by byte offset (offsets as in the PsyCross structs)
// Поля DISPENV/DRAWENV з PsyQ, які порт читає за зміщенням у байтах (зміщення — як у структурах PsyCross)
#define DISPENV_ISRGB24 0x11
#define DRAWENV_ISBG 0x18

typedef struct { short x, y, w, h; } PortRect; // PsyQ RECT

#endif
