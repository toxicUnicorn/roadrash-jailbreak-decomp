// Pano_Init (I): 23 instructions (2026-10-30; was 31) — the order of PanoState field writes after bzero found with
// ordperm.py (search over permutations in the preprocessed TU, 7 restarts — nothing better); permuter (600 s) — only
// hacks. The original loads gPanoVramY/gPanoVramX (lhu) right after bzero, before the writes to m; local s16 x, y read
// before m = gPanoState or between writes (2026-10-30) give the same code (31)
// Pano_Init (I): 23 інструкції (2026-10-30; було 31) — порядок записів полів PanoState після bzero знайдено ordperm.py
// (перебір перестановок у препроцесованому TU, 7 перезапусків — кращого немає); permuter (600 с) — лише хаки. Оригінал
// завантажує gPanoVramY/gPanoVramX (lhu) одразу після bzero, ще до записів у m; локальні s16 x, y, прочитані до m =
// gPanoState або між записами (2026-10-30), дають той самий код (31)
extern s32 gPanoVramX;
extern s32 gPanoVramY;
extern u8 D_80013AE4[];
void DecDCTinSync(s32 a);
void DecDCToutSync(s32 a);
void DecDCToutCallback(void* f);

void Pano_Init(void) {
    PanoState* m;

    gPanoState = Mem_Alloc(sizeof(PanoState), 1);
    bzero(gPanoState, sizeof(PanoState));
    m = gPanoState;
    m->colEnd[0] = gPanoVramY + 0x100;
    m->size = sizeof(PanoState);
    m->prev = -1;
    m->unk20 = 1;
    m->unk4 = -1;
    m->hiY = gPanoVramY;
    m->colEnd[1] = gPanoVramY + 0x100;
    m->colEnd[2] = gPanoVramY + 0x100;
    m->colEnd[3] = gPanoVramY + 0x100;
    m->unk18 = 0;
    m->cur = 0;
    m->unk14 = 0;
    m->loY = gPanoVramY;
    m->numSlots = 0;
    m->seg = -1;
    m->pos = -1;
    m->unk24 = 0;
    m->loX = gPanoVramX;
    m->hiX = gPanoVramX;
    Mem_Set32(m->slots, 0, sizeof(m->slots));
    gPanoState->mode = 2;
    DecDCTinSync(0);
    DecDCToutSync(0);
    EnterCriticalSection();
    DecDCToutCallback(D_80013AE4);
    ExitCriticalSection();
}
