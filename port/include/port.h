// PC port: the interface between the port's files (port/src/*.c), the patched PsyCross and the PC_PORT blocks
// of the game code. All prototypes are kept in this one place, so that a changed signature causes a compile
// error instead of linking silently against a stale declaration.
// ПК-порт: інтерфейс між файлами порту (port/src/*.c), PsyCross із нашою латкою і блоками PC_PORT у коді гри.
// Усі прототипи зібрано в одному місці, щоб зміна сигнатури спричиняла помилку компіляції, а не лінкувалася
// непомітно зі старим оголошенням.
#ifndef RRJ_PORT_H
#define RRJ_PORT_H

#define RRJ_VERSION "0.6.1-beta"

// P32 marks a pointer that is 4 bytes wide, as on the PS1, also in a 64-bit port build (x64 Windows, Switch):
// structures in PS1 RAM keep their layout. Clang's __ptr32 __uptr (-fms-extensions) zero-extends it on use, so
// everything it points to must lie below 4 GB (the port maps PS1 RAM at 0x80000000). On the PS1 and in the
// 32-bit port it is empty. A call through a P32 function pointer must cast it to a plain one (PCALL): clang
// cannot call through a __ptr32 directly.
// P32 позначає покажчик завширшки 4 байти, як на PS1, і в 64-бітній збірці порту (x64 Windows, Switch):
// структури в RAM PS1 зберігають розкладку. __ptr32 __uptr з clang (-fms-extensions) розширює його нулями при
// використанні, тож усе, на що він указує, має лежати нижче 4 ГБ (порт відображає RAM PS1 на 0x80000000). На
// PS1 і в 32-бітному порту він порожній. Виклик через P32-покажчик на функцію треба привести до звичайного
// (PCALL): clang не вміє викликати напряму через __ptr32.
#include <stddef.h> // pulls in mingw's _mingw.h before the #undef below / підтягує _mingw.h з mingw до #undef нижче
#include <stdint.h>
#if (defined(__LP64__) || defined(_WIN64)) && !defined(__clang__)
// GCC (the Switch toolchain builds the port's own files with it) has no __ptr32: the port's files reach PS1-data
// pointers through PORT_PS1_PTR instead, and P32 is an error there
// GCC (ним тулчейн Switch збирає власні файли порту) не має __ptr32: файли порту беруть покажчики з даних PS1 через
// PORT_PS1_PTR, а P32 там — помилка
#define P32 P32_needs_clang
#define PORT_64 1
#define PCALL(type, f) ((type)(f))
#elif defined(__LP64__) || defined(_WIN64)
// mingw's _mingw.h (include-guarded: pulled in once, above) defines both as empty macros for MSVC compatibility;
// we need the keywords
// _mingw.h з mingw (із захистом від повторного включення: підключено раз, вище) означує обидва як порожні макроси
// для сумісності з MSVC; нам потрібні ключові слова
#undef __ptr32
#undef __uptr
#define P32 __ptr32 __uptr
#define PORT_64 1
#define PCALL(type, f) ((type)(f))
#else
#define P32
#define PCALL(type, f) (f)
#endif

// A pointer the port's files read from PS1 data (4 bytes there): PORT_PS1_PTR_EXTERN(T, name) declares it,
// PORT_PS1_PTR(T, name) reads it as a T*. Without __ptr32 (GCC) the symbol is declared as its 32-bit value under an
// asm label and widened
// Покажчик, який файли порту читають з даних PS1 (там він 4-байтовий): PORT_PS1_PTR_EXTERN(T, name) оголошує його,
// PORT_PS1_PTR(T, name) читає як T*. Без __ptr32 (GCC) символ оголошено як його 32-бітне значення під міткою asm і
// розширено
#if defined(PORT_64) && !defined(__clang__)
#define PORT_PS1_PTR_EXTERN(T, name) extern unsigned int name##_u32 __asm__(#name)
#define PORT_PS1_PTR(T, name) ((T*)(uintptr_t)name##_u32)
#else
#define PORT_PS1_PTR_EXTERN(T, name) extern T* P32 name
#define PORT_PS1_PTR(T, name) ((T*)(name))
#endif

// ---- timer_pc.c: clock, "interrupt" emulation at the game's wait points
// ---- timer_pc.c: годинник, імітація «переривань» у точках очікування гри
double PortClock_Seconds(void);
unsigned short Port_PadBit(const char* name); // button of pad 1 by its RRJ_PAD name, 0 — none / кнопка пада 1 за назвою з RRJ_PAD, 0 — немає
// The test bot (RRJ_AUTOPILOT, RRJ_REMOTE, RRJ_BENCH) is only in test builds, made with RRJ_BOT=1 (port/build.sh)
// Бот для тестів (RRJ_AUTOPILOT, RRJ_REMOTE, RRJ_BENCH) є лише в тестових збірках, зроблених із RRJ_BOT=1 (port/build.sh)
#ifdef RRJ_BOT
unsigned short Port_RemoteButtons(void); // buttons held by RRJ_REMOTE (debug_pc.c) / кнопки, які тримає RRJ_REMOTE (debug_pc.c)
#else
#define Port_RemoteButtons() 0
#endif
void PortTimer_Start(int id, double hz, int (*fn)(void));
void PortTimer_Stop(int id);
int Port_VBlankPump(void); // 1 if the game's VSync handler was called / 1, якщо викликано обробник VSync гри
void Port_Idle(void);
void Port_Spin(void);
void Port_TimerInit(void); // before PsyX_Initialise / до PsyX_Initialise
void Port_ResyncTime(void); // after the game stood still: drops missed vblanks and timer ticks / після зупинки гри: відкидає пропущені VSync і такти таймерів
int PsyX_DeferIrq(void (*fn)(void)); // 0 if the queue was full / 0, якщо черга повна
void Port_VBlankSignal(void); // called by the PsyCross vblank thread / викликає потік VSync PsyCross
int Port_WaitVBlank(double seconds); // game thread: sleeps until the next vblank or the timeout / потік гри: спить до наступного VSync або до тайм-ауту
extern unsigned long gPortGameThread; // SDL_ThreadID of the game (and OpenGL) / SDL_ThreadID потоку гри (і OpenGL)
extern double gPortIdleTime, gPortSpinTime; // RRJ_FPS statistics / статистика RRJ_FPS
extern volatile unsigned int gPortTimerTicks; // calls of the game's RCnt handlers (timer_pc.c) / виклики обробників RCnt гри (timer_pc.c)
extern volatile unsigned int gPortLowHits; // low-memory accesses redirected (gpu_pc.c) / перенаправлені звертання до низької пам'яті (gpu_pc.c)
// Clean exit (Switch: back to the homebrew menu in the same process) / чистий вихід (Switch: назад у меню homebrew у тому самому процесі)
int Port_TimerShutdown(void); // 0: the caller holds the interrupt lock / 0: той, хто викликає, тримає замок переривань
void PortCd_Close(void);
void PortCard_Close(void);

// ---- cd_pc.c: the "interrupt" lock (PsyQ EnterCriticalSection), recursive; and the CD drive
// ---- cd_pc.c: замок «переривань» (EnterCriticalSection PsyQ), рекурсивний; і CD-привід
void PortIrq_Lock(void);
void PortIrq_Unlock(void);
int PortIrq_HeldByMe(void);
int PortIrq_LockFor(int ms);
int PortIrq_Owner(void);
void PortCd_Open(const char* path);

// ---- api_pc.c: libapi events / події libapi
void Port_DeliverEvent(unsigned int desc, int spec);

// ---- boot.c: start-up steps shared by the platforms / кроки запуску, спільні для платформ
#define PORT_PATH_MAX 260
extern char gPortDataDir[PORT_PATH_MAX]; // player files: Documents\My Games\Road Rash Jailbreak, sdmc:/switch/rrj / файли гравця
unsigned char* Port_ReadFile(const char* path, long* size); // malloc'd, NULL if missing / виділено malloc, NULL, якщо немає
unsigned char* Port_ReadFromImage(const char* image, const char* name, long* size); // a root-directory file of the image / файл кореневого каталогу образу
int Port_HasExt(const char* path, const char* ext);
void Port_ResolveImage(const char* in, char* out); // .cue → its .bin; anything else as it is / .cue → його .bin; решта без змін
int Port_IsGameImage(const char* bin); // the image holds SLUS_010.53 / в образі є SLUS_010.53
int Port_LoadExe(const char* path, const char* image); // the EXE's data into PS1 RAM / дані EXE в RAM PS1
void Port_PsyQStart(void); // BSS and heap, as the PsyQ start code / BSS і купа, як у стартовому коді PsyQ
void Port_SetPrimBuffer(void* p); // the 4 MB at 0x80400000 if mapped / 4 МБ на 0x80400000, якщо відображено

// ---- main_pc.c / main_switch.c: startup / запуск
void Port_Break(const char* file, int line);
void Port_PrintStack(size_t bp, int max); // prints the frame-pointer chain to the log / друкує ланцюжок вказівників кадрів у журнал
// instruction and frame pointers of a Windows CONTEXT / покажчики інструкції й кадру з CONTEXT Windows
#ifdef _WIN64
#define CTX_IP(c) ((c)->Rip)
#define CTX_BP(c) ((c)->Rbp)
#else
#define CTX_IP(c) ((c)->Eip)
#define CTX_BP(c) ((c)->Ebp)
#endif

// ---- plat_win32.c: OS services (a port to another OS replaces that file)
// ---- plat_win32.c: служби ОС (порт на іншу ОС замінює цей файл)
int Plat_ReplaceFile(const char* src, const char* dst);
int Plat_PathKind(const char* path); // 1 — file, 2 — directory, 0 — does not exist / 1 — файл, 2 — тека, 0 — не існує
int Plat_DeleteFile(const char* path);
void Plat_IniGet(const char* section, const char* key, const char* def, char* out, int size); // rrj.ini
void Plat_IniSet(const char* section, const char* key, const char* value);
typedef struct PlatEvent PlatEvent; // auto-reset event / подія з автоскиданням
PlatEvent* Plat_EventCreate(void);
void Plat_EventSet(PlatEvent* ev);
int Plat_EventWait(PlatEvent* ev, double seconds); // precise; seconds < 0 — no limit / точне; seconds < 0 — без обмеження
// 1 if the game's window always fills the whole screen (a console): its size and the full-screen mode are not the
// port's to change / 1, якщо вікно гри завжди займає весь екран (консоль): його розмір і повноекранний режим порт не міняє
int Plat_FixedScreen(void);
// Scene sizes larger than the display's modes that the settings menu offers, i = 0, 1, ...; 0 when there are no more
// Розміри сцени, більші за режими дисплея, які пропонує меню налаштувань, i = 0, 1, ...; 0, коли більше немає
int Plat_SupersampleMode(int i, int* w, int* h);
// 1 while the resolution is not the player's to choose (a console in the hands): the scene is as large as the screen and
// the menu shows w x h; the saved choice stays for the dock / 1, поки роздільність не вибирає гравець (консоль у руках):
// сцена завбільшки з екран, а меню показує w x h; збережений вибір чекає на док
int Plat_ResolutionLocked(int* w, int* h);
int Plat_AudioSamples(void); // the audio callback's buffer, in sample frames / буфер функції зворотного виклику звуку, у кадрах семплів
void Plat_WorkerThread(void); // called by a port worker thread (CD drive) as it starts / викликає робочий потік порту (привід CD) на старті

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

// ---- input_pc.c: gamepad control schemes (the settings menu chooses one; rrj.ini, section [input])
// ---- input_pc.c: схеми керування геймпадом (вибирає меню налаштувань; rrj.ini, розділ [input])
enum { CONTROLS_CLASSIC, CONTROLS_MODERN, CONTROLS_COUNT };
struct _SDL_GameController; // SDL_GameController, without including SDL here / без підключення SDL тут
int Port_ControlsGet(void); // CONTROLS_*
void Port_ControlsSet(int scheme);
// called by the patched PsyCross for the pad in each slot: 1 — *buttons holds what the game sees (MODERN in a race,
// or after a mapping change while a button is held)
// викликає PsyCross із латкою для пада в кожному слоті: 1 — у *buttons те, що бачить гра (MODERN під час гонки
// або після зміни відображення, поки утримують кнопку)
int Port_PadRemap(int slot, struct _SDL_GameController* pad, unsigned short* buttons);
struct _SDL_GameController* PsyX_Pad_GetController(int slot); // patched PsyCross: the pad in a slot / PsyCross із латкою: пад у слоті
void Port_ControlsHint(char lines[4][40]); // the settings menu's hint, with the button names of the pad / підказка меню налаштувань із назвами кнопок пада
// MODERN in a race: the axes of the game's analog control for player `slot`, 0..255 with the centre at 0x7F: *steer
// — the left stick's X, *pedal — the triggers (below the centre the throttle, above it the brake); 0 — control stays
// digital (another scheme, no pad, or the d-pad turns)
// MODERN під час гонки: осі аналогового керування гри для гравця `slot`, 0..255 з центром 0x7F: *steer — X лівого
// стика, *pedal — курки (нижче центру газ, вище — гальмо); 0 — керування лишається цифровим (інша схема, немає
// пада або повертає хрестовина)
int Port_PadAnalog(int slot, int* steer, int* pedal);
#ifdef RRJ_BOT
int Port_Autopilot(void); // RRJ_AUTOPILOT set: the game's AI rides player 1's bike (tests) / задано RRJ_AUTOPILOT: мотоцикл гравця 1 веде ШІ гри (тести)
int Port_AutopilotRival(int speed); // speed of a rival under RRJ_AUTOPILOT / швидкість суперника за RRJ_AUTOPILOT
#else
#define Port_Autopilot() 0
#define Port_AutopilotRival(speed) (speed)
#endif
// boot.c: the port's bigger primitive buffer and its size in 60-byte blocks; NULL — use the game's own (Disp_Init)
// boot.c: більший буфер примітивів порту і його розмір у 60-байтових блоках; NULL — брати власний буфер гри (Disp_Init)
void* Port_PrimBuffer(unsigned* blocks);
// src/views.c: 1 — Pad_Frame put the stick and the triggers into gAnalogAxes for this pad, so the race takes the
// steering and the throttle from there, as for an analog pad (Racers_UpdateSteer)
// src/views.c: 1 — Pad_Frame поклав стик і курки в gAnalogAxes для цього пада, тож гонка бере звідти кермо й газ,
// як для аналогового пада (Racers_UpdateSteer)
extern unsigned char gPortAnalogSteer[4];

// ---- video_pc.c: window, aspect ratio, resolution and the settings menu (Esc, Select+Start)
// ---- video_pc.c: вікно, співвідношення сторін, роздільність і меню налаштувань (Esc, Select+Start)
void Port_VideoInit(int* width, int* height); // before PsyX_Initialise: the window size from rrj.ini / до PsyX_Initialise: розмір вікна з rrj.ini
void Port_VideoStart(void); // after PsyX_Initialise: full screen if set / після PsyX_Initialise: повний екран, якщо задано
void Port_MenuCheck(void); // game thread, between frames: runs the menu if it was asked for / потік гри, між кадрами: відкриває меню, якщо його викликали
// called by the patched PsyCross / їх викликає PsyCross із латкою
void Port_MenuRequest(void);
int Port_MenuOpen(void); // 1 while the settings menu runs / 1, поки працює меню налаштувань
int Port_ShadowDistance(void); // how far shadows are drawn, % of the original (100 — CLASSIC) / як далеко малюємо тіні, % від оригіналу (100 — CLASSIC)
int Port_DrawDistance(void); // the draw distance, % of the original (100 — CLASSIC) / дальність промальовування, % від оригінальної (100 — CLASSIC)
int Port_SmoothLighting(void); // 1 — models are shaded as the road under them, 0 — by the game's own zones, as on the PS1 / 1 — моделі затінені так, як дорога під ними, 0 — за зонами самої гри, як на PS1
float Port_RoadLight(const int* pos); // light of the road under a world point, 0..1, -1 — no road (ptx.c) / світло дороги під точкою світу, 0..1, -1 — дороги немає
void Port_RoadReset(void); // a course is being set up: forget the light of the old one (ptx.c) / готується траса: забути світло попередньої
int Port_WobbleFix(void); // video_pc.c: 1 — the WOBBLE FIX menu item is on / 1 — пункт меню WOBBLE FIX увімкнено
void Port_VideoLayout(int drawW, int drawH, int* sceneW, int* sceneH, int rect[4]);
void Port_DrawOverlay(int drawW, int drawH);
// widescreen: the game's visibility tests and its HUD (PC_PORT blocks) / широкий екран: перевірки видимості гри та її HUD (блоки PC_PORT)
int Port_WideX(int x);
int Port_PanoExtra(void); // panorama columns to add on each side / скільки стовпців панорами додати з кожного боку
void Port_HudBegin(int on);
void Port_HudEnd(void);
void Port_HudPrims(const void* begin, const void* end, int x0, int x1);
void Port_HudSpan(const void* begin, const void* end);
void Port_HudStatic(const void* begin, const void* end, int x0, int x1);
void Port_HudClear(void);
int Port_HudScale(void);
int Port_HudShown(void); // 0 — HUD OFF in the settings / 0 — у налаштуваннях HUD OFF

// ---- spu_mix.c
void SpuMix_Pause(int on);

// ---- functions added to PsyCross by our patch
// ---- функції, які наша латка додає до PsyCross
int PsyX_TakeVBlanks(void);
void PsyX_UpdateInput(void);
void PsyX_EndScene(void);
void PsyX_MDEC_Update(void);
void PsyX_ShowScreen16(int x, int y, int w, int h);
void PsyX_BlendRectVRAM(int x, int y, int w, int h, int r, int g, int b);
void FlushSplits(void);
void PsyX_Present(void); // shows the last scene again (with the overlay) / показує останню сцену ще раз (із накладкою)
void PsyX_DrawOverlay(const unsigned int* rgba, int w, int h, int x, int y, int scale);
const unsigned char* PsyX_DebugFont(void); // the TIM of the PsyQ debug font (FntLoad) / TIM налагоджувального шрифту PsyQ (FntLoad)

// ---- PC_PORT blocks of the game code / блоки PC_PORT у коді гри
extern int gPortLoadScreenY; // src/views.c: VRAM y of the track-map loading screen, -1 — none / y у VRAM екрана завантаження з картою, -1 — немає

// Draw distance: the game creates roadside objects, cars and riders only near the player; these follow the setting instead
// Дальність промальовування: гра створює придорожні об'єкти, машини й гонщиків лише поблизу гравця; це йде за повзунком
#define PORT_PROPS 32 // objects of pools 4 and 5 each (the number is 5 bits of their id) / об'єктів у пулах 4 і 5 (номер — 5 бітів їхнього id)
#define PORT_POOL1C4 0x4A80 // offsets in Port_PropPool: pool 5 after 32 entries of pool 4, the slot table after both / зміщення в Port_PropPool: пул 5 після 32 записів пулу 4, таблиця місць після обох
#define PORT_PROPSLOTS 0x8300
void* Port_PropPool(void); // boot.c
int Port_ObjRadius(void); // src/gamestate.c: how far from the player objects live, 0 — as in the original / як далеко від гравця живуть об'єкти, 0 — як в оригіналі
int Port_PlayerDist(const void* pt); // src/gamestate.c: distance from player 1 to a FixVec3 point / відстань від гравця 1 до точки FixVec3
void Port_PropSeen(unsigned id); // src/ovl_g: the object came as near as the original creates it / об'єкт наблизився на відстань, на якій його створює оригінал
void Port_PropReset(void); // src/ovl_g: the pools are emptied / пули спорожнено

// PsyQ DISPENV/DRAWENV fields that the port reads by byte offset (offsets as in the PsyCross structs)
// Поля DISPENV/DRAWENV з PsyQ, які порт читає за зміщенням у байтах (зміщення — як у структурах PsyCross)
#define DISPENV_ISRGB24 0x11
#define DRAWENV_ISBG 0x18

typedef struct { short x, y, w, h; } PortRect; // PsyQ RECT

#endif
