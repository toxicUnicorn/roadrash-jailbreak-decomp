.section .rodata
# The string is referenced only from .data (a global initializer, probably a path for the PC version)
# Рядок на нього посилається лише .data (ініціалізатор глобальної змінної, ймовірно шлях для PC-версії)
.align 2
glabel D_800107CC
    /* FCC 800107CC */ .byte 0x43, 0x3a, 0x5c, 0x52, 0x45, 0x4d, 0x4f, 0x54, 0x45, 0x5c, 0x52, 0x52, 0x33, 0x44, 0x5c, 0x00 /* "C:\REMOTE\RR3D\" */
.align 2
