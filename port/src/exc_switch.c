// Switch port: the exception handler (called from switch_asm.S). On the PS1 addresses 0..0xFFFF are kernel RAM and
// the game in places reads or writes through NULL + offset; the Switch maps nothing that low, so such a data abort
// is caught here: the load or store at the faulting pc is decoded and performed at 0x80000000 + address (where the
// port keeps PS1 RAM), the registers are updated as the instruction would have done, and execution goes on at the
// next instruction. Only plain integer and SIMD loads and stores are handled (the forms clang emits); anything else
// is left to the system's crash report. The same job is done on Windows by the single-step trick in main_pc.c.
// Built with -mgeneral-regs-only: the faulting code's SIMD registers are still live in the CPU.
// Порт на Switch: обробник винятків (його кличе switch_asm.S). На PS1 адреси 0..0xFFFF — це RAM ядра, і гра місцями
// читає чи пише через NULL + зміщення; Switch так низько нічого не відображає, тож такий збій доступу до даних
// перехоплюємо тут: розбираємо завантаження чи запис за адресою pc збою, виконуємо його на 0x80000000 + адреса (там
// порт тримає RAM PS1), оновлюємо регістри так, як це зробила б інструкція, і продовжуємо з наступної. Обробляємо
// лише звичайні цілочислові й SIMD-завантаження та записи (ті форми, які дає clang); усе інше лишаємо системному
// звіту про збій. На Windows те саме робить покрокове виконання в main_pc.c. Збираємо з -mgeneral-regs-only:
// SIMD-регістри коду зі збоєм ще живі в процесорі.
#include <switch.h>
#include <stdint.h>

// ThreadExceptionFrameA64 / кадр винятку
typedef struct {
    u64 x[9];
    u64 lr, sp, elr;
    u32 pstate, afsr0, afsr1, esr;
    u64 far;
} ExcFrame;

extern volatile unsigned int gPortLowHits; // gpu_pc.c: how many accesses were redirected / скільки звертань перенаправлено
volatile u64 gPortLastLowPc; // the last such instruction / остання така інструкція

static u64* RegPtr(ExcFrame* f, u64* hi, int n) {
    if (n <= 8) return &f->x[n];
    if (n <= 29) return &hi[n - 9];
    return &f->lr; // x30
}

// Register n as a base (31 = sp) or as data (31 = zero register)
// Регістр n як база (31 = sp) або як дані (31 = нульовий регістр)
static u64 GetX(ExcFrame* f, u64* hi, int n, int isBase) {
    if (n == 31) return isBase ? f->sp : 0;
    return *RegPtr(f, hi, n);
}

static void SetX(ExcFrame* f, u64* hi, int n, u64 v, int isBase) {
    if (n == 31) {
        if (isBase) f->sp = v;
        return;
    }
    *RegPtr(f, hi, n) = v;
}

static s64 SignExtend(u64 v, int bits) {
    u64 m = 1ull << (bits - 1);
    v &= (m << 1) - 1;
    return (s64)((v ^ m) - m);
}

// SIMD register n ↔ 16 bytes / SIMD-регістр n ↔ 16 байтів
#define VCASE(n)                                                                  \
    case n:                                                                       \
        if (store) __asm__ volatile("str q" #n ", [%0]" ::"r"(buf) : "memory");   \
        else __asm__ volatile("ldr q" #n ", [%0]" ::"r"(buf) : "memory");         \
        break;
static void VReg(int n, u8* buf, int store) {
    switch (n) {
        VCASE(0) VCASE(1) VCASE(2) VCASE(3) VCASE(4) VCASE(5) VCASE(6) VCASE(7)
        VCASE(8) VCASE(9) VCASE(10) VCASE(11) VCASE(12) VCASE(13) VCASE(14) VCASE(15)
        VCASE(16) VCASE(17) VCASE(18) VCASE(19) VCASE(20) VCASE(21) VCASE(22) VCASE(23)
        VCASE(24) VCASE(25) VCASE(26) VCASE(27) VCASE(28) VCASE(29) VCASE(30) VCASE(31)
    }
}

// One transfer of `bytes` at addr: register rt (vec — SIMD) loaded or stored; for an integer load ext says how to
// widen it (0 zero, 1 sign to 64 bits, 2 sign to 32 bits)
// Одне пересилання `bytes` байтів за адресою addr: регістр rt (vec — SIMD) завантажуємо чи записуємо; для
// цілочислового завантаження ext каже, як розширити значення (0 — нулями, 1 — знаком до 64 біт, 2 — знаком до 32)
static void Transfer(ExcFrame* f, u64* hi, int rt, int vec, int load, int bytes, int ext, volatile u8* addr) {
    u8 buf[16];
    int i;
    if (vec) {
        if (load) {
            for (i = 0; i < 16; i++) buf[i] = i < bytes ? addr[i] : 0;
            VReg(rt, buf, 0);
        } else {
            VReg(rt, buf, 1);
            for (i = 0; i < bytes; i++) addr[i] = buf[i];
        }
    } else if (load) {
        u64 v = 0;
        for (i = 0; i < bytes; i++) v |= (u64)addr[i] << (8 * i);
        if (ext == 1) v = (u64)SignExtend(v, bytes * 8);
        if (ext == 2) v = (u32)SignExtend(v, bytes * 8);
        SetX(f, hi, rt, v, 0);
    } else {
        u64 v = GetX(f, hi, rt, 0);
        for (i = 0; i < bytes; i++) addr[i] = (u8)(v >> (8 * i));
    }
}

// Decodes and performs the load/store at f->elr if its address is in [lo, lim), with the address moved by add; the
// address and the byte count go to *eaOut and *nOut. Returns 0 for an instruction it does not handle or whose
// address is outside the range
// Розбирає й виконує завантаження/запис за адресою f->elr, якщо адреса в [lo, lim), зсунувши її на add; адресу й
// кількість байтів записує в *eaOut і *nOut. Повертає 0 для інструкції, якої не обробляє, або якщо адреса поза
// діапазоном
static int Emulate(ExcFrame* f, u64* hi, u64 lo, u64 lim, u64 add, u64* eaOut, int* nOut) {
    u32 insn = *(volatile u32*)f->elr;
    int rt = insn & 31, rn = (insn >> 5) & 31;
    u64 base = GetX(f, hi, rn, 1), ea, wbValue = 0;
    int wb = 0, vec = (insn >> 26) & 1, load, bytes, ext = 0;

    if ((insn & 0x3A000000) == 0x28000000) { // load/store pair / пара
        int opc = insn >> 30, mode = (insn >> 23) & 3, rt2 = (insn >> 10) & 31, scale;
        s64 off;
        load = (insn >> 22) & 1;
        if (vec) {
            if (opc == 3) return 0;
            scale = 2 + opc;
        } else {
            if (opc == 3 || (opc == 1 && !load)) return 0; // opc 1: LDPSW only / opc 1: лише LDPSW
            scale = opc == 0 ? 2 : 3;
            if (opc == 1) { scale = 2; ext = 1; }
        }
        off = SignExtend((insn >> 15) & 0x7F, 7) << scale;
        ea = mode == 1 ? base : base + off; // 1 — post-index / 1 — постіндекс
        if (mode == 1 || mode == 3) { wb = 1; wbValue = base + off; }
        if (ea < lo || ea >= lim) return 0;
        bytes = 1 << scale;
        *eaOut = ea;
        *nOut = 2 * bytes;
        Transfer(f, hi, rt, vec, load, bytes, ext, (volatile u8*)(uintptr_t)(ea + add));
        Transfer(f, hi, rt2, vec, load, bytes, ext, (volatile u8*)(uintptr_t)(ea + add + bytes));
    } else if ((insn & 0x3A000000) == 0x38000000) { // single register / один регістр
        int size = insn >> 30, opc = (insn >> 22) & 3, scale = size;
        if (vec) {
            if (opc & 2) scale = 4; // 128-bit q / 128-бітний q
            load = opc & 1;
        } else {
            if (size == 3 && opc == 2) { // PRFM: nothing to do / PRFM: нічого робити
                *eaOut = 0;
                *nOut = 0;
                f->elr += 4;
                return 1;
            }
            load = opc != 0;
            if (opc == 2) ext = 1;
            if (opc == 3) ext = 2;
        }
        if (insn & 0x01000000) { // unsigned 12-bit immediate / беззнакове 12-бітне зміщення
            ea = base + ((u64)((insn >> 10) & 0xFFF) << scale);
        } else if (insn & 0x00200000) { // register offset / зміщення в регістрі
            int rm = (insn >> 16) & 31, option = (insn >> 13) & 7, s = (insn >> 12) & 1;
            u64 m = GetX(f, hi, rm, 0);
            if ((insn & 0xC00) != 0x800) return 0;
            switch (option) {
                case 2: m = (u32)m; break; // UXTW
                case 3: break; // LSL / UXTX
                case 6: m = (u64)(s64)(s32)m; break; // SXTW
                case 7: break; // SXTX
                default: return 0;
            }
            ea = base + (m << (s ? scale : 0));
        } else { // 9-bit signed immediate: unscaled, post-, pre-index / 9-бітне зі знаком: без масштабу, пост-, преіндекс
            int mode = (insn >> 10) & 3;
            s64 off = SignExtend((insn >> 12) & 0x1FF, 9);
            if (mode == 2) return 0; // unprivileged / непривілейоване
            ea = mode == 1 ? base : base + off;
            if (mode != 0) { wb = 1; wbValue = base + off; }
        }
        if (ea < lo || ea >= lim) return 0;
        bytes = 1 << scale;
        *eaOut = ea;
        *nOut = bytes;
        Transfer(f, hi, rt, vec, load, bytes, ext, (volatile u8*)(uintptr_t)(ea + add));
    } else {
        return 0;
    }
    if (wb) SetX(f, hi, rn, wbValue, 1);
    f->elr += 4;
    return 1;
}

// ---- the state at a crash / стан під час збою

// The state at a crash, for Port_CrashEntry (main_switch.c). The exception stack is too small for stdio, so the
// handler only stores the state and sends the faulting thread to Port_CrashEntry on its own stack, which writes it to
// the log and then breaks into the system's crash report
// Стан під час збою для Port_CrashEntry (main_switch.c). Стек винятків замалий для stdio, тож обробник лише
// зберігає стан і відправляє потік зі збоєм у Port_CrashEntry на його власному стеку; та пише стан у журнал і
// потім викликає системний звіт про збій
u64 gPortCrashX[31]; // x0..x30 / x0..x30
u64 gPortCrashPc, gPortCrashSp, gPortCrashFar;
u32 gPortCrashEsr;
static volatile u32 sCrashing;
void Port_CrashEntry(void);

u32 Port_ExceptionHandler(u64 type, ExcFrame* f, u64* hi) {
    u32 ec = f->esr >> 26;
    (void)type;
    // a data abort from EL0 (EC 0x24) at a low address / збій доступу до даних з EL0 (EC 0x24) за низькою адресою
    if (ec == 0x24 && f->far < 0x10000) {
        u64 pc = f->elr, ea;
        int n;
        if (Emulate(f, hi, 0, 0x10000, 0x80000000u, &ea, &n)) {
            gPortLowHits++;
            gPortLastLowPc = pc;
            return 0;
        }
    }
    // anything else: the first time, to Port_CrashEntry on the thread's own stack, below the faulting frame; a fault
    // while that runs (a stack overflow, say) goes to the system's report straight away, with no rrj.log entry
    // усе інше: уперше — у Port_CrashEntry на власному стеку потоку, нижче кадру зі збоєм; збій під час її роботи
    // (скажімо, переповнення стека) одразу йде в системний звіт, без запису в rrj.log
    if (__atomic_exchange_n(&sCrashing, 1, __ATOMIC_ACQ_REL) == 0) {
        int i;
        for (i = 0; i < 30; i++) gPortCrashX[i] = GetX(f, hi, i, 0);
        gPortCrashX[30] = f->lr;
        gPortCrashPc = f->elr;
        gPortCrashSp = f->sp;
        gPortCrashFar = f->far;
        gPortCrashEsr = f->esr;
        f->sp = (f->sp - 0x2000) & ~15ull;
        f->elr = (u64)(uintptr_t)Port_CrashEntry;
        return 0;
    }
    return 0xF801; // KERNELRESULT(UnhandledUserInterrupt): the system's crash report / системний звіт про збій
}
