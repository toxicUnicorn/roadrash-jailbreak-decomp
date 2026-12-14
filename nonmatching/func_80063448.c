// func_80063448 (ovl_i): 20 differences — registers in the loop: in the original d in a1 (a copy from v0 after the
// store to c[i].unk1C), j in a2, k in a3, 0xE0 in t0; ours has d in a2, and 0xE0 occupies a1. permuter (600 s) — only
// new_var = 0xE0 (60).
// 2026-12-13: tried d = &c[i] before t (21; move a1,v0 appears as in the original, but d is in a2, 0xE0 in a1), c += i
// (46), without t (32), declaration order (no change) — 20
// func_80063448 (ovl_i): 20 розбіжностей — регістри в циклі: в оригіналі d у a1 (копія з v0 після запису c[i].unk1C), j
// у a2, k у a3, 0xE0 у t0; у нас d у a2, а 0xE0 займає a1. permuter (600 с) — лише new_var = 0xE0 (60). 2026-12-13:
// спробувано d = &c[i] перед t (21; з'являється move a1,v0 як в оригіналі, але d у a2, 0xE0 у a1), c += i (46), без t
// (32), порядок оголошень (без змін) — 20
void func_80063448(s32 i) {
    s32 k = 0;
    s32 j = 0;
    Unk84* s = D_8005B42C;
    Unk40C* c = D_8005B40C;
    Unk40C* d;
    s32* t;

    s[i].unk10 = -1;
    s[i].unk14 = -1;
    s[i].unk18 = -1;
    s[i].unk24 = -1;
    s[i].unk28 = -1;
    s[i].bank = -1;
    c[i].unk1C = -1;
    t = &D_8005B410[i];
    d = &c[i];
    for (; j < d->n0 + d->n1; j++) {
        *(s16*)(k + *t) = 0xE0;
        k += 0x2C;
    }
}
