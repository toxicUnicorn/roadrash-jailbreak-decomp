// Switch port: the assembly parts of the game's NRO — the exception entry and running a function on another stack.
// Порт на Switch: асемблерні частини NRO гри — вхід винятків і виклик функції на іншому стеку.

// Exception entry, replacing libnx's (which only reports and stops). The kernel enters with x0 — the type, x1 — the
// exception frame (x0..x8, lr, sp, elr, pstate, esr, far of the faulting code); x9..x29 still hold that code's
// values. They are stored on the stack for Port_ExceptionHandler (exc_switch.c), which may change them and the
// frame, and restored; then svcReturnFromException(w0): 0 resumes from the frame, 0xF801 leaves the exception to the
// system (a crash report).
// Вхід винятків замість того, що в libnx (той лише звітує й зупиняє). Ядро входить з x0 — тип, x1 — кадр винятку
// (x0..x8, lr, sp, elr, pstate, esr, far коду, що спричинив збій); x9..x29 досі мають значення цього коду. Їх
// кладемо на стек для Port_ExceptionHandler (exc_switch.c), який може змінити їх і кадр, і відновлюємо; далі
// svcReturnFromException(w0): 0 продовжує виконання з кадру, 0xF801 лишає виняток системі (звіт про збій).
    .section .text.__libnx_exception_entry, "ax", %progbits
    .global __libnx_exception_entry
    .type   __libnx_exception_entry, %function
    .balign 4
__libnx_exception_entry:
    sub  sp, sp, #176
    stp  x9, x10, [sp, #0]
    stp  x11, x12, [sp, #16]
    stp  x13, x14, [sp, #32]
    stp  x15, x16, [sp, #48]
    stp  x17, x18, [sp, #64]
    stp  x19, x20, [sp, #80]
    stp  x21, x22, [sp, #96]
    stp  x23, x24, [sp, #112]
    stp  x25, x26, [sp, #128]
    stp  x27, x28, [sp, #144]
    str  x29, [sp, #160]
    mov  x2, sp
    bl   Port_ExceptionHandler
    ldp  x9, x10, [sp, #0]
    ldp  x11, x12, [sp, #16]
    ldp  x13, x14, [sp, #32]
    ldp  x15, x16, [sp, #48]
    ldp  x17, x18, [sp, #64]
    ldp  x19, x20, [sp, #80]
    ldp  x21, x22, [sp, #96]
    ldp  x23, x24, [sp, #112]
    ldp  x25, x26, [sp, #128]
    ldp  x27, x28, [sp, #144]
    ldr  x29, [sp, #160]
    add  sp, sp, #176
    svc  0x28 // svcReturnFromException(w0)
1:  b    1b

// int Port_CallOnStack(void* top, int (*fn)(void)): calls fn with sp = top and returns its result on the old stack
// int Port_CallOnStack(void* top, int (*fn)(void)): викликає fn з sp = top і повертає її результат на старому стеку
    .section .text.Port_CallOnStack, "ax", %progbits
    .global Port_CallOnStack
    .type   Port_CallOnStack, %function
    .balign 4
Port_CallOnStack:
    stp  x29, x30, [sp, #-16]!
    mov  x29, sp
    mov  x2, sp
    mov  sp, x0
    str  x2, [sp, #-16]!
    blr  x1
    ldr  x2, [sp], #16
    mov  sp, x2
    ldp  x29, x30, [sp], #16
    ret
