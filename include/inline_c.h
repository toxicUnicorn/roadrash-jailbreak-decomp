#ifndef INLINE_C_H
#define INLINE_C_H

#ifdef PC_PORT
#include "gte_pc.h" // port/include: the same macros in C via the PsyCross GTE / port/include: ті самі макроси на C через GTE з PsyCross
#else

// GTE macros with the same names and arguments as in PsyQ inline_c.h: inline assembly,
// GTE commands are written as .word words (as in PsyQ, with two nops before the command)
// Макроси GTE з тими самими назвами й аргументами, що в inline_c.h з PsyQ: асемблерні вставки,
// команди GTE записано словами .word (як у PsyQ, з двома nop перед командою)

#define gte_ldv0(r0) \
    __asm__ volatile("lwc2\t$0, 0(%0)\n\tlwc2\t$1, 4(%0)" : : "r"(r0))

#define gte_rtps() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A180001")

#define gte_stsxy(r0) __asm__ volatile("swc2\t$14, 0(%0)" : : "r"(r0) : "memory")

#define gte_ldv3(r0, r1, r2)                                                                  \
    __asm__ volatile("lwc2\t$0, 0(%0)\n\tlwc2\t$1, 4(%0)\n\tlwc2\t$2, 0(%1)\n\tlwc2\t$3, 4(%1)\n\t" \
                     "lwc2\t$4, 0(%2)\n\tlwc2\t$5, 4(%2)"                                     \
                     :                                                                        \
                     : "r"(r0), "r"(r1), "r"(r2))

#define gte_rtpt() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A280030")

#define gte_stsxy3(r0, r1, r2)                                                      \
    __asm__ volatile("swc2\t$12, 0(%0)\n\tswc2\t$13, 0(%1)\n\tswc2\t$14, 0(%2)" \
                     :                                                              \
                     : "r"(r0), "r"(r1), "r"(r2)                                    \
                     : "memory")

#define gte_avsz4() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B68002E")

#define gte_stotz(r0) __asm__ volatile("swc2\t$7, 0(%0)" : : "r"(r0) : "memory")

// Zeroes the GTE translation vector (TRX, TRY, TRZ); ctc2 is written as .word words
// Обнуляє вектор зсуву GTE (TRX, TRY, TRZ); ctc2 записано словами .word
#define gte_SetTransZero()                                                        \
    __asm__ volatile("subu\t$12, $12, $12\n\tnop\n\t.word\t0x48CC2800\n\t" \
                     ".word\t0x48CC3000\n\t.word\t0x48CC3800"                    \
                     :                                                            \
                     :                                                            \
                     : "$12")

// Cross product (OP): first vector — into the rotation matrix diagonal, second — into IR1..IR3; SV — s16 vectors
// Векторний добуток (OP): перший вектор — у діагональ матриці обертання, другий — в IR1..IR3; SV — вектори s16
#define gte_ldopv1SV(r0)                                                                     \
    __asm__ volatile("lh\t$12, 0(%0)\n\tlh\t$13, 2(%0)\n\t.word\t0x48CC0000\n\tlh\t$14, 4(%0)\n\t" \
                     ".word\t0x48CD1000\n\t.word\t0x48CE2000"                                 \
                     :                                                                       \
                     : "r"(r0)                                                               \
                     : "$12", "$13", "$14")

#define gte_ldopv2SV(r0)                                                                 \
    __asm__ volatile("lh\t$12, 0(%0)\n\tlh\t$13, 2(%0)\n\tlh\t$14, 4(%0)\n\t"               \
                     ".word\t0x488C4800\n\t.word\t0x488D5000\n\t.word\t0x488E5800"         \
                     :                                                                   \
                     : "r"(r0)                                                           \
                     : "$12", "$13", "$14")

#define gte_op12() __asm__ volatile("nop\n\tnop\n\t.word\t0x4B78000C")

#define gte_stsv(r0)                                                                     \
    __asm__ volatile(".word\t0x480C4800\n\t.word\t0x480D5000\n\t.word\t0x480E5800\n\t"     \
                     "sh\t$12, 0(%0)\n\tsh\t$13, 2(%0)\n\tsh\t$14, 4(%0)"                 \
                     :                                                                   \
                     : "r"(r0)                                                           \
                     : "$12", "$13", "$14", "memory")

// GTE rotation matrix (control registers 0..4) from a MATRIX in memory
// Матриця обертання GTE (керівні регістри 0..4) з MATRIX у пам'яті
#define gte_SetRotMatrix(r0)                                                                     \
    __asm__ volatile("lw\t$12, 0(%0)\n\tlw\t$13, 4(%0)\n\t.word\t0x48CC0000\n\t.word\t0x48CD0800\n\t" \
                     "lw\t$12, 8(%0)\n\tlw\t$13, 12(%0)\n\tlw\t$14, 16(%0)\n\t.word\t0x48CC1000\n\t"   \
                     ".word\t0x48CD1800\n\t.word\t0x48CE2000"                                      \
                     :                                                                            \
                     : "r"(r0)                                                                    \
                     : "$12", "$13", "$14")

// GTE translation vector (control registers 5..7) from three s32
// Вектор зсуву GTE (керівні регістри 5..7) з трьох s32
#define gte_SetTransVector(r0)                                                                 \
    __asm__ volatile("lw\t$12, 0(%0)\n\tlw\t$13, 4(%0)\n\tlw\t$14, 8(%0)\n\t"                    \
                     ".word\t0x48CC2800\n\t.word\t0x48CD3000\n\t.word\t0x48CE3800"              \
                     :                                                                         \
                     : "r"(r0)                                                                 \
                     : "$12", "$13", "$14")

// GTE translation vector from the matrix field t (offset 0x14)
// Вектор зсуву GTE з поля t матриці (зміщення 0x14)
#define gte_SetTransMatrix(r0)                                                                 \
    __asm__ volatile("lw\t$12, 20(%0)\n\tlw\t$13, 24(%0)\n\t.word\t0x48CC2800\n\tlw\t$14, 28(%0)\n\t" \
                     ".word\t0x48CD3000\n\t.word\t0x48CE3800"                                   \
                     :                                                                         \
                     : "r"(r0)                                                                 \
                     : "$12", "$13", "$14")

// Rotate V0 with translation (MVMVA sf=1, mx=0, v=V0, cv=TR)
// Поворот V0 зі зсувом (MVMVA sf=1, mx=0, v=V0, cv=TR)
#define gte_rtv0tr() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A480012")

// Rotate vector V0 by the rotation matrix without translation (MVMVA sf=1, mx=0, v=V0, cv=none)
// Поворот вектора V0 матрицею обертання без зсуву (MVMVA sf=1, mx=0, v=V0, cv=немає)
#define gte_rtv0() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A486012")

// MVMVA result (MAC1..MAC3) as three s32
// Результат MVMVA (MAC1..MAC3) як три s32
#define gte_stlvnl(r0) \
    __asm__ volatile("swc2\t$25, 0(%0)\n\tswc2\t$26, 4(%0)\n\tswc2\t$27, 8(%0)" : : "r"(r0) : "memory")

// Matrix column (s16 with stride 6) to IR1..IR3 and back
// Стовпець матриці (s16 з кроком 6) в IR1..IR3 і назад
#define gte_ldclmv(r0)                                                                            \
    __asm__ volatile("lhu\t$12, 0(%0)\n\tlhu\t$13, 6(%0)\n\tlhu\t$14, 12(%0)\n\t"                    \
                     ".word\t0x488C4800\n\t.word\t0x488D5000\n\t.word\t0x488E5800"                  \
                     :                                                                            \
                     : "r"(r0)                                                                    \
                     : "$12", "$13", "$14")

// IR1..IR3 × rotation matrix (MVMVA sf=1, mx=0, v=IR, cv=none)
// IR1..IR3 × матриця обертання (MVMVA sf=1, mx=0, v=IR, cv=немає)
#define gte_rtir() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A49E012")

#define gte_stclmv(r0)                                                                         \
    __asm__ volatile(".word\t0x480C4800\n\t.word\t0x480D5000\n\t.word\t0x480E5800\n\t"          \
                     "sh\t$12, 0(%0)\n\tsh\t$13, 6(%0)\n\tsh\t$14, 12(%0)"                       \
                     :                                                                         \
                     : "r"(r0)                                                                 \
                     : "$12", "$13", "$14", "memory")

// r3 = r1 × r2 (3×3 only), like MulMatrix0 in PsyQ; r2 and r3 are computed per column
// r3 = r1 × r2 (лише 3×3), як MulMatrix0 у PsyQ; r2 і r3 обчислюються для кожного стовпця
#define gte_MulMatrix0(r1, r2, r3)            \
    {                                         \
        gte_SetRotMatrix(r1);                 \
        gte_ldclmv(r2);                       \
        gte_rtir();                           \
        gte_stclmv(r3);                       \
        gte_ldclmv((u8*)(r2) + 2);            \
        gte_rtir();                           \
        gte_stclmv((u8*)(r3) + 2);            \
        gte_ldclmv((u8*)(r2) + 4);            \
        gte_rtir();                           \
        gte_stclmv((u8*)(r3) + 4);            \
    }

// Copy of the rotation part of a MATRIX (0x14 bytes) by words via $8/$9
// Копія частини обертання MATRIX (0x14 байти) словами через $8/$9
#define gte_CopyRot(dst, src)                                                                    \
    __asm__ volatile("lw\t$8, 0(%1)\n\tlw\t$9, 4(%1)\n\tsw\t$8, 0(%0)\n\tlw\t$8, 8(%1)\n\t"            \
                     "sw\t$9, 4(%0)\n\tsw\t$8, 8(%0)\n\tlw\t$8, 12(%1)\n\tlw\t$9, 16(%1)\n\t"           \
                     "sw\t$8, 12(%0)\n\tsw\t$9, 16(%0)"                                               \
                     :                                                                          \
                     : "r"(dst), "r"(src)                                                       \
                     : "$8", "$9")

// Copy of a MATRIX (0x20 bytes) by words via $8/$9 — inline assembly, as in the original; the source operand comes
// first (this is how the original allocates registers)
// Копія MATRIX (0x20 байтів) словами через $8/$9 — асемблерна вставка, як в оригіналі; операнд джерела йде першим (так
// розподіляє регістри оригінал)
#define gte_CopyMatrix(dst, src)                                                                \
    __asm__ volatile("lw\t$8, 0(%0)\n\tlw\t$9, 4(%0)\n\tsw\t$8, 0(%1)\n\tlw\t$8, 8(%0)\n\t"            \
                     "sw\t$9, 4(%1)\n\tsw\t$8, 8(%1)\n\tlw\t$8, 12(%0)\n\tlw\t$9, 16(%0)\n\t"           \
                     "sw\t$8, 12(%1)\n\tlw\t$8, 20(%0)\n\tsw\t$9, 16(%1)\n\tsw\t$8, 20(%1)\n\t"         \
                     "lw\t$8, 24(%0)\n\tlw\t$9, 28(%0)\n\tsw\t$8, 24(%1)\n\tsw\t$9, 28(%1)"             \
                     :                                                                          \
                     : "r"(src), "r"(dst)                                                       \
                     : "$8", "$9")

// GTE error flags (control register 31)
// Прапорці помилок GTE (керівний регістр 31)
#define gte_stflg(r0) __asm__ volatile(".word\t0x484CF800\n\tnop\n\tsw\t$12, 0(%0)" : : "r"(r0) : "$12", "memory")

// Count leading zeros: write to LZCS (GTE data register 30) with two nops for the computation, read LZCR (31)
// Підрахунок провідних нулів: запис у LZCS (регістр даних GTE 30) з двома nop на обчислення, читання LZCR (31)
#define gte_ldlzc(r0) __asm__ volatile("mtc2\t%0, $30\n\tnop\n\tnop" : : "r"(r0))

#define gte_stlzc(r0) __asm__ volatile("swc2\t$31, 0(%0)" : : "r"(r0) : "memory")

// GTE translation vector (control registers 5..7) from three values in registers
// Вектор зсуву GTE (керівні регістри 5..7) з трьох значень у регістрах
#define gte_ldtr(r0, r1, r2) \
    __asm__ volatile("ctc2\t%0, $5\n\tctc2\t%1, $6\n\tctc2\t%2, $7" : : "r"(r0), "r"(r1), "r"(r2))

// RTPS with fields 0x18000 in the command code (0x0198001; the plain gte_rtps is 0x0180001) and a nop for the result
// RTPS з полями 0x18000 у коді команди (0x0198001; звичайна gte_rtps — 0x0180001) і nop на результат
#define gte_rtps_b() __asm__ volatile("nop\n\tnop\n\t.word\t0x4A198001\n\tnop")

// Bare RTPS without the two nops in front (the caller places another instruction there)
// Гола RTPS без двох nop попереду (на їхнє місце код ставить іншу інструкцію)
#define gte_rtps_bare() __asm__ volatile(".word\t0x4A180001")

// MAC1..MAC3 one at a time
// MAC1..MAC3 по одному
#define gte_stlvnl0(r0) __asm__ volatile("swc2\t$25, 0(%0)" : : "r"(r0) : "memory")
#define gte_stlvnl1(r0) __asm__ volatile("swc2\t$26, 0(%0)" : : "r"(r0) : "memory")
#define gte_stlvnl2(r0) __asm__ volatile("swc2\t$27, 0(%0)" : : "r"(r0) : "memory")

// Vector normalization with the table D_8005B560 (RsqrtTbl_Init), the game's own versions of VectorNormal and
// VectorNormalS. The asm changes t0..t3 and, as the saved $ra of the functions without calls shows, lists $31 too
// Нормування векторів за таблицею D_8005B560 (RsqrtTbl_Init) - власні версії VectorNormal і VectorNormalS. Вставки
// змінюють t0..t3, а ще, як видно зі збереженого $ra у функціях без викликів, у їхньому списку є $31
extern u16* P32 D_8005B560;

// IR1..IR3 from three s32
// IR1..IR3 з трьох s32
#define gte_ldopv2(r0)                                                             \
    __asm__ volatile("lw\t$12, 0(%0)\n\tlw\t$13, 4(%0)\n\tlw\t$14, 8(%0)\n\t"      \
                     ".word\t0x488C4800\n\t.word\t0x488D5000\n\t.word\t0x488E5800" \
                     :                                                             \
                     : "r"(r0)                                                     \
                     : "$12", "$13", "$14")

// 1/sqrt(s): out = the factor in 4.12, s gets the table value before the final shift
// 1/sqrt(s): out - множник у 4.12, у s лишається табличне значення до останнього зсуву
#define gte_InvSqrt(out, s)                                                                                                                        \
    __asm__ volatile("mtc2\t%1, $30\n\taddiu\t$8, $0, -2\n\taddiu\t$9, $0, 0x16\n\tmfc2\t$10, $31\n\tlw\t$11, D_8005B560\n\tand\t$10, $10, $8\n\t" \
                     "sub\t$10, $9, $10\n\tbgtz\t$10, 1f\n\taddiu\t$10, $0, 0\n1:\n\t"                                                             \
                     "srav\t%1, %1, $10\n\tsra\t$10, $10, 1\n\tsll\t%1, %1, 1\n\tadd\t$11, $11, %1\n\t"                                            \
                     "lhu\t%1, 0($11)\n\tnop\n\tandi\t$9, %1, 0x1F\n\tsra\t%1, %1, 5\n\t"                                                          \
                     "sllv\t%1, %1, $9\n\tsrav\t%0, %1, $10"                                                                                       \
                     : "=r"(out), "=r"(s)                                                                                                          \
                     : "1"(s)                                                                                                                      \
                     : "$8", "$9", "$10", "$11", "$31")

// Normalizes the s16 (4.12) vector at address v in place (GTE sqr); sq gets the squared length
// Нормує вектор s16 (4.12) за адресою v на місці (sqr GTE); у sq лишається квадрат довжини
#define gte_NormalS(v, sq)                                                                                                                             \
    {                                                                                                                                                  \
        gte_ldopv2SV(v);                                                                                                                               \
        __asm__ volatile("nop\n\tnop\n\t.word\t0x4AA00428\n\tmfc2\t$8, $25\n\tmfc2\t$9, $26\n\t"                                                       \
                         "mfc2\t$10, $27\n\tadd\t$8, $8, $9\n\tadd\t%0, $8, $10"                                                                       \
                         : "=r"(sq)                                                                                                                    \
                         :                                                                                                                             \
                         : "$8", "$9", "$10");                                                                                                         \
        __asm__ volatile("mtc2\t%1, $30\n\taddiu\t$8, $0, -2\n\taddiu\t$9, $0, 0x16\n\tmfc2\t$10, $31\n\tlw\t$11, D_8005B560\n\tand\t$10, $10, $8\n\t" \
                         "sub\t$10, $9, $10\n\tbgtz\t$10, 1f\n\taddiu\t$10, $0, 0\n1:\n\t"                                                             \
                         "srav\t$8, %1, $10\n\tsra\t$10, $10, 1\n\tsll\t$8, $8, 1\n\tadd\t$11, $11, $8\n\t"                                            \
                         "lhu\t$8, 0($11)\n\tnop\n\tandi\t$9, $8, 0x1F\n\tsra\t$8, $8, 5\n\tsllv\t$8, $8, $9\n\t"                                      \
                         "srav\t$8, $8, $10\n\tmult\t$12, $8\n\tmflo\t$9\n\tnop\n\tnop\n\tmult\t$13, $8\n\t"                                           \
                         "mflo\t$10\n\tnop\n\tnop\n\tmult\t$14, $8\n\tsra\t$8, $9, 12\n\tsh\t$8, 0(%0)\n\t"                                            \
                         "sra\t$8, $10, 12\n\tsh\t$8, 2(%0)\n\tmflo\t$11\n\tsra\t$8, $11, 12\n\tsh\t$8, 4(%0)"                                         \
                         :                                                                                                                             \
                         : "r"(v), "r"(sq)                                                                                                             \
                         : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$31", "memory");                                                            \
    }

// The same for an s32 (4.12) vector
// Те саме для вектора s32 (4.12)
#define gte_Normal(v, sq)                                                                                                                              \
    {                                                                                                                                                  \
        gte_ldopv2(v);                                                                                                                                 \
        __asm__ volatile("nop\n\tnop\n\t.word\t0x4AA00428\n\tmfc2\t$8, $25\n\tmfc2\t$9, $26\n\t"                                                       \
                         "mfc2\t$10, $27\n\tadd\t$8, $8, $9\n\tadd\t%0, $8, $10"                                                                       \
                         : "=r"(sq)                                                                                                                    \
                         :                                                                                                                             \
                         : "$8", "$9", "$10");                                                                                                         \
        __asm__ volatile("mtc2\t%1, $30\n\taddiu\t$8, $0, -2\n\taddiu\t$9, $0, 0x16\n\tmfc2\t$10, $31\n\tlw\t$11, D_8005B560\n\tand\t$10, $10, $8\n\t" \
                         "sub\t$10, $9, $10\n\tbgtz\t$10, 1f\n\taddiu\t$10, $0, 0\n1:\n\t"                                                             \
                         "srav\t$8, %1, $10\n\tsra\t$10, $10, 1\n\tsll\t$8, $8, 1\n\tadd\t$11, $11, $8\n\t"                                            \
                         "lhu\t$8, 0($11)\n\tnop\n\tandi\t$9, $8, 0x1F\n\tsra\t$8, $8, 5\n\tsllv\t$8, $8, $9\n\t"                                      \
                         "srav\t$8, $8, $10\n\tmult\t$12, $8\n\tmflo\t$9\n\tnop\n\tnop\n\tmult\t$13, $8\n\t"                                           \
                         "mflo\t$10\n\tnop\n\tnop\n\tmult\t$14, $8\n\tsra\t$8, $9, 12\n\tsw\t$8, 0(%0)\n\t"                                            \
                         "sra\t$8, $10, 12\n\tsw\t$8, 4(%0)\n\tmflo\t$11\n\tsra\t$8, $11, 12\n\tsw\t$8, 8(%0)"                                         \
                         :                                                                                                                             \
                         : "r"(v), "r"(sq)                                                                                                             \
                         : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$31", "memory");                                                            \
    }

#endif // PC_PORT

#endif
