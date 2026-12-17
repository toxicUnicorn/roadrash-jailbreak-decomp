#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

typedef struct {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ s16 unk4;
    /* 0x6 */ s16 unk6; // player 1 viewport center x / центр в'юпорта гравця 1 по x
    /* 0x8 */ s16 unk8; // the same for player 2 / те саме для гравця 2
} Unk5EE8;

extern Unk5EE8 gSkyGridCols;

s32 D_8005AD24;
s32 gHazardsActive; // active gHazardObjs hazards (up to 3; Hazard_Spawn increments, Racer_Eliminate decrements) / активних перешкод gHazardObjs (до 3; Hazard_Spawn збільшує, Racer_Eliminate зменшує)

void Hud_UpdateViewportCenters(void) {
    if (D_8005AD24 != 0) {
        SplitLayout* l = gCurLayout;

        gSkyGridCols.unk4 = l->viewport[0].w / 64 + 1;
        gSkyGridCols.unk6 = l->viewport[0].x + (l->viewport[0].w >> 1);
        gSkyGridCols.unk8 = l->viewport[1].x + (l->viewport[1].w >> 1);
    }
}

// Removes hazard h (gHazardObjs): frees its slot and, if unk0 of its path entry is negative, resets it to 0
// Прибирає перешкоду h (gHazardObjs): звільняє її слот і, якщо unk0 її запису шляху від'ємне, скидає його в 0
void Racer_Eliminate(Hazard118* h) {
    if (h->id != 0) {
        h->id = 0;
        if (h->path->unk0 < 0) {
            h->path->unk0 = 0;
        }
        gHazardsActive--;
    }
}

void Tim_Load(TIM_IMAGE* img, u32* tim) {
    if (OpenTIM(tim) != 0) {
        printf("OpenTim failed.\n");
        img->paddr = NULL;
    } else {
        ReadTIM(img);
    }
}

// Reads TIM file name into buf and parses it into img; 0 — success
// Читає TIM-файл name у buf і розбирає його в img; 0 — успіх
s32 Tim_LoadFile(char* name, void* P32* buf, TIM_IMAGE* img) {
    s32 size;

    if (File_LoadAllocOnDevice(name, gFileDevice, buf, &size, 0) < 0) {
        return 1;
    }
    Tim_Load(img, *buf);
    return 0;
}

// Saves $gp for the exception handler Exc_CrashHandler
// Запам'ятовує $gp для обробника винятків Exc_CrashHandler
void Exc_SaveGp(void) {
#ifndef PC_PORT // no $gp on PC / $gp на ПК немає
    __asm__ volatile("sw\t$gp, gSavedGp\n\tnop");
#endif
}

// Handwritten assembly (in .s — "Handwritten function"): CPU exception handler. Via $k0 it saves into gCrashRegs $at,
// $v0, Cause and, for exceptions other than interrupt (code 0), syscall (8) and break (9), EPC, BadVAddr, Status, PRId
// etc. Cannot be reproduced from C; not needed by the PC port (it has its own crash handler)
// Рукописний асемблер (у .s — «Handwritten function»): обробник винятків CPU. Через $k0 зберігає в gCrashRegs $at, $v0,
// Cause і для винятків, крім переривання (код 0), syscall (8) і break (9), — EPC, BadVAddr, Status, PRId тощо. З C не
// відтворюється; ПК-порту не потрібен (там — власний обробник збою)
INCLUDE_ASM("asm/nonmatchings/game", Exc_CrashHandler);

void func_80014264(void) {
}
