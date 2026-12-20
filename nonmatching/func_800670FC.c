// func_800670FC (I): 11 instructions — the order of lw gGameState / lhu r->unkAC before the unk8[2 + unkAC] checks, the
// order of copies in the loop prologue and the registers in n->unk158 ± r->unk134; needs s32 Player_PaletteVariant; permuter
// (600 s) — 175
// 2026-12-13: tried the cnt/i order, cnt = gNumRacers before n->unk144 (79), if/else instead of the ternary (9–10), <=
// 0 ? nd : d (8), ?: from r->unk134 (21), declaration order d/nd, i/cnt — 7
// 2026-12-13 (2): tried d/nd, e, cnt as block-local variables (7–8), nd = -d; if (x > 0) nd = d; x += nd (10), the
// result in nd via if/else or ?: (10) — 7
// func_800670FC (I): 11 інструкцій — порядок lw gGameState / lhu r->unkAC перед перевірками unk8[2 + unkAC], порядок
// копій у пролозі циклу й регістри в n->unk158 ± r->unk134; потребує s32 Player_PaletteVariant; permuter (600 с) — 175
// 2026-12-13: спробувано порядок cnt/i, cnt = gNumRacers до n->unk144 (79), if/else замість тернарного (9–10), <= 0 ?
// nd : d (8), ?: від r->unk134 (21), порядок оголошень d/nd, i/cnt — 7
// 2026-12-13 (2): спробувано d/nd, e, cnt як локальні змінні блоку (7–8), nd = -d; if (x > 0) nd = d; x += nd (10),
// результат у nd через if/else чи ?: (10) — 7
extern u8 gAttitudeSlots[];
extern u8 gAttitudeOwners[];
void func_800670FC(Racer* r, s32 a, s32 slot, s32 id) {
    Racer* n;
    Racer* m;
    Racer* e;
    s32 k;
    s32 i;
    s32 cnt;
    s32 d;
    s32 nd;

    r->unk358 = (Racer*)Racer_Alloc(id);
    n = r->unk358;
    n->unk358 = r;
    n->unk440 = 0;
    n->unk22C = r->unk22C;
    n->unk230 = r->unk230;
    n->unk340 = NULL;
    Racer_ResetPhysics(n);
    m = (Racer*)Passenger_Alloc(id); // passenger in the racer model list: Passenger has the same prefix as Racer / пасажир у списку моделей гонщиків: Passenger має той самий префікс, що й Racer
    n->model = m;
    m->rider = n;
    n->unk43C = (ObjSlotInfo*)&gRacerProfiles[slot];
    gAttitudeSlots[n->unkAC] = slot;
    gAttitudeOwners[slot] = n->unkAC;
    ObjSlotInfo_Setup(a, (r->unk43C->unk1 & 0xF) + 0x14, n);
    n->unk130 = 0x7333;
    n->unk134 = 0x8000;
    n->unk138 = 0x1CCCC;
    n->hits[0].type = 1;
    n->hits[0].id = 0xE0;
    n->numHits = 1;
    n->unk13C = r->unk13C;
    if (gGameState->raceMode == 0x2C) {
        m->unk4C = 0x10000;
    }
    k = Player_PaletteVariant(r == gPlayer2Racer);
    if (k != -1) {
        m->unk12 = k + 2;
    }
    m->state = Model_ApplyVariant(m, 1, (r->unk43C->unk1 & 0xF) * 9 + gGameState->difficulty, 1);
    Obj_InitBox(m, 0);
    *((u8*)m + 0x239) = 0x29;
    m->u25C.animClass = 1;
    *((s8*)m + 0x23B) = -1;
    m->unk22C = NULL;
    m->inst = NULL;
    *((u8*)m + 0x23A) = 0;
    m->unk23C = 0;
    m->flag18 = 1;
    *(s16*)((u8*)m + 0x140) = r->unk140;
    m->anim = 0xE0;
    if (gGameState->monkey[r->unkAC] != 0) {
        m->unk23C |= 0x20;
        r->model->unk23C |= 0x10;
        Obj_AttachPart(r, m, 2, 1);
    }
    if (gGameState->monkey[r->unkAC] == 2) {
        m->unk23C |= 0x40;
    }
    Mem_Copy32(n->unk148, r->unk148, 0x20);
    Mem_Copy32(&n->route, &r->route, 0xC);
    Mem_Copy32(n->unk174, r->unk174, 0x38);
    n->unk144 = r->unk144;
    n->unk140 = r->unk140;
    if (gNumRacers >= 3) {
        i = 2;
        cnt = gNumRacers;
        do {
            e = &gRacerTbl[(u16)i++];
            if ((e->state < 9) == (r->state < 9)) {
                r->unk134 = e->unk134;
                i = gNumRacers;
                r->unk130 = e->unk130;
                r->unk138 = e->unk138;
            }
        } while (i < cnt);
    } else {
        r->unk134 = 0xC000;
        r->unk130 = 0x4000;
        r->unk138 = 0x10000;
    }
    Vec3_AddScaledS(&r->x, r->rot[0], r->unk130 + n->unk130, &n->x);
    n->unk1F8[0] = n->x;
    n->unk1F8[1] = n->y;
    n->unk1F8[2] = n->z;
    n->unk1D4[0] = n->x;
    n->unk1D4[1] = n->y;
    n->unk1D4[2] = n->z;
    d = r->unk134;
    nd = -d;
    n->unk148[4] += n->unk148[4] > 0 ? d : nd;
}
