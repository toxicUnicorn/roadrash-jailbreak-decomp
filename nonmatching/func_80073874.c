void Ai_Steer(u8* r);
void Racer_Steer(u8* r);
void Racer_LeanFromSteer(u8* r);

void func_80073874(u8* head, s32 dt) {
    u8* n;
    u8* r;
    u8* m;
    s32 rev;
    s32 busy;
    s32 f13;
    s32 a;
    s32 c;
    u32 fl;
    s32 v;
    s32 k;
    s32 free;

    for (n = *(u8**)(head + 4); n != head; n = *(u8**)(n + 4)) {
        r = (u8*)RACER_FROM_NODE(n);
        rev = (*(u32*)(r + 0x230) >> 27) & 1;
        busy = (*(u32*)(r + 0x238) & 0x600) != 0;
        *(u32*)(r + 0x230) &= ~0x100000;
        if (*(u16*)(r + 0xAC) < gGameState->numPlayers && !rev) {
            if (gPads[*(u16*)(r + 0xAC)].analog != 0) {
                *(u32*)(r + 0x230) |= 0x100000;
            }
            if ((*(u8**)(r + 0x354))[0x23C] & 0x10) {
                if (gGameState->numPads >= 2) {
                    if (gPads[gGameState->numPlayers >= 2 ? *(u16*)(r + 0xAC) + 2 : *(u16*)(r + 0xAC) + 1].analog != 0) {
                        *(u32*)(*(u8**)(r + 0x358) + 0x230) |= 0x100000;
                    } else {
                        *(u32*)(*(u8**)(r + 0x358) + 0x230) &= ~0x100000;
                    }
                }
            }
        }
        *(u32*)(r + 0x230) &= ~0x80000;
        if ((busy || (*(u32*)(r + 0x234) & 0x40)) && (*(u32*)(r + 0x238) & 0x1FF)) {
            continue;
        }
        if (*(s32*)(r + 0x2D0) == 0) {
            f13 = (*(u32*)(r + 0x230) >> 13) & 1;
            if (rev && f13) {
                m = *(u8**)(r + 0x22C);
                if (*(u32*)(r + 0x230) & 0x4000) {
                    c = Vec3_DotS((s16*)(r + 0x210), (s16*)(r + 0x334));
                    a = (Fix_Atan2(Vec3_DotS((s16*)(r + 0x204), (s16*)(r + 0x334)), -c) * 25736) >> 8;
                    a = (a > 0 ? 0x1921F : -0x1921F) - a;
                    *(s32*)(r + 0x2D4) = FIX_DIV_SIGNED(ABS(a), *(s32*)(m + 0xE8));
                    *(s32*)(r + 0x1E8) = a < 0 ? -*(s32*)(m + 0xE8) : *(s32*)(m + 0xE8);
                    *(u32*)(r + 0x230) &= ~0x4000;
                }
                fl = *(u32*)(r + 0x230);
                if (*(s32*)(r + 0x2D4) <= 0) {
                    fl &= ~0x2000;
                }
                *(u32*)(r + 0x230) = fl;
                v = 0;
                if (*(s32*)(r + 0x2D4) > 0) {
                    v = *(s32*)(r + 0x1E8);
                }
                *(s32*)(r + 0x1E8) = v;
                if (*(u8**)(r + 0x358) != NULL) {
                    *(s32*)(*(u8**)(r + 0x358) + 0x1E8) = v;
                }
                *(s32*)(r + 0x2D4) -= dt;
                Racer_LeanFromSteer(r);
                continue;
            }
            k = *(s32*)(r + 0x240) + (-busy & (*(s32*)(r + 0x1E0) - *(s32*)(r + 0x240)));
            free = !(*(u32*)(r + 0x230) & 0x300);
            if (k > 0 || (*(u32*)(*(u8**)(r + 0x354) + 0x25C) < 2 && (*(u32*)(r + 0x230) & 0x42) == 2)) {
                if (f13 && free) {
                    if (Vec3_DotS((s16*)(r + 0x334), (s16*)(r + 0x204)) > 0) {
                        *(u32*)(r + 0x230) |= 0x200;
                    } else {
                        *(u32*)(r + 0x230) |= 0x100;
                    }
                    *(u32*)(r + 0x230) &= ~0x2000;
                }
                Ai_Steer(r);
                *(u32*)(r + 0x230) |= 0x80000;
            } else if (!(*(u32*)(r + 0x234) & 0x18000000) || free) {
                *(s32*)(r + 0x1E8) /= 2;
                *(s32*)(r + 0x27C) /= 2;
                *(s32*)(r + 0x2A0) /= 2;
                *(s32*)(r + 0x28C) = *(s32*)(r + 0x29C);
                *(s16*)(r + 0x33A) /= 2;
                *(s32*)(r + 0x2A4) /= 2;
                *(s32*)(r + 0x268) /= 2;
                if (*(u8**)(r + 0x358) != NULL) {
                    *(s32*)(*(u8**)(r + 0x358) + 0x1E8) /= 2;
                }
            }
        } else {
            Racer_Steer(r);
        }
    }
}
