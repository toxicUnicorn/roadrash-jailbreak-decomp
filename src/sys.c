#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

void (* P32 gVSyncCb)(void); // callback that the VSync handler calls every frame / колбек, який VSync-обробник викликає щокадру
s32 gFrameParity; // toggles 0/1 every frame / перемикається 0/1 щокадру
u8 gVSyncInstalled; // VSync handler is installed / VSync-обробник установлено
void VSyncCallback(void (*cb)(void));
s32 SpuSetTransferCallback(void (*cb)(void));

// Starts the GTE and the interrupt callbacks
// Запускає GTE та зворотні виклики переривань
s32 Sys_Init(s32 a, s32 b) {
    gVSyncInstalled = 0;
    InitGeom();
    ResetCallback();
    return 0;
}

// Removes the callbacks
// Знімає зворотні виклики
void Sys_Shutdown(void) {
    DrawSyncCallback(0);
    if (gVSyncInstalled) {
        VSync_Remove();
    }
    StopCallback();
}

// VSync handler: runs with the game's $gp (gSavedGp), because the BIOS calls it with its own $gp
// VSync-обробник: працює з $gp гри (gSavedGp), бо BIOS викликає його зі своїм $gp
void VSync_Handler(void) {
#ifndef PC_PORT // no $gp on PC / $gp на ПК немає
    __asm__ volatile("sw\t$gp, gIrqSavedGp\n\tnop\n\tlui\t$gp, %hi(gSavedGp)\n\tlw\t$gp, %lo(gSavedGp)($gp)\n\tnop");
#endif
    if (gVSyncCb != NULL) {
        PCALL(void (*)(void), gVSyncCb)();
    }
    gFrameParity = 1 - gFrameParity;
#ifndef PC_PORT // no $gp on PC / $gp на ПК немає
    __asm__ volatile("lui\t$gp, %hi(gIrqSavedGp)\n\tlw\t$gp, %lo(gIrqSavedGp)($gp)\n\tnop");
#endif
}

// Installs the VSync handler without a user function
// Встановлює обробник VSync без функції користувача
void VSync_Install(void) {
    gFrameParity = 0;
    gVSyncCb = NULL;
    VSyncCallback(VSync_Handler);
    gVSyncInstalled = 1;
}

// Sets the user function; 3 — no handler, or there is a function already
// Задає функцію користувача; 3 — обробника немає або функцію вже задано
s32 VSync_SetCb(void (*cb)(void)) {
    if (!gVSyncInstalled || gVSyncCb != NULL) {
        return 3;
    }
    gVSyncCb = cb;
    return 0;
}

// Removes the VSync handler
// Знімає обробник VSync
void VSync_Remove(void) {
    VSyncCallback(NULL);
    gVSyncCb = NULL;
    gVSyncInstalled = 0;
}
