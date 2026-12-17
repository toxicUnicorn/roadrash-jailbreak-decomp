#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

u8 D_8005AEB8;
s8 D_8005AEB9;
s16* P32 D_8005B558;

void func_8002D2E0(void) {
    D_8005AEB9 = 0;
    D_8005AEB8 = 0;
    D_800540DA[0] = 0;
}

extern s16 D_800540D8[];
extern s16 D_800540DC[];
extern s16 D_800540E0[];
extern s32 D_8005AD90;
extern s32 D_8005AD2C;
extern u8 D_8005AF4C;
extern s32 D_8005AF58;
extern s32 D_8005AF5C;
extern s32 D_8005B1FC;
s32 PauseMenu_StepList(void);
s32 PauseMenu_StepConfirm(void);
void PauseMenu_DrawConfirm(s32 text);
void PauseMenu_DrawList(void);

// Pause menu frame (modes 3/4 in Race_Frame): on the first frame resets the selection and enables sound; then the
// background, a step of the current item D_8005AEB9 (0 — RESUME/QUIT/RESTART list, 1 and 2 — QUIT GAME / RESTART GAME
// confirmation), race status captions and the border
// Кадр меню паузи (режими 3/4 у Race_Frame): на першому кадрі скидає вибір і вмикає звук; далі фон, крок поточного
// пункту D_8005AEB9 (0 — список RESUME/QUIT/RESTART, 1 і 2 — підтвердження QUIT GAME / RESTART GAME), написи про стан
// гонки й рамка
void PauseMenu_Frame(void) {
    s32 r = 2;
    GameState* gs;
    Racer* t;
    Racer* u;
    s32 p;
    s32 q;
    DRAWENV env;

    if (D_8005AEB8) {
        Frame_Draw(0, 0, 0x80, &D_8005B5AC->unk18, 0x56, 0x41, 0x12A, 0xAF);
        switch (D_8005AEB9) {
            case 0:
                D_8005B558 = D_800540D8;
                r = PauseMenu_StepList();
                break;
            case 1:
                D_8005B558 = D_800540DC;
                r = PauseMenu_StepConfirm();
                if (r == 1) {
                    r = 3;
                    gs = gGameState;
                    t = gRacerTbl;
                    u = t + 1;
                    D_8005AEB9 = 0;
                    D_8005AEB8 = 0;
                    D_8005AD90 = 0;
                    D_8005AF4C = 1;
                    gs->unk2A = 0;
                    if (gs->raceMode & 0x10) {
                        if (t->unk43C->unk28 != 0 && (p = t->unk43C->place) <= D_8005B1FC) {
                            t->unk43C->place = p;
                        } else {
                            t->unk43C->place = 0xFF;
                        }
                        if (u->unk43C->unk28 != 0 && (q = u->unk43C->place) <= D_8005B1FC) {
                            u->unk43C->place = q;
                        } else {
                            u->unk43C->place = 0xFF;
                        }
                    } else if (gs->raceMode & 4) {
                        t[0].unk43C->place = 0xFF;
                    } else if (gs->raceMode & 0x22) {
                        t[0].unk43C->place = 0xFF;
                    }
                    Results_FillUnfinished();
                    gGameState->mode = 6;
                    D_8005AF58 = 0x101010;
                    D_8005AF5C = 0x101010;
                } else if (r == 0) {
                    D_8005AEB9 = 0;
                }
                PauseMenu_DrawConfirm(5);
                break;
            case 2:
                D_8005B558 = D_800540E0;
                r = PauseMenu_StepConfirm();
                if (r == 1) {
                    r = 3;
                    D_8005AEB9 = 0;
                    D_8005AEB8 = 0;
                    D_8005AD90 = 0;
                    gGameState->unk2A = 0;
                    gGameState->mode = 5;
                } else if (r == 0) {
                    D_8005AEB9 = 0;
                }
                PauseMenu_DrawConfirm(7);
                break;
        }
        PauseMenu_DrawList();
        if (gGameState->mode == 4) {
            if (gGameState->unkC - gGameState->unk2C > 3000) {
                Font_DrawStrIdAt(D_8005AD2C, 0xB, 0x41, 0x78, &D_8005B5AC->unk8, 0x2020AA);
                Font_DrawStrIdAt(D_8005AD2C, 0xC, 0x4B, 0x8C, &D_8005B5AC->unk8, 0x2020AA);
            } else {
                Font_DrawStrIdAt(D_8005AD2C, 0xE, 0x4B, 0x78, &D_8005B5AC->unk8, 0x2020AA);
            }
        }
        if (gGameState->unk2A != 0) {
            Font_DrawStrIdAt(D_8005AD2C, 0xD, 0x64, 0xA0, &D_8005B5AC->unk8, 0x348A32);
        }
        if (gGameState->raceMode & 0x10) {
            GetDrawEnv(&env);
            Prim_AddDrArea(env.clip.x, env.clip.y, 0x180, 0xF0, 0, 0, &D_8005B5AC->unk18);
        }
    } else {
        D_8005AEB9 = 0;
        D_8005AEB8 = 0;
        D_800540DA[0] = 0;
        Sfx_PlayWorld(0, 0, 0x6B, 0);
        SpuStrm_Pause(gGameState->mode == 3);
    }
    if (r != 3) {
        D_8005AEB8 = 1;
    }
}

extern s32 D_8005AD2C; // menu font / шрифт меню
extern u32 D_800540E4[]; // menu background primitive (5 words) / примітив фону меню (5 слів)
void Font_DrawStrId(s32 font, s32 i, Rect16* r, u32* e, s32 f, u32 align);

// Pause menu: background and title 0 "PAUSE MENU", below it items 2–4 "RESUME/QUIT/RESTART"; the selected item
// D_800540DA[0] in a different color
// Меню паузи: фон і заголовок 0 «PAUSE MENU», нижче пункти 2–4 «RESUME/QUIT/RESTART»; вибраний пункт D_800540DA[0] —
// іншим кольором
void PauseMenu_DrawList(void) {
    Rect16 r;

    D_800540E4[0] = D_8005B5AC->unk18 | 0x5000000;
    D_8005B5AC->unk18 = (u32)D_800540E4 & 0xFFFFFF;
#ifdef PC_PORT
    Port_HudPrims(D_800540E4, D_800540E4 + 6, 0, 0); // the background in a wide frame / фон у широкому кадрі
#endif
    r.x = 0x56;
    r.y = 0x48;
    r.w = 0xD4;
    r.h = 0x6E;
    Font_DrawStrId(D_8005AD2C, 0, &r, &D_8005B5AC->unk14, 0x14506E, 2);
    r.y += 0x16;
    switch (D_800540DA[0]) {
        case 0:
            Font_DrawStrId(D_8005AD2C, 2, &r, &D_8005B5AC->unk14, 0x348A32, 2);
            r.y += 0xF;
            Font_DrawStrId(D_8005AD2C, 3, &r, &D_8005B5AC->unk14, 0x505A50, 2);
            r.y += 0xF;
            Font_DrawStrId(D_8005AD2C, 4, &r, &D_8005B5AC->unk14, 0x505A50, 2);
            break;
        case 1:
            Font_DrawStrId(D_8005AD2C, 2, &r, &D_8005B5AC->unk14, 0x505A50, 2);
            r.y += 0xF;
            Font_DrawStrId(D_8005AD2C, 3, &r, &D_8005B5AC->unk14, 0x2B2B6F, 2);
            r.y += 0xF;
            Font_DrawStrId(D_8005AD2C, 4, &r, &D_8005B5AC->unk14, 0x505A50, 2);
            break;
        case 2:
            Font_DrawStrId(D_8005AD2C, 2, &r, &D_8005B5AC->unk14, 0x505A50, 2);
            r.y += 0xF;
            Font_DrawStrId(D_8005AD2C, 3, &r, &D_8005B5AC->unk14, 0x505A50, 2);
            r.y += 0xF;
            Font_DrawStrId(D_8005AD2C, 4, &r, &D_8005B5AC->unk14, 0x14506E, 2);
            break;
    }
}

extern u32 D_800540FC[]; // line background primitive (5 words) / примітив фону рядка (5 слів)
extern char D_8005AEBC[];

#define TEXT_W(f, i) Font_StrIdWidth(f, i)

// Pause confirmation: draws title id (5 "QUIT GAME" or 7 "RESTART GAME"), then "YES" (9), string D_8005AEBC and "NO"
// (10); the option chosen in D_8005B558[1] (0 — NO, 1 — YES) is drawn in a highlight color.
// x — position of "YES" right after the title (title width + 0x66; the original computes it before the switch); it
// then advances by the width of "YES" + 4
// Підтвердження паузи: малює заголовок id (5 «QUIT GAME» чи 7 «RESTART GAME»), далі «YES» (9), рядок D_8005AEBC і «NO»
// (10); варіант, вибраний у D_8005B558[1] (0 — NO, 1 — YES), виділено кольором.
// x — позиція «YES» одразу після заголовка (ширина заголовка + 0x66; оригінал рахує її ще до switch); далі x
// збільшується на ширину «YES» + 4
void PauseMenu_DrawConfirm(s32 id) {
    s16 x;

    D_800540FC[0] = D_8005B5AC->unk10 | 0x5000000;
    D_8005B5AC->unk10 = (u32)D_800540FC & 0xFFFFFF;
#ifdef PC_PORT
    Port_HudPrims(D_800540FC, D_800540FC + 6, 0, 0); // the background in a wide frame / фон у широкому кадрі
#endif
    Font_DrawStrIdAt(D_8005AD2C, id, 0x60, 0x9B, &D_8005B5AC->unkC, 0x14506E);
    x = Font_StrIdWidth(D_8005AD2C, id) + 0x66;
    switch (D_8005B558[1]) {
        case 0:
            Font_DrawStrIdAt(D_8005AD2C, 9, x, 0x9B, &D_8005B5AC->unkC, 0x505A50);
            x += TEXT_W(D_8005AD2C, 9) + 4;
            Font_DrawString(D_8005AD2C, D_8005AEBC, x, 0x9B, &D_8005B5AC->unkC, 0x505A50);
            Font_DrawStrIdAt(D_8005AD2C, 10, x + 4, 0x9B, &D_8005B5AC->unkC, 0x348A32);
            break;
        case 1:
            Font_DrawStrIdAt(D_8005AD2C, 9, x, 0x9B, &D_8005B5AC->unkC, 0x2B2B6F);
            x += TEXT_W(D_8005AD2C, 9) + 4;
            Font_DrawString(D_8005AD2C, D_8005AEBC, x, 0x9B, &D_8005B5AC->unkC, 0x505A50);
            Font_DrawStrIdAt(D_8005AD2C, 10, x + 4, 0x9B, &D_8005B5AC->unkC, 0x505A50);
            break;
    }
}

extern s16 D_800540D8[]; // pause menu state: [1] item, [3] and [5] — item values / стан меню паузи: [1] пункт, [3] і [5] — значення пунктів
extern s32 D_8005AD90;

// Pause menu list step: handles buttons, on exit resets the state and enables sound
// Крок списку меню паузи: обробляє кнопки, на виході скидає стан і вмикає звук
s32 PauseMenu_StepList(void) {
    s32 r = Pad_MenuInputVert();
    s32 sel;

    switch (r) {
        case 2:
        case 3:
            break;
        case 6:
        case 7:
            r = 3;
            D_8005AEB9 = 0;
            D_8005AEB8 = 0;
            D_8005AD90 = 0;
            gGameState->unk2A = 0;
            gGameState->mode = 1;
            Sfx_PlayWorld(0, 0, 0x6B, 0);
            Sfx_Pause(0);
            SpuStrm_Pause(0);
            break;
        case 4:
            sel = D_800540D8[1];
            if (sel == 1) {
                goto item1;
            }
            if (sel < 2) {
                goto leave;
            }
            if (sel == 2) {
                goto item2;
            }
        leave:
            r = 3;
            D_8005AEB9 = 0;
            D_8005AEB8 = 0;
            D_8005AD90 = 0;
            gGameState->unk2A = 0;
            gGameState->mode = 1;
            Sfx_PlayWorld(0, 0, 0x6B, 0);
            Sfx_Pause(0);
            SpuStrm_Pause(0);
            break;
        item1:
            D_8005AEB9 = sel;
            Sfx_PlayWorld(0, 0, 0x3C, 0);
            D_800540D8[3] = 0;
            break;
        item2:
            D_8005AEB9 = sel;
            Sfx_PlayWorld(0, 0, 0x3C, 0);
            D_800540D8[5] = 0;
            break;
        case 5:
            Sfx_PlayWorld(0, 0, 0x6B, 0);
            break;
    }
    return r;
}

s32 Pad_MenuInput(void);

// Pause confirmation step: 4 — selection (YES — 1 and sound 0x42, NO — 0 and sound 0x49), 6 — back to the list
// Крок підтвердження паузи: 4 — вибір (YES — 1 і звук 0x42, NO — 0 і звук 0x49), 6 — назад до списку
s32 PauseMenu_StepConfirm(void) {
    s32 r = Pad_MenuInput();

    switch (r) {
        case 2:
        case 3:
        case 7:
            break;
        case 4:
            if (D_8005B558[1] != 0) {
                if (D_8005B558[1] == 1) {
                    r = 1;
                    Sfx_PlayWorld(0, 0, 0x42, 0);
                }
            } else {
                r = 0;
                Sfx_PlayWorld(0, 0, 0x49, 0);
            }
            break;
        case 6:
            D_8005AEB9 = 0;
            Sfx_PlayWorld(0, 0, 0x49, 0);
            break;
        case 5:
            Sfx_PlayWorld(0, 0, 0x6B, 0);
            break;
    }
    return r;
}
