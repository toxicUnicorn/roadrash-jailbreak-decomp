// PC port: the control schemes for gamepads. CLASSIC is the game's own digital layout as the patched PsyCross maps
// a pad (the d-pad or the left stick steers, every button keeps its PlayStation role). MODERN, while a race runs
// (gGameState->mode == 1), turns the pad into the same PlayStation buttons in another way: the left stick steers,
// the right trigger is the throttle, the left trigger the brake, the bumpers punch, A is the nitro, B the kick,
// X changes the weapon, Y taunts, View the camera, the right stick click looks back. In the menus and the pause
// menu MODERN acts like CLASSIC, so A still confirms. The choice is kept in rrj.ini, section [input].
// The game's default layout (gPadLayouts row 0, src/views.c Pad_Frame): Cross — throttle (two quick presses:
// wheelie), Square — brake, Down — nitro, L1/R1 — punches, R2 — kick, Triangle — weapon, L2 — taunt, Circle — look
// back, Select — camera, Start — pause; Up/Down with a punch or a kick give the special moves.
// ПК-порт: схеми керування для геймпадів. CLASSIC — власна цифрова розкладка гри в тому вигляді, як пад відображає
// PsyCross із латкою (кермує хрестовина або лівий стик, кожна кнопка зберігає свою роль із PlayStation). MODERN, поки
// йде гонка (gGameState->mode == 1), перетворює пад на ті самі кнопки PlayStation інакше: лівий стик кермує, правий
// курок — газ, лівий — гальмо, бампери — удари руками, A — нітро, B — удар ногою, X — зміна зброї, Y — лайка, View —
// камера, натискання правого стика — огляд назад. У меню й меню паузи MODERN діє як CLASSIC, тож A і далі підтверджує.
// Вибір зберігається в rrj.ini, розділ [input].
// Типова розкладка гри (рядок 0 gPadLayouts, src/views.c Pad_Frame): Cross — газ (два швидкі натискання — віллі),
// Square — гальмо, Down — нітро, L1/R1 — удари руками, R2 — удар ногою, Triangle — зброя, L2 — лайка, Circle — огляд
// назад, Select — камера, Start — пауза; Up/Down разом з ударом дають особливі прийоми.
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include "port.h"

extern unsigned char* gGameState; // byte 0 — the game mode (1 — a race runs) / байт 0 — режим гри (1 — йде гонка)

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

// A stick or a trigger turns a button on past ON and off below OFF, so one held near the threshold does not flicker
// (two quick presses of the throttle are a wheelie)
// Стик чи курок вмикає кнопку за ON і вимикає нижче OFF, тож утримуваний біля порогу не мерехтить (два швидкі
// натискання газу — це віллі)
#define STICK_ON 16384
#define STICK_OFF 12288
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
// from the game until released: A that confirmed RESUME in the pause menu must not fire the nitro), and the stick
// and trigger states
// Для кожного пада: чи було останнє опитування у відображенні гонки MODERN, кнопки SDL, утримувані в момент зміни
// відображення (їх не показуємо грі, доки не відпустять: A, якою підтвердили RESUME в меню паузи, не має вмикати
// нітро), і стан стика та курків
static struct {
    SDL_GameController* pad;
    int race;
    Uint32 blocked; // bits 1 << SDL_GameControllerButton / біти 1 << SDL_GameControllerButton
    int gas, brake, left, right;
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
        {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PS_L1},  // left punch / удар лівою
        {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PS_R1}, // right punch / удар правою
        {SDL_CONTROLLER_BUTTON_BACK, PS_SELECT},      // camera / камера
        {SDL_CONTROLLER_BUTTON_START, PS_START},      // pause / пауза
        {SDL_CONTROLLER_BUTTON_RIGHTSTICK, PS_CIRCLE},// look back / огляд назад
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
    race = gGameState != NULL && gGameState[0] == 1;
    if (race != sPads[k].race) {
        sPads[k].race = race;
        sPads[k].blocked = down; // the buttons that did their job in the other mapping / кнопки, що вже спрацювали в іншому відображенні
    }
    // the port's menu reads the pad by itself: a button that closed it must not reach the game either
    // меню порту читає пад саме: кнопка, якою його закрили, теж не має дійти до гри
    if (Port_MenuOpen()) sPads[k].blocked = down;
    sPads[k].blocked &= down;
    if (!race) {
        if (sPads[k].blocked == 0) return 0;
        *buttons = 0xFFFF; // nothing until the held buttons are released / нічого, доки не відпустять утримувані кнопки
        return 1;
    }
    down &= ~sPads[k].blocked;
    for (i = 0; i < (int)(sizeof(kButtons) / sizeof(kButtons[0])); i++) {
        if (down & (1u << kButtons[i].from)) held |= kButtons[i].to;
    }
    if (Hysteresis(&sPads[k].gas, SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT), TRIGGER_ON,
                   TRIGGER_OFF)) {
        held |= PS_CROSS; // throttle / газ
    }
    if (Hysteresis(&sPads[k].brake, SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT), TRIGGER_ON,
                   TRIGGER_OFF)) {
        held |= PS_SQUARE; // brake / гальмо
    }
    // only the stick's X steers: its Y stays free, so a push forward or back does not act as Down
    // кермує лише X стика: його Y вільний, тож нахил уперед чи назад не діє як Down
    if (Hysteresis(&sPads[k].left, -SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), STICK_ON, STICK_OFF)) {
        held |= PS_LEFT;
    }
    if (Hysteresis(&sPads[k].right, SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), STICK_ON, STICK_OFF)) {
        held |= PS_RIGHT;
    }
    *buttons = (unsigned short)~held;
    return 1;
}

// Button names of player 1's pad, by position (SDL keeps A at the bottom on every pad)
// Назви кнопок пада гравця 1 за положенням (SDL тримає A внизу на будь-якому паді)
enum { NAME_RT, NAME_LT, NAME_LB, NAME_RB, NAME_A, NAME_B, NAME_X, NAME_Y, NAME_RS, NAME_COUNT };

static const char* const* PadNames(void) {
    static const char* const kXbox[NAME_COUNT] = {"RT", "LT", "LB", "RB", "A", "B", "X", "Y", "RS"};
    static const char* const kSony[NAME_COUNT] = {"R2", "L2", "L1", "R1", "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "R3"};
    static const char* const kNintendo[NAME_COUNT] = {"ZR", "ZL", "L", "R", "B", "A", "Y", "X", "RS"};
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
        snprintf(lines[3], 40, "%s TAUNT  %s LOOK BACK", n[NAME_Y], n[NAME_RS]);
    } else {
        snprintf(lines[0], 40, "BUTTONS AS ON THE PLAYSTATION");
        snprintf(lines[1], 40, "D-PAD STEERS  %s GAS", n[NAME_A]);
        snprintf(lines[2], 40, "%s BRAKE  %s/%s PUNCH", n[NAME_X], n[NAME_LB], n[NAME_RB]);
        snprintf(lines[3], 40, "DOWN + GAS TWICE: NITRO");
    }
}
