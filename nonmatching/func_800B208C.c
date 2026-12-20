// func_800B208C (ovl_g): 9 structural differences. Remaining: the store of dep (sp+0x48) after Vec3_DotS comes later,
// lui gGameState before lhu 0xAC after the 0x1FC store, and in the Rand_Next() % 3 branch the original copies the
// choice through one more register.
// The order 1B6, 1B8, 1BA and goto tail — as in the build (Ghidra shows it differently).
// With `u16 c` the registers are almost as in the original (79 differing instructions instead of 205), but andi 0xFFFF
// lands after the switch branches merge (13 structural); a separate variable for 0x36/0x35 before `- 2` changes
// nothing.
// func_800B208C (ovl_g): 9 структурних розбіжностей. Лишилися: запис dep (sp+0x48) після Vec3_DotS іде пізніше, lui
// gGameState перед lhu 0xAC після запису 0x1FC, і в гілці Rand_Next() % 3 оригінал копіює вибір через ще один регістр.
// Порядок 1B6, 1B8, 1BA і goto tail — так у збірці (Ghidra показує інакше).
// З `u16 c` регістри майже як в оригіналі (79 розбіжних інструкцій замість 205), але andi 0xFFFF іде після злиття
// гілок switch (13 структурних); окрема змінна для 0x36/0x35 перед `- 2` нічого не змінює.
extern u32 gAnimDef49Word;

// Dot product of v with normal 0x20A (4.12)
// Скалярний добуток v на нормаль 0x20A (4.12)
static inline s32 Obj_DotDir20A(s32* v, u8* r) {
    s32 x = Fix_MulInl(v[0], *(s16*)(r + 0x20A) << 4);
    s32 y = Fix_MulInl(v[1], *(s16*)(r + 0x20C) << 4);
    s32 z = Fix_MulInl(v[2], *(s16*)(r + 0x20E) << 4);

    return z + (y + x);
}

void func_800B208C(u8* r) {
    u8* p;
    u8* o;
    AnimEv* e;
    u32 c;
    u32 k;
    s32 x;
    s32 v[4];
    s32 d[4];
    s16 n[3];
    s32 dep;

    n[0] = -*(s16*)(r + 0x20A);
    n[1] = -*(s16*)(r + 0x20C);
    n[2] = -*(s16*)(r + 0x20E);
    if ((u32)Plane_FindDeepestOf8(r + 0xC4, (u8*)n, r + 0x1F8, &dep, NULL) >= 8) {
        return;
    }
    p = NULL;
    if ((*(u16*)(r + 0xAC) >> 5) == 1) {
        p = r;
    }
    if ((((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) ||
        ((*(u16*)(r + 0xAC) >> 5) == 1 && (r[0x23C] & 0x20))) {
        ObjNode_AddKind7((TrackObj*)r, 3, 300, 1);
    }
    if (*(s8*)(r + 0x216) == 4 || (*(u32*)(r + 0x228) & 0x4000000)) {
        if (ABS(dep) > 0x50000) {
            *(s32*)(r + 0x1C8) = *(s32*)(r + 0x1CC) = *(s32*)(r + 0x1D0) = 0;
            *(u32*)(r + 0x228) = (*(u32*)(r + 0x228) | 0x4000000) & ~0x40000000;
        }
        if (((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) {
            *(u32*)(r + 0x228) |= 0x80000;
        }
    } else {
        Vec3_ScaleS(dep, n, v);
        Obj_Translate(r, (u8*)v, 1);
        if (n[1] >= -0xA48) {
            if (Obj_AlignToNormal(r, n, 0x80000) == 2 && *(u16*)(r + 0x220) != 0x2B) {
                Racer_PlayAnim(0x2B, (Racer*)r, 3);
            }
        } else if (*(s8*)(r + 0x217) > 0 || *(s32*)(r + 0x1E0) <= 0x6B4A1) {
            d[0] = *(s32*)(r + 0x1F8) - *(s32*)(r + 0xB8);
            d[1] = *(s32*)(r + 0x1FC) - *(s32*)(r + 0xBC);
            d[2] = *(s32*)(r + 0x200) - *(s32*)(r + 0xC0);
            *(s32*)(r + 0x1FC) = Obj_DotDir20A(d, r);
            x = *(s32*)(r + 0x1FC);
            if (x < 0) {
                x = 0;
            }
            *(s32*)(r + 0x1FC) = x;
            if ((((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) &&
                !(*(u32*)(r + 0x184) & 1) &&
                Route_DirAt(r, *(s32*)(r + 0x15C), *(s32*)(r + 0x158), r + 0x148, (s16*)(r + 0x1B6)) == 1) {
                *(s16*)(r + 0x1B6) = -*(s16*)(r + 0x1B6);
                *(s16*)(r + 0x1B8) = -*(s16*)(r + 0x1B8);
                *(s16*)(r + 0x1BA) = -*(s16*)(r + 0x1BA);
            }
            Basis_OrthoFromZ(r);
            dep = Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x1C2));
            *(s16*)(r + 0x1C2) = *(s16*)(r + 0x210);
            *(s16*)(r + 0x1C4) = *(s16*)(r + 0x212);
            *(s16*)(r + 0x1C6) = *(s16*)(r + 0x214);
            if (dep < 0) {
                *(s16*)(r + 0x1C2) = -*(s16*)(r + 0x210);
                *(s16*)(r + 0x1C4) = -*(s16*)(r + 0x212);
                *(s16*)(r + 0x1C6) = -*(s16*)(r + 0x214);
            }
            switch (*(u16*)(r + 0x220)) {
                case 0x2E:
                    k = Rand_Next() % 3;
                    c = 0x36;
                    if (k == 0) {
                        c = 0x35;
                    }
                    if (k == 1) {
                        c -= 2;
                    }
                    break;
                case 0x2B:
                    c = 0x2D;
                    break;
                case 0x2F:
                    c = 0x3A;
                    break;
                default:
                    c = *(u16*)(r + 0x220);
                    break;
            }
            if (c == 0x30) {
                *(s32*)(*(u8**)(r + 0x21C) + 0x18) = 4;
            } else if (c == 0x31) {
                *(s32*)(*(u8**)(r + 0x21C) + 0x18) = 8;
                o = *(u8**)(r + 0x21C);
                e = &(*(AnimEv**)(o + 4))[*(s32*)(o + 0xC)];
                ModelEv_Set(*(u8**)(r + 0x21C), (gAnimDef49Word >> 4) & 0xFFF, 0, *(s16*)(o + 0x10),
                            (s16)(*(u16*)((*(u8***)(*(u8**)(o + 0x28) + 4))[e->id] + 0x10) - 1), 0,
                            gBikeSndIds ? *(s32*)(gBikeSndIds + 0xC4) : 0);
                Racer_SetAnim(0x31, (Racer*)r, 0);
            } else {
                Racer_PlayAnim((u16)c, (Racer*)r, 2);
            }
            if (p != NULL) {
                *(s32*)(p + 0x258) = 0x30000;
            } else {
                *(s32*)(r + 0x1E8) = 0x30000;
            }
            Vec3_ScaleS(*(s32*)(r + 0x1E0), (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
            r[0x217] = 0;
            *(u32*)(r + 0x228) &= ~0x40000000;
            if (((*(u16*)(r + 0xAC) >> 5) == 1) & ((*(u16*)(r + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) {
                gPlayers[*(u16*)(*(u8**)(p + 0x254) + 0xAC)].flags &= ~0x80;
            }
            goto tail;
        } else {
            Obj_AlignToNormal(r, n, 0);
        }
        Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), 0x37, 0);
    tail:
        if (p != NULL &&
            ((((*(u16*)(p + 0xAC) >> 5) == 1) & ((*(u16*)(p + 0xAC) & 0x1F) < (s32)gGameState->numPlayers)) ||
             (*(u32*)(p + 0x23C) & 0x60) == 0x20) &&
            gDemoMode == 0) {
            Racer_HitRumble(*(u8**)(p + 0x254), p, *(s32*)(p + 0x1E0), 0x165A1C, 2);
        }
        r[0x217]++;
    }
    if (p != NULL && (*(u32*)(r + 0x228) & 0x80000) &&
        gPlayers[*(u16*)(*(u8**)(p + 0x254) + 0xAC)].unk314 < 0) {
        gPlayers[*(u16*)(*(u8**)(p + 0x254) + 0xAC)].unk314 = 0;
    }
}
