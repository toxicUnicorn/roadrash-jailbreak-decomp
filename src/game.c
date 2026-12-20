#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

typedef struct {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ s16 cols;
    /* 0x6 */ s16 centerX0; // player 1 viewport center x / центр в'юпорта гравця 1 по x
    /* 0x8 */ s16 centerX1; // the same for player 2 / те саме для гравця 2
} SkyGridInfo;

extern SkyGridInfo gSkyGridCols;

s32 gSkyGridOn;
s32 gHazardsActive; // active gHazardObjs hazards (up to 3; Hazard_Spawn increments, Racer_Eliminate decrements) / активних перешкод gHazardObjs (до 3; Hazard_Spawn збільшує, Racer_Eliminate зменшує)

// Number of sky grid columns and the middle of each viewport
// Кількість стовпців сітки неба й середина кожного в'юпорту
void Hud_UpdateViewportCenters(void) {
    if (gSkyGridOn != 0) {
        SplitLayout* l = gCurLayout;

        gSkyGridCols.cols = l->viewport[0].w / 64 + 1;
        gSkyGridCols.centerX0 = l->viewport[0].x + (l->viewport[0].w >> 1);
        gSkyGridCols.centerX1 = l->viewport[1].x + (l->viewport[1].w >> 1);
    }
}

// Removes hazard h (gHazardObjs): frees its slot and, if unk0 of its path entry is negative, resets it to 0
// Прибирає перешкоду h (gHazardObjs): звільняє її слот і, якщо unk0 її запису шляху від'ємне, скидає його в 0
void Racer_Eliminate(Hazard118* h) {
    if (h->id != 0) {
        h->id = 0;
        if (h->path->state < 0) {
            h->path->state = 0;
        }
        gHazardsActive--;
    }
}

// Reads the description of a TIM image; img->paddr == NULL — it is bad
// Читає опис зображення TIM; img->paddr == NULL — воно пошкоджене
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

// CPU exception handler. It is assembly by nature: it runs on $k0 alone, has no stack frame and does not return. Saves
// into gCrashRegs $at, $v0 and Cause; for exceptions other than interrupt (code 0), syscall (8) and break (9) also the
// code, EPC, BadVAddr, Status, PRId and all 32 registers, then calls the empty Game_Stub. The nops at the end are
// room for the instructions of the previous handler. Not needed by the PC port (it has its own crash handler)
// Обробник винятків CPU. Це асемблер за своєю природою: працює лише через $k0, без стекового кадру й без повернення.
// Зберігає в gCrashRegs $at, $v0 і Cause; для винятків, крім переривання (код 0), syscall (8) і break (9), - ще код,
// EPC, BadVAddr, Status, PRId і всі 32 регістри, потім викликає порожню Game_Stub. Команди nop у кінці - місце для
// команд попереднього обробника. ПК-порту не потрібен (там власний обробник збою)
#ifndef PC_PORT
__asm__(
    ".section .text\n"
    "    .set noat\n"
    "    .set noreorder\n"
    "    .globl Exc_CrashHandler\n"
    "    .type Exc_CrashHandler, @function\n"
    "Exc_CrashHandler:\n"
    "    lui     $k0, %hi(gCrashRegs)\n"
    "    addiu   $k0, $k0, %lo(gCrashRegs)\n"
    "    nop\n"
    "    sw      $at, 0x00($k0)\n"
    "    nop\n"
    "    sw      $v0, 0x04($k0)\n"
    "    nop\n"
    "    mfc0    $at, $13\n"
    "    nop\n"
    "    sw      $at, 0x08($k0)\n"
    "    nop\n"
    "    srl     $at, $at, 2\n"
    "    andi    $at, $at, 0x1F\n"
    "    beqz    $at, 1f\n"
    "    nop\n"
    "    xori    $v0, $at, 9\n"
    "    beqz    $v0, 1f\n"
    "    nop\n"
    "    xori    $v0, $at, 8\n"
    "    beqz    $v0, 1f\n"
    "    nop\n"
    "    sw      $at, 0x0C($k0)\n"
    "    nop\n"
    "    mfc0    $at, $14\n"
    "    nop\n"
    "    sw      $at, 0x10($k0)\n"
    "    nop\n"
    "    mfc0    $at, $8\n"
    "    nop\n"
    "    sw      $at, 0x14($k0)\n"
    "    nop\n"
    "    mfc0    $at, $12\n"
    "    nop\n"
    "    sw      $at, 0x18($k0)\n"
    "    nop\n"
    "    mfc0    $at, $15\n"
    "    nop\n"
    "    sw      $at, 0x1C($k0)\n"
    "    nop\n"
    "    lw      $at, 0x00($k0)\n"
    "    nop\n"
    "    lw      $v0, 0x04($k0)\n"
    "    nop\n"
    "    sw      $zero, 0x20($k0)\n"
    "    sw      $at, 0x24($k0)\n"
    "    sw      $v0, 0x28($k0)\n"
    "    sw      $v1, 0x2C($k0)\n"
    "    sw      $a0, 0x30($k0)\n"
    "    sw      $a1, 0x34($k0)\n"
    "    sw      $a2, 0x38($k0)\n"
    "    sw      $a3, 0x3C($k0)\n"
    "    sw      $t0, 0x40($k0)\n"
    "    sw      $t1, 0x44($k0)\n"
    "    sw      $t2, 0x48($k0)\n"
    "    sw      $t3, 0x4C($k0)\n"
    "    sw      $t4, 0x50($k0)\n"
    "    sw      $t5, 0x54($k0)\n"
    "    sw      $t6, 0x58($k0)\n"
    "    sw      $t7, 0x5C($k0)\n"
    "    sw      $s0, 0x60($k0)\n"
    "    sw      $s1, 0x64($k0)\n"
    "    sw      $s2, 0x68($k0)\n"
    "    sw      $s3, 0x6C($k0)\n"
    "    sw      $s4, 0x70($k0)\n"
    "    sw      $s5, 0x74($k0)\n"
    "    sw      $s6, 0x78($k0)\n"
    "    sw      $s7, 0x7C($k0)\n"
    "    sw      $t8, 0x80($k0)\n"
    "    sw      $t9, 0x84($k0)\n"
    "    sw      $k0, 0x88($k0)\n"
    "    sw      $k1, 0x8C($k0)\n"
    "    sw      $gp, 0x90($k0)\n"
    "    sw      $sp, 0x94($k0)\n"
    "    sw      $fp, 0x98($k0)\n"
    "    sw      $ra, 0x9C($k0)\n"
    "    nop\n"
    "    jal     Game_Stub\n" // maspsx adds the delay slot nop / nop у слот затримки додає maspsx
    "1:\n"
    "    lw      $at, 0x00($k0)\n"
    "    nop\n"
    "    lw      $v0, 0x04($k0)\n"
    "    nop\n"
    "    nop\n"
    "    nop\n"
    "    nop\n"
    "    nop\n"
    "    nop\n"
    "    nop\n"
    "    nop\n"
    "    nop\n"
    "    .size Exc_CrashHandler, . - Exc_CrashHandler\n"
    "    .set reorder\n"
    "    .set at\n");
#endif

// Empty in the original
// В оригіналі порожня
void Game_Stub(void) {
}
