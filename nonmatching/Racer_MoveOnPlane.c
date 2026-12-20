// Racer_MoveOnPlane (G): 50 structural differences (2026-10-29, from Ghidra). Two inlined roots — asm macros below
// (gte_InvSqrt, gte_NormalS — copies of the VectorNormal(S) body with table gRsqrtTbl, with labels and add/sub).
// Remaining: busy is on the stack in the original (0x54), ours is in s8 (hence a different s-register allocation), k =
// 0 after the first collision check — ours is in every branch, h/u at the end of the block of racer 0x358.
// Racer_MoveOnPlane (G): 50 структурних розбіжностей (2026-10-29, з Ghidra). Два вбудовані корені — asm-макроси нижче
// (gte_InvSqrt, gte_NormalS — копії тіла VectorNormal(S) з таблицею gRsqrtTbl, з мітками й add/sub). Лишилось: busy в
// оригіналі у стеку (0x54), у нас — у s8 (через це інший розподіл s-регістрів), k = 0 після першої перевірки зіткнення
// — у нас у кожній гілці, h/u у кінці блоку гонщика 0x358.
extern u16* gRsqrtTbl;
s32 Racer_CheckTakeoff(u8* r, s16* v, s32 d);

// 1/√x in 4.12 via table gRsqrtTbl (as in VectorNormal): x in s, result in out (registers t0..t3 are clobbered)
// 1/√x у 4.12 за таблицею gRsqrtTbl (як у VectorNormal): x — у s, результат — у out (регістри t0..t3 зайняті)
#define gte_InvSqrt(out, s)                                                                     \
    __asm__ volatile("mtc2\t%1, $30\n\taddiu\t$8, $0, -2\n\taddiu\t$9, $0, 0x16\n\tmfc2\t$10, $31\n\t" \
                     "lui\t$11, %%hi(gRsqrtTbl)\n\tlw\t$11, %%lo(gRsqrtTbl)($11)\n\tand\t$10, $10, $8\n\t" \
                     "sub\t$10, $9, $10\n\tbgtz\t$10, 1f\n\tnop\n\taddiu\t$10, $0, 0\n1:\n\t"           \
                     "srav\t%1, %1, $10\n\tsra\t$10, $10, 1\n\tsll\t%1, %1, 1\n\tadd\t$11, $11, %1\n\t"  \
                     "lhu\t%1, 0($11)\n\tnop\n\tandi\t$9, %1, 0x1F\n\tsra\t%1, %1, 5\n\t"              \
                     "sllv\t%1, %1, $9\n\tsrav\t%0, %1, $10"                                            \
                     : "=r"(out), "=r"(s)                                                               \
                     : "1"(s)                                                                           \
                     : "$8", "$9", "$10", "$11")

// Normalizes the s16 (4.12) vector at address v in place (like VectorNormalS: GTE sqr, table gRsqrtTbl)
// Нормує вектор s16 (4.12) за адресою v на місці (як VectorNormalS: GTE sqr, таблиця gRsqrtTbl)
#define gte_NormalS(v)                                                                                        \
    __asm__ volatile("lh\t$12, 0(%0)\n\tlh\t$13, 2(%0)\n\tlh\t$14, 4(%0)\n\tmtc2\t$12, $9\n\tmtc2\t$13, $10\n\t" \
                     "mtc2\t$14, $11\n\tnop\n\tnop\n\t.word\t0x4AA00428\n\tmfc2\t$8, $25\n\tmfc2\t$9, $26\n\t"     \
                     "mfc2\t$10, $27\n\tadd\t$8, $8, $9\n\tadd\t$4, $8, $10\n\tmtc2\t$4, $30\n\t"                 \
                     "addiu\t$8, $0, -2\n\taddiu\t$9, $0, 0x16\n\tmfc2\t$10, $31\n\t"                             \
                     "lui\t$11, %%hi(gRsqrtTbl)\n\tlw\t$11, %%lo(gRsqrtTbl)($11)\n\tand\t$10, $10, $8\n\t"      \
                     "sub\t$10, $9, $10\n\tbgtz\t$10, 1f\n\tnop\n\taddiu\t$10, $0, 0\n1:\n\t"                     \
                     "srav\t$8, $4, $10\n\tsra\t$10, $10, 1\n\tsll\t$8, $8, 1\n\tadd\t$11, $11, $8\n\t"           \
                     "lhu\t$8, 0($11)\n\tnop\n\tandi\t$9, $8, 0x1F\n\tsra\t$8, $8, 5\n\tsllv\t$8, $8, $9\n\t"     \
                     "srav\t$8, $8, $10\n\tmult\t$12, $8\n\tmflo\t$9\n\tnop\n\tnop\n\tmult\t$13, $8\n\t"          \
                     "mflo\t$10\n\tnop\n\tnop\n\tmult\t$14, $8\n\tsra\t$8, $9, 12\n\tsh\t$8, 0(%0)\n\t"           \
                     "sra\t$8, $10, 12\n\tsh\t$8, 2(%0)\n\tmflo\t$11\n\tsra\t$8, $11, 12\n\tsh\t$8, 4(%0)"       \
                     :                                                                                       \
                     : "r"(v)                                                                                \
                     : "$4", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "memory")

// Movement of racer r along the plane (0x10C — normal, 0xF4 — point): without flags 0x600 in 0x238 checks collision
// with wall 0x112 and plane 0x10C (Racer_CheckTakeoff, or Racer_CheckSteepWall on the back side), then puts point 0x310 at the
// intersection with the bisector of the normals, direction 0x210 is the normalized vector from 0x1F8 to it, and shifts
// 0x1F8 by 0x134 along it. Next to racer 0x358 (if 0x440) it pulls it up the same way and builds the side axis with a
// cross product; the basis 0x204/0x20A is orthogonalized by GTE OP. Then flags 0x4000000 (lean angle 0x2C4 by 0x33C)
// and converting the position 0xB8 = 0x1F8 + 0x31C, or Obj_StepRouteFork / Vec3S_Combine / Racer_ResetMotion depending on
// flags 0x400000, 0x40000, 0x600
// Рух гонщика r уздовж площини (0x10C — нормаль, 0xF4 — точка): без прапорців 0x600 у 0x238 перевіряє зіткнення зі
// стіною 0x112 і площиною 0x10C (Racer_CheckTakeoff, або Racer_CheckSteepWall на зворотному боці), потім ставить точку 0x310 на
// перетині з бісектрисою нормалей, напрям 0x210 — нормований вектор від 0x1F8 до неї, і зсуває 0x1F8 на 0x134 уздовж
// нього. Поряд із гонщиком 0x358 (якщо 0x440) так само підтягує його й будує бічну вісь векторним добутком; базис
// 0x204/0x20A ортогоналізує GTE OP. Далі прапорці 0x4000000 (кут нахилу 0x2C4 за 0x33C) і переведення позиції 0xB8 =
// 0x1F8 + 0x31C або Obj_StepRouteFork / Vec3S_Combine / Racer_ResetMotion за прапорцями 0x400000, 0x40000, 0x600
void Racer_MoveOnPlane(u8* r) {
    s32 d[3];
    s32 c[3];
    s32 n[3];
    s16 h[3];
    s32 lz;
    s32 busy;
    s32 k;
    s32 ok;
    s32 hit;
    s32 free;
    s32 side;
    s32 dot;
    s32 a;
    s32 b;
    s32 z;
    s32 s;
    s32 x;
    s32 y;
    u8* o;
    s16* u;
    u32 f;

    k = *(s32*)(r + 0x104);
    busy = (*(u32*)(r + 0x238) & 0x600) != 0;
    *(u32*)(r + 0x234) &= ~0x400000;
    if (!(*(u32*)(r + 0x238) & 0x600)) {
        free = !(*(u32*)(r + 0x238) & 0x80000F);
        side = *(u32*)(r + 0x184) & 1;
        if ((*(u32*)(r + 0x184) & 0x40) && free) {
            if (side != 0 && k < 0) {
                hit = Racer_CheckSteepWall(r, (s16*)(r + 0x112));
            } else {
                hit = Racer_CheckTakeoff(r, (s16*)(r + 0x112), *(s32*)(r + 0x104));
            }
        } else {
            hit = 0;
        }
        k = 0;
        if (hit == 0) {
            d[0] = *(s32*)(r + 0x118) - *(s32*)(r + 0xF4);
            d[1] = *(s32*)(r + 0x11C) - *(s32*)(r + 0xF8);
            d[2] = *(s32*)(r + 0x120) - *(s32*)(r + 0xFC);
            k = Fix_MulInl(d[0], *(s16*)(r + 0x10C) << 4) + Fix_MulInl(d[1], *(s16*)(r + 0x10E) << 4) +
                Fix_MulInl(d[2], *(s16*)(r + 0x110) << 4);
            if ((*(u32*)(r + 0x234) & 0x2000000) && free) {
                if (side != 0 && k < 0) {
                    hit = Racer_CheckSteepWall(r, (s16*)(r + 0x10C));
                } else {
                    hit = Racer_CheckTakeoff(r, (s16*)(r + 0x10C), k);
                }
            } else {
                hit = 0;
            }
            if (hit == 0) {
                *(s16*)(r + 0x20A) = *(s16*)(r + 0x112);
                *(s16*)(r + 0x20C) = *(s16*)(r + 0x114);
                *(s16*)(r + 0x20E) = *(s16*)(r + 0x116);
                h[0] = (*(s16*)(r + 0x10C) + *(s16*)(r + 0x20A)) / 2;
                h[1] = (*(s16*)(r + 0x10E) + *(s16*)(r + 0x20C)) / 2;
                h[2] = (*(s16*)(r + 0x110) + *(s16*)(r + 0x20E)) / 2;
                dot = Vec3_DotS(h, (s16*)(r + 0x10C));
                k = FIX_DIV_SIGNED(k, dot);
                Vec_AddScaledInl(h, k, (s32*)(r + 0xF4), (s32*)(r + 0x310));
                n[0] = *(s32*)(r + 0x310) - *(s32*)(r + 0x1F8);
                n[1] = *(s32*)(r + 0x314) - *(s32*)(r + 0x1FC);
                n[2] = *(s32*)(r + 0x318) - *(s32*)(r + 0x200);
                x = n[0];
                y = n[1];
                z = n[2];
                lz = ABS(x);
                a = ABS(y);
                if (lz <= a) {
                    lz = a;
                }
                a = ABS(z);
                if (a < lz) {
                    a = lz;
                }
                lz = a;
                if (lz != 0) {
                    gte_ldlzc(lz);
                    gte_stlzc(&lz);
                    lz = 31 - lz;
                } else {
                    lz = 0;
                }
                if (lz > 20) {
                    lz -= 20;
                    x >>= lz;
                    y >>= lz;
                    z >>= lz;
                } else {
                    lz = 20 - lz;
                    x <<= lz;
                    y <<= lz;
                    z <<= lz;
                }
                s = Fix_MulInl(x, x) + Fix_MulInl(y, y) + Fix_MulInl(z, z);
                if (s > 0) {
                    gte_InvSqrt(a, s);
                    n[0] = Fix_MulInl(x, a);
                    n[1] = Fix_MulInl(y, a);
                    n[2] = Fix_MulInl(z, a);
                }
                *(s16*)(r + 0x210) = n[0] >> 4;
                *(s16*)(r + 0x212) = n[1] >> 4;
                *(s16*)(r + 0x214) = n[2] >> 4;
                Vec_AddScaledInl((s16*)(r + 0x210), *(s32*)(r + 0x134), (s32*)(r + 0x1F8), (s32*)(r + 0x1F8));
                o = *(u8**)(r + 0x358);
                u = h;
                if (o != NULL && *(s32*)(r + 0x440) != 0) {
                    h[0] = (*(s16*)(o + 0x32E) + *(s16*)(r + 0x20A)) / 2;
                    h[1] = (*(s16*)(o + 0x330) + *(s16*)(r + 0x20C)) / 2;
                    h[2] = (*(s16*)(o + 0x332) + *(s16*)(r + 0x20E)) / 2;
                    dot = Vec3_DotS(h, (s16*)(o + 0x32E));
                    n[0] = x = *(s32*)(o + 0xB8) - *(s32*)(o + 0x310);
                    n[1] = y = *(s32*)(o + 0xBC) - *(s32*)(o + 0x314);
                    n[2] = z = *(s32*)(o + 0xC0) - *(s32*)(o + 0x318);
                    ok = Fix_MulInl(x, *(s16*)(o + 0x32E) << 4) + Fix_MulInl(y, *(s16*)(o + 0x330) << 4) +
                        Fix_MulInl(z, *(s16*)(o + 0x332) << 4);
                    ok = FIX_DIV_SIGNED(ok, dot);
                    Vec3_AddScaledS((s32*)(o + 0xB8), h, -ok, (s32*)(o + 0xB8));
                    n[0] = x = *(s32*)(o + 0xB8) - *(s32*)(r + 0x1F8);
                    n[1] = y = *(s32*)(o + 0xBC) - *(s32*)(r + 0x1FC);
                    n[2] = z = *(s32*)(o + 0xC0) - *(s32*)(r + 0x200);
                    a = *(s16*)(r + 0x212) << 4;
                    b = *(s16*)(r + 0x210) << 4;
                    s = *(s16*)(r + 0x214) << 4;
                    c[0] = Fix_Mul64(a, z) - Fix_Mul64(s, y);
                    c[1] = Fix_Mul64(s, x) - Fix_Mul64(b, z);
                    c[2] = Fix_Mul64(b, y) - Fix_Mul64(a, x);
                    Vec3_NormalizeFix(c);
                    u = (s16*)(r + 0x20A);
                    if (c[1] > 0x2670) {
                        *(s16*)(r + 0x20A) = c[0] >> 4;
                        *(s16*)(r + 0x20C) = c[1] >> 4;
                        *(s16*)(r + 0x20E) = c[2] >> 4;
                        gte_ldopv1SV(r + 0x20A);
                        gte_ldopv2SV(r + 0x210);
                        gte_op12();
                        gte_stsv(r + 0x204);
                        u = NULL;
                    }
                }
                if (u != NULL) {
                    gte_ldopv1SV(u);
                    gte_ldopv2SV(r + 0x210);
                    gte_op12();
                    gte_stsv(r + 0x204);
                    gte_NormalS(r + 0x204);
                    gte_ldopv1SV(r + 0x210);
                    gte_ldopv2SV(r + 0x204);
                    gte_op12();
                    gte_stsv(r + 0x20A);
                }
            }
            k = 0;
        }
    }
    if (*(u32*)(r + 0x234) & 0x4000000) {
        f = *(u32*)(r + 0x238);
        if (f & 0x400) {
            if (*(u8**)(r + 0x33C) != NULL) {
                if ((*(s16*)(*(u8**)(r + 0x33C) + 0x32) ^ *(s32*)(r + 0x16C)) >= 0) {
                    f |= 0x20000000;
                } else {
                    f &= ~0x20000000;
                }
                *(u32*)(r + 0x238) = f;
            }
            if (*(u32*)(r + 0x238) & 0x20000000) {
                *(s32*)(r + 0x2C4) = 0x1999;
            } else {
                *(s32*)(r + 0x2C4) = 0;
            }
        }
        *(u8**)(r + 0x33C) = NULL;
        *(u32*)(r + 0x234) &= ~0x4000000;
    }
    if (busy) {
        if (k < *(s32*)(r + 0x300)) {
            k = *(s32*)(r + 0x300);
        }
        *(s32*)(r + 0x300) = k;
        f = *(u32*)(r + 0x234) & ~0x800000;
        *(u32*)(r + 0x234) = f;
        if (Vec3_DotS((s16*)(r + 0x20A), (s16*)(r + 0x1C2)) < 0) {
            f |= 0x800000;
        }
    } else if (*(u32*)(r + 0x234) & 0x400000) {
        *(s32*)(r + 0xB8) = *(s32*)(r + 0x1D4);
        *(s32*)(r + 0xBC) = *(s32*)(r + 0x1D8);
        *(s32*)(r + 0xC0) = *(s32*)(r + 0x1DC);
        *(s32*)(r + 0x1F8) = *(s32*)(r + 0xB8) - *(s32*)(r + 0x31C);
        *(s32*)(r + 0x1FC) = *(s32*)(r + 0xBC) - *(s32*)(r + 0x320);
        *(s32*)(r + 0x200) = *(s32*)(r + 0xC0) - *(s32*)(r + 0x324);
        Obj_StepRouteFork((Unk36614*)r, ((*(u32*)(r + 0x230) >> 27) ^ 1) & 1);
        return;
    } else {
        if (*(u32*)(r + 0x234) & 0x40000) {
            Vec3S_Combine(*(u8**)(r + 0x340) + 0x104, *(u8**)(r + 0x340) + 0x110, r + 0x1F8, *(s32*)(r + 0x308),
                          *(s32*)(r + 0x30C));
            *(s32*)(r + 0x1F8) += *(s32*)(*(u8**)(r + 0x340) + 0xC);
            *(s32*)(r + 0x1FC) += *(s32*)(*(u8**)(r + 0x340) + 0x10);
            *(s32*)(r + 0x200) += *(s32*)(*(u8**)(r + 0x340) + 0x14);
        }
        if (*(u32*)(r + 0x238) & 0x600) {
            Racer_ResetMotion(r);
            *(u32*)(r + 0x238) |= 0x8000000;
            *(u32*)(r + 0x234) |= 0x800000;
        } else {
            *(s32*)(r + 0xB8) = *(s32*)(r + 0x1F8) + *(s32*)(r + 0x31C);
            *(s32*)(r + 0xBC) = *(s32*)(r + 0x1FC) + *(s32*)(r + 0x320);
            *(s32*)(r + 0xC0) = *(s32*)(r + 0x200) + *(s32*)(r + 0x324);
        }
        return;
    }
    *(u32*)(r + 0x234) = f;
}
#undef gte_InvSqrt
#undef gte_NormalS
