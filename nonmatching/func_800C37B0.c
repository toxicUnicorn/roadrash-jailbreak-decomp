// 2026-10-30: `p[i + 1] = gAnimPathSteps[off + i + 1]` in a plain for — 60 (was 67); n = D[off] without + 2 and u8/s32 n —
// worse. Test file: GCC keeps the index without a stepped pointer only for a store directly into path[] (not through
// p), but in the full function this is 76–80.
// ~60 differences (some are a data address shift due to a different length): the loop copying intermediate ids into
// path the original keeps with an index (sll i; addu p; sh 2), while GCC here reduces the store to a pointer with step
// 2; in the first search loop the registers of i/the pointer are swapped. n must be s16 (otherwise n - 2 folds into
// gAnimPathSteps[off]).
// Model path from r->anim to id by tables gAnimPathIdx (id, offset) and gAnimPathSteps (count, intermediate ids, ...):
// mdl.path gets all steps except the last, mdl.unk260 their count; returns the next id (0xE0 — no path)
// 2026-10-30: `p[i + 1] = gAnimPathSteps[off + i + 1]` у звичайному for — 60 (було 67); n = D[off] без + 2 і u8/s32 n —
// гірше. Тестовий файл: індекс без покажчика з кроком GCC лишає лише для запису прямо в path[] (не через p), але в
// повній функції це 76–80.
// ~60 розбіжностей (частина — зсув адрес даних через іншу довжину): цикл копіювання проміжних id у path оригінал лишає
// з індексом (sll i; addu p; sh 2), а GCC тут зводить запис до покажчика з кроком 2; у першому циклі пошуку
// переставлено регістри i/покажчика. n має бути s16 (інакше n - 2 згортається в gAnimPathSteps[off]).
// Шлях моделей від r->anim до id за таблицями gAnimPathIdx (id, зсув) і gAnimPathSteps (кількість, проміжні id, ...): у
// mdl.path — усі кроки, крім останнього, у mdl.unk260 — їх кількість; повертає наступний id (0xE0 — шляху немає)
// A pair (id, offset) in gAnimPathIdx
// Пара (id, зсув) у gAnimPathIdx
typedef struct {
    u8 id;
    u8 off;
} PairCCBAC;
extern PairCCBAC gAnimPathIdx[];
extern u8 gAnimPathSteps[];

u16 Anim_FindPath(Racer* r, u16 id) {
    u16 path[224];
    u16* p;
    s32 i;
    PairCCBAC* e;
    s32 off;
    s32 j;
    s16 n;
    u16 k;

    i = 0;
    while (gAnimPathIdx[i].id < r->anim) {
        i++;
    }
    e = &gAnimPathIdx[i];
    if (e->id != r->anim) {
        return 0xE0;
    }
    off = e->off;
    for (j = off + 2; gAnimPathSteps[j] < id; j++) {
    }
    if (gAnimPathSteps[j] != id) {
        return 0xE0;
    }
    p = path;
    p[0] = id;
    for (i = 0; i < gAnimPathSteps[off]; i++) {
        p[i + 1] = gAnimPathSteps[off + i + 1];
    }
    p[gAnimPathSteps[off] + 1] = r->anim;
    n = gAnimPathSteps[off] + 2;
    for (k = 0; k < n - 2; k++) {
        r->u260.mdl.path[k] = p[k];
    }
    r->u260.mdl.unk260 = n - 2;
    return p[n - 2];
}
