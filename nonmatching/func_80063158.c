// func_80063158 (I): ~50 instructions — the original compares pointers as s32 (slt) and keeps copies of d/e/end in
// different registers; permuter is far off
// 2026-12-13: 52 → 12. The e/d copies (move after addiu) come from the chained assignment e = D_8005B408 = d + 8, and
// the loop bound copies from a bound expression in the condition (d + n + 8), which loop.c hoists out of the loop.
// Remaining: the original also keeps a copy of d for the body of the first loop (move a0,v1) and computes the body
// pointer from it (d + 0x10), hence registers v1/a0/a2 in the header
// func_80063158 (I): ~50 інструкцій — оригінал порівнює вказівники як s32 (slt) і тримає копії d/e/end у різних
// регістрах; permuter далекий від збігу
// 2026-12-13: 52 → 12. Копії e/d (move після addiu) дає ланцюгове присвоєння e = D_8005B408 = d + 8, а копії меж циклу
// — межа, записана виразом в умові (d + n + 8), який loop.c виносить з циклу. Лишилось: оригінал тримає ще й копію d
// для тіла першого циклу (move a0,v1) і рахує вказівник тіла від неї (d + 0x10), звідси й регістри v1/a0/a2 у заголовку
void func_80063158(void) {
    void* buf;
    s32 size;
    s32 d;
    s32 e;
    s32 n;

    if (D_8005B428 == NULL && File_LoadAllocOnDevice("DATA\\ANIMNOIZ.DAT", gFileDevice, &buf, &size, 0) > 0) {
        d = (s32)buf;
        n = *(s32*)(d + 4);
        D_8005B428 = (void*)d;
        e = D_8005B408 = d + 8;
        for (; e < d + n + 8; e += 12) {
            if (*(s32*)(e + 8) != 0) {
                *(s32*)(e + 8) += d;
            }
        }
        n = *(s32*)(e + 4);
        d = D_8005B3E4 = e + 8;
        for (; d < e + n + 8; d += 4) {
            if (*(s32*)d != 0) {
                *(s32*)d += (s32)D_8005B428;
            }
        }
    }
}
