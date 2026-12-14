// Ptx_UpdateSectionModels (ptx, 2026-10-29, from Ghidra): 53 structural of 298 (was 73). Inline Ent6_Has(id, pos, e) —
// the struct as the last parameter gives slots 0x18/0x28 as in the original; the second check is nested in the first,
// early return 0, the key for Ptx_FindSlot is key & 0x0FFFFFFF. Remaining: the Ent6 copy in the loop shares a slot with
// the first one (separate 0x38 in the original), frame 0x68 with s5–s8, the "found in loop" block in the original comes
// right after the racer selection
// Ptx_UpdateSectionModels (ptx, 2026-10-29, з Ghidra): 53 структурні з 298 (було 73). Inline Ent6_Has(id, pos, e) —
// структура останнім параметром дає слоти 0x18/0x28 як в оригіналі; друга перевірка вкладена в першу, ранній return 0,
// ключ для Ptx_FindSlot — key & 0x0FFFFFFF. Лишилося: копія Ent6 у циклі ділить слот із першою (в оригіналі окремий
// 0x38), кадр 0x68 з s5–s8, блок «знайдено в циклі» в оригіналі одразу після вибору гонщика
// No extern (COMMON), so that access goes through $gp as in the original (definitions are in replay.c and data_main)
// Без extern (COMMON), щоб доступ ішов через $gp, як в оригіналі (визначення — в replay.c і data_main)
ReplayJump* D_8005B508[2];
u32* D_8005B518;
s32 D_8005B570; // total entries in both lists / разом записів у двох списках
s32 D_8005B574; // count in D_800D9B68 / кількість у D_800D9B68
extern s32 D_800D9B68[6]; // model keys not yet among the ready gPtxSlots entries / ключі моделей, яких ще нема серед готових записів gPtxSlots

// Whether position pos of route id lies in segment e (e is passed by value)
// Чи лежить позиція pos маршруту id у відрізку e (e передається за значенням)
static inline s32 Ent6_Has(u32 id, s32 pos, Ent6 e) {
    s32 r = 0;

    if (e.id == id && e.a <= pos) {
        r = pos <= e.b;
    }
    return r;
}

// Updates the section model lists for player g: finds the route section (ReplayJump) with the racer's position
// (current, the neighbour in the direction of travel, or by search in table D_8005B518) and splits its keys into ready
// gPtxSlots entries (D_800D9B80[g]) and missing ones (D_800D9B68). Returns the number of ready ones
// Оновлює списки моделей ділянки для гравця g: знаходить ділянку маршруту (ReplayJump) з позицією гонщика (поточну,
// сусідню в напрямку руху або пошуком у таблиці D_8005B518) і розкладає її ключі на готові записи gPtxSlots
// (D_800D9B80[g]) та відсутні (D_800D9B68). Повертає кількість готових
s32 Ptx_UpdateSectionModels(s32 g) {
    Racer* r;
    ReplayJump* z;
    u32 id;
    s32 pos;
    s32 i;
    s32 n;
    u32 k;
    u32 key;
    s32 s;

    if (D_8005B518 == NULL) {
        D_8005B568[g] = D_8005B578[g] = PtxGrp_ListReady(D_800D9B80[g].ids, g);
    }
    r = gRacers[g];
    if (r->model->u25C.animClass - 3 < 2) {
        r = r->model;
    }
    if ((r->route.key >> 16) == 0) {
        id = r->route.key & 0xFFFF;
        pos = ((Fixed*)&r->route.pos)->i;
        z = D_8005B508[g];
        if (z != NULL) {
            if (Ent6_Has(id, pos, z->range)) {
                goto found;
            }
            // always true (z == D_8005B508[g]), but the original re-reads the global and checks again
            // завжди істинно (z == D_8005B508[g]), але оригінал перечитує глобальну й перевіряє ще раз
            if (D_8005B508[g] != NULL) {
                if (id == D_8005B508[g]->range.id) {
                    D_8005B508[g] += r->route.dir;
                }
                z = D_8005B508[g];
                if (z != NULL && Ent6_Has(id, pos, z->range)) {
                    goto found;
                }
            }
        }
        D_8005B508[g] = NULL;
        z = (ReplayJump*)D_8005B518[id];
        for (i = 0; i < 0x8C; i++, z++) {
            if (id != z->range.id) {
                break;
            }
            if (Ent6_Has(id, pos, z->range)) {
                D_8005B508[g] = z;
                break;
            }
        }
    }
found:
    if (D_8005B508[g] == NULL) {
        return 0;
    }
    for (i = 0; i < 12; i++) {
        D_800D9B80[g].ids[i] = -1;
    }
    for (i = 5; i >= 0; i--) {
        D_800D9B68[i] = -1;
    }
    D_8005B568[g] = 0;
    D_8005B570 = 0;
    D_8005B574 = 0;
    for (i = 0; i < 6; i++) {
        k = D_8005B508[g]->keys[i];
        if (k == 0xFFFF) {
            break;
        }
        key = ((k & 0x8000) << 16) | ((k & 0x7C00) << 13) | (k & 0x3FF);
        if (key != -1) {
            s = Ptx_FindSlot(key & 0x0FFFFFFF, g);
            if (s == -1 || gPtxSlots[s].unk8 == -1 || gPtxSlots[s].unk4 == 0 || !func_800363F0(&gPtxSlots[s])) {
                D_800D9B68[D_8005B574++] = key;
            } else {
                D_800D9B80[g].ids[D_8005B568[g]++] = s;
            }
        }
    }
    D_8005B578[g] = D_8005B568[g];
    n = D_8005B568[g];
    D_8005B570 = n + D_8005B574;
    return n;
}
