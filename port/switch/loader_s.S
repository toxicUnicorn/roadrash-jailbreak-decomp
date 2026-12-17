// Switch port, loader (rrj.nro): the parts that must be assembly. See loader.c.
// Порт на Switch, завантажувач (rrj.nro): частини, які мають бути на асемблері. Див. loader.c.

// Exceptions: hbloader forwards them to our entry point and libnx's crt0 passes them here with the registers of
// the faulting code intact (x0 — type, x1 — the exception frame). While the game is loaded they go on to its entry
// point, where its own handler (port/src/switch_asm.S) takes them; x7 is free: x0..x8 are kept in the frame.
// Винятки: hbloader пересилає їх на нашу точку входу, а crt0 з libnx передає сюди з незайманими регістрами коду,
// що спричинив збій (x0 — тип, x1 — кадр винятку). Поки гру завантажено, вони йдуть далі на її точку входу, де їх
// приймає її власний обробник (port/src/switch_asm.S); x7 вільний: x0..x8 збережено в кадрі.
    .section .text.__libnx_exception_entry, "ax", %progbits
    .global __libnx_exception_entry
    .type   __libnx_exception_entry, %function
    .balign 4
__libnx_exception_entry:
    adrp x7, g_gameAddr
    ldr  x7, [x7, #:lo12:g_gameAddr]
    cbz  x7, 1f
    br   x7
1:  mov  w0, #0xf801 // KERNELRESULT(UnhandledUserInterrupt): not ours / не наш
    svc  0x28        // svcReturnFromException

// int Loader_CallGame(void* config, u64 mainThread, u64 entry): runs the game's NRO like hbloader does (x0 — the
// loader config, x1 — -1). On exit libnx restores only sp (to its value at entry) and jumps back to lr, so the
// callee-saved registers (x19..x30, d8..d15) are kept here
// int Loader_CallGame(void* config, u64 mainThread, u64 entry): запускає NRO гри так, як це робить hbloader
// (x0 — конфігурація завантажувача, x1 — -1). На виході libnx відновлює лише sp (до значення на вході) і
// повертається за lr, тож регістри, які має зберегти викликаний код (x19..x30, d8..d15), зберігаємо тут
    .section .text.Loader_CallGame, "ax", %progbits
    .global Loader_CallGame
    .type   Loader_CallGame, %function
    .balign 4
Loader_CallGame:
    stp  x29, x30, [sp, #-160]!
    stp  x19, x20, [sp, #16]
    stp  x21, x22, [sp, #32]
    stp  x23, x24, [sp, #48]
    stp  x25, x26, [sp, #64]
    stp  x27, x28, [sp, #80]
    stp  d8, d9, [sp, #96]
    stp  d10, d11, [sp, #112]
    stp  d12, d13, [sp, #128]
    stp  d14, d15, [sp, #144]
    mov  x29, sp
    blr  x2
    ldp  x19, x20, [sp, #16]
    ldp  x21, x22, [sp, #32]
    ldp  x23, x24, [sp, #48]
    ldp  x25, x26, [sp, #64]
    ldp  x27, x28, [sp, #80]
    ldp  d8, d9, [sp, #96]
    ldp  d10, d11, [sp, #112]
    ldp  d12, d13, [sp, #128]
    ldp  d14, d15, [sp, #144]
    ldp  x29, x30, [sp], #160
    ret

// The game's NRO (built as rrj_game.nro), page-aligned / NRO гри (зібране як rrj_game.nro), вирівняне на сторінку
    .section .rodata.rrj_game, "a"
    .balign 4096
    .global rrj_game
rrj_game:
    .incbin GAME_NRO
    .global rrj_game_end
rrj_game_end:
