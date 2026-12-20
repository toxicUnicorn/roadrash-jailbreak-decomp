// PC port: the control schemes for gamepads. CLASSIC is the game's own digital layout as the patched PsyCross maps
// a pad (the d-pad or the left stick steers, every button keeps its PlayStation role). MODERN, while a race runs
// (gGameState->mode == 1), turns the pad into the same PlayStation buttons in another way: the right trigger is the
// throttle, the left trigger the brake, the bumpers punch and both together look back, A is the nitro, B the kick,
// X changes the weapon, Y taunts, View is the camera; the stick clicks are not used. The stick and the triggers also
// drive the game's analog control (Port_PadAnalog): the steering and the throttle follow how far they are pushed.
// In the menus and the pause menu MODERN acts like CLASSIC, so A still confirms. The choice is kept in rrj.ini,
// section [input].
// The game's default layout (gPadLayouts row 0, src/views.c Pad_Frame): Cross — throttle (two quick presses:
// wheelie), Square — brake, Down — nitro, L1/R1 — punches, R2 — kick, Triangle — weapon, L2 — taunt, Circle — look
// back, Select — camera, Start — pause; Up/Down with a punch or a kick give the special moves.
// ПК-порт: схеми керування для геймпадів. CLASSIC — власна цифрова розкладка гри в тому вигляді, як пад відображає
// PsyCross із латкою (кермує хрестовина або лівий стик, кожна кнопка зберігає свою роль із PlayStation). MODERN, поки
// йде гонка (gGameState->mode == 1), перетворює пад на ті самі кнопки PlayStation інакше: правий курок — газ, лівий —
// гальмо, бампери — удари руками, а обидва разом — огляд назад, A — нітро, B — удар ногою, X — зміна зброї, Y —
// лайка, View — камера; натискання стиків не використано. Стик і курки ще й живлять аналогове керування гри
// (Port_PadAnalog): кермо й газ залежать від того, наскільки їх відхилено. У меню й меню паузи MODERN діє як
// CLASSIC, тож A і далі підтверджує. Вибір зберігається в rrj.ini, розділ [input].
// Типова розкладка гри (рядок 0 gPadLayouts, src/views.c Pad_Frame): Cross — газ (два швидкі натискання — віллі),
// Square — гальмо, Down — нітро, L1/R1 — удари руками, R2 — удар ногою, Triangle — зброя, L2 — лайка, Circle — огляд
// назад, Select — камера, Start — пауза; Up/Down разом з ударом дають особливі прийоми.
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "port.h"

PORT_PS1_PTR_EXTERN(unsigned char, gGameState); // byte 0 — the game mode (1 — a race runs) / байт 0 — режим гри (1 — йде гонка)

// PlayStation buttons as PsyCross keeps them (a bit is 0 while the button is held)
// Кнопки PlayStation у тому вигляді, як їх зберігає PsyCross (біт 0, поки кнопку тримають)
enum {
    PS_SELECT = 0x1,
    PS_L3 = 0x2,
    PS_R3 = 0x4,
    PS_START = 0x8,
    PS_UP = 0x10,
    PS_RIGHT = 0x20,
    PS_DOWN = 0x40,
    PS_LEFT = 0x80,
    PS_L2 = 0x100,
    PS_R2 = 0x200,
    PS_L1 = 0x400,
    PS_R1 = 0x800,
    PS_TRIANGLE = 0x1000,
    PS_CIRCLE = 0x2000,
    PS_CROSS = 0x4000,
    PS_SQUARE = 0x8000,
};

// A single bumper punches only after this wait, so both bumpers pressed together look back without a punch first; a
// tap shorter than the wait still sends its punch for BUMPER_TAP polls, so the game sees it
// Одиночний бампер б'є лише після цього очікування, тож обидва бампери, натиснуті разом, дають огляд назад без удару;
// натискання, коротше за очікування, однаково надсилає удар протягом BUMPER_TAP опитувань, щоб гра його побачила
#define BUMPER_WAIT 50 // ms / мс
#define BUMPER_TAP 4
// A trigger turns a button on past ON and off below OFF, so one held near the threshold does not flicker (two quick
// presses of the throttle are a wheelie)
// Курок вмикає кнопку за ON і вимикає нижче OFF, тож утримуваний біля порогу не мерехтить (два швидкі натискання
// газу — це віллі)
#define TRIGGER_ON 8192
#define TRIGGER_OFF 4096

static const char* const kSchemeIni[CONTROLS_COUNT] = {"classic", "modern"};
static int sScheme = -1; // CONTROLS_*, -1 — not read from rrj.ini yet / ще не прочитано з rrj.ini

int Port_ControlsGet(void) {
    if (sScheme < 0) {
        char v[32];
        int i;
        Plat_IniGet("input", "controls", kSchemeIni[CONTROLS_CLASSIC], v, sizeof(v));
        sScheme = CONTROLS_CLASSIC;
        for (i = 0; i < CONTROLS_COUNT; i++) {
            if (SDL_strcasecmp(v, kSchemeIni[i]) == 0) sScheme = i;
        }
    }
    return sScheme;
}

void Port_ControlsSet(int scheme) {
    sScheme = scheme;
    Plat_IniSet("input", "controls", kSchemeIni[scheme]);
}

#define MAX_PADS 4

// Per pad: whether the last poll was in MODERN race mapping, the SDL buttons held when the mapping changed (kept
// from the game until released: A that confirmed RESUME in the pause menu must not fire the nitro), the trigger
// states and the bumpers
// Для кожного пада: чи було останнє опитування у відображенні гонки MODERN, кнопки SDL, утримувані в момент зміни
// відображення (їх не показуємо грі, доки не відпустять: A, якою підтвердили RESUME в меню паузи, не має вмикати
// нітро), стан курків і бамперів
static struct {
    SDL_GameController* pad;
    int race;
    Uint32 blocked; // bits 1 << SDL_GameControllerButton / біти 1 << SDL_GameControllerButton
    int gas, brake;
    int bumpers;          // bumpers held at the last poll, bit 0 LB, bit 1 RB / бампери на минулому опитуванні
    int look;             // looking back until both bumpers are released / огляд назад, доки не відпустять обидва бампери
    Uint32 bumpT;         // when the single bumper went down / коли натиснули одиночний бампер
    unsigned short tap;   // the punch of a short tap / удар короткого натискання
    int tapPolls;         // polls left to send it / скільки опитувань ще його надсилати
} sPads[MAX_PADS];

// The state of PsyCross slot `slot`; a new pad in the slot starts from scratch
// Стан слота PsyCross `slot`; новий пад у слоті починає з нуля
static void PadState(int slot, SDL_GameController* c) {
    if (sPads[slot].pad != c) {
        memset(&sPads[slot], 0, sizeof(sPads[slot]));
        sPads[slot].pad = c;
    }
}

// A button with hysteresis: on past on, off below off / Кнопка з гістерезисом: увімкнена за on, вимкнена нижче off
static int Hysteresis(int* state, int value, int on, int off) {
    if (value > on) *state = 1;
    else if (value < off) *state = 0;
    return *state;
}

// MODERN while a race runs: the buttons the game sees (held — the bit is cleared); 0 — the caller maps as usual.
// A sends L3, which the game's own layouts for a digital pad leave unused; Pad_Frame (src/views.c, PC_PORT) starts
// the nitro on it. The game itself starts it with Down and a double throttle, which turns into a wheelie when the
// second press comes late.
// MODERN під час гонки: кнопки, які бачить гра (утримувана — біт скинуто); 0 — викликач відображає як звичайно.
// A надсилає L3, яку власні розкладки гри для цифрового пада не використовують; Pad_Frame (src/views.c, PC_PORT)
// вмикає на неї нітро. Сама гра вмикає його через Down і подвійний газ, що стає віллі, коли друге натискання
// запізнюється.
int Port_PadRemap(int slot, SDL_GameController* c, unsigned short* buttons) {
    static const struct {
        SDL_GameControllerButton from;
        unsigned short to;
    } kButtons[] = {
        {SDL_CONTROLLER_BUTTON_A, PS_L3},             // nitro (Pad_Frame) / нітро (Pad_Frame)
        {SDL_CONTROLLER_BUTTON_B, PS_R2},             // kick / удар ногою
        {SDL_CONTROLLER_BUTTON_X, PS_TRIANGLE},       // change the weapon / зміна зброї
        {SDL_CONTROLLER_BUTTON_Y, PS_L2},             // taunt / лайка
        {SDL_CONTROLLER_BUTTON_BACK, PS_SELECT},      // camera / камера
        {SDL_CONTROLLER_BUTTON_START, PS_START},      // pause / пауза
        {SDL_CONTROLLER_BUTTON_DPAD_UP, PS_UP},       // the d-pad stays as in the game: Up/Down for the special moves
        {SDL_CONTROLLER_BUTTON_DPAD_DOWN, PS_DOWN},   // хрестовина лишається як у грі: Up/Down для особливих прийомів
        {SDL_CONTROLLER_BUTTON_DPAD_LEFT, PS_LEFT},
        {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PS_RIGHT},
    };
    unsigned short held = 0;
    Uint32 down = 0;
    int i, k, race;

    if (c == NULL || slot < 0 || slot >= MAX_PADS || Port_ControlsGet() != CONTROLS_MODERN) return 0;
    k = slot;
    PadState(k, c);
    for (i = 0; i < SDL_CONTROLLER_BUTTON_MAX && i < 32; i++) {
        if (SDL_GameControllerGetButton(c, (SDL_GameControllerButton)i)) down |= 1u << i;
    }
    race = PORT_PS1_PTR(unsigned char, gGameState) != NULL && PORT_PS1_PTR(unsigned char, gGameState)[0] == 1;
    if (race != sPads[k].race) {
        sPads[k].race = race;
        sPads[k].blocked = down; // the buttons that did their job in the other mapping / кнопки, що вже спрацювали в іншому відображенні
    }
    // the port's menu reads the pad by itself: a button that closed it must not reach the game either
    // меню порту читає пад саме: кнопка, якою його закрили, теж не має дійти до гри
    if (Port_MenuOpen()) sPads[k].blocked = down;
    sPads[k].blocked &= down;
    if (!race) {
        sPads[k].tapPolls = 0; // a short punch does not wait for the race to go on / короткий удар не чекає продовження гонки
        if (sPads[k].blocked == 0) return 0;
        *buttons = 0xFFFF; // nothing until the held buttons are released / нічого, доки не відпустять утримувані кнопки
        return 1;
    }
    down &= ~sPads[k].blocked;
    for (i = 0; i < (int)(sizeof(kButtons) / sizeof(kButtons[0])); i++) {
        if (down & (1u << kButtons[i].from)) held |= kButtons[i].to;
    }
    // the bumpers: one punches (L1/R1), both together look back (Circle)
    // бампери: один б'є (L1/R1), обидва разом — огляд назад (Circle)
    {
        static const unsigned short kPunch[3] = {0, PS_L1, PS_R1};
        Uint32 now = SDL_GetTicks();
        int cur = ((down >> SDL_CONTROLLER_BUTTON_LEFTSHOULDER) & 1) |
                  (((down >> SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) & 1) << 1);
        int prev = sPads[k].bumpers, wasLook = sPads[k].look;

        sPads[k].bumpers = cur;
        if (cur == 3) sPads[k].look = 1;
        else if (cur == 0) sPads[k].look = 0;
        // a single bumper released before its wait ended: still a punch
        // одиночний бампер відпустили до кінця очікування: однаково удар
        if ((prev == 1 || prev == 2) && !(cur & prev) && !wasLook && now - sPads[k].bumpT < BUMPER_WAIT) {
            sPads[k].tap = kPunch[prev];
            sPads[k].tapPolls = BUMPER_TAP;
        }
        if (sPads[k].look) {
            held |= PS_CIRCLE;
        } else if (cur == 1 || cur == 2) {
            if (cur != prev) sPads[k].bumpT = now;
            if (now - sPads[k].bumpT >= BUMPER_WAIT) held |= kPunch[cur];
        }
        if (sPads[k].tapPolls > 0) {
            sPads[k].tapPolls--;
            held |= sPads[k].tap;
        }
    }
    if (Hysteresis(&sPads[k].gas, SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT), TRIGGER_ON,
                   TRIGGER_OFF)) {
        held |= PS_CROSS; // throttle / газ
    }
    if (Hysteresis(&sPads[k].brake, SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT), TRIGGER_ON,
                   TRIGGER_OFF)) {
        held |= PS_SQUARE; // brake / гальмо
    }
    // the stick steers through the game's analog steering (Port_PadAnalog), not as the d-pad
    // стик кермує через аналогове кермо гри (Port_PadAnalog), а не як хрестовина
    *buttons = (unsigned short)~held;
    return 1;
}

unsigned short PsyX_ForcedButtons(void); // timer_pc.c

int Port_PadAnalog(int slot, int* steer, int* pedal) {
    SDL_GameController* c;

    if (Port_ControlsGet() != CONTROLS_MODERN) return 0;
    c = PsyX_Pad_GetController(slot);
    // RRJ_PAD, RRJ_REMOTE (tests): Cross and Square are the triggers pushed all the way, Left and Right the stick; while the
    // script holds none of them a real pad works as usual
    // RRJ_PAD, RRJ_REMOTE (перевірки): Cross і Square — до кінця натиснуті курки, Left і Right — стик; поки сценарій нічого з
    // цього не тримає, справжній пад працює як звичайно
#ifdef RRJ_BOT
    const int remote = SDL_getenv("RRJ_REMOTE") != NULL;
#else
    const int remote = 0;
#endif
    if (slot == 0 && (SDL_getenv("RRJ_PAD") != NULL || remote)) {
        unsigned short b = PsyX_ForcedButtons() & 0xC0A0;
        if (b != 0 || c == NULL) {
            *steer = b & 0x80 ? 0 : b & 0x20 ? 255 : 0x7F;
            *pedal = b & 0x4000 ? 0 : b & 0x8000 ? 255 : 0x7F;
            return 1;
        }
    }
    if (c == NULL) return 0;
    if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT) ||
        SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) {
        return 0;
    }
    // -32768..32767 → 0..255 and the triggers 0..32767 → ±127 around 0x7F, the curve's centre; the game's curves
    // (Pad_AnalogCurve) have their own dead zone. The analog throttle replaces the throttle and brake buttons
    // (Racers_UpdatePhysics), so the triggers feed it
    // -32768..32767 → 0..255 і курки 0..32767 → ±127 довкола 0x7F, центру кривої; криві гри (Pad_AnalogCurve)
    // мають власну мертву зону. Аналоговий газ замінює кнопки газу й гальма (Racers_UpdatePhysics), тож його живлять
    // курки
    *steer = (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX) + 32768) >> 8;
    *pedal = 0x7F - (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) >> 8) +
             (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) >> 8);
    if (*pedal > 255) *pedal = 255;
    if (*pedal < 0) *pedal = 0;
    return 1;
}

#ifdef RRJ_BOT
int Port_Autopilot(void) {
    static int on = -1; // read once: it is asked every frame / читаємо раз: питають щокадру
    if (on < 0) on = SDL_getenv("RRJ_AUTOPILOT") == NULL ? 0 : SDL_max(1, atoi(SDL_getenv("RRJ_AUTOPILOT")));
    return on;
}

// RRJ_AUTOPILOT=<percent> (tests): the rivals ride at that part of their speed, so that the AI in player 1's place wins
// RRJ_AUTOPILOT=<відсотки> (тести): суперники їдуть на стільки відсотків своєї швидкості, щоб ШІ на місці гравця 1 вигравав
int Port_AutopilotRival(int speed) {
    const int percent = Port_Autopilot();

    return percent > 1 && percent < 100 ? speed / 100 * percent : speed;
}
#endif

// Button names of player 1's pad, by position (SDL keeps A at the bottom on every pad)
// Назви кнопок пада гравця 1 за положенням (SDL тримає A внизу на будь-якому паді)
enum { NAME_RT, NAME_LT, NAME_LB, NAME_RB, NAME_A, NAME_B, NAME_X, NAME_Y, NAME_COUNT };

static const char* const* PadNames(void) {
    static const char* const kXbox[NAME_COUNT] = {"RT", "LT", "LB", "RB", "A", "B", "X", "Y"};
    static const char* const kSony[NAME_COUNT] = {"R2", "L2", "L1", "R1", "CROSS", "CIRCLE", "SQUARE", "TRIANGLE"};
    static const char* const kNintendo[NAME_COUNT] = {"ZR", "ZL", "L", "R", "B", "A", "Y", "X"};
    SDL_GameController* c = PsyX_Pad_GetController(0);

    if (c != NULL) {
        switch (SDL_GameControllerGetType(c)) {
        case SDL_CONTROLLER_TYPE_PS3:
        case SDL_CONTROLLER_TYPE_PS4:
        case SDL_CONTROLLER_TYPE_PS5:
            return kSony;
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
            return kNintendo;
        default:
            break;
        }
    }
    return kXbox;
}

// The four hint lines the settings menu shows for the selected scheme
// Чотири рядки підказки, які меню налаштувань показує для вибраної схеми
void Port_ControlsHint(char lines[4][40]) {
    const char* const* n = PadNames();

    if (Port_ControlsGet() == CONTROLS_MODERN) {
        snprintf(lines[0], 40, "STICK STEERS  %s GAS  %s BRAKE", n[NAME_RT], n[NAME_LT]);
        snprintf(lines[1], 40, "%s/%s PUNCH  %s+%s NITRO", n[NAME_LB], n[NAME_RB], n[NAME_RT], n[NAME_A]);
        snprintf(lines[2], 40, "%s KICK  %s WEAPON", n[NAME_B], n[NAME_X]);
        snprintf(lines[3], 40, "%s TAUNT  %s+%s LOOK BACK", n[NAME_Y], n[NAME_LB], n[NAME_RB]);
    } else {
        snprintf(lines[0], 40, "BUTTONS AS ON THE PLAYSTATION");
        snprintf(lines[1], 40, "D-PAD STEERS  %s GAS", n[NAME_A]);
        snprintf(lines[2], 40, "%s BRAKE  %s/%s PUNCH", n[NAME_X], n[NAME_LB], n[NAME_RB]);
        snprintf(lines[3], 40, "DOWN + GAS TWICE: NITRO");
    }
}
