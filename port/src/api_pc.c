// PC port: the PsyQ libapi (RCnt counters and events), replacing LIBAPI.C from PsyCross, where events are stubs.
// The counters follow real time: counter 0 ticks at the system clock rate, 1 once per scanline (HBlank), 2 at
// the system clock / 8.
// When the counter 2 event (0xF2000002) is enabled with a handler, a timer_pc.c thread calls the handler at the
// rate (counter rate / (target + 1)), as the counter interrupt would.
// ПК-порт: libapi з PsyQ (лічильники RCnt і події) замість LIBAPI.C з PsyCross, де події — лише заглушки.
// Лічильники йдуть за реальним часом: лічильник 0 — із системною частотою, 1 — раз на рядок растра (HBlank), 2 —
// із системною частотою / 8.
// Коли подію лічильника 2 (0xF2000002) увімкнено з обробником, потік із timer_pc.c викликає цей обробник із
// частотою (частота лічильника / (ціль + 1)), як це робило б переривання лічильника.
#include <stdio.h>
#include "port.h"


#define SYSCLK 33868800.0
#define HBLANK_HZ 15734.0       // NTSC lines per second / рядків NTSC за секунду
#define RCNT_MODE_INTR 0x1000   // RCntMdINTR
#define EV_RCNT2 0xF2000002u    // RCntCNT2 event / подія RCntCNT2

static unsigned short sTarget[3] = {0xFFFF, 0xFFFF, 0xFFFF};
static int sTargetMode[3];
static double sBase[3];

static double Rate(int c) {
    return c == 2 ? SYSCLK / 8 : c == 1 ? HBLANK_HZ : SYSCLK;
}

int SetRCnt(unsigned int spec, unsigned short target, int mode) {
    int c = spec & 0xFFFF;

    if (c > 2) {
        return 0;
    }
    sTarget[c] = target;
    sTargetMode[c] = (mode & RCNT_MODE_INTR) != 0; // RCntMdINTR: the counter wraps at the target / RCntMdINTR: лічильник дораховує до цілі й починає з нуля
    sBase[c] = PortClock_Seconds();
    return 1;
}

int GetRCnt(unsigned int spec) {
    int c = spec & 0xFFFF;
    double t;
    unsigned int v;

    if (c > 2) {
        return 0;
    }
    unsigned long long ticks;
    t = (PortClock_Seconds() - sBase[c]) * Rate(c);
    ticks = (unsigned long long)t;
    // the modulo is taken of the full 64-bit tick count: truncating the count to 32 bits first gives a wrong
    // remainder for every target other than 0xFFFF
    // остачу беремо від повної 64-бітної кількості тактів: якщо спершу обрізати її до 32 бітів, остача буде
    // хибною для будь-якої цілі, крім 0xFFFF
    v = sTargetMode[c] ? (unsigned int)(ticks % ((unsigned long long)sTarget[c] + 1)) : (unsigned int)(ticks & 0xFFFF);
    return (int)v;
}

int ResetRCnt(unsigned int spec) {
    int c = spec & 0xFFFF;

    if (c > 2) {
        return 0;
    }
    sBase[c] = PortClock_Seconds();
    return 1;
}

int StartRCnt(unsigned int spec) {
    return (spec & 0xFFFF) < 3;
}

int StopRCnt(unsigned int spec) {
    return 1;
}

// An event: its descriptor (0xF2000002 — counter 2, 0xF4000001/0xF0000011 — memory card) and its handler
// Подія: її дескриптор (0xF2000002 — лічильник 2, 0xF4000001/0xF0000011 — карта пам'яті) та обробник
typedef struct {
    unsigned int desc;
    int spec;
    long (*fn)(void);
    int used;
    int on;
} Ev;

static Ev sEv[16];

int OpenEvent(unsigned int desc, int spec, int mode, long (*fn)(void)) {
    int i;

    for (i = 0; i < 16; i++) {
        if (!sEv[i].used) {
            sEv[i].desc = desc;
            sEv[i].spec = spec;
            sEv[i].fn = fn;
            sEv[i].used = 1;
            sEv[i].on = 0;
            return 0xF1000000 | i;
        }
    }
    return -1;
}

int EnableEvent(unsigned int ev) {
    Ev* e = &sEv[ev & 0xF];

    e->on = 1;
    if (e->desc == EV_RCNT2 && e->fn != NULL) {
        PortTimer_Start(0, Rate(2) / ((double)sTarget[2] + 1), e->fn);
    }
    return 1;
}

int DisableEvent(unsigned int ev) {
    Ev* e = &sEv[ev & 0xF];

    e->on = 0;
    if (e->desc == EV_RCNT2) {
        PortTimer_Stop(0);
    }
    return 1;
}

int CloseEvent(unsigned int ev) {
    DisableEvent(ev);
    sEv[ev & 0xF].used = 0;
    return 1;
}

int TestEvent(unsigned int ev) {
    return 0;
}

int WaitEvent(unsigned int ev) {
    return 1;
}

void DeliverEvent(unsigned int desc, int spec) {
}

void FlushCache(void) {
}

static unsigned long sSp = 0x801FFF00;
unsigned long SetSp(unsigned long sp) {
    unsigned long old = sSp;
    sSp = sp;
    return old;
}

unsigned long GetSp(void) {
    return sSp;
}

void ChangeClearPAD(int val) {
}

// Calls the enabled handlers of the event (desc, spec), as the PS1 kernel does; used by the memory card (card_pc.c)
// Викликає ввімкнені обробники події (desc, spec), як це робить ядро PS1; нею користується карта пам'яті
// (card_pc.c)
void Port_DeliverEvent(unsigned int desc, int spec) {
    int i;
    for (i = 0; i < 16; i++) {
        if (sEv[i].used && sEv[i].on && sEv[i].desc == desc && sEv[i].spec == spec && sEv[i].fn != NULL) {
            sEv[i].fn();
        }
    }
}
