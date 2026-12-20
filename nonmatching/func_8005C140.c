// func_8005C140 (G): 2 instructions — inline EvFlags_Arm keeps 0x80 with the mask (fold does not move the constant
// across the function boundary); scheduling remains: the original puts sll sh5 before ori 0x80. Forms with sh5 inside
// the inline, <<= and parentheses are worse. flags is u8.
// Also (2026-10-30): without inline (62), EvFlags_Arm as the first addend (9), sh5 * 32 and other parentheses (2), |
// 0x80 | 4 separately (22)
// Event flags without bit 0x20 and with bit 0x80
// func_8005C140 (G): 2 інструкції — inline EvFlags_Arm тримає 0x80 при масці (fold не переносить константу через межу
// функції); лишилося планування: оригінал ставить sll sh5 перед ori 0x80. Форми з sh5 усередині inline, <<= і дужки
// гірші. flags — u8.
// Також (2026-10-30): без inline (62), EvFlags_Arm першим доданком (9), sh5 * 32 і інші дужки (2), | 0x80 | 4 окремо
// (22)
// Прапорці події без біта 0x20 і з бітом 0x80
static inline s32 EvFlags_Arm(s32 f) {
    return (f & 0xDF) | 0x80;
}

void func_8005C140(u8* o, s32 c, s32 mode, u8 flags, u8 id, s32 sh5, s32 arg, s32 f) {
    s32 lo = flags & 1;
    AnimEv* r = *(AnimEv**)(o + 4);
    s32 first = r->id;
    s32 keep = r->flags & 1;
    s32 d;

    if (mode == 1) {
        if (ModelEv_IsDone(o)) {
            mode = 0;
        } else if (r->kind == 0) {
            r->kind = mode;
        }
    }
    if (mode == 0) {
        d = *(s32*)(o + 0x10);
    } else {
        if (mode == 1) {
            d = (s16)(*(u16*)((*(u8***)(*(u8**)(o + 0x28) + 4))[first] + 0x10) - 1);
            r++;
        } else {
            d = -1;
            lo = 0;
        }
    }
    r->flags = flags;
    if (flags & 8) {
        r->flags = flags | 8;
        r->arg = arg;
    } else {
        r->arg = 0;
    }
    r->id = id;
    r->kind = 3;
    r->c = 5;
    r->d = 0;
    r->f = 0;
    r[1].id = 0;
    r[1].flags = flags;
    r[1].kind = 4;
    r[1].c = first;
    r[1].d = d;
    r[1].f = 0;
    r[2].flags = 0;
    r[2].id = 0;
    r->flags = (sh5 << 5) | EvFlags_Arm(r->flags) | 4;
    r[1].flags = keep | (r[1].flags & 0xFE);
    if (flags & 8) {
        r[2].flags |= 8;
    }
    r[2].kind = 4;
    r[2].c = c;
    r[2].f = f;
    r[2].d = 0;
    r[3].id = 0;
    r[3].kind = 5;
    r[2].arg = r->arg;
    r[2].flags = lo | (r[2].flags & 0xFE);
    if (mode == 0) {
        Model_Reset(o);
    }
}
