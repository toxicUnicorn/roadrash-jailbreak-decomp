// Obj_UpdateShade (trkload): the code matches almost completely (240 of 275 due to a register shift). In the original the
// constants -97 and -31 are hoisted out of the loop: -97 into a2 (preserved around calls), -31 into fp; in the build
// -97 is in s8, and -31 is not hoisted. Permuter 15 min without improvements.
// Obj_UpdateShade (trkload): код збігається майже повністю (240 з 275 через зсув регістрів). В оригіналі константи -97 і
// -31 винесено з циклу: -97 в a2 (зберігається навколо викликів), -31 у fp; у збірці -97 в s8, а -31 не винесено.
// Permuter 15 хв без покращень.
s32 Obj_SegmentSidesDiffer(u8* o, u8* e);

void Obj_UpdateShade(Obj3A9D8* p) {
    s32 tbl[6] = { 15, 15, 15, 7, 1, 1 };
    s32 st;
    u8* e;
    ZoneRef* z;
    s32 n;
    s32 i;
    s32 j;
    Bsdt28* b;
    s32 k;
    u32 lim;
    Obj3A9D8* o;

    st = p->st;
    e = NULL;
    p->st = 0;
    p->b8 = 0;
    p->b9 = 0;
    if (p->unk1F0 != NULL) {
        z = p->unk1F0;
        n = 1;
    } else {
        if (p->unk1EC == NULL) {
            return;
        }
        e = p->unk1EC;
        if (p->unk158 >= 0) {
            e += 2;
        }
        n = e[1];
        z = NULL;
    }
    if (n > 0) {
        if (z == NULL && e != NULL) {
            z = (ZoneRef*)&p->unk148->unk64[e[0] * 4];
        }
        for (i = 0; i < n; i++, z++) {
            b = &p->unk148->unk60[z->idx];
            for (j = 0; j < z->count; j++, b++) {
                if (Obj_SegmentSidesDiffer(p, b) != 0) {
                    switch (b->kind & 0xF) {
                    case 1:
                    case 2:
                        p->b9 = b->kind >> 9;
                        break;
                    case 5:
                        p->st = 1;
                        p->b8 = 1;
                        p->b9 = 1;
                        break;
                    case 4:
                    case 6:
                    case 7:
                    case 8:
                        if (((p->unkAC >> 5) != 4) | ((p->unkAC & 0x1F) < 0x1E)) {
                            if ((p->speed >> 16) != 0) {
                                k = p->speed >> 20;
                                lim = tbl[(k & ~(k >> 31)) + ((5 - k) & ((5 - k) >> 31))];
                                if (p->cnt < lim) {
                                    p->st = (st != 0) << 1;
                                } else if (st != 0) {
                                    p->cnt = 0;
                                    if (Rand_Next() & lim) {
                                        p->st = 0;
                                        p->cnt = Rand_Next() % lim;
                                    }
                                } else {
                                    p->st = 2;
                                }
                                p->cnt++;
                            }
                        }
                        p->b9 = 1;
                        p->b8 = (b->kind & 0xF) != 6 && (b->kind & 0xF) != 8;
                        break;
                    case 3:
                        p->b8 = 1;
                        p->b9 = 1;
                        break;
                    }
                }
                if (p->st != 0) {
                    break;
                }
            }
            if (p->st != 0) {
                break;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        for (o = p->link[i].next; o != NULL; o = o->link[i].next) {
            o->st = p->st;
        }
    }
}
