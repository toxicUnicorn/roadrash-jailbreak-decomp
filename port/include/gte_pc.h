#ifndef GTE_PC_H
#define GTE_PC_H

// PC port: the GTE macros of include/inline_c.h rewritten in C on top of the GTE emulator from PsyCross
// (src/psx/INLINE_C.C). The command codes are the same ones the original emits as .word (their low 25 bits), so
// the behaviour is as on the PS1. Data registers: 0..5 V0..V2, 7 OTZ, 9..11 IR1..IR3, 12..14 SXY0..SXY2, 25..27
// MAC1..MAC3, 30 LZCS, 31 LZCR. Control registers: 0..4 rotation matrix, 5..7 TR, 31 FLAG.
// ПК-порт: макроси GTE з include/inline_c.h, переписані на C поверх емулятора GTE з PsyCross
// (src/psx/INLINE_C.C). Коди команд — ті самі, які оригінал вставляє як .word (їхні молодші 25 бітів), тож
// поведінка така сама, як на PS1. Регістри даних: 0..5 V0..V2, 7 OTZ, 9..11 IR1..IR3, 12..14 SXY0..SXY2, 25..27
// MAC1..MAC3, 30 LZCS, 31 LZCR. Керувальні регістри: 0..4 матриця обертання, 5..7 TR, 31 FLAG.

extern void MTC2(unsigned int value, int reg);
extern void CTC2(unsigned int value, int reg);
extern unsigned int MFC2(int reg);
extern unsigned int CFC2(int reg);
extern int doCOP2(int op);

// Register moves inline: every macro passes a constant register, so the usual case is one load or store instead of
// a call into INLINE_C.C and a switch (several per projected vertex). The registers with side effects (SXY FIFO,
// IRGB/ORGB, LZCS, FLAG) still go to the full functions, so the results are identical.
// Пересилання регістрів вбудовано: кожен макрос передає сталий регістр, тож звичайний випадок — одне читання чи
// запис замість виклику в INLINE_C.C і switch (кілька на кожну спроєктовану вершину). Регістри з побічною дією
// (FIFO SXY, IRGB/ORGB, LZCS, FLAG) так само йдуть у повні функції, тож результати ті самі.
extern unsigned int* PortGteRaw; // gteRegs as words: 0..31 COP0, 32..63 data, 64..95 control / gteRegs як слова: 0..31 COP0, 32..63 дані, 64..95 керувальні
extern int g_gtePrecise; // the wobble fix is on (PsyX_GTE.cpp) / «wobble fix» увімкнено (PsyX_GTE.cpp)

static inline void PortMTC2(unsigned int value, int reg) {
    if ((reg >= 12 && reg <= 15) || reg >= 28) {
        MTC2(value, reg);
        return;
    }
    PortGteRaw[32 + reg] = value;
}

static inline unsigned int PortMFC2(int reg) {
    unsigned int* d = PortGteRaw + 32;
    switch (reg) {
        case 1: case 3: case 5: case 8: case 9: case 10: case 11:
            d[reg] = (unsigned int)(int)(short)(d[reg] & 0xFFFF);
            break;
        case 7: case 16: case 17: case 18: case 19:
            d[reg] &= 0xFFFF;
            break;
        case 15: case 28: case 29:
            return MFC2(reg);
    }
    return d[reg];
}

static inline void PortCTC2(unsigned int value, int reg) {
    switch (reg) {
        case 4: case 12: case 20: case 26: case 27: case 29: case 30:
            value = (unsigned int)(int)(short)(value & 0xFFFF);
            break;
        case 31:
            CTC2(value, reg);
            return;
    }
    PortGteRaw[64 + reg] = value;
}

static inline unsigned int PortCFC2(int reg) {
    return PortGteRaw[64 + reg];
}

#define MTC2 PortMTC2
#define MFC2 PortMFC2
#define CTC2 PortCTC2
#define CFC2 PortCFC2

#define GTE_W(p, o) (*(unsigned int*)((char*)(p) + (o)))
#define GTE_H(p, o) (*(short*)((char*)(p) + (o)))
#define GTE_UH(p, o) (*(unsigned short*)((char*)(p) + (o)))

#define gte_ldv0(r0) (MTC2(GTE_W(r0, 0), 0), MTC2(GTE_W(r0, 4), 1))
#define gte_ldv3(r0, r1, r2)                                                                             \
    (MTC2(GTE_W(r0, 0), 0), MTC2(GTE_W(r0, 4), 1), MTC2(GTE_W(r1, 0), 2), MTC2(GTE_W(r1, 4), 3),       \
     MTC2(GTE_W(r2, 0), 4), MTC2(GTE_W(r2, 4), 5))

#define gte_rtps() doCOP2(0x0180001)
#define gte_rtps_b() doCOP2(0x0198001)
#define gte_rtps_bare() doCOP2(0x0180001)
#define gte_rtpt() doCOP2(0x0280030)
#define gte_avsz4() doCOP2(0x168002E)
#define gte_op12() doCOP2(0x178000C)
#define gte_rtv0tr() doCOP2(0x0480012)
#define gte_rtv0() doCOP2(0x0486012)
#define gte_rtir() doCOP2(0x049E012)

// Each SXY store also tells the "wobble fix" which projected vertex went where (PsyCross PsyX_GTE.cpp, Prec_Store)
// Кожен запис SXY ще й повідомляє «wobble fix», яка спроєктована вершина куди пішла (PsyCross PsyX_GTE.cpp, Prec_Store)
// (the call only with the fix on / виклик лише з увімкненим виправленням)
extern void Prec_Store(void* addr, int slot);
#define GTE_PREC_STORE(r0, slot) (g_gtePrecise ? Prec_Store((void*)(r0), slot) : (void)0)
#define gte_stsxy(r0) (GTE_W(r0, 0) = MFC2(14), GTE_PREC_STORE(r0, 2))
#define gte_stsxy3(r0, r1, r2)                                                                           \
    (GTE_W(r0, 0) = MFC2(12), GTE_PREC_STORE(r0, 0), GTE_W(r1, 0) = MFC2(13), GTE_PREC_STORE(r1, 1),       \
     GTE_W(r2, 0) = MFC2(14), GTE_PREC_STORE(r2, 2))
#define gte_stotz(r0) (GTE_W(r0, 0) = MFC2(7))
#define gte_stlvnl(r0) (GTE_W(r0, 0) = MFC2(25), GTE_W(r0, 4) = MFC2(26), GTE_W(r0, 8) = MFC2(27))
#define gte_stlvnl0(r0) (GTE_W(r0, 0) = MFC2(25))
#define gte_stlvnl1(r0) (GTE_W(r0, 0) = MFC2(26))
#define gte_stlvnl2(r0) (GTE_W(r0, 0) = MFC2(27))
#define gte_stflg(r0) (GTE_W(r0, 0) = CFC2(31))
#define gte_ldlzc(r0) MTC2((unsigned int)(r0), 30)
#define gte_stlzc(r0) (GTE_W(r0, 0) = MFC2(31))

#define gte_SetTransZero() (CTC2(0, 5), CTC2(0, 6), CTC2(0, 7))
#define gte_ldtr(r0, r1, r2) (CTC2((unsigned int)(r0), 5), CTC2((unsigned int)(r1), 6), CTC2((unsigned int)(r2), 7))

// Cross product: the first vector (s16, sign-extended as lh does) is loaded into control registers 0, 2 and 4,
// the second into IR1..IR3
// Векторний добуток: перший вектор (s16 з розширенням знака, як після lh) завантажуємо в керувальні регістри 0,
// 2 і 4, другий — в IR1..IR3
#define gte_ldopv1SV(r0) (CTC2((int)GTE_H(r0, 0), 0), CTC2((int)GTE_H(r0, 2), 2), CTC2((int)GTE_H(r0, 4), 4))
#define gte_ldopv2SV(r0) (MTC2((int)GTE_H(r0, 0), 9), MTC2((int)GTE_H(r0, 2), 10), MTC2((int)GTE_H(r0, 4), 11))
#define gte_stsv(r0) (GTE_H(r0, 0) = (short)MFC2(9), GTE_H(r0, 2) = (short)MFC2(10), GTE_H(r0, 4) = (short)MFC2(11))

#define gte_SetRotMatrix(r0)                                                                             \
    (CTC2(GTE_W(r0, 0), 0), CTC2(GTE_W(r0, 4), 1), CTC2(GTE_W(r0, 8), 2), CTC2(GTE_W(r0, 12), 3),     \
     CTC2(GTE_W(r0, 16), 4))
#define gte_SetTransVector(r0) (CTC2(GTE_W(r0, 0), 5), CTC2(GTE_W(r0, 4), 6), CTC2(GTE_W(r0, 8), 7))
#define gte_SetTransMatrix(r0) (CTC2(GTE_W(r0, 20), 5), CTC2(GTE_W(r0, 24), 6), CTC2(GTE_W(r0, 28), 7))

// Loads a matrix column (s16 values 6 bytes apart) into IR1..IR3; as with lhu, without sign extension
// Завантажує стовпець матриці (значення s16 через кожні 6 байтів) в IR1..IR3; як і lhu, без розширення знака
#define gte_ldclmv(r0) (MTC2(GTE_UH(r0, 0), 9), MTC2(GTE_UH(r0, 6), 10), MTC2(GTE_UH(r0, 12), 11))
#define gte_stclmv(r0) (GTE_H(r0, 0) = (short)MFC2(9), GTE_H(r0, 6) = (short)MFC2(10), GTE_H(r0, 12) = (short)MFC2(11))

#define gte_MulMatrix0(r1, r2, r3)                                                                       \
    {                                                                                                    \
        gte_SetRotMatrix(r1);                                                                            \
        gte_ldclmv(r2);                                                                                  \
        gte_rtir();                                                                                      \
        gte_stclmv(r3);                                                                                  \
        gte_ldclmv((char*)(r2) + 2);                                                                     \
        gte_rtir();                                                                                      \
        gte_stclmv((char*)(r3) + 2);                                                                     \
        gte_ldclmv((char*)(r2) + 4);                                                                     \
        gte_rtir();                                                                                      \
        gte_stclmv((char*)(r3) + 4);                                                                     \
    }

// __builtin_memcpy: the game is built with -fno-builtin, which would make these small copies library calls
// __builtin_memcpy: гру збирають з -fno-builtin, і без нього ці малі копії стали б викликами бібліотеки
#define gte_CopyRot(dst, src) __builtin_memcpy((void*)(dst), (const void*)(src), 0x14)
#define gte_CopyMatrix(dst, src) __builtin_memcpy((void*)(dst), (const void*)(src), 0x20)

#include <string.h>
#include "port.h" // P32

// Macros that the game code defines locally (ovl_g.c, trackobj.c); those definitions are under #ifndef PC_PORT
// Макроси, які код гри означує локально (ovl_g.c, trackobj.c); ті означення стоять під #ifndef PC_PORT
#define gte_stdp(r0) (GTE_W(r0, 0) = MFC2(8))
#define gte_stszotz(r0) (GTE_W(r0, 0) = (int)MFC2(19) >> 2)
#define gte_ldsv(r0) (MTC2(GTE_UH(r0, 0), 9), MTC2(GTE_UH(r0, 2), 10), MTC2(GTE_UH(r0, 4), 11))
#define gte_ldsvlcrow0(r0) (CTC2(GTE_UH(r0, 0) | (GTE_UH(r0, 2) << 16), 16), CTC2((int)GTE_H(r0, 4), 17))
#define gte_mvlcir() doCOP2(0x045E012)
#define gte_stmac1sr8(r0) (GTE_W(r0, 0) = (int)MFC2(25) >> 8)
#define gte_ldsxy3(r0, r1, r2) (MTC2((unsigned int)(r0), 12), MTC2((unsigned int)(r2), 14), MTC2((unsigned int)(r1), 13))
#define gte_ldsxy1(r0) MTC2((unsigned int)(r0), 13)
#define gte_nclip() doCOP2(0x1400006)
#define gte_stopz(r0) (GTE_W(r0, 0) = MFC2(24))
#define gte_llv0bk() doCOP2(0x04A2012)
#define gte_SetRotMatrixTransZero(r0) (gte_SetRotMatrix(r0), gte_SetTransZero())

// Dot product: a is loaded into IR1..IR3 (as lh does), b into row 0 of the colour matrix; after MVMVA the result
// is MAC1 >> 8
// Скалярний добуток: a завантажуємо в IR1..IR3 (як lh), b — у рядок 0 колірної матриці; після MVMVA результат —
// це MAC1 >> 8
#define gte_DotLR(a, b, out)                                                                             \
    (MTC2((int)GTE_H(a, 0), 9), MTC2((int)GTE_H(a, 2), 10), MTC2((int)GTE_H(a, 4), 11),                 \
     gte_ldsvlcrow0(b), doCOP2(0x045E012), GTE_W(out, 0) = (int)MFC2(25) >> 8)

// 1/√x through the table D_8005B560, like the inline gte_InvSqrt macro in inline_c.h (it modifies s as well: s is
// left holding m << e)
// 1/√x за таблицею D_8005B560, як вбудований макрос gte_InvSqrt в inline_c.h (він змінює й s: у ньому лишається
// m << e)
PORT_PS1_PTR_EXTERN(unsigned short, D_8005B560);
static inline int gte_pc_InvSqrt(int* s) {
    int sh, m, v;
    MTC2(*s, 30);
    sh = 0x16 - (int)(MFC2(31) & ~1u);
    if (sh <= 0) {
        sh = 0;
    }
    v = PORT_PS1_PTR(unsigned short, D_8005B560)[*s >> sh];
    m = (v >> 5) << (v & 0x1F);
    *s = m;
    return m >> (sh >> 1);
}
#define gte_InvSqrt(out, s) ((out) = gte_pc_InvSqrt(&(s)))

// Normalizes an s16 vector in place (like gte_NormalS in inline_c.h: SQR, sum of MACs, 1/√ via the table)
// Нормує s16-вектор на місці (як gte_NormalS в inline_c.h: SQR, сума MAC, 1/√ за таблицею)
static inline int gte_pc_NormalS(short* v) {
    int x = v[0], y = v[1], z = v[2], sum, sq, f;
    MTC2(x, 9), MTC2(y, 10), MTC2(z, 11);
    doCOP2(0x0A00428);
    sq = sum = (int)MFC2(25) + (int)MFC2(26) + (int)MFC2(27);
    f = gte_pc_InvSqrt(&sum);
    v[0] = (x * f) >> 12;
    v[1] = (y * f) >> 12;
    v[2] = (z * f) >> 12;
    return sq;
}
#define gte_NormalS(v, sq) ((sq) = gte_pc_NormalS((short*)(v)))

// The same for an s32 vector: the square takes the lower 16 bits of the components, the product all 32
// Те саме для вектора s32: у квадрат ідуть молодші 16 біт компонент, у добуток - усі 32
static inline int gte_pc_Normal(int* v) {
    int x = v[0], y = v[1], z = v[2], sum, sq, f;
    MTC2(x, 9), MTC2(y, 10), MTC2(z, 11);
    doCOP2(0x0A00428);
    sq = sum = (int)MFC2(25) + (int)MFC2(26) + (int)MFC2(27);
    f = gte_pc_InvSqrt(&sum);
    v[0] = (int)((unsigned int)x * (unsigned int)f) >> 12;
    v[1] = (int)((unsigned int)y * (unsigned int)f) >> 12;
    v[2] = (int)((unsigned int)z * (unsigned int)f) >> 12;
    return sq;
}
#define gte_Normal(v, sq) ((sq) = gte_pc_Normal((int*)(v)))

#endif
