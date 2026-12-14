// Menu_ConfirmBack (F): 0 structural, 16 instructions (2026-10-30; was 17/43) — only r/i in s2/s1 swapped. Found via
// Ghidra: branch 0x4A jumps into branch 0x52 to the p+0xA write (goto set), r = 1 — in each branch before the write,
// not after.
// Did not help: r/i declaration order, a moving pointer e (21), &arr[i * 0xC0].
// Menu_ConfirmBack (F): 0 структурних, 16 інструкцій (2026-10-30; було 17/43) — лише r/i у s2/s1 навпаки. Знайдено за
// Ghidra: гілка 0x4A стрибає в гілку 0x52 на запис p+0xA (goto set), r = 1 — у кожній гілці перед записом, а не після.
// Не допомогли: порядок оголошень r/i, рухомий покажчик e (21), &arr[i * 0xC0].
s32 Menu_ConfirmBack(u8* p) {
    s32 r = 0;
    s32 i;
    s32 snd;

    if (*(s16*)(p + 2) != 0) {
        MS->confirmYes = 0;
        Menu_SelectById(gMenuDescs[36], 0);
    }
    for (i = (s8)p[0xE]; i < (s8)p[0xE] + (s8)p[0xF] && r == 0; i++) {
        s8* g = gMenuState;
        PadCtl* e = &gPads[i];

        if (e->ent[PADK_CROSS].pressed > 0) {
            snd = 2;
            if (g[0x19] == 0) {
                goto set;
            }
            r = 1;
            ((MenuState*)g)->next = ((MenuState*)g)->backScreen;
        } else {
            snd = 3;
            if (e->ent[PADK_TRIANGLE].pressed <= 0) {
                continue;
            }
        set:
            r = 1;
            ((MenuState*)g)->next = *(u16*)(p + 0xA);
        }
        MenuSfx_Play(snd);
    }
    if (r == 0) {
        r = 2;
    }
    return r;
}
