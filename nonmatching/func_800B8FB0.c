// Rival_ReactTo (G): 4 difference blocks. Control flow and registers almost match; remaining: 1) the original computes
// the gRacerClasses entry address twice (`base + off` for unk4 and `off + base` for unk11), while GCC reduces it to one;
// 2) the comparison `(p[2] & 0xF) >= unk11` is a signed slt only with a separate variable rank (unk11 is u8; without
// the variable GCC sees two non-negative operands and uses sltu; 2026-10-30, 5 → 4 blocks); 3) in the shared tail the
// original reads q[0] (lhu a0) before the h->type == 0x10 check. The Tbl2EE4 struct and the prototypes are already in
// ovl_g.c (HitHist_Push returns s32). Double address (item 1): t[c], (t + c), c * 0x24 + (u8*)t, gRacerClasses[c]
// directly, byte offsets — GCC always reduces it to one
// Rival_ReactTo (G): 4 блоки розбіжностей. Потік керування й регістри майже збігаються; лишились: 1) оригінал двічі
// рахує адресу запису gRacerClasses (`base + off` для unk4 і `off + base` для unk11), а GCC зводить в одну; 2) порівняння
// `(p[2] & 0xF) >= unk11` — знакове slt лише з окремою змінною rank (unk11 — u8; без змінної GCC бачить два
// невід'ємні операнди й бере sltu; 2026-10-30, 5 → 4 блоки); 3) у спільному хвості оригінал читає q[0] (lhu a0) ще
// до перевірки h->type == 0x10. Структура Tbl2EE4 і прототипи вже в ovl_g.c (HitHist_Push повертає s32). Подвійна
// адреса (п. 1): t[c], (t + c), c * 0x24 + (u8*)t, gRacerClasses[c] напряму, байтові зміщення — GCC завжди зводить в одну
s32 Rival_ReactTo(u8* r, s8 lvl, u8* o) {
    u8* p = *(u8**)(r + 0x43C);
    Tbl2EE4* t = gRacerClasses;
    s32 c = p[1] & 0xF;
    s32 d = (*(s32*)(r + 0x144) - *(s32*)(o + 0x144)) << 4;
    s32 k = (lvl >= (s8)t[c].unk4) + (lvl >= t[c].unk4 >> 8);
    HitHist* h;
    s16 q[2];
    s8 i;
    u8* m;
    s32 rank;

    rank = p[2] & 0xF;
    if (rank >= t[c].unk11) {
        k |= 4;
    }
    h = (HitHist*)(r + (s8)r[0x3B2] * 8 + 0x3B4);
    switch (k) {
        case 6:
            if (Racer_CanInteractRival(r, o, d) == 0) {
                return 0;
            }
            if (*(u16*)(o + 0xAC) < gGameState->numPlayers) {
                Sfx_PlayVoice(*(u16*)(r + 0xAC), 0);
            }
            q[0] = 0x10;
            p = *(u8**)(r + 0x43C);
            if (*(u16*)(p + 0x2C) & 0x1FF) {
                p[0x3C] = 0x8F;
                for (i = 0; i < 8; i++) {
                    if ((*(u8**)(r + 0x43C))[0x3C] < (*(u8**)(r + 0x43C) + i)[0x34]) {
                        (*(u8**)(r + 0x43C))[0x3C] = (*(u8**)(r + 0x43C) + i)[0x34];
                    }
                }
                Rival_PickWeapon(*(u8**)(r + 0x43C));
            } else {
                p[0x2E] = 9;
                (*(u8**)(r + 0x43C))[0x2F] = 0;
                (*(u8**)(r + 0x43C))[0x3C] = 0x26;
            }
            break;
        case 1:
        case 2:
        case 5:
            if (Racer_CanInteractRival(r, o, d) == 0) {
                return 0;
            }
            q[0] = 0x10;
            Rival_PickAttack(*(u8**)(r + 0x43C));
            break;
        case 0:
        case 4:
            if (Racer_CanInteractRival(r, o, d) != 0 && ABS(d) < gRivalReactDist) {
                q[0] = 9;
            } else if (Racer_IsNear(r, o, d) != 0) {
                q[0] = 8;
            } else {
                return 0;
            }
            break;
        default:
            return 0;
    }
    if (h->id == *(u16*)(o + 0xAC)) {
        if (h->type == 6) {
            return 0;
        }
        if (h->type == 0x10 && (u16)q[0] != h->type) {
            m = *(u8**)(r + 0x354);
            if (gAnimDefs[*(u16*)(m + 0x220)][1] == 3) {
                Racer_PlayAnim(*(u16*)(gAnimGrps + m[0x239] * 12), (Racer*)m, 2);
            }
        }
        h->type = q[0];
        return 1;
    }
    q[1] = *(u16*)(o + 0xAC);
    return HitHist_Push(q, 2, (Racer*)r);
}
