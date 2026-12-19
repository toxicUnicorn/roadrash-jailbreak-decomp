#ifndef COMMON_H
#define COMMON_H

#include "include_asm.h"

// Empty word in rodata between jump tables. The overlay was built from several TUs, and each
// aligned its tables to 8 from its own start; our single TU aligns them to 4.
// (Not in include_asm.h: make split overwrites it.) Needed only for the PS1 build: on other
// platforms the macro is empty.
// Порожнє слово в rodata між таблицями переходів. Оверлей зібрано з кількох TU, і кожен
// вирівнював свої таблиці на 8 від власного початку; наш єдиний TU вирівнює їх на 4.
// (Не в include_asm.h: його перезаписує make split.) Потрібне лише для збірки під PS1: на інших
// платформах макрос порожній.
#if defined(PSX) && !defined(M2CTX) && !defined(PERMUTER)
#define RODATA_PAD() __asm__(".section .rodata\n    .word 0\n.section .text")
// The same, but tied to variable v: not a barrier for the instruction scheduler
// Те саме, але прив'язане до змінної v: не бар'єр для планувальника інструкцій
#define RODATA_PAD_VAR(v) __asm__(".section .rodata\n    .word 0\n.section .text" : "=r"(v) : "0"(v))
#else
#define RODATA_PAD()
#define RODATA_PAD_VAR(v)
#endif

// On PC, string functions come from libc (in the game this is PsyQ libc with the same signatures)
// На ПК функції рядків — з libc (у грі це PsyQ libc з тими самими сигнатурами)
#ifdef PC_PORT
#include <string.h>
#endif

// Debug trap break 1, 7 (in the game — «out of memory», «file not read»); maspsx does not parse this form, so it is
// emitted as a raw .word.
// On PC — a crash message and exit (port/)
// Пастка налагодження break 1, 7 (у грі — «немає пам'яті», «файл не прочитано»); maspsx не розбирає цю форму, тож її
// записано словом .word.
// На ПК — повідомлення про збій і вихід (port/)
#ifdef PC_PORT
#include "port.h" // the port's interface (port/include) / інтерфейс порту (port/include)
// PsyQ's EnterCriticalSection/ExitCriticalSection have the names of Windows functions (on x64 the names are not
// decorated, so they would clash at link time): in the port they are PsyQ_* (port/src/psyq_extra.c)
// EnterCriticalSection/ExitCriticalSection з PsyQ мають назви функцій Windows (на x64 назви не декоровано, тож
// вони конфліктували б під час лінкування): у порту це PsyQ_* (port/src/psyq_extra.c)
#define EnterCriticalSection PsyQ_EnterCriticalSection
#define ExitCriticalSection PsyQ_ExitCriticalSection
#ifdef PORT_64
// with size_t, as the C library declares it (newlib does) / з size_t, як оголошує бібліотека C (newlib так і робить)
void bzero(void* p, size_t n);
#endif
#define BREAK_1_7() Port_Break(__FILE__, __LINE__)
#else
#define BREAK_1_7() __asm__ volatile(".word 0x000101CD")
#endif

// Physical RAM address (24 bits) as a pointer the game then uses: on PS1 the KUSEG mirror (0x00xxxxxx) works, on PC the
// game code uses RAM only at 0x80000000 — we return it to KSEG0. Not needed for OT tags (PsyCross reads them, nextPrim)
// Фізична адреса RAM (24 біти) як покажчик, яким гра далі користується: на PS1 працює дзеркало KUSEG (0x00xxxxxx), на
// ПК код гри звертається до RAM лише на 0x80000000 — повертаємо її в KSEG0. Для тегів OT не потрібен (їх читає
// PsyCross, nextPrim)
#ifdef PC_PORT
#define PHYS_ADDR(x) (((x) & 0xFFFFFF) | 0x80000000)
#else
#define PHYS_ADDR(x) ((x) & 0xFFFFFF)
#endif

// Busy-loop step with a timeout counter: on PS1 — a few cycles, on PC — a pause of about the same duration (otherwise
// timeouts of millions of steps expire in milliseconds, while CD sectors arrive every 6 ms)
// Крок холостого циклу з лічильником-тайм-аутом: на PS1 — кілька тактів, на ПК — пауза приблизно такої ж тривалості
// (інакше тайм-аути на мільйони кроків спливають за мілісекунди, а сектори CD приходять раз на 6 мс)
#ifdef PC_PORT
#define PORT_SPIN() Port_Spin()
#else
#define PORT_SPIN()
#endif

// Body of an empty loop that waits for a flag from the VSync interrupt: on PC the VSync callback itself runs here (it
// draws, and OpenGL works only in the game thread)
// Тіло порожнього циклу, що чекає на прапорець від переривання VSync: на ПК тут виконується сам колбек VSync (він
// малює, а OpenGL — лише в потоці гри)
#ifdef PC_PORT
#define PORT_IDLE() Port_Idle()
#else
#define PORT_IDLE()
#endif

// A frame of a menu: on PC it is shown at 4:3 at once (otherwise the switch back from a wide race frame waits 30
// frames, and the menu would flash stretched); on PS1 — nothing
// Кадр меню: на ПК його одразу показуємо в 4:3 (інакше повернення з широкого кадру гонки чекає 30 кадрів, і меню
// на мить було б розтягнуте); на PS1 — нічого
#ifdef PC_PORT
void Port_Frame2D(void);
#define PORT_FRAME_2D() Port_Frame2D()
#else
#define PORT_FRAME_2D()
#endif

// The port's "wobble fix" (PGXP-like, PsyCross PsyX_GTE.cpp): after the game copies a projected SXY word from src to
// dst (towards a primitive), PREC_COPY carries the exact vertex along; on PS1 — nothing
// «Wobble fix» порту (як PGXP, PsyCross PsyX_GTE.cpp): після того як гра скопіювала спроєктоване слово SXY з src у dst
// (на шляху до примітива), PREC_COPY переносить за ним точну вершину; на PS1 — нічого
#ifdef PC_PORT
void Prec_Copy(void* dst, const void* src);
extern int g_gtePrecise;
#define PREC_COPY(dst, src) (g_gtePrecise ? Prec_Copy((void*)(dst), (const void*)(src)) : (void)0)
#else
#define PREC_COPY(dst, src)
#endif

// Port debugging: with RRJ_STATELOG prints a change of gGameState->mode after step tag; PORT_LOG writes a line to
// the port's log (rrj.log)
// Налагодження порту: з RRJ_STATELOG друкує зміну gGameState->mode після кроку tag; PORT_LOG пише рядок у журнал
// порту (rrj.log)
#ifdef PC_PORT
#define PORT_TRACE_MODE(tag) Port_TraceMode(tag)
#define PORT_LOG(msg) Port_Log(msg)
#else
#define PORT_TRACE_MODE(tag)
#define PORT_LOG(msg)
#endif

// Widescreen (port/src/video_pc.c): camera-space X as the widened view sees it, for the tests that compare |x| with z
// to decide whether something is on screen; on PS1 — x itself
// Широкий екран (port/src/video_pc.c): X у просторі камери так, як його бачить розширене поле зору, — для перевірок,
// які порівнюють |x| із z, щоб вирішити, чи щось на екрані; на PS1 — сам x
#ifdef PC_PORT
#define PORT_WIDE_X(x) Port_WideX(x)
#else
#define PORT_WIDE_X(x) (x)
#endif

// Alignment of a variable or type to n bytes
// Вирівнювання змінної чи типу на n байтів
#if defined(_MSC_VER)
#define ALIGNED(n) __declspec(align(n))
#else
#define ALIGNED(n) __attribute__((aligned(n)))
#endif

// P32: a 4-byte pointer also in a 64-bit port build (defined in port/include/port.h); empty on the PS1
// P32: 4-байтовий покажчик і в 64-бітній збірці порту (означено в port/include/port.h); на PS1 порожній
#ifndef P32
#define P32
#define PCALL(type, f) (f)
#endif

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;

#ifndef NULL
#define NULL ((void*)0)
#endif

// abs from the C library (PsyQ libc)
// abs із бібліотеки C (PsyQ libc)
int abs(int x);

// Branchless absolute value, as in the original: (s + x) ^ s, where s is the sign of x
// Модуль без розгалужень, як в оригіналі: (s + x) ^ s, де s — знак x
#define ABS(x) ((((x) >> 31) + (x)) ^ ((x) >> 31))

// Absolute value with a branch (bgez + negu): some original functions compute it this way instead of ABS
// Модуль із розгалуженням (bgez + negu): деякі функції оригіналу рахують його так, а не через ABS
#define ABS_BR(x) ((x) < 0 ? -(x) : (x))

// Clamp v to the range 0..hi without branches
// Обмеження v до діапазону 0..hi без розгалужень
static inline s32 Clamp0(s32 v, s32 hi) {
    return (~(v >> 31) & v) + (((hi - v) >> 31) & (hi - v));
}

// The same as a macro (v is evaluated several times): unlike inline, GCC 2.8 folds the constant hi into the expression
// Те саме макросом (v обчислюється кілька разів): на відміну від inline, GCC 2.8 згортає константу hi у вираз
#define CLAMP0(v, hi) ((~((v) >> 31) & (v)) + ((((hi) - (v)) >> 31) & ((hi) - (v))))

// 16.16 number: the low half is the fractional part, the high half is the integer part (little-endian)
// Число 16.16: молодша половина — дробова частина, старша — ціла (little-endian)
typedef struct {
    /* 0x0 */ u16 frac;
    /* 0x2 */ s16 i;
} Fixed;

typedef struct {
    /* 0x0 */ Fixed x;
    /* 0x4 */ Fixed y;
    /* 0x8 */ Fixed z;
} FixVec3;

#endif /* COMMON_H */
