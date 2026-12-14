// VertTbl_Alloc (ovl_i): 7 differences — the original computes the second address into a new register (v1), and lui
// takes a0. 2026-10-30: now 22 — after ba82491 (declarations in cddir.h instead of local extern void*) GCC keeps
// %hi(gVertCam) in s2 across the call; the typed forms (Point16*) — the same 22.
// buf = Mem_Alloc(...) and computing from buf — the same 7; permuter (5 min) — only the hack new_var = &buf. Also did
// not help (2026-10-28): local p with +=, `n * 16 + base`, a/b for n·16 and n·4, ACB8 from ACB0, array u8[16]
// 2026-12-13: 22 → 7 with local p (the pointer from Mem_Alloc): GCC no longer keeps %hi(gVertCam) in s2. Remaining is
// the same as before: the original puts p + n·16 in a new register (v1) and leaves p in v0. Did not help: chained
// assignments, q = p + n·16, p += …, a different store order (6–10)
// Allocates one buffer for n entries and splits it into three tables: 16, 4 and 1 bytes per entry
// VertTbl_Alloc (ovl_i): 7 розбіжностей — оригінал рахує другу адресу в новий регістр (v1), а lui бере a0. 2026-10-30:
// зараз 22 — після ba82491 (оголошення в cddir.h замість локальних extern void*) GCC тримає %hi(gVertCam) у s2 протягом
// виклику; типізовані форми (Point16*) — ті самі 22.
// buf = Mem_Alloc(...) і обчислення від buf — ті самі 7; permuter (5 хв) — лише хак new_var = &buf.
// Не допомогли також (2026-10-28): локальний p з +=, `n * 16 + base`, a/b для n·16 і n·4, ACB8 від ACB0, масив u8[16]
// 2026-12-13: 22 → 7 з локальним p (покажчик з Mem_Alloc): GCC більше не тримає %hi(gVertCam) у s2. Лишилось те саме,
// що й раніше: оригінал кладе p + n·16 у новий регістр (v1), а p лишає у v0. Не допомогли: ланцюгові присвоєння, q = p
// + n·16, p += …, інший порядок записів (6–10)
// Виділяє один буфер на n записів і ділить його на три таблиці: по 16, 4 і 1 байту на запис
void VertTbl_Alloc(s32 n) {
    u8* p;

    p = Mem_Alloc(n * 16 + n * 4 + n, 0);
    gVertCam = p;
    gVertSxy = (Point16*)(p + n * 16);
    gVertClip = (u8*)gVertSxy + n * 4;
}
