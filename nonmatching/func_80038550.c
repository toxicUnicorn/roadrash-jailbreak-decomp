// Route_DirAt (trkload, 2026-10-28, from Ghidra): 32 differing instructions of 99, 9 structural — the branch layout of
// FIX_DIV_SIGNED (in the original len in v0 and copies in a1 in each branch) and a separate return 0 tail after return
// 1, which GCC merges in ours.
// Permuter (6 min) only reuses parameter c for len. Did not help (2026-10-30): Fix_SDivInl instead of the macro (32),
// if (Route_StepFwd(...) != 0) { ...; return 1; } return 0; (52: GCC puts move v0,zero in the beqz slot, the original
// does not)
// Route direction at a point at distance b from the node (corrected for slope c): interpolates between the directions
// of the current and next node, result in out
// Route_DirAt (trkload, 2026-10-28, з Ghidra): 32 розбіжні інструкції з 99, 9 структурних — розташування гілок
// FIX_DIV_SIGNED (в оригіналі len у v0 і копії в a1 у кожній гілці) і окремий хвіст return 0 після return 1, який GCC у
// нас зливає.
// Permuter (6 хв) лише повторно використовує параметр c для len. Не допомогли (2026-10-30): Fix_SDivInl замість макросу
// (32), if (Route_StepFwd(...) != 0) { ...; return 1; } return 0; (52: GCC кладе move v0,zero у слот beqz, оригінал —
// ні)
// Напрямок маршруту в точці на відстані b від вузла (із поправкою на нахил c): інтерполює між напрямками поточного й
// наступного вузла, результат у out
s32 Route_DirAt(void* o, s32 b, s32 c, RouteAt* at, s16* out) {
    RouteAt t;
    RouteNext nx;
    s32 x[4];
    RouteNode* node;
    s32 len;
    s32 k;

    nx.at[0].item = NULL;
    node = at->node;
    if ((node->idx == 0 || node->idx == at->seg->count - 1) && Route_IsEndInDir(at, 1) != 0) {
        return 0;
    }
    Mem_Copy32(&t, at, 0x20);
    if (Route_StepFwd(RACER_SUB(o), &t, &nx, x, 3) == 0) {
        return 0;
    }
    len = node->len - Fix_Mul64(c, Trig_Tan(node->ang));
    k = FIX_DIV_SIGNED(b, len);
    k = CLAMP0(k, 0x10000); // clamp 0…0x10000 / обмеження 0…0x10000
    Vec3S_CombineToS(node->dir, nx.at[0].node->dir, out, 0x10000 - k, k);
    Vec3S_Normalize(out);
    return 1;
}
