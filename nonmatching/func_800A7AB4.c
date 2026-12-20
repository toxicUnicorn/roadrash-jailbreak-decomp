// func_800A7AB4 (G): 1 real difference remains (the rest is an address shift): the original copies the loaded r->unkAC
// to a0 (`move a0,v1`) and compares i < id against it, ours has no copy. The & 3 mask comes from a separate inline
// Racer_Group3 for r.
// Did not help (2026-10-30): a single condition via && and `a = e; b = r;` with a swap per Ghidra, variable id
// (u16/u32) after the checks, helper parameters u16/s32, the expanded expression without inline, Racer_Group3 modifying
// the parameter (`id &= 0xF`) — no copy
// func_800A7AB4 (G): лишилася 1 справжня розбіжність (решта — зсув адрес): оригінал копіює прочитаний r->unkAC у a0
// (`move a0,v1`) і порівнює з ним i < id, у нас копії немає. Маску & 3 дає окрема inline Racer_Group3 для r. Не
// допомогли (2026-10-30): одна умова через && і `a = e; b = r;` з обміном за Ghidra, змінна id (u16/u32) після
// перевірок, параметри помічників u16/s32, розгорнутий вираз без inline, Racer_Group3 зі зміною параметра (`id &= 0xF`)
// — копії немає
extern u32 gCollMasksCopy[];
s32 func_800AB7A0(u8* r, u8* q, s32 noRec);

static inline u32 Racer_Group(u32 id) {
    return gCollMasksCopy[id >> 4] >> ((id & 0xF) * 2);
}

static inline u32 Racer_Group3(u32 id) {
    return (gCollMasksCopy[id >> 4] >> ((id & 0xF) * 2)) & 3;
}

void func_800A7AB4(u8* r, u8* v, u16 skip) {
    u16 i;
    u8* e;
    u8* a;
    u8* b;

    for (i = 0; i < gNumRacers; i++) {
        if (i == *(u16*)(r + 0xAC) || i == skip) {
            continue;
        }
        if (!(Racer_Group(i) & Racer_Group3(*(u16*)(r + 0xAC)))) {
            continue;
        }
        e = (u8*)&gRacerTbl[i];
        if (i < *(u16*)(r + 0xAC)) {
            a = r;
            b = e;
        } else {
            a = e;
            b = r;
        }
        if (func_800AB7A0(a, b, 1)) {
            Obj_Translate(e, v, 1);
        }
    }
}
