// PC port: the window and the settings menu. The game's picture keeps its aspect ratio in any window: PsyCross
// (with our patch) draws the scene into a framebuffer of its own, and GR_SwapWindow puts it into the window at the
// place Port_VideoLayout gives, with black bars around it. The menu (Esc on the keyboard, Select+Start on a pad)
// sets the display mode, the resolution and the aspect ratio; the settings are kept in rrj.ini, section [video].
// While the menu is open the game stands still: its thread runs the menu loop, the sound is paused and the
// "interrupt" lock is held, so the CD, timer and memory card threads wait too.
// ПК-порт: вікно й меню налаштувань. Картинка гри зберігає співвідношення сторін у вікні будь-якого розміру:
// PsyCross (з нашою латкою) малює сцену у власний кадровий буфер, а GR_SwapWindow виводить її у вікно туди, куди
// вкаже Port_VideoLayout, з чорними смугами довкола. Меню (Esc на клавіатурі, Select+Start на паді) задає режим
// показу, роздільність і співвідношення сторін; налаштування зберігаються в rrj.ini, розділ [video].
// Поки меню відкрите, гра стоїть: її потік виконує цикл меню, звук на паузі, а замок «переривань» утримано, тож
// потоки CD, таймерів і карти пам'яті теж чекають.
#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "PsyX/PsyX_effects.h"
#include "port.h"

enum { ASPECT_4_3, ASPECT_16_9, ASPECT_STRETCH, ASPECT_COUNT };
static const char* const kAspectIni[ASPECT_COUNT] = {"4:3", "16:9", "window"};
static const char* const kAspectName[ASPECT_COUNT] = {"4:3", "16:9", "FIT WINDOW"};

static int sFullscreen;   // 0 — a window, 1 — full screen at the desktop resolution / 0 — вікно, 1 — повний екран із роздільністю робочого столу
static int sAspect;       // ASPECT_*
static int sWinW, sWinH;  // the window's client area / клієнтська область вікна
static int sFsW, sFsH;    // the picture's resolution in full screen, 0 — the desktop's / роздільність картинки на повному екрані, 0 — як у робочого столу

static int sMenuRequest;  // Esc or Select+Start was pressed / натиснуто Esc або Select+Start
static int sMenuOpen;     // the menu loop runs (it takes the keys) / працює цикл меню (він забирає клавіші)
static int sMenuVisible;  // the menu is drawn / меню видно
static int sMenuClose;
static int sSel;          // the selected item / вибраний пункт

enum {
    ITEM_DISPLAY, ITEM_RESOLUTION, ITEM_ASPECT, ITEM_DRAWDIST, ITEM_SHADOWS, ITEM_WOBBLE, ITEM_CONTROLS,
    ITEM_AA, ITEM_SOFTSHADOWS, ITEM_BLOOM, ITEM_SHARPEN, ITEM_VIVID, ITEM_VIGNETTE, ITEM_SCANLINES,
    ITEM_VSYNC, ITEM_DYNRES, ITEM_HUD, ITEM_LIGHTING, ITEM_GRAPHICS, ITEM_RESUME, ITEM_QUIT, ITEM_BACK, ITEM_COUNT
};
#define ITEM_LAST_SETTING ITEM_LIGHTING // items up to it change with Left/Right / пункти до нього міняються Left/Right

// The two pages: SETTINGS and, from its item GRAPHICS, the picture's extras
// Дві сторінки: SETTINGS і, з її пункту GRAPHICS, додаткові ефекти картинки
static const int kPageMain[] = {ITEM_DISPLAY, ITEM_RESOLUTION, ITEM_ASPECT, ITEM_DRAWDIST, ITEM_SHADOWS,
                                ITEM_WOBBLE, ITEM_CONTROLS, ITEM_GRAPHICS, ITEM_RESUME, ITEM_QUIT};
#define GRAPHICS_NUM 12
static const int kPageGraphics[GRAPHICS_NUM] = {ITEM_LIGHTING, ITEM_AA, ITEM_SOFTSHADOWS, ITEM_BLOOM, ITEM_SHARPEN,
                                    ITEM_VIVID, ITEM_VIGNETTE, ITEM_SCANLINES, ITEM_VSYNC, ITEM_HUD, ITEM_DYNRES, ITEM_BACK};
// Riders and cars pass from light to shade smoothly (a fix, so on at first) or at once, as on the PS1
// Гонщики й машини переходять зі світла в тінь плавно (це виправлення, тож спершу ввімкнено) або миттєво, як на PS1
static int sSmoothLighting = 1;

static int sHudShown = 1; // the race HUD; 0 — only the road and the riders / HUD гонки; 0 — лише траса й гонщики
// VSync: g_cfg_swapInterval (PsyCross), applied before every frame / VSync: g_cfg_swapInterval (PsyCross), діє перед кожним кадром
extern int g_cfg_swapInterval;

static int sGraphicsPage; // the page GRAPHICS is open / відкрито сторінку GRAPHICS

// Anti-aliasing: FXAA works on the finished picture; SSAA draws the scene larger (its pixels 2 or 4 times as many) and
// scales it down. The Switch has FXAA only: in handheld mode the scene stays 720p, and the dock's larger resolutions
// are SSAA already
// Згладжування: FXAA обробляє готову картинку; SSAA малює сцену більшою (пікселів удвічі або вчетверо більше) і
// зменшує її. На Switch є лише FXAA: у руках сцена лишається 720p, а більші роздільності в доку вже і є SSAA
enum { AA_OFF, AA_FXAA, AA_FXAA_HQ, AA_SSAA_2X, AA_SSAA_4X, AA_COUNT };
static const char* const kAaIni[AA_COUNT] = {"off", "fxaa", "fxaahq", "ssaa2x", "ssaa4x"};
static const char* const kAaName[AA_COUNT] = {"OFF", "FXAA", "FXAA HQ", "SSAA 2X", "SSAA 4X"};
static int sAa;

// The effects with the steps OFF, LOW, MEDIUM, HIGH / Ефекти з кроками OFF, LOW, MEDIUM, HIGH
#define FX_STEPS 4
static const struct {
    int item;
    const char* ini;
    int* value;
} kEffects[] = {{ITEM_SOFTSHADOWS, "softshadows", &g_fx.softShadows}, {ITEM_BLOOM, "bloom", &g_fx.bloom},
                {ITEM_SHARPEN, "sharpen", &g_fx.sharpen},             {ITEM_VIVID, "vivid", &g_fx.vivid},
                {ITEM_VIGNETTE, "vignette", &g_fx.vignette},          {ITEM_SCANLINES, "scanlines", &g_fx.scanlines}};
#define EFFECTS_NUM ((int)(sizeof(kEffects) / sizeof(kEffects[0])))

static int AaCount(void) {
    return Plat_FixedScreen() ? AA_SSAA_2X : AA_COUNT;
}

static void ApplyAa(void) {
    g_fx.fxaa = sAa == AA_FXAA ? 1 : sAa == AA_FXAA_HQ ? 2 : 0;
}

// Draw distance, % of the original: step 0 — CLASSIC (the game as it was), the others — MODERN with a slider
// Дальність промальовування, % від оригінальної: крок 0 — CLASSIC (гра як була), решта — MODERN із повзунком
static const int kDrawDist[] = {100, 125, 150, 175, 200, 250, 300, 350, 400};
#define DRAWDIST_STEPS ((int)(sizeof(kDrawDist) / sizeof(kDrawDist[0])))
static int sDrawDist; // the step in kDrawDist / крок у kDrawDist

// Shadow distance, % of the original: at 1000 a shadow is seen as far as the original shows the bike itself
// Дальність тіней, % від оригінальної: на 1000 тінь видно так далеко, як оригінал показує сам мотоцикл
static const int kShadowDist[] = {100, 200, 300, 400, 600, 800, 1000};
#define SHADOWDIST_STEPS ((int)(sizeof(kShadowDist) / sizeof(kShadowDist[0])))
static int sShadowDist; // the step in kShadowDist / крок у kShadowDist

// WOBBLE FIX: the 3D vertices at their exact place and textures with perspective, as PGXP in emulators (PsyCross,
// g_gtePrecise); off — the PS1 look (whole pixels, affine textures)
// WOBBLE FIX: вершини 3D на точному місці, текстури з перспективою, як PGXP в емуляторах (PsyCross, g_gtePrecise);
// вимкнено — вигляд PS1 (цілі пікселі, афінні текстури)
extern int g_gtePrecise;

static SDL_Window* Window(void) {
    return SDL_GL_GetCurrentWindow(); // the game thread owns the OpenGL context / контекстом OpenGL володіє потік гри
}

// ---------------------------------------------------------------- settings / налаштування

static int IniInt(const char* key, int def) {
    char v[32], d[32];
    snprintf(d, sizeof(d), "%d", def);
    Plat_IniGet("video", key, d, v, sizeof(v));
    return atoi(v);
}

static void IniSetInt(const char* key, int value) {
    char v[32];
    snprintf(v, sizeof(v), "%d", value);
    Plat_IniSet("video", key, v);
}

// The index of the value of key in names, 0 if it is none of them / Номер значення ключа в names, 0, якщо його там немає
static int IniName(const char* key, const char* const* names, int count) {
    char v[32];
    int i;
    Plat_IniGet("video", key, names[0], v, sizeof(v));
    for (i = 0; i < count; i++) {
        if (SDL_strcasecmp(v, names[i]) == 0) return i;
    }
    return 0;
}

#ifdef RRJ_BOT
static int sBench; // RRJ_BENCH is changing the settings / RRJ_BENCH міняє налаштування
#endif

static void SaveSettings(void) {
    int i;

#ifdef RRJ_BOT
    if (sBench) return;
#endif

    IniSetInt("smoothlighting", sSmoothLighting);
    IniSetInt("vsync", g_cfg_swapInterval);
    IniSetInt("hud", sHudShown);
    if (Plat_FixedScreen()) IniSetInt("dynamicres", !g_fx.fixedRes);
    Plat_IniSet("video", "antialiasing", kAaIni[sAa]);
    for (i = 0; i < EFFECTS_NUM; i++) IniSetInt(kEffects[i].ini, *kEffects[i].value);
    IniSetInt("fullscreen", sFullscreen);
    Plat_IniSet("video", "aspect", kAspectIni[sAspect]);
    if (sWinW > 0 && sWinH > 0) {
        IniSetInt("width", sWinW);
        IniSetInt("height", sWinH);
    }
    IniSetInt("drawdist", kDrawDist[sDrawDist]);
    IniSetInt("shadowdist", kShadowDist[sShadowDist]);
    IniSetInt("wobblefix", g_gtePrecise);
    IniSetInt("fullscreen_width", sFsW);
    IniSetInt("fullscreen_height", sFsH);
}

// Before PsyX_Initialise: the settings from rrj.ini and the size to create the window with
// До PsyX_Initialise: налаштування з rrj.ini і розмір, з яким створювати вікно
void Port_VideoInit(int* width, int* height) {
    char v[32];
    int i;

    sFullscreen = IniInt("fullscreen", 0) != 0;
    sDrawDist = 0;
    {
        int dd = IniInt("drawdist", 100);
        for (i = 0; i < DRAWDIST_STEPS; i++) {
            if (kDrawDist[i] <= dd) sDrawDist = i; // the nearest step not above / найближчий крок, не більший
        }
    }
    sShadowDist = 0;
    {
        int sd = IniInt("shadowdist", 100);
        for (i = 0; i < SHADOWDIST_STEPS; i++) {
            if (kShadowDist[i] <= sd) sShadowDist = i;
        }
    }
    g_gtePrecise = IniInt("wobblefix", 0) != 0;
    sSmoothLighting = IniInt("smoothlighting", 1) != 0;
    g_cfg_swapInterval = IniInt("vsync", 0) != 0;
    sHudShown = IniInt("hud", 1) != 0;
    g_fx.fixedRes = Plat_FixedScreen() && IniInt("dynamicres", 1) == 0;
    sAa = IniName("antialiasing", kAaIni, AaCount());
    ApplyAa();
    for (i = 0; i < EFFECTS_NUM; i++) {
        int step = IniInt(kEffects[i].ini, 0);
        *kEffects[i].value = step < 0 ? 0 : step >= FX_STEPS ? FX_STEPS - 1 : step;
    }
    Plat_IniGet("video", "aspect", kAspectIni[ASPECT_4_3], v, sizeof(v));
    sAspect = ASPECT_4_3;
    for (i = 0; i < ASPECT_COUNT; i++) {
        if (SDL_strcasecmp(v, kAspectIni[i]) == 0) sAspect = i;
    }
    if (SDL_strcasecmp(v, "stretch") == 0) sAspect = ASPECT_STRETCH; // the name of the first version / назва з першої версії
    sWinW = IniInt("width", 0);
    sWinH = IniInt("height", 0);
    if (sWinW < 320 || sWinH < 240) sWinW = sWinH = 0; // not set: Port_VideoStart picks one / не задано: його вибере Port_VideoStart
    sFsW = IniInt("fullscreen_width", 0);
    sFsH = IniInt("fullscreen_height", 0);
    if (sFsW < 320 || sFsH < 240) sFsW = sFsH = 0;
    *width = sWinW > 0 ? sWinW : 640;
    *height = sWinH > 0 ? sWinH : 480;
}

// The area a window can take on its display, without its frame
// Площа, яку вікно може зайняти на своєму дисплеї, без рамки
static void UsableArea(int* w, int* h) {
    SDL_Window* win = Window();
    SDL_Rect u;
    int top = 0, left = 0, bottom = 0, right = 0;
    int d = SDL_GetWindowDisplayIndex(win);

    if (SDL_GetDisplayUsableBounds(d < 0 ? 0 : d, &u) != 0) {
        u.w = 1920;
        u.h = 1080;
    }
    if (SDL_GetWindowBordersSize(win, &top, &left, &bottom, &right) != 0) {
        top = 32; // the frame is not known before the window is shown; a typical title bar / до показу вікна рамка невідома; типовий заголовок
        left = right = bottom = 8;
    }
    *w = u.w - left - right;
    *h = u.h - top - bottom;
}

// Sets the window to the current settings / Приводить вікно у відповідність до налаштувань
static void ApplyWindow(void) {
    SDL_Window* win = Window();
    int d = SDL_GetWindowDisplayIndex(win);

    if (Plat_FixedScreen()) return;
    if (d < 0) d = 0;
    if (sFullscreen) {
        SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN_DESKTOP);
        return;
    }
    SDL_SetWindowFullscreen(win, 0);
    if (SDL_GetWindowFlags(win) & SDL_WINDOW_MAXIMIZED) SDL_RestoreWindow(win);
    SDL_SetWindowSize(win, sWinW, sWinH);
    SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED_DISPLAY(d), SDL_WINDOWPOS_CENTERED_DISPLAY(d));
}

// After PsyX_Initialise: the first window size (the largest multiple of 320x240 that fits), full screen if set
// Після PsyX_Initialise: перший розмір вікна (найбільше кратне 320x240, що вміщається), повний екран, якщо задано
void Port_VideoStart(void) {
    if (Plat_FixedScreen()) { // the window as created: the whole screen / вікно таке, як його створено: весь екран
        SDL_GetWindowSize(Window(), &sWinW, &sWinH);
        sFullscreen = 1;
    } else if (sWinW == 0) {
        int uw, uh, k;
        UsableArea(&uw, &uh);
        for (k = 2; 320 * (k + 1) <= uw && 240 * (k + 1) <= uh; k++) {
        }
        sWinW = 320 * k;
        sWinH = 240 * k;
        ApplyWindow();
    } else if (sFullscreen) {
        ApplyWindow();
    }
    fprintf(stderr, "video: %s, window %dx%d, aspect %s\n", sFullscreen ? "full screen" : "window", sWinW, sWinH,
            kAspectIni[sAspect]);
}

// ---------------------------------------------------------------- layout / розміщення

// The largest w x h of aspect ratio a inside maxW x maxH / Найбільший прямокутник w x h зі співвідношенням a у межах maxW x maxH
static void Fit(double a, int maxW, int maxH, int* w, int* h) {
    if ((double)maxW / maxH > a) {
        *h = maxH;
        *w = (int)(maxH * a + 0.5);
    } else {
        *w = maxW;
        *h = (int)(maxW / a + 0.5);
    }
    if (*w < 1) *w = 1;
    if (*h < 1) *h = 1;
}

// Widescreen (16:9 or the window's shape): the GTE pulls the projected X towards the centre by 4:3 / aspect
// (g_gteWideScale, PsyCross), and a frame with 3D in it is shown that much wider: the 3D keeps its shape and more of
// the sides is seen, as with DuckStation's widescreen hack. Frames with no 3D (menus, movies, loading screens) are
// shown at 4:3, so they are not stretched; the switch back to 4:3 waits for 30 such frames in a row.
// Широкий екран (16:9 або форма вікна): GTE стягує спроєктований X до центру в 4:3 / aspect разів
// (g_gteWideScale, PsyCross), а кадр, де є 3D, показуємо настільки ж ширшим: 3D зберігає форму, а з боків видно
// більше, як у широкоекранному хаку DuckStation. Кадри без 3D (меню, відео, екрани завантаження) показуємо в 4:3,
// щоб їх не розтягувати; назад до 4:3 перемикаємося після 30 таких кадрів поспіль.
extern int g_gteWideScale;
extern unsigned int g_gteProjections;
static int sWideFrame, s2dFrames;
static int sForce2D; // frames still to show at 4:3 whatever is in them (Port_Frame2D) / скільки кадрів ще показати в 4:3, хоч би що в них було (Port_Frame2D)
static int sMenuFrame; // the frame being laid out is such a frame / кадр, який розміщуємо, саме такий

// The GTE is set to the 4:3 projection at once: the frame now being drawn is already a menu frame
// GTE одразу переходить на проєкцію 4:3: кадр, що зараз малюється, уже є кадром меню
void Port_Frame2D(void) {
    sForce2D = 2;
    g_gteWideScale = 4096;
}

// Camera-space X as the widened view sees it: the game's "is it on screen" tests (|x| against z) use it, so that the
// sides of a wide picture are not left empty
// X у просторі камери так, як його бачить розширене поле зору: ним користуються перевірки гри «чи це на екрані» (|x|
// проти z), щоб боки широкої картинки не лишалися порожніми
int Port_WideX(int x) {
    return (int)(((long long)x * g_gteWideScale) >> 12);
}

// The distant panorama: 110 columns per circle, of which the game draws 25, from 0x1BB/0x1000 of a circle left of the
// view direction. How many more each side of the widened view needs; ten at most, as columns further round come
// close to the plane of the camera and do not project
// Далека панорама: 110 стовпців на коло, з яких гра малює 25, починаючи за 0x1BB/0x1000 кола ліворуч від напрямку
// погляду. Скільки ще треба з кожного боку розширеного поля зору; щонайбільше десять, бо дальші стовпці підходять
// до площини камери й не проєктуються
int Port_PanoExtra(void) {
    const double turn = 6.283185307179586, half = turn * 0x1BB / 0x1000;
    int n;
    if (g_gteWideScale >= 4096) return 0;
    n = (int)ceil((atan(tan(half) * 4096.0 / g_gteWideScale) - half) * 110.0 / turn);
    return n > 10 ? 10 : n;
}

// ---- The HUD in a wide frame. The game registers its HUD primitives (address range and their X on the 4:3 frame);
// PsyCross asks Port_HudAnchor about every primitive it draws and narrows the registered ones towards the left edge,
// the centre or the right edge of the frame (whichever third their middle is in), so in the frame shown wider they
// keep their shape and stay by their edge. Static ranges (the dashboard sprites, gen 0) live until Port_HudClear;
// the others are built every frame and are dropped after two shown frames (the prim buffers are double-buffered).
// ---- HUD у широкому кадрі. Гра реєструє свої примітиви HUD (діапазон адрес та їхній X на кадрі 4:3); PsyCross
// питає Port_HudAnchor про кожен примітив, який малює, і звужує зареєстровані до лівого краю, центру чи правого краю
// кадру (залежно від того, в якій третині їхня середина), тож у кадрі, показаному ширше, вони зберігають форму й
// лишаються біля свого краю. Сталі діапазони (спрайти панелі приладів, gen 0) живуть до Port_HudClear; решту гра
// будує щокадру, і їх відкидаємо після двох показаних кадрів (буфери примітивів подвійні).
typedef struct {
    unsigned int b, e; // [b, e) / [b, e)
    int cx;            // the middle X on the 4:3 frame / середина X на кадрі 4:3
    unsigned int gen;  // 0 — static / 0 — сталий
} HudRange;

#define HUD_MAX 2048
static HudRange sHud[HUD_MAX];
static int sHudN, sHudSorted, sHudOn;
static unsigned int sHudGen = 2;

static void HudPrune(void) {
    int i, n = 0;
    for (i = 0; i < sHudN; i++) {
        if (sHud[i].gen == 0 || sHud[i].gen + 1 >= sHudGen) sHud[n++] = sHud[i];
    }
    sHudN = n;
    sHudSorted = 0;
}

static void HudNextFrame(void) {
    sHudGen++;
    HudPrune();
}

static void HudAdd(const void* b, const void* e, int x0, int x1, unsigned int gen) {
    HudRange* r;
    if ((const char*)e <= (const char*)b) return;
    if (sHudN == HUD_MAX) HudPrune();
    if (sHudN == HUD_MAX) return;
    r = &sHud[sHudN++];
    r->b = (unsigned int)(size_t)b;
    r->e = (unsigned int)(size_t)e;
    r->cx = (x0 + x1) / 2;
    r->gen = gen;
    sHudSorted = 0;
}

#define HUD_CENTER (-0x8000) // cx of a range kept at the centre whatever its X / cx діапазону, що тримається центру за будь-якого X
#define HUD_VERTEX (-0x7FFF) // cx of a range whose every vertex goes to its own edge / cx діапазону, кожна вершина якого йде до свого краю

// Between these calls the primitives passed to Port_HudPrims are HUD. on: 0 — nothing is registered (e.g. a split
// screen), 1 — each goes to the edge its middle is nearest to, 2 — all go to the centre (a panel in the middle)
// Між цими викликами примітиви, передані в Port_HudPrims, належать до HUD. on: 0 — нічого не реєструємо (напр.
// розділений екран), 1 — кожен до того краю, ближче до якого його середина, 2 — усі до центру (панель посередині)
void Port_HudBegin(int on) {
    sHudOn = on;
}

// The HUD scale of the current frame (4096 — not narrowed): for what the game draws straight into VRAM
// Масштаб HUD поточного кадру (4096 — без звуження): для того, що гра малює просто у VRAM
int Port_HudScale(void) {
    return sAspect != ASPECT_4_3 && sWideFrame ? g_gteWideScale : 4096;
}

void Port_HudEnd(void) {
    sHudOn = 0;
}

// A line or shape between two HUD parts: each vertex goes to the edge of the third it is in, so the shape stretches
// with the frame (the grey lines from the side panels to the item counter)
// Лінія чи фігура між двома частинами HUD: кожна вершина йде до краю своєї третини, тож фігура розтягується разом із
// кадром (сірі лінії від бічних панелей до лічильника предметів)
void Port_HudSpan(const void* begin, const void* end) {
    if (sHudOn == 1) HudAdd(begin, end, HUD_VERTEX, HUD_VERTEX, sHudGen);
}

void Port_HudPrims(const void* begin, const void* end, int x0, int x1) {
    if (sHudOn == 2) {
        x0 = x1 = HUD_CENTER;
    }
    if (sHudOn) HudAdd(begin, end, x0, x1, sHudGen);
}

void Port_HudStatic(const void* begin, const void* end, int x0, int x1) {
    HudAdd(begin, end, x0, x1, 0);
}

// The dashboard is allocated anew: its old ranges may hold anything now / Панель приладів виділено заново: у її старих
// діапазонах тепер може бути що завгодно
void Port_HudClear(void) {
    int i, n = 0;
    for (i = 0; i < sHudN; i++) {
        if (sHud[i].gen != 0) sHud[n++] = sHud[i];
    }
    sHudN = n;
}

static int CmpHud(const void* a, const void* b) {
    unsigned int x = ((const HudRange*)a)->b, y = ((const HudRange*)b)->b;
    return x < y ? -1 : x > y;
}

// PsyCross, for every primitive drawn: 1 if it is HUD in a wide frame; then *anchorX is the X to narrow it towards
// and *scale how much
// PsyCross, для кожного намальованого примітива: 1, якщо це HUD у широкому кадрі; тоді *anchorX — X, до якого його
// звужувати, а *scale — наскільки
int Port_HudAnchor(unsigned int addr, int frameW, int* anchorX, float* scale) {
    int lo, hi;
    const HudRange* r;

    if (sHudN == 0 || sAspect == ASPECT_4_3 || !sWideFrame || g_gteWideScale == 4096) return 0;
    if (!sHudSorted) {
        qsort(sHud, sHudN, sizeof(HudRange), CmpHud);
        sHudSorted = 1;
    }
    lo = 0;
    hi = sHudN - 1;
    while (lo < hi) { // the last range with b <= addr / останній діапазон з b <= addr
        int mid = (lo + hi + 1) / 2;
        if (sHud[mid].b <= addr) lo = mid; else hi = mid - 1;
    }
    r = &sHud[lo];
    if (addr < r->b || addr >= r->e) return 0;
    if (r->cx == HUD_VERTEX) {
        *anchorX = -1;
    } else if (r->cx == HUD_CENTER) {
        *anchorX = frameW / 2;
    } else {
        *anchorX = r->cx * 3 < frameW ? 0 : r->cx * 3 > frameW * 2 ? frameW : frameW / 2;
    }
    *scale = g_gteWideScale / 4096.0f;
    return 1;
}

#ifdef RRJ_BOT
PORT_PS1_PTR_EXTERN(unsigned char, gGameState);

// RRJ_BENCH=1 (Switch, docked): what each graphics setting costs the GPU. During a race it takes the settings of kBench in
// turns, 45 frames each, so that all of them see the same road, and writes the average time of each after every round
// RRJ_BENCH=1 (Switch, у доці): скільки коштує GPU кожне графічне налаштування. Під час гонки по черзі бере налаштування з
// kBench, по 45 кадрів, щоб усі бачили ту саму дорогу, і після кожного кола пише середній час кожного
static void Bench(void) {
    static const struct {
        const char* name;
        int lines, fxaa, soft, bloom, sharpen, vivid, vignette, scanlines, shadowDist, drawDist;
    } kBench[] = {
        {"4K, all as the user has", 2160, 2, 3, 0, 3, 0, 1, 0, 6, 8},
        {"4K, no soft shadows", 2160, 2, 0, 0, 3, 0, 1, 0, 6, 8},
        {"4K, no post effects", 2160, 0, 3, 0, 0, 0, 0, 0, 6, 8},
        {"4K, every post effect", 2160, 2, 3, 3, 3, 3, 3, 3, 6, 8},
        {"4K, classic shadow distance", 2160, 2, 3, 0, 3, 0, 1, 0, 0, 8},
        {"4K, classic draw distance", 2160, 2, 3, 0, 3, 0, 1, 0, 6, 0},
        {"4K, no effects", 2160, 0, 0, 0, 0, 0, 0, 0, 6, 8},
        {"4K, no effects, classic distances", 2160, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {"1440p, all", 1440, 2, 3, 0, 3, 0, 1, 0, 6, 8},
        {"1440p, no effects", 1440, 0, 0, 0, 0, 0, 0, 0, 6, 8},
        {"1080p, all", 1080, 2, 3, 0, 3, 0, 1, 0, 6, 8},
        {"1080p, all but FXAA", 1080, 0, 3, 0, 3, 0, 1, 0, 6, 8},
        {"1080p, no effects", 1080, 0, 0, 0, 0, 0, 0, 0, 6, 8},
    };
    enum { NUM = sizeof(kBench) / sizeof(kBench[0]), FRAMES = 45, SKIP = 15 };
    extern double g_portGpuLastSec;
    static double sSum[NUM];
    static int sCount[NUM], sOn = -1, sItem, sFrame, sRound;
    unsigned char* gs = PORT_PS1_PTR(unsigned char, gGameState);
    int i, w, h;

    if (sOn < 0) sOn = SDL_getenv("RRJ_BENCH") != NULL && Plat_FixedScreen();
    if (!sOn || !sWideFrame || gs == NULL || gs[0] != 1 || Plat_ResolutionLocked(&w, &h)) return;
    sBench = 1;
    if (sFrame >= SKIP) {
        sSum[sItem] += g_portGpuLastSec;
        sCount[sItem]++;
    }
    if (++sFrame >= FRAMES) {
        sFrame = 0;
        if (++sItem == NUM) {
            sItem = 0;
            fprintf(stderr, "bench: round %d\n", ++sRound);
            for (i = 0; i < NUM; i++) fprintf(stderr, "bench: %6.2f ms  %s\n", sSum[i] * 1000.0 / sCount[i], kBench[i].name);
        }
    }
    sFsH = kBench[sItem].lines;
    sFsW = sFsH * 16 / 9;
    g_fx.fixedRes = 1;
    g_fx.fxaa = kBench[sItem].fxaa;
    g_fx.softShadows = kBench[sItem].soft;
    g_fx.bloom = kBench[sItem].bloom;
    g_fx.sharpen = kBench[sItem].sharpen;
    g_fx.vivid = kBench[sItem].vivid;
    g_fx.vignette = kBench[sItem].vignette;
    g_fx.scanlines = kBench[sItem].scanlines;
    sShadowDist = kBench[sItem].shadowDist;
    sDrawDist = kBench[sItem].drawDist;
}
#endif

// Called by GR_SwapWindow for every shown frame: where the picture goes in the window (rect: x, y from the top
// left, w, h) and the size to draw the scene at. The scene is drawn at the size it is shown at (sharp in any
// window), or at the chosen resolution in full screen
// Викликає GR_SwapWindow для кожного показаного кадру: куди у вікні йде картинка (rect: x, y від верхнього лівого
// кута, w, h) і з яким розміром малювати сцену. Сцену малюємо такого розміру, з яким її показують (чітко в будь-
// якому вікні), або з вибраною роздільністю на повному екрані
void Port_VideoLayout(int drawW, int drawH, int* sceneW, int* sceneH, int rect[4]) {
    double wide = sAspect == ASPECT_16_9 ? 16.0 / 9.0 : (double)drawW / drawH;
    double a = 4.0 / 3.0;
    int lw, lh;

    if (!sMenuOpen) { // the menu shows the same frame again and again / меню знову й знову показує той самий кадр
        sMenuFrame = sForce2D > 0;
        if (sMenuFrame) { // a menu, even with 3D models in it / меню, навіть із 3D-моделями
            sForce2D--;
            sWideFrame = 0;
            s2dFrames = 30;
        } else if (g_gteProjections != 0) {
            sWideFrame = 1;
            s2dFrames = 0;
        } else if (++s2dFrames >= 30) {
            sWideFrame = 0;
        }
        g_gteProjections = 0;
        HudNextFrame();
#ifdef RRJ_BOT
        Bench();
#endif
    }
    if (sAspect == ASPECT_4_3 || sMenuFrame) { // a menu's 3D models keep the 4:3 projection / 3D-моделі меню лишаються в проєкції 4:3
        g_gteWideScale = 4096;
    } else {
        g_gteWideScale = (int)(4096.0 * (4.0 / 3.0) / wide + 0.5);
        if (sWideFrame) a = wide;
    }

    Fit(a, drawW, drawH, &rect[2], &rect[3]);
    rect[0] = (drawW - rect[2]) / 2;
    rect[1] = (drawH - rect[3]) / 2;
    if (sFullscreen && sFsW > 0 && !Plat_ResolutionLocked(&lw, &lh)) {
        Fit(a, sFsW, sFsH, sceneW, sceneH);
    } else {
        *sceneW = rect[2];
        *sceneH = rect[3];
    }
    if (sAa == AA_SSAA_2X || sAa == AA_SSAA_4X) {
        // 2 or 4 times as many pixels, but no larger than any OpenGL 3.3 GPU can draw
        // удвічі або вчетверо більше пікселів, але не більше, ніж намалює будь-який GPU з OpenGL 3.3
        double k = sAa == AA_SSAA_4X ? 2.0 : 1.41421356;
        if (*sceneW * k > 8192.0) k = 8192.0 / *sceneW;
        if (*sceneH * k > 8192.0) k = 8192.0 / *sceneH;
        if (k > 1.0) {
            *sceneW = (int)(*sceneW * k + 0.5);
            *sceneH = (int)(*sceneH * k + 0.5);
        }
    }
}

// ---------------------------------------------------------------- resolutions / роздільності

typedef struct { int w, h; } Size;
static Size sModes[64];
static int sNumModes;

static void AddMode(int w, int h) {
    int i;
    for (i = 0; i < sNumModes; i++) {
        if (sModes[i].w == w && sModes[i].h == h) return;
    }
    if (sNumModes < (int)(sizeof(sModes) / sizeof(sModes[0]))) {
        sModes[sNumModes].w = w;
        sModes[sNumModes].h = h;
        sNumModes++;
    }
}

static int CmpSize(const void* a, const void* b) {
    const Size* x = (const Size*)a;
    const Size* y = (const Size*)b;
    return x->w * x->h != y->w * y->h ? x->w * x->h - y->w * y->h : x->w - y->w;
}

// The list for the current display mode: window sizes that fit the screen, or, in full screen, "desktop" (0x0)
// and the display's modes
// Список для поточного режиму показу: розміри вікна, що вміщаються на екрані, або, на повному екрані, «робочий
// стіл» (0x0) і режими дисплея
static void BuildModes(void) {
    static const Size kWindow[] = {{640, 480},   {800, 600},   {960, 720},   {1024, 768},  {1280, 720},
                                   {1280, 960},  {1366, 768},  {1440, 1080}, {1600, 900},  {1600, 1200},
                                   {1920, 1080}, {1920, 1440}, {2560, 1440}, {2880, 2160}, {3840, 2160}};
    int i;

    sNumModes = 0;
    if (sFullscreen) {
        int d = SDL_GetWindowDisplayIndex(Window());
        int n = SDL_GetNumDisplayModes(d < 0 ? 0 : d);
        int w, h;
        for (i = 0; i < n; i++) {
            SDL_DisplayMode m;
            if (SDL_GetDisplayMode(d < 0 ? 0 : d, i, &m) == 0 && m.w >= 640 && m.h >= 480) AddMode(m.w, m.h);
        }
        for (i = 0; Plat_SupersampleMode(i, &w, &h); i++) AddMode(w, h);
        qsort(sModes, sNumModes, sizeof(Size), CmpSize);
        memmove(&sModes[1], &sModes[0], sizeof(Size) * (sNumModes < 63 ? sNumModes : 63));
        sModes[0].w = sModes[0].h = 0;
        if (sNumModes < 64) sNumModes++;
    } else {
        int uw, uh;
        UsableArea(&uw, &uh);
        for (i = 0; i < (int)(sizeof(kWindow) / sizeof(kWindow[0])); i++) {
            if (kWindow[i].w <= uw && kWindow[i].h <= uh) AddMode(kWindow[i].w, kWindow[i].h);
        }
        if (sNumModes == 0) AddMode(640, 480);
    }
}

// The index of the current resolution in sModes, or of the nearest by area
// Індекс поточної роздільності в sModes або найближчої за площею
static int CurMode(void) {
    int w = sFullscreen ? sFsW : sWinW, h = sFullscreen ? sFsH : sWinH;
    int i, best = 0;
    long long bestDiff = -1;
    for (i = 0; i < sNumModes; i++) {
        long long diff = (long long)sModes[i].w * sModes[i].h - (long long)w * h;
        if (sModes[i].w == w && sModes[i].h == h) return i;
        if (diff < 0) diff = -diff;
        if (bestDiff < 0 || diff < bestDiff) {
            bestDiff = diff;
            best = i;
        }
    }
    return best;
}

// ---------------------------------------------------------------- menu actions / дії меню

static void ToggleFullscreen(void) {
    if (Plat_FixedScreen()) return; // always the whole screen / завжди весь екран
    sFullscreen = !sFullscreen;
    ApplyWindow();
    BuildModes();
    SaveSettings();
}

static void Change(int item, int dir) {
    int i;

    for (i = 0; i < EFFECTS_NUM; i++) {
        if (kEffects[i].item == item) {
            *kEffects[i].value = (*kEffects[i].value + FX_STEPS + dir) % FX_STEPS;
            SaveSettings();
            return;
        }
    }
    switch (item) {
    case ITEM_LIGHTING:
        sSmoothLighting = !sSmoothLighting;
        SaveSettings();
        break;
    case ITEM_VSYNC:
        g_cfg_swapInterval = !g_cfg_swapInterval;
        SaveSettings();
        break;
    case ITEM_DYNRES:
        g_fx.fixedRes = !g_fx.fixedRes;
        SaveSettings();
        break;
    case ITEM_HUD:
        sHudShown = !sHudShown;
        SaveSettings();
        break;
    case ITEM_AA:
        sAa = (sAa + AaCount() + dir) % AaCount();
        ApplyAa();
        SaveSettings();
        break;
    case ITEM_DISPLAY:
        ToggleFullscreen();
        break;
    case ITEM_RESOLUTION: {
        int cur = CurMode(), w = sFullscreen ? sFsW : sWinW, h = sFullscreen ? sFsH : sWinH;
        int i = cur, lw, lh;
        if (Plat_ResolutionLocked(&lw, &lh)) break;
        if (sModes[cur].w == w && sModes[cur].h == h) i += dir; // an exact match moves; a custom size goes to the nearest first / точний збіг зсуваємо; власний розмір спершу переходить до найближчого
        if (i < 0 || i >= sNumModes) break;
        if (sFullscreen) {
            sFsW = sModes[i].w;
            sFsH = sModes[i].h;
        } else {
            sWinW = sModes[i].w;
            sWinH = sModes[i].h;
            ApplyWindow();
        }
        SaveSettings();
        break;
    }
    case ITEM_ASPECT:
        sAspect = (sAspect + ASPECT_COUNT + dir) % ASPECT_COUNT;
        SaveSettings();
        break;
    case ITEM_DRAWDIST:
        sDrawDist += dir; // a slider: it stops at the ends / повзунок: на краях зупиняється
        if (sDrawDist < 0) sDrawDist = 0;
        if (sDrawDist >= DRAWDIST_STEPS) sDrawDist = DRAWDIST_STEPS - 1;
        SaveSettings();
        break;
    case ITEM_SHADOWS:
        sShadowDist += dir;
        if (sShadowDist < 0) sShadowDist = 0;
        if (sShadowDist >= SHADOWDIST_STEPS) sShadowDist = SHADOWDIST_STEPS - 1;
        SaveSettings();
        break;
    case ITEM_WOBBLE:
        g_gtePrecise = !g_gtePrecise;
        SaveSettings();
        break;
    case ITEM_CONTROLS:
        Port_ControlsSet((Port_ControlsGet() + CONTROLS_COUNT + dir) % CONTROLS_COUNT);
        break;
    }
}

int Port_DrawDistance(void) {
    return kDrawDist[sDrawDist];
}

int Port_ShadowDistance(void) {
    return kShadowDist[sShadowDist];
}

int Port_SmoothLighting(void) {
    return sSmoothLighting;
}

int Port_HudShown(void) {
    return sHudShown;
}

int Port_WobbleFix(void) {
    return g_gtePrecise;
}

static void OpenPage(int graphics) {
    sGraphicsPage = graphics;
    sSel = graphics ? kPageGraphics[0] : ITEM_GRAPHICS;
}

// Esc, B: from the page GRAPHICS back to SETTINGS, from there to the game
// Esc, B: зі сторінки GRAPHICS назад до SETTINGS, звідти — до гри
static void GoBack(void) {
    if (sGraphicsPage) {
        OpenPage(0);
    } else {
        sMenuClose = 1;
    }
}

static void Activate(void) {
    switch (sSel) {
    case ITEM_GRAPHICS:
        OpenPage(1);
        break;
    case ITEM_BACK:
        OpenPage(0);
        break;
    case ITEM_RESUME:
        sMenuClose = 1;
        break;
    case ITEM_QUIT:
        SaveSettings();
        // all the way out: during play the menu runs inside the VSync callback, which holds the lock as well; the
        // exit (main_switch.c) can only stop the port's threads when it is free
        // повністю: під час гри меню працює всередині функції VSync, яка теж тримає замок; вихід (main_switch.c) може
        // зупинити потоки порту, лише коли замок вільний
        while (PortIrq_HeldByMe()) PortIrq_Unlock();
        Port_TimerShutdown(); // no interrupt handlers while the frame is abandoned / жодних обробників переривань, поки кадр покинуто
        exit(0);
    default:
        Change(sSel, 1);
        break;
    }
}

static const int* Page(int* count) {
    static int page[GRAPHICS_NUM];
    int i, n = 0;

    if (!sGraphicsPage) {
        *count = (int)(sizeof(kPageMain) / sizeof(int));
        return kPageMain;
    }
    for (i = 0; i < GRAPHICS_NUM; i++) { // DYNAMIC RES is a setting of the Switch only / DYNAMIC RES — налаштування лише для Switch
        if (kPageGraphics[i] != ITEM_DYNRES || Plat_FixedScreen()) page[n++] = kPageGraphics[i];
    }
    *count = n;
    return page;
}

static void Move(int dir) {
    int n, i = 0;
    const int* page = Page(&n);
    while (i < n - 1 && page[i] != sSel) i++;
    sSel = page[(i + n + dir) % n];
}

// Whether the settings menu runs (PsyCross turns the motors off meanwhile)
// Чи працює меню налаштувань (PsyCross тим часом вимикає мотори)
int Port_MenuOpen(void) {
    return sMenuOpen;
}

void Port_MenuRequest(void) {
    if (!sMenuOpen) sMenuRequest = 1;
}

// The left stick moves through the menu too: one step each time it leaves the middle
// Лівий стик теж переміщує по меню: один крок щоразу, як він виходить із середини
static void StickInput(int axis, int value) {
    static int sX, sY;
    int* s = axis == SDL_CONTROLLER_AXIS_LEFTX ? &sX : axis == SDL_CONTROLLER_AXIS_LEFTY ? &sY : NULL;
    int dir = value < -16384 ? -1 : value > 16384 ? 1 : 0;
    if (s == NULL || dir == *s) return;
    *s = dir;
    if (dir == 0) return;
    if (axis == SDL_CONTROLLER_AXIS_LEFTY) {
        Move(dir);
    } else if (sSel <= ITEM_LAST_SETTING) {
        Change(sSel, dir);
    }
}

// PsyCross passes every SDL event here first; 1 — the port took it
// PsyCross спершу передає сюди кожну подію SDL; 1 — порт її забрав
int Port_EventHook(SDL_Event* e) {
    switch (e->type) {
    case SDL_QUIT:
        SaveSettings();
        return 0;
    case SDL_WINDOWEVENT:
        if (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED && !sFullscreen &&
            !(SDL_GetWindowFlags(Window()) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) {
            sWinW = e->window.data1; // a window resized by hand keeps its size / вікно, розмір якого змінили вручну, його зберігає
            sWinH = e->window.data2;
        } else if (e->window.event == SDL_WINDOWEVENT_CLOSE) {
            SaveSettings();
        }
        return 0;
    case SDL_KEYDOWN: {
        int k = e->key.keysym.scancode;
        if ((k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_KP_ENTER) && (e->key.keysym.mod & KMOD_ALT)) {
            if (!e->key.repeat) ToggleFullscreen();
            return 1;
        }
        if (!sMenuOpen) {
            if (k != SDL_SCANCODE_ESCAPE) return 0;
            if (!e->key.repeat) sMenuRequest = 1;
            return 1;
        }
        if (!sMenuVisible) return 1;
        switch (k) {
        case SDL_SCANCODE_UP: Move(-1); break;
        case SDL_SCANCODE_DOWN: Move(1); break;
        case SDL_SCANCODE_LEFT: if (sSel <= ITEM_LAST_SETTING) Change(sSel, -1); break;
        case SDL_SCANCODE_RIGHT: if (sSel <= ITEM_LAST_SETTING) Change(sSel, 1); break;
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE:
            if (!e->key.repeat) Activate();
            break;
        case SDL_SCANCODE_ESCAPE:
        case SDL_SCANCODE_BACKSPACE:
            if (!e->key.repeat) GoBack();
            break;
        }
        return 1;
    }
    case SDL_CONTROLLERBUTTONDOWN:
        if (!sMenuOpen) return 0;
        if (!sMenuVisible) return 1;
        switch (e->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: Move(-1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: Move(1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: if (sSel <= ITEM_LAST_SETTING) Change(sSel, -1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: if (sSel <= ITEM_LAST_SETTING) Change(sSel, 1); break;
        case SDL_CONTROLLER_BUTTON_A: Activate(); break; // the bottom button (Cross) / нижня кнопка (Хрестик)
        case SDL_CONTROLLER_BUTTON_B: GoBack(); break;
        case SDL_CONTROLLER_BUTTON_START:
        case SDL_CONTROLLER_BUTTON_BACK: sMenuClose = 1; break;
        }
        return 1;
    case SDL_CONTROLLERAXISMOTION:
        if (!sMenuOpen) return 0;
        if (sMenuVisible) StickInput(e->caxis.axis, e->caxis.value);
        return 1;
    }
    return 0;
}

// 1 while a key or pad button the menu uses is held: the game must not get it after the menu closes
// 1, поки утримано клавішу чи кнопку пада, яку використовує меню: після закриття меню вона не має дістатися грі
static int AnyHeld(void) {
    static const int kKeys[] = {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_SPACE, SDL_SCANCODE_ESCAPE,
                                SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
                                SDL_SCANCODE_RIGHT};
    const Uint8* keys = SDL_GetKeyboardState(NULL);
    int i, b;

    for (i = 0; i < (int)(sizeof(kKeys) / sizeof(kKeys[0])); i++) {
        if (keys[kKeys[i]]) return 1;
    }
    for (i = 0; i < SDL_NumJoysticks(); i++) {
        SDL_GameController* gc;
        if (!SDL_IsGameController(i)) continue;
        gc = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
        if (gc == NULL) continue;
        for (b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) {
            if (SDL_GameControllerGetButton(gc, (SDL_GameControllerButton)b)) return 1;
        }
    }
    return 0;
}

// Between two frames on the game thread: if the menu was asked for, runs it until it is closed
// Між двома кадрами в потоці гри: якщо меню викликали, виконує його, доки його не закриють
void Port_MenuCheck(void) {
    double until;

    if (!sMenuRequest || sMenuOpen || SDL_ThreadID() != gPortGameThread) return;
    sMenuRequest = 0;
    // the sound first, then the lock: the mixer's lock is taken inside the "interrupt" one, never the other way
    // спершу звук, потім замок: замок мікшера беруть усередині замка «переривань», ніколи навпаки
    SpuMix_Pause(1);
    PortIrq_Lock();
    sMenuOpen = sMenuVisible = 1;
    sMenuClose = 0;
    sGraphicsPage = 0;
    sSel = kPageMain[0];
    BuildModes();
    while (!sMenuClose) {
        PsyX_UpdateInput(); // the events go through Port_EventHook / події проходять через Port_EventHook
        PsyX_Present();
        SDL_Delay(15);
    }
    sMenuVisible = 0;
    until = PortClock_Seconds() + 2.0;
    do {
        PsyX_UpdateInput();
        PsyX_Present();
        SDL_Delay(15);
    } while (AnyHeld() && PortClock_Seconds() < until);
    sMenuOpen = 0;
    sMenuRequest = 0;
    SaveSettings();
    PortIrq_Unlock();
    Port_ResyncTime();
    SpuMix_Pause(0);
}

// ---------------------------------------------------------------- drawing / малювання

#define PANEL_W 288
#define PANEL_H 216
#define RGBA(r, g, b) ((unsigned)(r) | ((unsigned)(g) << 8) | ((unsigned)(b) << 16) | 0xFF000000u)

static unsigned sPanel[PANEL_W * PANEL_H];

static void FillRect(int x, int y, int w, int h, unsigned c) {
    int i, j;
    for (j = y; j < y + h; j++) {
        for (i = x; i < x + w; i++) {
            if (i >= 0 && i < PANEL_W && j >= 0 && j < PANEL_H) sPanel[j * PANEL_W + i] = c;
        }
    }
}

// Text in the PsyQ debug font: 8x8 glyphs for ASCII 33..96 (capitals; a space is just skipped), 16 to a row,
// 4 bits a pixel
// Текст налагоджувальним шрифтом PsyQ: гліфи 8x8 для ASCII 33..96 (великі літери; пробіл просто пропускаємо), по
// 16 у рядку, 4 біти на піксель
static void Text(int x, int y, const char* s, unsigned c) {
    const unsigned char* tim = PsyX_DebugFont();
    const unsigned char* img;
    int stride, px, py;

    if (tim[0] != 0x10) return;
    img = tim + 8 + (tim[8] | tim[9] << 8); // after the CLUT block / після блоку CLUT
    stride = (img[8] | img[9] << 8) * 2;     // the width is in halfwords / ширина — у півсловах
    img += 12;
    for (; *s; s++, x += 8) {
        int ch = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
        int gx, gy;
        if (ch < 33 || ch > 96) continue;
        gx = ((ch - 33) % 16) * 8;
        gy = ((ch - 33) / 16) * 8;
        for (py = 0; py < 8; py++) {
            for (px = 0; px < 8; px++) {
                int bx = gx + px;
                int v = (img[(gy + py) * stride + bx / 2] >> ((bx & 1) * 4)) & 15;
                if (v && x + px < PANEL_W && y + py < PANEL_H) sPanel[(y + py) * PANEL_W + x + px] = c;
            }
        }
    }
}

// A slider's value: CLASSIC at step 0, else a bar of steps - 1 cells and the distance
// Значення повзунка: CLASSIC на кроці 0, інакше смуга зі steps - 1 клітинок і дальність
static void SliderValue(char* out, int size, int step, int steps, int percent) {
    char bar[16];
    int i;
    if (step == 0) {
        snprintf(out, size, "CLASSIC");
        return;
    }
    for (i = 1; i < steps && i < (int)sizeof(bar); i++) bar[i - 1] = i <= step ? '#' : '-';
    bar[i - 1] = 0;
    snprintf(out, size, "%s %d.%02dX", bar, percent / 100, percent % 100);
}

static void ItemValue(int item, char* out, int size) {
    static const char* const kSteps[FX_STEPS] = {"OFF", "LOW", "MEDIUM", "HIGH"};
    int w, h, i;

    for (i = 0; i < EFFECTS_NUM; i++) {
        if (kEffects[i].item == item) {
            snprintf(out, size, "%s", kSteps[*kEffects[i].value]);
            return;
        }
    }
    switch (item) {
    case ITEM_LIGHTING:
        snprintf(out, size, "%s", sSmoothLighting ? "SMOOTH" : "CLASSIC");
        break;
    case ITEM_VSYNC:
        snprintf(out, size, "%s", g_cfg_swapInterval ? "ON" : "OFF");
        break;
    case ITEM_DYNRES:
        snprintf(out, size, "%s", g_fx.fixedRes ? "OFF" : "ON");
        break;
    case ITEM_HUD:
        snprintf(out, size, "%s", sHudShown ? "ON" : "OFF");
        break;
    case ITEM_AA:
        snprintf(out, size, "%s", kAaName[sAa]);
        break;
    case ITEM_DISPLAY:
        snprintf(out, size, "%s", sFullscreen ? "FULL SCREEN" : "WINDOW");
        break;
    case ITEM_RESOLUTION:
        if (Plat_ResolutionLocked(&w, &h)) {
            snprintf(out, size, "%d X %d", w, h);
        } else if (sFullscreen && sFsW == 0) {
            snprintf(out, size, "%s", Plat_FixedScreen() ? "AUTO" : "DESKTOP"); // a console: what the dock shows / консоль: те, що показує док
        } else if (sFullscreen) {
            snprintf(out, size, "%d X %d", sFsW, sFsH);
        } else {
            snprintf(out, size, "%d X %d", sWinW, sWinH);
        }
        break;
    case ITEM_ASPECT:
        snprintf(out, size, "%s", kAspectName[sAspect]);
        break;
    case ITEM_DRAWDIST:
        SliderValue(out, size, sDrawDist, DRAWDIST_STEPS, kDrawDist[sDrawDist]);
        break;
    case ITEM_SHADOWS:
        SliderValue(out, size, sShadowDist, SHADOWDIST_STEPS, kShadowDist[sShadowDist]);
        break;
    case ITEM_WOBBLE:
        snprintf(out, size, "%s", g_gtePrecise ? "ON" : "OFF");
        break;
    case ITEM_CONTROLS:
        snprintf(out, size, "%s", Port_ControlsGet() == CONTROLS_MODERN ? "MODERN" : "CLASSIC");
        break;
    default:
        out[0] = 0;
        break;
    }
}

// Called by GR_SwapWindow after the picture is in the window / Викликає GR_SwapWindow, коли картинка вже у вікні
void Port_DrawOverlay(int drawW, int drawH) {
    static const char* const kLabels[ITEM_COUNT] = {
        "DISPLAY", "RESOLUTION", "ASPECT RATIO", "DRAW DISTANCE", "SHADOWS", "WOBBLE FIX", "CONTROLS",
        "ANTI-ALIASING", "SOFT SHADOWS", "BLOOM", "SHARPEN", "VIVID COLOR", "VIGNETTE", "SCANLINES",
        "VSYNC", "DYNAMIC RES", "HUD", "LIGHTING", "GRAPHICS...", "RESUME", "QUIT GAME", "BACK"};
    const unsigned bg = RGBA(16, 16, 24), border = RGBA(150, 150, 170), bar = RGBA(120, 20, 20);
    const unsigned text = RGBA(200, 200, 200), hi = RGBA(255, 220, 60);
    int i, n, scale, lw, lh;
    const int* page = Page(&n);
    const int locked = Plat_ResolutionLocked(&lw, &lh);

    if (!sMenuVisible) return;
    FillRect(0, 0, PANEL_W, PANEL_H, border);
    FillRect(2, 2, PANEL_W - 4, PANEL_H - 4, bg);
    Text((PANEL_W - 8 * 8) / 2, 10, sGraphicsPage ? "GRAPHICS" : "SETTINGS", hi);
    for (i = 0; i < n; i++) {
        const int item = page[i];
        int y = 28 + i * 12 + (item > ITEM_LAST_SETTING && item != ITEM_GRAPHICS ? 4 : 0);
        char v[40], line[48];
        unsigned c = item == sSel ? hi : text;
        if (item == sSel) FillRect(6, y - 2, PANEL_W - 12, 12, bar);
        Text(16, y, kLabels[item], c);
        ItemValue(item, v, sizeof(v));
        if (v[0]) {
            snprintf(line, sizeof(line), item == sSel && !(locked && item == ITEM_RESOLUTION) ? "< %s >" : "  %s", v); // no arrows: not to be changed / без стрілок: не змінюється
            Text(136, y, line, c);
        }
    }
    if (sSel == ITEM_CONTROLS) { // what the scheme does in a race / що схема робить у гонці
        char h[4][40];
        Port_ControlsHint(h);
        for (i = 0; i < 4; i++) Text((PANEL_W - (int)strlen(h[i]) * 8) / 2, PANEL_H - 64 + i * 12, h[i], text);
    }
    if (sSel == ITEM_SOFTSHADOWS || sSel == ITEM_HUD) Text((PANEL_W - 28 * 8) / 2, PANEL_H - 32, "SHOWN AFTER THE GAME RESUMES", border); // the paused frame is not drawn anew / кадр на паузі не малюється наново
    if (sSel == ITEM_DYNRES) Text((PANEL_W - 28 * 8) / 2, PANEL_H - 30, g_fx.fixedRes ? "KEEPS RESOLUTION, NOT 60 FPS" : "LOWERS RESOLUTION FOR 60 FPS", border);
    if (sGraphicsPage) {
        Text((PANEL_W - 13 * 8) / 2, PANEL_H - 16, "ESC / B: BACK", border);
    } else {
        Text((PANEL_W - 19 * 8) / 2, PANEL_H - 16, "ESC / START: RESUME", border);
    }

    scale = drawW * 6 / 10 / PANEL_W;
    if (drawH * 6 / 10 / PANEL_H < scale) scale = drawH * 6 / 10 / PANEL_H;
    if (scale < 1) scale = 1;
    PsyX_DrawOverlay(sPanel, PANEL_W, PANEL_H, (drawW - PANEL_W * scale) / 2, (drawH - PANEL_H * scale) / 2, scale);
}
