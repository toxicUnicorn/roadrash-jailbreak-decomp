// 91 structural mismatches (2026-10-29): GCC builds the pointers in the button loop differently; gGameState->monkey[i -
// 2] — flag of controllers 2 and 3
// 91 структурна розбіжність (2026-10-29): GCC інакше будує вказівники в циклі кнопок; gGameState->monkey[i - 2] —
// прапорець контролерів 2 і 3
extern s32 D_8005B478;
extern u32 gPadKeyMasks[PADK_NUM]; // button masks (the 16th — 0x400, R3, not polled) / маски кнопок (16-та — 0x400, R3, не опитується)
void Pad_UpdateVibration(s32 i, s32 b);

// Polls the controllers: moves replies from D_800D70E0 (via multitap — 8 bytes each from offset 2)
// into gPadsLive, changes the layout when the type changes, counts presses and repeats of 15 buttons
// (for analog — also 4 extreme axis positions)
// Опитує контролери: переносить відповіді з D_800D70E0 (через мультитап — по 8 байтів із зсуву 2)
// у gPadsLive, міняє розкладку при зміні типу, рахує натискання й повтори 15 кнопок
// (для аналогового — ще 4 крайніх положення осей)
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
            p->buttons = (p->buttons >> 24) | ((p->buttons >> 8) & 0xFF00);
            p->axis[2] = raw[6];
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
                    p->ent[j].pressed = p->ent[j].since < 11 ? 2 : 1;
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
