// ModelVars_Reset (I): 21 instructions — only registers: in the original n goes to a1 and the loop pointer takes a0
// ModelVars_Reset (I): 21 інструкція — лише регістри: в оригіналі n переходить у a1, а покажчик циклу бере a0
extern s32 gMaxModelTex16[];
extern s32 gMaxModelTex256[];

void ModelVars_Reset(s32 n) {
    s32 i;
    ModelVar* v;

    D_800D5F70.cnt[0] = 0;
    D_800D5F70.cnt[1] = 0;
    D_800D5F70.cnt[2] = 0;
    D_800D5F70.cnt[3] = 0;
    D_800D5F70.cnt[4] = 0;
    D_8005B2E4 = (u8*)&D_800D5F70;
    v = D_800D5F70.v;
    for (i = 0; i < gMaxModelTex16[n - 1]; i++) {
        v[2].key = 0xFF;
        v++;
    }
    for (i = 0; i < gMaxModelTex256[n - 1]; i++) {
        v = &D_800D5F70.v[i];
        v[26].key = 0xFF;
    }
    D_800D5F70.v[0].key = 0xFF;
    D_800D5F70.v[1].key = 0xFF;
    Tim_LoadToSlot("DATA\RimA1.tim", 0); // a1 is not set in the original / в оригіналі a1 не задано
}
