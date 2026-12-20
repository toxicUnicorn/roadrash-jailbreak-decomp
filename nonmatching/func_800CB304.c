// 9 differences, only registers: the original reads the copy of 0xB8..0xC0 into 0x1D4 in the order BC, B8, C0 (v1, v0,
// a0), and byte 0x229 into a0; here C0 goes first. Trying operator orders and a struct copy did not help. Also
// (2026-10-30): u32 fl for word 0x228 (before or after b), b first in the declarations (9), u8 b (57), r[0x229] in the
// condition (96)
// Movement step of the racers of list gRacerList[2] over dt: position 0xB8 — free flight (0x228 bits 29/30) or
// func_800CAA44 on the ground, then Obj_BoxVerts, angle Fix_Atan2 into 0x124 with cos/sin in 0x128/0x12C and visibility
// 0x140
// 9 розбіжностей, лише регістри: копію 0xB8..0xC0 у 0x1D4 оригінал читає в порядку BC, B8, C0 (v1, v0, a0), а байт
// 0x229 — у a0; тут C0 іде першим. Перебір порядку операторів і копія структурою не допомогли.
// Також (2026-10-30): u32 fl для слова 0x228 (до чи після b), b першою в оголошеннях (9), u8 b (57), r[0x229] в умові
// (96)
// Крок руху гонщиків списку gRacerList[2] за dt: позиція 0xB8 — вільний політ (0x228 біти 29/30) чи func_800CAA44 на
// землі, далі Obj_BoxVerts, кут Fix_Atan2 у 0x124 з cos/sin у 0x128/0x12C і видимість 0x140
void Obj_BoxVerts(u8* r);

void Kind2_StepAll(s32 dt) {
    RacerList* l = &gRacerList[2];
    s32 n = *l->lastIndex;
    u8* r = (u8*)l->first;
    s32 k;
    s32 d;
    s32 ang;
    s32 b;

    for (; n >= 0; n--) {
        if (*(u16*)(r + 0xAC) != 0) {
            if (*(s16*)(r + 0x140) != 0) {
                *(s32*)(r + 0x1D4) = *(s32*)(r + 0xB8);
                *(s32*)(r + 0x1D8) = *(s32*)(r + 0xBC);
                *(s32*)(r + 0x1DC) = *(s32*)(r + 0xC0);
                b = r[0x229];
                if (*(u32*)(r + 0x228) & 0x20000000) {
                    if (*(u32*)(r + 0x228) & 0x40000000) {
                        Vec3_AddScaled((s32*)(r + 0xB8), (s32*)(r + 0x1C8), dt, (s32*)(r + 0xB8));
                        Obj_StepRoute((Unk36614*)r);
                        Model_SnapToGround(r);
                    } else {
                        Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x1C2), Fix_Mul64(dt, *(s32*)(r + 0x1E0)), (s32*)(r + 0xB8));
                        k = *(s32*)(r + 0x1FC);
                        if (k > 0) {
                            d = k - 0x1999;
                            *(s32*)(r + 0x1FC) = d;
                            if (d < 0) {
                                *(s32*)(r + 0x1FC) = 0;
                            } else {
                                k = 0x1999;
                            }
                            Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x20A), k, (s32*)(r + 0xB8));
                        }
                        if (Obj_StepRoute((Unk36614*)r)) {
                            Model_SnapToGround(r);
                            *(u32*)(r + 0x238) |= 1;
                        }
                    }
                } else if (b == 0) {
                    func_800CAA44(r, dt);
                }
                Obj_BoxVerts(r);
                ang = Fix_Atan2(*(s16*)(r + 0x1BC) << 4, *(s16*)(r + 0x1C0) << 4);
                *(s32*)(r + 0x124) = ang;
                *(s32*)(r + 0x128) = Trig_CosInl(ang);
                *(s32*)(r + 0x12C) = Trig_SinInl(*(s32*)(r + 0x124));
            }
            *(s16*)(r + 0x140) = Obj_CheckVisible(r + 0xAC);
        }
        r += l->stride;
    }
}
