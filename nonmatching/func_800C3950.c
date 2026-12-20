// func_800C3950 (ovl_g, changing the racer model's pose depending on the rider's speed 0x2A0). Form 950j: structurally
// everything matches except two places (the remaining differences are a one-instruction shift):
// 1. Start: the original fully computes the event index (inst+0xC)*12 before loading base inst+4 and writes addu
//    base,offset.
// 2. The ModelEv_SetLoop call: in the original `andi a2,s6,0xff` (ev & 0xFF) comes first, in the lw delay slot, while
//    ours has it after the gBikeSndIds branch and with a nop. Permuter (score 605 → 295) suggests moving `... >> 4` into
//    a separate variable before the call (reusing frame — a hack). A bitfield {4, 12, 16} for the gAnimDefs entry does
//    not help.
// What has already helped: `v - cur` in comparisons without variable d, `(0x96 - hi)` in parentheses, `v = v * n < lim
// ? v * n : lim`.
// func_800C3950 (ovl_g, зміна пози моделі гонщика залежно від швидкості 0x2A0 водія). Форма 950j: структурно все
// збігається, крім двох місць (решта розбіжностей — зсув на 1 інструкцію):
// 1. Початок: індекс події (inst+0xC)*12 оригінал повністю обчислює до завантаження бази inst+4 і пише addu база,зсув.
// 2. Виклик ModelEv_SetLoop: в оригіналі `andi a2,s6,0xff` (ev & 0xFF) стоїть першим, у слоті затримки lw, а в нас
//    після гілки gBikeSndIds і з nop. Permuter (score 605 → 295) радить винести `... >> 4` в окрему змінну перед
//    викликом (повторне використання frame — хак). Бітове поле {4, 12, 16} для запису gAnimDefs не допомагає.
// Що вже допомогло: `v - cur` у порівняннях без змінної d, `(0x96 - hi)` у дужках, `v = v * n < lim ? v * n : lim`.
extern u8* gBikeSndIds;

#define RD(o, off) (*(s32*)((u8*)(o) + (off)))
#define INST(r, off) (*(s32*)((u8*)(r)->inst + (off)))

u8 func_800C3950(u8* m) {
    Racer* r = (Racer*)m;
    Racer* rider;
    s32 speed;
    s32 v;
    s32 lim;
    s32 n;
    s32 bike;
    s32 ev;
    s32 frame;
    s32 hi;
    s32 d;
    s32 vol;
    s32 chg;
    s32 cur;
    u16 anim;

    ev = 0;
    rider = r->rider;
    speed = RD(rider, 0x2A0);
    v = ABS(speed);
    n = (s16)(*(u16*)((*(u8***)((u8*)INST(r, 0x28) + 4))[((AnimEv*)INST(r, 4))[INST(r, 0xC)].id] + 0x10) - 1);
    bike = (r->unk23C >> 5) & 1;
    lim = n << 16;
    if (bike) {
        if (r->unk4C <= 0xFFFF && speed < 0) {
            lim = 0x38000;
        }
        if (v == 0 && !(r->rider->unk358->unk234 & 2)) {
            v = RD(r->rider->unk358, 0x2A0);
            speed = RD(rider, 0x27C) >= 0 ? v : -v;
            lim = 0x18000;
            if (speed > 0) {
                lim = 0x40000;
            }
        }
    } else if (RD(rider, 0x27C) > 0) {
        ev = 1;
        if (rider->unk358 != NULL && rider->unk440 != 0) {
            lim = 0x50000;
        }
    }
    frame = gGameState->frame;
    if (frame - r->animStart >= 0x12D) {
        hi = rider->speed >> 16;
        d = 0x96 - hi;
        vol = ((d >> 31) & -d) + (0x96 - hi) + ((rider->speed >> 31) & hi);
        if (v > 0xE666) {
            r->animStart = frame;
            if (RD(rider, 0x27C) > 0) {
                ObjNode_Add((u8*)r, 0xF, vol, 3, 2);
            } else {
                ObjNode_Add((u8*)r, 0xC, vol, 3, 2);
            }
        }
    }
    if (v != 0) {
        if (bike) {
            chg = 0;
            if (speed <= 0 || (r->anim != 0x4B && r->anim != 0x52)) {
                if (speed >= 0 || (r->anim != 0x4A && r->anim != 0x51)) {
                    chg = 1;
                }
            }
        } else {
            chg = gAnimDefs[r->anim][1] != 2;
        }
        if (chg) {
            if (gAnimDefs[r->anim][1] == 2) {
                r->unk228 &= ~0x400000;
            } else {
                r->unk228 |= 0x400000;
            }
            if (bike) {
                if (r->anim == 0x4F) {
                    r->anim = speed > 0 ? 0x52 : 0x51;
                } else {
                    r->anim = speed > 0 ? 0x4B : 0x4A;
                }
            } else if (rider->state < 9) {
                r->anim = 0x13;
            } else if (r->anim != 0xD) {
                r->anim = 0x12;
            } else {
                r->anim = 0x14;
            }
            ModelEv_SetLoop((u8*)r->inst, (*(u32*)gAnimDefs[r->anim] >> 4) & 0xFFF, ev & 0xFF, 0,
                          gBikeSndIds != NULL ? *(s32*)(gBikeSndIds + 0x48) : 0);
            if (r->u260.mdl.unk260 != 0) {
                r->u260.mdl.unk260 = 0;
            }
        }
        v = v * n < lim ? v * n : lim;
        ((AnimEv*)INST(r, 4))[INST(r, 0xC)].flags = ev;
        if (r->unk228 & 0x400000) {
            cur = (INST(r, 0x10) << 16) + (INST(r, 0x20) << 16) / INST(r, 0x18);
            if (v - cur > 0x20000) {
                v = cur + 0x20000;
            } else if (v - cur < -0x20000) {
                v = cur - 0x20000;
            } else {
                r->unk228 &= ~0x400000;
            }
        }
        INST(r, 0x24) |= 8;
        INST(r, 0x10) = v >> 16;
        INST(r, 0x20) = (INST(r, 0x18) * (v - (INST(r, 0x10) << 16))) >> 16;
        INST(r, 0x1C) = 0;
        return 1;
    }
    anim = r->anim;
    if (gAnimDefs[anim][1] != 2) {
        return 0;
    }
    switch (anim) {
    case 0x12:
    case 0x13:
        return Racer_PlayAnim(0xB, r, 0);
    case 0x14:
        return Racer_PlayAnim(0xD, r, 1);
    case 0x4A:
    case 0x4B:
        return Racer_PlayAnim(0x4D, r, 0);
    case 0x51:
    case 0x52:
        return Racer_PlayAnim(0x4F, r, 1);
    }
    return 0;
}
