#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "vlc.h"
#include "ovl_f.h"

// Whether the memory card is busy: an operation is running (0x8F4) or there is a request (0x8F8)
// Note: exactly the form `if (a == 0 && b == 0) return 0; return 1;` gives the result directly in v0 (with || or a
// result variable GCC adds move v0,a0)
// Чи зайнята картка пам'яті: іде операція (0x8F4) або є запит (0x8F8)
// Примітка: саме форма `if (a == 0 && b == 0) return 0; return 1;` дає результат одразу у v0 (з || чи змінною
// результату GCC додає move v0,a0)
s32 MemCard_IsBusy(void) {
    u8* mc = gMemCard;

    if (*(s32*)(mc + 0x8F4) == 0 && *(s32*)(mc + 0x8F8) == 0) {
        return 0;
    }
    return 1;
}

// Card state fields: MC — volatile (BIOS event handlers change them), MCP — the 0x910 buffer pointer (not volatile)
// Поля стану карти: MC — volatile (їх змінюють обробники BIOS-подій), MCP — покажчик буфера 0x910 (не volatile)
#define MC(off) (*(volatile s32*)(gMemCard + (off)))
#define MCP(off) (*(u8* P32*)(gMemCard + (off)))


void MemCard_BeginRead(s32 a, s32 b, u8* buf, s32 d) {
    if (MemCard_IsBusy() == 0) {
        MC(0x998) = a;
        MC(0x99C) = b;
        MCP(0x910) = buf;
        MC(0x90C) = d;
        MC(0x994) = 0;
        MC(0x9A4) = 0;
        MC(0x8F8) = 2;
    } else {
        MC(0x9A4) = 1;
    }
}

s32 func_8005CCC0(void) {
    return MemCard_IsBusy() != 0;
}

void func_8005CCE0(void) {
    while (func_8005CCC0() != 0) {
    }
}

void MemCard_BeginWrite(s32 a, s32 b, u8* buf, s32 d) {
    if (MemCard_IsBusy() == 0) {
        MC(0x998) = a;
        MC(0x99C) = b;
        MCP(0x910) = buf;
        MC(0x90C) = d;
        MC(0x994) = 0;
        MC(0x9A4) = 0;
        MC(0x8F8) = 3;
    } else {
        MC(0x9A4) = 1;
    }
}

// Starts a memory card operation (code 6 in 0x8F8) with parameters a–d if the card is free; otherwise sets 0x9A4 = 1.
// State fields are volatile (shared with BIOS event handlers, like MC in MemCard_OnIoEnd); 0x910 is a buffer pointer,
// not volatile (like MCP), so the scheduler moves its store after 0x11B4, as in the original (matched
// 2026-10-30)
// Запускає операцію карти пам'яті (код 6 у 0x8F8) з параметрами a–d, якщо карта вільна; інакше ставить 0x9A4 = 1.
// Поля стану — volatile (спільні з обробниками BIOS-подій, як MC у MemCard_OnIoEnd); 0x910 — покажчик буфера, не
// volatile (як MCP), тому планувальник відсуває його запис за 0x11B4, як в оригіналі (збіг 2026-10-30)
void MemCard_BeginCreate(u32 a, s32 b, u8* buf, s32 d) {
    if (MemCard_IsBusy() == 0) {
        MC(0x998) = a;
        MC(0x99C) = b;
        MCP(0x910) = buf;
        MC(0x90C) = d;
        MC(0x994) = 0;
        MC(0x9A4) = 0;
        MC(0x11B4) = a >> 6;
        MC(0x8F8) = 6;
    } else {
        MC(0x9A4) = 1;
    }
}

s32 func_8005CE20(void) {
    return MemCard_IsBusy() != 0;
}

// Same as func_8005CCE0, with a separate copy of the wrapper
// Те саме, що func_8005CCE0, з окремою копією обгортки
void func_8005CE40(void) {
    while (func_8005CE20() != 0) {
    }
}

// 1 if the last operation was rejected (the card was busy)
// 1, якщо останню операцію відхилено (карта була зайнята)
s32 MemCard_GetError(void) {
    return *(s32*)(gMemCard + 0x9A4);
}

long _card_read(long chan, long block, unsigned char* buf);
long _card_write(long chan, long block, unsigned char* buf);

// Card state fields: both the card event handlers (interrupts) and the main code modify them, hence volatile (except
// the 0x910 pointer, see MCP)
// Поля стану карти: їх змінюють і обробники подій карти (переривання), і основний код, тому volatile (крім покажчика
// 0x910, див. MCP)

// HwCARD EvSpIOE event handler (frame read or written). The first event after an operation starts (0x994 == 1) is only
// counted. Read (8F4 = 2): after 0x90C checks the frame number and checksum (retry while 0x9A0 > 0), copies the frame
// data to 0x910 and reads the next one until 0x99C is exhausted. Write (3, 6): prepares the next frame (after 0x90C —
// with number and checksum) and writes it; on completion, write 6 moves on to writing frame 0x11B4
// Обробник події HwCARD EvSpIOE (кадр прочитано чи записано). Перша подія після запуску операції (0x994 == 1) лише
// рахується. Читання (8F4 = 2): за 0x90C перевіряє номер кадру й контрольну суму (повтор, поки 0x9A0 > 0), копіює дані
// кадру в 0x910 і читає наступний, доки 0x99C не вичерпано. Запис (3, 6): готує наступний кадр (за 0x90C — із номером і
// контрольною сумою) і пише його; по завершенні запис 6 переходить до запису кадру 0x11B4
s32 MemCard_OnIoEnd(void) {
    u32 k;

    MC(0x11B0) = 0;
    MC(0x9A8) = 1;
    switch ((u32)MC(0x8F4)) {
    case 2: {
        s32 sum = 0;

        MC(0x994)++;
        if (MC(0x994) == 1) {
            break;
        }
        for (k = 2; k < 32; k++) {
            sum += (((McState*)gMemCard)->frame[k] ^ ((McState*)gMemCard)->frame[32 - k]) + k;
        }
        if (MC(0x90C) != 0 && (MC(0x914) != MC(0x998) || MC(0x918) != sum)) {
            if (MC(0x9A0) > 0) {
                MC(0x9A0)--;
                _card_read(MC(0x8FC), MC(0x998), gMemCard + 0x914);
            } else {
                MC(0x9A4) = 1;
                MC(0x8F4) = 0;
                _card_info(MC(0x8FC));
            }
            break;
        }
        if (MC(0x90C) != 0) {
            Mem_Copy8(MCP(0x910), gMemCard + 0x91C, 0x78);
            MCP(0x910) += 0x78;
        } else {
            Mem_Copy8(MCP(0x910), gMemCard + 0x914, 0x80);
            MCP(0x910) += 0x80;
        }
        MC(0x9A0) = 3;
        MC(0x998)++;
        MC(0x99C)--;
        if (MC(0x99C) <= 0) {
            if (MC(0x8F8) == 1) {
                MC(0x8F8) = 0;
            }
            MC(0x900) = MC(0x8FC);
            MC(0x8F4) = 0;
            _card_info(MC(0x8FC));
        } else {
            _card_read(MC(0x8FC), MC(0x998), gMemCard + 0x914);
        }
        break;
    }
    case 1:
        break;
    case 3:
    case 6: {
        s32 sum = 0;

        MC(0x994)++;
        if (MC(0x994) == 1) {
            break;
        }
        MC(0x99C)--;
        if (MC(0x99C) <= 0) {
            if (MC(0x8F4) == 6) {
                MC(0x998) = MC(0x11B4);
                MC(0x99C) = 1;
                MCP(0x910) = gMemCard + (MC(0x11B4) * 128 + 0x9B0);
                MC(0x90C) = 0;
                MC(0x994) = 0;
                MC(0x9A4) = 0;
                MC(0x8F8) = 3;
            } else {
                MC(0x900) = MC(0x8FC);
            }
            MC(0x8F4) = 0;
            _card_info(MC(0x8FC));
        } else {
            MC(0x9A0) = 3;
            MC(0x998)++;
            if (MC(0x90C) != 0) {
                MCP(0x910) += 0x78;
                Mem_Copy8(gMemCard + 0x91C, MCP(0x910), 0x78);
                for (k = 2; k < 32; k++) {
                    sum += (((McState*)gMemCard)->frame[k] ^ ((McState*)gMemCard)->frame[32 - k]) + k;
                }
                MC(0x914) = MC(0x998);
                MC(0x918) = sum;
            } else {
                MCP(0x910) += 0x80;
                Mem_Copy8(gMemCard + 0x914, MCP(0x910), 0x80);
            }
            _card_write(MC(0x8FC), MC(0x998), gMemCard + 0x914);
        }
        break;
    }
    default:
        MC(0x8F4) = 0;
        _card_info(MC(0x8FC));
        break;
    }
    return 0;
}

#undef MC
#undef MCP

// HwCARD EvSpNEW handler (new card): resets 0x11B0, retry counter 0x9A8 = 1; in states 2, 3, 6 clears the request and
// repeats _card_info for channel 0x8FC
// Обробник HwCARD EvSpNEW (нова карта): скидає 0x11B0, лічильник спроб 0x9A8 = 1; у станах 2, 3, 6 скидає запит і
// повторює _card_info для каналу 0x8FC
s32 MemCard_OnHwNewCard(void) {
    *(volatile s32*)(gMemCard + 0x11B0) = 0;
    *(volatile s32*)(gMemCard + 0x9A8) = 1;
    switch (*(volatile u32*)(gMemCard + 0x8F4)) {
        case 2:
        case 3:
        case 6:
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x904) = 0;
            *(volatile s32*)(gMemCard + 0x9A4) = 1;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
        default:
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
    }
    return 0;
}

// HwCARD EvSpTIMOUT event handler: during a frame read (8F4 = 2) or write (3, 6) retries
// until counter 0x9A0 is exhausted (for writes checks != 0); otherwise aborts the operation with error -3
// Обробник події HwCARD EvSpTIMOUT: під час читання (8F4 = 2) або запису (3, 6) кадру повторює спробу,
// поки лічильник 0x9A0 не вичерпано (для запису перевіряє != 0); інакше скидає операцію з помилкою -3
s32 MemCard_OnHwTimeout(void) {
    *(volatile s32*)(gMemCard + 0x11B0) = 0;
    switch (*(volatile u32*)(gMemCard + 0x8F4)) {
        case 2:
            if (*(volatile s32*)(gMemCard + 0x9A0) > 0) {
                (*(volatile s32*)(gMemCard + 0x9A0))--;
                _card_read(*(volatile s32*)(gMemCard + 0x8FC), *(volatile s32*)(gMemCard + 0x998), gMemCard + 0x914);
            } else {
                *(volatile s32*)(gMemCard + 0x9A4) = 1;
                *(volatile s32*)(gMemCard + 0x8F8) = 0;
                *(volatile s32*)(gMemCard + 0x8F4) = 0;
                *(volatile s32*)(gMemCard + 0x904) = 0;
                *(volatile s32*)(gMemCard + 0x900) = -3;
                _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            }
            break;
        case 3:
        case 6:
            if (*(volatile s32*)(gMemCard + 0x9A0) != 0) {
                (*(volatile s32*)(gMemCard + 0x9A0))--;
                _card_write(*(volatile s32*)(gMemCard + 0x8FC), *(volatile s32*)(gMemCard + 0x998), gMemCard + 0x914);
            } else {
                *(volatile s32*)(gMemCard + 0x9A4) = 1;
                *(volatile s32*)(gMemCard + 0x8F8) = 0;
                *(volatile s32*)(gMemCard + 0x8F4) = 0;
                *(volatile s32*)(gMemCard + 0x904) = 0;
                *(volatile s32*)(gMemCard + 0x900) = -3;
                _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            }
            break;
        default:
            *(volatile s32*)(gMemCard + 0x9A4) = 1;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
    }
    return 0;
}

// HwCARD EvSpERROR event handler: same as MemCard_OnHwTimeout, but for writes also checks the counter as > 0
// Обробник події HwCARD EvSpERROR: те саме, що MemCard_OnHwTimeout, але й для запису перевіряє лічильник як > 0
s32 MemCard_OnHwError(void) {
    *(volatile s32*)(gMemCard + 0x11B0) = 0;
    switch (*(volatile u32*)(gMemCard + 0x8F4)) {
        case 2:
            if (*(volatile s32*)(gMemCard + 0x9A0) > 0) {
                (*(volatile s32*)(gMemCard + 0x9A0))--;
                _card_read(*(volatile s32*)(gMemCard + 0x8FC), *(volatile s32*)(gMemCard + 0x998), gMemCard + 0x914);
            } else {
                *(volatile s32*)(gMemCard + 0x9A4) = 1;
                *(volatile s32*)(gMemCard + 0x8F8) = 0;
                *(volatile s32*)(gMemCard + 0x8F4) = 0;
                *(volatile s32*)(gMemCard + 0x904) = 0;
                *(volatile s32*)(gMemCard + 0x900) = -3;
                _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            }
            break;
        case 3:
        case 6:
            if (*(volatile s32*)(gMemCard + 0x9A0) > 0) {
                (*(volatile s32*)(gMemCard + 0x9A0))--;
                _card_write(*(volatile s32*)(gMemCard + 0x8FC), *(volatile s32*)(gMemCard + 0x998), gMemCard + 0x914);
            } else {
                *(volatile s32*)(gMemCard + 0x9A4) = 1;
                *(volatile s32*)(gMemCard + 0x8F8) = 0;
                *(volatile s32*)(gMemCard + 0x8F4) = 0;
                *(volatile s32*)(gMemCard + 0x904) = 0;
                *(volatile s32*)(gMemCard + 0x900) = -3;
                _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            }
            break;
        default:
            *(volatile s32*)(gMemCard + 0x9A4) = 1;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
    }
    return 0;
}

// Memory card state step (gMemCard+0x8F4): 1 — after a read (_card_read of the header or a _card_info retry), otherwise
// — load (_card_load) or handling of result 0x8F8: 2 — read again, 3/6 — write 0x80 bytes (with a word checksum if
// 0x90C), the rest — _card_info. The `<< 2` shift in index [0x20 - i] gives the original addu order
// Крок стану картки пам'яті (gMemCard+0x8F4): 1 — після читання (_card_read заголовка або повтор _card_info), інакше —
// завантаження (_card_load) або обробка результату 0x8F8: 2 — повторне читання, 3/6 — запис 0x80 байтів (з контрольною
// сумою слів, якщо 0x90C), решта — _card_info. Зсув `<< 2` в індексі [0x20 - i] дає оригінальний порядок addu
long _card_load(long chan);

#define MC(off) (*(volatile s32*)(gMemCard + (off)))
#define MCP(off) (*(u8* P32*)(gMemCard + (off)))

s32 MemCard_OnSwIoEnd(void) {
    u32 i;
    s32 sum;

    MC(0x11B0) = 0;
    MC(0x9A8) = 1;
    if ((i = MC(0x8F4)) == 1) {
        MC(0x904) = 1;
        if (MC(0x8F8) != 0) {
            MC(0x900) = -3;
            MC(0x8F8) = 0;
            MC(0x8F4) = 0;
            MC(0x904) = 0;
            _card_info(MC(0x8FC));
        } else {
            MC(0x998) = 0;
            MC(0x99C) = 0x10;
            MC(0x90C) = 0;
            MC(0x994) = 0;
            MC(0x9A4) = 0;
            MC(0x9A0) = 3;
            MC(0x8F4) = 2;
            MC(0x8F8) = 1;
            MCP(0x910) = gMemCard + 0x9B0;
            _card_read(MC(0x8FC), MC(0x998), gMemCard + 0x914);
        }
    } else {
        sum = 0;
        if (MC(0x908) != 0 && MC(0x904) == 0) {
        MC(0x908) = 1;
        MC(0x8F4) = 1;
        _card_load(MC(0x8FC));
    } else {
        if (MC(0x8F8) == 5) {
            MC(0x904) = 1;
            MC(0x8F8) = 6;
        }
        if (MC(0x8F8) == 2) {
            MC(0x9A0) = 3;
            MC(0x8F4) = 2;
            MC(0x8F8) = 0;
            MC(0x900) = -4;
            _card_read(MC(0x8FC), MC(0x998), gMemCard + 0x914);
        } else if (MC(0x8F8) == 3 || MC(0x8F8) == 6) {
            MC(0x9A0) = 3;
            MC(0x8F4) = MC(0x8F8);
            MC(0x8F8) = 0;
            if (MC(0x90C) != 0) {
                Mem_Copy8(gMemCard + 0x91C, MCP(0x910), 0x78);
                for (i = 2; i < 0x20; i++) {
                    sum += (((s32*)(gMemCard + 0x914))[i] ^ *(s32*)(gMemCard + ((0x20 - i) << 2) + 0x914)) + i;
                }
                MC(0x914) = MC(0x998);
                MC(0x918) = sum;
            } else {
                Mem_Copy8(gMemCard + 0x914, MCP(0x910), 0x80);
            }
            MC(0x900) = -5;
            _card_write(MC(0x8FC), MC(0x998), gMemCard + 0x914);
        } else {
            MC(0x8F4) = 0;
            _card_info(MC(0x8FC));
        }
    }
    }
    return 0;
}

#undef MC
#undef MCP

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005B5E8);

long _card_clear(long chan);

// SwCARD EvSpNEW event handler (new or unformatted card) depending on the current operation 8F4: read or write (2, 3,
// 6) aborts with error -3; for 1 sets -1 and, if formatting is in progress (8F8 = 5), moves it to state 6; for 1 and 4
// (after _card_clear) requests _card_info again; for the rest sets -2 and starts _card_clear (8F4 = 4)
// Обробник події SwCARD EvSpNEW (нова або неформатована карта) залежно від поточної операції 8F4: читання чи запис (2,
// 3, 6) скидає з помилкою -3; для 1 ставить -1 і, якщо йде форматування (8F8 = 5), переводить його в стан 6; для 1 і 4
// (після _card_clear) знову запитує _card_info; для решти ставить -2 і запускає _card_clear (8F4 = 4)
s32 MemCard_OnSwNewCard(void) {
    *(volatile s32*)(gMemCard + 0x11B0) = 0;
    *(volatile s32*)(gMemCard + 0x9A8) = 1;
    switch (*(volatile u32*)(gMemCard + 0x8F4)) {
        case 2:
        case 3:
        case 6:
            *(volatile s32*)(gMemCard + 0x900) = -3;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            *(volatile s32*)(gMemCard + 0x904) = 0;
            *(volatile s32*)(gMemCard + 0x9A4) = 1;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
        case 1:
            *(volatile s32*)(gMemCard + 0x900) = -1;
            if (*(volatile s32*)(gMemCard + 0x8F8) == 5) {
                *(volatile s32*)(gMemCard + 0x904) = 1;
                *(volatile s32*)(gMemCard + 0x8F8) = 6;
            } else {
                *(volatile s32*)(gMemCard + 0x8F8) = 0;
            }
        case 4:
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
        case 5:
        default:
            *(volatile s32*)(gMemCard + 0x900) = -2;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 4;
            *(volatile s32*)(gMemCard + 0x904) = 0;
            _card_clear(*(volatile s32*)(gMemCard + 0x8FC));
            break;
    }
    return 0;
}

// SwCARD EvSpTIMOUT handler: in state 0 decrements retry counter 0x9A8, and when it is exhausted, aborts the request
// with error -3 and sets the counter to 1; in other states aborts the request with error -3 at once.
// At the end calls _card_info for the channel from field 0x8FC. Same form as MemCard_OnSwError: _card_info in each
// branch, case 1–3 and 4–6 + default in two groups (this yields jump table 0..6)
// Обробник SwCARD EvSpTIMOUT: у стані 0 зменшує лічильник спроб 0x9A8, а коли він вичерпаний, скидає запит із помилкою
// -3 і ставить лічильник 1; в інших станах одразу скидає запит з помилкою -3. Наприкінці викликає _card_info для каналу
// з поля 0x8FC. Та сама форма, що й MemCard_OnSwError: _card_info у кожній гілці, case 1–3 і 4–6 + default — двома
// групами (так виходить таблиця переходів 0..6)
s32 MemCard_OnSwTimeout(void) {
    *(volatile s32*)(gMemCard + 0x11B0) = 0;
    *(volatile s32*)(gMemCard + 0x9A4) = 1;
    switch (*(volatile u32*)(gMemCard + 0x8F4)) {
        case 0:
            if (*(volatile s32*)(gMemCard + 0x9A8) > 0) {
                *(volatile s32*)(gMemCard + 0x9A8) = *(volatile s32*)(gMemCard + 0x9A8) - 1;
            } else {
                *(volatile s32*)(gMemCard + 0x900) = -3;
                *(volatile s32*)(gMemCard + 0x8F8) = 0;
                *(volatile s32*)(gMemCard + 0x8F4) = 0;
                *(volatile s32*)(gMemCard + 0x904) = 0;
                *(volatile s32*)(gMemCard + 0x9A8) = 1;
            }
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
        case 1:
        case 2:
        case 3:
            *(volatile s32*)(gMemCard + 0x900) = -3;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            *(volatile s32*)(gMemCard + 0x904) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
        case 4:
        case 5:
        case 6:
        default:
            *(volatile s32*)(gMemCard + 0x900) = -3;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            *(volatile s32*)(gMemCard + 0x904) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
    }
    RODATA_PAD(); // in the original TU the MemCard_OnSwError jump table is 8-aligned / у TU оригіналу таблиця переходів MemCard_OnSwError вирівняна на 8
    return 0;
}

// SwCARD EvSpERROR handler: in state 0 decrements retry counter 0x9A8, and when it is exhausted, aborts the request
// with error -3 and sets the counter to 1; in other states aborts the request with error -3 at once.
// At the end calls _card_info for the channel from field 0x8FC
// Обробник SwCARD EvSpERROR: у стані 0 зменшує лічильник спроб 0x9A8, а коли він вичерпаний, скидає запит із помилкою
// -3 і ставить лічильник 1; в інших станах одразу скидає запит з помилкою -3. Наприкінці викликає _card_info для каналу
// з поля 0x8FC
s32 MemCard_OnSwError(void) {
    *(volatile s32*)(gMemCard + 0x11B0) = 0;
    *(volatile s32*)(gMemCard + 0x9A4) = 1;
    switch (*(volatile u32*)(gMemCard + 0x8F4)) {
        case 0:
            if (*(volatile s32*)(gMemCard + 0x9A8) > 0) {
                *(volatile s32*)(gMemCard + 0x9A8) = *(volatile s32*)(gMemCard + 0x9A8) - 1;
            } else {
                *(volatile s32*)(gMemCard + 0x900) = -3;
                *(volatile s32*)(gMemCard + 0x8F8) = 0;
                *(volatile s32*)(gMemCard + 0x8F4) = 0;
                *(volatile s32*)(gMemCard + 0x904) = 0;
                *(volatile s32*)(gMemCard + 0x9A8) = 1;
            }
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
        case 1:
        case 2:
        case 3:
            *(volatile s32*)(gMemCard + 0x900) = -3;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            *(volatile s32*)(gMemCard + 0x904) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
        case 4:
        case 5:
        case 6:
        default:
            *(volatile s32*)(gMemCard + 0x900) = -3;
            *(volatile s32*)(gMemCard + 0x8F8) = 0;
            *(volatile s32*)(gMemCard + 0x8F4) = 0;
            *(volatile s32*)(gMemCard + 0x904) = 0;
            _card_info(*(volatile s32*)(gMemCard + 0x8FC));
            break;
    }
    return 0;
}

// Memory card VSync handler: if a request has been pending for over 60 frames, aborts it with error -3, then calls the
// previous handler
// Обробник VSync карти пам'яті: якщо запит очікує понад 60 кадрів, скидає його з помилкою -3, далі викликає попередній
// обробник
void MemCard_VSyncHandler(void) {
    if ((*(volatile u32*)(gMemCard + 0x11B0))++ >= 0x3D) {
        *(volatile s32*)(gMemCard + 0x11B0) = 0;
        *(volatile s32*)(gMemCard + 0x8F8) = 0;
        *(volatile s32*)(gMemCard + 0x8F4) = 0;
        *(volatile s32*)(gMemCard + 0x904) = 0;
        *(volatile s32*)(gMemCard + 0x900) = -3;
        *(volatile s32*)(gMemCard + 0x9A4) = 1;
        _card_info(*(volatile s32*)(gMemCard + 0x8FC));
    }
    {
        void (*fn)(void) = *(void (* P32 volatile*)(void))(gMemCard + 0x8CC);

        if (fn != NULL) {
            fn();
        }
    }
}

s32 OpenEvent(u32 desc, s32 spec, s32 mode, s32 (*func)(void));
s32 EnableEvent(s32 ev);

// Increments open counter 0x8C8; on the first call opens and enables eight memory card events:
// SwCARD (0xF4000001) and HwCARD (0xF0000011) with causes IOE, ERROR, TIMEOUT and NEW (gMemCard+0x8D4…0x8F0)
// Збільшує лічильник відкриттів 0x8C8; за першого виклику відкриває й вмикає вісім подій карти пам'яті:
// SwCARD (0xF4000001) і HwCARD (0xF0000011) з причинами IOE, ERROR, TIMEOUT і NEW (gMemCard+0x8D4…0x8F0)
void MemCard_OpenEvents(void) {
    if (*(s32*)(gMemCard + 0x8C8) == 0) {
        DisableInterrupts();
        *(s32*)(gMemCard + 0x8D4) = OpenEvent(0xF4000001, 4, 0x1000, MemCard_OnSwIoEnd);
        *(s32*)(gMemCard + 0x8D8) = OpenEvent(0xF4000001, 0x8000, 0x1000, MemCard_OnSwError);
        *(s32*)(gMemCard + 0x8DC) = OpenEvent(0xF4000001, 0x100, 0x1000, MemCard_OnSwTimeout);
        *(s32*)(gMemCard + 0x8E0) = OpenEvent(0xF4000001, 0x2000, 0x1000, MemCard_OnSwNewCard);
        *(s32*)(gMemCard + 0x8E4) = OpenEvent(0xF0000011, 4, 0x1000, MemCard_OnIoEnd);
        *(s32*)(gMemCard + 0x8E8) = OpenEvent(0xF0000011, 0x8000, 0x1000, MemCard_OnHwError);
        *(s32*)(gMemCard + 0x8EC) = OpenEvent(0xF0000011, 0x100, 0x1000, MemCard_OnHwTimeout);
        *(s32*)(gMemCard + 0x8F0) = OpenEvent(0xF0000011, 0x2000, 0x1000, MemCard_OnHwNewCard);
        EnableEvent(*(s32*)(gMemCard + 0x8D4));
        EnableEvent(*(s32*)(gMemCard + 0x8D8));
        EnableEvent(*(s32*)(gMemCard + 0x8DC));
        EnableEvent(*(s32*)(gMemCard + 0x8E0));
        EnableEvent(*(s32*)(gMemCard + 0x8E4));
        EnableEvent(*(s32*)(gMemCard + 0x8E8));
        EnableEvent(*(s32*)(gMemCard + 0x8EC));
        EnableEvent(*(s32*)(gMemCard + 0x8F0));
        EnableInterrupts();
    }
    *(s32*)(gMemCard + 0x8C8) += 1;
}

s32 DisableEvent(s32 ev);
s32 CloseEvent(s32 ev);

// Decrements open counter 0x8C8 and, when it reaches zero, disables and closes the eight memory card events
// (gMemCard+0x8D4…0x8F0)
// Зменшує лічильник відкриттів 0x8C8 і, коли той доходить до нуля, вимикає й закриває вісім подій карти пам'яті
// (gMemCard+0x8D4…0x8F0)
void MemCard_CloseEvents(void) {
    if (--*(s32*)(gMemCard + 0x8C8) == 0) {
        DisableInterrupts();
        DisableEvent(*(s32*)(gMemCard + 0x8D4));
        DisableEvent(*(s32*)(gMemCard + 0x8D8));
        DisableEvent(*(s32*)(gMemCard + 0x8DC));
        DisableEvent(*(s32*)(gMemCard + 0x8E0));
        DisableEvent(*(s32*)(gMemCard + 0x8E4));
        DisableEvent(*(s32*)(gMemCard + 0x8E8));
        DisableEvent(*(s32*)(gMemCard + 0x8EC));
        DisableEvent(*(s32*)(gMemCard + 0x8F0));
        CloseEvent(*(s32*)(gMemCard + 0x8D4));
        CloseEvent(*(s32*)(gMemCard + 0x8D8));
        CloseEvent(*(s32*)(gMemCard + 0x8DC));
        CloseEvent(*(s32*)(gMemCard + 0x8E0));
        CloseEvent(*(s32*)(gMemCard + 0x8E4));
        CloseEvent(*(s32*)(gMemCard + 0x8E8));
        CloseEvent(*(s32*)(gMemCard + 0x8EC));
        CloseEvent(*(s32*)(gMemCard + 0x8F0));
        EnableInterrupts();
    }
}

void func_8005DEE0(void) {
    if (*(s32*)(gMemCard + 0x8C4) == 0) {
        DisableInterrupts();
        *(void* P32*)(gMemCard + 0x8CC) = VSyncCallback(MemCard_VSyncHandler);
        EnableInterrupts();
    }
    *(s32*)(gMemCard + 0x8C4) += 1;
}

void func_8005DF4C(void) {
    if (--*(s32*)(gMemCard + 0x8C4) == 0) {
        DisableInterrupts();
        VSyncCallback(*(void* P32*)(gMemCard + 0x8CC));
        *(s32*)(gMemCard + 0x8CC) = 0;
        EnableInterrupts();
    }
}

void func_8005DFAC(void) {
    gMemCard = NULL;
}

s32 MemCard_StateSize(void) {
    return 0x11B8;
}

// Opens the memory card state in buffer `state` for port `port` (0 or 1) if it is not open yet: zeroes it, sets
// pointers to 16 pairs of name buffers (+0xC4 and +0x104, 0x80 each) and stores port × 16 in the first word. Returns
// state (nonzero) or 0
// Відкриває стан карти пам'яті в буфері state для порту port (0 або 1), якщо його ще не відкрито: обнуляє, ставить
// покажчики на 16 пар буферів назв (+0xC4 і +0x104 по 0x80) і записує в перше слово порт × 16. Повертає state (не нуль)
// або 0
s32 MemCard_OpenState(u32 port, u8* state) {
    u8* m;
    u32 i;

    if (gMemCard == NULL && port < 2) {
        gMemCard = state;
        bzero(gMemCard, MemCard_StateSize());
        for (i = 0; i < 16; i++) {
            ((u8* P32*)(gMemCard + 0x44))[i] = gMemCard + 0xC4 + i * 0x80;
            ((u8* P32*)(gMemCard + 0x84))[i] = gMemCard + 0x104 + i * 0x80;
        }
        m = gMemCard;
        *(s32*)m = port << 4;
        return (s32)m;
    } else {
        return 0;
    }
}

// Resets the memory card state (port from the first word of the state), installs the VSync handler and requests
// _card_info
// Скидає стан карти пам'яті (порт із першого слова стану), ставить обробник VSync і запитує _card_info
void MemCard_Start(void) {
    u8* m = gMemCard;
    s32 c = *(volatile s32*)m;

    *(volatile s32*)(m + 0x8F4) = 0;
    *(volatile s32*)(m + 0x8F8) = 0;
    *(u8* P32 volatile*)(m + 0x910) = NULL;
    *(volatile s32*)(m + 0x8FC) = c;
    *(volatile s32*)(m + 0x900) = -2;
    *(volatile s32*)(m + 0x904) = 0;
    *(volatile s32*)(m + 0x908) = 1;
    *(volatile s32*)(m + 0x90C) = 0;
    *(volatile s32*)(m + 0x994) = 0;
    *(volatile s32*)(m + 0x998) = 0;
    *(volatile s32*)(m + 0x9A0) = 3;
    *(volatile s32*)(m + 0x9AC) = 3;
    *(volatile s32*)(m + 0x9A8) = 1;
    *(volatile s32*)(m + 0x9A4) = 0;
    *(volatile s32*)(m + 0x11B0) = 0;
    bzero(m + 0x914, 0x80);
    bzero(gMemCard + 0x9B0, 0x800);
    func_8005DEE0();
    MemCard_OpenEvents();
    _card_info(*(s32*)(gMemCard + 0x8FC));
}

// Closes the card events and restores the previous VSync handler
// Закриває події карти й повертає попередній обробник VSync
void MemCard_Shutdown(void) {
    MemCard_CloseEvents();
    func_8005DF4C();
}

s32 func_8005E140(s32 port) {
    return *(s32*)(gMemCard + 0x900);
}

// Start of the gMemCard memory card state: status and two name strings for each of the 16 blocks
// Початок стану карти пам’яті gMemCard: стан і два рядки-назви для кожного з 16 блоків
typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 status[16]; // 1 — used, 2 — free / 1 — зайнятий, 2 — вільний
    /* 0x44 */ char* P32 name[16];
    /* 0x84 */ char* P32 title[16];
} McDir;

#define MC_STATUS(i) (((McDir*)gMemCard)->status[i])
#define MC_NAME(i) (((McDir*)gMemCard)->name[i])
#define MC_TITLE(i) (((McDir*)gMemCard)->title[i])

// Parses the card directory (0x80 frames from +0xA30): block 0 — "UNKNOWNA"; for blocks 1–15 checks the XOR sum of 127
// bytes (mismatch — frame type 0x53). Types 0xA0, 0xA1, 0xA3 — free block "Empty", 0x51 — used with the name from the
// frame (+0xA, 20 bytes) and "UNKNOWNB", the rest — used "UNKNOWNC"
// Розбирає каталог карти (кадри по 0x80 від +0xA30): блок 0 — «UNKNOWNA»; для блоків 1–15 перевіряє XOR-суму 127 байтів
// (не збіглася — тип кадру 0x53). Типи 0xA0, 0xA1, 0xA3 — вільний блок «Empty», 0x51 — зайнятий з назвою з кадру (+0xA,
// 20 байтів) і «UNKNOWNB», решта — зайнятий «UNKNOWNC»
void MemCard_ParseDir(void) {
    u8* f = gMemCard + 0xA30;
    u32 i;
    u32 k;
    u8 x;
    u8* p;

    MC_STATUS(0) = 1;
    strcpy(MC_NAME(0), "UNKNOWNA");
    strcpy(MC_TITLE(0), "UNKNOWNA");
    for (i = 1; i < 16; i++) {
        p = f;
        x = 0;
        for (k = 0; k < 0x7F; k++) {
            x ^= *p++;
        }
        if (*p != x) {
            f[0] = 0x53;
        }
        switch (f[0]) {
            case 0xA0:
            case 0xA1:
            case 0xA3:
                MC_STATUS(i) = 2;
                strcpy(MC_NAME(i), "Empty");
                strcpy(MC_TITLE(i), "Empty");
                break;
            case 0x51:
                MC_STATUS(i) = 1;
                Mem_Copy8(MC_NAME(i), f + 0xA, 0x14);
                strcpy(MC_TITLE(i), "UNKNOWNB");
                break;
            default:
                MC_STATUS(i) = 1;
                strcpy(MC_NAME(i), "UNKNOWNC");
                strcpy(MC_TITLE(i), "UNKNOWNC");
                break;
        }
        f += 0x80;
    }
}

#undef MC_STATUS
#undef MC_NAME
#undef MC_TITLE

#ifdef NON_MATCHING
// MemCard_StatusOk (ovl_f): 12 differences — in the original r is in a0 (ours in v1), hence -1 in v1 and the beq branch
// without inversion.
// Explicit return 1 / return r >= 0 in the -3 branch give the right structure; an inline tail, switch, u32 r — worse.
// Permuter (2026-10-30): the closest is only via new_var = 1 for all "return 1" (a hack); a result variable res — 21.
// 2026-12-13: tried (cc1 bench) `return a || b || c`, a switch for -2/-1, a result variable, goto to a shared return 1,
// an inline tail and an inline check with parameter r — structure or registers worse; the closest is as is — 12
// 2026-12-13 (3): the parameter as r (`s32 MemCard_StatusOk(s32 r) { s32 x = r; r = f(x);`) gives r in a0 in the second
// half, but adds move v1/a0 in the first (28); with a shared tail (if -3 {…} if -1 …) all registers are a0, as in the
// original, but the tail is merged (19); switch, result variable, else-if — 19–33 — 12
// Purpose: polls the memory card state (func_8005E140 — word gMemCard + 0x900); on -3 polls once more. Returns 1 if the
// state is -2, -1 or ≥ 0, otherwise 0 (other negative codes).
// Checked against asm 2026-12-14: the logic matches.
// MemCard_StatusOk (ovl_f): 12 розбіжностей — r в оригіналі в a0 (у нас v1), через це -1 у v1 і гілка beq без інверсії.
// Явні return 1 / return r >= 0 у гілці -3 дають правильну структуру; inline-хвіст, switch, u32 r — гірше. Permuter
// (2026-10-30): найближче — лише через new_var = 1 для всіх «return 1» (хак); змінна-результат res — 21.
// 2026-12-13: спробувано (cc1-стенд) `return a || b || c`, switch для -2/-1, змінну-результат, goto на спільний return
// 1, inline-хвіст і inline-перевірку з параметром r — структура або регістри гірші; найближче — як є — 12
// 2026-12-13 (3): параметр як r (`s32 MemCard_StatusOk(s32 r) { s32 x = r; r = f(x);`) дає r в a0 у другій половині,
// але додає move v1/a0 у першій (28); зі спільним хвостом (if -3 {…} if -1 …) регістри всі a0, як в оригіналі, але
// хвіст злитий (19); switch, змінна-результат, else-if — 19–33 — 12
// Призначення: опитує стан карти пам'яті (func_8005E140 — слово gMemCard + 0x900); на -3 опитує ще раз. Повертає 1,
// якщо стан -2, -1 або ≥ 0, інакше 0 (інші від'ємні коди).
// Звірено з asm 2026-12-14: логіка збігається.
s32 MemCard_StatusOk(s32 x) {
    s32 r = func_8005E140(x);

    if (r == -2) {
        return 1;
    }
    if (r == -3) {
        r = func_8005E140(x);
        if (r == -2) {
            return 1;
        }
        if (r == -1) {
            return 1;
        }
        return r >= 0;
    }
    if (r == -1) {
        return 1;
    }
    return r >= 0;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", MemCard_StatusOk);
#endif

// Starts formatting the card: builds an empty directory in the state (frame 0 with header "MC", 15 free frames, each
// with an XOR sum) and, if the card is not busy, queues operation 5 to write frames 1–15; 1 if the card is busy
// Починає форматування карти: будує в стані порожній каталог (кадр 0 із заголовком «MC», 15 вільних кадрів, у кожному
// XOR-сума) і, якщо карта не зайнята, ставить операцію 5 на запис кадрів 1–15; 1, якщо карта зайнята
s32 MemCard_StartFormat(void) {
    u8* m = gMemCard;
    u8* d = m + 0x9B0;
    u32 i;

    bzero(d, 0x800);
    for (i = 0; i < 16; i++) {
        u8 x;
        u8* q;
        u32 j;

        if (i == 0) {
            *(volatile u8*)(gMemCard + 0x9B0) = 'M';
            *(volatile u8*)(gMemCard + 0x9B1) = 'C';
        } else {
            d[i * 0x80] = 0xA0;
            *(u16*)(d + i * 0x80 + 8) = 0xFFFF;
        }
        x = 0;
        for (q = d + i * 0x80, j = 0; j < 0x7F; j++) {
            x ^= *q++;
        }
        *q = x;
    }
    if (MemCard_IsBusy()) {
        return 1;
    }
    {
        u8* s = gMemCard;

        *(s32*)(s + 0x998) = 1;
        *(s32*)(s + 0x99C) = 0xF;
        *(u8* P32*)(s + 0x910) = s + 0xA30;
        *(s32*)(s + 0x90C) = 0;
        *(s32*)(s + 0x994) = 0;
        *(s32*)(s + 0x9A4) = 0;
        *(s32*)(s + 0x11B4) = 0;
        *(s32*)(s + 0x8F8) = 5;
    }
    return 0;
}

// Number of the file called `name` on the card (if the card is ready, MemCard_StatusOk(1)); not found — 0
// Номер файлу з назвою name на карті (якщо карта готова, MemCard_StatusOk(1)); не знайдено — 0
s32 MemCard_FindFile(char* name) {
    u32 i;
    s32 r = 0;

    if (MemCard_StatusOk(1) != 0) {
        MemCard_ParseDir();
        for (i = 0; i < 16; i++) {
            if (((McState*)gMemCard)->used[i] == 1 && strcmp(name, ((McState*)gMemCard)->names[i]) == 0) {
                r = i;
                break;
            }
        }
    }
    return r;
}

// Starts reading file name from the card into buf (size bytes, in 128-byte frames; MemCard_BeginRead — operation 2,
// read).
// Returns the number of frames or 0
// (the path string in format D_8005B66C is built but not used afterwards)
// Запускає читання файлу name з карти в buf (size байтів, кадрами по 128; MemCard_BeginRead — операція 2, читання).
// Повертає кількість кадрів або 0
// (рядок шляху за форматом D_8005B66C будується, але далі не використовується)
s32 MemCard_ReadFile(u8* name, void* buf, u32 size) {
    char path[0x100];
    s32 r = 0;
    s32 n;
    u32 blocks;

    if (size != 0) {
        n = MemCard_FindFile((char*)name);
        if (n != 0) {
            sprintf(path, D_8005B66C, (u32)((McState*)gMemCard)->port >> 4, name);
            blocks = (size + 0x7F) >> 7;
            MemCard_BeginRead(n << 6, blocks, buf, r);
            if (MemCard_GetError() == 0) {
                r = blocks;
            }
        }
    }
    return r;
}

s32 func_8005E720(u32 i) {
    if (i < 16) {
        if (*(s32*)(gMemCard + (i << 2) + 4) == 0) {
            MemCard_ParseDir();
        }
        return *(s32*)(gMemCard + (i << 2) + 4);
    }
    return -1;
}

// First card block that starts a run of consecutive free (state 2) 8 KB blocks long enough for size bytes; 0 if none
// Перший блок карти, з якого починається низка вільних (стан 2) блоків по 8 КБ, достатня для size байтів; немає — 0
s32 MemCard_FindFreeRun(u32 size) {
    s32 r = 0;
    u32 n;
    u32 i;
    u32 j;

    MemCard_ParseDir();
    n = (size + 0x1FFF) >> 13;
    for (i = 0; i <= 16 - n; i++) {
        for (j = i; j < i + n; j++) {
            if (func_8005E720(j) != 2) {
                break;
            }
        }
        if (j == i + n) {
            r = i;
            break;
        }
    }
    return r;
}

// Memory card directory frame for slot k: marker 0x51, size 8 KB, end of chain 0xFFFF, name from src and an XOR sum in
// the last byte
// Кадр каталогу карти пам'яті для слота k: позначка 0x51, розмір 8 КБ, кінець ланцюжка 0xFFFF, назва з src і XOR-сума в
// останньому байті
void MemCard_BuildDirFrame(u8* src, s32 k) {
    u8* d = gMemCard + 0x9B0;
    u8* p;
    u8 x;
    u32 i;

    d += k * 128;
    bzero(d, 0x80);
    d[0] = 0x51;
    *(s32*)(d + 4) = 0x2000;
    *(u16*)(d + 8) = 0xFFFF;
    Mem_Copy8(d + 0xA, src, 0x14);
    x = 0;
    for (i = 0, p = d; i < 0x7F; i++) {
        x ^= *p++;
    }
    *p = x;
}

// Writes buf to file name: if it exists — MemCard_BeginWrite, otherwise creates an entry (MemCard_FindFreeRun by size,
// a directory frame) and MemCard_BeginCreate. Returns 0x2000 if there is no card error, otherwise 0
// Записує buf у файл name: наявний — MemCard_BeginWrite, інакше створює запис (MemCard_FindFreeRun за size, кадр
// каталогу) і MemCard_BeginCreate. Повертає 0x2000 без помилки карти, інакше 0
s32 MemCard_WriteFile(u8* name, void* buf, s32 size, s32 d) {
    char path[0x100];
    s32 r = 0;
    s32 n;

    sprintf(path, D_8005B66C, (u32)((McState*)gMemCard)->port >> 4, name);
    n = MemCard_FindFile((char*)name);
    if (n != 0) {
        MemCard_BeginWrite(n << 6, 0x40, buf, r);
        r = (MemCard_GetError() == 0) << 13;
    } else {
        n = MemCard_FindFreeRun(size);
        if (n != 0) {
            MemCard_BuildDirFrame(name, n);
            MemCard_BeginCreate(n << 6, 0x40, buf, 0);
            r = (MemCard_GetError() == 0) << 13;
        }
    }
    return r;
}

// Two checksums of save entry k (0x1DC bytes): a weighted sum and a XOR with shift
// Дві контрольні суми запису збереження k (0x1DC байтів): зважена сума і XOR зі зсувом
void Save_CalcChecksums(s32 k, s32* sum, s32* x) {
    u32 i = 0;
    s32 step = k + 1;
    s32 acc = 0;
    u8* p;

    *sum = 0;
    *x = 0;
    p = (u8*)gSaveFile + (k * 0x1E4 + 0x854);
    for (; i < 0x1DC; i++) {
        *sum += *p + i + acc;
        *x = ((*p++ ^ *x) << 1) + acc;
        acc += step;
    }
}

void func_8005EA54(void) {
    u32 i;

    for (i = 0; i < 10; i++) {
        Save_CalcChecksums(i, &gSaveFile->slots[i].sum, &gSaveFile->slots[i].xsum);
    }
}

// 1 if the checksums of entry k match; otherwise, with fix, clears the entry and sets 1 in it
// 1, якщо контрольні суми запису k збігаються; інакше з fix очищає запис і ставить у ньому 1
s32 Save_VerifyEntry(s32 k, s32 fix) {
    s32 a;
    s32 b;

    Save_CalcChecksums(k, &a, &b);
    if (gSaveFile->slots[k].sum == a && gSaveFile->slots[k].xsum == b) {
        return 1;
    }
    if (fix != 0) {
        u8* s;

        bzero((u8*)gSaveFile + (k * 0x1E4 + 0x854), 0x1E4);
        s = (u8*)gSaveFile + k * 0x1E4;
        *(s32*)(s + 0x854) = 1;
    }
    return 0;
}

// Default save state: zeroes the buffer, copies the default data and marks ten entries
// Типовий стан збереження: обнуляє буфер, копіює типові дані й позначає десять записів
void Save_InitDefault(void) {
    s32 i;
    u8* m;

    gSaveFile = (SaveFile*)gSaveFileBuf;
    bzero(gSaveFileBuf, 0x2D7C);
    gSaveFile->cardRes = -0x2A;
    Mem_Copy32(gSaveFile->hdr, D_80080E8C, 0x200);
    m = (u8*)gSaveFile;
    for (i = 0; i < 10; i++) {
        *(s32*)(m + i * 0x1E4 + 0x854) = 1;
    }
    MemCard_OpenState(0, gSaveFile->mcState);
}

void func_8005EC08(void) {
    func_8005DFAC();
}

extern s32 D_80088C4C;
void func_8005F1DC(void);
extern s32 D_8008108C;
extern s32 D_80081090;
extern s32 D_80081094;
extern s32 D_80099548;

// Memory card operation step: a != 0 starts operation a (D_80099548) with three retries; while flag D_8008108C is set,
// calls func_8005F1DC and writes a to gSaveFile + 8. Otherwise, on a card error, repeats func_8005F1DC while retries
// remain, and when there are none or the card is free, sets code -2 at gSaveFile + 0x10, state 4/5 (error) or 8/9 (for
// operation 0x11 — 5 and 9) at +8 and finishes the operation (D_80081090 = 1)
// Крок операції з картою пам'яті: a != 0 починає операцію a (D_80099548) з трьома повторами; поки прапорець D_8008108C
// стоїть, викликає func_8005F1DC і пише a в gSaveFile + 8. Інакше за помилки карти повторює func_8005F1DC, поки є
// спроби, а коли їх немає чи карта вільна — ставить у gSaveFile + 0x10 код -2, у +8 стан 4/5 (помилка) чи 8/9 (для
// операції 0x11 — 5 і 9) і завершує операцію (D_80081090 = 1)
void MemCard_StepOp(s32 a) {
    if (a != 0) {
        D_8008108C = 1;
        D_80081090 = 0;
        D_80081094 = 3;
        D_80099548 = a;
    } else if (D_8008108C == 0) {
        goto check;
    }
    func_8005F1DC();
    D_80088C4C = 0;
    D_8008108C = 0;
    gSaveFile->state = a;
    return;
check:
    if (MemCard_GetError() != 0) {
        if (D_80081094 != 0) {
            D_80081094--;
            func_8005F1DC();
            return;
        }
        gSaveFile->cardRes = -2;
        if (D_80099548 == 0x11) {
            gSaveFile->state = 5;
        } else {
            gSaveFile->state = 4;
        }
    } else {
        if (func_8005CE20() != 0) {
            return;
        }
        gSaveFile->cardRes = -2;
        if (D_80099548 == 0x11) {
            gSaveFile->state = 9;
        } else {
            gSaveFile->state = 8;
        }
    }
    D_80088C4C = 0;
    D_80081090 = 1;
    D_8008108C = 0;
    D_80081094 = 0;
}

extern s32 D_80081098;
extern s32 D_8008109C;
extern s32 D_800810A0;

// Memory card format step (like MemCard_StepOp): a != 0 starts it with five attempts. While flag D_80081098 is set: if
// func_8005E140(0) gives -1 and attempts remain — MemCard_StartFormat (success — state 0x10, failure — one attempt
// less), otherwise finishes with state 6. Without the flag: result -3 — error -2 and state 6; -6, -1, -5 — nothing; the
// rest — error -2 and state 0x15
// Крок форматування карти пам'яті (як MemCard_StepOp): a != 0 починає його з п'ятьма спробами. Поки прапорець
// D_80081098 стоїть: якщо func_8005E140(0) дає -1 і спроби є — MemCard_StartFormat (успіх — стан 0x10, невдача — на
// одну спробу менше), інакше завершує зі станом 6. Без прапорця: результат -3 — помилка -2 і стан 6; -6, -1, -5 —
// нічого; решта — помилка -2 і стан 0x15
void MemCard_StepFormat(s32 a) {
    s32 r;

    if (a != 0) {
        D_80081098 = 1;
        D_8008109C = 0;
        D_800810A0 = 5;
    } else if (D_80081098 == 0) {
        goto check;
    }
    if (func_8005E140(0) == -1 && D_800810A0 != 0) {
        if (MemCard_StartFormat() == 0) {
            D_80081098 = 0;
            D_80088C4C = 0;
            gSaveFile->state = 0x10;
        } else {
            D_800810A0--;
        }
    } else {
        D_8008109C = 1;
        D_80081098 = 0;
        D_800810A0 = 0;
        D_80088C4C = 0;
        gSaveFile->state = 6;
    }
    return;
check:
    r = func_8005E140(0);
    if (r == -3) {
        D_8008109C = 1;
        D_800810A0 = 0;
        D_80088C4C = 0;
        D_80081098 = 0;
        gSaveFile->cardRes = -2;
        gSaveFile->state = 6;
    } else if (r != -6 && r != -1 && r != -5) {
        D_8008109C = 1;
        D_800810A0 = 0;
        D_80088C4C = 0;
        D_80081098 = 0;
        gSaveFile->cardRes = -2;
        gSaveFile->state = 0x15;
    }
}

void MemCard_SaveFileBuf(void);
// Polls the memory card in port 0 (func_8005E140) and, if the state changed relative to gSaveFile + 0x10, updates flags
// 0–6 of gSaveFile: [0] — card present (1) / new or unformatted (2) / absent (0); for a working card looks up the save
// file: found after state -4 — verifies ten entries (corrupted — [6] = 1), otherwise reads the file; not found — there
// is space ([5]) or not ([4]).
// Returns byte [0]
// Опитує карту пам'яті в порту 0 (func_8005E140) і, якщо стан змінився щодо gSaveFile + 0x10, оновлює прапорці 0–6
// gSaveFile: [0] — карта є (1) / нова чи не відформатована (2) / немає (0); для робочої карти шукає файл збереження:
// знайдено після стану -4 — перевіряє десять записів (зіпсовані — [6] = 1), інакше читає файл; не знайдено — є місце
// ([5]) чи ні ([4]).
// Повертає байт [0]
u8 func_8005EEF8(void) {
    s32 r = func_8005E140(0);
    s32 bad;
    s32 i;

    if (r != gSaveFile->cardRes) {
        if (r == -3) {
            gSaveFile->card[0] = 0;
            gSaveFile->card[1] = 0;
            gSaveFile->card[2] = 0;
            gSaveFile->card[3] = 0;
            gSaveFile->card[4] = 0;
            gSaveFile->card[5] = 0;
        } else if (r == -2 || r == -4 || r == -5 || r == -6) {
            gSaveFile->card[0] = 2;
            gSaveFile->card[1] = 0;
            gSaveFile->card[2] = 0;
            gSaveFile->card[3] = 0;
            gSaveFile->card[4] = 0;
            gSaveFile->card[5] = 0;
        } else if (r == -1) {
            gSaveFile->card[0] = 1;
            gSaveFile->card[1] = 0;
            gSaveFile->card[2] = 0;
            gSaveFile->card[3] = 0;
            gSaveFile->card[4] = 0;
            gSaveFile->card[5] = 0;
        } else if (r >= 0) {
            gSaveFile->card[0] = 1;
            gSaveFile->card[1] = 0;
            gSaveFile->card[2] = 1;
            gSaveFile->card[3] = 0;
            gSaveFile->card[4] = 0;
            gSaveFile->card[5] = 0;
            if (MemCard_FindFile((char*)D_8005B678) != 0) {
                if (gSaveFile->cardRes == -4) {
                    bad = 0;
                    for (i = 0; i < 10; i++) {
                        if (Save_VerifyEntry(i, 1) == 0) {
                            bad = 1;
                        }
                    }
                    if (bad) {
                        gSaveFile->card[6] = 1;
                    }
                    gSaveFile->card[1] = 1;
                    gSaveFile->card[2] = 1;
                    gSaveFile->card[3] = 1;
                    gSaveFile->card[4] = 0;
                    gSaveFile->card[5] = 1;
                } else {
                    gSaveFile->card[0] = 2;
                    MemCard_SaveFileBuf();
                }
            } else if (MemCard_FindFreeRun(0x1E4) != 0) {
                gSaveFile->card[5] = 1;
            } else {
                gSaveFile->card[4] = 1;
            }
        } else {
            gSaveFile->card[0] = 0;
            gSaveFile->card[1] = 0;
            gSaveFile->card[2] = 0;
            gSaveFile->card[3] = 0;
            gSaveFile->card[4] = 0;
            gSaveFile->card[5] = 0;
        }
        gSaveFile->cardRes = r;
    }
    return gSaveFile->card[0];
}

void func_8005F158(void) {
    Save_InitDefault();
    MemCard_Start();
}

void func_8005F180(void) {
    MemCard_Shutdown();
    func_8005EC08();
}

// Save file on the card: 0x1B24 bytes from buffer gSaveFile + 0x20
// Файл збереження на карті: 0x1B24 байти з буфера gSaveFile + 0x20
void MemCard_SaveFileBuf(void) {
    MemCard_ReadFile(D_8005B678, gSaveFile->hdr, 0x1B24);
}

void func_8005F1DC(void) {
    func_8005EA54();
    MemCard_WriteFile(D_8005B678, gSaveFile->hdr, 0x1B24, 0);
}

extern s32 D_80088C4C;

// Polls the card (func_8005EEF8) and by its state (bytes 0–6 of gSaveFile) chooses the next save menu state
// (s16 at gSaveFile + 8), resetting frame counter D_80088C4C; in states 4–9 and 0x19 changes nothing
// Опитує карту (func_8005EEF8) і за її станом (байти 0–6 gSaveFile) вибирає наступний стан меню збереження
// (s16 у gSaveFile + 8), скидаючи лічильник кадрів D_80088C4C; у станах 4–9 і 0x19 нічого не змінює
void SaveMenu_PollCard(void) {
    s16 st;
    u8* p;

    func_8005EEF8();
    st = gSaveFile->state;
    if ((u16)(st - 4) < 3 || st == 8 || st == 7 || st == 9 || st == 0x19) {
        return;
    }
    if ((st == 0x17 || st == 3) && gSaveFile->card[0] == 1) {
        return;
    }
    p = (u8*)gSaveFile;
    if (p[1] == 1) {
        if (p[6] == 1) {
            p[6] = 0;
            D_80088C4C = 0;
            gSaveFile->state = 0x17;
            return;
        }
        *(s16*)(p + 8) = 0xF;
        D_80088C4C = 0;
    } else if (p[0] == 0) {
        *(s16*)(p + 8) = 0x16;
        D_80088C4C = 0;
    } else if (p[0] == 2) {
        *(s16*)(p + 8) = 0x15;
        D_80088C4C = 0;
    } else if (p[2] == 0) {
        *(s16*)(p + 8) = 1;
        D_80088C4C = 0;
    } else if (p[4] == 1) {
        *(s16*)(p + 8) = 0x14;
        D_80088C4C = 0;
    } else {
        *(s16*)(p + 8) = 2;
        D_80088C4C = 0;
    }
}

void func_800623F8(void);
void func_80062420(void);
// Starts a stream from file a: b selects the mode (func_800623F8 or func_80062420), Strm_Setup sets up CD reading
// (always returns 1); with c it also prepares SPU voices and interrupts (SndRing_Init), then Strm_ParseBlocks
// Запускає потік із файлу a: b вибирає режим (func_800623F8 чи func_80062420), Strm_Setup налаштовує читання з CD
// (завжди повертає 1); з c ще й готує SPU-голоси та переривання (SndRing_Init), далі Strm_ParseBlocks
s32 Strm_Start(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g, s32 h, s32 k) {
    s32 ok = 1;
    s32 n;

    if (b == 0) {
        func_800623F8();
    } else {
        func_80062420();
    }
    if (Strm_Setup(D_800810AC, func_800602EC, a, k, 0x800) == 0) {
        return ok;
    }
    if (c != 0) {
        ok = SndRing_Init(D_800810B0, 0x400000, D_800810B4, 0x800000, D_800810B8, f, 1);
    }
    if (ok != 0) {
        n = g * h;
        Strm_WaitData(&n);
        Strm_ParseBlocks(d, e, c, b, 0);
    }
    return ok;
}

// Animated texture queue entry (6 each in D_8009C2F8 and D_8009C3D0)
// Запис черги анімованих текстур (по 6 у D_8009C2F8 і D_8009C3D0)
typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ s32 kind;
    /* 0x0C */ s32 active;
    /* 0x10 */ s32 frame;
    /* 0x14 */ u8 pad14[8];
    /* 0x1C */ s32 x;
    /* 0x20 */ s32 y;
} AnimTex;

extern AnimTex D_8009C2F8[6];
extern AnimTex D_8009C3D0[6];

void SndBlk_CopyToRing(u8* p);

#define BSWAP32(v) ((v) >> 24 | ((v) >> 8 & 0xFF00) | ((v) & 0xFF00) << 8 | (v) << 24)

void Strm_StartSound(void);
void func_800602D4(void);
void StrmBlk_CopyToRing(u8* p);
void Strm_Consume(s32 n);
// Parses stream blocks: a header of big-endian tag and size, followed by data. Sound ('Ad1x', 'ad1x', 'ad2x' —
// SndBlk_CopyToRing, 'au0x' — StrmBlk_CopyToRing) is handled only if c != 0, 'VLC0' rebuilds the VLC tables, the rest
// is skipped.
// On a video frame ('MDEC', 'MDC2') queues it into D_8009C3D0 (kind 0, or 2 if e != 0) with coordinates a, b, for e ==
// 1 and c != 0 calls Strm_StartSound, then func_800602D4 and returns the frame size. 0 if the stream has ended
// Розбирає блоки потоку: заголовок із big-endian тегу й розміру, далі дані. Звук ('Ad1x', 'ad1x', 'ad2x' —
// SndBlk_CopyToRing, 'au0x' — StrmBlk_CopyToRing) обробляє лише за c != 0, 'VLC0' перебудовує таблиці VLC, решту
// пропускає.
// На кадрі відео ('MDEC', 'MDC2') ставить його в чергу D_8009C3D0 (вид 0, а за e != 0 — 2) з координатами a, b, для e
// == 1 і c != 0 викликає Strm_StartSound, далі func_800602D4 і повертає розмір кадру. 0, якщо потік скінчився
s32 Strm_ParseBlocks(s32 a, s32 b, s32 c, s32 d, s32 e) {
    s32 done = 0;
    s32 n;
    u32* h;
    u8* p;
    u32 tag;
    u32 size;

    for (;;) {
        n = 8;
        h = (u32*)Strm_WaitData(&n);
        if (h == NULL || n == 0) {
            return 0;
        }
        tag = BSWAP32(h[0]);
        size = BSWAP32(h[1]);
        if (size < 0x4400) {
            n = size;
            p = Strm_WaitData(&n);
            if (p == NULL || n == 0) {
                return 0;
            }
            switch (tag) {
            case 0x564C4330: // 'VLC0'
                Vlc_Build((s32)(p + 8));
                Strm_Consume(n);
                break;
            case 0x41643130: // 'Ad10'
            case 0x41643131:
            case 0x61643130: // 'ad10'
            case 0x61643131:
            case 0x61643230: // 'ad20'
            case 0x61643231:
                if (c != 0) {
                    SndBlk_CopyToRing(p);
                }
                Strm_Consume(n);
                break;
            case 0x61753030: // 'au00'
            case 0x61753031:
                if (c != 0) {
                    StrmBlk_CopyToRing(p);
                }
                Strm_Consume(n);
                break;
            case 0x4D444543: // 'MDEC'
            case 0x4D444332: // 'MDC2'
                done = 1;
                if (e == 0) {
                    if (D_8009C2F4 < 6) {
                        D_8009C3D0[D_8009C2F4].id = (s32)p;
                        D_8009C3D0[D_8009C2F4].kind = 0;
                        D_8009C3D0[D_8009C2F4].active = d;
                        D_8009C3D0[D_8009C2F4].x = a;
                        D_8009C3D0[D_8009C2F4].y = b;
                        D_8009C3D0[D_8009C2F4].frame = n;
                        D_8009C2F4++;
                    }
                } else {
                    if (D_8009C2F4 < 6) {
                        D_8009C3D0[D_8009C2F4].id = (s32)p;
                        D_8009C3D0[D_8009C2F4].kind = 2;
                        D_8009C3D0[D_8009C2F4].active = d;
                        D_8009C3D0[D_8009C2F4].x = a;
                        D_8009C3D0[D_8009C2F4].y = b;
                        D_8009C3D0[D_8009C2F4].frame = n;
                        D_8009C2F4++;
                    }
                }
                if (e == 1 && c != 0) {
                    Strm_StartSound();
                }
                func_800602D4();
                break;
            default:
                n = 4;
                Strm_Consume(n);
                break;
            }
            if (done == 1) {
                return n;
            }
        } else {
            n = 4;
            Strm_Consume(n);
        }
    }
}

void Strm_StopPlayback(s32 a) {
    if (a != 0) {
        StrmSnd_Stop();
    }
    func_8006239C();
    func_8005F9B0();
    CdRead_Resume();
}

s32 Strm_BufSize(s32 a, s32 b, s32 c);
s32 func_80062438(void);

// Allocates streaming video and sound buffers (only missing ones: frame 0x2FD00, func_80062438, ring 0x40×0x4400,
// func_80060D0C), prepares VLC (Vlc_Init) and sets SPU addresses 0xFFB0 and 0x47FB0; if all are present — func_8005F9B0
// and 1, otherwise func_8005F9D8 and 0
// Виділяє буфери потокового відео й звуку (лише відсутні: кадр 0x2FD00, func_80062438, кільце 0x40×0x4400,
// func_80060D0C), готує VLC (Vlc_Init) і задає адреси SPU 0xFFB0 і 0x47FB0; якщо все є — func_8005F9B0 і 1, інакше
// func_8005F9D8 і 0
s32 Movie_AllocBuffers(void) {
    if (D_800810A4 == 0) {
        D_800810A4 = (s32)Mem_Alloc(0x2FD00, 0);
    }
    if (D_800810A8 == 0) {
        D_800810A8 = (s32)Mem_Alloc(func_80062438(), 0);
    }
    if (D_800810AC == 0) {
        D_800810AC = (s32)Mem_Alloc(Strm_BufSize(0x40, 0x4400, 2), 0);
    }
    if (D_800810B0 == 0) {
        D_800810B0 = (s32)Mem_Alloc(func_80060D0C(), 0);
    }
    Vlc_Init();
    if (D_800810B4 == 0) {
        D_800810B4 = 0xFFB0;
    }
    if (D_800810B8 == 0) {
        D_800810B8 = 0x47FB0;
    }
    if (D_800810A4 != 0 && D_800810A8 != 0 && D_800810AC != 0 && D_800810B0 != 0 && D_800810B4 != 0 && D_800810B8 != 0) {
        func_8005F9B0();
        return 1;
    }
    func_8005F9D8();
    return 0;
}

void func_8005F9B0(void) {
    Vlc_Build(0);
    func_8004D7B4(0);
}

void func_8005F9D8(void) {
    if (D_800810B8 != 0) {
        SpuFree(D_800810B8);
    }
    if (D_800810B4 != 0) {
        SpuFree(D_800810B4);
    }
    D_800810B8 = 0;
    D_800810B4 = 0;
    Vlc_Free();
    if (D_800810B0 != 0) {
        Mem_Free((void*)(u32)D_800810B0);
    }
    if (D_800810AC != 0) {
        Mem_Free((void*)(u32)D_800810AC);
    }
    if (D_800810A8 != 0) {
        Mem_Free((void*)(u32)D_800810A8);
    }
    if (D_800810A4 != 0) {
        Mem_Free((void*)(u32)D_800810A4);
    }
    D_800810B0 = 0;
    D_800810AC = 0;
    D_800810A8 = 0;
    D_800810A4 = 0;
}

void func_8005FABC(s32 a) {
    Movie_AllocBuffers();
    Movie_Init(D_800810A8, D_800810A4, D_800810A4 + 0xF000, D_800810A4 + 0x1E000, D_800810A4 + 0x2D000, a);
}

void func_8005FB1C(void) {
    func_8005F9D8();
    func_80062440();
}

s32 func_8005FB44(u32 x) {
    s32 r = 0;
    s32 m = gSndRing->rateMode;

    if (m != 0) {
        if (m == 1) {
            r = (s64)x * 0x40 / 0x3F;
        }
    } else if (gSndRing->pitch == 0x800) {
        r = (s64)x * 0x14D0 / 0x1117;
    } else {
        r = (s64)x * 0x6D440 / 0x82BA3;
    }
    return r;
}

// Writes 0x300 bytes of ADPCM into slot frame & 3 of channel c's ring (0 or 1; after channel 1 frame increments).
// All blocks get the "repeat" flag (2), the first block of slot 0 also loop start (6),
// the last block of slot 3 loop end (3), so the four slots play in a loop. b is stored in last[slot]
// Пише 0x300 байтів ADPCM у слот frame & 3 кільця каналу c (0 чи 1; після каналу 1 frame зростає).
// Усі блоки дістають прапорець «повтор» (2), перший блок слота 0 — ще й початок циклу (6), останній блок слота 3 —
// кінець циклу (3), тож чотири слоти грають по колу. b запам'ятовує в last[слот]
void SndRing_Write(u8* buf, s32 b, s32 c) {
    s32 addr;
    SndRing* s;
    u32 i;

    for (i = 0; i < 0x300; i += 16) {
        buf[i + 1] = 2;
    }
    if ((gSndRing->frame & 3) == 0) {
        buf[1] = 6;
    } else if (((gSndRing->frame + 1) & 3) == 0) {
        buf[0x2F1] = 3;
    }
    s = gSndRing;
    s->last[s->frame & 3] = b;
    addr = s->base[c] + (s->frame & 3) * 0x300;
    if (c == 1) {
        s->frame++;
    }
    SpuSetTransferMode(0);
    SpuSetTransferStartAddr(addr);
    SpuWrite(buf, 0x300);
}

void func_8005FCE8(void) {
    SndRing* s = gSndRing;

    if (s->xfer == 1) {
        SndRing_Write(s->pendBuf, s->pendPos, 1);
        gSndRing->xfer = 2;
    } else if (s->xfer == 2) {
        s->xfer = 0;
        if (s->advance != 0) {
            s->pos += 0x300;
            s->advance = 0;
        }
    }
}

// If more than n bytes are ready in the stream ring and it is not busy, returns the current read address in channel 0's
// buffer, otherwise NULL. The variable r with else is needed to match: without it the remainder of the division ends up
// in a different register.
// Якщо в кільці потоку готово більше n байтів і воно не зайняте, повертає адресу поточного читання в буфері каналу 0,
// інакше NULL. Змінна r з else потрібна для збігу: без неї залишок від ділення потрапляє в інший регістр.
u8* SndRing_PeekCh0(u32 n) {
    SndRing* s = gSndRing;
    u8* r;

    if (n < s->end - s->pos && s->busy == 0) {
        r = &s->data[0][s->pos % 0x3C00];
    } else {
        r = NULL;
    }
    return r;
}

// The same for channel 1
// Те саме для каналу 1
u8* SndRing_PeekCh1(u32 n) {
    SndRing* s = gSndRing;
    u8* r;

    if (n < s->end - s->pos && s->busy == 0) {
        r = &s->data[1][s->pos % 0x3C00];
    } else {
        r = NULL;
    }
    return r;
}

// SPU interrupt handler for the gSndRing stream: when channel 1 is free (xfer == 0) and fewer than 6 frames are
// buffered, takes the next 0x300 bytes (or silence from ring) and writes them to channel 0; on even ticks updates
// position playPos from last[] and moves the IRQ address to the next half slot (step 0x180)
// Обробник переривання SPU для потоку gSndRing: коли канал 1 вільний (xfer == 0) і запас кадрів менший за 6, бере
// наступні 0x300 байтів (або тишу з ring) і пише в канал 0; на парних тактах оновлює позицію playPos за last[] і
// переставляє адресу IRQ на наступну половину слота (крок 0x180)
void Strm_SpuIrq(void) {
    u8* a;
    s32 k;

    if (gSndRing->playing != 0) {
        SpuSetIRQ(0);
        SpuSetIRQCallback(NULL);
        if (gSndRing->xfer == 0 && gSndRing->frame * 2 - gSndRing->irqCount < 6) {
            a = SndRing_PeekCh0(0x300);
            if (a != NULL) {
                u8* b = SndRing_PeekCh1(0x300);
                gSndRing->hasData = 1;
                gSndRing->advance = 1;
                gSndRing->xfer = 1;
                gSndRing->pendBuf = b;
                gSndRing->pendPos = gSndRing->writePos;
                SndRing_Write(a, gSndRing->writePos, 0);
                gSndRing->writePos += 0x300;
            } else {
                gSndRing->hasData = 0;
                gSndRing->advance = 0;
                gSndRing->xfer = 1;
                gSndRing->pendBuf = gSndRing->ring;
                gSndRing->pendPos = 0;
                SndRing_Write(gSndRing->ring, 0, 0);
            }
        }
        if (!(gSndRing->irqCount & 1)) {
            k = gSndRing->last[(gSndRing->irqCount >> 1) & 3];
            if (k != 0) {
                gSndRing->playPos = func_8005FB44(k);
            }
        }
        gSndRing->irqCount += 1;
        SpuSetIRQAddr(gSndRing->base[0] + (gSndRing->irqCount & 7) * 0x180);
        SpuSetIRQCallback(Strm_SpuIrq);
        SpuSetIRQ(1);
    }
}

// SPU master volume and parameters of voice voice; volume only in the left or right channel,
// depending on which voice is stored in gSndRing->voice[0] / voice[1]
// Головна гучність SPU і параметри голосу voice; гучність лише в лівому чи правому каналі,
// залежно від того, який голос записано в gSndRing->voice[0] / voice[1]
void Spu_SetupVoice(s32 voice, s32 addr, s32 pitch) {
    SpuVoiceAttr v;
    SpuCommonAttr c;

    c.mask = 3;
    c.mvol.left = 0x3FFF;
    c.mvol.right = 0x3FFF;
    SpuSetCommonAttr(&c);
    v.voice = voice;
    v.mask = 0xFF93;
    v.volume.left = (voice == gSndRing->voice[0]) ? 0x2400 : 0;
    v.volume.right = (voice == gSndRing->voice[1]) ? 0x2400 : 0;
    v.pitch = pitch;
    v.addr = addr;
    v.a_mode = 1;
    v.s_mode = 1;
    v.r_mode = 3;
    v.ar = 0;
    v.dr = 0;
    v.sr = 0;
    v.rr = 0;
    v.sl = 0xF;
    SpuSetVoiceAttr(&v);
}

void func_800600F8(void) {
#ifdef PC_PORT // the VSync callback is set before gSndRing is allocated: on PS1 NULL->ticking reads 0 from kernel RAM / колбек VSync ставлять раніше, ніж виділяють gSndRing: на PS1 NULL->ticking читає 0 з RAM ядра
    if (gSndRing == NULL) {
        return;
    }
#endif
    if (gSndRing->ticking != 0) {
        gSndRing->playPos += 0x100;
        gSndRing->ticks += 1;
    }
}

// Starts gSndRing stream sound: if it is not playing yet (playing == 0), takes 0x300 bytes three times
// (SndRing_PeekCh0/SndRing_PeekCh1, or from ring when there is no data), writes them with SndRing_Write to channel 0
// and waits until xfer becomes zero; then sets playing = 1 and calls Strm_SpuIrq. At the end disables reverb on both
// voices (result in reverb[]) and keys them on
// Запускає звук потоку gSndRing: якщо він ще не грає (playing == 0), тричі бере 0x300 байтів
// (SndRing_PeekCh0/SndRing_PeekCh1, а коли даних немає — з ring), пише їх SndRing_Write у канал 0 і чекає, поки xfer
// обнулиться; далі ставить playing = 1 і викликає Strm_SpuIrq. Наприкінці вимикає реверберацію обох голосів (результат
// — у reverb[]) і вмикає їх
void Strm_StartSound(void) {
    u32 i;
    u8* a;
    u8* b;

    if (gSndRing->playing == 0) {
        gSndRing->writePos = 0x300;
        for (i = 0; i < 3; i++) {
            a = SndRing_PeekCh0(0x300);
            if (a != NULL) {
                b = SndRing_PeekCh1(0x300);
            } else {
                a = gSndRing->ring;
                b = a;
            }
            gSndRing->xfer = 1;
            gSndRing->advance = 1;
            gSndRing->pendBuf = b;
            gSndRing->pendPos = 1;
            SndRing_Write(a, gSndRing->writePos, 0);
            gSndRing->writePos += 0x300;
            while (gSndRing->xfer != 0) {
                PORT_SPIN();
            }
        }
        gSndRing->xfer = 3;
        gSndRing->playing = 1;
        Strm_SpuIrq();
        gSndRing->xfer = 0;
    }
    gSndRing->reverb[0] = SpuSetReverbVoice(0, gSndRing->voice[0]);
    gSndRing->reverb[1] = SpuSetReverbVoice(0, gSndRing->voice[1]);
    SpuSetKey(1, gSndRing->voice[0] | gSndRing->voice[1]);
}

void func_800602BC(s32 a) {
    gSndRing->rateMode = a;
}

void func_800602D4(void) {
    gSndRing->ticking = 1;
}

void func_800602EC(void) {
    gSndRing->ticking = 0;
}

// Copies sound block p ('ad…' with a 0x10-byte header, otherwise 0xC) into the gSndRing ring: data size is the
// big-endian word +4 minus the header; for stereo ('ad2') half per channel. Waits until space frees up in the ring
// (0x3C00 bytes per channel) and copies the data (Mem_Copy32) to position unk4 % 0x3C00 of channels +0x10 and +0x3C10
// (wrapping around the ring end; mono — the same data into both channels); unk4 += written
// Копіює блок звуку p ('ad…' із заголовком 0x10 байтів, інакше 0xC) у кільце gSndRing: розмір даних — big-endian слово
// +4 мінус заголовок; для стерео ('ad2') половина на канал. Чекає, поки в кільці (0x3C00 байтів на канал) звільниться
// місце, і копіює дані (Mem_Copy32) у позицію unk4 % 0x3C00 каналів +0x10 і +0x3C10 (з переходом через кінець кільця;
// моно — ті самі дані в обидва канали); unk4 += записане
void SndBlk_CopyToRing(u8* p) {
    u32 tag;
    s32 stereo;
    u32 n;
    u32 k;
    u8* a;
    u8* b;
    SndRing* s;
    s32 lo;

    tag = BSWAP32(*(u32*)p);
    stereo = (tag & 0xFFFFFF00) == 0x61643200;
    if ((tag & 0xFFFF0000) == 0x61640000) {
        a = p + 0x10;
        n = BSWAP32(*(u32*)(p + 4)) - 0x10;
    } else {
        a = p + 0xC;
        n = BSWAP32(*(u32*)(p + 4)) - 0xC;
    }
    if (stereo) {
        n >>= 1;
        b = a + n;
    } else {
        b = a;
    }
    s = gSndRing;
    do {
        lo = s->end - 0x3C00;
        PORT_SPIN();
    } while ((u32)(s->pos - lo) < n);
    k = 0x3C00 - gSndRing->end % 0x3C00;
    if (k >= n) {
        Mem_Copy32(&gSndRing->data[0][gSndRing->end % 0x3C00], a, n);
        if (stereo) {
            Mem_Copy32(&gSndRing->data[1][gSndRing->end % 0x3C00], b, n);
        } else {
            Mem_Copy32(&gSndRing->data[1][gSndRing->end % 0x3C00], a, n);
        }
    } else {
        Mem_Copy32(&gSndRing->data[0][gSndRing->end % 0x3C00], a, k);
        Mem_Copy32(gSndRing->data[0], a + k, n - k);
        if (stereo) {
            Mem_Copy32(&gSndRing->data[1][gSndRing->end % 0x3C00], b, k);
            Mem_Copy32(gSndRing->data[1], b + k, n - k);
        } else {
            Mem_Copy32(&gSndRing->data[1][gSndRing->end % 0x3C00], a, k);
            Mem_Copy32(gSndRing->data[1], a + k, n - k);
        }
    }
    gSndRing->end += n;
}

void func_8006066C(u8* dst, u8* src, u32 n) {
    u32 i;

    for (i = 0; i < n; i += 15) {
        *dst++ = *src++;
        *dst++ = 0;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
        *dst++ = *src++;
    }
}

// Copies stream block p into the gSndRing ring (func_8006066C makes a 16-byte ADPCM block out of 15 bytes): data size
// is the big-endian word +4 minus the 0x10 header, half per channel, a multiple of 15. Waits until space frees up in
// the ring (0x3C00 bytes per channel) and writes both halves with func_8006066C to position unk4 % 0x3C00 of channels
// +0x10 and +0x3C10 (wrapping around the ring end); unk4 += written
// Копіює блок потоку p у кільце gSndRing (func_8006066C робить із 15 байтів 16-байтовий блок ADPCM): розмір даних —
// big-endian слово +4 мінус заголовок 0x10, половина на канал, кратна 15. Чекає, поки в кільці (0x3C00 байтів на канал)
// звільниться місце, і пише обидві половини func_8006066C у позицію unk4 % 0x3C00 каналів +0x10 і +0x3C10 (з переходом
// через кінець кільця); unk4 += записане
void StrmBlk_CopyToRing(u8* p) {
    u32 v = *(u32*)(p + 4);
    u32 n;
    u32 k;
    u32 w;
    u8* a;
    u8* b;
    SndRing* s;
    s32 lo;

    n = (((v >> 24) | ((v >> 8) & 0xFF00) | ((v & 0xFF00) << 8) | (v << 24)) - 0x10) >> 1;
    n = n / 15 * 15;
    a = p + 0x10;
    b = a + n;
    w = n / 15 * 16;
    s = gSndRing;
    do {
        lo = s->end - 0x3C00;
        PORT_SPIN();
    } while ((u32)(s->pos - lo) < w);
    k = (0x3C00 - gSndRing->end % 0x3C00) / 16 * 15;
    if (k >= n) {
        func_8006066C(&gSndRing->data[0][gSndRing->end % 0x3C00], a, n);
        func_8006066C(&gSndRing->data[1][gSndRing->end % 0x3C00], b, n);
    } else {
        func_8006066C(&gSndRing->data[0][gSndRing->end % 0x3C00], a, k);
        func_8006066C(gSndRing->data[0], a + k, n - k);
        func_8006066C(&gSndRing->data[1][gSndRing->end % 0x3C00], b, k);
        func_8006066C(gSndRing->data[1], b + k, n - k);
    }
    gSndRing->end += w;
}

// FILL primitive (rectangle fill in VRAM)
// Примітив FILL (заливка прямокутника у VRAM)
typedef struct {
    u32 tag;
    u8 r0, g0, b0, code;
    u16 x0, y0;
    u16 w, h;
} FillPrim;


// gSndRing stream fill indicator: two white bars 0xF0×8 (x = 0x18 and 0x1F8, y = 0xD4), on top of them yellow ones of
// length n / 64, where n = 0x3C00 - (unk0 - (unk4 - 0x3C00)) = unk4 - unk0 (bytes in the ring). Each is drawn with
// DrawSync + DrawPrim
// Індикатор заповнення потоку gSndRing: дві білі смуги 0xF0×8 (x = 0x18 і 0x1F8, y = 0xD4), поверх них — жовті
// завдовжки n / 64, де n = 0x3C00 - (unk0 - (unk4 - 0x3C00)) = unk4 - unk0 (байтів у кільці). Кожну малює DrawSync +
// DrawPrim
void Strm_DrawFill(void) {
    FillPrim f;
    SndRing* s = gSndRing;
    s32 lo = s->end - 0x3C00;
    s32 n = 0x3C00 - (s->pos - lo);

    ((u8*)&f.tag)[3] = 3;
    f.code = 2;
    f.x0 = 0x18;
    f.y0 = 0xD4;
    f.w = 0xF0;
    f.h = 8;
    f.r0 = 0xFF;
    f.g0 = 0xFF;
    f.b0 = 0xFF;
    DrawSync(0);
    DrawPrim(&f);
    ((u8*)&f.tag)[3] = 3;
    f.code = 2;
    f.x0 = 0x1F8;
    f.y0 = 0xD4;
    f.w = 0xF0;
    f.h = 8;
    f.r0 = 0xFF;
    f.g0 = 0xFF;
    f.b0 = 0xFF;
    DrawSync(0);
    DrawPrim(&f);
    ((u8*)&f.tag)[3] = 3;
    f.code = 2;
    f.x0 = 0x18;
    f.y0 = 0xD4;
    f.w = n / 64;
    f.h = 8;
    f.r0 = 0xFF;
    f.g0 = 0xFF;
    f.b0 = 0;
    DrawSync(0);
    DrawPrim(&f);
    ((u8*)&f.tag)[3] = 3;
    f.code = 2;
    f.x0 = 0x1F8;
    f.y0 = 0xD4;
    f.w = n / 64;
    f.h = 8;
    f.r0 = 0xFF;
    f.g0 = 0xFF;
    f.b0 = 0;
    DrawSync(0);
    DrawPrim(&f);
    DrawSync(0);
}

// With interrupts disabled resets the gSndRing stream state: pos, end, unkC, last[0..3] and playPos, sets writePos = 1
// Під вимкненими перериваннями скидає стан потоку gSndRing: pos, end, unkC, last[0..3] і playPos, ставить writePos = 1
void SndRing_Reset(void) {
    SndRing* s;
    u32 i;

    DisableInterrupts();
    s = gSndRing;
    s->pos = 0;
    s->end = 0;
    s->unkC = 0;
    for (i = 0; i < 4; i++) {
        s->last[i] = 0;
    }
    gSndRing->writePos = 1;
    gSndRing->playPos = 0;
    EnableInterrupts();
}

// Keys off both gSndRing stream voices and restores their reverb
// Вимикає обидва голоси потоку gSndRing і відновлює їхню реверберацію
void StrmSnd_StopVoices(void) {
    gSndRing->playing = 0;
    SpuSetKey(0, gSndRing->voice[0] | gSndRing->voice[1]);
    SpuSetReverbVoice(gSndRing->reverb[0], gSndRing->voice[0]);
    SpuSetReverbVoice(gSndRing->reverb[1], gSndRing->voice[1]);
}

// Stops the stream: in mode 1 silences the voices, restores the SPU IRQ handler, waits for the transfer to end (xfer)
// and restores the transfer handler; then resets ticking/playPos, the ring (SndRing_Reset) and gSndRing
// Зупиняє потік: у режимі 1 гасить голоси, повертає обробник IRQ SPU, чекає кінця передачі (xfer) і повертає обробник
// передачі; потім скидає ticking/playPos, кільце (SndRing_Reset) і gSndRing
void StrmSnd_Stop(void) {
    DisableInterrupts();
    if (gSndRing->mode == 1) {
        StrmSnd_StopVoices();
        SpuSetIRQ(0);
        SpuSetIRQCallback(gSndRing->prevIrqCb);
        EnableInterrupts();
        while (gSndRing->xfer != 0) {
            PORT_SPIN();
        }
        DisableInterrupts();
        SpuSetTransferCallback(gSndRing->prevXferCb);
    }
    gSndRing->ticking = 0;
    gSndRing->playPos = 0;
    EnableInterrupts();
    SndRing_Reset();
    gSndRing = NULL;
}

s32 func_80060D04(void) {
    return 0xC00;
}

s32 func_80060D0C(void) {
    return 0x7B80;
}


// Initializes the streaming sound state in buf (0x7B80 bytes, becomes gSndRing); in mode 1 with all addresses set,
// marks the ring slots, stores SPU addresses a/c (voices) and b/d (buffers) and pitch, and sets up two voices; in mode
// 1 it also removes the SPU IRQ callback and installs transfer callback func_8005FCE8 (saving the previous ones in
// prevIrqCb/prevXferCb). Returns 1, or 0 without buf
// Ініціалізує стан потокового звуку в buf (0x7B80 байтів, стає gSndRing); у режимі 1 з усіма адресами — позначає слоти
// кільця, запам'ятовує адреси SPU a/c (голоси) і b/d (буфери) та висоту pitch і налаштовує два голоси; у режимі 1 також
// знімає колбек IRQ SPU і ставить колбек передавання func_8005FCE8 (попередні зберігає в prevIrqCb/prevXferCb).
// Повертає 1, або 0 без buf
s32 SndRing_Init(s32 buf, s32 a, s32 b, s32 c, s32 d, s32 pitch, s32 mode) {
    u32 i;

    if (buf != 0) {
        gSndRing = (SndRing*)(u32)buf;
        ((SndRing*)(u32)buf)->ticking = 0;
        bzero((void*)(u32)buf, 0x7B80);
        func_800602BC(0);
        gSndRing->writePos = 1;
        gSndRing->hasData = 0;
        if (mode == 1 && b != 0 && d != 0 && a != 0 && c != 0) {
            for (i = 0; i < 0x300; i += 0x10) {
                ((volatile SndRing*)gSndRing)->ring[i + 1] = 2;
            }
            gSndRing->base[0] = b;
            gSndRing->base[1] = d;
            gSndRing->voice[0] = a;
            gSndRing->voice[1] = c;
            gSndRing->pitch = pitch;
            Spu_SetupVoice(gSndRing->voice[0], gSndRing->base[0], pitch);
            Spu_SetupVoice(gSndRing->voice[1], gSndRing->base[1], pitch);
        }
        DisableInterrupts();
        if (mode == 1) {
            gSndRing->prevIrqCb = SpuSetIRQCallback(NULL);
            gSndRing->prevXferCb = SpuSetTransferCallback(func_8005FCE8);
        }
        gSndRing->mode = mode;
        EnableInterrupts();
        return 1;
    }
    return 0;
}

// Minimum of two numbers
// Менше з двох чисел
s32 Math_MinS32(s32 a, s32 b) {
    if (a < b) {
        return a;
    }
    return b;
}


// Drive status via CdControl(1): 0 if the status byte is 0 or 2, otherwise 1; if the command failed — CdControl(0xA)
// and 1
// Стан приводу CdControl(1): 0, якщо байт стану 0 або 2, інакше 1; якщо команду не виконано — CdControl(0xA) і 1
s32 Cd_CheckStatus(void) {
    u8 param[0x20];
    u8 res[0x20];

    bzero(param, 0x20);
    bzero(res, 0x20);
    if (CdControl(1, param, res) != 0) {
        switch (res[0]) {
            case 0:
            case 2:
                return 0;
        }
        return 1;
    }
    CdControl(0xA, NULL, NULL);
    return 1;
}

// Like CdQueue_Push, but with interrupts disabled while writing to the queue and with CdControl instead of CdControlF
// Як CdQueue_Push, але з вимкненими перериваннями на час запису в чергу і з CdControl замість CdControlF
s32 CdQueue_PushNoIrq(u8 com, u8* param, u8* result) {
    CdQueue* q;

    DisableInterrupts();
    q = (CdQueue*)D_8009C2D0;
    q->buf[q->head++] = com;
    q->buf[q->head++] = (s32)param;
    q->buf[q->head++] = (s32)result;
    q->head %= 48;
    q->count++;
    if (q->count == 1) {
        EnableInterrupts();
        while (CdControl(com, param, result) == 0) {
        }
    } else {
        EnableInterrupts();
    }
    return 1;
}

// Adds a CD command to the CdQueue queue; if the queue was empty, sends it immediately
// Додає команду CD у чергу CdQueue; якщо черга була порожня, одразу її надсилає
s32 CdQueue_Push(s32 com, s32 param, s32 c) {
    CdQueue* q = (CdQueue*)D_8009C2D0;

    q->buf[q->head++] = (u8)com;
    q->buf[q->head++] = param;
    q->buf[q->head++] = c;
    q->head %= 48;
    q->count++;
    if (q->count == 1) {
        while (CdControlF(com, (u8*)(u32)param) == 0) {
        }
    }
    return 1;
}

void func_80061148(s32 a, s32 b, s32 c) {
    *(s32*)(D_8009C2D0 + 0x450) = a;
    *(s32*)(D_8009C2D0 + 0x454) = b;
    CdQueue_PushNoIrq(6, (u8*)(u32)c, NULL);
}

void func_80061180(s32 a, s32 b, s32 c) {
    *(s32*)(D_8009C2D0 + 0x450) = a;
    *(s32*)(D_8009C2D0 + 0x454) = b;
    CdQueue_Push(6, c, 0);
}

void func_800611B8(s32 a, s32 b, s32 c) {
    func_80046664(CdPosToInt(a) + c, b);
}

#ifdef NON_MATCHING
// Strm_CdReadyCb (F): 24 instructions — only the tail after "STRM->unk0 == 0": the original loads STRM->next (a0) first
// and keeps STRM in t0, ours reads 0x430 later and STRM is in a3.
// Variable lba is reused for the STRM->unk0 remainder on purpose: in the original this remainder is in s1 although it
// is not live across any call — that happens only when it shares a pseudo-register with lba (which is live across calls
// and gets s1). So in the original it is the same local variable; a separate variable gives 226 differences.
// 2026-12-13: local StrmFile* nx = STRM->next before the tail — 24; `nsect - unk8 - lba` — 85
// Checked against asm 2026-12-14: the logic matches.
// Strm_CdReadyCb (F): 24 інструкції — лише хвіст після «STRM->unk0 == 0»: оригінал завантажує STRM->next (a0) першим і
// тримає STRM у t0, у нас 0x430 читається пізніше, а STRM — в a3.
// Змінна lba повторно використана для залишку STRM->unk0 навмисно: в оригіналі цей залишок лежить у s1, хоча після
// жодного виклику він не потрібен, — так буває лише тоді, коли він ділить псевдорегістр із lba (значення lba потрібне й
// після викликів, тому їй дістається s1). Отже, в оригіналі це та сама локальна змінна; окрема змінна дає 226
// розбіжностей.
// 2026-12-13: локальний StrmFile* nx = STRM->next перед хвостом — 24; `nsect - unk8 - lba` — 85
// Звірено з asm 2026-12-14: логіка збігається.
extern volatile u32* P32 D_800810D8;

// Stream CdReadyCallback handler
// 2026-12-13 (2): rem via `lba = STRM->unk0` inside the expression, rem = nsect; rem -= …, StrmFile* nx in a block, w
// before rem — 24; part of rem (unk8 + lba) separately — 84, rem directly in the Math_MinS32 argument — 204
// 2026-12-13 (3): CdQueue* q = STRM in a block, StrmFile* nx, rem in two steps — 24
// Обробник CdReadyCallback потоку
// 2026-12-13 (2): rem через `lba = STRM->unk0` усередині виразу, rem = nsect; rem -= …, StrmFile* nx у блоці, w перед
// rem — 24; частина rem (unk8 + lba) окремо — 84, rem прямо в аргументі Math_MinS32 — 204
// 2026-12-13 (3): CdQueue* q = STRM у блоці, StrmFile* nx, rem у два кроки — 24
void Strm_CdReadyCb(u8 status) {
    u8 hdr[0x20];
    s32 lba;
    s32 i;
    s32 w;
    s32 n;
    s32 rem;

    if (status != CdlDataReady) {
        D_800810C0[0]++;
        STRM->retries++;
        return;
    }
    if (STRM->retries >= 2) {
        return;
    }
    STRM->retries = 0;
    if (STRM->unk414 != 2) {
        return;
    }
    if (STRM->unk0 == 0) {
        return;
    }
    if (D_800810D4 != 0) {
        i = 0;
        while (*D_800810D8 & 0x1000000) {
            if (++i == 0x10001) {
                break;
            }
        }

    }
    if ((STRM->unk4 & 3) == 0) {
        CdGetSector(hdr, 3);
        CdDataSync(0);
        lba = CdPosToInt((s32)hdr);
        func_800611B8((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->unk8);
        if (CdPosToInt((s32)&STRM->next->pos) != lba) {
            D_800810C0[2]++;
            CdGetSector((void*)(u32)STRM->unk4, 0x200);
            CdDataSync(0);
            CdGetSector(STRM->extra, 0x46);
            CdDataSync(0);
            func_800611B8((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->unk8);
            STRM->unk428++;
            STRM->unk418 = 2;
            STRM->unk414 = 1;
            D_800810C0[3]++;
            CdQueue_Push(0x15, (s32)&STRM->next->pos, 0);
            func_80061180(STRM->unk4, STRM->unk0, (s32)&STRM->next->pos);
        } else {
            CdGetSector((void*)(u32)STRM->unk4, 0x200);
            CdDataSync(0);
            CdGetSector(STRM->extra, 0x46);
            CdDataSync(0);
            STRM->unk4 += 0x800;
            STRM->unk0--;
            STRM->next->unk8++;
            STRM->unk448++;
            if (STRM->unk0 == 0) {
                lba = STRM->unk0;
                rem = STRM->next->nsect - (STRM->next->unk8 + lba);
                w = STRM->unk448 + lba;
                n = Math_MinS32(Math_MinS32(STRM->sect + D_8009C2E0 - w, D_8009C2E0 - w % D_8009C2E0), rem);
                if (n != 0) {
                    if (STRM->unk4 == (s32)(STRM->next->buf + (D_8009C2E0 << 11))) {
                        STRM->unk4 = (s32)STRM->next->buf;
                    }
                    STRM->unk0 = n;
                } else {
                    STRM->unk0 = 0;
                    STRM->unk414 = 0;
                }
            }
        }
    } else {
        STRM->unk414 = 0;
    }
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Strm_CdReadyCb);
#endif

// CdSyncCallback handler for the CdQueue queue. Error (status != 2) — increments D_800810C0[1] and retries. Success —
// does nothing if retries ≥ 2, 0x41C == 0 or the queue is empty; otherwise resets retries, decrements counter 0x418
// (when it reaches zero, copies 0x450 to 0x4, 0x454 to 0x0 and sets 0x414 = 2), removes the command from the queue and
// sends the next one (CdControlF, until it is accepted)
// Обробник CdSyncCallback для черги CdQueue. Помилка (status != 2) — збільшує D_800810C0[1] і retries. Успіх — нічого
// не робить, якщо retries ≥ 2, 0x41C == 0 або черга порожня; інакше скидає retries, зменшує лічильник 0x418 (коли він
// доходить до нуля — копіює 0x450 у 0x4, 0x454 у 0x0 і ставить 0x414 = 2), знімає команду з черги й надсилає наступну
// (CdControlF, доки не прийме)
void CdQueue_OnSync(u8 status) {
    CdQueue* q;
    s32 param;
    u8 com;
    s32 c;

    if (status != 2) {
        D_800810C0[1]++;
        ((CdQueue*)D_8009C2D0)->retries++;
        return;
    }
    q = (CdQueue*)D_8009C2D0;
    if (q->retries >= 2) {
        return;
    }
    q->retries = 0;
    if (q->unk41C == 0) {
        return;
    }
    if (q->count == 0) {
        return;
    }
    if (q->unk418 != 0) {
        q->unk418--;
        if (q->unk418 == 0) {
            q->unk4 = *(s32*)((u8*)q + 0x450);
            q->unk0 = *(s32*)((u8*)q + 0x454);
            q->unk414 = status;
        }
    }
    q = (CdQueue*)D_8009C2D0;
    q->count--;
    q->tail += 3;
    q->tail %= 48;
    if (q->count == 0) {
        return;
    }
    com = q->buf[q->tail];
    param = q->buf[q->tail + 1];
    c = q->buf[q->tail + 2]; // the third word of the command is unused, but the original reads it / третє слово команди не використовується, але оригінал його читає
    while (CdControlF(com, (u8*)(u32)param) == 0) {
    }
}

s32 func_80061730(void) {
    s32 b = *(s32*)(D_8009C2D0 + 0x43C);

    if (b != 0) {
        return b;
    }
    *(u8* P32*)(D_8009C2D0 + 0x430) = D_8009C2D4 + *(s32*)(D_8009C2D0 + 0x434) * 56;
    if (*(s32*)(D_8009C2D0 + 0x42C) == 0) {
        *(u8* P32*)(D_8009C2D0 + 0x42C) = *(u8* P32*)(D_8009C2D0 + 0x430);
    }
    {
        u8* q = D_8009C2D0;

        **(u32* P32*)(q + 0x430) = (*(u32*)(*(u8* P32*)(q + 0x430) + 0x10) + 0x7FF) >> 11;
        *(s32*)(*(u8* P32*)(q + 0x430) + 4) = 0;
        *(s32*)(*(u8* P32*)(q + 0x430) + 8) = 0;
        *(s32*)(*(u8* P32*)(q + 0x430) + 0x28) = 0;
        *(s32*)(q + 0x444) = 0;
        *(s32*)(q + 0x440) = 0;
        *(s32*)(q + 0x448) = 0;
        *(s32*)(q + 0x44C) = 0;
        *(s32*)(q + 0x434) += 1;
        *(s32*)(*(u8* P32*)(q + 0x430) + 0x34) = 0;
        *(s32*)(*(u8* P32*)(q + 0x430) + 0x2C) = D_8009C2D8;
        *(s32*)(*(u8* P32*)(q + 0x430) + 0x30) = D_8009C2DC;
        *(s32*)(q + 0x43C) = 0;
    }
    return 0;
}

// Next stream block: if there is data (0x438), switches the current descriptor 0x430 between two D_8009C2D4 entries of
// 0x38, copies 0x42C into it and prepares it like func_80061730; otherwise state 0x43C = 2. Returns state 0x43C
// Наступний блок потоку: якщо є дані (0x438), перемикає поточний опис 0x430 між двома записами D_8009C2D4 по 0x38,
// копіює в нього 0x42C і готує як func_80061730; інакше стан 0x43C = 2. Повертає стан 0x43C
s32 Strm_NextBlock(void) {
    s32 b = *(s32*)(D_8009C2D0 + 0x43C);

    if (b != 0) {
        return b;
    }
    if (*(s32*)(D_8009C2D0 + 0x438) != 0) {
        if (*(u8* P32*)(D_8009C2D0 + 0x430) == D_8009C2D4) {
            *(u8* P32*)(D_8009C2D0 + 0x430) = D_8009C2D4 + 0x38;
        } else {
            *(u8* P32*)(D_8009C2D0 + 0x430) = D_8009C2D4;
        }
        Mem_Copy32(*(u8* P32*)(D_8009C2D0 + 0x430), *(u8* P32*)(D_8009C2D0 + 0x42C), 0x38);
        {
            u8* q = D_8009C2D0;

            **(u32* P32*)(q + 0x430) = (*(u32*)(*(u8* P32*)(q + 0x430) + 0x10) + 0x7FF) >> 11;
            *(s32*)(*(u8* P32*)(q + 0x430) + 4) = 0;
            *(s32*)(*(u8* P32*)(q + 0x430) + 8) = 0;
            *(s32*)(*(u8* P32*)(q + 0x430) + 0x28) = 0;
            *(s32*)(q + 0x434) += 1;
            *(s32*)(*(u8* P32*)(q + 0x430) + 0x34) = 0;
            *(s32*)(*(u8* P32*)(q + 0x430) + 0x2C) = D_8009C2D8;
            *(s32*)(*(u8* P32*)(q + 0x430) + 0x30) = D_8009C2DC;
            *(s32*)(q + 0x43C) = 0;
        }
    } else {
        *(s32*)(D_8009C2D0 + 0x43C) = 2;
    }
    return *(s32*)(D_8009C2D0 + 0x43C);
}

// Stream read restart. If the CD has hung (retries ≥ 2): calls handler 0x570, resets the queue and callbacks,
// CdControl(8), waits for the drive, sets mode 0xA0 and its own callbacks; if the stream has already been reading
// (0x414 and 0x0), repeats the last read. Then, when the drive is free (0x414 == 0), requests the next batch of sectors
// of file 0x430: no more than the free space in the ring (D_8009C2E0 sectors), the distance to the end of the ring and
// the rest of the file. A failed CdlSeekL (0x15) — error state 0x43C = 1
// Перезапуск потокового читання. Якщо CD завис (retries ≥ 2): викликає обробник 0x570, скидає чергу й колбеки,
// CdControl(8), чекає на привід, ставить режим 0xA0 і власні колбеки; якщо потік уже читав (0x414 і 0x0), повторює
// останнє читання. Потім, коли привід вільний (0x414 == 0), замовляє наступну порцію секторів файлу 0x430: не більшу за
// вільне місце в кільці (D_8009C2E0 секторів), за відстань до кінця кільця й за залишок файлу. Невдалий CdlSeekL (0x15)
// — стан помилки 0x43C = 1
void Strm_Restart(void) {
    u8 cmd[8];
    StrmFile* e;
    s32 n;
    u8* dst;

    if (STRM->retries >= 2) {
        if (STRM->unk570 != NULL) {
            PCALL(void (*)(void), STRM->unk570)();
        }
        DisableInterrupts();
        STRM->count = 0;
        STRM->tail = 0;
        STRM->head = 0;
        STRM->unk41C = 0;
        CdSyncCallback(NULL);
        CdReadyCallback(NULL);
        EnableInterrupts();
        CdControl(8, NULL, NULL);
        while (Cd_CheckStatus() != 0) {
        }
        cmd[0] = 0xA0;
        CdControlB(CdlSetmode, cmd, NULL);
        DisableInterrupts();
        CdSyncCallback((CdlCB)CdQueue_OnSync);
        CdReadyCallback((CdlCB)Strm_CdReadyCb);
        STRM->unk41C = 1;
        STRM->unk414 = 1;
        STRM->retries = 0;
        EnableInterrupts();
        if (STRM->unk414 != 0 && STRM->unk0 != 0) {
            func_800611B8((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->unk8);
            STRM->unk418 = 2;
            D_800810C0[3]++;
            if (CdQueue_PushNoIrq(0x15, (u8*)&STRM->next->pos, NULL) == 0) {
                STRM->unk43C = 1;
                return;
            }
            n = STRM->unk0;
            func_80061148(STRM->unk4, n, (s32)&STRM->next->pos);
        } else {
            STRM->unk414 = 0;
        }
    }
    if (STRM->unk414 == 0) {
        n = STRM->next->nsect - STRM->next->unk8;
        if (n == 0) {
            Strm_NextBlock();
        }
        n = Math_MinS32(Math_MinS32(STRM->sect + D_8009C2E0 - STRM->unk448, D_8009C2E0 - STRM->unk448 % D_8009C2E0), n);
        if (n != 0) {
            func_800611B8((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->unk8);
            STRM->unk44C = STRM->unk448 + n;
            STRM->unk418 = 2;
            D_800810C0[3]++;
            if (CdQueue_PushNoIrq(0x15, (u8*)&STRM->next->pos, NULL) == 0) {
                STRM->unk43C = 1;
                return;
            }
            e = STRM->next;
            dst = e->buf + (((STRM->unk448 + e->unk34) % D_8009C2E0) << 11);
            STRM->unk414 = 1;
            func_80061148((s32)dst, n, (s32)&STRM->next->pos);
        }
    }
}

extern s32 D_800810DC;

// Consumes n stream bytes: advances the position in the ring (sector 0x440, offset 0x444) and the file counter; calls
// Strm_Restart, and when the file is fully read and there is a next one (0x438), switches to it. If D_800810DC != 0,
// draws the ring fill indicator: two full-width white bars and yellow ones by the amount of data read but not yet
// consumed
// Споживає n байтів потоку: зсуває позицію в кільці (сектор 0x440, зсув 0x444) і лічильник файлу; викликає
// Strm_Restart, а коли файл дочитано й є наступний (0x438) — перемикається на нього. Якщо D_800810DC != 0, малює
// індикатор заповнення кільця: дві білі смуги на всю ширину й жовті — за обсягом прочитаних, але ще не спожитих даних
void Strm_Consume(s32 n) {
    s32 left;
    FillPrim f;
    s32 total;
    s32 scale;
    s32 fill;
    s32 cnt;

    left = 0x800 - STRM->ofs;
    STRM->cur->unk4 += n;
    if (n < left) {
        STRM->ofs += n;
    } else {
        n -= left;
        STRM->ofs = n & 0x7FF;
        cnt = ((u32)n >> 11) + 1;
        STRM->sect += cnt;
    }
    Strm_Restart();
    if (STRM->cur->unk4 == STRM->cur->size && STRM->unk438 != 0) {
        STRM->unk44C = 0;
        STRM->cur = STRM->next;
        if (STRM->ofs != 0) {
            STRM->sect++;
        }
        STRM->ofs = STRM->cur->unk28;
    }
    if (D_800810DC != 0) {
        total = D_8009C2E0 << 11;
        scale = total / 420;
        total = total / scale;
        fill = (STRM->unk448 << 11) - ((STRM->sect << 11) + STRM->ofs);
        ((u8*)&f.tag)[3] = 3;
        f.code = 2;
        f.x0 = 0x18;
        f.y0 = 0xC8;
        f.w = total;
        f.h = 8;
        f.r0 = 0xFF;
        f.g0 = 0xFF;
        f.b0 = 0xFF;
        DrawSync(0);
        DrawPrim(&f);
        ((u8*)&f.tag)[3] = 3;
        f.code = 2;
        f.x0 = 0x1F8;
        f.y0 = 0xC8;
        f.w = total;
        f.h = 8;
        f.r0 = 0xFF;
        f.g0 = 0xFF;
        f.b0 = 0xFF;
        DrawSync(0);
        DrawPrim(&f);
        fill = fill / scale;
        ((u8*)&f.tag)[3] = 3;
        f.code = 2;
        f.x0 = 0x18;
        f.y0 = 0xC8;
        f.w = fill;
        f.h = 8;
        f.r0 = 0xFF;
        f.g0 = 0xFF;
        f.b0 = 0;
        DrawSync(0);
        DrawPrim(&f);
        ((u8*)&f.tag)[3] = 3;
        f.code = 2;
        f.x0 = 0x1F8;
        f.y0 = 0xC8;
        f.w = fill;
        f.h = 8;
        f.r0 = 0xFF;
        f.g0 = 0xFF;
        f.b0 = 0;
        DrawSync(0);
        DrawPrim(&f);
        Strm_DrawFill();
        DrawSync(0);
    }
}

void Strm_Restart(void);

#define CQ(off) (*(volatile s32*)(D_8009C2D0 + (off)))

// Waits until the stream read ring (D_8009C2E0 sectors) accumulates *p bytes of the current file (*p is clamped by
// Math_MinS32 to the remainder). If the CD is stalled (0x414 == 0 or retries ≥ 2; after 4,000,000 idle spins retries
// increases by 2), restarts reading (Strm_Restart) at most twice, and gives up on the third time. Returns the data
// address (a chunk that wraps around the ring end is copied before its start) or NULL — also when 0x43C != 0
// Чекає, доки в кільці потокового читання (D_8009C2E0 секторів) набереться *p байтів поточного файлу (*p обмежує
// Math_MinS32 залишком). Якщо CD стоїть (0x414 == 0 або retries ≥ 2; після 4 000 000 холостих кроків retries
// збільшується на 2), перезапускає читання (Strm_Restart) щонайбільше двічі, а втретє здається. Повертає адресу даних
// (шматок, що переходить через кінець кільця, копіює перед його початок) або NULL — і тоді, коли 0x43C != 0
u8* Strm_WaitData(s32* p) {
    u32 spins = 0;
    u32 tries = 0;
    s32 avail;
    u8* pos;
    u32 rem;

    *p = Math_MinS32(*(s32*)(*(u8* P32*)(D_8009C2D0 + 0x42C) + 0x10) - *(s32*)(*(u8* P32*)(D_8009C2D0 + 0x42C) + 4), *p);
    avail = (CQ(0x448) << 11) - ((CQ(0x440) << 11) + CQ(0x444)); // the value is not needed, but the original reads the counters / значення не потрібне, але оригінал читає лічильники
    for (;;) {
        avail = (CQ(0x448) << 11) - ((CQ(0x440) << 11) + CQ(0x444));
        if (avail < 0) {
            avail = 0;
        }
        if (avail >= *p) {
            break;
        }
        if (*(s32*)(D_8009C2D0 + 0x43C) != 0) {
            return NULL;
        }
        spins++;
        PORT_SPIN();
        if (spins > 4000000) {
            ((CdQueue*)D_8009C2D0)->retries += 2;
        }
        if (((CdQueue*)D_8009C2D0)->unk414 != 0 && ((CdQueue*)D_8009C2D0)->retries < 2) {
            continue;
        }
        tries++;
        if (tries >= 3) {
            return NULL;
        }
        Strm_Restart();
        spins = 0;
    }
    rem = 0x800 - CQ(0x444) + ((-1 - (u32)CQ(0x440) % D_8009C2E0 + D_8009C2E0) << 11);
    pos = *(u8* P32*)(*(u8* P32*)(D_8009C2D0 + 0x42C) + 0x30) +
          ((((u32)(CQ(0x440) + *(s32*)(*(u8* P32*)(D_8009C2D0 + 0x42C) + 0x34)) % D_8009C2E0) << 11) + CQ(0x444));
    if (rem < (u32)*p) {
        Mem_Copy32(pos - (D_8009C2E0 << 11), pos, rem);
        pos -= D_8009C2E0 << 11;
    }
    return pos;
}

#undef CQ

// on != 0: installs its own CdSync and CdReady handlers, saving the previous ones;
// on == 0: resets the queue state and restores the saved handlers
// on != 0: ставить власні обробники CdSync і CdReady, зберігши попередні;
// on == 0: скидає стан черги і повертає збережені обробники
void Cd_InstallCallbacks(s32 on) {
    u8 cmd[8];

    if (on != 0) {
        CdSync(0, 0);
        cmd[0] = 0xA0;
        CdControlB(0xE, cmd, 0);
        DisableInterrupts();
        *(volatile s32*)(D_8009C2D0 + 0x410) = 0;
        *(volatile s32*)(D_8009C2D0 + 0x408) = 0;
        *(volatile s32*)(D_8009C2D0 + 0x40C) = 0;
        D_800810E0 = CdSyncCallback((CdlCB)CdQueue_OnSync);
        D_800810E4 = CdReadyCallback((CdlCB)Strm_CdReadyCb);
        *(volatile s32*)(D_8009C2D0 + 0x420) = 1;
        *(volatile s32*)(D_8009C2D0 + 0x41C) = 1;
    } else {
        s32 b;

        DisableInterrupts();
        b = *(volatile s32*)(D_8009C2D0 + 0x420);
        *(volatile s32*)(D_8009C2D0 + 0x41C) = 0;
        *(volatile s32*)(D_8009C2D0 + 0x410) = 0;
        *(volatile s32*)(D_8009C2D0 + 0x408) = 0;
        *(volatile s32*)(D_8009C2D0 + 0x40C) = 0;
        if (b != 0) {
            CdSyncCallback(D_800810E0);
            CdReadyCallback(D_800810E4);
            D_800810E0 = NULL;
            D_800810E4 = NULL;
            *(volatile s32*)(D_8009C2D0 + 0x420) = 0;
        }
    }
    EnableInterrupts();
}

extern s32 D_8009C2E4;
extern s32 D_8009C2E8;

// Stores a, b, c in D_8009C2E0..E8 and returns the required buffer size: b + a·0x800 + 0x57C + c·56
// Запам’ятовує a, b, c у D_8009C2E0..E8 і повертає потрібний розмір буфера: b + a·0x800 + 0x57C + c·56
s32 Strm_BufSize(s32 a, s32 b, s32 c) {
    s32 off = a * 0x800 + 0x57C;

    D_8009C2E0 = a;
    D_8009C2E4 = b;
    D_8009C2E8 = c;
    return b + off + c * 56;
}

// CD stream state in buffer D_8009C2D0 (the start is shared with CdQueue)
// Стан потоку з CD у буфері D_8009C2D0 (початок спільний із CdQueue)
typedef struct {
    u8 pad0[0x414];
    volatile s32 unk414;
    volatile s32 unk418;
    volatile s32 unk41C;
    u8 pad420[4];
    volatile s32 unk424;
    volatile s32 unk428;
    volatile s32 unk42C;
    volatile s32 unk430;
    volatile s32 unk434;
    s32 unk438;
    volatile s32 unk43C;
    volatile s32 unk440;
    u8 pad444[4];
    volatile s32 unk448;
    volatile s32 unk44C;
    u8 pad450[0x570 - 0x450];
    void (* P32 fn)(void); // 0x570
    void* P32 unk574;
    s32 unk578;
    u8 pad57C[0xC];
    u8 info[0x18]; // 0x588: copy of the file descriptor / 0x588: копія опису файлу
} StrmCtl;

// Prepares a stream from file c in buffer a (size see Strm_BufSize): zeroes the buffer, points D_8009C2D0..DC at its
// parts, stores callback fn and d, copies the file position and size to 0x588 and 0x5C0, removes the CdDataCallback and
// CdReadCallback callbacks (previous ones in 0x574/0x578), calls func_80061730 and enables Cd_InstallCallbacks
// Готує потік із файлу c у буфері a (розмір див. Strm_BufSize): обнуляє буфер, ставить D_8009C2D0..DC на його частини,
// запам'ятовує колбек fn і d, копіює позицію й розмір файлу в 0x588 і 0x5C0, знімає колбеки CdDataCallback і
// CdReadCallback (попередні — у 0x574/0x578), викликає func_80061730 і вмикає Cd_InstallCallbacks
s32 Strm_Setup(s32 a, void (*fn)(void), s32 c, s32 d, s32 e) {
    struct {
        CdlLOC loc;
        s32 size;
        u8 pad8[0x10];
    } f;
    StrmCtl* s = (StrmCtl*)(u32)a;

    File_GetCdLoc(&f.loc, c);
    f.size = File_SizeFd(c);
    bzero(s, D_8009C2E4 + 0x57C + D_8009C2E0 * 0x800 + D_8009C2E8 * 56);
    D_8009C2D0 = (u8*)s;
    D_8009C2D4 = (u8*)s + 0x57C;
    s->fn = fn;
    s->unk414 = 0;
    s->unk418 = 0;
    s->unk41C = 0;
    s->unk43C = 0;
    s->unk434 = 0;
    s->unk430 = 0;
    s->unk42C = 0;
    s->unk440 = 0;
    s->unk448 = 0;
    s->unk44C = 0;
    D_8009C2D8 = (s32)(D_8009C2D4 + D_8009C2E8 * 56);
    D_8009C2DC = D_8009C2D8 + D_8009C2E4;
    Mem_Copy32(s->info, &f, 0x18);
    Mem_Copy32(D_8009C2D4 + 0x44, &f, 0x18);
    ((StrmCtl*)D_8009C2D0)->unk438 = d;
    ((StrmCtl*)D_8009C2D0)->unk424 = 0;
    ((StrmCtl*)D_8009C2D0)->unk428 = 0;
    ((StrmCtl*)D_8009C2D0)->unk574 = CdDataCallback(0);
    ((StrmCtl*)D_8009C2D0)->unk578 = CdReadCallback(0);
    func_80061730();
    Cd_InstallCallbacks(1);
    return 1;
}

void func_8006239C(void) {
    if (*(s32*)(D_8009C2D0 + 0x420) != 0) {
        CdDataCallback(*(void* P32*)(D_8009C2D0 + 0x574));
        CdReadCallback(*(s32*)(D_8009C2D0 + 0x578));
        Cd_InstallCallbacks(0);
    }
}

void func_800623F8(void) {
    D_800810EC = 1;
    D_800810F0 = 3;
    D_800810D4 = 1;
}

void func_80062420(void) {
    D_800810EC = 2;
    D_800810F0 = 2;
}

s32 func_80062438(void) {
    return 0x134;
}

void func_80062440(void) {
    if (D_800810E8 != NULL) {
        DecDCTinSync(0);
        DecDCToutSync(0);
        DrawSync(0);
        DisableInterrupts();
        DecDCToutCallback(*(s32*)(D_800810E8 + 0x124));
        DecDCTinCallback(*(s32*)(D_800810E8 + 0x128));
        DrawSyncCallback(*(s32*)(D_800810E8 + 0x12C));
        *(s32*)(D_800810E8 + 0x124) = 0;
        *(s32*)(D_800810E8 + 0x128) = 0;
        *(s32*)(D_800810E8 + 0x12C) = 0;
        EnableInterrupts();
        func_8004D7B4(1);
        D_800810E8 = NULL;
    }
}

void Movie_DecodeCb(void);

// Prepares video decoding (counterpart of func_80062440): state in buffer a (0x134 bytes), frame buffers b–e; saves the
// previous callbacks and, if f, installs its own Movie_DecodeCb, otherwise leaves them empty. 0 — one of the buffers is
// not set
// Готує декодування відео (пару до func_80062440): стан у буфері a (0x134 байти), буфери кадрів b–e; запам'ятовує
// попередні колбеки й, якщо f, ставить власний Movie_DecodeCb, інакше лишає їх порожніми. 0 — не задано котрийсь із
// буферів
s32 Movie_Init(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f) {
    s32 cb;

    if (a != 0 && b != 0 && c != 0 && d != 0 && e != 0) {
        bzero((void*)(u32)a, 0x134);
        D_800810E8 = (u8*)(u32)a;
        DrawSync(0);
        DecDCTinSync(0);
        DecDCToutSync(0);
        *(s32*)(D_800810E8 + 0x118) = 0;
        *(s32*)(D_800810E8 + 0x28) = b;
        *(s32*)(D_800810E8 + 0x2C) = c;
        *(s32*)(D_800810E8 + 0x30) = d;
        *(s32*)(D_800810E8 + 0x24) = e;
        func_8004D7B4(0);
        DisableInterrupts();
        *(s32*)(D_800810E8 + 0x130) = f;
        if (f != 0) {
            *(s32*)(D_800810E8 + 0x124) = DecDCToutCallback((s32)Movie_DecodeCb);
            *(s32*)(D_800810E8 + 0x128) = DecDCTinCallback(0);
            *(s32*)(D_800810E8 + 0x12C) = DrawSyncCallback(0);
            if (D_800810EC == 1) {
                D_800810D4 = D_800810EC;
            }
        } else {
            *(s32*)(D_800810E8 + 0x124) = DecDCToutCallback(0);
            *(s32*)(D_800810E8 + 0x128) = DecDCTinCallback(0);
            cb = DrawSyncCallback(0);

            D_800810D4 = 0;
            *(s32*)(D_800810E8 + 0x12C) = cb;
        }
        EnableInterrupts();
        return 1;
    }
    return 0;
}

void DecDCTout(s32 a, s32 n);

// Video decoding state D_800810E8 (0x134 bytes, see Movie_Init)
// Стан декодування відео D_800810E8 (0x134 байти, див. Movie_Init)
typedef struct {
    /* 0x000 */ Rect16 rc[2]; // frame areas in VRAM / області кадру у VRAM
    /* 0x010 */ volatile s32 idx; // current rc area / поточна область rc
    /* 0x014 */ u8 pad14[8];
    /* 0x01C */ volatile Rect16 cur; // strip being uploaded now / смуга, яку вивантажують зараз
    /* 0x024 */ s32 buf;
    /* 0x028 */ s32 bufs[3]; // frame buffers (Movie_Init: b, c, d) / буфери кадру (Movie_Init: b, c, d)
    /* 0x034 */ s32 page; // current one of bufs[0], bufs[1] / поточний із bufs[0], bufs[1]
    /* 0x038 */ u8 pad38[0xE8];
    /* 0x120 */ volatile s32 done;
} MovieState;

// Video decoder callback: uploads the finished strip cur to VRAM and shifts it right by D_800810F0 * 8.
// While the strip stays within area rc[idx], calls DecDCTout for buf with size w * h / 2,
// otherwise sets done and returns cur to the top-left corner of the area
// Колбек декодера відео: вивантажує готову смугу cur у VRAM і зсуває її праворуч на D_800810F0 * 8.
// Поки смуга лишається в межах області rc[idx], викликає DecDCTout для buf з розміром w * h / 2,
// інакше ставить done і повертає cur у лівий верхній кут області
void Movie_DecodeCb(void) {
    MovieState* m;

    LoadImage((Rect16*)(D_800810E8 + 0x1C), *(u32* P32*)(D_800810E8 + 0x24));
    m = (MovieState*)D_800810E8;
    m->cur.x += D_800810F0 * 8;
    if (m->cur.x < m->rc[m->idx].x + m->rc[m->idx].w) {
        DecDCTout(m->buf, m->cur.w * m->cur.h / 2);
    } else {
        m->done = 1;
        m->cur.x = m->rc[m->idx].x;
        m->cur.y = m->rc[m->idx].y;
    }
}

void Movie_DecodeFrames(AnimTex* q, s32 n);

// Decodes animated texture queue q (n entries) if a video callback is set
// Декодує чергу анімованих текстур q (n записів), якщо задано колбек відео
void Movie_DecodeQueue(AnimTex* q, s32 n) {
    if (*(s32*)(D_800810E8 + 0x130) != 0) {
        Movie_DecodeFrames(q, n);
    } else {
        func_80062D64();
    }
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005B66C);

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005B678);

extern u32 D_800810F4;
s32 DecDCTBufSize(u8* p);
void DecDCTin(s32 buf, s32 mode);

#define MOVIE ((MovieState*)D_800810E8)

// Decodes video frames from animated texture queue q (n entries): skips blocks up to 'MDEC' (on 'VLC0' rebuilds the
// tables if the entry is inactive), takes width and height from the frame header and, by entry kind: 0 — only unpacks
// VLC into the current buffer; 1, 3 — with the gDisp draw area offset, 4 — without the offset, 2 — with double
// buffering — sets up the frame area and strip D_800810E8, starts MDEC and waits for done (at most 200000 checks)
// Декодує кадри відео з черги анімованих текстур q (n записів): пропускає блоки до 'MDEC' (на 'VLC0' перебудовує
// таблиці, якщо запис неактивний), бере з заголовка кадру ширину й висоту і за видом запису: 0 — лише розпаковує VLC у
// поточний буфер; 1, 3 — зі зсувом області малювання gDisp, 4 — без зсуву, 2 — з подвійною буферизацією — налаштовує
// область кадру й смугу D_800810E8, запускає MDEC і чекає на done (не довше 200000 перевірок)
void Movie_DecodeFrames(AnimTex* q, s32 n) {
    s32 i;

    func_8004D7B4(1);
    for (i = 0; i < n; i++) {
        s32 dx = 0;
        s32 dy = 0;
        u8* p = (u8*)(u32)q[i].id;
        s32 x = q[i].x;
        s32 y = q[i].y;
        u8* d;
        u32 tag;
        u32 size;
        u32 w;
        u32 h;
        u32 k;

        if (q[i].active == 0) {
            func_800623F8();
        } else {
            func_80062420();
        }
        d = p + 8;
        tag = BSWAP32(((u32*)p)[0]);
        size = BSWAP32(((u32*)p)[1]);
        while (tag != 0x4D444543) {
            if (tag == 0x564C4330 && q[i].active == 0) { // 'VLC0'
                Vlc_Build((s32)d);
            }
            p += size;
            d = p + 8;
            tag = BSWAP32(((u32*)p)[0]);
            size = BSWAP32(((u32*)p)[1]);
        }
        h = ((u16*)d)[1] >> 8 | (((u16*)d)[1] & 0xFF) << 8;
        w = ((u16*)d)[0] >> 8 | (((u16*)d)[0] & 0xFF) << 8;
        // After the loop tag is always 'MDEC', but the original checks it again before each use of the frame
        // Після циклу tag завжди 'MDEC', але оригінал перевіряє його ще раз перед кожним використанням кадру
        if (tag == 0x4D444543) {
            u32 v = DecDCTBufSize(d + 8);

            if (D_800810F4 < v) {
                D_800810F4 = v;
            }
        }
        switch (q[i].kind) {
        case 0:
            if (tag == 0x4D444543) {
                Vlc_Decode((u16*)(d + 8), (u16*)(u32)MOVIE->bufs[MOVIE->page]);
            }
            MOVIE->page = 1 - MOVIE->page;
            break;
        case 1:
        case 3:
            dx = gDisp->buf[gDisp->dispIdx].draw.ofs[0];
            dy = gDisp->buf[gDisp->dispIdx].draw.ofs[1];
        case 4:
            x += dx;
            y += dy;
            MOVIE->rc[0].x = x;
            MOVIE->rc[0].y = y;
            MOVIE->rc[0].h = h;
            MOVIE->cur.x = x;
            MOVIE->cur.y = y;
            MOVIE->cur.w = D_800810F0 * 8;
            MOVIE->cur.h = h;
            MOVIE->idx = 0;
            MOVIE->rc[0].w = w * D_800810F0 >> 1;
            {
                s32 buf = MOVIE->bufs[2];

                if (tag == 0x4D444543) {
                    Vlc_Decode((u16*)(d + 8), (u16*)(u32)buf);
                }
                MOVIE->done = 0;
                DecDCTin(buf, D_800810EC);
            }
            DecDCTout(MOVIE->buf, MOVIE->cur.w * MOVIE->cur.h / 2);
            DecDCToutSync(0);
            k = 0;
            while (MOVIE->done == 0) {
                if (k > 200000) {
                    break;
                }
                k++;
                PORT_IDLE();
            }
            break;
        case 2:
            dx = gDisp->buf[gDisp->dispIdx].draw.ofs[0];
            dy = gDisp->buf[gDisp->dispIdx].draw.ofs[1];
            x += dx;
            y += dy;
            MOVIE->rc[0].h = h;
            MOVIE->rc[0].x = x;
            MOVIE->rc[0].y = y;
            MOVIE->cur.x = x;
            MOVIE->cur.y = y;
            MOVIE->cur.w = D_800810F0 * 8;
            MOVIE->cur.h = h;
            MOVIE->idx = 0;
            MOVIE->done = 0;
            MOVIE->rc[0].w = w * D_800810F0 >> 1;
            DecDCTin(MOVIE->bufs[1 - MOVIE->page], D_800810EC);
            DecDCTout(MOVIE->buf, MOVIE->cur.w * MOVIE->cur.h / 2);
            if (tag == 0x4D444543) {
                Vlc_Decode((u16*)(d + 8), (u16*)(u32)MOVIE->bufs[MOVIE->page]);
            }
            DecDCToutSync(0);
            k = 0;
            while (MOVIE->done == 0) {
                if (k > 200000) {
                    break;
                }
                k++;
                PORT_IDLE();
            }
            MOVIE->page = 1 - MOVIE->page;
            break;
        }
        if (q[i].kind != 3 && q[i].frame != 0) {
            Strm_Consume(q[i].frame);
        }
        q[i].unk4 = (s32)(p + size);
    }
}

void func_80062D64(void) {
}

// First available item of table t starting from the current t[3] (wrapping around, conditions as in Menu_CountItems).
// First looks for an item with flag 0x10 (after the first rejected one any item qualifies), and if there is none, any
// available one. Returns -1 if there are no available items
// Перший доступний пункт таблиці t, починаючи з поточного t[3] (по колу, умови як у Menu_CountItems).
// Спершу шукає пункт із прапорцем 0x10 (після першого відкинутого підходить будь-який), а якщо такого немає — будь-який
// доступний. Повертає -1, якщо доступних пунктів немає
s32 Menu_FirstAvailItem(MenuDesc* t) {
    s32 res = -1;
    s32 any = 0;
    s32 i;
    s32 n;

    i = t->sel;
    for (n = 0; n < t->count; n++) {
        MenuItem* e = &t->items[i];
        u8 fl = e->flags;

        if (!(fl & 0x10) && !any) {
            goto next;
        }
        if (!(e->mask & MS->itemMask)) {
            goto skip;
        }
        if (e->type == 4 && ((gSave.coursesWon[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto skip;
        }
        if (e->type == 8 && ((gSave.fugitivesCaught[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto skip;
        }
        if ((fl & 0x40) && gPads[MS->player].analog == 0) {
            goto skip;
        }
        if ((fl & 0x20) && gPads[MS->player].analog != 0) {
            goto skip;
        }
        if (!(fl & 0x80) || (D_800D70E0[1] >> 4) == 8) {
            res = i;
            break;
        }
    skip:
        any = 1;
    next:
        i++;
        if (i >= t->count) {
            i = 0;
        }
    }
    if (res == -1) {
        i = t->sel;
        for (n = 0; n < t->count; n++) {
            MenuItem* e = &t->items[i];
            u8 fl;

            if (!(e->mask & MS->itemMask)) {
                goto next2;
            }
            if (e->type == 4 && ((gSave.coursesWon[e->id >> 3] >> (e->id & 7)) & 1)) {
                goto next2;
            }
            if (e->type == 8 && ((gSave.fugitivesCaught[e->id >> 3] >> (e->id & 7)) & 1)) {
                goto next2;
            }
            fl = e->flags;
            if ((fl & 0x40) && gPads[MS->player].analog == 0) {
                goto next2;
            }
            if ((fl & 0x20) && gPads[MS->player].analog != 0) {
                goto next2;
            }
            if (!(fl & 0x80) || (D_800D70E0[1] >> 4) == 8) {
                res = i;
                break;
            }
        next2:
            i++;
            if (i >= t->count) {
                i = 0;
            }
        }
    }
    return res;
}

#define MENU(i) (gMenuDescs[i])

// Makes item id of menu m current (if it exists)
// Робить поточним пункт меню m з ідентифікатором id (якщо такий є)
void Menu_SelectById(MenuDesc* m, s32 id) {
    s32 i;

    for (i = 0; i < m->count; i++) {
        if (m->items[i].id == id) {
            m->sel = i;
            return;
        }
    }
}

void MenuSfx_AudioModeDemo(s32 a);

#define VAL (((MenuDesc*)p)->items[((MenuDesc*)p)->sel].id)

// Inverse of Menu_SyncSelections: writes the selected item of menu p (item id) to the settings field number p[2] — in
// gPlayerRecs, gSave or gMenuState; for the gang (0) also resets the nickname, for the player (0x21) updates menus 0x22
// and 0x23, for field 0x1C calls Snd_SetMono, and if the value changed, also MenuSfx_AudioModeDemo
// Обернене до Menu_SyncSelections: записує вибраний пункт меню p (ідентифікатор пункту) у поле налаштувань за номером
// p[2] — у gPlayerRecs, gSave чи gMenuState; для банди (0) ще скидає прізвисько, для гравця (0x21) оновлює меню 0x22 і
// 0x23, для поля 0x1C викликає Snd_SetMono, а якщо значення змінилося, ще й MenuSfx_AudioModeDemo
void Menu_StoreSelection(MenuDesc* p) {
    s32 changed = 0;

    if (p == NULL || p->items == NULL) {
        return;
    }
    switch (p->menuNo) {
    case 0:
        gPlayerRecs[0].gang = VAL;
        if (MS->inputEvents & 0xC0) {
            switch (gPlayerRecs[0].gang) {
            case 0:
            default:
                gPlayerRecs[0].alias = 0;
                Menu_SelectById(MENU(1), 0);
                break;
            case 1:
                gPlayerRecs[0].alias = 0;
                Menu_SelectById(MENU(2), 0);
                break;
            }
        }
        break;
    case 1:
    case 2:
        gPlayerRecs[0].alias = VAL;
        break;
    case 3:
    case 8:
    case 0xF:
    case 0x12:
    case 0x16:
        gSave.course = VAL;
        break;
    case 0xA:
        MS->recordTrack = VAL;
        break;
    case 4:
    case 5:
    case 0x10:
    case 0x13:
    case 0x17:
    case 0x18:
        gPlayerRecs[0].bike = VAL;
        break;
    case 7:
    case 0x3E:
        gPlayerRecs[gSave.curPlayer].bike = VAL;
        break;
    case 0x11:
    case 0x14:
    case 0x15:
    case 0x19:
        gPlayerRecs[1].bike = VAL;
        break;
    case 0x21:
        MS->player = VAL;
        Menu_SelectById(MENU(0x22), gPlayerRecs[MS->player].padLayout);
        Menu_SelectById(MENU(0x23), gPlayerRecs[MS->player].unk17);
        break;
    case 0x22:
        gPlayerRecs[MS->player].padLayout = VAL;
        break;
    case 6:
        gSave.rank = VAL;
        break;
    case 9:
        gSave.hotseatPlayers = VAL;
        break;
    case 0xB:
        gSave.opponents = VAL;
        break;
    case 0x24:
        MS->confirmYes = VAL;
        break;
    case 0xC:
        gSave.traffic = VAL;
        break;
    case 0x23:
        gPlayerRecs[MS->player].unk17 = VAL;
        break;
    case 0x1A:
        gPlayerRecs[0].monkey = VAL;
        break;
    case 0x1B:
        gPlayerRecs[1].monkey = VAL;
        break;
    case 0x1C: {
        SaveData* t = &gSave;
        s32 old = t->surround;
        s32 v = VAL;

        if (old != v) {
            changed = 1;
        }
        t->surround = VAL;
        Snd_SetMono(v == 0);
        if (changed) {
            MenuSfx_AudioModeDemo(t->surround);
        }
        break;
    }
    case 0x1D:
        gSave.viewLayout = VAL;
        break;
    case 0x1E:
        gSave.catchUp = VAL;
        break;
    case 0x20:
        gSave.songOn[MS->song] = VAL;
        MusSong_SetInPlaylist(MS->song, gSave.songOn[MS->song]);
        break;
    case 0x1F:
        MS->song = VAL;
        break;
    case 0xD:
        gSave.cops = VAL;
        break;
    case 0xE: {
        SaveData* t = &gSave;

        t->fugitive = VAL;
        t->course = VAL + 0x26;
        break;
    }
    }
    RODATA_PAD(); // in the original TU the jump table of the next function is 8-aligned / у TU оригіналу таблиця переходів наступної функції вирівняна на 8
}

#undef VAL

extern MenuDesc D_800812D0;
extern MenuDesc D_80081794;
extern MenuDesc D_800817C0;
extern MenuDesc D_80086064;
extern MenuDesc D_80086C90;
extern MenuDesc D_80086C98;
extern MenuDesc D_80086D30;
extern MenuDesc D_80086D80;
extern MenuDesc D_80086E28;
extern MenuDesc D_80086F84;
extern MenuDesc D_80086FF8;
extern MenuDesc D_8008706C;
extern MenuDesc D_80087098;
extern MenuDesc D_80087F40;
extern MenuDesc D_80088020;
extern MenuDesc D_800880B8;
extern MenuDesc D_800880C0;
extern MenuDesc D_800881A0;
extern MenuDesc D_80088310;
extern MenuDesc D_80088318;
extern MenuDesc D_80088320;
extern MenuDesc D_80088370;
extern MenuDesc D_80088378;
extern MenuDesc D_80088380;
extern MenuDesc D_80088460;
extern MenuDesc D_80088480;
extern MenuDesc D_80088488;
extern MenuDesc D_800884A8;
extern MenuDesc D_800884B0;
extern MenuDesc D_800884B8;
extern MenuDesc D_800884C0;
extern MenuDesc D_800884C8;
extern MenuDesc D_800884E8;
extern MenuDesc D_800884F0;
extern MenuDesc D_800884F8;
extern MenuDesc D_80088500;
extern MenuDesc D_80088BC8;

// Menu descriptor table gMenuDescs (37 entries): zeroes it and fills it with descriptor addresses
// Таблиця описів меню gMenuDescs (37 записів): обнуляє й заповнює адресами описів
void MenuDesc_InitTable(void) {
    s32 i;

    for (i = 0; i < 37; i++) {
        gMenuDescs[i] = NULL;
    }
    gMenuDescs[0] = &D_800812D0;
    gMenuDescs[1] = &D_80081794;
    gMenuDescs[2] = &D_800817C0;
    gMenuDescs[3] = &D_80086064;
    gMenuDescs[4] = &D_80086C90;
    gMenuDescs[5] = &D_80086C98;
    gMenuDescs[6] = &D_80087098;
    gMenuDescs[9] = &D_80086D80;
    gMenuDescs[11] = &D_800884B0;
    gMenuDescs[12] = &D_800884B8;
    gMenuDescs[13] = &D_800884C0;
    gMenuDescs[36] = &D_800884C8;
    gMenuDescs[8] = &D_80086FF8;
    gMenuDescs[10] = &D_8008706C;
    gMenuDescs[7] = &D_80086D30;
    gMenuDescs[14] = &D_80087F40;
    gMenuDescs[15] = &D_80088020;
    gMenuDescs[16] = &D_800880B8;
    gMenuDescs[17] = &D_800880C0;
    gMenuDescs[18] = &D_800881A0;
    gMenuDescs[19] = &D_80088310;
    gMenuDescs[20] = &D_80088320;
    gMenuDescs[21] = &D_80088318;
    gMenuDescs[22] = &D_80088460;
    gMenuDescs[23] = &D_80088370;
    gMenuDescs[24] = &D_80088378;
    gMenuDescs[25] = &D_80088380;
    gMenuDescs[26] = &D_80088480;
    gMenuDescs[27] = &D_80088488;
    gMenuDescs[28] = &D_800884F8;
    gMenuDescs[29] = &D_800884F0;
    gMenuDescs[30] = &D_800884E8;
    gMenuDescs[32] = &D_80088500;
    gMenuDescs[31] = &D_80088BC8;
    gMenuDescs[33] = &D_80086E28;
    gMenuDescs[34] = &D_80086F84;
    gMenuDescs[35] = &D_800884A8;
}

// Sets the selected item in each of the 37 gMenuDescs menus from the current settings: m[1] — source (gPlayerRecs,
// gSave or gMenuState), m[2] — field number; for some fields the item does not change
// Виставляє вибраний пункт у кожному з 37 меню gMenuDescs за поточними налаштуваннями: m[1] — джерело (gPlayerRecs,
// gSave чи gMenuState), m[2] — номер поля; для деяких полів пункт не змінюється
void Menu_SyncSelections(void) {
    s32 i;
    s32 id;

    for (i = 0; i < 37; i++) {
        MenuDesc* m = gMenuDescs[i];
        PlayerRec* r = gPlayerRecs;
        s8* t = (s8*)&gSave;
        MenuState* g = MS;

        if (m == NULL || m->items == NULL) {
            continue;
        }
        switch (m->kind) {
        case 1:
            id = r->gang;
            break;
        case 2:
            id = r->alias;
            break;
        case 3:
            switch (m->menuNo) {
            case 17:
            case 25:
                id = r[1].bike;
                break;
            case 21:
                id = r[1].bike;
                if (id >= 0x12) {
                    continue;
                }
                break;
            case 20:
                id = r[1].bike;
                if (id < 0x12) {
                    continue;
                }
                break;
            case 7:
                id = r[(u8)t[0x13]].bike;
                break;
            default:
                id = r->bike;
                break;
            }
            break;
        case 5:
            g->recordTrack = 0x38;
            continue;
        case 4:
            id = ((SaveData*)t)->course;
            break;
        case 6:
            id = ((SaveData*)t)->rank;
            break;
        case 10:
            switch (m->menuNo) {
            case 0x1A:
                id = r->monkey;
                break;
            case 0x1B:
                id = r[1].monkey;
                break;
            default:
                continue;
            }
            break;
        case 7:
            RODATA_PAD(); // in the original TU the third jump table is 8-aligned / у TU оригіналу третя таблиця переходів вирівняна на 8
            switch (m->menuNo) {
            case 11:
                id = ((SaveData*)t)->opponents;
                break;
            case 12:
                id = ((SaveData*)t)->traffic;
                break;
            case 35:
                id = r->unk17;
                break;
            case 13:
                id = ((SaveData*)t)->cops;
                break;
            case 28:
                id = ((SaveData*)t)->surround;
                break;
            case 29:
                id = (s8)((SaveData*)t)->viewLayout;
                break;
            case 30:
                id = (s8)((SaveData*)t)->catchUp;
                break;
            case 32:
                id = t[0xC0 + g->song];
                break;
            case 36:
                id = g->confirmYes;
                break;
            default:
                continue;
            }
            break;
        case 9:
            id = g->song;
            break;
        case 8:
            id = ((SaveData*)t)->fugitive;
            break;
        case 12:
            switch (m->menuNo) {
            case 0x21:
                g->player = 0;
                id = 0;
                break;
            case 0x22:
                id = r->padLayout;
                break;
            default:
                continue;
            }
            break;
        default:
            continue;
        }
        Menu_SelectById(m, id);
    }
}

void func_80063BFC(void) {
    s32 i;

    for (i = 0; i < 37; i++) {
        if (gMenuDescs[i] != NULL && gMenuDescs[i]->items != NULL) {
            gMenuDescs[i]->sel = Menu_FirstAvailItem(gMenuDescs[i]);
            Menu_StoreSelection(gMenuDescs[i]);
        }
    }
}

// Menu item label: string number, byte and color
// Підпис пункту меню: номер рядка, байт і колір
typedef struct {
    /* 0x0 */ s16 str;
    /* 0x2 */ u8 unk2;
    /* 0x3 */ u8 pad3;
    /* 0x4 */ s32 col;
} TextRec;

extern TextRec D_8009C4A8;
extern TextRec D_800810F8;
extern TextRec D_80081100;
extern TextRec D_80081108;
extern TextRec D_80081110;
extern TextRec D_80081118;
extern TextRec D_80081120;
s32 func_80072100(u8* p);
s32 Rank_NameStrId(u32 a, s32 b);

// Label for code id: for codes 0xE–0x38 — a string by game state (a "yes/no" toggle, rank number, number of players
// etc.) in a static entry, otherwise — a search for id in the entries of the current menu gCurMenu. Returns NULL if
// none
// Підпис для коду id: для кодів 0xE–0x38 — рядок за станом гри (вимикач «так/ні», номер звання, кількість гравців тощо)
// у статичному записі, інакше — пошук id у записах поточного меню gCurMenu. Повертає NULL, якщо немає
s16* Menu_LabelForId(u16 id) {
    TextRec* r = NULL;
    MenuState* m;
    MenuDesc* c;
    MenuItem* e;
    MenuItemRes* q;
    s32 i;

    switch (id) {
    case 0xE:
        RODATA_PAD();
        m = MS;
        if (m->iter == MS->screen && m->curItem != NULL && *(s16*)(m->curItem + 8) == 0xC) {
            if (func_80072100(m->curItem) == 1) {
                switch (gSave.rank) {
                case 0:
                case 2:
                case 4:
                default:
                    D_8009C4A8.str = *(u16*)(MS->curItem + 0x14) + 1;
                    break;
                case 1:
                    D_8009C4A8.str = 0x609;
                    break;
                case 3:
                    D_8009C4A8.str = 0x60A;
                    break;
                case 5:
                    D_8009C4A8.str = 0x60B;
                    break;
                }
            } else {
                D_8009C4A8.str = *(u16*)(m->curItem + 0x14) + 1;
            }
            D_8009C4A8.unk2 = 3;
            D_8009C4A8.col = 0xA08C8C;
            r = &D_8009C4A8;
        }
        break;
    case 0x22:
        D_800810F8.str = Rank_NameStrId(gSave.rank, gSave.mode);
        r = &D_800810F8;
        break;
    case 0x26:
        switch (gSave.hotseatPlayers) {
        case 1:
        default:
            D_80081118.str = 8;
            break;
        case 2:
            D_80081118.str = 9;
            break;
        case 3:
            D_80081118.str = 0xA;
            break;
        case 4:
            D_80081118.str = 0xB;
            break;
        case 5:
            D_80081118.str = 0xC;
            break;
        case 6:
            D_80081118.str = 0xD;
            break;
        }
        r = &D_80081118;
        break;
    case 0x29:
        switch (gPlayerRecs[0].monkey) {
        case 0:
        default:
            D_80081120.str = 0xC6;
            break;
        case 1:
            D_80081120.str = 0xC4;
            break;
        case 2:
            D_80081120.str = 0xC5;
            break;
        }
        r = &D_80081120;
        break;
    case 0x2A:
        switch (gPlayerRecs[1].monkey) {
        case 0:
        default:
            D_80081120.str = 0xC6;
            break;
        case 1:
            D_80081120.str = 0xC4;
            break;
        case 2:
            D_80081120.str = 0xC5;
            break;
        }
        r = &D_80081120;
        break;
    case 0x23:
        if (gSave.opponents != 0) {
            D_80081100.str = 6;
        } else {
            D_80081100.str = 7;
        }
        r = &D_80081100;
        break;
    case 0x20:
        switch ((s8)gSave.viewLayout) {
        case 1:
            break;
        case 0:
            D_80081120.str = 0xC8;
            r = &D_80081120;
            break;
        case 2:
            D_80081120.str = 0xC9;
            r = &D_80081120;
            break;
        }
        break;
    case 0x21:
        if ((s8)gSave.catchUp != 0) {
            D_80081120.str = 6;
        } else {
            D_80081120.str = 7;
        }
        r = &D_80081120;
        break;
    case 0x24:
        if (gSave.traffic != 0) {
            D_80081108.str = 6;
        } else {
            D_80081108.str = 7;
        }
        r = &D_80081108;
        break;
    case 0x2B:
        if (gSave.surround != 0) {
            D_80081108.str = 0xB8;
        } else {
            D_80081108.str = 0xB7;
        }
        r = &D_80081108;
        break;
    case 0x2C:
        if (gPlayerRecs[MS->player].unk17 != 0) {
            D_80081120.str = 6;
        } else {
            D_80081120.str = 7;
        }
        r = &D_80081120;
        break;
    case 0x25:
        if (gSave.cops != 0) {
            D_80081110.str = 6;
        } else {
            D_80081110.str = 7;
        }
        r = &D_80081110;
        break;
    case 0x27:
        if (gSave.songOn[MS->song] != 0) {
            D_80081120.str = 6;
        } else {
            D_80081120.str = 7;
        }
        r = &D_80081120;
        break;
    case 0x38:
        if (MS->confirmYes != 0) {
            D_80081108.str = 4;
        } else {
            D_80081108.str = 5;
        }
        r = &D_80081108;
        break;
    default:
        c = gCurMenu;
        if (c != NULL) {
            if (c->items != NULL) {
                e = &c->items[c->sel];
                q = e->res;
                for (i = 0; i < e->numRes; i++) {
                    if (q[i].id == id) {
                        r = (TextRec*)q[i].data;
                        break;
                    }
                }
            }
        }
        break;
    }
    return (s16*)r;
}

// Data (offset 4) of the first resource of the current gCurMenu menu item with id id; NULL if none
// Дані (зміщення 4) першого ресурсу поточного пункту меню gCurMenu з ідентифікатором id; NULL, якщо немає
u8* MenuItem_FindRes(u16 id) {
    MenuDesc* p = gCurMenu;
    u8* r = NULL;
    s32 i;

    if (p != NULL && p->items != NULL) {
        MenuItem* e = &p->items[p->sel];
        s32 n = e->numRes;
        MenuItemRes* q = e->res;

        for (i = 0; i < n; i++) {
            if (q[i].id == id) {
                r = q[i].data;
                break;
            }
        }
    }
    return r;
}

// Data (offset 4) of the first type 4 resource of the current gCurMenu menu item; NULL if none
// Дані (зміщення 4) першого ресурсу поточного пункту меню gCurMenu типу 4; NULL, якщо немає
u8* MenuItem_FindResType4(void) {
    MenuDesc* p = gCurMenu;
    u8* r = NULL;
    s32 i;

    if (p != NULL && p->items != NULL) {
        MenuItem* e = &p->items[p->sel];
        s32 n = e->numRes;
        MenuItemRes* q = e->res;

        for (i = 0; i < n; i++) {
            if (q[i].type == 4) {
                r = q[i].data;
                break;
            }
        }
    }
    return r;
}


// Writes bit 1 << k to MS->itemMask for k = 1..5; for 0 and other values — 1.
// splat mistakenly split the case 1–5 bodies into func_8006428C…func_800642CC.
// Записує в MS->itemMask біт 1 << k для k = 1..5; для 0 і решти значень — 1.
// splat помилково виокремив тіла case 1–5 у func_8006428C…func_800642CC.
void Menu_SetItemMask(s32 k) {
    switch (k) {
    default:
    case 0:
        MS->itemMask = 1;
        break;
    case 1:
        MS->itemMask = 2;
        break;
    case 2:
        MS->itemMask = 4;
        break;
    case 3:
        MS->itemMask = 8;
        break;
    case 4:
        MS->itemMask = 0x10;
        break;
    case 5:
        MS->itemMask = 0x20;
        break;
    }
}

// Previous available item of table t before the current t[3] (wrapping around, conditions as in Menu_CountItems); if
// there are no others — t[3]
// Попередній доступний пункт таблиці t від поточного t[3] (по колу, умови як у Menu_CountItems); якщо інших немає —
// t[3]
s32 Menu_PrevItem(MenuDesc* t) {
    s32 i = t->sel - 1;

    if (i < 0) {
        i = t->count - 1;
    }
    while (i != t->sel) {
        MenuItem* e = &t->items[i];
        u8 fl;

        if (!(e->mask & MS->itemMask)) {
            goto next;
        }
        if (e->type == 4 && ((gSave.coursesWon[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        if (e->type == 8 && ((gSave.fugitivesCaught[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        fl = e->flags;
        if ((fl & 0x40) && gPads[MS->player].analog == 0) {
            goto next;
        }
        if ((fl & 0x20) && gPads[MS->player].analog != 0) {
            goto next;
        }
        if (!(fl & 0x80) || (D_800D70E0[1] >> 4) == 8) {
            break;
        }
    next:
        i--;
        if (i < 0) {
            i = t->count - 1;
        }
    }
    return i;
}

// Next available item of table t after the current t[3] (wrapping around, conditions as in Menu_CountItems); if there
// are no others — t[3]
// Наступний доступний пункт таблиці t після поточного t[3] (по колу, умови як у Menu_CountItems); якщо інших немає —
// t[3]
s32 Menu_NextItem(MenuDesc* t) {
    s32 i = t->sel + 1;

    if (i >= t->count) {
        i = 0;
    }
    while (i != t->sel) {
        MenuItem* e = &t->items[i];
        u8 fl;

        if (!(e->mask & MS->itemMask)) {
            goto next;
        }
        if (e->type == 4 && ((gSave.coursesWon[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        if (e->type == 8 && ((gSave.fugitivesCaught[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        fl = e->flags;
        if ((fl & 0x40) && gPads[MS->player].analog == 0) {
            goto next;
        }
        if ((fl & 0x20) && gPads[MS->player].analog != 0) {
            goto next;
        }
        if (!(fl & 0x80) || (D_800D70E0[1] >> 4) == 8) {
            break;
        }
    next:
        i++;
        if (i >= t->count) {
            i = 0;
        }
    }
    return i;
}

void MenuSfx_Play(u32 id);
// Moves t[3] to the previous available item of table t (like Menu_PrevItem) and plays sound 1, or sound 4 if there are
// no others
// Переводить t[3] на попередній доступний пункт таблиці t (як Menu_PrevItem) і грає звук 1, а якщо інших немає — звук 4
void Menu_PrevItemSfx(MenuDesc* t) {
    s32 i = t->sel - 1;

    if (i < 0) {
        i = t->count - 1;
    }
    while (i != t->sel) {
        MenuItem* e = &t->items[i];
        u8 fl;

        if (!(e->mask & MS->itemMask)) {
            goto next;
        }
        if (e->type == 4 && ((gSave.coursesWon[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        if (e->type == 8 && ((gSave.fugitivesCaught[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        fl = e->flags;
        if ((fl & 0x40) && gPads[MS->player].analog == 0) {
            goto next;
        }
        if ((fl & 0x20) && gPads[MS->player].analog != 0) {
            goto next;
        }
        if (!(fl & 0x80) || (D_800D70E0[1] >> 4) == 8) {
            break;
        }
    next:
        i--;
        if (i < 0) {
            i = t->count - 1;
        }
    }
    if (i != t->sel) {
        MenuSfx_Play(1);
    } else {
        MenuSfx_Play(4);
    }
    t->sel = i;
}

// Moves t[3] to the next available item of table t (like Menu_NextItem) and plays sound 1, or sound 4 if there are no
// others
// Переводить t[3] на наступний доступний пункт таблиці t (як Menu_NextItem) і грає звук 1, а якщо інших немає — звук 4
void Menu_NextItemSfx(MenuDesc* t) {
    s32 i = t->sel + 1;

    if (i >= t->count) {
        i = 0;
    }
    while (i != t->sel) {
        MenuItem* e = &t->items[i];
        u8 fl;

        if (!(e->mask & MS->itemMask)) {
            goto next;
        }
        if (e->type == 4 && ((gSave.coursesWon[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        if (e->type == 8 && ((gSave.fugitivesCaught[e->id >> 3] >> (e->id & 7)) & 1)) {
            goto next;
        }
        fl = e->flags;
        if ((fl & 0x40) && gPads[MS->player].analog == 0) {
            goto next;
        }
        if ((fl & 0x20) && gPads[MS->player].analog != 0) {
            goto next;
        }
        if (!(fl & 0x80) || (D_800D70E0[1] >> 4) == 8) {
            break;
        }
    next:
        i++;
        if (i >= t->count) {
            i = 0;
        }
    }
    if (i != t->sel) {
        MenuSfx_Play(1);
    } else {
        MenuSfx_Play(4);
    }
    t->sel = i;
}

// Number of items in table t (t[0] entries of 12 bytes at t+4) currently available: the item mask intersects
// MS->itemMask; for type 4 the track is not won yet (gSave.coursesWon), for type 8 the fugitive is not caught yet
// (gSave.fugitivesCaught); flags 0x20/0x40/0x80 match the controller (digital / analog / multitap)
// Кількість пунктів таблиці t (t[0] записів по 12 байтів у t+4), доступних зараз: маска пункту перетинається з
// MS->itemMask; для типу 4 трасу ще не виграно (gSave.coursesWon), для типу 8 утікача ще не спіймано
// (gSave.fugitivesCaught); прапорці 0x20/0x40/0x80 відповідають контролеру (цифровий / аналоговий / мультитап)
s32 Menu_CountItems(MenuDesc* t) {
    s32 n = 0;
    s32 i;

    for (i = 0; i < t->count; i++) {
        MenuItem* e = &t->items[i];
        u8 fl;

        if (!(e->mask & MS->itemMask)) {
            continue;
        }
        if (e->type == 4 && ((gSave.coursesWon[e->id >> 3] >> (e->id & 7)) & 1)) {
            continue;
        }
        if (e->type == 8 && ((gSave.fugitivesCaught[e->id >> 3] >> (e->id & 7)) & 1)) {
            continue;
        }
        fl = e->flags;
        if ((fl & 0x40) && gPads[MS->player].analog == 0) {
            continue;
        }
        if ((fl & 0x20) && gPads[MS->player].analog != 0) {
            continue;
        }
        if ((fl & 0x80) && (D_800D70E0[1] >> 4) != 8) {
            continue;
        }
        n++;
    }
    return n;
}

void func_80064B30(s32 a, u8* p) {
    MenuState* g = MS;

    g->slider = NULL;
    g->sliderOut = NULL;
    if (p != NULL && *(s16*)(p + 8) == 0x11) {
        s32 k;

        p += 0x10;
        k = *(u16*)(p + 0x54);
        if (k < 6) {
            if (k >= 0) {
                u8* e = D_8009C548 + p[0x56] * 16;

                g->slider = (struct Slider*)e;
                g->sliderOut = &D_800D81AC[p[0x56]];
                *(s32*)(e + 0xC) = *g->sliderOut;
            }
        }
    }
}

// Entry D_8009C548[r[0x56]] (16 bytes) if r->unk54 < 6, otherwise NULL
// Запис D_8009C548[r[0x56]] (16 байтів), якщо r->unk54 < 6, інакше NULL
u8* Menu_ProfileEntry(u8* r) {
    s32 k = *(u16*)(r + 0x54);
    u8* p = NULL;

    if (k < 6) {
        if (k >= 0) {
            p = &D_8009C548[r[0x56] * 16];
        }
    }
    return p;
}

void func_80064BE4(void) {
    D_80088C40 = 0;
    D_80088C44 = 0;
    EnterCriticalSection();
    VSync_Install();
    VSync_SetCb(Menu_VSyncHandler);
    ExitCriticalSection();
}

extern volatile s32 D_80088C48;

// Menu VSync handler: increments the frame counters and calls Frame_VSyncCb; while gDisp->unk4 == 0 and fewer than 2
// VSyncs (4 if bit 0 is set in MS->flags) have passed since the frame start, calls it with unk4 temporarily set to 1.
// Also decrements timer D_80088C48 and calls func_800600F8
// Обробник VSync меню: збільшує лічильники кадрів і викликає Frame_VSyncCb; поки gDisp->unk4 == 0 і з початку кадру
// минуло менш як 2 VSync (4, якщо в MS->flags біт 0), викликає його, тимчасово поставивши unk4 = 1.
// Також зменшує таймер D_80088C48 і викликає func_800600F8
void Menu_VSyncHandler(void) {
    D_80088C40++;
    D_80088C44++;
    if (gDisp->unk4 == 0 && (MS->flags & 1) && (u32)D_80088C44 < 4) {
        gDisp->unk4 = 1;
        Frame_VSyncCb();
        gDisp->unk4 = 0;
    } else if (gDisp->unk4 == 0 && (u32)D_80088C44 < 2) {
        gDisp->unk4 = 1;
        Frame_VSyncCb();
        gDisp->unk4 = 0;
    } else {
        Frame_VSyncCb();
    }
    (*(volatile s32*)&D_8005ACAC)++;
    (*(volatile u32*)&D_80088C50)++;
    (*(volatile s32*)&D_80088C4C)++;
    if (D_80088C48 != 0) {
        D_80088C48--;
    }
    func_800600F8();
}

typedef struct {
    /* 0x00 */ u32 flags; // bit 0 — 8-bit texture, bit 1 — 16-bit (MenuTex_Upload) / біт 0 — 8-бітна текстура, біт 1 — 16-бітна (MenuTex_Upload)
    /* 0x04 */ u8* P32 blk; // image block in the texture file / блок зображення у файлі текстур
    /* 0x08 */ u8* P32 file;
    /* 0x0C */ s32 id;
    /* 0x10 */ u16 x;
    /* 0x12 */ u16 y;
    /* 0x14 */ u16 w;
    /* 0x16 */ u16 h;
    /* 0x18 */ u16 u;
    /* 0x1A */ u16 v;
    /* 0x1C */ u16 tpage;
    /* 0x1E */ u16 clut;
    /* 0x20 */ u16 type; // block type (0x40–0x42) / тип блоку (0x40–0x42)
    /* 0x22 */ u8 pad22[6]; // size 0x28 comes from the MenuFont_Upload stack frame; in table D_8009DDE0 the stride is 0x24 / розмір 0x28 — з кадру стеку MenuFont_Upload; у таблиці D_8009DDE0 крок 0x24
} TexLoad;

extern s32 D_80088E0C[];
extern u8 D_8009DDE0[];
s16* MenuPic_VramPos(s32 a, s32 b);
s32 func_8007A618(u32 id);

// For a block with a palette (0x40, 0x41): VRAM coordinates, texture page (mode — color depth bits), u/v in it (shift —
// x shift per pixel) and depth flag fl in d->flags. With fl = 0 GCC keeps the d->flags read, as in the original
// Для блоку з палітрою (0x40, 0x41): координати у VRAM, сторінка текстури (mode — біти глибини кольору), u/v у ній
// (shift — зсув x на піксель) і прапорець глибини fl у d->flags. З fl = 0 GCC лишає читання d->flags, як в оригіналі
static inline void TexLoad_SetBlk(TexLoad* d, u8* blk, s32 mode, s32 shift, u32 fl) {
    d->x = ((TimBlk*)blk)->x;
    d->y = *(u16*)(blk + 0xE) & 0xFFF;
    d->w = *(u16*)(blk + 4);
    d->h = *(u16*)(blk + 6);
    d->tpage = (s16)(d->y & 0x100) >> 4 | ((d->x & 0x3FF) >> 6 | mode) | (d->y & 0x200) << 2;
    d->u = (*(s32*)(blk + 0xC) & 0xFFF) % 64 << shift;
    d->v = (*(s16*)(blk + 0xE) & 0xFFF) % 256;
    d->flags |= fl;
}

// Loads texture file dir+name and fills table out (0x24-byte entries, at most max): VRAM coordinates are taken from the
// block itself; with up uploads the image and palette to VRAM. Returns the file data or NULL
// Завантажує файл текстур dir+name і заповнює таблицю out (записи по 0x24 байти, не більш як max): координати у VRAM
// беруться із самого блоку; з up вивантажує зображення й палітру у VRAM. Повертає дані файлу або NULL
u8* TexFile_Load(char* name, char* dir, s32 up, u8* out, s32 max, u16* count) {
    static const char fmt[8] = "%s%s\0\0\xB0\x8F"; // the tail after NUL is garbage from the original rodata / хвіст після NUL — сміття з rodata оригіналу
    Rect16 r;
    char path[128];
    u8* P32 file; // File_LoadAllocOnDevice stores a 32-bit pointer here / File_LoadAllocOnDevice пише сюди 32-бітний покажчик
    s32 size;
    s32 i;
    u8* ent;
    u8* blk;
    u32 n;
    TexLoad* d;

    file = NULL;
    sprintf(path, fmt, dir, name);
    if (File_LoadAllocOnDevice(path, gFileDevice, (void* P32*)&file, &size, 0) < 0) {
        return NULL;
    }
    *count = *(u16*)(file + 8);
    for (i = 0; i < *(s32*)(file + 8); i++) {
        if (i == max) {
            break;
        }
        d = (TexLoad*)(out + i * 0x24);
        ent = file + 0x10 + i * 8;
        blk = file + *(s32*)(ent + 4);
        d->id = *(s32*)ent;
        d->type = blk[0];
        d->file = file;
        d->blk = blk;
        switch (blk[0]) {
        case 0x23:
            break;
        case 0x40:
            TexLoad_SetBlk(d, blk, 0x100, 2, 0);
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = (s16)d->w >> 2;
                r.h = d->h;
                LoadImage(&r, blk + 0x10);
            }
            n = *(u32*)blk >> 8;
            if (n != 0) {
                blk += n;
                if (blk[0] == 0x23 && up) {
                    r.x = ((TimBlk*)blk)->x;
                    r.y = *(u16*)(blk + 0xE) & 0xFFF;
                    r.w = *(u16*)(blk + 4);
                    r.h = *(u16*)(blk + 6);
                    LoadImage(&r, blk + 0x10);
                    d->clut = (*(u32*)(blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(blk + 0xC) >> 4 & 0x3F);
                }
            }
            break;
        case 0x41:
            TexLoad_SetBlk(d, blk, 0x80, 1, 1);
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = (s16)d->w >> 1;
                r.h = d->h;
                LoadImage(&r, blk + 0x10);
            }
            n = *(u32*)blk >> 8;
            if (n != 0) {
                blk += n;
                if (blk[0] == 0x23 && up) {
                    r.x = ((TimBlk*)blk)->x;
                    r.y = *(u16*)(blk + 0xE) & 0xFFF;
                    r.w = *(u16*)(blk + 4);
                    r.h = *(u16*)(blk + 6);
                    LoadImage(&r, blk + 0x10);
                    d->clut = (*(u32*)(blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(blk + 0xC) >> 4 & 0x3F);
                }
            }
            break;
        case 0x42:
            d->x = ((TimBlk*)blk)->x;
            d->y = *(u16*)(blk + 0xE) & 0xFFF;
            d->w = *(u16*)(blk + 4);
            d->h = *(u16*)(blk + 6);
            d->tpage = 0x100 | (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
            d->clut = 0;
            d->u = (*(s32*)(blk + 0xC) & 0xFFF) % 64;
            d->v = (*(s16*)(blk + 0xE) & 0xFFF) % 256;
            d->flags |= 2;
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = d->w;
                r.h = d->h;
                LoadImage(&r, blk + 0x10);
            }
            break;
        }
    }
    return file;
}

// Player names for table D_80088C54 (overlay data): GCC emits the initializer strings in reverse order
// Імена гравців для таблиці D_80088C54 (дані оверлея): GCC виводить рядки ініціалізатора у зворотному порядку
static const char D_8005B98C[12] = "Player 6";
static const char D_8005B998[12] = "Player 5";
static const char D_8005B9A4[12] = "Player 4";
static const char D_8005B9B0[12] = "Player 3";
static const char D_8005B9BC[12] = "Player 2";
static const char D_8005B9C8[12] = "Player 1";

// For a block with a palette (0x40, 0x41): VRAM position from q, texture page (mode — color depth bits), u/v in it
// (shift — x shift per pixel) and depth flag fl in d->flags. With fl = 0 GCC keeps the d->flags read, as in the
// original
// Для блоку з палітрою (0x40, 0x41): положення у VRAM з q, сторінка текстури (mode — біти глибини кольору), u/v у ній
// (shift — зсув x на піксель) і прапорець глибини fl у d->flags. З fl = 0 GCC лишає читання d->flags, як в оригіналі
static inline void TexLoad_SetPos(TexLoad* d, u8* blk, s16* q, s32 mode, s32 shift, u32 fl) {
    *(Rect16*)&d->x = *(Rect16*)q;
    d->w = *(u16*)(blk + 4);
    d->h = *(u16*)(blk + 6);
    d->tpage = (s16)(d->y & 0x100) >> 4 | ((d->x & 0x3FF) >> 6 | mode) | (d->y & 0x200) << 2;
    d->u = (s16)d->x % 64 << shift;
    d->v = (s16)d->y % 256;
    d->flags |= fl;
}

// Loads textures of file p+4 into table D_8009DDE0 (entry by id in D_80088E0C, VRAM position from MenuPic_VramPos) and,
// with bit 11 in p[0], uploads them to VRAM; marks entries with flags 0x10000000/0x20000000/0x100000
// Завантажує текстури файлу p+4 у таблицю D_8009DDE0 (запис — за ідентифікатором у D_80088E0C, положення у VRAM — з
// MenuPic_VramPos) і, з бітом 11 у p[0], вивантажує їх у VRAM; позначає записи прапорцями
// 0x10000000/0x20000000/0x100000
void MenuTex_LoadFile(u8* p) {
    s32 up = *(u16*)p >> 11 & 1;
    u8* file = *(u8* P32*)(p + 4);
    s32 k;
    s32 i;
    u8* ent;
    u8* blk;
    TexLoad* d;
    s16* q;
    Rect16 r;
    u32 n;

    for (k = 0; k < *(s32*)(file + 8); k++) {
        ent = file + 0x10 + k * 8;
        blk = file + *(s32*)(ent + 4);
        for (i = 0; i < 0x12C; i++) {
            if (D_80088E0C[i] == *(s32*)ent) {
                break;
            }
        }
        if (i == 0x12C) {
            continue;
        }
        d = (TexLoad*)(D_8009DDE0 + i * 0x24);
        d->id = *(s32*)ent;
        d->type = blk[0];
        d->file = file;
        d->blk = blk;
        q = MenuPic_VramPos(*(s32*)ent, 0);
        if (q == NULL) {
            continue;
        }
        switch (blk[0]) {
        case 0x23:
            break;
        case 0x40:
            TexLoad_SetPos(d, blk, q, 0, 2, 0);
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = (s16)d->w >> 2;
                r.h = d->h;
                LoadImage(&r, blk + 0x10);
            }
            n = *(u32*)blk >> 8;
            if (n != 0) {
                blk += n;
                if (blk[0] == 0x23 && up) {
                    r.x = ((TimBlk*)blk)->x;
                    r.y = *(u16*)(blk + 0xE) & 0xFFF;
                    r.w = *(u16*)(blk + 4);
                    r.h = *(u16*)(blk + 6);
                    LoadImage(&r, blk + 0x10);
                    d->clut = (*(u32*)(blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(blk + 0xC) >> 4 & 0x3F);
                }
            }
            break;
        case 0x41:
            TexLoad_SetPos(d, blk, q, 0x80, 1, 1);
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = (s16)d->w >> 1;
                r.h = d->h;
                LoadImage(&r, blk + 0x10);
            }
            n = *(u32*)blk >> 8;
            if (n != 0) {
                blk += n;
                if (blk[0] == 0x23 && up) {
                    r.x = ((TimBlk*)blk)->x;
                    r.y = *(u16*)(blk + 0xE) & 0xFFF;
                    r.w = *(u16*)(blk + 4);
                    r.h = *(u16*)(blk + 6);
                    LoadImage(&r, blk + 0x10);
                    d->clut = (*(u32*)(blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(blk + 0xC) >> 4 & 0x3F);
                }
            }
            break;
        case 0x42:
            *(Rect16*)&d->x = *(Rect16*)q;
            d->w = *(u16*)(blk + 4);
            d->h = *(u16*)(blk + 6);
            d->tpage = 0x100 | (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
            d->clut = 0;
            d->u = (s16)d->x % 64;
            d->v = (s16)d->y % 256;
            d->flags |= 2;
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = d->w;
                r.h = d->h;
                LoadImage(&r, blk + 0x10);
            }
            break;
        }
        ((TexLoad*)(D_8009DDE0 + i * 0x24))->flags |= 0x10000000;
        if (up) {
            ((TexLoad*)(D_8009DDE0 + i * 0x24))->flags |= 0x20000000;
        } else {
            ((TexLoad*)(D_8009DDE0 + i * 0x24))->flags &= ~0x20000000;
        }
        if (func_8007A618(((TexLoad*)(D_8009DDE0 + i * 0x24))->id)) {
            ((TexLoad*)(D_8009DDE0 + i * 0x24))->flags |= 0x100000;
        }
    }
}

void func_80065768(u8* p) {
    Rect16 r;

    r.x = *(s16*)(p + 0x10);
    r.y = *(s16*)(p + 0x12);
    r.w = *(s16*)(p + 0x14);
    r.h = *(s16*)(p + 0x16);
    LoadImage(&r, (u32*)(*(u8* P32*)(p + 4) + 0x10));
}

// Uploads image block t (0x40 — 4-bit, 0x41 — 8-bit, 0x42 — 16-bit) to VRAM at the coordinates from d
// and computes the texture page and u/v; for a 4- or 8-bit block also uploads the following palette 0x23
// Вивантажує у VRAM блок зображення t (0x40 — 4-бітний, 0x41 — 8-бітний, 0x42 — 16-бітний) за координатами з d
// і рахує сторінку текстури та u/v; для 4- й 8-бітного блоку вивантажує ще й палітру 0x23, що йде за ним
void MenuTex_Upload(u8* t, TexLoad* d) {
    Rect16 r;
    u32 n;

    switch (t[0]) {
    case 0x23:
        break;
    case 0x40:
        d->tpage = (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
        d->u = (s16)d->x % 64 * 4;
        d->v = (s16)d->y % 256;
        r.x = d->x;
        r.y = d->y;
        r.w = (s16)d->w >> 2;
        r.h = d->h;
        LoadImage(&r, t + 0x10);
        n = *(u32*)t >> 8;
        if (n != 0) {
            t += n;
            if (t[0] == 0x23) {
                r.x = ((TimBlk*)t)->x;
                r.y = *(u16*)(t + 0xE) & 0xFFF;
                r.w = *(u16*)(t + 4);
                r.h = *(u16*)(t + 6);
                LoadImage(&r, t + 0x10);
                d->clut = (*(u32*)(t + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(t + 0xC) >> 4 & 0x3F);
            }
        }
        break;
    case 0x41:
        d->tpage = 0x80 | (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
        d->u = (s16)d->x % 64 * 2;
        d->v = (s16)d->y % 256;
        d->flags |= 1;
        r.x = d->x;
        r.y = d->y;
        r.w = (s16)d->w >> 1;
        r.h = d->h;
        LoadImage(&r, t + 0x10);
        n = *(u32*)t >> 8;
        if (n != 0) {
            t += n;
            if (t[0] == 0x23) {
                r.x = ((TimBlk*)t)->x;
                r.y = *(u16*)(t + 0xE) & 0xFFF;
                r.w = *(u16*)(t + 4);
                r.h = *(u16*)(t + 6);
                LoadImage(&r, t + 0x10);
                d->clut = (*(u32*)(t + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(t + 0xC) >> 4 & 0x3F);
            }
        }
        break;
    case 0x42:
        d->clut = 0;
        d->tpage = 0x100 | (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
        d->u = (s16)d->x % 64;
        d->v = (s16)d->y % 256;
        d->flags |= 2;
        r.x = d->x;
        r.y = d->y;
        r.w = d->w;
        r.h = d->h;
        LoadImage(&r, t + 0x10);
        break;
    }
}

void func_80065B10(void) {
    s32 i = 0;

    if (D_8005AE74 == 0) {
        GameState* gs;

        D_8005AE74 = 1;
        for (; i < 4; i++) {
            gFonts[i].unk0 = 0;
            gFonts[i].unk4 = NULL;
        }
        D_8005B554 = 0;
        D_8005B540 = 0;
        gClutNext = 0;
        D_8005B544 = NULL;
        D_8005AE78 = 0;
        gs = gGameState;
        D_8005B54E = (gVramLayout[gs->numPlayers - 1].slot[19].page & 0xF) << 6;
        {
            u8* e = (u8*)gVramLayout + (gs->numPlayers - 1) * 0x58;
            s32 hi = e[0x4E];
            s32 lo = e[0x4D];

            D_8005B548 = 0x3C0;
            D_8005B54A = 0x100;
            D_8005B550 = lo + ((hi & 0x10) << 4);
        }
    }
    for (i = 0; i < 3; i++) {
        gMenuFontSlots[i] = -1;
    }
}

void func_80065C38(void) {
    s32 i;

    if (D_8005AE74 != 0) {
        for (i = 0; i < 4; i++) {
            Font_Free(i);
        }
        D_8005B554 = 0;
        D_8005B540 = 0;
        D_8005B544 = 0;
        gClutNext = 0;
    }
    Font_FreeStrings();
    D_8005AE74 = 0;
}

void MenuFont_Upload(s8 slot);

// Attaches the font of resource p: takes a free one of the four gFonts slots (first the one after D_8005B540), makes it
// current (D_8005B554), stores data p+4, the character table (+0x14) and the header (+0x1C); with flag 0x800 uploads it
// to VRAM at once (MenuFont_Upload). Subtype p[3] 1–3 writes the slot to gMenuFontSlots[0][0], [2], [1]; for a used
// font computes the largest bytes +3 and +8 of the character entries (maxW, maxH). Returns the slot or -1
// Підключає шрифт ресурсу p: бере вільний із чотирьох слотів gFonts (спершу наступний після D_8005B540), робить його
// поточним (D_8005B554), запам'ятовує дані p+4, таблицю символів (+0x14) і заголовок (+0x1C); з прапорцем 0x800 одразу
// вивантажує у VRAM (MenuFont_Upload). Підтип p[3] 1–3 записує слот у gMenuFontSlots[0][0], [2], [1]; для зайнятого
// шрифту рахує найбільші байти +3 і +8 записів символів (maxW, maxH). Повертає слот або -1
s8 MenuFont_Attach(u8* p) {
    s8 slot = -1;
    s32 i;
    u8* d;

    if (gClutNext == 0) {
        D_8005B554->clut = Clut_Upload(D_80053A68, (s16)D_8005B548, (s16)D_8005B54A);
        D_8005B54A++;
    }
    i = D_8005B540 + 1;
    if (i >= 4) {
        i = 0;
    }
    if (gFonts[i].unk0 == 0) {
        slot = i;
    } else {
        for (i = 0; i < 4; i++) {
            if (gFonts[i].unk0 == 0) {
                slot = i;
                break;
            }
        }
    }
    d = *(u8* P32*)(p + 4);
    if (slot != -1) {
        D_8005B540 = slot;
        D_8005B554 = &gFonts[slot];
        D_8005B554->unk0 = 1;
        D_8005B554->unk4 = d;
        D_8005B554->unk8 = d + *(s32*)(d + 0x14);
        D_8005B554->hdr = d + *(s32*)(d + 0x1C);
        if (*(u16*)p & 0x800) {
            MenuFont_Upload(slot);
        }
    }
    switch (p[3]) {
    case 1:
        gMenuFontSlots[0] = slot;
        break;
    case 2:
        gMenuFontSlots[2] = slot;
        break;
    case 3:
        gMenuFontSlots[1] = slot;
        break;
    }
    if (D_8005B554->unk0 == 1) {
        D_8005B554->maxW = 0;
        D_8005B554->maxH = 0;
        for (i = 0; i < *(u16*)((u8*)D_8005B554->unk4 + 0xA); i++) {
            u8* c = D_8005B554->unk8 + i * 11;

            if (c[3] > D_8005B554->maxW) {
                D_8005B554->maxW = c[3];
            }
            if (D_8005B554->maxH < (s8)c[8]) {
                D_8005B554->maxH = (s8)c[8];
            }
        }
    }
    return slot;
}

// Attaches the loaded string file (pointer at p+4): the offsets in the table become pointers, the table becomes
// D_8005B544 (StrEnt — so that the write to the table does not alias D_8005AE78 and the loop condition reads its copy)
// Підключає завантажений файл рядків (покажчик у p+4): зміщення в таблиці стають покажчиками, таблиця — D_8005B544
// (StrEnt — щоб запис у таблицю не перетинався з D_8005AE78 і умова циклу читала її копію)
void StrFile_Attach(u8* p) {
    StrEnt* t;
    s32 i;

    D_8005AE78 = *(StrHdr* P32*)(p + 4);
    t = (StrEnt*)((u8*)D_8005AE78 + (D_8005AE78->unk10 + 0x10));
    for (i = 0; i < D_8005AE78->count; i++) {
        t[i].ofs += (s32)D_8005AE78 + D_8005AE78->unk10;
    }
    D_8005B544 = (void* P32*)t;
}

// Image block 0x40 in a texture file: VRAM coordinates, texture page and u/v in it, upload (LoadImage); if a palette
// block 0x23 follows, uploads the palette too and computes clut. Returns t
// Блок зображення 0x40 у файлі текстур: координати у VRAM, сторінка текстури й u/v у ній, вивантаження (LoadImage);
// якщо за ним іде блок палітри 0x23 — вивантажує й палітру та рахує clut. Повертає t
u8* TexBlk_Upload(u8* t, TexLoad* d) {
    Rect16 r;
    u8* c;
    u32 n;

    switch (t[0]) {
    case 0x23:
        break;
    case 0x40:
        d->x = ((TimBlk*)t)->x;
        d->y = *(u16*)(t + 0xE) & 0xFFF;
        d->w = *(u16*)(t + 4);
        d->h = *(u16*)(t + 6);
        d->tpage = (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
        d->u = (*(s32*)(t + 0xC) & 0xFFF) % 64 << 2;
        d->v = (*(s16*)(t + 0xE) & 0xFFF) % 256;
        r.x = d->x;
        r.y = d->y;
        r.w = (s16)d->w >> 2;
        r.h = d->h;
        LoadImage(&r, t + 0x10);
        n = *(u32*)t >> 8;
        if (n != 0) {
            c = t + n * 16;
            if (c[0] != 0x23) {
                return t;
            }
            r.x = ((TimBlk*)c)->x;
            r.y = *(u16*)(c + 0xE) & 0xFFF;
            r.w = *(u16*)(c + 4);
            r.h = *(u16*)(c + 6);
            LoadImage(&r, c + 0x10);
            d->clut = (*(u32*)(c + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)(c + 0xC) >> 4 & 0x3F);
        }
        break;
    case 0x41:
    case 0x42:
        break;
    }
    return t;
}

// Like Font_Upload (I): uploads font slot to VRAM at x = D_8005B548, y = D_8005B54A (then y advances by the height) and
// makes it current (D_8005B554). If gClutNext == 0, first stores into clut the result of Clut_Upload for D_80053A68 at
// the same coordinates and advances y by 1
// Як Font_Upload (I): вивантажує шрифт slot у VRAM за координатами x = D_8005B548, y = D_8005B54A (далі y зсувається на
// висоту) і робить його поточним (D_8005B554). Якщо gClutNext == 0, спершу кладе в clut результат Clut_Upload для
// D_80053A68 у тих самих координатах і зсуває y на 1
void MenuFont_Upload(s8 slot) {
    TexLoad d;

    D_8005B554 = &gFonts[slot];
    if (gClutNext == 0) {
        D_8005B554->clut = Clut_Upload(D_80053A68, (s16)D_8005B548, (s16)D_8005B54A);
        D_8005B54A++;
    }
    ((TimBlk*)D_8005B554->hdr)->x = D_8005B548;
    ((TimBlk*)D_8005B554->hdr)->y = D_8005B54A;
    D_8005B54A += ((TimBlk*)D_8005B554->hdr)->h;
    TexBlk_Upload(D_8005B554->hdr, &d);
    D_8005B554->tpage = d.tpage;
    D_8005B554->u = d.u;
    D_8005B554->v = d.v;
    D_8005B554->clut = 0;
    D_8005B554->unk2 = 3;
}

void Text_DrawWrapped(s32 font, char* str, s16* rect, s16 gap, u32* ot, u32 col);

// Prints string idx from table D_8005B544 (if the table is loaded) via Text_DrawWrapped
// Виводить рядок idx з таблиці D_8005B544 (якщо таблицю завантажено) через Text_DrawWrapped
void Text_DrawStrId(s32 a, s32 idx, s32 c, s16 d, s32 e, s32 f) {
    void* str;

    if (D_8005B544 != NULL) {
        str = D_8005B544[idx];
        Text_DrawWrapped(a, str, (s16*)(u32)c, d, (u32*)(u32)e, f);
    }
}

// Wraps a string to width rect[2]: prints the lines of str in font font from (rect[0], rect[1]) while they fit in
// height rect[3].
// lineH is computed by two assignments (`lineH = fe->maxW; lineH += gap;`), and spaceW via if/else: then CSE after the
// loop does not substitute a temporary SI register for lineH, and global-alloc gives fp to lineH itself (and fe goes to
// the stack)
// Перенесення рядка за шириною rect[2]: виводить рядки str шрифтом font від (rect[0], rect[1]), доки вміщаються у
// висоту rect[3].
// lineH рахується двома присвоєннями (`lineH = fe->maxW; lineH += gap;`), а spaceW — через if/else: тоді CSE після
// циклу не підставляє замість lineH тимчасовий SI-регістр, і global-alloc віддає fp саме lineH (а fe — на стек)
void Text_DrawWrapped(s32 font, char* str, s16* rect, s16 gap, u32* ot, u32 col) {
    FontSlot* fe;
    s16 lineH;
    s32 len;
    s16 spaceW;
    u8* g;
    s32 i;
    s32 w;
    s32 wordW;
    s32 brk;
    s32 start;
    s16 y;
    s32 bottom;
    u8 c;
    u8* p;
    u8 save;

    if (font == -1) {
        return;
    }
    fe = &gFonts[font];
    lineH = fe->maxW;
    lineH += gap;
    len = strlen(str);
    g = Font_FindGlyph(' ', fe->unk4, fe->unk8);
    if (g != NULL) {
        spaceW = (s8)g[8];
    } else {
        spaceW = 8;
    }
    brk = 0;
    wordW = 0;
    w = 0;
    start = 0;
    y = rect[1];
    bottom = rect[1] + rect[3];
    for (i = 0; i < len; i++) {
        c = str[i];
        if (c == '\n') {
            if (w != 0) {
                start = i + 1;
            }
            y += lineH;
            if (y + lineH > bottom) {
                break;
            }
            continue;
        }
        if (c == ' ') {
            w += spaceW;
            wordW = 0;
            brk = i;
        } else {
            g = Font_FindGlyph(c, fe->unk4, fe->unk8);
            if (g != NULL) {
                w += (s8)g[8];
                wordW += (s8)g[8];
            }
        }
        if (rect[2] < w) {
            if (brk == 0) {
                brk = i;
            }
            p = (u8*)str + brk;
            save = *p;
            *p = 0;
            Font_DrawString(font, str + start, rect[0], y, ot, col);
            y += lineH;
            *p = save;
            if (y + lineH > bottom) {
                break;
            }
            start = brk + 1;
            w = wordW;
        }
    }
    if (w != 0 && y + lineH <= bottom) {
        Font_DrawString(font, str + start, rect[0], y, ot, col);
    }
}

// Menu state reset: gMenuState fields, frame counters, a random song (up to 200 tries among enabled ones), menu tables
// and handlers
// Скидання стану меню: поля gMenuState, лічильники кадрів, випадкова пісня (до 200 спроб серед увімкнених), таблиці й
// обробники меню
extern s32 D_80010E3C;
extern s32 D_80010E40;
void Menu_InitTables(void);
void Menu_InitHandlers(void);

void Menu_Init(void) {
    s32 i;

    MS->screen = 0;
    MS->next = 0;
    D_8005ACAC = 0;
    D_80088C50 = 0;
    MS->recordTrack = 0x38;
    MS->flags = 0;
    MS->inputEvents = 0;
    MS->otLayer = 0;
    MS->skipFrames = 0;
    MS->prevMenuItem = NULL;
    MS->menuItem = NULL;
    MS->curItem = NULL;
    MS->prevItem = NULL;
    MS->menus[0] = NULL;
    MS->player = 0;
    MS->strmFd = -1;
    Rand_Seed((s32)((u8)GetRCnt(0xF2000002) * 3305) >> 6);
    for (i = 0; i < 200; i++) {
        MS->song = Rand_Next() % 18;
        if (gSave.songOn[MS->song] != 0) {
            break;
        }
    }
    MS->bgMain = -1;
    MS->bgAlt = -1;
    MS->line = 300;
    MS->resultTag = 300;
    MS->musicOn = 0;
    MS->musicPlaying = 0;
    MS->inList = 0;
    MS->inSubHandler = 0;
    MS->unk28 = 0;
    MS->unk2C = 0;
    MS->msg = 0;
    MS->tally[0] = 0;
    MS->tally[1] = 0;
    MS->tally[2] = 0;
    MS->tally[3] = 0;
    MS->tally[4] = 0;
    MS->tally[5] = 0;
    MS->tally[6] = 0;
    MS->tally[7] = 0;
    MS->tally[8] = 0;
    MS->tally[9] = 0;
    MS->tally[10] = 0;
    MS->tally[11] = 0;
    MS->tally[12] = 0;
    MS->tally[13] = 0;
    MS->tally[14] = 0;
    MS->tally[15] = 0;
    MS->tally[16] = 0;
    MS->tally[17] = 0;
    MS->tally[18] = 0;
    MS->tally[19] = 0;
    MS->tally[20] = 0;
    MS->tally[21] = 0;
    MS->tallyTimer = 0;
    *(s32*)&gMenuState.pool = D_80010E3C;
    *(s32*)&gMenuState.poolLeft = D_80010E40;
    for (i = 2; i >= 0; i--) {
        MS->bars[i] = 0;
    }
    Menu_InitTables();
    Menu_InitHandlers();
}

// Menu screen element (0x78 bytes)
// Елемент екрана меню (0x78 байтів)
typedef struct {
    /* 0x00 */ u8 pad0[8];
    /* 0x08 */ s16 type;
    /* 0x0A */ u16 flags; // 0x100 — the item shows a label (MenuItem_Draw*), 0x1000 — marked item (MenuItem_FindMarked) / 0x100 — пункт показує підпис (MenuItem_Draw*), 0x1000 — позначений пункт (MenuItem_FindMarked)
    /* 0x0C */ u8 padC[0x12 - 0xC];
    /* 0x12 */ u16 id;
    /* 0x14 */ u8 pad14[0x78 - 0x14];
} SceneElem;

// Menu screen (entries of table gMenuScreens)
// Екран меню (записи таблиці gMenuScreens)
typedef struct MenuScreen {
    /* 0x0 */ u16 flags;
    /* 0x2 */ s16 timer;
    /* 0x4 */ s16 sel;
    /* 0x6 */ s16 id; // screen number; also the index into D_8009D3F0, D_8009C8C0 and D_8009C7B8 / номер екрана; він же індекс D_8009D3F0, D_8009C8C0 і D_8009C7B8
    /* 0x8 */ s16 count; // number of entries in items / кількість елементів у items
    /* 0xA */ s16 parent;
    /* 0xC */ u8 otLayer[2]; // OT layers for drawing (MS->otLayer gets [0] or [1]) / шари OT для малювання (у MS->otLayer — [0] або [1])
    /* 0xE */ u8 firstPlayer; // players firstPlayer..firstPlayer + numPlayers - 1 control the screen / гравці firstPlayer..firstPlayer + numPlayers - 1 керують екраном
    /* 0xF */ u8 numPlayers;
    /* 0x10 */ SceneElem* P32 items;
} MenuScreen;

// Current item of screen m (items[sel])
// Поточний пункт екрана m (items[sel])
#define SCR_CUR(m) (((MenuScreen*)(m))->items[((MenuScreen*)(m))->sel])

extern u8 D_800D80EB;
extern u8 D_800D80F3;
extern s32 gCheatFlags;
extern MenuScreenFn P32 D_8009CC40[];
extern MenuScreenFn P32 D_8009C8C0[];
void func_8006FED4(void);
void Menu_SelectForItem(u16* m, u8* item);
void Menu_ApplyModeFlags(u8* p);
void Menu_ValidateBeforeShow(s32 a);

// Menu step: makes screen MS->screen current (gActiveScreen), for screens with music starts (MenuMusic_Play) or stops
// (MenuMusic_Stop) it, computes the current item (+0x84), calls item handler D_8009CC40 and then the D_8009C8C0
// handlers of the parent screen chain (+0xA) until one returns nonzero. Then by buttons (gCheatFlags) switches rank
// gSave.rank, draws the menu (Menu_ValidateBeforeShow, Menu_ApplyModeFlags, Menu_StoreSelection) and after 0x709 frames
// on screen 4 goes to 0x3A.
// Note: in case 40 a separate block variable h (with g assigned many times, GCC does not move the musicOn read above
// the store to D_800D80EB); direct MS->… near Menu_SelectForItem and in the chain loop keep %hi(gActiveScreen) in s1
// until the loop end
// Крок меню: робить поточним екран MS->screen (gActiveScreen), для екранів з музикою вмикає (MenuMusic_Play) чи вимикає
// (MenuMusic_Stop) її, рахує поточний пункт (+0x84), викликає обробник пункту D_8009CC40 і далі обробники D_8009C8C0
// ланцюжка батьківських екранів (+0xA), поки котрийсь не поверне не нуль. Потім за кнопками (gCheatFlags) перемикає
// звання gSave.rank, малює меню (Menu_ValidateBeforeShow, Menu_ApplyModeFlags, Menu_StoreSelection) і після 0x709
// кадрів на екрані 4 переходить на 0x3A.
// Примітка: у case 40 окрема змінна блоку h (з g, присвоєною багато разів, GCC не переносить читання musicOn вище
// запису D_800D80EB); прямі MS->… біля Menu_SelectForItem і в циклі ланцюжка тримають %hi(gActiveScreen) в s1 до кінця
// циклу
void Menu_Step(void) {
    s32 res = 0;
    MenuState* g;
    SaveData* t;
    s32 k;
    MenuScreenFn fn;

    MS->inputEvents = 0;
    if (gPads[0].buttons != 0 || gPads[1].buttons != 0) {
        D_8005ACAC = 0;
    }
    MS->iter = MS->screen;
    gActiveScreen = gMenuScreens[MS->iter];
    switch (MS->iter) {
    case 0:
    case 1:
    case 2:
    case 6:
    case 11:
    case 12:
    case 15:
    case 16:
    case 19:
    case 20:
    case 22:
    case 58:
        g = &gMenuState;
        if (g->musicPlaying != 0) {
            MenuMusic_Stop(1);
            g->musicPlaying = 0;
        }
        break;
    case 3:
        break;
    case 40: {
        MenuState* h = &gMenuState;

        D_800D80EB = h->stage;
        if (h->musicOn != 0 && h->musicPlaying == 0 && !(MS->flags & 1)) {
            MenuMusic_Play(h->song);
            h->musicPlaying = 1;
        }
        break;
    }
    case 4:
    case 5:
    case 29:
        D_800D80F3 = 0;
    default:
        g = &gMenuState;
        if (g->musicOn != 0 && g->musicPlaying == 0 && !(MS->flags & 1)) {
            MenuMusic_Play(g->song);
            g->musicPlaying = 1;
        }
        break;
    }
    g = &gMenuState;
    if (g->flags & 4) {
        func_8006FED4();
    }
    if (gActiveScreen->items != NULL) {
        g->curItem = (u8*)(gActiveScreen->items + gActiveScreen->sel);
    } else {
        g->curItem = NULL;
    }
    Menu_SelectForItem((u16*)gActiveScreen, MS->curItem);
    g = &gMenuState;
    if (g->menus[0] != NULL && D_8009CC40[g->menus[0]->menuNo] != NULL) {
        res = PCALL(MenuScreenFn, D_8009CC40[g->menus[0]->menuNo])((u8*)gActiveScreen);
    }
    func_80064B30((s32)gActiveScreen, MS->curItem);
    if (MS->iter != -1 && res == 0) {
        do {
            gActiveScreen = gMenuScreens[MS->iter];
            fn = D_8009C8C0[gActiveScreen->id];
            if (fn != NULL) {
                res = fn((u8*)gActiveScreen);
            }
            MS->iter = gActiveScreen->parent;
        } while (MS->iter != -1 && res == 0);
    }
    k = gSave.mode;
    if ((k == 0x20 && (gCheatFlags & 1)) || (k == 1 && (gCheatFlags & 2)) || (k == 8 && (gCheatFlags & 4))) {
        if (gPads[0].ent[PADK_L1].pressed != 0) {
            t = &gSave;
            t->qualified = 0;
            t->optFlags |= 0x18;
            Progress_ClearCoursesWon();
            switch (t->rank) {
            case 0:
            default:
                t->rank = 4;
                break;
            case 2:
                t->rank = 0;
                break;
            case 4:
                t->rank = 2;
                break;
            }
        } else if (gPads[0].ent[PADK_R1].pressed != 0) {
            t = &gSave;
            t->qualified = 0;
            t->optFlags |= 0x18;
            Progress_ClearCoursesWon();
            switch (t->rank) {
            case 0:
            default:
                t->rank = 2;
                break;
            case 2:
                t->rank = 4;
                break;
            case 4:
                t->rank = 0;
                break;
            }
        }
    }
    Menu_ValidateBeforeShow((s32)gPlayerRecs); // address of the player records / адреса записів гравців
    g = &gMenuState;
    Menu_ApplyModeFlags(g->curItem);
    Menu_StoreSelection(g->menus[0]);
    if (D_8005ACAC > 0x708 && MS->screen == 4) {
        g->next = 0x3A;
    }
    RODATA_PAD(); // in the original TU 4 more zero bytes follow the jump table / у TU оригіналу після таблиці переходів ще 4 нульові байти
}

extern u8* P32 D_8009D3F0[];
extern s16 D_80089C84[];
s32 func_80078BD8(s16* list, s32 b);
s32 func_80078E80(s16* list);


// Menu frame: for each of the 59 screens except the current one calls handler D_8009D0C0 (while timer +2 is nonzero;
// without a handler the timer is reset) or D_8009CFD0 (screen visible, bit 1), and for a hidden screen whose resources
// are still loaded (bit 2) frees its list D_8009D3F0 (func_80078E80). For the current screen loads its resources if
// they are not loaded yet (func_80078BD8, bit 2 — "loaded"), with bit 0x1000 — the shared list D_80089C84 (once,
// D_8008972C), and calls its handler; bit 0x8000 first waits for the CD
// Кадр меню: для кожного з 59 екранів, крім поточного, викликає обробник D_8009D0C0 (поки таймер +2 не нуль; без
// обробника таймер скидається) або D_8009CFD0 (екран видимий, біт 1), а прихованому екрану, ресурси якого ще
// завантажено (біт 2), звільняє список D_8009D3F0 (func_80078E80). Поточному екрану завантажує ресурси, якщо їх ще не
// завантажено (func_80078BD8, біт 2 — «завантажено»), за бітом 0x1000 — спільний список D_80089C84 (раз, D_8008972C), і
// викликає його обробник; біт 0x8000 спершу чекає на CD
void Menu_Frame(void) {
    MenuScreen* d;

    for (MS->iter = 0; MS->iter < 59; MS->iter++) {
        if (MS->iter != MS->screen) {
            d = gMenuScreens[MS->iter];
            if (d->timer != 0) {
                if (D_8009D0C0[MS->iter] != NULL) {
                    PCALL(MenuScreenFn, D_8009D0C0[MS->iter])((u8*)d);
                } else {
                    d->timer = 0;
                }
            } else if (d->flags & 2) {
                if (D_8009CFD0[MS->iter] != NULL) {
                    PCALL(MenuScreenFn, D_8009CFD0[MS->iter])((u8*)d);
                }
            } else if (d->flags & 4) {
                d->flags &= ~4;
                func_80078E80((s16*)D_8009D3F0[d->id]);
            }
        }
    }
    MS->iter = MS->screen;
    d = gMenuScreens[MS->iter];
    if (!(d->flags & 4)) {
        if (D_8009D3F0[d->id] != NULL && func_80078BD8((s16*)D_8009D3F0[d->id], (d->flags >> 14) & 1) != 0) {
            d->flags |= 4;
        }
    }
    if (D_8008972C == 0 && (d->flags & 0x1000)) {
        if (func_80078BD8(D_80089C84, (d->flags >> 13) & 1) != 0) {
            D_8008972C = 1;
        }
    }
    MS->iter = MS->screen;
    d = gMenuScreens[MS->iter];
    if (d->timer != 0) {
        if ((s16)d->flags & 0x8000) {
            Cd_WaitIdle(2);
            D_8005ACAC = 0;
        }
        if (D_8009D0C0[MS->iter] != NULL) {
            PCALL(MenuScreenFn, D_8009D0C0[MS->iter])((u8*)d);
        } else {
            d->timer = 0;
        }
    } else if (d->flags & 2) {
        if (D_8009CFD0[MS->iter] != NULL) {
            PCALL(MenuScreenFn, D_8009CFD0[MS->iter])((u8*)d);
        }
    }
}


void Menu_SetupMode(s32 screen);

// Menu transition from screen gMenuState.screen to next: for screens in the current one's parent chain (+0xA) that are
// not among next's ancestors, clears bits 0–1 and, if the timer (+2) is zero, sets 0x7FFE; for the new screen — 0x7FFF.
// For screens 5–7 and 0x1D calls Menu_SetupMode, from screen 4 stores the selected item; then next becomes current.
// Note: the timer goes through variable t (t = 0x7FFE; d->timer = t) — otherwise loop.c hoists the constant out of the
// loop; e is a single function variable for three screens (ancestor in the inner loop, next, new current)
// Перехід меню з екрана gMenuState.screen на next: екранам ланцюжка батьків (+0xA) поточного, яких немає серед предків
// next, знімає біти 0–1 і, якщо таймер (+2) нульовий, ставить 0x7FFE; новому екрану — 0x7FFF.
// Для екранів 5–7 і 0x1D викликає Menu_SetupMode, з екрана 4 запам'ятовує вибраний пункт; далі next стає поточним.
// Примітка: таймер через змінну t (t = 0x7FFE; d->timer = t) — інакше loop.c виносить сталу з циклу; e — одна змінна
// функції для трьох екранів (предок у внутрішньому циклі, next, новий поточний)
void Menu_Goto(void) {
    MenuScreen* P32* tbl;
    MenuScreen* d;
    MenuScreen* e;
    s16 k;
    s16 j;
    s32 found = 0;

    if (MS->screen != MS->next) {
        D_8005ACAC = 0;
        D_80088C50 = 0;
        if (MS->screen != -1) {
            tbl = gMenuScreens;
            for (k = MS->screen; k != -1; k = d->parent) {
                j = MS->next;
                d = tbl[k];
                while (j != -1) {
                    e = tbl[j];
                    if (k == j) {
                        found = 1;
                        break;
                    }
                    j = e->parent;
                }
                // found is deliberately not reset: once k is a common ancestor, all its ancestors are common too
                // found навмисно не скидається: коли k уже спільний предок, то й усі його предки спільні
                if (!found) {
                    s16 t;

                    d->flags &= ~3;
                    t = d->timer;
                    if (t == 0) {
                        t = 0x7FFE;
                        d->timer = t;
                    }
                }
            }
        }
        e = gMenuScreens[MS->next];
        if (!(e->flags & 3)) {
            if (e->timer == 0) {
                e->timer = 0x7FFF;
            }
        }
        if (MS->screen == 4) {
            gSave.returnScreen = 4;
        }
        if (MS->screen >= 5
            && (MS->screen < 8 || MS->screen == 0x1D)) {
            Menu_SetupMode(MS->next);
        }
        if (MS->screen == 4) {
            gMenuScreens[MS->next]->sel = MenuItem_FindMarked(gMenuScreens[MS->next]);
        }
        MS->screen = MS->next;
        e = gMenuScreens[MS->screen];
        gActiveScreen = e;
        e->flags |= 3;
    }
}

void func_8006711C(void) {
    MenuState* g = &gMenuState;

    g->prevItem = g->curItem;
    if (MS->screen == 5 || MS->screen == 0x1D) {
        SaveData* t = &gSave;

        t->raceDone = 0;
        t->hotseatPlayers = 1;
        t->rank = 0;
        Progress_ClearCoursesWon();
    }
    Menu_Goto();
}

u8* func_80067184(u8* p, s32 id, s32* idx) {
    u8* r = NULL;

    if (*(u8* P32*)(p + 0x10) != NULL) {
        for (*idx = 0; *idx < *(s16*)(p + 8); (*idx)++) {
            u8* e = *(u8* P32*)(p + 0x10) + *idx * 0x78;

            if (*(s16*)(e + 8) == 0xC && *(u16*)(e + 0x12) == id) {
                r = e;
                break;
            }
        }
    }
    return r;
}

// First available element of type type (only 12, 13 or 0x11) of array p->unk10 (0x78 bytes each), conditions as in
// MenuItem_FindFirstAvail; the index is written to *idx. If there is none — NULL
// Перший доступний елемент типу type (лише 12, 13 чи 0x11) масиву p->unk10 (по 0x78 байтів), умови як у
// MenuItem_FindFirstAvail; індекс пишеться в *idx. Якщо такого немає — NULL
u8* MenuItem_FindAvailOfType(u8* p, s32 type, s32* idx) {
    u8* r = NULL;

    *idx = 0;
    if (*(u8* P32*)(p + 0x10) != NULL) {
        for (*idx = 0; *idx < *(s16*)(p + 8); (*idx)++) {
            u8* e = *(u8* P32*)(p + 0x10) + *idx * 0x78;

            if (*(s16*)(e + 8) == type &&
                ((*(s16*)(e + 8) == 12 || *(s16*)(e + 8) == 13) || *(s16*)(e + 8) == 0x11)) {
                u32 fl = *(u32*)e;

                if ((fl & 0x40000000) && (D_800D70E0[1] >> 4) != 8) {
                    continue;
                }
                if ((fl & 0x2000000) && D_800D7428[MS->player].unk4 != 1) {
                    continue;
                }
                if ((fl & 0x10000000) && gSave.unk1B == 0) {
                    continue;
                }
                if ((fl & 0x8000000) && gSave.mode != 4) {
                    continue;
                }
                if ((fl & 0x4000000) && gSave.mode == 4) {
                    continue;
                }
                r = e;
                break;
            }
        }
    }
    return r;
}

#ifdef NON_MATCHING
// NON_MATCHING: 16 of 855 instructions — in the menus[1] and MENU(0xE) menu blocks item it goes to a0, the item type to
// a1 (the opposite in the original); the rest matches. A separate g in each block and its declaration place are as in
// the original: the gMenuState base is recomputed in each block there. Tried: it as a function variable, declaration
// order, struct items, permuter 15 min
// 2026-12-13: the difference is only in blocks where a2 and a3 both hold the gMenuState address (menus[1], MENU(0xE));
// in blocks menus[2], [3], [0] the same code matches — look for a form that is the same for all blocks, not a patch for
// two — 16
// Checked against asm 2026-12-14: the logic matches.
// NON_MATCHING: 16 з 855 інструкцій — у блоках меню menus[1] і MENU(0xE) пункт it лягає в a0, тип пункту в a1 (в
// оригіналі навпаки); решта збігається. Окремий g у кожному блоці й місце його оголошення — як в оригіналі: базу
// gMenuState там обчислено в кожному блоці наново. Пробував: it як змінну функції, порядок оголошень, struct-пункти,
// permuter 15 хв
// 2026-12-13: різниця лише в блоках, де a2 і a3 обидва зайняті адресою gMenuState (menus[1], MENU(0xE)); у блоках
// menus[2], [3], [0] той самий код збігається — шукати форму, однакову для всіх блоків, а не латку для двох — 16
// Звірено з asm 2026-12-14: логіка збігається.
#define CUR_ITEM(t) (*(u8* P32*)((t) + 4) + (s8)(t)[3] * 12)
// Whether menu item it is unavailable (conditions as in Menu_FirstAvailItem); g is the gMenuState menu state
// Чи недоступний пункт it меню (умови як у Menu_FirstAvailItem); g — стан меню gMenuState
#define ITEM_OFF(it, g) \
    (!((it)[3] & (g)->itemMask) || \
     ((s8)(it)[0] == 4 && ((gSave.coursesWon[(s8)(it)[1] >> 3] >> ((it)[1] & 7)) & 1)) || \
     ((s8)(it)[0] == 8 && ((gSave.fugitivesCaught[(s8)(it)[1] >> 3] >> ((it)[1] & 7)) & 1)) || \
     (((it)[2] & 0x40) && gPads[(g)->player].analog == 0) || \
     (((it)[2] & 0x20) && gPads[(g)->player].analog != 0) || \
     (((it)[2] & 0x80) && (D_800D70E0[1] >> 4) != 8))

void Menu_SelectForMode(void);
// Validates menus before showing a screen: outside mode 0x20 reduces the rank (gSave.rank) to 0, 2 or 4; in menus from
// pointers MS->menus[1..3] and menus[0], MENU(0xE) (in mode 1), MENU(0x21) and MENU(0x22) replaces an unavailable
// current item with the first available one (Menu_FirstAvailItem) and stores the selection (Menu_StoreSelection);
// reconciles the 3/4 player choice with the connected controllers, an unavailable item of the current screen — via
// MenuItem_FindFirstAvail
// Перевіряє меню перед показом екрана: звання (gSave.rank) поза режимом 0x20 зводить до 0, 2 чи 4; у меню з покажчиків
// MS->menus[1..3] і menus[0], MENU(0xE) (у режимі 1), MENU(0x21) і MENU(0x22) недоступний поточний пункт замінює на
// перший доступний (Menu_FirstAvailItem) і записує вибір (Menu_StoreSelection); вибір гравців 3/4 узгоджує з
// підключеними контролерами, недоступний пункт поточного екрана — через MenuItem_FindFirstAvail
void Menu_ValidateBeforeShow(s32 a) {
    u8* t;
    u8* e;
    u8* scr;
    s32 cur;
    s32 i;

    if (!(gSave.mode & 0x20)) {
        switch (gSave.rank) {
            case 0:
            case 2:
            case 4:
                break;
            default:
                gSave.rank = 0;
                break;
        }
    }
    Menu_SetItemMask(gSave.rank);
    Menu_SelectForMode();
    {
        MenuState* g = &gMenuState;

        t = g->menus[1];
        if (t != NULL && *(u8* P32*)(t + 4) != NULL) {
            u8* it = CUR_ITEM(t);

            if (ITEM_OFF(it, g)) {
                t[3] = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    {
        MenuState* g = &gMenuState;

        t = g->menus[2];
        if (t != NULL && *(u8* P32*)(t + 4) != NULL) {
            u8* it = CUR_ITEM(t);

            if (ITEM_OFF(it, g)) {
                t[3] = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    {
        MenuState* g = &gMenuState;

        t = g->menus[3];
        if (t != NULL && *(u8* P32*)(t + 4) != NULL) {
            u8* it = CUR_ITEM(t);

            if (ITEM_OFF(it, g)) {
                t[3] = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    if (gSave.mode == 1) {
        t = (u8*)MENU(0xE);
        if (t != NULL && *(u8* P32*)(t + 4) != NULL) {
            u8* it = CUR_ITEM(t);
            MenuState* g = &gMenuState;

            if (ITEM_OFF(it, g)) {
                t[3] = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    {
        MenuState* g = &gMenuState;

        t = g->menus[0];
        if (t != NULL && *(u8* P32*)(t + 4) != NULL) {
            u8* it = CUR_ITEM(t);

            if (ITEM_OFF(it, g)) {
                t[3] = Menu_FirstAvailItem(t);
            }
        }
    }
    if ((D_800D70E0[1] >> 4) != 8) {
        if (gSave.mode == 8) {
            gPlayerRecs[0].monkey = 1;
        } else {
            if (gPlayerRecs[0].monkey == 1) {
                t = (u8*)MENU(0x1A);
                gPlayerRecs[0].monkey = 2;
                Menu_SelectById((MenuDesc*)t, 2);
            }
            if (gPlayerRecs[1].monkey == 1) {
                t = (u8*)MENU(0x1B);
                gPlayerRecs[1].monkey = 2;
                Menu_SelectById((MenuDesc*)t, 2);
            }
        }
    }
    scr = (u8*)gMenuScreens[MS->screen];
    cur = *(s16*)(scr + 4);
    gActiveScreen = (MenuScreen*)scr;
    e = (u8*)(u32)(cur * 0x78 + *(s32*)(scr + 0x10));
    if (!(*(u16*)(e + 8) == 0xC || *(u16*)(e + 8) == 0xD || *(s16*)(e + 8) == 0x11) ||
        ((*(u32*)e & 0x40000000) && (D_800D70E0[1] >> 4) != 8) ||
        ((*(u32*)e & 0x2000000) && D_800D7428[MS->player].unk4 != 1) ||
        ((*(u32*)e & 0x10000000) && gSave.unk1B == 0) ||
        ((*(u32*)e & 0x8000000) && gSave.mode != 4) ||
        ((*(u32*)e & 0x4000000) && gSave.mode == 4)) {
        gActiveScreen->sel = MenuItem_FindFirstAvail((u8*)gActiveScreen, a);
    }
    for (i = 0; i < 4; i++) {
        if (gPads[i].analog != 0) {
            if (!((u8)gPlayerRecs[i].padLayout == 3 || (u8)gPlayerRecs[i].padLayout == 4)) {
                gPlayerRecs[i].padLayout = 3;
            }
        } else if ((u8)gPlayerRecs[i].padLayout == 3 || (u8)gPlayerRecs[i].padLayout == 4) {
            gPlayerRecs[i].padLayout = 0;
        }
    }
    t = (u8*)MENU(0x21);
    if (t != NULL && *(u8* P32*)(t + 4) != NULL) {
        u8* it = CUR_ITEM(t);
        MenuState* g = &gMenuState;

        if (ITEM_OFF(it, g)) {
            t[3] = Menu_FirstAvailItem(t);
            Menu_SelectById((MenuDesc*)t, MS->player);
        }
    }
    t = (u8*)MENU(0x22);
    if (t != NULL && *(u8* P32*)(t + 4) != NULL) {
        u8* it = CUR_ITEM(t);
        MenuState* g = &gMenuState;

        if (ITEM_OFF(it, g)) {
            t[3] = Menu_FirstAvailItem(t);
            Menu_SelectById((MenuDesc*)t, gPlayerRecs[MS->player].padLayout);
        }
    }
}

#undef CUR_ITEM
#undef ITEM_OFF
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Menu_ValidateBeforeShow);
#endif

// Selects the gMenuDescs menu for item item of type 13 by its value +0x12 (for 10 and 13 also by byte 9 of gPlayerRecs,
// for 43 by byte 7) and makes it current (MS->menus[0]); the previous item pointer +0xA8 moves to +0xA4, the new one
// points at the selected menu item, and +0x17 gets the number of available items (Menu_CountItems)
// Вибирає меню gMenuDescs для пункту item типу 13 за його значенням +0x12 (для 10 і 13 — ще й за байтом 9 gPlayerRecs,
// для 43 — за байтом 7) і робить його поточним (MS->menus[0]); попередній покажчик пункту +0xA8 переходить у +0xA4,
// новий — на вибраний пункт меню, а +0x17 — кількість доступних пунктів (Menu_CountItems)
void Menu_SelectForItem(u16* m, u8* item) {
    MenuState* g = MS;

    g->menus[0] = NULL;
    g->itemCount = 0;
    if (item == NULL) {
        return;
    }
    if (*(s16*)(item + 8) == 13) {
        switch (*(u16*)(item + 0x12)) {
        case 9:
            MS->menus[0] = gMenuDescs[0];
            break;
        case 10:
            switch (gPlayerRecs[0].gang) {
            case 0:
                MS->menus[0] = gMenuDescs[1];
                break;
            case 1:
                MS->menus[0] = gMenuDescs[2];
                break;
            }
            break;
        case 12:
            MS->menus[0] = gMenuDescs[3];
            break;
        case 13:
            switch (gPlayerRecs[0].gang) {
            case 0:
                MS->menus[0] = gMenuDescs[4];
                break;
            case 1:
                MS->menus[0] = gMenuDescs[5];
                break;
            }
            break;
        case 58:
            MS->menus[0] = gMenuDescs[9];
            break;
        case 16:
        case 33:
        case 39:
        case 48:
        case 56:
            MS->menus[0] = gMenuDescs[6];
            break;
        case 77:
            MS->menus[0] = gMenuDescs[33];
            break;
        case 78:
            MS->menus[0] = gMenuDescs[34];
            break;
        case 79:
            MS->menus[0] = gMenuDescs[35];
            break;
        case 17:
        case 62:
            MS->menus[0] = gMenuDescs[7];
            break;
        case 18:
        case 57:
            MS->menus[0] = gMenuDescs[8];
            break;
        case 24:
            MS->menus[0] = gMenuDescs[10];
            break;
        case 21:
            MS->menus[0] = gMenuDescs[11];
            break;
        case 22:
            MS->menus[0] = gMenuDescs[12];
            break;
        case 75:
            MS->menus[0] = gMenuDescs[28];
            break;
        case 72:
            MS->menus[0] = gMenuDescs[29];
            break;
        case 73:
            MS->menus[0] = gMenuDescs[30];
            break;
        case 80:
            MS->menus[0] = gMenuDescs[36];
            break;
        case 74:
            MS->menus[0] = gMenuDescs[31];
            break;
        case 23:
            MS->menus[0] = gMenuDescs[13];
            break;
        case 26:
            MS->menus[0] = gMenuDescs[14];
            break;
        case 34:
        case 49:
            MS->menus[0] = gMenuDescs[15];
            break;
        case 35:
            MS->menus[0] = gMenuDescs[16];
            break;
        case 37:
            MS->menus[0] = gMenuDescs[17];
            break;
        case 40:
            MS->menus[0] = gMenuDescs[18];
            break;
        case 41:
            MS->menus[0] = gMenuDescs[19];
            break;
        case 43:
            if (gPlayerRecs[0].bike >= 0x12) {
                MS->menus[0] = gMenuDescs[0x15];
            } else {
                MS->menus[0] = gMenuDescs[0x14];
            }
            break;
        case 45:
            MS->menus[0] = gMenuDescs[22];
            break;
        case 46:
            MS->menus[0] = gMenuDescs[23];
            break;
        case 50:
            MS->menus[0] = gMenuDescs[24];
            break;
        case 53:
            MS->menus[0] = gMenuDescs[25];
            break;
        case 51:
            MS->menus[0] = gMenuDescs[26];
            break;
        case 54:
            MS->menus[0] = gMenuDescs[27];
            break;
        }
    }
    {
        MenuState* g = MS;
        MenuDesc* t;

        g->prevMenuItem = g->menuItem;
        t = g->menus[0];
        if (t != NULL && t->items != NULL) {
            g->menuItem = &t->items[t->sel];
            g->itemCount = Menu_CountItems(t);
        }
    }
}

extern s8 D_800D81E1;

// By game mode (gSave.mode) selects menu descriptors MS->menus[1..3] from table gMenuDescs; in mode 32 the second
// depends on D_800D81E1, in mode 17 the third on D_800D81DF (< 0x12 or not); otherwise all NULL.
// case 1 is visible only from the jump table (it starts at 1)
// За режимом гри (gSave.mode) вибирає з таблиці gMenuDescs описи меню MS->menus[1..3];
// у режимі 32 другий залежить від D_800D81E1, у режимі 17 третій — від D_800D81DF (< 0x12 чи ні); інакше всі NULL.
// case 1 видно лише з таблиці переходів (вона починається з 1)
void Menu_SelectForMode(void) {
    switch (gSave.mode) {
        case 1:
        default:
            MS->menus[1] = NULL;
            MS->menus[2] = NULL;
            MS->menus[3] = NULL;
            break;
        case 32:
            MS->menus[1] = gMenuDescs[3];
            switch (D_800D81E1) {
                case 0:
                    MS->menus[3] = NULL;
                    MS->menus[2] = gMenuDescs[4];
                    break;
                case 1:
                    MS->menus[3] = NULL;
                    MS->menus[2] = gMenuDescs[5];
                    break;
                default:
                    MS->menus[2] = NULL;
                    MS->menus[3] = NULL;
                    break;
            }
            break;
        case 4:
            MS->menus[3] = NULL;
            MS->menus[1] = gMenuDescs[8];
            MS->menus[2] = gMenuDescs[7];
            break;
        case 8:
            MS->menus[3] = NULL;
            MS->menus[1] = gMenuDescs[22];
            MS->menus[2] = gMenuDescs[23];
            break;
        case 16:
            MS->menus[1] = gMenuDescs[15];
            MS->menus[2] = gMenuDescs[16];
            MS->menus[3] = gMenuDescs[17];
            break;
        case 17:
            MS->menus[1] = gMenuDescs[18];
            MS->menus[2] = gMenuDescs[19];
            if (D_800D81DF >= 0x12) {
                MS->menus[3] = gMenuDescs[21];
            } else {
                MS->menus[3] = gMenuDescs[20];
            }
            break;
        case 24:
            MS->menus[1] = gMenuDescs[15];
            MS->menus[2] = gMenuDescs[24];
            MS->menus[3] = gMenuDescs[25];
            break;
    }
}

// For an item of type 12–13, by its id (+0x12) sets mode flags in the first word of gSave
// (later it goes into gGameState->raceMode)
// Для пункту типу 12–13 за його id (+0x12) ставить прапорці режиму в перше слово gSave
// (згодом воно йде в gGameState->raceMode)
void Menu_ApplyModeFlags(u8* p) {
    if (p != NULL && *(s16*)(p + 8) < 14 && *(s16*)(p + 8) >= 12) {
        switch (*(u16*)(p + 0x12)) {
            case 2:
            case 3:
            case 5:
                gSave.mode = 0x20;
                break;
            case 6:
                gSave.mode = 1;
                break;
            case 7:
            case 31:
                gSave.mode = 4;
                break;
            case 27:
                gSave.mode = 0x10;
                break;
            case 28:
                gSave.mode = 0x11;
                break;
            case 29:
                gSave.mode = 8;
                break;
            case 30:
                gSave.mode = 0x18;
                break;
        }
    }
}

// Resets new game settings (screen a): gSave flags, unk6 limits of the first two players, counters rec/unk14/wins of
// all six gPlayerRecs entries and tables +0x40/+0x20; for any screen except 0x26 — mode 1 and item 0x18. Then selects
// the saved values in the menus and updates the item count of screen a
// Скидає налаштування нової гри (екран a): прапорці gSave, обмеження unk6 двох перших гравців, лічильники
// rec/unk14/wins усіх шести записів gPlayerRecs і таблиці +0x40/+0x20; для будь-якого екрана, крім 0x26, — режим 1 і
// пункт 0x18. Далі вибирає в меню збережені значення й оновлює кількість пунктів екрана a
void Menu_ResetNewGame(s32 a) {
    PlayerRec* pl;
    SaveData* g;
    MenuState* m;
    s8* t;
    s32 i;

    Progress_ClearCoursesWon();
    g = &gSave;
    pl = gPlayerRecs;
    g->qualified = 0;
    pl[0].unk6 = 0x7F;
    pl[1].unk6 = 0x7F;
    g->optFlags = 0x30;
    g->awardStep = 0;
    g->newCareer = 0;
    m = MS;
    m->pendingNext = 0x28;
    g->bonusNitros = 0;
    m->newGamePending = 0;
    for (i = 0; i < 6; i++) {
        pl[i].rec.a = 0;
        pl[i].rec.b = 0;
        pl[i].rec.c = 0;
        pl[i].rec.d = 0;
        pl[i].nitroStock = 0;
        pl[i].wins = 0;
    }
    Mem_Set32(gSave.rec, 0, sizeof(gSave.rec));
    Mem_Set32(gSave.wins, 0, 0x10); // wins, losses, busted, wrecked, unk2C
    switch (a) {
        case 0x26:
            break;
        case 0x18:
        default:
            gSave.newCareer = 1;
            MS->pendingNext = 0x18;
            break;
    }
    t = (s8*)&gSave;
    ((u8*)t)[0x13] = 0;
    MS->stage = 0;
    Menu_SelectById(gMenuDescs[8], ((SaveData*)t)->course);
    Menu_SelectById(gMenuDescs[7], D_800D81DF);
    Menu_SelectById(gMenuDescs[13], ((SaveData*)t)->cops);
    Menu_SelectById(gMenuDescs[12], ((SaveData*)t)->traffic);
    Menu_SelectById(gMenuDescs[11], ((SaveData*)t)->opponents);
    Menu_SelectById(gMenuDescs[6], ((SaveData*)t)->rank);
    Menu_SelectById(gMenuDescs[9], ((u8*)t)[0x12]);
    gMenuScreens[a]->sel = MenuItem_FindMarked(gMenuScreens[a]);
}


// Settings for a game mode by menu screen k: resets gSave statistics and gPlayerRecs entries, then for k = 7, 8, 0x18,
// 0x1B, 0x1E, 0x20, 0x22, 0x24, 0x26 sets the mode (gSave.mode), the number of players and the player record fields,
// selects the corresponding items in the gMenuDescs menus and the current item of screen k (MenuItem_FindMarked)
// Налаштування для режиму гри за екраном меню k: скидає статистику gSave і записи gPlayerRecs, далі для k = 7, 8, 0x18,
// 0x1B, 0x1E, 0x20, 0x22, 0x24, 0x26 ставить режим (gSave.mode), кількість гравців і поля записів гравців, вибирає
// відповідні пункти в меню gMenuDescs і поточний пункт екрана k (MenuItem_FindMarked)
void Menu_SetupMode(s32 k) {
    s32 i;

    Progress_ClearCoursesWon();
    {
        SaveData* t = &gSave;

        t->qualified = 0;
        gPlayerRecs[0].unk6 = 0x7F;
        gPlayerRecs[1].unk6 = 0x7F;
        t->optFlags = 0x30;
        t->awardStep = 0;
        t->newCareer = 0;
        MS->pendingNext = 0x28;
        t->bonusNitros = 0;
    }
    for (i = 0; i < 6; i++) {
        gPlayerRecs[i].rec.a = 0;
        gPlayerRecs[i].rec.b = 0;
        gPlayerRecs[i].rec.c = 0;
        gPlayerRecs[i].rec.d = 0;
        gPlayerRecs[i].nitroStock = 0;
        gPlayerRecs[i].wins = 0;
    }
    Mem_Set32(gSave.rec, 0, 0x80);
    Mem_Set32(gSave.wins, 0, 0x10);
    Mem_Set32(gSave.pad30, 0, 0x10);
    switch (k) {
    case 7:
        gSave.mode = 0x20;
        gSave.numPlayers = 1;
        gPlayerRecs[0].gang = 0;
        Menu_SelectById(MENU(0), 0);
        gPlayerRecs[0].alias = 0;
        Menu_SelectById(MENU(1), 0);
        Menu_SelectById(MENU(2), 0);
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
    case 8:
        gSave.mode = 0x20;
        gSave.unk1B = 1;
        gSave.numPlayers = 1;
        gSave.raceDone = 0;
        gSave.rank = 0;
        gSave.course = 4;
        switch (gPlayerRecs[0].gang) {
        case 0:
        default:
            gPlayerRecs[0].bike = 0;
            break;
        case 1:
            gPlayerRecs[0].bike = 9;
            if (gPlayerRecs[0].alias == 1) {
                gSave.bonusNitros = 2;
            }
            break;
        }
        Menu_SelectById(MENU(3), gSave.course);
        Menu_SelectById(MENU(4), 0);
        Menu_SelectById(MENU(2), 9);
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
        break;
    case 0x18:
        gSave.mode = 4;
        MS->newGamePending = 0;
        gSave.newCareer = 1;
        MS->pendingNext = 0x18;
    case 0x26:
        gSave.mode = 4;
        MS->newGamePending = 0;
        gSave.numPlayers = 1;
        gSave.course = 0x38;
        gPlayerRecs[0].bike = 0;
        gSave.curPlayer = 0;
        gSave.rank = 0;
        MS->stage = 0;
        gSave.cops = 1;
        gSave.traffic = 1;
        gSave.opponents = 1;
        Menu_SelectById(MENU(8), 0x38);
        Menu_SelectById(MENU(7), gPlayerRecs[0].bike);
        Menu_SelectById(MENU(0xD), gSave.cops);
        Menu_SelectById(MENU(0xC), gSave.traffic);
        Menu_SelectById(MENU(0xB), gSave.opponents);
        Menu_SelectById(MENU(6), gSave.rank);
        Menu_SelectById(MENU(9), gSave.hotseatPlayers);
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
        break;
    case 0x1B:
        gSave.mode = 1;
        gSave.unk1B = 1;
        gSave.numPlayers = 1;
        gSave.raceDone = 0;
        gSave.rank = 0;
        gPlayerRecs[0].gang = 2;
        gSave.course = 0x26;
        gPlayerRecs[0].bike = 0x12;
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
        Progress_ClearFugitivesCaught();
        break;
    case 0x1E:
        gSave.mode = 0x10;
        gSave.numPlayers = 2;
        gSave.course = 1;
        gSave.raceDone = 0;
        gPlayerRecs[0].bike = 0;
        gPlayerRecs[1].bike = 9;
        Menu_SelectById(MENU(0xF), 1);
        Menu_SelectById(MENU(0x10), gPlayerRecs[0].bike);
        Menu_SelectById(MENU(0x11), gPlayerRecs[1].bike);
        Menu_SelectById(MENU(6), gSave.rank);
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
        break;
    case 0x20: {
        PlayerRec* e;

        gSave.mode = 0x11;
        gSave.numPlayers = 2;
        gSave.course = 0x26;
        e = gPlayerRecs;
        gSave.raceDone = 0;
        e[0].bike = 0x12;
        e[1].bike = 9;
        Menu_SelectById(MENU(0x12), 0x26);
        Menu_SelectById(MENU(0x13), e[0].bike);
        Menu_SelectById(e[0].bike >= 0x12 ? MENU(0x15) : MENU(0x14), e[1].bike);
    }
        Menu_SelectById(MENU(6), gSave.rank);
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
        break;
    case 0x22:
        gSave.mode = 0x18;
        gSave.raceDone = 0;
        gSave.numPlayers = 2;
        gSave.course = 1;
        gPlayerRecs[0].bike = 7;
        gPlayerRecs[1].bike = 7;
        Menu_SelectById(MENU(0xF), 1);
        Menu_SelectById(MENU(0x18), gPlayerRecs[0].bike);
        Menu_SelectById(MENU(0x19), gPlayerRecs[1].bike);
        Menu_SelectById(MENU(6), gSave.rank);
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
        gPlayerRecs[0].monkey = 2;
        gPlayerRecs[1].monkey = 2;
        break;
    case 0x24:
        gSave.mode = 8;
        gSave.raceDone = 0;
        gSave.unk1B = 1;
        gSave.numPlayers = 1;
        gSave.rank = 0;
        gSave.course = 4;
        gPlayerRecs[0].bike = 7;
        gPlayerRecs[1].bike = 7;
        Menu_SelectById(MENU(0x16), 4);
        Menu_SelectById(MENU(0x17), gPlayerRecs[0].bike);
        gMenuScreens[k]->sel = MenuItem_FindMarked(gMenuScreens[k]);
        gPlayerRecs[0].monkey = 1;
        break;
    }
}


#ifdef NON_MATCHING
// Menu_InitTables (F): menu table initialization. 18 differences (2026-12-13; was 49): the fill loops are plain for
// loops over a shared variable i counting up (GCC turns them into down-counting ones with the counter in t0 and hoists
// the value before the counter, as in the original; an inline Tbl_Fill or a down-counting for gives other registers).
// What remains is the placement of li with constants 8, 24, 38 in two groups of stores (D_8009C6C8, D_8009C7B8): the
// scheduler places them differently. The line order follows the original assembly (the store order of each group was
// found with ordperm.py); permutations of the first store 8 or 4 — 25–29
// Checked against asm 2026-12-14: the logic matches (all 173 "address — value" stores match).
// Menu_InitTables (F): ініціалізація таблиць меню. 18 розбіжностей (2026-12-13; було 49): цикли заповнення — звичайні
// for за спільною змінною i, що рахують угору (GCC обертає їх у спадні з лічильником у t0, а значення виносить перед
// лічильником, як в оригіналі; inline Tbl_Fill чи спадний for дають інші регістри). Лишилося розміщення li зі сталими
// 8, 24, 38 у двох групах записів (D_8009C6C8, D_8009C7B8): планувальник ставить їх інакше. Порядок рядків — як в
// асемблері оригіналу (порядок записів кожної групи підібрано ordperm.py); перестановки першого запису 8 чи 4 — 25–29
// Звірено з asm 2026-12-14: логіка збігається (усі 173 записи «адреса — значення» збігаються).
extern s32 D_8009CAF8[];
extern s32 D_8009C9B0[];
extern s32 D_8009C8A8[];
extern s32 D_8009C7B8[];
extern MenuScreenFn P32 D_8009C8C0[];
extern MenuScreenFn P32 D_8009CC40[];
s32 Menu_HandleItemButtons(s8* p);
s32 MenuItem_HandleTrioOpts(s8* p);
s32 MenuItem_HandleCourseSel(MenuScreen* p);
s32 NameEntry_Step(s8* p);
s32 Records_NameEntryStep(MenuScreen* p);
s32 VolumeScreen_Step(MenuScreen* p);
s32 MenuItem_HandlePlayerOpts(MenuScreen* p);
s32 MenuItem_HandleSplitOpts(MenuScreen* p);
s32 Jukebox_Step(MenuScreen* p);
s32 MenuItem_GotoMappedBtn(MenuScreen* p);
s32 MenuItem_GotoMapped(MenuScreen* r);
s32 Menu_ConfirmBack(MenuScreen* p);
s32 func_8006AC80(MenuScreen* p);
s32 Menu_CheckAnyButton(MenuScreen* m);
s32 Menu_CheckSecretCombo(MenuScreen* m);
void func_8006B7BC(s8* p);
s32 func_8006BE84(MenuScreen* p);
s32 func_8006C06C(MenuScreen* p);
s32 func_8006C124(MenuScreen* p);
s32 func_8006C1DC(MenuScreen* p);
s32 func_8006C290(MenuScreen* p);
s32 Menu_ExitToGame(void);

// Initial fill of the menu tables: D_8009CAF8, D_8009C9B0 (81 entries), D_8009C8A8 (6), D_8009C6C8, D_8009C7B8 (59
// entries, one per screen) — with screen numbers, the rest -1; screen handlers D_8009C8C0 (default
// Menu_HandleItemButtons) and item handlers D_8009CC40 (default func_8006B7BC)
// 2026-12-13 (3): what remains is the store order of constants 29/38 in D_8009C7B8 and li 8 in D_8009C6C8; permutations
// of [39]=38 (19–29) — 13 (with alignment)
// Початкове заповнення таблиць меню: D_8009CAF8, D_8009C9B0 (81 запис), D_8009C8A8 (6), D_8009C6C8, D_8009C7B8 (59
// записів, по одному на екран) — номерами екранів, решта -1; обробники екранів D_8009C8C0 (типово
// Menu_HandleItemButtons) і пунктів D_8009CC40 (типово func_8006B7BC)
// 2026-12-13 (3): лишається порядок записів сталих 29/38 у D_8009C7B8 і li 8 у D_8009C6C8; перестановки [39]=38 (19–29)
// — 13 (з вирівнюванням)
// 2026-12-15: store order of the D_8009C6C8 and D_8009C7B8 tables found by order search — 13 → 2: one store of 24
// (D_8009C7B8[25]) lands two stores earlier than in the original.
// 2026-12-15: порядок записів таблиць D_8009C6C8 і D_8009C7B8 знайдено пошуком — 13 → 2: один запис 24
// (D_8009C7B8[25]) стоїть на два записи раніше, ніж в оригіналі.
void Menu_InitTables(void) {
    s32 i;

    for (i = 0; i <= 0x50; i++) {
        D_8009CAF8[i] = -1;
    }
    D_8009CAF8[2] = 5;
    D_8009CAF8[3] = 29;
    D_8009CAF8[4] = 42;
    D_8009CAF8[5] = 6;
    D_8009CAF8[7] = 24;
    D_8009CAF8[6] = 27;
    D_8009CAF8[27] = 30;
    D_8009CAF8[28] = 32;
    D_8009CAF8[29] = 36;
    D_8009CAF8[30] = 34;
    D_8009CAF8[31] = 38;
    D_8009CAF8[63] = 43;
    D_8009CAF8[64] = 44;
    D_8009CAF8[65] = 45;
    D_8009CAF8[66] = 46;
    D_8009CAF8[70] = 50;
    D_8009CAF8[69] = 47;
    D_8009CAF8[68] = 48;
    D_8009CAF8[67] = 49;
    D_8009CAF8[71] = 51;
    D_8009CAF8[8] = 8;
    D_8009CAF8[14] = 9;
    D_8009CAF8[11] = 57;
    D_8009CAF8[20] = 25;
    D_8009CAF8[60] = 39;
    D_8009CAF8[25] = 57;
    D_8009CAF8[15] = 57;
    D_8009CAF8[19] = 26;
    D_8009CAF8[32] = 31;
    D_8009CAF8[55] = 40;
    D_8009CAF8[36] = 57;
    D_8009CAF8[61] = 57;
    D_8009CAF8[59] = 26;
    D_8009CAF8[38] = 33;
    D_8009CAF8[42] = 57;
    D_8009CAF8[44] = 57;
    D_8009CAF8[47] = 35;
    D_8009CAF8[52] = 57;
    for (i = 0; i <= 0x50; i++) {
        D_8009C9B0[i] = -1;
    }
    D_8009C9B0[9] = 8;
    D_8009C9B0[10] = 8;
    D_8009C9B0[12] = 11;
    D_8009C9B0[13] = 11;
    D_8009C9B0[26] = 25;
    D_8009C9B0[16] = 15;
    D_8009C9B0[17] = 15;
    D_8009C9B0[18] = 15;
    D_8009C9B0[33] = 32;
    D_8009C9B0[34] = 32;
    D_8009C9B0[35] = 32;
    D_8009C9B0[37] = 36;
    D_8009C9B0[39] = 38;
    D_8009C9B0[40] = 38;
    D_8009C9B0[41] = 38;
    D_8009C9B0[43] = 42;
    D_8009C9B0[45] = 44;
    D_8009C9B0[46] = 44;
    D_8009C9B0[48] = 47;
    D_8009C9B0[49] = 47;
    D_8009C9B0[50] = 47;
    D_8009C9B0[51] = 47;
    D_8009C9B0[53] = 52;
    D_8009C9B0[54] = 52;
    D_8009C9B0[56] = 55;
    D_8009C9B0[57] = 55;
    D_8009C9B0[58] = 55;
    D_8009C9B0[62] = 61;
    for (i = 0; i <= 5; i++) {
        D_8009C8A8[i] = -1;
    }
    for (i = 0; i <= 0x3A; i++) {
        ((s32*)D_8009C6C8)[i] = -1;
    }
    ((s32*)D_8009C6C8)[0] = 1;
    ((s32*)D_8009C6C8)[1] = 3;
    ((s32*)D_8009C6C8)[3] = 2;
    ((s32*)D_8009C6C8)[2] = 4;
    ((s32*)D_8009C6C8)[6] = 7;
    ((s32*)D_8009C6C8)[12] = 13;
    ((s32*)D_8009C6C8)[16] = 17;
    ((s32*)D_8009C6C8)[22] = 4;
    ((s32*)D_8009C6C8)[20] = 21;
    ((s32*)D_8009C6C8)[21] = 22;
    ((s32*)D_8009C6C8)[11] = 10;
    ((s32*)D_8009C6C8)[15] = 10;
    ((s32*)D_8009C6C8)[19] = 10;
    ((s32*)D_8009C6C8)[10] = 8;
    ((s32*)D_8009C6C8)[13] = 8;
    ((s32*)D_8009C6C8)[14] = 8;
    ((s32*)D_8009C6C8)[17] = 8;
    ((s32*)D_8009C6C8)[28] = 27;
    ((s32*)D_8009C6C8)[18] = 8;
    ((s32*)D_8009C6C8)[23] = 8;
    ((s32*)D_8009C6C8)[37] = 36;
    ((s32*)D_8009C6C8)[51] = 42;
    ((s32*)D_8009C6C8)[50] = 42;
    ((s32*)D_8009C6C8)[48] = 42;
    ((s32*)D_8009C6C8)[47] = 42;
    ((s32*)D_8009C6C8)[49] = 42;
    ((s32*)D_8009C6C8)[25] = 24;
    ((s32*)D_8009C6C8)[39] = 38;
    ((s32*)D_8009C6C8)[26] = 24;
    ((s32*)D_8009C6C8)[41] = 40;
    ((s32*)D_8009C6C8)[9] = 8;
    ((s32*)D_8009C6C8)[56] = 42;
    ((s32*)D_8009C6C8)[58] = 4;
    for (i = 0; i <= 0x3A; i++) {
        D_8009C7B8[i] = -1;
    }
    D_8009C7B8[5] = 4;
    D_8009C7B8[6] = 5;
    D_8009C7B8[25] = 24;
    D_8009C7B8[30] = 29;
    D_8009C7B8[36] = 29;
    D_8009C7B8[7] = 5;
    D_8009C7B8[8] = 5;
    D_8009C7B8[34] = 29;
    D_8009C7B8[32] = 29;
    D_8009C7B8[24] = 5;
    D_8009C7B8[27] = 5;
    D_8009C7B8[31] = 30;
    D_8009C7B8[35] = 34;
    D_8009C7B8[33] = 32;
    D_8009C7B8[29] = 4;
    D_8009C7B8[42] = 4;
    D_8009C7B8[38] = 29;
    D_8009C7B8[39] = 38;
    D_8009C7B8[43] = 42;
    D_8009C7B8[44] = 42;
    D_8009C7B8[45] = 42;
    D_8009C7B8[40] = 38;
    D_8009C7B8[46] = 42;
    D_8009C7B8[51] = 42;
    D_8009C7B8[50] = 42;
    D_8009C7B8[47] = 42;
    D_8009C7B8[48] = 42;
    D_8009C7B8[49] = 42;
    D_8009C7B8[26] = 24;
    D_8009C7B8[9] = 8;
    D_8009C7B8[41] = 40;
    D_8009C7B8[56] = 42;
    D_8009C7B8[58] = 4;
    for (i = 0; i <= 0x3A; i++) {
        ((s32*)D_8009C8C0)[i] = (s32)Menu_HandleItemButtons;
    }
    D_8009C8C0[0] = MenuItem_GotoMapped;
    D_8009C8C0[1] = Menu_CheckAnyKeySfx;
    D_8009C8C0[3] = func_8006AC80;
    D_8009C8C0[42] = Menu_CheckSecretCombo;
    D_8009C8C0[53] = Menu_CheckAnyButton;
    D_8009C8C0[54] = Menu_ConfirmBack;
    D_8009C8C0[55] = Menu_ConfirmBack;
    D_8009C8C0[43] = func_8006C06C;
    D_8009C8C0[44] = func_8006C124;
    D_8009C8C0[45] = func_8006C1DC;
    D_8009C8C0[46] = func_8006C290;
    D_8009C8C0[49] = MenuItem_HandlePlayerOpts;
    D_8009C8C0[51] = MenuItem_HandleSplitOpts;
    D_8009C8C0[48] = VolumeScreen_Step;
    D_8009C8C0[47] = Jukebox_Step;
    D_8009C8C0[50] = MenuItem_GotoMappedBtn;
    D_8009C8C0[21] = MenuItem_GotoMappedBtn;
    D_8009C8C0[52] = Records_NameEntryStep;
    D_8009C8C0[56] = (MenuScreenFn)NameEntry_Step;
    D_8009C8C0[26] = MenuItem_HandleCourseSel;
    D_8009C8C0[57] = (MenuScreenFn)Menu_ExitToGame;
    D_8009C8C0[2] = Menu_CheckAnyKeySfx;
    D_8009C8C0[6] = Menu_CheckAnyKeySfx;
    D_8009C8C0[12] = Menu_CheckAnyKeySfx;
    D_8009C8C0[16] = Menu_CheckAnyKeySfx;
    D_8009C8C0[20] = Menu_CheckAnyKeySfx;
    D_8009C8C0[22] = Menu_CheckAnyKeySfx;
    D_8009C8C0[11] = Menu_CheckAnyKeySfx;
    D_8009C8C0[15] = Menu_CheckAnyKeySfx;
    D_8009C8C0[19] = Menu_CheckAnyKeySfx;
    D_8009C8C0[25] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    D_8009C8C0[39] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    D_8009C8C0[58] = Menu_CheckAnyKeySfx;
    for (i = 0; i <= 0x24; i++) {
        ((s32*)D_8009CC40)[i] = (s32)func_8006B7BC;
    }
    D_8009CC40[31] = func_8006BE84;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Menu_InitTables);
#endif

s32 Menu_HandleItemButtons(s8* p) {
    return Menu_HandleButtons(p, p[0xE], p[0xE] + p[0xF]);
}

extern u8 D_8009C690;
extern u8 D_8009C691;
extern u8 D_8009C692;

// Menu item with three gSave settings (bytes 9–11). For p+2 == 0x7FFF saves them in D_8009C690–D_8009C692; after
// Menu_HandleItemButtons, on code MS->inputEvents == 4 (and result 1) restores the saved values and selects them in
// menus gMenuDescs[11]–[13]. Other menu codes do nothing. Returns the result of Menu_HandleItemButtons, with 2 instead
// of 0
// Пункт меню з трьома налаштуваннями gSave (байти 9–11). Для p+2 == 0x7FFF зберігає їх у D_8009C690–D_8009C692; після
// Menu_HandleItemButtons за кодом MS->inputEvents == 4 (і результату 1) повертає збережені значення й вибирає їх у меню
// gMenuDescs[11]–[13]. Решта кодів меню нічого не робить. Повертає результат Menu_HandleItemButtons, а замість 0 — 2
s32 MenuItem_HandleTrioOpts(s8* p) {
    s32 r;

    if (*(s16*)(p + 2) == 0x7FFF) {
        SaveData* t = &gSave;

        D_8009C690 = t->opponents;
        D_8009C691 = t->traffic;
        D_8009C692 = t->cops;
    }
    r = Menu_HandleItemButtons(p);
    switch (MS->inputEvents) {
    case 4:
        if (r == 1) {
            SaveData* t = &gSave;

            t->opponents = D_8009C690;
            Menu_SelectById(gMenuDescs[11], (s8)D_8009C690);
            t->traffic = D_8009C691;
            Menu_SelectById(gMenuDescs[12], (s8)D_8009C691);
            t->cops = D_8009C692;
            Menu_SelectById(gMenuDescs[13], (s8)D_8009C692);
        }
        break;
    case 0:
    case 1:
    case 2:
    case 8:
    case 0x10:
    case 0x20:
    case 0x40:
    case 0x80:
        break;
    }
    if (r == 0) {
        r = 2;
    }
    return r;
}

// Like Menu_HandleItemButtons, but for p+2 == 0x7FFF first takes the value from gSave.course, and on result 1 moves
// MS->pendingNext into next and, if MS->newGamePending is not 0, calls Menu_ResetNewGame
// Як Menu_HandleItemButtons, але для p+2 == 0x7FFF спершу бере значення з gSave.course, а за результату 1 переносить
// MS->pendingNext у next і, якщо MS->newGamePending не 0, викликає Menu_ResetNewGame
s32 MenuItem_HandleCourseSel(MenuScreen* p) {
    s32 r;

    if (p->timer == 0x7FFF) {
        u8 c = gSave.course;

        MS->recordTrack = c;
        Menu_SelectById(gMenuDescs[10], (s8)c);
    }
    r = Menu_HandleButtons((s8*)p, (s8)p->firstPlayer, (s8)p->firstPlayer + (s8)p->numPlayers);
    if (r == 1) {
        MenuState* g = &gMenuState;

        g->next = *(u16*)&g->pendingNext;
        if (g->newGamePending != 0) {
            Menu_ResetNewGame(gSave.newCareer ? 0x18 : 0x26);
        }
    }
    return r;
}

extern s32 D_8009CCD4;
extern s32 D_8009CCD8;
extern s32 D_80088DF0;
// The name being entered (9 bytes with the terminating zero), word-aligned: the inlined strcpy copies it by words
// Ім'я, яке вводять (9 байтів із нулем), вирівняне на слово: вбудований strcpy копіює його словами
extern char D_80088C84[] ALIGNED(4);
extern char D_80088C90[];
extern u8 D_80088C9C[]; // character grid, 5 rows of 9 / сітка символів, 5 рядків по 9
extern char* P32 gCheatNames[]; // cheat codes entered as the player name: HAMZNX, GPOWOP, FDMFG, EQWJD, DIEOF, CMB, BDK, KLFSDA / чит-коди, що вводяться як ім’я гравця: HAMZNX, GPOWOP, FDMFG, EQWJD, DIEOF, CMB, BDK, KLFSDA
extern s32 gCheatFlags; // bit k — gCheatNames[k] entered; the game checks only 0x01, 0x02, 0x04 and 0x20 / біт k — введено gCheatNames[k]; гра перевіряє лише 0x01, 0x02, 0x04 і 0x20
extern s32 D_8009C7B8[];

// Name entry: character grid D_80088C9C (5 rows of 9, cursor D_8009CCD4 / D_8009CCD8), name D_80088C84 with position
// D_80088DF0. For p+2 == 0x7FFF it first resets everything and fills the name with «_». Buttons in the bottom row: 0–1
// — back, 2 — forward, 3–4 — space, 5–6 — delete, 7–8 — done (copies the name to D_80088C90 and, if it is in
// gCheatNames, sets the matching bit in gCheatFlags). Returns 1 to exit, otherwise 2
// Введення імені: сітка символів D_80088C9C (5 рядків по 9, курсор D_8009CCD4 / D_8009CCD8), ім'я D_80088C84 з позицією
// D_80088DF0. Для p+2 == 0x7FFF спершу скидає все й заповнює ім'я «_». У нижньому рядку кнопки: 0–1 — назад, 2 —
// вперед, 3–4 — пробіл, 5–6 — стерти, 7–8 — готово (копіює ім'я в D_80088C90 і, якщо воно є в gCheatNames, ставить
// відповідний біт у gCheatFlags). Повертає 1 для виходу, інакше 2
s32 NameEntry_Step(s8* p) {
    s32 r = 0;
    s32 i;
    s32 k;

    if (*(s16*)(p + 2) == 0x7FFF) {
        D_8005ACAC = 0;
        D_8009CCD4 = 0;
        D_8009CCD8 = 0;
        D_80088DF0 = 0;
        __builtin_strcpy(D_80088C84, "________"); // the original was built with the builtin strcpy / оригінал зібрано з вбудованим strcpy
        RODATA_PAD(); // in the original TU 4 more zero bytes follow the string / у TU оригіналу після рядка ще 4 нульові байти
    }
    for (i = p[0xE]; i < p[0xE] + p[0xF] && r == 0; i++) {
        if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
            MenuSfx_Play(3);
            r = 1;
            {
                MenuState* m = &gMenuState;

                m->next = *(u16*)&D_8009C7B8[*(s16*)(p + 6)];
            }
        } else if (gPads[i].ent[PADK_CROSS].pressed > 0) {
            r = 2;
            if (D_8009CCD8 == 4) {
                switch (D_8009CCD4) {
                case 3:
                case 4:
                    if ((u32)D_80088DF0 < 8) {
                        D_80088C84[D_80088DF0] = ' ';
                        if (D_80088DF0 < 7) {
                            D_80088DF0++;
                        }
                    }
                    break;
                case 5:
                case 6:
                    D_80088C84[D_80088DF0] = '_';
                case 0:
                case 1:
                    if (D_80088DF0 > 0) {
                        D_80088DF0--;
                    }
                    break;
                case 7:
                case 8:
                    if (D_80088C84[D_80088DF0] == '_') {
                        D_80088C84[D_80088DF0] = 0;
                    } else {
                        D_80088C84[D_80088DF0 + 1] = 0;
                    }
                    strcpy(D_80088C90, D_80088C84);
                    for (k = 0; k < 8; k++) {
                        if (strcmp(D_80088C90, gCheatNames[k]) == 0) {
                            gCheatFlags |= 1 << k;
                            break;
                        }
                    }
                    r = 1;
                    {
                        MenuState* m = &gMenuState;

                        m->next = *(u16*)(D_8009C6C8 + *(s16*)(p + 6) * 4);
                    }
                    break;
                case 2:
                    if (D_80088DF0 < 7) {
                        D_80088DF0++;
                    }
                    break;
                }
            } else {
                s32 cell = D_8009CCD8 * 9 + D_8009CCD4;

                D_80088C84[D_80088DF0] = D_80088C9C[cell];
                if (D_80088DF0 < 7) {
                    D_80088DF0++;
                }
            }
        } else if (gPads[i].ent[PADK_RIGHT].pressed != 0) {
            r = 2;
            switch (D_8009CCD4) {
            case 0:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                if (D_8009CCD8 == 4) {
                    D_8009CCD4 += 2;
                } else {
                    D_8009CCD4 += 1;
                }
                break;
            default:
                D_8009CCD4++;
                break;
            }
            if (D_8009CCD4 >= 9) {
                D_8009CCD4 = 0;
            }
        } else if (gPads[i].ent[PADK_LEFT].pressed != 0) {
            r = 2;
            switch (D_8009CCD4) {
            case 1:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
                if (D_8009CCD8 == 4) {
                    D_8009CCD4 -= 2;
                } else {
                    D_8009CCD4 -= 1;
                }
                break;
            default:
                D_8009CCD4--;
                break;
            }
            if (D_8009CCD4 < 0) {
                D_8009CCD4 = 8;
            }
        } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
            r = 2;
            if (++D_8009CCD8 >= 5) {
                D_8009CCD8 = 0;
            }
        } else if (gPads[i].ent[PADK_UP].pressed != 0) {
            r = 2;
            if (--D_8009CCD8 < 0) {
                D_8009CCD8 = 4;
            }
        }
    }
    if (r == 0) {
        r = 2;
    }
    RODATA_PAD(); // in the original TU the jump table of the next function is aligned to 8 / у TU оригіналу таблиця переходів наступної функції вирівняна на 8
    return r;
}

// Track records table row (0x14 bytes, 8 of them from +0x10 of a D_80053A88 entry)
// Рядок таблиці рекордів траси (0x14 байтів, по 8 від +0x10 запису D_80053A88)
typedef struct {
    /* 0x00 */ char name[0xC];
    /* 0x0C */ s32 time; // in 1/300 s; 9999 — empty / у 1/300 с; 9999 — порожньо
    /* 0x10 */ s8 bike; // byte for Bike_NameStrId / байт для Bike_NameStrId
    /* 0x11 */ s8 flagE7;
    /* 0x12 */ s8 flagE8;
    /* 0x13 */ s8 flagE6;
} BestRow;

// Track entry in D_80053A88 (0xB0 bytes): from +0x10 — 8 records rows
// Запис траси в D_80053A88 (0xB0 байтів): від +0x10 — 8 рядків рекордів
typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ BestRow rows[8];
} BestTbl;

extern s32 D_800D9C40[];

#ifdef NON_MATCHING
// Records_NameEntryStep (F): name entry for the records table. 18 instructions remain — only registers in the block
// after the row shift (case 7/8): in the original the address of row n is in a0 and the gPlayerRecs base in v1, ours
// uses v1 and t0/a0.
// Variable n is shared by the grid cell number and the table place (both in s2 in the original); t at function level
// gets no register, so GCC recomputes &gSave in t0 each time, as in the original
// Name entry for the records table: the same character grid as in NameEntry_Step, but «done» (7–8) inserts the result
// of player gSave.curPlayer (gPlayerRecs time, bike, opponents/traffic/cops marks) into the track table D_80053A88 and,
// if it is first place, copies it to the table header D_800D9C40. Returns 1 to exit, otherwise 2
// 2026-12-13: a local PlayerRec* pr = &gPlayerRecs[pl] for writing bike/time gives the row a0, as in the original (18 →
// 13), but pr is computed before the row index (in the original — after); BestRow* row, gSave.* directly, pr[pl] — 200+
// or 18 — 13
// 2026-12-13 (2): left side first — `tb->rows[n].bike = (pr = &gPlayerRecs[pl])->bike` puts n*20 before pr, as in the
// original (13 → 9); remaining: the gPlayerRecs base (lui) is before pl*36 in the original, after it in ours. pr =
// gPlayerRecs; pr += pl — 22, (pr = gPlayerRecs)[pl] — 18, byte offset o = pl*0x24 — 13, BestRow* row in the block —
// 200+ (+0x10 does not fold) — 9
// 2026-12-13 (3): pl + gPlayerRecs, &pl[gPlayerRecs], byte offsets, separate base (18), direct gPlayerRecs[pl] (18),
// gSave.curPlayer (283) — 9
// Checked against asm 2026-12-14: the logic matches.
// Records_NameEntryStep (F): введення імені для таблиці рекордів. Лишається 18 інструкцій — лише регістри в блоці після
// зсуву рядків (case 7/8): в оригіналі адреса рядка n у a0, база gPlayerRecs у v1, у нас v1 і t0/a0. Змінна n спільна
// для номера клітинки сітки й місця в таблиці (в оригіналі обидва в s2); t на рівні функції не дістає регістра, тому
// GCC щоразу заново рахує &gSave у t0, як в оригіналі
// Введення імені для таблиці рекордів: та сама сітка символів, що й у NameEntry_Step, але «готово» (7–8) вставляє
// результат гравця gSave.curPlayer (час gPlayerRecs, мотоцикл, позначки opponents/traffic/cops) у таблицю траси
// D_80053A88 і, якщо це перше місце, копіює в заголовок таблиці D_800D9C40. Повертає 1 для виходу, інакше 2
// 2026-12-13: локальний PlayerRec* pr = &gPlayerRecs[pl] для запису bike/time дає рядку a0, як в оригіналі (18 → 13),
// але pr рахується до індексу рядка (в оригіналі — після); BestRow* row, gSave.* напряму, pr[pl] — 200+ або 18 — 13
// 2026-12-13 (2): лівий бік першим — `tb->rows[n].bike = (pr = &gPlayerRecs[pl])->bike` ставить n*20 перед pr, як в
// оригіналі (13 → 9); лишилося: база gPlayerRecs (lui) в оригіналі перед pl*36, у нас після. pr = gPlayerRecs; pr += pl
// — 22, (pr = gPlayerRecs)[pl] — 18, байтове зміщення o = pl*0x24 — 13, BestRow* row у блоці — 200+ (+0x10 не
// згортається) — 9
// 2026-12-13 (3): pl + gPlayerRecs, &pl[gPlayerRecs], байтові зміщення, окрема база (18), прямі gPlayerRecs[pl] (18),
// gSave.curPlayer (283) — 9
// Звірено з asm 2026-12-14: логіка збігається.
s32 Records_NameEntryStep(MenuScreen* p) {
    s32 r = 0;
    s32 i;
    s32 k;
    s32 n;
    s8* t = (s8*)&gSave;

    if (p->timer == 0x7FFF) {
        D_8005ACAC = 0;
        D_8009CCD4 = 0;
        D_8009CCD8 = 0;
        D_80088DF0 = 0;
    }
    for (i = (s8)p->firstPlayer; i < (s8)p->firstPlayer + (s8)p->numPlayers && r == 0; i++) {
        if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
            MenuSfx_Play(3);
            MS->next = 0x1A;
            r = 1;
        } else if (gPads[i].ent[PADK_CROSS].pressed > 0) {
            r = 2;
            if (D_8009CCD8 == 4) {
                switch (D_8009CCD4) {
                case 3:
                case 4:
                    if ((u32)D_80088DF0 < 8) {
                        D_80088C84[D_80088DF0] = ' ';
                        if (D_80088DF0 < 7) {
                            D_80088DF0++;
                        }
                    }
                    break;
                case 5:
                case 6:
                    D_80088C84[D_80088DF0] = '_';
                case 0:
                case 1:
                    if (D_80088DF0 > 0) {
                        D_80088DF0--;
                    }
                    break;
                case 7:
                case 8: {
                    BestTbl* tb;
                    s32 pl;
                    s32 trk;

                    D_80088C84[8] = 0;
                    n = 0;
                    pl = (u8)t[0x13];
                    trk = ((SaveData*)t)->course - 0x38;
                    tb = (BestTbl*)D_80053A88 + trk;
                    for (k = 7; k >= 0; k--) {
                        if (tb->rows[k].time >= gPlayerRecs[pl].unk0) {
                            n = k;
                        }
                    }
                    for (k = 7; n < k; k--) {
                        tb->rows[k].flagE6 = tb->rows[k - 1].flagE6;
                        tb->rows[k].flagE7 = tb->rows[k - 1].flagE7;
                        tb->rows[k].flagE8 = tb->rows[k - 1].flagE8;
                        tb->rows[k].time = tb->rows[k - 1].time;
                        tb->rows[k].bike = tb->rows[k - 1].bike;
                        strcpy(tb->rows[k].name, tb->rows[k - 1].name);
                    }
                    {
                        PlayerRec* pr;

                        tb->rows[n].bike = (pr = &gPlayerRecs[pl])->bike;
                        tb->rows[n].time = pr->unk0;
                    }
                    tb->rows[n].flagE6 = ((SaveData*)t)->cops;
                    tb->rows[n].flagE7 = ((SaveData*)t)->opponents;
                    tb->rows[n].flagE8 = ((SaveData*)t)->traffic;
                    for (k = 0; k < 8; k++) {
                        if (D_80088C84[k] == '_') {
                            D_80088C84[k] = ' ';
                        }
                    }
                    strcpy(tb->rows[n].name, D_80088C84);
                    if (n == 0) {
                        for (k = 0; k < 4; k++) {
                            ((s32*)tb->pad0)[k] = D_800D9C40[k];
                        }
                    }
                    MS->next = 0x1A;
                    r = 1;
                    break;
                }
                case 2:
                    if (D_80088DF0 < 7) {
                        D_80088DF0++;
                    }
                    break;
                }
            } else {
                n = D_8009CCD8 * 9 + D_8009CCD4;
                D_80088C84[D_80088DF0] = D_80088C9C[n];
                if (D_80088DF0 < 7) {
                    D_80088DF0++;
                }
            }
        } else if (gPads[i].ent[PADK_RIGHT].pressed != 0) {
            r = 2;
            switch (D_8009CCD4) {
            case 0:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                if (D_8009CCD8 == 4) {
                    D_8009CCD4 += 2;
                } else {
                    D_8009CCD4 += 1;
                }
                break;
            default:
                D_8009CCD4++;
                break;
            }
            if (D_8009CCD4 >= 9) {
                D_8009CCD4 = 0;
            }
        } else if (gPads[i].ent[PADK_LEFT].pressed != 0) {
            r = 2;
            switch (D_8009CCD4) {
            case 1:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
                if (D_8009CCD8 == 4) {
                    D_8009CCD4 -= 2;
                } else {
                    D_8009CCD4 -= 1;
                }
                break;
            default:
                D_8009CCD4--;
                break;
            }
            if (D_8009CCD4 < 0) {
                D_8009CCD4 = 8;
            }
        } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
            r = 2;
            if (++D_8009CCD8 >= 5) {
                D_8009CCD8 = 0;
            }
        } else if (gPads[i].ent[PADK_UP].pressed != 0) {
            r = 2;
            if (--D_8009CCD8 < 0) {
                D_8009CCD8 = 4;
            }
        }
    }
    if (r == 0) {
        r = 2;
    }
    RODATA_PAD(); // in the original TU the jump table of the next function is aligned to 8 / у TU оригіналу таблиця переходів наступної функції вирівняна на 8
    return r;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Records_NameEntryStep);
#endif

extern s32 D_80088BD0[][4];
extern s32 D_80088CCC;
extern s32 D_8009C694;
extern u8* P32 D_8009C64C;
extern MenuDesc* P32 D_8009C520;
void Snd_SetChannelVol(s32 i, s32 v);
void MenuSfx_PlayVol(u32 k, s32 v);
void func_8007ECFC(void);

// Sound channel settings entry (D_80088BD0, copy in D_8009C548); +0xC — volume
// Запис налаштувань каналу звуку (D_80088BD0, копія в D_8009C548); +0xC — гучність
typedef struct {
    s32 v[4];
} ChanCfg;

// Channel volume screen. On entry (p+2 == 0x7FFF) saves gSave.surround and the settings of seven channels (D_80088BD0 →
// D_8009C548) and sets flag D_80088CCC; when the flag is set, the function clears it and plays the sound of item
// MS->slider. After Menu_HandleItemButtons, by MS->inputEvents: 1 — restore the saved volumes, 4 — restore everything
// together with gSave.surround (both only when the result is 1), 0x10/0x20 — func_8007ECFC (if D_8009C64C is set) and
// the flag again, 0x40/0x80 — apply volume MS->sliderOut to the channel of item D_8009C64C and play the sound. Returns
// the result of Menu_HandleItemButtons
// Екран гучності каналів. Під час входу (p+2 == 0x7FFF) запам'ятовує gSave.surround і налаштування семи каналів
// (D_80088BD0 → D_8009C548) і ставить прапорець D_80088CCC; поставлений прапорець функція скидає і грає звук пункту
// MS->slider. Після Menu_HandleItemButtons за MS->inputEvents: 1 — повернути збережені гучності, 4 — повернути все
// разом із gSave.surround (обидва лише за результату 1), 0x10/0x20 — func_8007ECFC (якщо є D_8009C64C) і знову
// прапорець, 0x40/0x80 — застосувати гучність MS->sliderOut до каналу пункту D_8009C64C і зіграти звук. Повертає
// результат Menu_HandleItemButtons
s32 VolumeScreen_Step(MenuScreen* p) {
    s32 r;
    s32 i;
    MenuState* g;

    if (p->timer == 0x7FFF) {
        SaveData* t = &gSave;

        D_8009C694 = t->surround;
        for (i = 0; i < 7; i++) {
            D_80088BD0[i][3] = t->chanVol[i];
            ((ChanCfg*)D_8009C548)[i] = ((ChanCfg*)D_80088BD0)[i];
            Snd_SetChannelVol(i, t->chanVol[i]);
        }
        D_80088CCC = 1;
    }
    if (D_80088CCC != 0) {
        u8* e;

        g = MS;
        e = (u8*)g->slider;
        D_80088CCC = 0;
        if (e != NULL) {
            MenuSfx_PlayVol((s8)e[0xB], *g->sliderOut);
        }
    }
    r = Menu_HandleItemButtons((s8*)p);
    switch (MS->inputEvents) {
    case 0x10:
    case 0x20:
        if (D_8009C64C != NULL) {
            func_8007ECFC();
        }
        D_80088CCC = 1;
        break;
    case 0x40:
    case 0x80:
        switch ((s8)D_8009C64C[0xB]) {
        case 0:
            Snd_SetChannelVol(5, *MS->sliderOut);
            break;
        case 1:
            Snd_SetChannelVol(3, *MS->sliderOut);
            break;
        case 2:
            Snd_SetChannelVol(0, *MS->sliderOut);
            break;
        case 3:
            Snd_SetChannelVol(1, *MS->sliderOut);
            break;
        case 4:
            Snd_SetChannelVol(2, *MS->sliderOut);
            break;
        case 5:
            Snd_SetChannelVol(4, *MS->sliderOut);
            break;
        }
        g = MS;
        if (g->slider != NULL) {
            MenuSfx_PlayVol(g->slider->chan, *g->sliderOut);
        }
        break;
    case 1:
        if (r == 1) {
            func_8007ECFC();
            for (i = 0; i < 7; i++) {
                Snd_SetChannelVol(i, gSave.chanVol[i] = D_80088BD0[i][3] = ((ChanCfg*)D_8009C548)[i].v[3]);
            }
        }
        break;
    case 0:
    case 2:
    case 8:
        break;
    case 4:
        if (r == 1) {
            func_8007ECFC();
            {
                SaveData* t = &gSave;

                t->surround = D_8009C694;
                Menu_SelectById(D_8009C520, (s8)D_8009C694);
                for (i = 0; i < 7; i++) {
                    Snd_SetChannelVol(i, t->chanVol[i] = D_80088BD0[i][3]);
                }
            }
        }
        break;
    }
    return r;
}

extern s8 D_8009C698[];
extern s8 D_8009C6A0[];

// Menu item with the settings of six gPlayerRecs entries (bytes 8 and 0x17). For p+2 == 0x7FFF saves them to
// D_8009C698/D_8009C6A0; after Menu_HandleItemButtons, for code MS->inputEvents == 4 (and result 1) restores the saved
// values and selects the values of entry MS->player in menus gMenuDescs[34], [35]. Other menu codes do nothing
// Пункт меню з налаштуваннями шести записів gPlayerRecs (байти 8 і 0x17). Для p+2 == 0x7FFF зберігає їх у
// D_8009C698/D_8009C6A0; після Menu_HandleItemButtons за кодом MS->inputEvents == 4 (і результату 1) повертає збережені
// значення й вибирає в меню gMenuDescs[34], [35] значення запису MS->player. Решта кодів меню нічого не робить
s32 MenuItem_HandlePlayerOpts(MenuScreen* p) {
    s32 r;
    s32 i;
    PlayerRec* t;

    if (p->timer == 0x7FFF) {
        for (i = 0; i < 6; i++) {
            D_8009C698[i] = gPlayerRecs[i].padLayout;
            D_8009C6A0[i] = gPlayerRecs[i].unk17;
        }
    }
    r = Menu_HandleItemButtons((s8*)p);
    switch (MS->inputEvents) {
    case 4:
        if (r == 1) {
            for (i = 0; i < 6; i++) {
                gPlayerRecs[i].padLayout = D_8009C698[i];
                gPlayerRecs[i].unk17 = D_8009C6A0[i];
            }
            t = gPlayerRecs;
            Menu_SelectById(gMenuDescs[34], t[MS->player].padLayout);
            Menu_SelectById(gMenuDescs[35], t[MS->player].unk17);
        }
        break;
    case 0:
    case 1:
    case 2:
    case 8:
    case 0x10:
    case 0x20:
    case 0x40:
    case 0x80:
        break;
    }
    return r;
}

extern u8 D_8009C6A6;
extern u8 D_8009C6A7;

// Menu item with two settings values (gSave.catchUp, unk17). For p+2 == 0x7FFF saves them to D_8009C6A6/D_8009C6A7;
// after Menu_HandleItemButtons, for code MS->inputEvents == 4 (and result 1) restores the saved values and selects them
// in menus gMenuDescs[30], [29]. Other menu codes do nothing (switch tree, as in Jukebox_Step)
// Пункт меню з двома значеннями налаштувань (gSave.catchUp, unk17). Для p+2 == 0x7FFF зберігає їх у
// D_8009C6A6/D_8009C6A7; після Menu_HandleItemButtons за кодом MS->inputEvents == 4 (і результату 1) повертає збережені
// значення й вибирає їх у меню gMenuDescs[30], [29]. Решта кодів меню нічого не робить (дерево switch, як у
// Jukebox_Step)
s32 MenuItem_HandleSplitOpts(MenuScreen* p) {
    s32 r;

    if (p->timer == 0x7FFF) {
        D_8009C6A6 = gSave.catchUp;
        D_8009C6A7 = gSave.viewLayout;
    }
    r = Menu_HandleItemButtons((s8*)p);
    switch (MS->inputEvents) {
    case 4:
        if (r == 1) {
            gSave.catchUp = D_8009C6A6;
            Menu_SelectById(gMenuDescs[30], (s8)D_8009C6A6);
            gSave.viewLayout = D_8009C6A7;
            Menu_SelectById(gMenuDescs[29], (s8)D_8009C6A7);
        }
        break;
    case 0:
    case 1:
    case 2:
    case 8:
    case 0x10:
    case 0x20:
    case 0x40:
    case 0x80:
        break;
    }
    return r;
}

extern s8 gJukeboxSongOnBackup[];
s32 func_8006BE84(MenuScreen* p);

// Jukebox menu item (gMenuDescs[31], [32]). For p+2 == 0x7FFF sets MS->songSelPos = 2, selects the current song and its
// state and saves songOn[] to gJukeboxSongOnBackup. Then tries func_8006BE84, Menu_HandleListButtons and
// Menu_HandleItemButtons until one of them returns nonzero. By code MS->inputEvents: 0x10/0x20 move MS->songSelPos
// within 0..4, 4 (with result 1) restores the saved songOn[]. Other menu codes (0–2, 8, 0x40, 0x80) do nothing: it is
// with them that GCC builds a comparison tree rather than a jump table
// Пункт меню джукбокса (gMenuDescs[31], [32]). Для p+2 == 0x7FFF ставить MS->songSelPos = 2, вибирає поточну пісню і її
// стан і зберігає songOn[] у gJukeboxSongOnBackup. Далі пробує func_8006BE84, Menu_HandleListButtons і
// Menu_HandleItemButtons, доки котрась не поверне ненульове значення. За кодом MS->inputEvents: 0x10/0x20 зсувають
// MS->songSelPos у межах 0..4, 4 (за результату 1) повертає збережені songOn[]. Решта кодів меню (0–2, 8, 0x40, 0x80)
// нічого не робить: саме з ними GCC будує дерево порівнянь, а не таблицю переходів
s32 Jukebox_Step(MenuScreen* p) {
    s32 r;
    s32 i;

    if (p->timer == 0x7FFF) {
        MS->songSelPos = 2;
        Menu_SelectById(gMenuDescs[31], MS->song);
        Menu_SelectById(gMenuDescs[32], gSave.songOn[MS->song]);
        for (i = 0; i < 0x12; i++) {
            gJukeboxSongOnBackup[i] = gSave.songOn[i];
        }
    }
    r = func_8006BE84(p);
    if (r == 0) {
        MS->inList = 1;
        r = Menu_HandleListButtons(p, gMenuDescs[32], (s8)p->firstPlayer, (s8)p->firstPlayer + (s8)p->numPlayers);
        MS->inList = 0;
        Menu_StoreSelection(gMenuDescs[32]);
        if (r == 0) {
            MS->inSubHandler = 1;
            r = Menu_HandleItemButtons((s8*)p);
            MS->inSubHandler = 0;
        }
    }
    switch (MS->inputEvents) {
    case 0x10:
        if (--MS->songSelPos < 0) {
            MS->songSelPos = 0;
        }
        break;
    case 0x20:
        if (++MS->songSelPos >= 5) {
            MS->songSelPos = 4;
        }
        break;
    case 4:
        if (r == 1) {
            for (i = 0; i < 0x12; i++) {
                MusSong_SetInPlaylist(i, gSave.songOn[i] = gJukeboxSongOnBackup[i]);
            }
        }
        break;
    case 0:
    case 1:
    case 2:
    case 8:
    case 0x40:
    case 0x80:
        break;
    }
    return r;
}

// Like MenuItem_GotoMapped for item p, but via Menu_HandleItemButtons: for p->unk2 == 0x7FFF first clears flag 8 (bit
// 3) in MS->flags; if the item did not fire and the flag is set, transfers the value from D_8009C6C8 and returns 1
// Як MenuItem_GotoMapped для пункту p, але через Menu_HandleItemButtons: для p->unk2 == 0x7FFF спершу знімає прапорець
// 8 (біт 3) у MS->flags; якщо пункт не спрацював, а прапорець стоїть — переносить значення з D_8009C6C8 і повертає 1
s32 MenuItem_GotoMappedBtn(MenuScreen* p) {
    s32 r = p->timer;

    *(volatile s32*)&D_8005ACAC = 0;
    if (r == 0x7FFF) {
        MenuState* m = &gMenuState;

        m->flags &= ~8;
    }
    r = Menu_HandleItemButtons((s8*)p);
    if (r == 0) {
        MenuState* m = &gMenuState;

        if (m->flags & 8) {
            m->next = *(u16*)(D_8009C6C8 + m->screen * 4);
            r = 1;
        }
    }
    return r;
}

s32 func_8006A8C4(u8* p) {
    s32 r = 0;

    if (D_80088C50 >= 0xB5) {
        r = Menu_CheckAnyKeySfx(p);
    }
    return r;
}

// Menu item p: if p->unk2 == 0, checks players p[0xE]..p[0xE]+p[0xF] in gPads — when at least one of 14 buttons is
// pressed (pressed > 0), plays sound 2 and sets bit 4 in the menu state flags. Without bit 1 in the flags returns 1 and
// transfers the value from D_8009C6C8
// Пункт меню p: якщо p->unk2 == 0, перевіряє гравців p[0xE]..p[0xE]+p[0xF] у gPads — коли хоч одна з 14 кнопок
// натиснута (pressed > 0), грає звук 2 і ставить біт 4 у прапорцях стану меню. Без біта 1 у прапорцях повертає 1 і
// переносить значення з D_8009C6C8
s32 Menu_CheckAnyKeySfx(MenuScreen* p) {
    s32 k = p->timer;
    s32 r;
    s32 i;

    *(volatile s32*)&D_8005ACAC = 0;
    r = 0;
    if (k == 0) {
        MenuState* g = &gMenuState;
        MenuState* m;

        if (!(g->flags & 1)) {
            r = 1;
        } else {
            m = g;
            for (i = (s8)p->firstPlayer; i < (s8)p->firstPlayer + (s8)p->numPlayers && r == 0; i++) {
                PadCtl* e = &gPads[i];

                if (e->ent[PADK_CROSS].pressed > 0 ||
                    e->ent[PADK_TRIANGLE].pressed > 0 ||
                    e->ent[PADK_SQUARE].pressed > 0 ||
                    e->ent[PADK_CIRCLE].pressed > 0 ||
                    e->ent[PADK_DOWN].pressed > 0 ||
                    e->ent[PADK_UP].pressed > 0 ||
                    e->ent[PADK_LEFT].pressed > 0 ||
                    e->ent[PADK_RIGHT].pressed > 0 ||
                    e->ent[PADK_START].pressed > 0 ||
                    e->ent[PADK_SELECT].pressed > 0 ||
                    e->ent[PADK_L1].pressed > 0 ||
                    e->ent[PADK_L2].pressed > 0 ||
                    e->ent[PADK_R1].pressed > 0 ||
                    e->ent[PADK_R2].pressed > 0) {
                    MenuSfx_Play(2);
                    m->flags |= 4;
                }
            }
        }
    }
    if (r == 1) {
        MenuState* m = &gMenuState;

        m->next = *(u16*)(D_8009C6C8 + m->screen * 4);
    }
    return r;
}

// Resets counter D_8005ACAC. If r->unk2 == 0 and MS->flags is even, copies the value from D_8009C6C8 for the current
// screen to gMenuState + 2 and returns 1, otherwise 0
// Скидає лічильник D_8005ACAC. Якщо r->unk2 == 0 і MS->flags парне, копіює в gMenuState + 2 значення з D_8009C6C8 за
// поточним екраном і повертає 1, інакше 0
s32 MenuItem_GotoMapped(MenuScreen* r) {
    s32 res = 0;
    s32 k = r->timer;

    *(volatile s32*)&D_8005ACAC = 0;
    if (k == 0) {
        res = MS->flags % 2 == 0;
    }
    if (res == 1) {
        MenuState* g = MS;

        g->next = *(u16*)(D_8009C6C8 + g->screen * 4);
    }
    return res;
}

#ifdef NON_MATCHING
// Menu_ConfirmBack (F): 0 structural, 16 instructions (2026-10-30; was 17/43) — only r/i swapped in s2/s1. Found via
// Ghidra: branch 0x4A jumps into branch 0x52 to the write of p+0xA (goto set), r = 1 — in each branch before the write,
// not after.
// Did not help: declaration order of r/i, a moving pointer e (21), &arr[i * 0xC0].
// 2026-12-13: `r = 0` before the loop (not in the declaration) puts r/i in s1/s2, as in the original; what remains is
// the place of the zeroing (in the original — in the delay slot before the Menu_SelectById call). Declaration order,
// break instead of the loop condition, gPads[i] without e, a separate `return 2`, r in the call, branches per Ghidra —
// 16–49 — 14
// 2026-12-13 (2): `r = 0` before the first if and r as the Menu_SelectById argument give move s1,zero in the slot and
// move a1,r, as in the original, but r/i swap registers again (longer r lifetime) — 16. Also with this step: i in a
// separate block, r in a nested block, confirmYes = r, 0 instead of r in the call (GCC still takes r) — 16
// 2026-12-13 (3): r = 0 before if + r in the call — a clean s1/s2 swap (16); g/e at function level, a separate return 2
// — 16–28 — 14
// 2026-12-13 (wave 6): r = 0 before if with confirmYes = r or r in the call (and with a repeated r = 0 before the
// loop), return r ? … : 2, r == 0 first in the condition, r++ in set — 16 (s1/s2 swap)
// 2026-12-13 (wave 7): greg dump — r (10 references, 46 insn) loses to i (11/40). Two cross branches with r = 1 in each
// (cross-jump merges them) raise r to 12/49 against 11/44 — almost (0.735 vs 0.75), but still 16; with a repeated r =
// 0, MenuSfx_Play in each branch — 16…23
// Checked against asm 2026-12-14: the logic matches.
// Menu_ConfirmBack (F): 0 структурних, 16 інструкцій (2026-10-30; було 17/43) — лише r/i у s2/s1 навпаки. Знайдено за
// Ghidra: гілка 0x4A стрибає в гілку 0x52 на запис p+0xA (goto set), r = 1 — у кожній гілці перед записом, а не після.
// Не допомогли: порядок оголошень r/i, рухомий покажчик e (21), &arr[i * 0xC0].
// 2026-12-13: `r = 0` перед циклом (а не в оголошенні) дає r/i у s1/s2, як в оригіналі; лишилося саме місце обнулення
// (в оригіналі — у слоті затримки перед викликом Menu_SelectById). Порядок оголошень, break замість умови циклу,
// gPads[i] без e, `return 2` окремо, r у виклику, гілки за Ghidra — 16–49 — 14
// 2026-12-13 (2): `r = 0` перед першим if і r як аргумент Menu_SelectById дають move s1,zero у слоті й move a1,r, як в
// оригіналі, але r/i знову міняються регістрами (довше життя r) — 16. Ще з цим кроком: i в окремому блоці, r у
// вкладеному блоці, confirmYes = r, 0 замість r у виклику (GCC однаково бере r) — 16
// 2026-12-13 (3): r = 0 перед if + r у виклику — чистий обмін s1/s2 (16); g/e на рівні функції, return 2 окремо — 16–28
// — 14
// 2026-12-13 (хвиля 6): r = 0 перед if з confirmYes = r чи r у виклику (і з повторним r = 0 перед циклом), return r ? …
// : 2, r == 0 першим в умові, r++ у set — 16 (обмін s1/s2)
// 2026-12-13 (хвиля 7): дамп greg — r (10 звертань, 46 insn) програє i (11/40). Дві гілки хреста з r = 1 у кожній
// (cross-jump зливає) піднімають r до 12/49 проти 11/44 — майже (0.735 проти 0.75), але ще 16; з повторним r = 0,
// MenuSfx_Play у кожній гілці — 16…23
// Звірено з asm 2026-12-14: логіка збігається.
s32 Menu_ConfirmBack(MenuScreen* p) {
    s32 r;
    s32 i;
    s32 snd;

    if (p->timer != 0) {
        MS->confirmYes = 0;
        Menu_SelectById(gMenuDescs[36], 0);
    }
    r = 0;
    for (i = (s8)p->firstPlayer; i < (s8)p->firstPlayer + (s8)p->numPlayers && r == 0; i++) {
        MenuState* g = &gMenuState;
        PadCtl* e = &gPads[i];

        if (e->ent[PADK_CROSS].pressed > 0) {
            snd = 2;
            if (g->confirmYes == 0) {
                goto set;
            }
            r = 1;
            g->next = g->backScreen;
        } else {
            snd = 3;
            if (e->ent[PADK_TRIANGLE].pressed <= 0) {
                continue;
            }
        set:
            r = 1;
            g->next = (u16)p->parent;
        }
        MenuSfx_Play(snd);
    }
    if (r == 0) {
        r = 2;
    }
    return r;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Menu_ConfirmBack);
#endif

s32 func_8006AC80(MenuScreen* p) {
    s32 r = 0;

    if (p->timer == 0x7FFF) {
        MS->idleStart = D_80088C40;
    } else if ((u32)(D_80088C40 - MS->idleStart) >= 0x12D) {
        Cd_WaitIdle(2);
        D_8005ACAC = 0;
        r = 1;
    }
    if (r == 1) {
        MenuState* g = MS;

        g->next = *(u16*)(D_8009C6C8 + g->screen * 4);
    }
    return r;
}

// Checks whether any player of item m (indices m+0xE … +0xF) pressed ×, ○, △ or Start; if not and more than 900 frames
// have passed — a transition too. 1 — there is an action (sound 3, item m+0xA becomes current), 2 — none
// Перевіряє, чи хтось із гравців пункту m (індекси m+0xE … +0xF) натиснув ×, ○, △ або Start; якщо ні й минуло понад 900
// кадрів — теж перехід. 1 — є дія (звук 3, пункт m+0xA стає поточним), 2 — немає
s32 Menu_CheckAnyButton(MenuScreen* m) {
    s32 r = 0;
    s32 i;

    if (m->timer == 0x7FFF) {
        D_8005ACAC = 0;
    }
    for (i = (s8)m->firstPlayer; i < (s8)m->firstPlayer + (s8)m->numPlayers && r == 0; i++) {
        if (gPads[i].ent[PADK_CROSS].pressed != 0 ||
            gPads[i].ent[PADK_CIRCLE].pressed != 0 ||
            gPads[i].ent[PADK_TRIANGLE].pressed != 0 ||
            gPads[i].ent[PADK_START].pressed != 0) {
            MenuState* g = MS;

            MenuSfx_Play(3);
            r = 1;
            g->next = (u16)m->parent;
        }
    }
    if (r == 0) {
        if (D_8005ACAC > 900) {
            *(volatile s32*)&D_8005ACAC = 0;
            MenuSfx_Play(3);
            r = 1;
            MS->next = (u16)m->parent;
        }
        if (r == 0) {
            r = 2;
        }
    }
    return r;
}

// Item m: if player 0 holds L1, R1, R2 and Left and presses ×, and the current element is type 12 with id 0x47,
// switches to screen 0x38 and 1. Otherwise the first player m[0xE]..m[0xE]+m[0xF] with △ pressed (if D_8009C7B8 is not
// -1 for the current screen) gives sound 3, a switch to screen gSave.returnScreen and 1; with no action — the result of
// Menu_HandleButtons
// Пункт m: якщо в гравця 0 утримано L1, R1, R2 і Left та натиснуто ×, а поточний елемент — тип 12 з id 0x47, перехід на
// екран 0x38 і 1. Інакше перший гравець m[0xE]..m[0xE]+m[0xF] з натиснутим △ (якщо для поточного екрана D_8009C7B8 не
// -1) дає звук 3, перехід на екран gSave.returnScreen і 1; без дії — результат Menu_HandleButtons
s32 Menu_CheckSecretCombo(MenuScreen* m) {
    s32 r = 0;
    u8* b = ((u8*)m->items);
    s32 i;

    if (b != NULL) {
        u8* e = b + m->sel * 0x78;

        if (gPads[0].ent[PADK_L1].timer > 0 && gPads[0].ent[PADK_R1].timer > 0 && gPads[0].ent[PADK_R2].timer > 0 && gPads[0].ent[PADK_LEFT].timer > 0 &&
            gPads[0].ent[PADK_CROSS].pressed > 0 && *(s16*)(e + 8) == 12 && *(u16*)(e + 0x12) == 0x47) {
            MS->next = 0x38;
            r = 1;
        }
        for (i = (s8)m->firstPlayer; i < (s8)m->firstPlayer + (s8)m->numPlayers && r == 0; i++) {
            if (gPads[i].ent[PADK_TRIANGLE].pressed > 0 && D_8009C7B8[MS->screen] != -1) {
                MenuSfx_Play(3);
                r = 1;
                MS->next = gSave.returnScreen;
            }
        }
    }
    if (r == 0) {
        r = Menu_HandleButtons((s8*)m, (s8)m->firstPlayer, (s8)m->firstPlayer + (s8)m->numPlayers);
    }
    return r;
}

s16 Scene_FindElem(MenuScreen* s, s16 id);

extern s32 D_8009CAF8[]; // target screen for an item of type 0xC/0xD by id (-1 — none) / екран переходу для пункту типу 0xC/0xD за id (-1 — немає)
extern s32 D_8009C9B0[]; // item to go to within the screen, by id (-1 — none) / пункт, на який перейти в межах екрана, за id (-1 — немає)
extern s32 D_8009C8A8[]; // the same for items of type 0x11 by field +0x64 / те саме для пунктів типу 0x11 за полем +0x64
void Menu_SelectNext(u8* m);
void Menu_SelectPrev(u8* m);



// Button handling on menu screen m without an item list: button 0x4A of players 0–1 leads to screen D_8009C7B8 (or to
// 0x36/0x37 with return, with bit 0x400), then players a..b-1: 0x2A/0x32 — previous/next item (Menu_SelectPrev,
// Menu_SelectNext), 0x1A/0x22 — decrease/increase the value of slider MS->slider within limits, 0x52 — select (screen
// D_8009C6C8 or a transition by item), 0x4A — back, 0x3A — screen 0x2A or track, 0x42 — screen 0x35. Returns 1 on a
// transition, 2 on a press, otherwise 0
// Обробка кнопок на екрані меню m без списку пунктів: кнопка 0x4A гравців 0–1 веде на екран D_8009C7B8 (або на
// 0x36/0x37 з поверненням, за біта 0x400), далі гравці a..b-1: 0x2A/0x32 — попередній/наступний пункт (Menu_SelectPrev,
// Menu_SelectNext), 0x1A/0x22 — зменшити/збільшити значення повзунка MS->slider у межах, 0x52 — вибір (екран D_8009C6C8
// або перехід за пунктом), 0x4A — назад, 0x3A — екран 0x2A або трек, 0x42 — екран 0x35. Повертає 1 у разі переходу, 2 у
// разі натискання, інакше 0
s32 Menu_HandleButtons(s8* m, s32 a, s32 b) {
    s32 r = 0;
    s32 i;

    if (*(u8* P32*)(m + 0x10) != NULL) {
        for (i = 0; i < 2 && r == 0; i++) {
            if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
                r = 2;
                if (D_8009C7B8[MS->screen] != -1) {
                    if ((*(u16*)m & 0x400) && gSave.raceDone != 0) {
                        if (gGameState->raceMode == 4) {
                            MS->next = 0x37;
                            MS->backScreen = D_8009C7B8[MS->screen];
                            gMenuScreens[0x37]->parent = MS->screen;
                            gMenuScreens[0x37]->firstPlayer = m[0xE];
                            gMenuScreens[0x37]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        } else {
                            MS->next = 0x36;
                            MS->backScreen = D_8009C7B8[MS->screen];
                            gMenuScreens[0x36]->parent = MS->screen;
                            gMenuScreens[0x36]->firstPlayer = m[0xE];
                            gMenuScreens[0x36]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        }
                    } else {
                        MS->next = D_8009C7B8[MS->screen];
                        MenuSfx_Play(3);
                        r = 1;
                        MS->inputEvents |= 4;
                    }
                } else {
                    MenuSfx_Play(4);
                }
            }
        }
        for (i = a; i < b && r == 0; i++) {
            if (gPads[i].ent[PADK_UP].pressed != 0) {
                r = 2;
                MS->inputEvents |= 0x10;
                Menu_SelectPrev((u8*)m);
            } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
                r = 2;
                MS->inputEvents |= 0x20;
                Menu_SelectNext((u8*)m);
            } else if (gPads[i].ent[PADK_LEFT].pressed != 0) {
                r = 2;
                MS->inputEvents |= 0x40;
                if (MS->slider != NULL) {
                    MS->slider->val -= MS->slider->step;
                    if (MS->slider->val < MS->slider->min) {
                        MS->slider->val = MS->slider->min;
                    }
                    if (MS->sliderOut != NULL) {
                        *MS->sliderOut = MS->slider->val;
                    }
                }
            } else if (gPads[i].ent[PADK_RIGHT].pressed != 0) {
                r = 2;
                MS->inputEvents |= 0x80;
                if (MS->slider != NULL) {
                    MS->slider->val += MS->slider->step;
                    if (MS->slider->val > MS->slider->max) {
                        MS->slider->val = MS->slider->max;
                    }
                    if (MS->sliderOut != NULL) {
                        *MS->sliderOut = MS->slider->val;
                    }
                }
            } else if (gPads[i].ent[PADK_CROSS].pressed > 0) {
                r = 2;
                MS->inputEvents |= 1;
                if (((s32*)D_8009C6C8)[MS->screen] != -1) {
                    MS->next = ((s32*)D_8009C6C8)[MS->screen];
                    MenuSfx_Play(r);
                    r = 1;
                } else {
                    SceneElem* e = &((MenuScreen*)m)->items[*(s16*)(m + 4)];

                    switch (e->type) {
                    case 0xC:
                    case 0xD:
                        if (D_8009CAF8[e->id] != -1) {
                            MS->next = D_8009CAF8[e->id];
                            MenuSfx_Play(2);
                            r = 1;
                        } else if (D_8009C9B0[e->id] != -1) {
                            *(s16*)(m + 4) = Scene_FindElem((MenuScreen*)m, D_8009C9B0[e->id]);
                            MenuSfx_Play(2);
                        } else {
                            MenuSfx_Play(4);
                        }
                        break;
                    case 0x11:
                        if (D_8009C8A8[*(u16*)((u8*)e + 0x64)] != -1) {
                            *(s16*)(m + 4) = Scene_FindElem((MenuScreen*)m, D_8009C8A8[*(u16*)((u8*)e + 0x64)]);
                            MenuSfx_Play(2);
                        } else {
                            MenuSfx_Play(4);
                        }
                        break;
                    default:
                        MenuSfx_Play(4);
                        break;
                    }
                }
            } else if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
                r = 2;
                if (D_8009C7B8[MS->screen] != -1) {
                    if ((*(u16*)m & 0x400) && gSave.raceDone != 0) {
                        if (gGameState->raceMode == 4) {
                            MS->next = 0x37;
                            MS->backScreen = D_8009C7B8[MS->screen];
                            gMenuScreens[0x37]->parent = MS->screen;
                            gMenuScreens[0x37]->firstPlayer = m[0xE];
                            gMenuScreens[0x37]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        } else {
                            MS->next = 0x36;
                            MS->backScreen = D_8009C7B8[MS->screen];
                            gMenuScreens[0x36]->parent = MS->screen;
                            gMenuScreens[0x36]->firstPlayer = m[0xE];
                            gMenuScreens[0x36]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        }
                    } else {
                        MS->next = D_8009C7B8[MS->screen];
                        MenuSfx_Play(3);
                        r = 1;
                        MS->inputEvents |= 4;
                    }
                } else {
                    MenuSfx_Play(4);
                }
            } else if (gPads[i].ent[PADK_SQUARE].pressed > 0) {
                r = 2;
                if (!(*(u16*)m & 0x100)) {
                    s8 k = *(u8*)&gMenuState.screen;

                    gSave.returnScreen = k;
                    gSave.savedItem = gMenuScreens[k]->sel;
                    MS->next = 0x2A;
                    MenuSfx_Play(2);
                    r = 1;
                    MS->inputEvents |= 8;
                } else if (MS->inSubHandler == 0) {
                    MenuSfx_Play(4);
                } else if (MS->musicOn != 0) {
                    MenuMusic_Play(MS->song);
                    MS->musicPlaying = 1;
                }
            } else if (gPads[i].ent[PADK_CIRCLE].pressed > 0) {
                r = 2;
                if (!(*(u16*)m & 0x200)) {
                    MenuSfx_Play(2);
                    MS->next = 0x35;
                    MS->inputEvents |= 2;
                    gMenuScreens[0x35]->parent = *(u16*)(m + 6);
                    gMenuScreens[0x35]->firstPlayer = m[0xE];
                    gMenuScreens[0x35]->numPlayers = m[0xF];
                } else {
                    MenuSfx_Play(4);
                }
            }
        }
    }
    return r;
}


void func_8006B7BC(s8* p) {
    MS->inList = 1;
    Menu_HandleListButtons((MenuScreen*)p, MS->menus[0], p[0xE], p[0xE] + p[0xF]);
    MS->inList = 0;
}


// Button handling on menu screen a with item list b: first (if MS->inList is not set) button 0x4A of players 0–1 leads
// to screen D_8009C7B8 (or to 0x36/0x37 with return, with bit 0x400), then players c..d-1: 0x1A/0x22 — previous/next
// item of b, 0x52 — item select (transition by D_8009CAF8, D_8009C9B0, D_8009C8A8 or by id), 0x4A — back (D_8009C7B8),
// 0x3A — screen 0x2A or track, 0x42 — screen 0x35. Returns 1 on a transition, 2 on a press, otherwise 0
// Обробка кнопок на екрані меню a зі списком пунктів b: спершу (якщо MS->inList не задано) кнопка 0x4A гравців 0–1 веде
// на екран D_8009C7B8 (або на 0x36/0x37 з поверненням, за біта 0x400), далі гравці c..d-1: 0x1A/0x22 —
// попередній/наступний пункт b, 0x52 — вибір пункту (перехід за D_8009CAF8, D_8009C9B0, D_8009C8A8 або за id), 0x4A —
// назад (D_8009C7B8), 0x3A — екран 0x2A або трек, 0x42 — екран 0x35. Повертає 1 у разі переходу, 2 у разі натискання,
// інакше 0
s32 Menu_HandleListButtons(MenuScreen* a, MenuDesc* b, s32 c, s32 d) {
    s32 r = 0;
    s32 i;

    if (b != NULL) {
        if (MS->inList == 0) {
            for (i = 0; i < 2 && r == 0; i++) {
                if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
                    r = 2;
                    if (D_8009C7B8[MS->screen] != -1) {
                        if ((a->flags & 0x400) && gSave.raceDone != 0) {
                            if (gGameState->raceMode == 4) {
                                MS->next = 0x37;
                                MS->backScreen = D_8009C7B8[MS->screen];
                                gMenuScreens[0x37]->parent = MS->screen;
                                gMenuScreens[0x37]->firstPlayer = a->firstPlayer;
                                gMenuScreens[0x37]->numPlayers = a->numPlayers;
                                r = 1;
                                MS->inputEvents |= 4;
                                MenuSfx_Play(3);
                            } else {
                                MS->next = 0x36;
                                MS->backScreen = D_8009C7B8[MS->screen];
                                gMenuScreens[0x36]->parent = MS->screen;
                                gMenuScreens[0x36]->firstPlayer = a->firstPlayer;
                                gMenuScreens[0x36]->numPlayers = a->numPlayers;
                                r = 1;
                                MS->inputEvents |= 4;
                                MenuSfx_Play(3);
                            }
                        } else {
                            MS->next = D_8009C7B8[MS->screen];
                            MenuSfx_Play(3);
                            r = 1;
                            MS->inputEvents |= 4;
                        }
                    } else {
                        MenuSfx_Play(4);
                    }
                }
            }
        }
        for (i = c; i < d && r == 0; i++) {
            if (gPads[i].ent[PADK_LEFT].pressed != 0) {
                Menu_PrevItemSfx(b);
                r = 2;
                MS->inputEvents |= 0x40;
            } else if (gPads[i].ent[PADK_RIGHT].pressed != 0) {
                Menu_NextItemSfx(b);
                r = 2;
                MS->inputEvents |= 0x80;
            } else if (MS->inList == 0) {
                if (gPads[i].ent[PADK_CROSS].pressed > 0) {
                    SceneElem* e;

                    MS->inputEvents |= 1;
                    e = &a->items[a->sel];
                    r = 2;
                    switch (e->type) {
                    case 0xC:
                    case 0xD: {
                        u16 id = e->id;

                        if (D_8009CAF8[id] != -1) {
                            MS->next = D_8009CAF8[id];
                            MenuSfx_Play(2);
                            r = 1;
                        } else if (D_8009C9B0[id] != -1) {
                            a->sel = Scene_FindElem(a, D_8009C9B0[id]);
                            MenuSfx_Play(2);
                        } else {
                            switch (id) {
                            case 0x23:
                                RODATA_PAD(); // in the original TU 4 more zero bytes follow the jump table / у TU оригіналу після таблиці переходів ще 4 нульові байти
                                a->sel = Scene_FindElem(a, 0x25);
                                MenuSfx_Play(2);
                                r = 2;
                                break;
                            case 0x29:
                                a->sel = Scene_FindElem(a, 0x2B);
                                MenuSfx_Play(2);
                                r = 2;
                                break;
                            case 0x32:
                                a->sel = Scene_FindElem(a, 0x35);
                                MenuSfx_Play(2);
                                r = 2;
                                break;
                            case 0x25:
                                a->sel = Scene_FindElem(a, 0x22);
                                r = 2;
                                MenuSfx_Play(r);
                                break;
                            case 0x2B:
                                if (gPlayerRecs[0].bike >= 0x12 ? gPlayerRecs[1].bike >= 0x12
                                                               : gPlayerRecs[1].bike < 0x12) {
                                    a->sel = Scene_FindElem(a, 0x29);
                                    MenuSfx_Play(4);
                                } else {
                                    a->sel = Scene_FindElem(a, 0x28);
                                    MenuSfx_Play(2);
                                }
                                r = 2;
                                break;
                            case 0x35:
                                a->sel = Scene_FindElem(a, 0x31);
                                MenuSfx_Play(2);
                                r = 2;
                                break;
                            default:
                                MenuSfx_Play(4);
                                break;
                            }
                        }
                        break;
                    }
                    case 0x11: {
                        if (D_8009C8A8[*(u16*)((u8*)e + 0x64)] != -1) {
                            a->sel = Scene_FindElem(a, D_8009C8A8[*(u16*)((u8*)e + 0x64)]);
                            MenuSfx_Play(2);
                        } else {
                            MenuSfx_Play(4);
                        }
                        break;
                    }
                    default:
                        MenuSfx_Play(4);
                        break;
                    }
                } else if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
                    r = 2;
                    if (D_8009C7B8[MS->screen] != -1) {
                        MS->next = D_8009C7B8[MS->screen];
                        MenuSfx_Play(3);
                        r = 1;
                        MS->inputEvents |= 4;
                    } else {
                        MenuSfx_Play(4);
                    }
                } else if (gPads[i].ent[PADK_SQUARE].pressed > 0) {
                    r = 2;
                    if (!(a->flags & 0x100)) {
                        s8 k = *(u8*)&gMenuState.screen;

                        gSave.returnScreen = k;
                        gSave.savedItem = gMenuScreens[k]->sel;
                        MS->next = 0x2A;
                        MenuSfx_Play(2);
                        r = 1;
                        MS->inputEvents |= 8;
                    } else if (MS->inSubHandler == 0) {
                        MenuSfx_Play(4);
                    } else if (MS->musicOn != 0) {
                        MenuMusic_Play(MS->song);
                        MS->musicPlaying = 1;
                    }
                } else if (gPads[i].ent[PADK_CIRCLE].pressed > 0) {
                    r = 2;
                    if (!(a->flags & 0x200)) {
                        MenuSfx_Play(2);
                        MS->next = 0x35;
                        MS->inputEvents |= 2;
                        gMenuScreens[0x35]->parent = a->id;
                        gMenuScreens[0x35]->firstPlayer = a->firstPlayer;
                        gMenuScreens[0x35]->numPlayers = a->numPlayers;
                    } else {
                        MenuSfx_Play(4);
                    }
                }
            }
        }
    }
    return r;
}



s32 func_8006BE84(MenuScreen* p) {
    MenuDesc* P32* q = gMenuDescs;
    s32 r = func_8006BF18((s32)p, q[31], (s8)p->firstPlayer, (s8)p->firstPlayer + (s8)p->numPlayers);

    if (MS->inputEvents & 0x30) {
        MenuState* g = MS;
        s8* t;

        Menu_StoreSelection(q[31]);
        t = (s8*)&gSave + g->song;
        Menu_SelectById((MenuDesc*)q[32], t[0xC0]);
    }
    return r;
}

s32 func_8006BF18(s32 a, MenuDesc* b, s32 i, s32 n) {
    s32 r = 0;
    s32 j;

    if (b != NULL) {
        for (j = i; j < n && r == 0; j++) {
            if (gPads[j].ent[PADK_DOWN].pressed != 0) {
                Menu_NextItemSfx(b);
                r = 2;
                MS->inputEvents |= 0x20;
            } else if (gPads[j].ent[PADK_UP].pressed != 0) {
                Menu_PrevItemSfx(b);
                r = 2;
                MS->inputEvents |= 0x10;
            }
        }
    }
    return r;
}

s32 func_8006BFFC(s32 a) {
    s32 r = Menu_HandleListButtons((MenuScreen*)(u32)a, gCurMenu, 0, 1);

    if (r == 0) {
        r = 2;
    }
    return r;
}

s32 func_8006C034(s32 a) {
    s32 r = Menu_HandleListButtons((MenuScreen*)(u32)a, gCurMenu, 1, 2);

    if (r == 0) {
        r = 2;
    }
    return r;
}

s32 MemCard_MenuStep(u8* p);

// Menu item p: if p->unk2 is nonzero — func_8005F158, delay D_80088C48 = 0x78, screen state of gSaveFile (+8) and its
// copy in +0xA — 0x15, returns 2; otherwise, once the delay has passed, waits for MemCard_MenuStep and on result 1
// closes (func_8005F180)
// Пункт меню p: якщо p->unk2 ненульове — func_8005F158, затримка D_80088C48 = 0x78, стан екрана gSaveFile (+8) і копія
// в +0xA — 0x15, повертає 2; інакше, коли затримка минула, чекає MemCard_MenuStep і за результату 1 закриває
// (func_8005F180)
s32 func_8006C06C(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    *(volatile s32*)&D_8005ACAC = 0;
    r = 0;
    if (k != 0) {
        u8* s;

        r = 2;
        func_8005F158();
        D_80088C48 = 0x78;
        s = (u8*)gSaveFile;
        s[7] = 0;
        ((SaveFile*)s)->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (D_80088C48 == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            func_8005F180();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Same as func_8006C06C (a separate copy in the original)
// Те саме, що func_8006C06C (в оригіналі окрема копія)
s32 func_8006C124(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    *(volatile s32*)&D_8005ACAC = 0;
    r = 0;
    if (k != 0) {
        u8* s;

        r = 2;
        func_8005F158();
        D_80088C48 = 0x78;
        s = (u8*)gSaveFile;
        s[7] = 0;
        ((SaveFile*)s)->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (D_80088C48 == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            func_8005F180();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Same as func_8006C06C; differs only in code: gSaveFile is re-read each time
// Те саме, що func_8006C06C; відрізняється лише кодом: gSaveFile щоразу читається заново
s32 func_8006C1DC(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    *(volatile s32*)&D_8005ACAC = 0;
    r = 0;
    if (k != 0) {
        r = 2;
        func_8005F158();
        D_80088C48 = 0x78;
        gSaveFile->card[7] = 0;
        gSaveFile->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (D_80088C48 == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            func_8005F180();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Like func_8006C1DC, but first zeroes MS->cardFlag0 and cardFlag1
// Як func_8006C1DC, але спершу обнуляє MS->cardFlag0 і cardFlag1
s32 func_8006C290(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    *(volatile s32*)&D_8005ACAC = 0;
    r = 0;
    if (k != 0) {
        MenuState* g = MS;

        g->cardFlag0 = 0;
        g->cardFlag1 = 0;
        func_8005F158();
        r = 2;
        D_80088C48 = 0x78;
        gSaveFile->card[7] = 0;
        gSaveFile->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (D_80088C48 == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            func_8005F180();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Resets D_8005ACAC; if bit 1 is set in MS->flags — adds bit 4 and MS->skipFrames = 1, otherwise skipFrames = 0 and the
// first byte of gGameState = 3
// Скидає D_8005ACAC; якщо у MS->flags стоїть біт 1 — додає біт 4 і MS->skipFrames = 1, інакше skipFrames = 0 і перший
// байт gGameState = 3
s32 Menu_ExitToGame(void) {
    MenuState* g;
    u16 fl;

    *(volatile s32*)&D_8005ACAC = 0;
    g = &gMenuState;
    fl = *(volatile u16*)&g->flags;
    if (fl & 1) {
        g->flags = fl | 4;
        g->skipFrames = 1;
    } else {
        g->skipFrames = 0;
        gGameState->mode = 3;
    }
    return 0;
}

// The next (wrapping around) available item of menu m becomes current; mirror of Menu_SelectPrev
// Наступний (по колу) доступний пункт меню m стає поточним; дзеркало Menu_SelectPrev
void Menu_SelectNext(u8* m) {
    s32 i = *(s16*)(m + 4) + 1;

    if (*(s16*)(m + 4) == 0x7FFF) {
        *(s16*)(m + 4) = 0;
        i = 0;
    } else if (i >= *(s16*)(m + 8)) {
        i = 0;
    }
    while (i != *(s16*)(m + 4)) {
        u8* e = *(u8* P32*)(m + 0x10) + i * 0x78;

        if ((*(s16*)(e + 8) == 12 || *(s16*)(e + 8) == 13) || *(s16*)(e + 8) == 0x11) {
            u32 fl = *(u32*)e;

            if ((fl & 0x40000000) && (D_800D70E0[1] >> 4) != 8) {
                goto next;
            }
            if ((fl & 0x2000000) && D_800D7428[MS->player].unk4 != 1) {
                goto next;
            }
            if ((fl & 0x10000000) && gSave.unk1B == 0) {
                goto next;
            }
            if ((fl & 0x8000000) && gSave.mode != 4) {
                goto next;
            }
            if (!(fl & 0x4000000) || gSave.mode != 4) {
                break;
            }
        }
    next:
        i++;
        if (i >= *(s16*)(m + 8)) {
            i = 0;
        }
    }
    if (i == *(s16*)(m + 4)) {
        MenuSfx_Play(4);
    } else {
        MenuSfx_Play(0);
    }
    *(s16*)(m + 4) = i;
}

// The previous (wrapping around) available item of type 12, 13 or 0x11 of menu m (conditions as in
// MenuItem_FindFirstAvail) becomes current (m+4); value 0x7FFF is first reset to 0. Sound 0 if the item changed,
// otherwise 4
// Попередній (по колу) доступний пункт типу 12, 13 чи 0x11 меню m (умови як у MenuItem_FindFirstAvail) стає поточним
// (m+4); значення 0x7FFF спершу скидається в 0. Звук 0, якщо пункт змінився, інакше 4
void Menu_SelectPrev(u8* m) {
    s32 i;

    if (*(s16*)(m + 4) == 0x7FFF) {
        *(s16*)(m + 4) = 0;
    }
    i = *(s16*)(m + 4) - 1;
    if (i < 0) {
        i = *(s16*)(m + 8) - 1;
    }
    while (i != *(s16*)(m + 4)) {
        u8* e = *(u8* P32*)(m + 0x10) + i * 0x78;

        if ((*(s16*)(e + 8) == 12 || *(s16*)(e + 8) == 13) || *(s16*)(e + 8) == 0x11) {
            u32 fl = *(u32*)e;

            if ((fl & 0x40000000) && (D_800D70E0[1] >> 4) != 8) {
                goto next;
            }
            if ((fl & 0x2000000) && D_800D7428[MS->player].unk4 != 1) {
                goto next;
            }
            if ((fl & 0x10000000) && gSave.unk1B == 0) {
                goto next;
            }
            if ((fl & 0x8000000) && gSave.mode != 4) {
                goto next;
            }
            if (!(fl & 0x4000000) || gSave.mode != 4) {
                break;
            }
        }
    next:
        i--;
        if (i < 0) {
            i = *(s16*)(m + 8) - 1;
        }
    }
    if (i == *(s16*)(m + 4)) {
        MenuSfx_Play(4);
    } else {
        MenuSfx_Play(0);
    }
    *(s16*)(m + 4) = i;
}

// Searches the elements of scene s for an element of kind 12 or 13 with identifier id; index or -1
// Шукає серед елементів сцени s елемент виду 12 або 13 з ідентифікатором id; індекс або -1
s16 Scene_FindElem(MenuScreen* s, s16 id) {
    SceneElem* e;
    s32 i;

    for (i = 0; i < s->count; i++) {
        e = &s->items[i];
        if (e->type < 14) {
            if (e->type >= 12 && e->id == id) {
                return i;
            }
        }
    }
    return -1;
}

extern s8 D_800D80F0;
extern s32 D_80080D48[]; // next state of the memory card menu: 3 actions (0 — select, 1, 2 — back) per state / наступний стан меню карти: 3 дії (0 — вибір, 1, 2 — назад) на кожен стан
s32 SaveSlot_Restore(s16 k);
s32 func_8006D10C(void);
void func_8006CD48(void);
void SaveSlot_Store(s32 k);
void MemCard_ResetSlotData(void);

// Memory card menu (state gSaveFile->state): buttons of players p[0xE]..p[0xE]+p[0xF] select an action (transitions by
// D_80080D48) or scroll slot unkE (0–9) in state 0xF; then, by state, polls the card, reads or writes the save. Returns
// 1 when the menu must close, 2 if a button is pressed, otherwise 0
// Notes on the form: in branch 0x2E act is reused for MS (one variable, as in the original), otherwise s2/s3 swap. The
// card state bytes c = gSaveFile + 0x220 are one variable for both 0x2E branches: otherwise it lives in one block and
// local-alloc merges it with the gSaveFile load (lw s0 instead of lw v0)
// Меню карти пам'яті (стан gSaveFile->state): кнопки гравців p[0xE]..p[0xE]+p[0xF] вибирають дію (переходи за
// D_80080D48) або перегортають слот unkE (0–9) у стані 0xF; далі за станом опитує карту, читає чи пише збереження.
// Повертає 1, коли меню треба закрити, 2 — якщо натиснуто кнопку, інакше 0
// Примітки до форми: у гілці 0x2E змінну act повторно використано для MS (одна змінна, як в оригіналі), інакше s2/s3
// міняються місцями. Байти стану карти c = gSaveFile + 0x220 — одна змінна на обидві гілки 0x2E: інакше вона живе в
// одному блоці й local-alloc зливає її з завантаженням gSaveFile (lw s0 замість lw v0)
s32 MemCard_MenuStep(u8* p) {
    s32 r = 0;
    s32 act = -1;
    s32 sel = r;
    s32 i;
    s8* c; // card state bytes gSaveFile->cardState / байти стану карти gSaveFile->cardState

    for (i = (s8)p[0xE]; i < (s8)p[0xE] + (s8)p[0xF] && r == 0; i++) {
        if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
            act = 2;
            r = 2;
        } else if (gPads[i].ent[PADK_CIRCLE].pressed > 0) {
            act = 1;
            r = 2;
        } else if (gPads[i].ent[PADK_CROSS].pressed > 0) {
            act = 0;
            sel = 1;
            r = 2;
        } else if (gPads[i].ent[PADK_UP].pressed != 0) {
            r = 2;
            if (*(s16*)(p + 6) != 0x2C) {
                SaveFile* m = gSaveFile;

                if (m->state == 0xF) {
                    if (--m->slot < 0) {
                        m->slot = 9;
                    }
                    MenuSfx_Play(0);
                } else {
                    MenuSfx_Play(4);
                }
            }
        } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
            r = 2;
            if (*(s16*)(p + 6) != 0x2C) {
                SaveFile* m = gSaveFile;

                if (m->state == 0xF) {
                    if (++m->slot >= 10) {
                        m->slot = 0;
                    }
                    MenuSfx_Play(0);
                } else {
                    MenuSfx_Play(4);
                }
            }
        }
    }
    if (act != -1) {
        SaveFile* m = gSaveFile;
        s32 next = D_80080D48[m->state * 3 + act];

        if (next != 0) {
            sel = 0;
            m->state = next;
            if (act == 2) {
                MenuSfx_Play(3);
            } else {
                MenuSfx_Play(2);
            }
        } else {
            MenuSfx_Play(4);
        }
    }
    {
        SaveFile* m = gSaveFile;

        if (m->state != 0 && m->state != 0x15) {
            m->prevState = m->state;
        }
    }
    switch (gSaveFile->state) {
    case 0xE:
    case 0x1A:
        MS->next = 0x2A;
        r = 1;
        break;
    case 0xA:
        MemCard_StepFormat(10);
        return r;
    case 0x10:
        MemCard_StepFormat(0);
        return r;
    case 0xB:
        MemCard_StepOp(0x11);
        return r;
    case 0xD:
        if (*(s16*)(p + 6) == 0x2D) {
            SaveSlot_Store(gSaveFile->slot);
        } else {
            MemCard_ResetSlotData();
        }
        MemCard_StepOp(0x13);
        return r;
    case 0x11:
    case 0x13:
        MemCard_StepOp(0);
        return r;
    case 0x15:
        func_8006CD48();
    case 0:
    default:
        SaveMenu_PollCard();
        return r;
    case 8:
        D_800D80F0 = 0;
        MS->cardFlag0 = 1;
        break;
    case 0xF:
        *(volatile s32*)&D_80088C4C = 0; // the counter is incremented by the VSync handler / лічильник збільшує обробник VSync
        SaveMenu_PollCard();
        if (sel != 0) {
            s32 id = *(s16*)(p + 6);

            if (id == 0x2B) {
                if (gSaveFile->slots[gSaveFile->slot].used == 0) {
                    r = SaveSlot_Restore(gSaveFile->slot);
                    gSaveFile->state = 7;
                    MenuSfx_Play(2);
                    return r;
                } else {
                    MenuSfx_Play(4);
                    return r;
                }
            } else if (id == 0x2D) {
                SaveFile* m;

                MenuSfx_Play(2);
                m = gSaveFile;
                if (m->slots[m->slot].used != 0) {
                    m->state = 0xD;
                } else {
                    m->state = 3;
                }
            } else if (id == 0x2C) {
                if (gSaveFile->cardState[1] != 0) {
                    gSaveFile->state = 7;
                    r = func_8006D10C();
                } else {
                    gSaveFile->state = 0x19;
                }
            } else if (id == 0x2E) {
                // PORT: a pointer in the s32 variable act — this way GCC allocates registers as in the original
                // (with a separate MenuState* variable s2 and s3 swap); on a 64-bit platform —
                // a separate pointer variable.
                // PORT: покажчик у змінній s32 act — так GCC розподіляє регістри, як в оригіналі
                // (з окремою змінною MenuState* s2 і s3 міняються місцями); на 64-бітній платформі —
                // окрема змінна-покажчик.
                act = (s32)MS;

                if (((MenuState*)(u32)act)->cardFlag0 != 0) {
                    gSaveFile->state = 0xE;
                } else if (((MenuState*)(u32)act)->cardFlag1 == 1) {
                    gSaveFile->state = 0xE;
                } else {
                    c = gSaveFile->cardState;
                    MenuSfx_Play(2);
                    if (c[1] != 0) {
                        gSaveFile->state = 3;
                        ((MenuState*)(u32)act)->cardFlag1 = 1;
                    } else {
                        gSaveFile->state = 0xD;
                    }
                }
            }
        } else {
            s32 id = *(s16*)(p + 6);

            if (id == 0x2C) {
                if (gSaveFile->cardState[1] != 0) {
                    gSaveFile->state = 7;
                    r = func_8006D10C();
                } else {
                    gSaveFile->state = 0x19;
                }
            } else if (id == 0x2E) {
                MenuState* g = MS;

                if (g->cardFlag0 != 0) {
                    gSaveFile->state = 0xE;
                } else if (g->cardFlag1 == 1) {
                    gSaveFile->state = 0xE;
                } else {
                    c = gSaveFile->cardState;
                    if (c[1] != 0) {
                        gSaveFile->state = 3;
                        g->cardFlag1 = 1;
                    } else {
                        gSaveFile->state = 0xD;
                    }
                }
            }
        }
        break;
    case 7:
    case 0xC:
        break;
    }
    return r;
}

RODATA_PAD(); // in the original TU the jump table of func_8006CD48 is aligned to 8 / у TU оригіналу таблиця переходів func_8006CD48 вирівняна на 8

void func_8006CD48(void) {
    switch (gSaveFile->prevState) {
    case 0:
    case 4:
    case 5:
    case 6:
    case 20:
    case 21:
    case 22:
    case 23:
    case 25:
    default:
        gSaveFile->prevState = (u16)gSaveFile->state;
        break;
    case 1:
    case 2:
    case 3:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
    case 19:
    case 24:
    case 26:
        break;
    }
}

RODATA_PAD();

// Stores the current slot k in gSaveFile[0x220], zeroes the slot header and copies gPlayerRecs (0xD8 bytes) and gSave
// (0x100 bytes) into it
// Запам’ятовує поточний слот k у gSaveFile[0x220], обнуляє заголовок слота і копіює в нього gPlayerRecs (0xD8 байтів) і
// gSave (0x100 байтів)
void SaveSlot_Store(s32 k) {
    s32 off = (s16)k * 0x1E4;
    u8* e;

    gSaveFile->cardState[0] = k;
    e = (u8*)gSaveFile + (off + 0x854);
    *(s32*)((u8*)gSaveFile + off + 0x854) = 0;
    Mem_Copy8(e + 4, gPlayerRecs, 0xD8);
    Mem_Copy8(e + 0xDC, &gSave, 0x100);
}

// Marks gSaveFile[0x221] = 1 and copies 0x630 bytes from D_80053A88 to gSaveFile + 0x224
// Позначає gSaveFile[0x221] = 1 і копіює 0x630 байтів із D_80053A88 у gSaveFile + 0x224
void MemCard_ResetSlotData(void) {
    u8* p = (u8*)gSaveFile;

    p[0x221] = 1;
    Mem_Copy8(p + 0x224, D_80053A88, 0x630);
}

// Restores save slot k from gSaveFile (+0x854 + k * 0x1E4): gPlayerRecs (0xD8 bytes) and gSave (0x100 bytes), then sets
// the menu items from them (by game mode gSave.mode), songs, volume of seven channels and gGameState fields; if
// songOn[MS->song] is 0, sets MS->song to the first song with a zero songOn (and, when MS->musicOn is not 0, calls
// MenuMusic_Play). Returns 1
// Відновлює слот збереження k з gSaveFile (+0x854 + k * 0x1E4): gPlayerRecs (0xD8 байтів) і gSave (0x100 байтів),
// виставляє за ними пункти меню (за режимом гри gSave.mode), пісні, гучність семи каналів і поля gGameState; якщо
// songOn[MS->song] дорівнює 0, ставить у MS->song першу пісню з нульовим songOn (і, коли MS->musicOn не 0, викликає
// MenuMusic_Play). Повертає 1
s32 SaveSlot_Restore(s16 k) {
    u8* e = (u8*)gSaveFile + (k * 0x1E4 + 0x854);
    s32 i;
    PlayerRec* r;

    Mem_Copy8(gPlayerRecs, e + 4, 0xD8);
    Mem_Copy8(&gSave, e + 0xDC, 0x100);
    switch (gSave.mode) {
    case 4:
    case 16:
    case 17:
    case 24:
    case 32:
    default:
        Menu_SelectById(gMenuDescs[3], gSave.course);
        r = gPlayerRecs;
        if (r->gang == 0) {
            Menu_SelectById(gMenuDescs[4], r->bike);
        } else {
            Menu_SelectById(gMenuDescs[5], r->bike);
        }
        break;
    case 1:
        Menu_SelectById(gMenuDescs[14], gSave.fugitive);
        break;
    case 8:
        Menu_SelectById(gMenuDescs[22], gSave.course);
        Menu_SelectById(gMenuDescs[23], gPlayerRecs[0].bike);
        break;
    }
    Snd_SetMono(gSave.surround == 0);
    for (i = 0; i < 0x12; i++) {
        MusSong_SetInPlaylist(i, gSave.songOn[i]);
    }
    if (gSave.songOn[MS->song] == 0) {
        for (i = 0; i < 0x12; i++) {
            if (gSave.songOn[i] == 0) {
                MS->song = i;
                if (MS->musicOn != 0) {
                    MenuMusic_Play((u8)i);
                }
                break;
            }
        }
    }
    for (i = 0; i < 7; i++) {
        Snd_SetChannelVol(i, gSave.chanVol[i]);
    }
    gGameState->raceMode = gSave.mode;
    gGameState->numPlayers = gSave.numPlayers;
    gGameState->course = gSave.course;
    gGameState->rankTier = gGameState->difficulty = gSave.rank;
    gGameState->unk48[0] = gPlayerRecs[0].bike;
    gMenuScreens[gSave.returnScreen]->sel = gSave.savedItem;
    MS->next = gSave.returnScreen;
    return 1;
}

s32 func_8006D10C(void) {
    s32 v;
    s32 i;
    u8* s = (u8*)gSaveFile;

    Mem_Copy8(D_80053A88, s + 0x224, 0x630);
    v = 0x7FFFFFFF;
    for (i = 5; i >= 0; i--) {
        gPlayerRecs[i].unk0 = v;
    }
    D_800D80F4 = 1;
    return 2;
}

extern MenuItemFn P32 D_8009CF28[];
extern MenuItemFn P32 D_8009CF78[];
s32 func_8006D5B0(MenuScreen* p);
s32 func_8006D630(MenuScreen* p);
s32 MenuScreen_Video(MenuScreen* m);
s32 MenuItem_StepStream(MenuScreen* m);
s32 MenuScreen_DrawFixedOfs(MenuScreen* p);
void func_8006E3BC(u16* a, u8* b);
s32 MenuItem_PickStream(u16* m, u8* e);
s32 MenuScreen_DrawSlide(u8* m);
s32 LoadScreen_Step(MenuScreen* m);
s32 MenuItem_StreamTick(u8* a, u8* p);
s32 MenuItem_DrawDynImage(u16* m, u8* e);
s32 MenuItem_DrawText(u16* m, u8* e);
s32 MenuItem_DrawSlider(u16* m, u8* e);
s32 MenuItem_DrawVolume(MenuScreen* m, u8* e);
s32 MenuItem_DrawImage(u16* a, u8* b);
s32 MenuItem_DrawLabel(u16* a, u8* b);
void MenuItem_DrawRect(s32 a, u8* b);
void MenuItem_DrawFrame(s32 a, u8* b);
s32 MenuItem_DrawButton(u16* p, u8* e);
s32 MenuItem_DrawSelector(u16* p, u8* e);
s32 func_8006F9A4(s32 a, u8* p);
s32 func_8006FA38(s32 a, u8* p);
void MenuItem_DrawSprite(u8* a, u8* b);

// Fills the menu handler tables: for 59 screens D_8009D0C0 (default func_8006D5B0) and D_8009CFD0 (default
// func_8006D630) with special ones for screens 0–2, 6, 11, 12, 15, 16, 19, 20, 22, 25, 39, 51, 53–55, 57, 58; for 20
// item types — D_8009CF28 (when m->unk2 == 0) and D_8009CF78 (otherwise; see MenuItems_Dispatch)
// Заповнює таблиці обробників меню: для 59 екранів D_8009D0C0 (типово func_8006D5B0) і D_8009CFD0 (типово
// func_8006D630) з особливими для екранів 0–2, 6, 11, 12, 15, 16, 19, 20, 22, 25, 39, 51, 53–55, 57, 58; для 20 типів
// пунктів — D_8009CF28 (коли m->unk2 == 0) і D_8009CF78 (інакше; див. MenuItems_Dispatch)
void Menu_InitHandlers(void) {
    s32 i;

    for (i = 0; i < 59; i++) {
        D_8009D0C0[i] = func_8006D5B0;
        D_8009CFD0[i] = func_8006D630;
    }
    D_8009D0C0[6] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[6] = MenuItem_StepStream;
    D_8009D0C0[0] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[0] = MenuItem_StepStream;
    D_8009D0C0[1] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[1] = MenuItem_StepStream;
    D_8009D0C0[2] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[2] = MenuItem_StepStream;
    D_8009D0C0[12] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[12] = MenuItem_StepStream;
    D_8009D0C0[16] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[16] = MenuItem_StepStream;
    D_8009D0C0[20] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[20] = MenuItem_StepStream;
    D_8009D0C0[22] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[22] = MenuItem_StepStream;
    D_8009D0C0[11] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[11] = MenuItem_StepStream;
    D_8009D0C0[15] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[15] = MenuItem_StepStream;
    D_8009D0C0[19] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[19] = MenuItem_StepStream;
    D_8009D0C0[58] = (MenuScreenFn)MenuScreen_Video;
    D_8009CFD0[58] = MenuItem_StepStream;
    D_8009D0C0[57] = LoadScreen_Step;
    D_8009CFD0[57] = LoadScreen_Step;
    D_8009D0C0[51] = (MenuScreenFn)MenuScreen_DrawSlide;
    D_8009CFD0[51] = MenuScreen_DrawFixedOfs;
    D_8009D0C0[25] = (MenuScreenFn)MenuScreen_DrawSlide;
    D_8009CFD0[25] = MenuScreen_DrawFixedOfs;
    D_8009D0C0[39] = (MenuScreenFn)MenuScreen_DrawSlide;
    D_8009CFD0[39] = MenuScreen_DrawFixedOfs;
    D_8009D0C0[53] = (MenuScreenFn)MenuScreen_DrawSlide;
    D_8009CFD0[53] = MenuScreen_DrawFixedOfs;
    D_8009D0C0[54] = (MenuScreenFn)MenuScreen_DrawSlide;
    D_8009CFD0[54] = MenuScreen_DrawFixedOfs;
    D_8009D0C0[55] = (MenuScreenFn)MenuScreen_DrawSlide;
    D_8009CFD0[55] = MenuScreen_DrawFixedOfs;
    for (i = 0; i < 20; i++) {
        D_8009CF78[i] = NULL;
        D_8009CF28[i] = NULL;
    }
    D_8009CF78[1] = (MenuItemFn)func_8006E3BC;
    D_8009CF28[1] = (MenuItemFn)MenuItem_StreamTick;
    D_8009CF78[2] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF28[2] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF78[3] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF28[3] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF78[5] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF28[5] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF78[4] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF28[4] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF78[6] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF28[6] = (MenuItemFn)MenuItem_PickStream;
    D_8009CF78[7] = (MenuItemFn)MenuItem_DrawImage;
    D_8009CF28[7] = (MenuItemFn)MenuItem_DrawImage;
    D_8009CF78[8] = (MenuItemFn)MenuItem_DrawDynImage;
    D_8009CF28[8] = (MenuItemFn)MenuItem_DrawDynImage;
    D_8009CF78[9] = (MenuItemFn)MenuItem_DrawLabel;
    D_8009CF28[9] = (MenuItemFn)MenuItem_DrawLabel;
    D_8009CF78[10] = (MenuItemFn)MenuItem_DrawRect;
    D_8009CF28[10] = (MenuItemFn)MenuItem_DrawRect;
    D_8009CF78[11] = (MenuItemFn)MenuItem_DrawFrame;
    D_8009CF28[11] = (MenuItemFn)MenuItem_DrawFrame;
    D_8009CF78[12] = (MenuItemFn)MenuItem_DrawButton;
    D_8009CF28[12] = (MenuItemFn)MenuItem_DrawButton;
    D_8009CF78[13] = (MenuItemFn)MenuItem_DrawSelector;
    D_8009CF28[13] = (MenuItemFn)MenuItem_DrawSelector;
    D_8009CF78[14] = (MenuItemFn)func_8006F9A4;
    D_8009CF28[14] = (MenuItemFn)func_8006F9A4;
    D_8009CF78[15] = (MenuItemFn)func_8006FA38;
    D_8009CF28[15] = (MenuItemFn)func_8006FA38;
    D_8009CF78[16] = (MenuItemFn)MenuItem_DrawText;
    D_8009CF28[16] = (MenuItemFn)MenuItem_DrawText;
    D_8009CF78[17] = (MenuItemFn)MenuItem_DrawSlider;
    D_8009CF28[17] = (MenuItemFn)MenuItem_DrawSlider;
    D_8009CF78[18] = (MenuItemFn)MenuItem_DrawVolume;
    D_8009CF28[18] = (MenuItemFn)MenuItem_DrawVolume;
    D_8009CF78[19] = MenuItem_DrawSprite;
    D_8009CF28[19] = MenuItem_DrawSprite;
}

// For each available item of menu m (conditions as in MenuItem_FindPrev; with bit 31 — only when gMenuState +0 and +8
// are equal) calls the handler for the item type from table D_8009CF28 (m->unk2 == 0) or D_8009CF78, passing m and the
// item
// Для кожного доступного пункту меню m (умови як у MenuItem_FindPrev; з бітом 31 — лише коли gMenuState +0 і +8 рівні)
// викликає обробник за типом пункту з таблиці D_8009CF28 (m->unk2 == 0) чи D_8009CF78, передаючи m і пункт
void MenuItems_Dispatch(u8* m) {
    void (* P32* tbl)(u8*, u8*);
    s32 i;

    if (*(s16*)(m + 2) == 0) {
        tbl = D_8009CF28;
    } else {
        tbl = D_8009CF78;
    }
    if (*(u8* P32*)(m + 0x10) != NULL) {
        for (i = 0; i < *(s16*)(m + 8); i++) {
            u8* e = *(u8* P32*)(m + 0x10) + i * 0x78;
            void (*fn)(u8*, u8*) = tbl[*(s16*)(e + 8)];

            if (fn != NULL) {
                s32 fl = *(s32*)(e + 4);

                if (!(((fl & 0x3F00) >> 8) & (u32)(1 << gSave.rank))) {
                    continue;
                }
                if ((fl & 0x2000000) && D_800D7428[MS->player].unk4 != 1) {
                    continue;
                }
                if ((fl & 0x8000000) && gSave.mode != 4) {
                    continue;
                }
                if ((fl & 0x4000000) && gSave.mode == 4) {
                    continue;
                }
                if ((fl & 0x10000000) && gSave.unk1B == 0) {
                    continue;
                }
                if (fl < 0 && MS->screen != MS->iter) {
                    continue;
                }
                fn(m, e);
            }
        }
    }
}

s32 func_8006D5B0(MenuScreen* p) {
    if (p->flags & 2) {
        MS->otLayer = p->otLayer[0];
        MenuItems_Dispatch(p);
        p->timer = 0;
    } else if (p->timer == 0x7FFE) {
        p->timer = 1;
        MS->otLayer = p->otLayer[1];
        MenuItems_Dispatch(p);
    } else {
        p->timer = 0;
    }
    return 0;
}

s32 func_8006D630(MenuScreen* p) {
    MS->otLayer = p->otLayer[0];
    MenuItems_Dispatch(p);
    return 1;
}

void SetDrawOffset(u32* p, u16* ofs);

// Adds primitive p to ordering table ot (like addPrim from libgpu)
// Додає примітив p у таблицю впорядкування ot (як addPrim з libgpu)
#define ADD_PRIM(ot, p) (((PTag*)(p))->addr = ((PTag*)(ot))->addr, ((PTag*)(ot))->addr = (u32)(p))

// Draws item p with a draw offset (0xE6, 0x6F): into layers p->otLayer[0] of both tables D_8009CFC8/D_8009CCE4 puts the
// offset of the current buffer, calls func_8006D630, and into the layers 8 further — the offset increased by
// MS->scrollX/scrollY
// Малює пункт p зі зсувом малювання (0xE6, 0x6F): у шари p->otLayer[0] обох таблиць D_8009CFC8/D_8009CCE4 ставить зсув
// поточного буфера, викликає func_8006D630, а в шари на 8 далі — зсув, збільшений на MS->scrollX/scrollY
s32 MenuScreen_DrawFixedOfs(MenuScreen* p) {
    u32* ot;
    u32* ot2;
    u32* prim;
    u16 ofs[2];
    s32 r;
    MenuState* g = MS;

    g->scrollX = 0xE6;
    g->scrollY = 0x6F;
    ot = (u32*)(D_8009CFC8 + (s8)p->otLayer[0] * 4);
    ot2 = (u32*)(D_8009CCE4 + (s8)p->otLayer[0] * 4);
    if (gDisp->primNext + 0x30 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x30);
    }
    prim = (u32*)gDisp->primNext;
    gDisp->primNext += 0x30;
    ofs[0] = gDisp->buf[gDisp->drawIdx].draw.ofs[0];
    ofs[1] = gDisp->buf[gDisp->drawIdx].draw.ofs[1];
    SetDrawOffset(prim, ofs);
    ADD_PRIM(ot, prim);
    prim += 3;
    SetDrawOffset(prim, ofs);
    ADD_PRIM(ot2, prim);
    prim += 3;
    r = func_8006D630(p);
    ofs[0] += g->scrollX;
    ofs[1] += g->scrollY;
    ot = (u32*)(D_8009CFC8 + ((s8)p->otLayer[0] * 4 + 0x20));
    ot2 = (u32*)(D_8009CCE4 + ((s8)p->otLayer[0] * 4 + 0x20));
    SetDrawOffset(prim, ofs);
    ADD_PRIM(ot, prim);
    prim += 3;
    SetDrawOffset(prim, ofs);
    ADD_PRIM(ot2, prim);
    return r;
}

// Menu screen with a sliding draw offset: timer *(u16*)(m + 2) grows from 1 (while m+0 has bit 2) or decreases from
// 0xF; offset x = 0x200 - timer * 282 / 16, y = 0x6F. Layer — m->otLayer[0] or [1]. Sets the offset of the current
// buffer, draws the items (MenuItems_Dispatch) while the timer is not 0 or bit 2 is set, and the shifted offset into
// the layer 8 further; timer >= 0x10 resets to 0
// Екран меню зі зсувом малювання, що виїжджає: таймер *(u16*)(m + 2) росте з 1 (поки m+0 має біт 2) або спадає з 0xF;
// зсув x = 0x200 - таймер * 282 / 16, y = 0x6F. Шар — m->otLayer[0] чи [1]. Ставить зсув поточного буфера, малює пункти
// (MenuItems_Dispatch), поки таймер не 0 або біт 2 стоїть, і зсув зі зміщенням у шар на 8 далі; таймер >= 0x10 скидає в
// 0
s32 MenuScreen_DrawSlide(u8* m) {
    s32 r = 1;
    u32* ot;
    u32* prim;
    u16 ofs[2];

    if (*(u16*)m & 2) {
        if (*(s16*)(m + 2) == 0x7FFF) {
            *(u16*)(m + 2) = r;
        } else {
            (*(u16*)(m + 2))++;
        }
    } else if (*(s16*)(m + 2) == 0x7FFE) {
        *(u16*)(m + 2) = 0xF;
    } else {
        (*(u16*)(m + 2))--;
    }
    {
        MenuState* g = MS;

        g->scrollX = *(s16*)(m + 2) * -282 / 16 + 0x200;
        g->scrollY = 0x6F;
        if (*(u16*)m & 2) {
            g->otLayer = m[0xC];
        } else {
            g->otLayer = m[0xD];
        }
    }
    ot = (u32*)(D_8009CFC8 + MS->otLayer * 4);
    if (gDisp->primNext + 0x18 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x18);
    }
    prim = (u32*)gDisp->primNext;
    gDisp->primNext += 0x18;
    ofs[0] = gDisp->buf[gDisp->drawIdx].draw.ofs[0];
    ofs[1] = gDisp->buf[gDisp->drawIdx].draw.ofs[1];
    SetDrawOffset(prim, ofs);
    ADD_PRIM(ot, prim);
    prim += 3;
    if ((*(u16*)m & 2) || *(s16*)(m + 2) != 0) {
        MenuItems_Dispatch(m);
    }
    {
        MenuState* g = MS;

        ofs[0] += g->scrollX;
        ofs[1] += g->scrollY;
        ot = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 0x20));
    }
    SetDrawOffset(prim, ofs);
    ADD_PRIM(ot, prim);
    if (*(s16*)(m + 2) >= 0x10) {
        *(u16*)(m + 2) = 0;
    }
    return r;
}

// Handler of a screen with video: at timer 0x7FFF opens the stream (like Stream_Open, 320×224 screen in 24-bit mode),
// otherwise decrements the timer and calls MenuItem_StepStream; a screen taken off display stops the stream and sets
// MS->skipFrames = 1.
// Note: s (stream parameters, e + 0x10) and MS in the stop branch are one variable, as in the original: this way s has
// more references than e and gets s0 (with a separate variable for MS, s and e swap registers).
// Обробник екрана з відео: за таймером 0x7FFF відкриває потік (як Stream_Open, екран 320×224 у 24-бітному режимі),
// інакше зменшує таймер і викликає MenuItem_StepStream; знятий з показу екран зупиняє потік і ставить MS->skipFrames =
// 1.
// Примітка: s (параметри потоку, e + 0x10) і MS у гілці зупинки — одна змінна, як в оригіналі: так s має більше
// звертань, ніж e, і дістає s0 (з окремою змінною для MS s і e міняються регістрами).
extern char D_8005BF84[];
extern char* P32 D_8008973C[];

s32 MenuScreen_Video(MenuScreen* m) {
    u8* e = (u8*)m->items;
    u8* s;
    MenuState* g;
    s32 fd;
    char path[0x80];

    if (e == NULL) {
        return 0;
    }
    s = e + 0x10;
    if (m->flags & 2) {
        if (m->timer == 0x7FFF) {
            if (Cd_WaitIdle(0) != 0) {
                return 0;
            }
            g = &gMenuState;
            if (g->flags & 1) {
                return 0;
            }
            sprintf(path, D_8005BF84, (char*)D_8008973C[*(s32*)s]);
            fd = File_OpenOnDevice(path, 0);
            g->strmFd = fd;
            if (fd >= 0) {
                Frame_ClearVram();
                Disp_SetupBuffers(0, 8, 0x140, 0xE0);
                Disp_SetBgColor(1, 0, 0, 0);
                Frame_ClearFlip();
                Frame_WaitFlip();
                gDisp->buf[0].disp.isrgb24 = 1;
                gDisp->buf[1].disp.isrgb24 = 1;
                *(s32*)(s + 0x10) = 0;
                g->strmAudio = *(u16*)(s + 8);
                // strmFd is re-read from memory (volatile), although it was just written from fd — as in the original
                // strmFd перечитується з пам'яті (volatile), хоча щойно записаний із fd — як в оригіналі
                if (Strm_Start(*(volatile s32*)&g->strmFd, *(s32*)(s + 4), g->strmAudio,
                               *(s16*)(s + 0xC), *(s16*)(s + 0xE), 0x800, 0x40, 0x400, *(u16*)(s + 0xA)) == 0) {
                    Strm_StopPlayback(g->strmAudio);
                    File_CloseFd(g->strmFd);
                    g->strmFd = -1;
                    g->flags &= ~1;
                    Frame_ClearVram();
                    Disp_SetupBuffers(0, 0, 0x200, 0xF0);
                    Disp_SetBgColor(1, 0, 0, 0);
                    Frame_ClearFlip();
                    Frame_WaitFlip();
                    gDisp->buf[0].disp.isrgb24 = 0;
                    gDisp->buf[1].disp.isrgb24 = 0;
                } else {
                    (*(s32*)(s + 0x10))++;
                    g->flags |= 1;
                }
            }
            MS->skipFrames = 2;
            m->timer = 3;
        } else {
            m->timer -= 1;
            MenuItem_StepStream((u8*)m);
            return 0;
        }
    } else {
        s = (u8*)MS;
        if (((MenuState*)s)->flags & 1) {
            Strm_StopPlayback(((MenuState*)s)->strmAudio);
            File_CloseFd(((MenuState*)s)->strmFd);
            ((MenuState*)s)->strmFd = -1;
            ((MenuState*)s)->flags &= ~1;
            Frame_ClearVram();
            Disp_SetupBuffers(0, 0, 0x200, 0xF0);
            Disp_SetBgColor(1, 0, 0, 0);
            Frame_ClearFlip();
            Frame_WaitFlip();
            gDisp->buf[0].disp.isrgb24 = 0;
            gDisp->buf[1].disp.isrgb24 = 0;
        }
        m->timer = 0;
        ((MenuState*)s)->skipFrames = 1;
    }
    return 0;
}

// Step of item m with stream playback (bit 1 in MS->flags): with bit 4 — stop (Strm_StopPlayback, closing file 0xB4,
// clearing the screen) and 0; otherwise Strm_ParseBlocks for the item parameters, and when it returns 0 — the same
// stop, clearing bit 1 and MS->skipFrames = 1, result 0. The item frame counter (+0x10) increments. Without a stream —
// 1
// Крок пункту m з відтворенням потоку (біт 1 у MS->flags): з бітом 4 — зупинка (Strm_StopPlayback, закриття файлу 0xB4,
// очищення екрана) і 0; інакше Strm_ParseBlocks для параметрів пункту, а коли вона дає 0 — та сама зупинка, зняття біта
// 1 і MS->skipFrames = 1, результат 0. Лічильник кадрів пункту (+0x10) зростає. Без потоку — 1
s32 MenuItem_StepStream(MenuScreen* m) {
    MenuState* g = MS;
    s32 r = 1;
    u8* s;

    if (!(g->flags & 1)) {
        return 1;
    }
    if (((u8*)m->items) == NULL) {
        return 1;
    }
    s = ((u8*)m->items) + 0x10;
    if (g->flags & 4) {
        g->flags &= ~7;
        Strm_StopPlayback(g->strmAudio);
        File_CloseFd(g->strmFd);
        g->strmFd = -1;
        Frame_ClearVram();
        Disp_SetupBuffers(0, 0, 0x200, 0xF0);
        Disp_SetBgColor(1, 0, 0, 0);
        Frame_ClearFlip();
        Frame_WaitFlip();
        gDisp->buf[0].disp.isrgb24 = 0;
        gDisp->buf[1].disp.isrgb24 = 0;
        return 0;
    }
    if (Strm_ParseBlocks(*(s16*)(s + 0xC), *(s16*)(s + 0xE), g->strmAudio, *(s32*)(s + 4), *(s32*)(s + 0x10)) == 0) {
        Strm_StopPlayback(g->strmAudio);
        File_CloseFd(g->strmFd);
        g->strmFd = -1;
        g->flags &= ~1;
        Frame_ClearVram();
        Disp_SetupBuffers(0, 0, 0x200, 0xF0);
        Disp_SetBgColor(1, 0, 0, 0);
        Frame_ClearFlip();
        Frame_WaitFlip();
        gDisp->buf[0].disp.isrgb24 = 0;
        gDisp->buf[1].disp.isrgb24 = 0;
        g->skipFrames = 1;
        r = 0;
    }
    (*(s32*)(s + 0x10))++;
    return r;
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005BF84);

extern char D_8005248C[];

// Frame table entry of the splash screen file: size and offset in the file
// Запис таблиці кадрів файлу заставки: розмір і зсув у файлі
typedef struct {
    s32 size;
    s32 ofs;
} TcmFrame;

// Loading splash screen handler (when MS->skipFrames == 0): reads an MDEC frame from ssload.tcm (mode 0x10; number —
// gSave.course, from 0x26 minus 0x13) or fsload.tcm (gSave.demoCourse after a game, otherwise .course) using the file's
// frame table (up to 100 entries), clears the screen and shows the frame via queue D_8009C2F8 (kind 3). 0 — read error
// Обробник екрана заставки завантаження (за MS->skipFrames == 0): читає кадр MDEC із ssload.tcm (режим 0x10; номер —
// gSave.course, від 0x26 мінус 0x13) або fsload.tcm (gSave.demoCourse після гри, інакше .course) за таблицею кадрів
// файлу (до 100 записів), очищає екран і показує кадр через чергу D_8009C2F8 (вид 3). 0 — помилка читання
s32 LoadScreen_Step(MenuScreen* m) {
    static const char fmt[] = "%s%s";
    static const char ssName[] = "ssload.tcm";
    static const char fsName[] = "fsload.tcm";
    static const char errMsg[] = "Invalid frame in mdec loading file, frame wanted(%ld), num frames(%ld)\n";
    s32 ok = 1;
    u8* buf = NULL;
    Rect16 r;
    char path[0x80];
    TcmFrame tbl[100];
    s32 n;
    s32 frame;
    s8 k;
    s32 fd;
    SaveData* t;
    u32* p;
    Rect16* clip;

    if (MS->skipFrames != 0) {
        return ok;
    }
    func_80078EF4();
    t = &gSave;
    if (gSave.mode & 0x10) {
        sprintf(path, fmt, D_8005248C, ssName);
        k = t->course;
        if (k < 0x26) {
            frame = k;
        } else {
            frame = k - 0x13;
        }
    } else {
        sprintf(path, fmt, D_8005248C, fsName);
        if (D_8005B220 != 0) {
            frame = t->demoCourse;
        } else {
            frame = t->course;
        }
    }
    frame--;
    fd = File_OpenOnDevice(path, gFileDevice);
    if (fd < 0) {
        ok = 0;
    }
    if (ok) {
        if (File_ReadUnaligned(fd, (u8*)&n, 4, 0) != 4) {
            File_CloseFd(fd);
            ok = 0;
        } else if (n > 100 || n < frame || frame < 0) {
            printf(errMsg, frame, n);
            ok = 0;
            File_CloseFd(fd);
        }
    }
    if (ok) {
        if (File_ReadUnaligned(fd, (u8*)tbl, n * 8, 0) != n * 8) {
            File_CloseFd(fd);
            ok = 0;
        }
    }
    if (ok) {
        TcmFrame* e = &tbl[frame];

        File_SeekFd(fd, e->ofs, 0);
        buf = Mem_Alloc(e->size, 1);
        if (buf == NULL) {
            File_CloseFd(fd);
            ok = 0;
        } else {
            if (File_ReadUnaligned(fd, buf, e->size, 0) != e->size) {
                ok = 0;
            }
            File_CloseFd(fd);
        }
    }
    DrawSync(0);
    VSync(0);
    Frame_ClearVram();
    Disp_SetupBuffers(0, 0, 0x180, 0xF0);
    Frame_ClearFlip();
    Frame_WaitFlip();
    clip = &gDisp->buf[gDisp->dispIdx].draw.clip;
    r.x = clip->x;
    r.y = clip->y;
    r.w = 0x180;
    r.h = 0xF0;
    if (gDisp->primNext + 0xC >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0xC);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext += 0xC;
    SetDrawArea(p, &r);
    DrawPrim(p);
    if (ok) {
        if (D_8009C2F0 < 6) {
            D_8009C2F8[D_8009C2F0].id = (s32)buf;
            D_8009C2F8[D_8009C2F0].kind = 3;
            D_8009C2F8[D_8009C2F0].active = 1;
            D_8009C2F8[D_8009C2F0].frame = 0;
            D_8009C2F8[D_8009C2F0].x = 0;
            D_8009C2F8[D_8009C2F0].y = 0;
            D_8009C2F0++;
        }
        if (D_8009C2F0 != 0) {
            Movie_DecodeQueue(D_8009C2F8, D_8009C2F0);
        }
        D_8009C2F0 = 0;
        DrawSync(0);
        VSync(0);
#ifdef PC_PORT
        {
            // The map goes into the shown buffer and the PS1 shows it from VRAM at once; the PC window changes only
            // with a new frame, and a frame stored by the port's next flip would cover the other buffer.
            // Where the decoder put it (the game may have flipped while waiting for it). The loading bar shows
            // this buffer until the race (gPortLoadScreenY, views.c)
            // Карта йде в показаний буфер, і PS1 одразу показує її з VRAM; вікно на ПК змінюється лише з новим
            // кадром, а кадр, який збереже наступний обмін буферів порту, закрив би інший буфер. Беремо буфер, куди
            // її поклав декодер (гра могла обміняти буфери, поки чекала на нього). Смуга завантаження показує цей
            // буфер до гонки (gPortLoadScreenY, views.c)
            gPortLoadScreenY = MOVIE->rc[MOVIE->idx].y;
            PsyX_ShowScreen16(0, gPortLoadScreenY, 0x180, 0xF0);
        }
#endif
    }
    if (buf != NULL) {
        Mem_Free(buf);
    }
    return ok;
}

void func_8006E3BC(u16* a, u8* b) {
    u8* q = b + 0x10;

    if (*a & 2) {
        Stream_Open(q);
    } else {
        MenuMovie_Stop(q);
    }
}

// Menu stream playback step (entry p + 0x10): with flag 4 — stops the movie, without 1 — opens the stream or marks 2;
// otherwise parses blocks (Strm_ParseBlocks), on failure clears 1 and sets 2. r is the result in all branches (match
// 2026-10-30)
// The body is an inlined copy of MenuStream_Step(p + 0x10); a is unused — menu item handler signature (slot 1 of
// D_8009CF28)
// Крок відтворення потоку меню (запис p + 0x10): з прапорцем 4 — зупинка ролика, без 1 — відкриття потоку або позначка
// 2; інакше розбір блоків (Strm_ParseBlocks), за невдачі знімає 1 і ставить 2. r — результат у всіх гілках (збіг
// 2026-10-30)
// Тіло — вбудована копія MenuStream_Step(p + 0x10); a не використано — підпис обробника пункту меню (слот 1 D_8009CF28)
s32 MenuItem_StreamTick(u8* a, u8* p) {
    MenuState* m = &gMenuState;
    s32 r = 1;
    u8* e = p + 0x10;
    u16 fl = m->flags;

    if (fl & 4) {
        r = MenuMovie_Stop(e);
        return r;
    }
    if (!(fl & 1)) {
        if (fl & 2) {
            r = Stream_Open(e);
            return r;
        }
        m->flags = fl | 2;
        return 0;
    }
    if (Strm_ParseBlocks(*(s16*)(e + 0xC), *(s16*)(e + 0xE), m->strmAudio, *(s32*)(e + 4), *(s32*)(e + 0x10)) == 0) {
        r = 0;
        m->flags = (m->flags & ~1) | 2;
    }
    *(s32*)(e + 0x10) += 1;
    return r;
}

s32 func_80072100(u8* p);
s32 MenuItem_PlayStream(u16* m, u8* p);

// Selects the stream identifier for element e from descriptor m and passes it to MenuItem_PlayStream (with no selection
// returns 1).
// Type 2 — own entry e+0x10; 3 — 0x14 or 0xB by func_80072100; 4 and 6 — the MenuItem_FindResType4 entry with the
// coordinates of e; 5 (and 6 without an entry, when func_80072100 is not 4–7) — 0x13 or a number by game mode gSave
// Вибирає ідентифікатор потоку для елемента e за описом m і передає його MenuItem_PlayStream (без вибору — повертає 1).
// Тип 2 — власний запис e+0x10; 3 — 0x14 або 0xB за func_80072100; 4 і 6 — запис MenuItem_FindResType4 з координатами
// e; 5 (і 6 без запису, коли func_80072100 не 4–7) — 0x13 або номер за режимом гри gSave
s32 MenuItem_PickStream(u16* m, u8* e) {
    u8* s = e + 0x10;
    s32 k;
    s32 r = 1;
    u8* p = NULL;

    switch (*(s16*)(e + 8)) {
    case 2:
        RODATA_PAD(); // in the original TU the second jump table is aligned to 8 / у TU оригіналу друга таблиця переходів вирівняна на 8
        p = s;
        break;
    case 3:
        p = s;
        if (func_80072100(*(u8* P32*)((u8*)m + 0x10) + *(s16*)((u8*)m + 4) * 0x78) == 3) {
            *(s32*)p = 0x14;
        } else {
            *(s32*)p = 0xB;
        }
        break;
    case 4:
        p = MenuItem_FindResType4();
        if (p == NULL) {
            break;
        }
        goto copy;
    case 6:
        p = MenuItem_FindResType4();
        if (p != NULL) {
        copy:
            *(u16*)(p + 0xC) = *(u16*)(s + 0xC);
            *(u16*)(p + 0xE) = *(u16*)(s + 0xE);
            break;
        }
        k = func_80072100(*(u8* P32*)((u8*)m + 0x10) + *(s16*)((u8*)m + 4) * 0x78);
        if (k == 6 || k == 4 || k == 5 || k == 7) {
            break;
        }
    case 5:
        p = s;
        if (func_80072100(*(u8* P32*)((u8*)m + 0x10) + *(s16*)((u8*)m + 4) * 0x78) == 2) {
            *(s32*)p = 0x13;
            break;
        }
        switch (gSave.mode) {
        case 32:
            *(s32*)p = 0xC;
            break;
        case 4:
            *(s32*)p = 0xE;
            break;
        case 16:
            *(s32*)p = 0xF;
            break;
        case 1:
        case 17:
            *(s32*)p = 0xD;
            break;
        case 8:
        case 24:
            *(s32*)p = 0x11;
            break;
        default:
            p = NULL;
            break;
        }
        break;
    }
    if (p != NULL) {
        r = MenuItem_PlayStream(m, p);
    }
    return r;
}

// Handles element p by descriptor m: without bit 1 in m[0] or when D_8005ACAC < 0x97 returns the result of
// MenuMovie_Stop, otherwise calls MenuStream_Step (bit 0 in the menu flags) or Stream_Open, if m[3] matches the menu
// screen, and returns 1 (also 1 if p == NULL)
// Обробка елемента p за описом m: без біта 1 у m[0] чи коли D_8005ACAC < 0x97 повертає результат MenuMovie_Stop, інакше
// викликає MenuStream_Step (біт 0 у прапорцях меню) або Stream_Open, якщо m[3] збігається з екраном меню, і повертає 1
// (так само 1, якщо p == NULL)
s32 MenuItem_PlayStream(u16* m, u8* p) {
    s32 r = 1;

    if (p != NULL) {
        if ((m[0] & 2) && D_8005ACAC >= 0x97) {
            if (MS->flags & 1) {
                MenuStream_Step(p);
            } else if ((s16)m[3] == MS->screen) {
                Stream_Open(p);
            }
        } else {
            r = MenuMovie_Stop(p);
        }
    }
    return r;
}

// Item b: with bit 0x20 in +0xA and without bit 1 in *a — 1; otherwise, if font fs[2] is loaded, draws the item text
// with it (data from b + 0x1C) via Font_DrawStrId and returns Img_DrawToOt for rectangle b + 0x10
// Пункт b: з бітом 0x20 у +0xA і без біта 1 у *a — 1; інакше, якщо шрифт fs[2] завантажено, малює ним текст пункту
// (дані з b + 0x1C) через Font_DrawStrId і повертає Img_DrawToOt для прямокутника b + 0x10
s32 MenuItem_DrawLabel(u16* a, u8* b) {
    u8* s;
    FontSlot* tbl;
    s32* fs;
    u8* t;

    if ((*(u16*)(b + 0xA) & 0x20) && !(*a & 2)) {
        return 1;
    }
    s = b + 0x10;
    tbl = gFonts;
    fs = gMenuFontSlots;
    t = b + 0x1C;
    if (tbl[fs[2]].unk0 != 0) {
        Font_DrawStrId(fs[2], *(u16*)t, (Rect16*)(t + 4), (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(t + 0xC), *(u16*)(t + 2));
    }
    return Img_DrawToOt(a, (ImgDesc*)s, D_8009CFC8 + (MS->otLayer * 4 + 0x14));
}

s32 MenuItem_DrawImage(u16* a, u8* b) {
    if ((*(u16*)(b + 0xA) & 0x20) && !(*a & 2)) {
        return 1;
    }
    return Img_DrawToOt(a, (ImgDesc*)(b + 0x10), D_8009CFC8 + (MS->otLayer * 4 + 0x1C));
}

extern s32 D_8009C680;
s32 func_80075BD0(u16* p, s32 b, u16* pos);

// Animated menu sprite: image id from table D_80088E0C / D_8009DDE0, frames of width w and height h go along the
// texture rows (`frames` of them; the frame changes every delay + 1 screen frames)
// Анімований спрайт меню: картинка id з таблиці D_80088E0C / D_8009DDE0, кадри шириною w і висотою h ідуть по рядках
// текстури (усього їх frames; кадр змінюється кожні delay + 1 кадрів екрана)
typedef struct {
    /* 0x00 */ ImgDesc img;
    /* 0x0C */ u8 frames;
    /* 0x0D */ u8 w;
    /* 0x0E */ u8 h;
    /* 0x0F */ u8 delay;
    /* 0x10 */ u8 frame;
    /* 0x11 */ u8 tick;
    /* 0x12 */ u8 u;
    /* 0x13 */ u8 v;
    /* 0x14 */ u8 flags; // 0x80 — animation finished, 0x40 — restart, 0x20 — pause, 0x10 — reset / 0x80 — анімацію завершено, 0x40 — почати знову, 0x20 — пауза, 0x10 — скинути
} AnimSpr;

#define ITEM(m) (*(u8* P32*)((u8*)(m) + 0x10) + *(s16*)((u8*)(m) + 4) * 0x78)

// Image button of item e (type s+4 = 0x30–0x35): with bit 0x20 in +0xA and without bit 1 in m[0] — 1. 0x30 — the
// MenuItem_FindRes entry with the coordinates of e (menu state 0x94, 0xA8, 0x17 is preserved around
// Menu_SelectForItem); 0x31 — «GLYT» or an image by game mode (for 32 — by gSave.rank); 0x32 — func_80075BD0; 0x33 —
// «GLNC»/«GLRR»; 0x34, 0x35 — identifier from MS->line / D_8009C680 (0x12C — none). Passes the descriptor {identifier,
// color 0x808080, position} to Img_DrawToOt and returns its result
// Кнопка-картинка пункту e (тип s+4 = 0x30–0x35): з бітом 0x20 у +0xA і без біта 1 у m[0] — 1. 0x30 — запис
// MenuItem_FindRes з координатами e (стан меню 0x94, 0xA8, 0x17 зберігається навколо Menu_SelectForItem); 0x31 — «GLYT»
// або картинка за режимом гри (для 32 — за gSave.rank); 0x32 — func_80075BD0; 0x33 — «GLNC»/«GLRR»; 0x34, 0x35 —
// ідентифікатор із MS->line / D_8009C680 (0x12C — немає). Опис {ідентифікатор, колір 0x808080, позиція} передає
// Img_DrawToOt і повертає її результат
s32 MenuItem_DrawDynImage(u16* m, u8* e) {
    ImgDesc desc;
    s32 r = 1;
    ImgDesc* d = NULL;
    u8* s;
    s32 k;

    if ((*(u16*)(e + 0xA) & 0x20) && !(m[0] & 2)) {
        return r;
    }
    s = e + 0x10;
    switch (*(u16*)(s + 4)) {
    case 0x34:
        k = MS->line;
        if (k == 0x12C) {
            break;
        }
        d = &desc;
        d->x = *(u16*)s;
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        d->id = k;
        break;
    case 0x35:
        k = D_8009C680;
        if (k == 0x12C) {
            break;
        }
        d = &desc;
        d->x = *(u16*)s;
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        d->id = k;
        break;
    case 0x30: {
        MenuState* g = MS;
        MenuDesc* a = g->menus[0];
        MenuItem* b = g->menuItem;
        u8 c = g->itemCount;

        Menu_SelectForItem(m, ITEM(m));
        d = (ImgDesc*)MenuItem_FindRes(*(u16*)(s + 4));
        if (d != NULL) {
            d->x = *(u16*)s;
            d->y = *(u16*)(s + 2);
        }
        g->menus[0] = a;
        g->menuItem = b;
        g->itemCount = c;
        break;
    }
    case 0x33:
        d = &desc;
        if (func_80072100(ITEM(m)) == 3) {
            d->id = 0x474C4E43;
        } else {
            d->id = 0x474C5252;
        }
        d->x = *(u16*)s;
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        break;
    case 0x32:
        r = func_80075BD0(m, (s32)e, (u16*)s);
        break;
    case 0x31:
        if ((*(u16*)(s + 6) & 0x1000) && !(SCR_CUR(m).flags & 0x100)) {
            return r;
        }
        d = &desc;
        d->x = *(u16*)s;
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        if (func_80072100(ITEM(m)) == 2) {
            d->id = 0x474C5954;
            break;
        }
        switch (gSave.mode) {
        case 32:
            switch (gSave.rank) {
            case 0:
            case 2:
            case 4:
            default:
                d->id = 0x474C424A;
                break;
            case 1:
                d->id = 0x504C5447;
                break;
            case 3:
                d->id = 0x504C5444;
                break;
            case 5:
                d->id = 0x504C424A;
                break;
            }
            break;
        case 4:
            d->id = 0x474C5454;
            break;
        case 16:
            d->id = 0x474C4848;
            break;
        case 1:
        case 17:
            d->id = 0x474C4F35;
            break;
        case 8:
        case 24:
            d->id = 0x474C4353;
            break;
        default:
            d = NULL;
            break;
        }
        break;
    default:
        d = NULL;
        break;
    }
    if (d != NULL) {
        r = Img_DrawToOt(m, d, D_8009CFC8 + (MS->otLayer * 4 + 0x18));
    }
    return r;
}

#undef ITEM

s32 Prim_AddFrameF4(s32 a, u8* b, u32* ot);

// Frame around rectangle b + 0x10 in ordering table layer MS->otLayer
// Рамка навколо прямокутника b + 0x10 у шар таблиці впорядкування MS->otLayer
void MenuItem_DrawFrame(s32 a, u8* b) {
    Prim_AddFrameF4(a, b + 0x10, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 0x14)));
}

// Frame between the outer (b) and inner (b + 0x10) rectangles: four F4 strips,
// and if bit 0 in b + 0x20 is clear, also a fill of the inner one
// Рамка між зовнішнім (b) і внутрішнім (b + 0x10) прямокутниками: чотири смуги F4,
// а якщо біт 0 у b + 0x20 скинуто, ще й заливка внутрішнього
s32 Prim_AddFrameF4(s32 a, u8* b, u32* ot) {
    LineRect r;
    u8* s;

    r.f2 = *(u16*)(b + 2);
    r.f4 = *(s32*)(b + 4);
    r.f8 = *(u16*)(b + 8);
    r.fC = *(u16*)(b + 0xC);
    r.fA = *(u16*)(b + 0xA);
    s = b + 0x10;
    r.fE = *(u16*)(s + 0xA);
    Prim_AddRectF4((u8*)&r, ot);
    r.fA = *(u16*)(s + 0xE);
    r.fE = *(u16*)(b + 0xE);
    Prim_AddRectF4((u8*)&r, ot);
    r.fA = *(u16*)(s + 0xA);
    r.fE = *(u16*)(s + 0xE);
    r.f8 = *(u16*)(b + 8);
    r.fC = *(u16*)(s + 8);
    Prim_AddRectF4((u8*)&r, ot);
    r.f8 = *(u16*)(s + 0xC);
    r.fC = *(u16*)(b + 0xC);
    Prim_AddRectF4((u8*)&r, ot);
    if (!(*(u16*)(b + 0x20) & 1)) {
        Prim_AddRectF4(s, ot);
    }
    return 1;
}

// Filled rectangle b + 0x10 in ordering table layer MS->otLayer
// Зафарбований прямокутник b + 0x10 у шар таблиці впорядкування MS->otLayer
void MenuItem_DrawRect(s32 a, u8* b) {
    Prim_AddRectF4(b + 0x10, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 0x14)));
}

// LineRect rectangle as POLY_F4 (bit 0 in +2 — semi-transparency) at the head of ot
// Прямокутник LineRect як POLY_F4 (біт 0 у +2 — напівпрозорість) на початок ot
s32 Prim_AddRectF4(u8* r, u32* ot) {
    s32 semi = (*(u16*)(r + 2) & 1) << 1;
    u32* p;

    if (gDisp->primNext + 0x18 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x18);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext = (u8*)p + 0x18;
    p[0] = *ot | 0x5000000;
    p[1] = ((semi | 0x28) << 24) | *(u32*)(r + 4);
    p[2] = *(s16*)(r + 8) | (*(s16*)(r + 0xA) << 16);
    p[3] = *(s16*)(r + 0xC) | (*(s16*)(r + 0xA) << 16);
    p[4] = *(s16*)(r + 8) | (*(s16*)(r + 0xE) << 16);
    p[5] = *(s16*)(r + 0xC) | (*(s16*)(r + 0xE) << 16);
    *ot = (u32)p;
    return 1;
}

s32 MenuItem_DrawButton(u16* p, u8* e);
s32 MenuSprite_Draw(AnimSpr* s, u32* ot, s32 f);

// Item e of menu p: with flag 0x20 in e+0xA, when bit 2 in p->unk0 is clear, immediately 1. Otherwise
// MenuItem_DrawButton; if it returned non-0, and e is the current item and MS->itemCount (number of items) >= 2, also
// MenuSprite_Draw for rectangles e+0x34 and e+0x4C into layer MS->otLayer: for MS->inputEvents == 0x40 — with modes 1
// and 0, for 0x80 — 0 and (if the first succeeded) 1, otherwise — 3 and 3, and for item MS->prevItem — 0 and 0. Returns
// the result (for several calls — their results combined with &)
// Пункт e меню p: з прапорцем 0x20 у e+0xA, коли біт 2 у p->unk0 знято, одразу 1. Інакше MenuItem_DrawButton; якщо вона
// дала не 0, а e — поточний пункт і MS->itemCount (кількість пунктів) >= 2, ще й MenuSprite_Draw для прямокутників
// e+0x34 і e+0x4C у шар MS->otLayer: за MS->inputEvents == 0x40 — з режимами 1 і 0, за 0x80 — 0 і (якщо перший
// успішний) 1, інакше — 3 і 3, а для пункту MS->prevItem — 0 і 0. Повертає результат (для кількох викликів — їхні
// результати, об'єднані через &)
s32 MenuItem_DrawSelector(u16* p, u8* e) {
    s32 r;
    u32* ot;
    u8* q;

    if ((*(u16*)(e + 0xA) & 0x20) && !(*p & 2)) {
        return 1;
    }
    r = MenuItem_DrawButton(p, e);
    if (r != 0) {
        MenuState* g = &gMenuState;

        ot = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 0xC));
        if (*(u8* P32*)((u8*)p + 0x10) + (s16)p[2] * 0x78 == e && (s8)g->itemCount >= 2) {
            if (g->inputEvents == 0x40) {
                r = MenuSprite_Draw((AnimSpr*)(e + 0x34), ot, 1);
                r &= MenuSprite_Draw((AnimSpr*)(e + 0x4C), ot, 0);
            } else if (g->inputEvents == 0x80) {
                r = MenuSprite_Draw((AnimSpr*)(e + 0x34), ot, 0);
                if (r != 0) {
                    r = MenuSprite_Draw((AnimSpr*)(e + 0x4C), ot, 1);
                }
            } else {
                q = g->prevItem;
                if (q != e) {
                    r = MenuSprite_Draw((AnimSpr*)(e + 0x34), ot, 3);
                    r &= MenuSprite_Draw((AnimSpr*)(e + 0x4C), ot, 3);
                } else {
                    r = MenuSprite_Draw((AnimSpr*)(q + 0x34), ot, 0);
                    r &= MenuSprite_Draw((AnimSpr*)(q + 0x4C), ot, 0);
                }
            }
        }
    }
    return r;
}

typedef struct {
    /* 0x0 */ s32 lo;
    /* 0x4 */ s32 hi;
    /* 0x8 */ s16 x;
    /* 0xA */ s16 padA;
} BarRange;

extern BarRange D_80088CD0[3];
extern s32 D_80088CF4[][3];
extern s8 D_800D8203;

// Three volume bars of item e (selection 4 — first player D_800D81DF, 5 — second): a frame and two fills per bar,
// values MS->bars smoothly approach D_80088CF4[sel]. Returns 1.
// Bars go through MS->bars[i] (re-reading gMenuState in the loop), not through variable g: with g loop.c hoists
// constants 0x3000000/0x62000000 out of the loop. Divisor d is a separate block variable; txt is declared before sel
// (order of stack slots); the first comparison is `tgt > bars` (otherwise a v1/a0 swap)
// Три шкали гучності пункту e (вибір 4 — перший гравець D_800D81DF, 5 — другий): рамка й дві заливки на шкалу, значення
// MS->bars плавно наближаються до D_80088CF4[sel]. Повертає 1.
// Смуги — через MS->bars[i] (повторне читання gMenuState у циклі), а не через змінну g: з g loop.c виносить сталі
// 0x3000000/0x62000000 з циклу. Дільник d — окрема змінна блоку; txt оголошено перед sel (порядок слотів на стеку);
// перше порівняння — `tgt > bars` (інакше обмін v1/a0)
s32 MenuItem_DrawVolume(MenuScreen* m, u8* e) {
    u8* b = e + 0x10;
    s32 k;
    u32* txt;
    s32 sel;
    MenuState* g;
    u32* ot;
    u32* p;
    u32* q;
    s32 i;
    s16 y;
    u16 w;

    k = func_80072100((u8*)&m->items[m->sel]);
    if (k == 4) {
        sel = D_800D81DF;
    } else if (k == 5) {
        sel = D_800D8203;
    } else {
        return 1;
    }
    if (gFonts[gMenuFontSlots[0]].unk0 == 0) {
        return 1;
    }
    g = &gMenuState;
    gFonts[gMenuFontSlots[0]].clut = 0;
    y = *(s16*)b;
    txt = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4));
    ot = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 0x14));
    if (gDisp->primNext + 0x60 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x60);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext = (u8*)p + 0x60;
    if (gDisp->primNext + 0x60 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x60);
    }
    q = (u32*)gDisp->primNext;
    gDisp->primNext = (u8*)q + 0x60;
    for (i = 0; i < 3; i++) {
        Font_DrawStrIdAt(gMenuFontSlots[0], D_80088CD0[i].x, *(s16*)(b + 2), y, txt, *(s32*)(b + 8));
        q[0] = *ot | 0x7000000;
        q[1] = 0x4C010101;
        q[2] = *(s16*)(b + 4) | (y << 16);
        q[3] = (*(s16*)(b + 4) + 0x78) | (y << 16);
        q[4] = (*(s16*)(b + 4) + 0x78) | ((y + 8) << 16);
        q[5] = *(s16*)(b + 4) | ((y + 8) << 16);
        q[6] = *(s16*)(b + 4) | (y << 16);
        q[7] = 0x55555555;
        *ot = (u32)q;
        q += 8;
        if (D_80088CF4[sel][i] > MS->bars[i]) {
            if (MS->bars[i] < D_80088CD0[i].lo) {
                MS->bars[i] = D_80088CD0[i].lo;
            }
            MS->bars[i]++;
        } else if (D_80088CF4[sel][i] < MS->bars[i]) {
            if (D_80088CD0[i].hi < MS->bars[i]) {
                MS->bars[i] = D_80088CD0[i].hi;
            }
            MS->bars[i]--;
        }
        {
            s32 d = D_80088CD0[i].hi - D_80088CD0[i].lo;
            w = MS->bars[i] - D_80088CD0[i].lo;
            w = w * 0x78 / d;
        }
        p[0] = *ot | 0x3000000;
        p[1] = *(u32*)(b + 0x10) | 0x62000000;
        ((s16*)p)[4] = *(s16*)(b + 4);
        ((s16*)p)[5] = y;
        ((s16*)p)[6] = w;
        ((s16*)p)[7] = 8;
        *ot = (u32)p;
        p += 4;
        p[0] = *ot | 0x3000000;
        p[1] = *(u32*)(b + 0xC) | 0x62000000;
        ((s16*)p)[4] = *(s16*)(b + 4) + w;
        ((s16*)p)[5] = y;
        ((s16*)p)[6] = 0x78 - w;
        ((s16*)p)[7] = 8;
        *ot = (u32)p;
        p += 4;
        y += *(s16*)(b + 6);
    }
    return 1;
}

// Slider data (s = e + 0x10 in MenuItem_DrawSlider)
// Дані повзунка (s = e + 0x10 у MenuItem_DrawSlider)
typedef struct {
    /* 0x00 */ u8 pad0[0x57];
    /* 0x57 */ u8 flags; // bit 0 — selection frame first (MenuItem_DrawSelector) / біт 0 — спершу рамка вибору (MenuItem_DrawSelector)
    /* 0x58 */ Rect16 rect; // bar / смуга
    /* 0x60 */ s32 restColor; // color of the unfilled part / колір незаповненої частини
    /* 0x64 */ s32 fillColor; // color of the filled part / колір заповненої частини
} SliderView;

// Menu item slider: a bar frame and two fills (fraction from the Menu_ProfileEntry value), first MenuItem_DrawSelector
// by bit 0 in +0x67. The frame and fills use separate pointers q and b, the buffer advances with `primNext += 0x20`
// (this determines which registers ot and gDisp get)
// Повзунок пункту меню: смуга-рамка й дві заливки (частка зі значення Menu_ProfileEntry), спершу MenuItem_DrawSelector
// за бітом 0 у +0x67. Рамка й заливки — окремі покажчики q і b, буфер просувається `primNext += 0x20` (від цього
// залежить, які регістри дістануть ot і gDisp)
s32 MenuItem_DrawSlider(u16* m, u8* e) {
    SliderView* s = (SliderView*)(e + 0x10);
    s32 r = 1;
    u32* ot;
    s32* v;
    u16 w;
    u32* q;
    u32* b;

    if (s->flags & r) {
        r = MenuItem_DrawSelector(m, e);
    }
    ot = (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 0x14));
    v = (s32*)Menu_ProfileEntry((u8*)s);
    if (v != NULL) {
        w = v[3] - v[0];
        w = (u16)w * s->rect.w / (v[1] - v[0]);
    } else {
        w = 0;
    }
    if (gDisp->primNext + 0x20 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x20);
    }
    q = (u32*)gDisp->primNext;
    gDisp->primNext += 0x20;
    q[0] = *ot | 0x7000000;
    q[1] = 0x4C010101;
    q[2] = s->rect.x | (s->rect.y << 16);
    q[3] = (s->rect.x + s->rect.w) | (s->rect.y << 16);
    q[4] = (s->rect.x + s->rect.w) | ((s->rect.y + s->rect.h) << 16);
    q[5] = s->rect.x | ((s->rect.y + s->rect.h) << 16);
    q[6] = s->rect.x | (s->rect.y << 16);
    q[7] = 0x55555555;
    *ot = (u32)q;
    if (gDisp->primNext + 0x20 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x20);
    }
    b = (u32*)gDisp->primNext;
    gDisp->primNext += 0x20;
    b[0] = *ot | 0x3000000;
    b[1] = s->fillColor | 0x62000000;
    ((s16*)b)[4] = s->rect.x;
    ((s16*)b)[5] = s->rect.y;
    ((s16*)b)[6] = w;
    ((s16*)b)[7] = s->rect.h;
    *ot = (u32)b;
    b += 4;
    b[0] = *ot | 0x3000000;
    b[1] = s->restColor | 0x62000000;
    ((s16*)b)[4] = s->rect.x + w;
    ((s16*)b)[5] = s->rect.y;
    ((s16*)b)[6] = s->rect.w - w;
    ((s16*)b)[7] = s->rect.h;
    *ot = (u32)b;
    return r;
}

// Button e of menu p: with flag 0x20 in e+0xA, when bit 2 in p->unk0 is clear, immediately 1. Otherwise picks the look:
// current item — «BTNH» and string +0xC, available (types 12, 13, 0x11 with the same conditions as in
// MenuItem_FindFirstAvail) — «BTNN» and string +8, unavailable — «BTNN» and string +0x10 (identifier only if +0x28 is
// not 0). Prints the label with font gMenuFontSlots[0] and the button with Img_DrawToOt
// Кнопка e меню p: з прапорцем 0x20 у e+0xA, коли біт 2 у p->unk0 знято, одразу 1. Інакше вибирає вигляд: поточний
// пункт — «BTNH» і рядок +0xC, доступний (типи 12, 13, 0x11 з тими самими умовами, що у MenuItem_FindFirstAvail) —
// «BTNN» і рядок +8, недоступний — «BTNN» і рядок +0x10 (ідентифікатор лише якщо +0x28 не 0). Виводить підпис шрифтом
// gMenuFontSlots[0] і кнопку Img_DrawToOt
s32 MenuItem_DrawButton(u16* p, u8* e) {
    u8* s = e + 0x10;
    s32 f;

    if ((*(u16*)(e + 0xA) & 0x20) && !(*p & 2)) {
        return 1;
    }
    if (*(u8* P32*)((u8*)p + 0x10) + (s16)p[2] * 0x78 == e) {
        f = *(s32*)(s + 0xC);
        *(s32*)(s + 0x18) = *(s32*)(s + 0x18) ? 0x484E5442 : 0;
    } else if ((*(s16*)(e + 8) != 12 && *(s16*)(e + 8) != 13 && *(s16*)(e + 8) != 0x11)
               || ((*(u32*)e & 0x40000000) && (D_800D70E0[1] >> 4) != 8)
               || ((*(u32*)e & 0x2000000) && D_800D7428[MS->player].unk4 != 1)
               || ((*(u32*)e & 0x10000000) && gSave.unk1B == 0)
               || ((*(u32*)e & 0x8000000) && gSave.mode != 4)
               || ((*(u32*)e & 0x4000000) && gSave.mode == 4)) {
        f = *(s32*)(s + 0x10);
        *(s32*)(s + 0x18) = *(s32*)(s + 0x18) ? 0x4E4E5442 : 0;
    } else {
        f = *(s32*)(s + 8);
        *(s32*)(s + 0x18) = *(s32*)(s + 0x18) ? 0x4E4E5442 : 0;
    }
    if (gFonts[gMenuFontSlots[0]].unk0 != 0) {
        u32* ot = (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 8));

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrIdAt(gMenuFontSlots[0], *(s32*)(s + 4), *(s16*)(s + 0x14), *(s16*)(s + 0x16), ot, f);
    }
    return Img_DrawToOt(p, (ImgDesc*)(s + 0x18), D_8009CFC8 + (MS->otLayer * 4 + 0x10));
}

s32 func_8006F9A4(s32 a, u8* p) {
    FontSlot* tbl = gFonts;
    s32* fs;
    FontSlot* e;
    u8* s;

    fs = gMenuFontSlots;
    e = &tbl[fs[2]];
    s = p + 0x10;
    if (e->unk0 != 0) {
        ((u8*)e)[3] = 0;
        Font_DrawStrIdAt(fs[2], *(u16*)(p + 0x10), *(s16*)(s + 4), *(s16*)(s + 6), (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 8));
    }
    return 1;
}

s32 func_8006FA38(s32 a, u8* p) {
    FontSlot* tbl = gFonts;
    s32* fs;
    FontSlot* e;
    u8* s;

    fs = gMenuFontSlots;
    e = &tbl[fs[2]];
    s = p + 0x10;
    if (e->unk0 != 0) {
        ((u8*)e)[3] = 0;
        Font_DrawStrId(fs[2], *(u16*)s, (Rect16*)(s + 4), (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 2));
    }
    return 1;
}

// Credits item data (parameter p in Credits_Draw)
// Дані пункту титрів (параметр p у Credits_Draw)
typedef struct {
    /* 0x00 */ Rect16 rect; // scroll window / вікно прокручування
    /* 0x08 */ u8 pad8[2];
    /* 0x0A */ u16 flags; // for Font_DrawStrId / для Font_DrawStrId
    /* 0x0C */ s32 color;
    /* 0x10 */ u8 pad10[4];
    /* 0x14 */ s8 step; // line height / висота рядка
    /* 0x15 */ s8 delay; // frames between shifts / кадрів між зсувами
    /* 0x16 */ s8 speed; // shift per step / зсув за раз
    /* 0x17 */ s8 tick; // frame counter / лічильник кадрів
} CreditsItem;

#ifdef NON_MATCHING
// MenuItem_DrawText (ovl_f): 205 differences, but all due to one register: in the original m moves to a2 (and fs to a0)
// and there is a move a0,a2 before each call; here m stays in a0. Without variable fs m goes to a2, but then the
// gMenuFontSlots[0] base differs
// 2026-12-13 (wave 4): per the global-alloc dump m (27 references) goes first and takes a0 by copy preference; for fs
// to get a0, as in the original, m would have to go later. Without fs, without tbl, `||` in one condition — 205 (45
// aligned)
// Checked against asm 2026-12-14: the logic matches (jump table case 1–56 checked against the handlers).
// MenuItem_DrawText (ovl_f): 205 розбіжностей, але все через один регістр: в оригіналі m переходить у a2 (а fs — в a0)
// і перед кожним викликом є move a0,a2; тут m лишається в a0. Без змінної fs m іде в a2, але тоді база
// gMenuFontSlots[0] інша
// 2026-12-13 (хвиля 4): за дампом global-alloc m (27 звертань) іде першим і бере a0 за перевагою копії; щоб fs дістав
// a0, як в оригіналі, m мав би йти пізніше. Без fs, без tbl, `||` в одній умові — 205 (вирівняних 45)
// Звірено з asm 2026-12-14: логіка збігається (таблиця переходів case 1–56 звірена з обробниками).
s32 MenuItem_DrawRank(u8* m, u8* p);
s32 MenuItem_DrawRankWide(u8* m, u8* p);
s32 MenuItem_DrawQualify(u8* m, u8* p);
s32 MenuItem_DrawCourse(u8* m, u8* p);
s32 MenuItem_DrawBike(u8* m, u8* p, s32 c);
s32 MenuItem_DrawMonkey(u8* m, u8* p, s32 c);
s32 Controls_Draw(u16* a, u8* b);
s32 func_8007219C(u8* p, u8* q);
s32 MenuItem_DrawPlayers(u8* m, u8* p);
s32 MenuItem_DrawFugitive(u8* m, u8* p);
s32 MenuItem_DrawTime(u8* m, u8* p);
s32 MenuItem_DrawQuota(u8* m, u8* p);
s32 MenuItem_DrawGang(u8* m, u8* p);
s32 MenuItem_DrawAlias(u8* m, u8* p);
s32 Results_DrawBonus(u8* m, u8* p);
s32 Results_DrawCombatStats(u8* m, u8* p);
s32 Career_DrawRank(u8* m, u8* p);
s32 Profile_Draw(u16* a, u8* b);
s32 func_800758D4(s32 a, u8* b);
s32 Jukebox_Draw(u16* m, u8* e);
s32 MemCard_DrawMessage(u8* a, u8* b, u32 k);
s32 SaveSlot_Draw(u8* p, s32 type);
s32 Credits_Draw(u16* m, CreditsItem* p);
s32 Records_Draw(u8* m, u8* p);
s32 NameEntry_DrawKeys(u8* m, u8* e);
s32 func_80075AFC(s32 a, u8* b);

// Text item e: with bit 0x20 in +0xA and without bit 1 in m[0] — 1; likewise if fonts fs[2] and fs[1] are not loaded.
// With bit 0x2000 in +0xA kind s+8 (1–56) selects a line handler (rank, players, time etc.; 26 — string MS->msg),
// otherwise prints string Menu_LabelForId(s+8) with font gMenuFontSlots[0]. Always returns 1
// Текстовий пункт e: з бітом 0x20 у +0xA і без біта 1 у m[0] — 1; так само, якщо шрифти fs[2] і fs[1] не завантажено. З
// бітом 0x2000 у +0xA вид s+8 (1–56) вибирає обробник рядка (звання, гравці, час тощо; 26 — рядок MS->msg), інакше
// виводить рядок Menu_LabelForId(s+8) шрифтом gMenuFontSlots[0]. Завжди повертає 1
s32 MenuItem_DrawText(u16* m, u8* e) {
    u8* s;
    FontSlot* tbl;
    s32* fs;

    if ((*(u16*)(e + 0xA) & 0x20) && !(m[0] & 2)) {
        return 1;
    }
    fs = gMenuFontSlots;
    tbl = gFonts;
    if (tbl[fs[2]].unk0 == 0) {
        return 1;
    }
    if (tbl[fs[1]].unk0 == 0) {
        return 1;
    }
    s = e + 0x10;
    if (*(u16*)(e + 0xA) & 0x2000) {
        switch (*(u16*)(s + 8)) {
        case 45:
            MemCard_DrawMessage(m, s, gSaveFile->state);
            return 1;
        case 46:
            SaveSlot_Draw(s, gSaveFile->state);
            return 1;
        case 47:
            Credits_Draw(m, (CreditsItem*)(e + 0x10));
            return 1;
        case 1:
            MenuItem_DrawRank((u8*)m, e);
            return 1;
        case 2:
            MenuItem_DrawRankWide((u8*)m, e);
            return 1;
        case 3:
            MenuItem_DrawQualify((u8*)m, e);
            return 1;
        case 4:
            MenuItem_DrawCourse((u8*)m, e);
            return 1;
        case 5:
        case 6:
        case 7:
            MenuItem_DrawBike((u8*)m, e, *(u16*)(s + 8));
            return 1;
        case 8:
        case 9:
            MenuItem_DrawMonkey((u8*)m, e, *(u16*)(s + 8));
            return 1;
        case 15:
            func_8007219C((u8*)m, e);
            return 1;
        case 16:
            MenuItem_DrawPlayers((u8*)m, e);
            return 1;
        case 17:
            MenuItem_DrawFugitive((u8*)m, e);
            return 1;
        case 18:
            MenuItem_DrawTime((u8*)m, e);
            return 1;
        case 19:
            MenuItem_DrawQuota((u8*)m, e);
            return 1;
        case 20:
            MenuItem_DrawGang((u8*)m, e);
            return 1;
        case 21:
            MenuItem_DrawAlias((u8*)m, e);
            return 1;
        case 26: {
            MenuState* g = MS;

            if (g->msg != 0) {
                gFonts[gMenuFontSlots[0]].clut = 0;
                Font_DrawStrId(gMenuFontSlots[0], g->msg, (Rect16*)s, (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4)),
                              *(s32*)(s + 0xC), *(u16*)(s + 0xA));
            }
            break;
        }
        case 27:
            Results_DrawBonus((u8*)m, e);
            return 1;
        case 28:
            Results_DrawCombatStats((u8*)m, e);
            return 1;
        case 29:
            Career_DrawRank((u8*)m, e);
            return 1;
        case 30:
            Profile_Draw((u8*)m, e);
            return 1;
        case 31:
            func_800758D4((s32)m, e);
            return 1;
        case 10:
            Controls_Draw(m, e);
            return 1;
        case 54:
            Records_Draw((u8*)m, e);
            return 1;
        case 55:
            NameEntry_DrawKeys((u8*)m, e);
            return 1;
        case 56:
            func_80075AFC((s32)m, e);
            return 1;
        case 40:
            Jukebox_Draw((u8*)m, e);
            return 1;
        }
    } else {
        s16* t = Menu_LabelForId(*(u16*)(s + 8));

        if (t != NULL) {
            tbl[gMenuFontSlots[0]].clut = 0;
            Font_DrawStrId(gMenuFontSlots[0], t[0], (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(t + 2),
                          ((s8*)t)[2]);
        }
    }
    return 1;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", MenuItem_DrawText);
#endif

s32 MenuMovie_Stop(u8* q) {
    MenuState* p = MS;

    if (p->flags & 1) {
        Strm_StopPlayback(p->strmAudio);
        File_CloseFd(p->strmFd);
        p->strmFd = -1;
        p->flags &= 0xFFF8;
    }
    return 1;
}

void func_8006FED4(void) {
    MenuMovie_Stop(NULL);
}

extern char D_8005BF84[];
extern char* P32 D_8008973C[];

// Opens stream file p (name from D_8008973C by p->unk0) and starts it; 0 — CD busy or a stream is already playing
// Відкриває файл потоку p (назва з D_8008973C за p->unk0) і запускає його; 0 — CD зайнятий або потік уже йде
s32 Stream_Open(u8* p) {
    s32 ok = 1;
    char path[0x80];
    MenuState* g;
    s32 fd;

    if (Cd_WaitIdle(0) != 0) {
        return 0;
    }
    g = &gMenuState;
    if (g->flags & 1) {
        return 0;
    }
    sprintf(path, D_8005BF84, (char*)D_8008973C[*(s32*)p]);
    fd = File_OpenOnDevice(path, 0);
    g->strmFd = fd;
    if (fd >= 0) {
        *(s32*)(p + 0x10) = 0;
        g->flags |= 1;
        g->strmAudio = *(u16*)(p + 8);
        if (Strm_Start(*(volatile s32*)&g->strmFd, *(s32*)(p + 4), g->strmAudio, *(s16*)(p + 0xC), *(s16*)(p + 0xE), 0x800, 0x40, 0x400, *(u16*)(p + 0xA)) == 0) {
            MenuMovie_Stop(p);
            ok = 0;
        } else {
            (*(s32*)(p + 0x10))++;
        }
    }
    return ok;
}

// The same for entry e (twin of MenuItem_StreamTick; match 2026-10-30)
// Те саме для запису e (близнюк MenuItem_StreamTick; збіг 2026-10-30)
s32 MenuStream_Step(u8* e) {
    MenuState* m = &gMenuState;
    s32 r = 1;
    u16 fl = m->flags;

    if (fl & 4) {
        r = MenuMovie_Stop(e);
        return r;
    }
    if (!(fl & 1)) {
        if (fl & 2) {
            r = Stream_Open(e);
            return r;
        }
        m->flags = fl | 2;
        return 0;
    }
    if (Strm_ParseBlocks(*(s16*)(e + 0xC), *(s16*)(e + 0xE), m->strmAudio, *(s32*)(e + 4), *(s32*)(e + 0x10)) == 0) {
        r = 0;
        m->flags = (m->flags & ~1) | 2;
    }
    *(s32*)(e + 0x10) += 1;
    return r;
}

extern s32 D_80088E0C[];
extern u8 D_8009DDE0[];
s32 AnimTex_Enqueue(u8* p, s32 a);

// Draws image d (ImgDesc) into ot: looks up d->id in D_80088E0C, by the flags of the D_8009DDE0 entry (0x100000,
// 0x200000, 0x400000, 0x800000) selects a D_8009CCE4 layer and reloads the texture via AnimTex_Enqueue /
// Menu_QueueBackground; an image wider than 256 is split into two SPRTs (the second texture page — _get_mode/getTPage
// from PsyQ). Match 2026-10-30: drawing under `if (r != 0)`, gMenuTexState — s32[] (base in s1), parameter ImgDesc*
// Малює картинку d (ImgDesc) у ot: шукає d->id у D_80088E0C, за прапорцями запису D_8009DDE0 (0x100000, 0x200000,
// 0x400000, 0x800000) вибирає шар D_8009CCE4 і перезавантажує текстуру через AnimTex_Enqueue / Menu_QueueBackground;
// картинку ширшу за 256 ділить на два SPRT (друга сторінка текстури — _get_mode/getTPage з PsyQ). Збіг 2026-10-30:
// малювання під `if (r != 0)`, gMenuTexState — s32[] (база в s1), параметр ImgDesc*
s32 Img_DrawToOt(u16* m, ImgDesc* d, u8* c) {
    u32* ot = (u32*)c;
    s32 r = 1;
    s32 i;
    u8* t;
    s32 wide;
    u32 fl;
    u32* p;

    for (i = 0; i < 0x12C; i++) {
        if (D_80088E0C[i] == d->id) {
            break;
        }
    }
    if (i == 0x12C) {
        return r;
    }
    t = D_8009DDE0 + i * 0x24;
    wide = *(s16*)(t + 0x14) > 0x100;
    fl = *(u32*)t;
    if (fl & 0x100000) {
        if (gMenuTexState[0] != d->id) {
            if (!(fl & 0x10000000)) {
                r = 0;
            } else {
                *(u32*)t = fl & ~0x20000000;
                r = AnimTex_Enqueue(t, d->id);
                if (r != 0) {
                    gMenuTexState[0] = d->id;
                }
            }
        }
    } else if (fl & 0x200000) {
        ot = (u32*)(D_8009CCE4 + (((s8*)m)[0xC] * 4 + 0x1C));
        if (gMenuTexState[2] != d->id) {
            r = Menu_QueueBackground((s32)t, d->id);
        }
    } else if (fl & 0x400000) {
        if (MS->flags & 1) {
            ot = (u32*)(D_8009CCE4 + (((s8*)m)[0xC] * 4 + 0x14));
        }
        if (gMenuTexState[1] != d->id) {
            *(u32*)t = fl & ~0x20000000;
            r = AnimTex_Enqueue(t, d->id);
            if (r != 0) {
                gMenuTexState[1] = d->id;
            }
        }
    } else if (fl & 0x800000) {
        ot = (u32*)(D_8009CCE4 + (((s8*)m)[0xC] * 4 + 0x18));
        if (gMenuTexState[7] != d->id) {
            *(u32*)t = fl & ~0x20000000;
            r = AnimTex_Enqueue(t, d->id);
            if (r != 0) {
                gMenuTexState[7] = d->id;
            }
        }
    } else if (!(fl & 0x10000000)) {
        r = 0;
    } else {
        r = AnimTex_Enqueue(t, d->id);
    }
    if (r != 0) {
        if (gDisp->primNext + 0x30 >= gPrimEnd) {
            gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x30);
        }
        p = (u32*)gDisp->primNext;
        gDisp->primNext = (u8*)p + 0x30;
        p[0] = *ot | 0x5000000;
        p[1] = _get_mode(0, 1, *(u16*)(t + 0x1C));
        *(u16*)((u8*)p + 0x12) = *(u16*)(t + 0x1E);
        p[2] = d->col | 0x64000000;
        *(s16*)((u8*)p + 0xC) = d->x;
        *(s16*)((u8*)p + 0xE) = d->y;
        *((u8*)p + 0x10) = t[0x18];
        *((u8*)p + 0x11) = t[0x1A];
        if (wide) {
            *(u16*)((u8*)p + 0x14) = 0x100;
        } else {
            *(u16*)((u8*)p + 0x14) = *(u16*)(t + 0x14);
        }
        *(u16*)((u8*)p + 0x16) = *(u16*)(t + 0x16);
        *ot = (u32)p;
        if (wide) {
            p += 6;
            p[0] = *ot | 0x5000000;
            *(u16*)((u8*)p + 0x12) = *(u16*)(t + 0x1E);
            p[2] = d->col | 0x64000000;
            *(s16*)((u8*)p + 0xC) = d->x + 0x100;
            *(s16*)((u8*)p + 0xE) = d->y;
            *((u8*)p + 0x10) = t[0x18];
            *((u8*)p + 0x11) = t[0x1A];
            *(u16*)((u8*)p + 0x14) = *(u16*)(t + 0x14) - 0x100;
            *(u16*)((u8*)p + 0x16) = *(u16*)(t + 0x16);
            switch (*(u32*)t & 3) {
            case 0:
                p[1] = _get_mode(0, 1, getTPage(0, 0, *(s16*)(t + 0x10) + 0x40, *(s16*)(t + 0x12)));
                break;
            case 1:
                p[1] = _get_mode(0, 1, getTPage(1, 0, *(s16*)(t + 0x10) + 0x80, *(s16*)(t + 0x12)));
                break;
            case 2:
                p[1] = _get_mode(0, 1, getTPage(2, 0, *(s16*)(t + 0x10) + 0x100, *(s16*)(t + 0x12)));
                break;
            }
            *ot = (u32)p;
        }
    }
    return r;
}

s32 MenuSprite_Draw(AnimSpr* s, u32* ot, s32 f);

// Draws item b + 0x10 into ordering table layer MS->otLayer via MenuSprite_Draw; the third argument — whether a->unk2
// is nonzero
// Малює пункт b + 0x10 у шар таблиці впорядкування MS->otLayer через MenuSprite_Draw; третій аргумент — чи a->unk2
// ненульове
void MenuItem_DrawSprite(u8* a, u8* b) {
    AnimSpr* r = (AnimSpr*)(b + 0x10);
    u32* ot = (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 0x14));

    if (*(s16*)(a + 2) != 0) {
        MenuSprite_Draw(r, ot, 1);
    } else {
        MenuSprite_Draw(r, ot, 0);
    }
}

// Draws animated sprite s into ot: looks up image s->img.id in D_80088E0C (300 entries; returns 1 if it is absent);
// without bit 0x10000000 in the D_8009DDE0 entry — 1. Like AnimTex_Enqueue, queues it to D_8009C2F8 (kind 4) or
// D_8009C3D0 (kind 3, then returns 1 without drawing) or unloads it. Mode f: 1 — from the start, 2 — pause, 3 — from
// the start, paused. Then updates the animation frame and adds a primitive with the texture page and an SPRT; returns 1
// Малює анімований спрайт s у ot: шукає картинку s->img.id у D_80088E0C (300 записів; якщо її немає, повертає 1); без
// біта 0x10000000 у записі D_8009DDE0 — 1. Як і AnimTex_Enqueue, ставить у чергу D_8009C2F8 (вид 4) чи D_8009C3D0 (вид
// 3, тоді повертає 1 без малювання) або вивантажує її. Режим f: 1 — з початку, 2 — пауза, 3 — з початку на паузі. Далі
// оновлює кадр анімації й додає примітив зі сторінкою текстури та SPRT; повертає 1
s32 MenuSprite_Draw(AnimSpr* s, u32* ot, s32 f) {
    s32 ret = 1;
    ImgDesc* d = &s->img;
    s32 i;
    u8* t;
    s16* rc;
    u32* p;

    for (i = 0; i < 0x12C; i++) {
        if (D_80088E0C[i] == s->img.id) {
            break;
        }
    }
    if (i == 0x12C) {
        return ret;
    }
    t = D_8009DDE0 + i * 0x24;
    if (!(*(u32*)t & 0x10000000)) {
        return ret;
    }
    rc = (s16*)(t + 0x10);
    if (*(u32*)t & 0x100000) {
        if (gMenuTexState[0] != s->img.id) {
            gMenuTexState[0] = s->img.id;
            *(u32*)t &= ~0x20000000;
        }
    }
    if (*(u32*)t & 0x40000000) {
        if ((s32) * (u32*)t < 0) {
            if (!(*(u32*)t & 0x20000000)) {
                if (D_8009C2F0 < 6) {
                    D_8009C2F8[D_8009C2F0].id = *(s32*)(t + 4);
                    D_8009C2F8[D_8009C2F0].kind = 4;
                    D_8009C2F8[D_8009C2F0].active = 1;
                    D_8009C2F8[D_8009C2F0].frame = 0;
                    D_8009C2F8[D_8009C2F0].x = *(s16*)(t + 0x10);
                    D_8009C2F8[D_8009C2F0].y = *(s16*)(t + 0x12);
                    D_8009C2F0++;
                }
                *(u32*)t |= 0x20000002;
                *(u16*)(t + 0x1C) = 0x100 | (s16)(*(u16*)(t + 0x12) & 0x100) >> 4 | (*(u16*)(t + 0x10) & 0x3FF) >> 6 |
                                    (*(u16*)(t + 0x12) & 0x200) << 2;
                *(u16*)(t + 0x18) = *(s16*)(t + 0x10) % 64;
                *(u16*)(t + 0x1A) = *(s16*)(t + 0x12) % 256;
                *(u16*)(t + 0x1E) = 0;
            }
        } else {
            if (D_8009C2F4 < 6) {
                D_8009C3D0[D_8009C2F4].id = *(s32*)(t + 4);
                D_8009C3D0[D_8009C2F4].kind = 3;
                D_8009C3D0[D_8009C2F4].active = 1;
                D_8009C3D0[D_8009C2F4].frame = 0;
                D_8009C3D0[D_8009C2F4].x = d->x;
                D_8009C3D0[D_8009C2F4].y = d->y;
                D_8009C2F4++;
            }
            return ret;
        }
    } else if (!(*(u32*)t & 0x20000000)) {
        func_80065768(t);
        *(u32*)t |= 0x20000000;
    }
    if (f == 1) {
        s->frame = 0;
        s->tick = 0;
        s->u = 0;
        s->v = 0;
        s->flags &= 0x5F;
    } else if (f == 2) {
        s->flags |= 0x20;
    } else if (f == 3) {
        s->frame = 0;
        s->tick = 0;
        s->u = 0;
        s->v = 0;
        s->flags = (s->flags & 0x5F) | 0x20;
    }
    if (!(s->flags & 0x20) && s->tick > s->delay) {
        s->tick = 0;
        if (++s->frame < s->frames) {
            s->u += s->w;
            if (s->u >= rc[2]) {
                s->u = 0;
                s->v += s->h;
            }
        } else {
            s->flags |= 0xA0;
        }
    }
    if (s->flags & 0x80) {
        if (s->flags & 0x10) {
            s->frame = 0;
            s->tick = 0;
            s->u = 0;
            s->v = 0;
            s->flags &= 0x5F;
        } else if (!(s->flags & 0x40)) {
            return ret;
        } else {
            s->frame = 0;
            s->tick = 0;
            s->u = 0;
            s->v = 0;
            s->flags = (s->flags & 0x7F) | 0x20;
        }
    }
    if (!(s->flags & 0x20)) {
        s->tick++;
    }
    if (gDisp->primNext + 0x18 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x18);
    }
    p = (u32*)gDisp->primNext;
    gDisp->primNext = (u8*)p + 0x18;
    p[0] = *ot | 0x5000000;
    p[1] = (*(u16*)(t + 0x1C) & 0x9FF) | 0xE1000200;
    *(u16*)((u8*)p + 0x12) = *(u16*)(t + 0x1E);
    p[2] = d->col | 0x64000000;
    *(s16*)((u8*)p + 0xC) = d->x;
    *(s16*)((u8*)p + 0xE) = d->y;
    *((u8*)p + 0x10) = t[0x18] + s->u;
    *((u8*)p + 0x11) = t[0x1A] + s->v;
    *(u16*)((u8*)p + 0x14) = s->w;
    *(u16*)((u8*)p + 0x16) = s->h;
    *ot = (u32)p;
    return ret;
}

// The next (wrapping around, forward from the current p+4) available element of type type; the conditions are the same
// as in MenuItem_FindPrev
// Наступний (по колу, від поточного p+4 уперед) доступний елемент типу type; умови ті самі, що й у MenuItem_FindPrev
s32 MenuItem_FindNext(u8* p, s16 type) {
    s16 cur = *(s16*)(p + 4);
    s32 i = cur + 1;

    if (i >= *(s16*)(p + 8)) {
        i = 0;
    }
    while (i != cur) {
        u8* e = *(u8* P32*)(p + 0x10) + i * 0x78;

        if (*(s16*)(e + 8) == type) {
            s32 fl = *(s32*)(e + 4);

            if (((fl & 0x3F00) >> 8) & (u32)(1 << gSave.rank)) {
                if ((fl & 0x2000000) && D_800D7428[MS->player].unk4 != 1) {
                    goto next;
                }
                if ((fl & 0x8000000) && gSave.mode != 4) {
                    goto next;
                }
                if ((fl & 0x4000000) && gSave.mode == 4) {
                    goto next;
                }
                if (!(fl & 0x10000000) || gSave.unk1B != 0) {
                    break;
                }
            }
        }
    next:
        i++;
        if (i >= *(s16*)(p + 8)) {
            i = 0;
        }
    }
    return i;
}

// The previous (wrapping around, backward from the current p+4) element of array p->unk10 (0x78 bytes each) of type
// type, available by the flags in word +4: bits 8–13 — a mask where the gSave.rank bit must be set; 0x2000000 —
// requires D_800D7428[MS->player].unk4 == 1; 0x8000000 / 0x4000000 — only in mode 4 / only not in it; 0x10000000 — only
// when gSave.unk1B is not 0. If there is none — the current one
// Попередній (по колу, від поточного p+4 назад) елемент масиву p->unk10 (по 0x78 байтів) типу type, доступний за
// прапорцями у слові +4: біти 8–13 — маска, де має стояти біт gSave.rank; 0x2000000 — потрібно
// D_800D7428[MS->player].unk4 == 1; 0x8000000 / 0x4000000 — лише за режиму 4 / лише не за ним; 0x10000000 — лише коли
// gSave.unk1B не 0. Якщо такого немає — поточний
s32 MenuItem_FindPrev(u8* p, s16 type) {
    s16 cur = *(s16*)(p + 4);
    s32 i = cur - 1;

    if (i < 0) {
        i = *(s16*)(p + 8) - 1;
    }
    while (i != cur) {
        u8* e = *(u8* P32*)(p + 0x10) + i * 0x78;

        if (*(s16*)(e + 8) == type) {
            s32 fl = *(s32*)(e + 4);

            if (((fl & 0x3F00) >> 8) & (u32)(1 << gSave.rank)) {
                if ((fl & 0x2000000) && D_800D7428[MS->player].unk4 != 1) {
                    goto next;
                }
                if ((fl & 0x8000000) && gSave.mode != 4) {
                    goto next;
                }
                if ((fl & 0x4000000) && gSave.mode == 4) {
                    goto next;
                }
                if (!(fl & 0x10000000) || gSave.unk1B != 0) {
                    break;
                }
            }
        }
    next:
        i--;
        if (i < 0) {
            i = *(s16*)(p + 8) - 1;
        }
    }
    return i;
}

s32 func_80070D70(void) {
    s32 r = -1;

    switch (gSaveFile->state) {
        case 0:
        case 26:
            break;
        case 20:
            r = 0x9E;
            break;
        case 21:
            r = 0x93;
            break;
        case 22:
            r = 0x94;
            break;
        case 23:
            r = 0x9F;
            break;
    }
    return r;
}

extern s16 gCreditsScrollY;

// Credits: scrolls FESTRING lines 0x63C–0x798 («DESIGN:», «Creative Direction:»…) upward in rectangle p; when
// everything has scrolled — flag 8 (bit 3) in MenuState.flags. Returns 1. For the match: the rectangle fields are read
// via copy e (assigned after computing ot), and the line step 0x14 via the parameter itself; the font clut reset is
// right before the loop
// Титри: прокручує рядки FESTRING 0x63C–0x798 («DESIGN:», «Creative Direction:»…) угору в прямокутнику p; коли все
// прокручено — прапорець 8 (біт 3) у MenuState.flags. Повертає 1. Для збігу: поля прямокутника читаються через копію e
// (присвоєну після обчислення ot), а крок рядка 0x14 — через сам параметр; скидання clut шрифту — одразу перед циклом
s32 Credits_Draw(u16* m, CreditsItem* p) {
    CreditsItem* e;
    s16 ox = gDisp->buf[gDisp->drawIdx].draw.ofs[0];
    s16 oy = gDisp->buf[gDisp->drawIdx].draw.ofs[1];
    u32* ot = (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4));
    Rect16 r;
    s32 n = 0;
    s32 id;
    u16 y;
    u16 bottom;

    e = p;
    Prim_AddDrArea(gDisp->buf[gDisp->drawIdx].draw.ofs[0], gDisp->buf[gDisp->drawIdx].draw.ofs[1], 0x200, 0xF0, 0, 0, ot);
    if ((s16)m[1] == 0x7FFF) {
        gCreditsScrollY = 0xE6;
        e->tick = 0;
    } else if (e->tick >= e->delay) {
        gCreditsScrollY -= e->speed;
        e->tick = 0;
    } else {
        e->tick++;
    }
    y = gCreditsScrollY;
    r.x = e->rect.x;
    r.w = e->rect.w;
    bottom = e->rect.y + e->rect.h;
    gFonts[gMenuFontSlots[2]].clut = 0;
    for (id = 0x63C; id < 0x799; id++) {
        if ((s16)y >= (s16)bottom) {
            break;
        }
        if ((s16)y + p->step >= e->rect.y) {
            n++;
            r.h = bottom - y;
            r.y = y;
            Font_DrawStrId(gMenuFontSlots[2], id, &r, ot, e->color, e->flags);
        }
        y += p->step;
    }
    Prim_AddDrArea(e->rect.x + ox, e->rect.y + oy, e->rect.w, e->rect.h, 0, 0, ot);
    if (gCreditsScrollY < (s16)bottom && n == 0) {
        MS->flags |= 8;
    }
    return 1;
}

// Frame for MemCard_DrawMessage and Profile_Draw: outer and inner rectangles and flags (as Prim_AddFrameF4 expects)
// Рамка для MemCard_DrawMessage і Profile_Draw: зовнішній і внутрішній прямокутники та прапорці (як чекає
// Prim_AddFrameF4)
typedef struct {
    /* 0x00 */ LineRect outer;
    /* 0x10 */ LineRect inner;
    /* 0x20 */ u16 flags;
} FrameF4;

#ifdef NON_MATCHING
// MemCard_DrawMessage (F): 80 structural differences (2026-10-28, via Ghidra) — memory card message in a frame. Found:
// the frame via pointer p to inner/outer (126→84), `case 26:` (27 entries in the table), RODATA_PAD before switch.
// Remaining: in the original, before each line shift gMenuFontSlots[0] is loaded into a0 (argument of the next call)
// and copied to v1 for the gFonts index — an inline function with a pointer to r gives 71, but keeps &r in s0; k is
// copied to t1 at the very beginning.
// Checked against asm 2026-12-14: the logic matches (jump table k = 0–26 checked).
// MemCard_DrawMessage (F): 80 структурних розбіжностей (2026-10-28, з Ghidra) — повідомлення карти пам'яті в рамці.
// Знайдено: рамка через покажчик p на inner/outer (126→84), `case 26:` (у таблиці 27 входів), RODATA_PAD перед switch.
// Лишилося: в оригіналі перед кожним зсувом рядка gMenuFontSlots[0] завантажується в a0 (аргумент наступного виклику) і
// копіюється в v1 для індексу gFonts — вбудована функція з покажчиком на r дає 71, але тримає &r у s0; k копіюється в
// t1 на самому початку.
// Звірено з asm 2026-12-14: логіка збігається (таблиця переходів k = 0–26 звірена).
#define MC_TEXT(id) \
    Font_DrawStrId(gMenuFontSlots[0], id, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(b + 0xC), *(u16*)(b + 0xA))
#define MC_STR(s) \
    Font_DrawStr(gMenuFontSlots[0], s, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(b + 0xC), *(u16*)(b + 0xA))
#define MC_NEXT() (r.y += gFonts[gMenuFontSlots[0]].maxW * 2)

// Memory card message k in a frame around the rectangle of item b (lines — glyphs 0x93–0xA9, 0x62E–0x62F, for k = 20 —
// text): each next line is lower by double the font height; for 0x2D / 0x2E (screen a+6) some lines are different. k =
// 0 and 21 repeat message gSaveFile+0xA. Returns the result of Prim_AddFrameF4 (1)
// Повідомлення карти пам'яті k у рамці навколо прямокутника пункту b (рядки — гліфи 0x93–0xA9, 0x62E–0x62F, для k = 20
// — текстові): кожен наступний рядок нижче на подвійну висоту шрифту; для 0x2D / 0x2E (екран a+6) частина рядків своя.
// k = 0 і 21 повторюють повідомлення gSaveFile+0xA. Повертає результат Prim_AddFrameF4 (1)
s32 MemCard_DrawMessage(u8* a, u8* b, u32 k) {
    Rect16 r;
    FrameF4 f;
    u32* ot;
    s32 ret = 1;
    LineRect* p;

    r = *(Rect16*)b;
    f.flags = 0;
    p = &f.inner;
    p->f0 = 0;
    p->f2 = 1;
    p->f4 = 0x1E1414;
    p->fC = r.x + r.w;
    p->f8 = r.x;
    p->fA = r.y - 0x14;
    p->fE = r.y + (r.h - 0x14);
    p = &f.outer;
    p->f0 = 0;
    p->f2 = 0;
    p->f4 = 0x1E1414;
    p->f8 = r.x - 10;
    p->fC = r.x + r.w + 10;
    p->fA = r.y - 0x1A;
    gFonts[gMenuFontSlots[0]].clut = 0;
    ot = (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 0x14));
    p->fE = r.y + (r.h - 0x14) + 6;
    RODATA_PAD(); // in the original TU 4 more zero bytes follow the strings / у TU оригіналу після рядків ще 4 нульові байти
    switch (k) {
        case 0:
            if (gSaveFile->prevState != 0) {
                MemCard_DrawMessage(a, b, gSaveFile->prevState);
            }
            break;
        case 1:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x95);
            MC_NEXT();
            MC_TEXT(0x96);
            MC_NEXT();
            MC_TEXT(0x97);
            break;
        case 10:
        case 16:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x98);
            break;
        case 2:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x99);
            MC_NEXT();
            MC_TEXT(0x9A);
            break;
        case 11:
        case 17:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x9B);
            break;
        case 13:
        case 19:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(s16*)(a + 6) == 0x2D) {
                MC_TEXT(0xA3);
            } else if (*(s16*)(a + 6) == 0x2E) {
                MC_TEXT(0xA7);
            }
            break;
        case 12:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0xA0);
            break;
        case 3:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(s16*)(a + 6) == 0x2D) {
                MC_TEXT(0xA5);
            } else if (*(s16*)(a + 6) == 0x2E) {
                MC_TEXT(0xA9);
            }
            MC_NEXT();
            MC_TEXT(0xA6);
            MC_NEXT();
            MC_TEXT(0x97);
            break;
        case 7:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0xA2);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 8:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(s16*)(a + 6) == 0x2D) {
                MC_TEXT(0xA4);
            } else if (*(s16*)(a + 6) == 0x2E) {
                MC_TEXT(0xA8);
            }
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 9:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x9C);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 18:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0xA0);
            break;
        case 20:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (*(u16*)&gMenuState.screen == 0x2B || *(u16*)&gMenuState.screen == 0x2C) {
                MC_STR("No Road Rash Jailbreak");
                r.y += gFonts[gMenuFontSlots[0]].maxW;
                MC_STR("Saved Data Detected");
            } else {
                MC_STR("Memory Card Full");
            }
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 25:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x62E);
            MC_NEXT();
            MC_TEXT(0x62F);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 21:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            if (gSaveFile->prevState != 0x15) {
                MemCard_DrawMessage(a, b, gSaveFile->prevState);
            } else {
                MC_TEXT(0x93);
            }
            break;
        case 22:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x94);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 4:
        case 5:
        case 6:
        case 23:
            ret = Prim_AddFrameF4((s32)a, (u8*)&f, ot);
            MC_TEXT(0x9F);
            MC_NEXT();
            MC_TEXT(0x9D);
            break;
        case 26:
            break;
    }
    return ret;
}

#undef MC_TEXT
#undef MC_STR
#undef MC_NEXT
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", MemCard_DrawMessage);
#endif

extern char D_8005C338[];
s32 Rank_NameStrId(u32 a, s32 b);
s32 func_80071F70(s32 a);
s32 Alias_NameStrId(s32 a, s32 b);

// List of 10 save slots of gSaveFile (+0x854, 0x1E4 bytes each) for an item with type 15: headers 0xAC–0xAF in columns
// +0, +0x78, +0xDC, +0x154, then a line per slot (the current gSaveFile+0xE — in color 0xB9A096): empty — 0xAA and
// three 0xAB; otherwise game mode (0x126/0x127 or gang alias), func_80071F70 for the mode, rank (Rank_NameStrId) and
// string "%01d%s%01d" (settings byte 0x11, line 1 of table D_8005B544, 6 or 9)
// Список 10 слотів збереження gSaveFile (+0x854, по 0x1E4 байти) для пункту з типом 15: заголовки 0xAC–0xAF у колонках
// +0, +0x78, +0xDC, +0x154, далі рядок на слот (поточний gSaveFile+0xE — кольором 0xB9A096): порожній — 0xAA і три
// 0xAB; інакше режим гри (0x126/0x127 або прізвисько банди), func_80071F70 для режиму, звання (Rank_NameStrId) і рядок
// "%01d%s%01d" (байт 0x11 налаштувань, рядок 1 таблиці D_8005B544, 6 чи 9)
s32 SaveSlot_Draw(u8* p, s32 type) {
    u32* font = (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4));
    Rect16 r;
    char buf[0x40];

    if (type == 15) {
        s32* fs;
        FontSlot* tbl;
        s32 i;
        s32 col;
        s32 n;
        s32 id;

        r = *(Rect16*)p;
        tbl = gFonts;
        fs = gMenuFontSlots;
        tbl[fs[1]].clut = 0;
        r.x = *(u16*)p;
        Font_DrawStrId(fs[1], 0xAC, &r, font, *(s32*)(p + 0xC), *(u16*)(p + 0xA));
        r.x = *(u16*)p + 0x78;
        Font_DrawStrId(fs[1], 0xAD, &r, font, *(s32*)(p + 0xC), *(u16*)(p + 0xA));
        r.x = *(u16*)p + 0xDC;
        Font_DrawStrId(fs[1], 0xAE, &r, font, *(s32*)(p + 0xC), *(u16*)(p + 0xA));
        r.x = *(u16*)p + 0x154;
        Font_DrawStrId(fs[1], 0xAF, &r, font, *(s32*)(p + 0xC), *(u16*)(p + 0xA));
        r.y += 0x14;
        for (i = 0; i < 10; i++) {
            u8* e;
            u8* rr;
            s32* t;
            s32 name;

            col = 0x286EB4;
            if (i == gSaveFile->slot) {
                col = 0xB9A096;
            }
            if (gSaveFile->slots[i].used != 0) {
                r.x = *(u16*)p;
                Font_DrawStrId(gMenuFontSlots[0], 0xAA, &r, font, col, *(u16*)(p + 0xA));
                r.x = *(u16*)p + 0x78;
                Font_DrawStrId(gMenuFontSlots[0], 0xAB, &r, font, col, *(u16*)(p + 0xA));
                r.x = *(u16*)p + 0xDC;
                Font_DrawStrId(gMenuFontSlots[0], 0xAB, &r, font, col, *(u16*)(p + 0xA));
                r.x = *(u16*)p + 0x154;
                Font_DrawStrId(gMenuFontSlots[0], 0xAB, &r, font, col, *(u16*)(p + 0xA));
            } else {
                e = (u8*)gSaveFile + (i * 0x1E4 + 0x854);
                rr = e + 4;
                t = (s32*)(e + 0xDC);
                switch (*t) {
                case 0x20:
                    n = 9;
                    name = (s16)Alias_NameStrId((s8)rr[9], (s8)rr[10]);
                    break;
                case 1:
                    name = 0x126;
                    n = 6;
                    break;
                case 8:
                default:
                    name = 0x127;
                    n = 6;
                    break;
                }
                if (name >= 0) {
                    r.x = *(u16*)p;
                    Font_DrawStrId(gMenuFontSlots[0], name, &r, font, col, *(u16*)(p + 0xA));
                }
                id = func_80071F70(*t);
                if (id >= 0) {
                    r.x = *(u16*)p + 0x78;
                    Font_DrawStrId(gMenuFontSlots[0], id, &r, font, col, *(u16*)(p + 0xA));
                }
                id = Rank_NameStrId(((s8*)t)[4], *t);
                if (id >= 0) {
                    r.x = *(u16*)p + 0xDC;
                    Font_DrawStrId(gMenuFontSlots[0], id, &r, font, col, *(u16*)(p + 0xA));
                }
                sprintf(buf, D_8005C338, ((u8*)t)[0x11], (char*)D_8005B544[1], n);
                r.x = *(u16*)p + 0x154;
                Font_DrawStr(gMenuFontSlots[0], buf, &r, font, col, *(u16*)(p + 0xA));
            }
            r.y += 0xC;
        }
    }
    return 1;
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005C338);

// String of the name of rank a (0–5, two levels per rank): Grunt/Lieutenant/Captain, and for b == 1 (playing as police)
// Meter Maid/Patrolman/Sergeant
// Рядок назви звання a (0–5, по два рівні на звання): Grunt/Lieutenant/Captain, а для b == 1 (гра за поліцію)
// Meter Maid/Patrolman/Sergeant
s32 Rank_NameStrId(u32 a, s32 b) {
    s32 z = b == 1;

    switch (a) {
        default:
        case 0:
        case 1:
            return z ? 0x602 : 0x5FF;
        case 2:
        case 3:
            return z ? 0x603 : 0x600;
        case 4:
        case 5:
            return z ? 0x604 : 0x601;
    }
}

s32 func_80071F70(s32 a) {
    s32 r = -1;

    switch (a) {
        case 32:
            r = 0x2B;
            break;
        case 1:
            r = 0x2D;
            break;
        case 4:
            r = 0x2F;
            break;
        case 8:
            r = 0x128;
            break;
        case 16:
            r = 0x4B;
            break;
        case 17:
            r = 0x4D;
            break;
        case 24:
            r = 0x51;
            break;
    }
    return r;
}

s32 Bike_NameStrId(u32 i) {
    s32 r = -1;

    switch (i) {
    case 0:
        r = 0x3ED;
        break;
    case 1:
        r = 0x3F0;
        break;
    case 2:
        r = 0x3F3;
        break;
    case 3:
        r = 0x3F6;
        break;
    case 4:
        r = 0x3F9;
        break;
    case 5:
        r = 0x3FC;
        break;
    case 6:
        r = 0x3FF;
        break;
    case 7:
        r = 0x402;
        break;
    case 8:
        r = 0x405;
        break;
    case 9:
        r = 0x408;
        break;
    case 10:
        r = 0x40B;
        break;
    case 11:
        r = 0x40E;
        break;
    case 12:
        r = 0x411;
        break;
    case 13:
        r = 0x414;
        break;
    case 14:
        r = 0x417;
        break;
    case 15:
        r = 0x41A;
        break;
    case 16:
        r = 0x41D;
        break;
    case 17:
        r = 0x420;
        break;
    case 18:
        r = 0x423;
        break;
    case 19:
        r = 0x426;
        break;
    case 20:
        r = 0x429;
        break;
    }
    return r;
}

RODATA_PAD();

// String of the name of track a (from 1, 6 strings per card): from 0x195 («Rush Hour»), and for two players (D_800D80DE
// = 2) from 0x315 («Downtown») modulo 19
// Рядок назви траси a (з 1, по 6 рядків на картку): з 0x195 («Rush Hour»), а для двох гравців (D_800D80DE = 2) з 0x315
// («Downtown») за модулем 19
s32 Course_NameStrId(s32 a) {
    a--;
    if (D_800D80DE == 2) {
        if (a >= 19) {
            a -= 19;
        }
        return a * 6 + 0x315;
    }
    return a * 6 + 0x195;
}

s32 func_80072100(u8* p) {
    s32 r = -1;

    if ((u32)(*(u16*)(p + 8) - 12) < 2) {
        switch (*(u16*)(p + 0x12)) {
            case 0:
            case 8:
            case 20:
            case 32:
            case 38:
            case 47:
            case 55:
            case 76:
                r = 0;
                break;
            case 1:
            case 11:
            case 15:
            case 25:
            case 36:
            case 42:
            case 44:
            case 52:
            case 61:
                r = 1;
                break;
            case 13:
            case 17:
            case 35:
            case 41:
            case 46:
            case 50:
            case 62:
                r = 4;
                break;
            case 37:
            case 43:
            case 53:
                r = 5;
                break;
            case 12:
            case 18:
            case 24:
            case 34:
            case 40:
            case 45:
            case 49:
            case 57:
                r = 6;
                break;
            case 9:
            case 10:
            case 26:
                r = 7;
                break;
            case 19:
            case 59:
                r = 2;
                break;
            case 4:
                r = 3;
                break;
            case 78:
            case 79:
                r = 8;
                break;
            default:
                r = 9;
                break;
        }
    }
    return r;
}

s32 func_8007219C(u8* p, u8* q) {
    if (SCR_CUR(p).flags & 0x100) {
        FontSlot* tbl = gFonts;
        u8* s = q + 0x10;

        ((u8*)&tbl[gMenuFontSlots[0]])[3] = 0;
        Font_DrawStrId(gMenuFontSlots[0], gSave.curPlayer + 0x12, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Menu line «Players:»: if the current item has flag 0x100, prints the label (string 0x1D from FESTRING.LOC)
// and 0x5F to the right the number of players — string «1»…«6» (7 + settings byte 0x12)
// Рядок меню «Players:»: якщо в поточного пункту прапорець 0x100, виводить підпис (рядок 0x1D з FESTRING.LOC)
// і праворуч на 0x5F кількість гравців — рядок «1»…«6» (7 + байт 0x12 налаштувань)
s32 MenuItem_DrawPlayers(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x1D, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x5F;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], gSave.hotseatPlayers + 7, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Menu line «Fugitive:» (0x1E): fugitive name — string 0x129 + 6 * settings byte 7 (6 strings per card)
// Рядок меню «Fugitive:» (0x1E): ім'я втікача — рядок 0x129 + 6 * байт 7 налаштувань (по 6 рядків на картку)
s32 MenuItem_DrawFugitive(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x1E, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x5F;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], gSave.fugitive * 6 + 0x129, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

extern s32 D_80099500[];

// Menu line «Time:» (0x637): time for the current rank — D_80099500[settings byte 4] in seconds, in format "%d:%02d"
// Рядок меню «Time:» (0x637): час для поточного звання — D_80099500[байт 4 налаштувань] у секундах, у форматі "%d:%02d"
s32 MenuItem_DrawTime(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;
        char buf[0x40];
        s32 t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x637, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x5F;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        t = D_80099500[gSave.rank];
        sprintf(buf, "%d:%02d", t / 60, t % 60);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

extern char D_8005C57C[];
extern s16 D_80099530[];

// Menu line «Quota:» (0x638): quota for the current rank — D_80099530[settings byte 4] in format "%02d"
// Рядок меню «Quota:» (0x638): норма для поточного звання — D_80099530[байт 4 налаштувань] у форматі "%02d"
s32 MenuItem_DrawQuota(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;
        char buf[0x40];

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x638, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x5F;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        sprintf(buf, D_8005C57C, D_80099530[gSave.rank]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

s32 Gang_NameStrId(s32 a);
// Menu line «Gang:» (0x1F): gang name by byte 9 of entry gPlayerRecs[0] (string from Gang_NameStrId), 0x3C to the right
// Рядок меню «Gang:» (0x1F): назва банди за байтом 9 запису gPlayerRecs[0] (рядок дає Gang_NameStrId), праворуч на 0x3C
s32 MenuItem_DrawGang(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x1F, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x3C;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], (s16)Gang_NameStrId(gPlayerRecs[0].gang), &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Menu line «Alias:» (0x20): alias of the gang racer (Alias_NameStrId by bytes 9 and 10 of gPlayerRecs[0]), 0x3C to the
// right
// Рядок меню «Alias:» (0x20): прізвисько гонщика банди (Alias_NameStrId за байтами 9 і 10 gPlayerRecs[0]), праворуч на
// 0x3C
s32 MenuItem_DrawAlias(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;
        PlayerRec* t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x20, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        t = gPlayerRecs;
        r.x = *(u16*)(p + 0x10) + 0x3C;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], (s16)Alias_NameStrId(t->gang, t->alias), &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Number of the string with the gang name: 0xFC for gang 1, otherwise 0xF6
// Номер рядка з назвою банди: 0xFC для банди 1, інакше 0xF6
s32 Gang_NameStrId(s32 a) {
    switch (a) {
        case 0:
        default:
            return 0xF6;
        case 1:
            return 0xFC;
    }
}

// Alias string of racer b (0–2) of gang a (0–1): cards from 0x102 («Switch»), 6 strings each
// Рядок прізвиська b-го (0–2) гонщика банди a (0–1): картки з 0x102 («Switch») по 6 рядків
s32 Alias_NameStrId(s32 a, s32 b) {
    switch (a) {
        case 0:
        default:
            switch (b) {
                case 0:
                default:
                    return 0x102;
                case 1:
                    return 0x108;
                case 2:
                    return 0x10E;
            }
        case 1:
            switch (b) {
                case 0:
                default:
                    return 0x114;
                case 1:
                    return 0x11A;
                case 2:
                    return 0x120;
            }
    }
}

// Menu line «Rank:» (0x18): rank name (Rank_NameStrId by byte 4 and the mode flags) 0x5F to the right
// Рядок меню «Rank:» (0x18): назва звання (Rank_NameStrId за байтом 4 і прапорцями режиму) праворуч на 0x5F
s32 MenuItem_DrawRank(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;
        s8* t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x18, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        t = (s8*)&gSave;
        r.x = *(u16*)(p + 0x10) + 0x5F;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], (s16)Rank_NameStrId(((SaveData*)t)->rank, *(s32*)t), &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Like MenuItem_DrawRank, but the value is 0x78 to the right
// Як MenuItem_DrawRank, але значення праворуч на 0x78
s32 MenuItem_DrawRankWide(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;
        s8* t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x18, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        t = (s8*)&gSave;
        r.x = *(u16*)(p + 0x10) + 0x78;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], (s16)Rank_NameStrId(((SaveData*)t)->rank, *(s32*)t), &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Menu item «Qualifications:» (0xDE): if the current item has bit 0x100, draws the label and, to the right (+0x78),
// text «%01d%s%01d» (D_8005C338): gSave byte 0x11, line 1 of table D_8005B544 and N (9 for mode 0x20, otherwise 6).
// Returns 1
// Пункт меню «Qualifications:» (0xDE): якщо в поточного пункту біт 0x100, малює підпис і праворуч (+0x78) текст
// «%01d%s%01d» (D_8005C338): байт 0x11 gSave, рядок 1 таблиці D_8005B544 і N (9 для режиму 0x20, інакше 6). Повертає 1
s32 MenuItem_DrawQualify(u8* m, u8* p) {
    s32 ret = 1; // as in other menu items (s32 r = 1); with return 1 the code does not match / як в інших пунктах меню (s32 r = 1); з return 1 код не збігається

    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;
        char buf[0x40];
        s32 n;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0xDE, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x78;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        switch (gSave.mode) {
        case 1: // labels 1 and 8 duplicate default, but without them the jump tree differs and the code does not match / мітки 1 і 8 дублюють default, але без них дерево переходів інше й код не збігається
        case 8:
            n = 6;
            break;
        case 0x20:
            n = 9;
            break;
        default:
            n = 6;
            break;
        }
        sprintf(buf, D_8005C338, gSave.qualified, (char*)D_8005B544[1], n);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return ret;
}

// Menu line «Course:» (0x19): track name (Course_NameStrId by settings byte 8) 0x5F to the right
// Рядок меню «Course:» (0x19): назва траси (Course_NameStrId за байтом 8 налаштувань) праворуч на 0x5F
s32 MenuItem_DrawCourse(u8* m, u8* p) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x19, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x5F;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], (s16)Course_NameStrId(gSave.course), &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Bike menu item: if the current item has bit 0x100, draws label 0x1A/0x1B/0x1C (c = 5, 6, other) in rectangle p+0x10,
// and to the right (+0x5F) — the bike name from the player entry (the current one in mode 4, otherwise the first for c
// 5/6 and the second for the rest). Returns 1. Note: the first Font_DrawStrId call is in each branch (cross-jump merges
// the tails), the Bike_NameStrId call is also in each branch with an s16 variable: this way %hi(gMenuFontSlots) stays
// in a3, and sll/sra in a1
// Пункт меню мотоцикла: якщо в поточного пункту біт 0x100, малює підпис 0x1A/0x1B/0x1C (c = 5, 6, інше) у прямокутнику
// p+0x10, а праворуч (+0x5F) — назву мотоцикла з запису гравця (поточного в режимі 4, інакше першого для c 5/6 і
// другого для решти). Повертає 1. Примітка: перший виклик Font_DrawStrId — у кожній гілці (хвости зливає cross-jump),
// виклик Bike_NameStrId — теж у кожній гілці з s16-змінною: так %hi(gMenuFontSlots) лишається в a3, а sll/sra — в a1
s32 MenuItem_DrawBike(u8* m, u8* p, s32 c) {
    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 r;
        s32 i;
        s16 id;

        gFonts[gMenuFontSlots[0]].clut = 0;
        if (c == 5) {
            i = 0;
            Font_DrawStrId(gMenuFontSlots[0], 0x1A, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        } else if (c == 6) {
            i = 0;
            Font_DrawStrId(gMenuFontSlots[0], 0x1B, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        } else {
            i = 1;
            Font_DrawStrId(gMenuFontSlots[0], 0x1C, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        }
        r.x = *(u16*)s + 0x5F;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        if (gSave.mode == 4) {
            id = Bike_NameStrId(gPlayerRecs[gSave.curPlayer].bike);
        } else {
            id = Bike_NameStrId(gPlayerRecs[i].bike);
        }
        Font_DrawStrId(gMenuFontSlots[0], id, &r, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return 1;
}

// Menu item «Monkey:»: if the current item has bit 0x100, draws label 0xC7 in rectangle p+0x10 and to the right (+0x5F)
// «Human»/«AI»/«None» (0xC4/0xC5/0xC6) by the monkey field of the player entry (the second if c is not 8). Returns 1
// Пункт меню «Monkey:»: якщо в поточного пункту біт 0x100, малює підпис 0xC7 у прямокутнику p+0x10 і праворуч (+0x5F)
// «Human»/«AI»/«None» (0xC4/0xC5/0xC6) за полем monkey запису гравця (другого, якщо c не 8). Повертає 1
s32 MenuItem_DrawMonkey(u8* m, u8* p, s32 c) {
    s32 r = 1;

    if (SCR_CUR(m).flags & 0x100) {
        u8* s = p + 0x10;
        Rect16 rc;
        s32 k;
        s32 row;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0xC7, (Rect16*)s, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        rc.x = *(u16*)(p + 0x10) + 0x5F;
        rc.y = *(u16*)(s + 2);
        rc.w = *(u16*)(s + 4);
        rc.h = *(u16*)(s + 6);
        row = c != 8; // player entry: the second if c is not 8 / запис гравця: другий, якщо c не 8
        switch (gPlayerRecs[row].monkey) {
            case 1:
                k = 0xC4;
                break;
            case 2:
                k = 0xC5;
                break;
            case 0: // a separate label changes the switch jump tree; without it the code does not match / окрема мітка змінює дерево переходів switch; без неї код не збігається
            default:
                k = 0xC6;
                break;
        }
        Font_DrawStrId(gMenuFontSlots[0], k, &rc, (u32*)(D_8009CFC8 + (MS->otLayer * 4 + 4)), *(s32*)(s + 0xC), *(u16*)(s + 0xA));
    }
    return r;
}

extern char D_8005C584[];


// Race bonuses: labels 0x5FB–0x5FD («Race/Combat/Total Bonus:») and three counters MS->tally[8..10] that grow in steps
// (±90, 15, 1; for the third also ±450) to +0x70, +0x72, +0x74, one step each time +0x62 becomes positive (sound 0xE on
// the last step, otherwise 0xD). When all have finished counting, shows 0x5FE («Rash Cash:») and lines +0x78, +0x7A
// Бонуси за гонку: підписи 0x5FB–0x5FD («Race/Combat/Total Bonus:») і три лічильники MS->tally[8..10], які кроками
// (±90, 15, 1; для третього ще ±450) доростають до +0x70, +0x72, +0x74, по кроку, коли +0x62 стає додатним (звук 0xE на
// останньому кроці, інакше 0xD). Коли всі три дійшли до кінця, показує 0x5FE («Rash Cash:») і рядки +0x78, +0x7A
s32 Results_DrawBonus(u8* m, u8* p) {
    u8* s = p + 0x10;
    u32* font;
    Rect16 r;
    char buf[0x80];

    {
        u8* fonts = D_8009CFC8;
        MenuState* g = &gMenuState;

        font = (u32*)(fonts + (g->otLayer * 4 + 4));
        gFonts[gMenuFontSlots[0]].clut = 0;
        r.x = *(u16*)(p + 0x10) + 5;
        r.y = *(u16*)(s + 2);
        r.w = 0x2A;
        r.h = *(u16*)(s + 6);
        r.x = *(u16*)(p + 0x10) + 5;
        Font_DrawStrId(gMenuFontSlots[0], 0x5FB, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5FC, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5FD, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0xA0;
        r.y = *(u16*)(s + 2);
        if (g->tally[8] < g->bonus[0] - 90) {
            if (++g->tally[15] > 0) {
                g->tally[8] += 90;
                g->tally[15] = 0;
                if (g->tally[8] == g->bonus[0]) {
                    MenuSfx_Play(0xE);
                } else {
                    MenuSfx_Play(0xD);
                }
            }
        } else if (g->tally[8] < g->bonus[0] - 15) {
            if (++g->tally[15] > 0) {
                g->tally[8] += 15;
                g->tally[15] = 0;
                if (g->tally[8] == g->bonus[0]) {
                    MenuSfx_Play(0xE);
                } else {
                    MenuSfx_Play(0xD);
                }
            }
        } else if (g->tally[8] < g->bonus[0]) {
            if (++g->tally[15] > 0) {
                g->tally[8] += 1;
                g->tally[15] = 0;
                if (g->tally[8] == g->bonus[0]) {
                    MenuSfx_Play(0xE);
                } else {
                    MenuSfx_Play(0xD);
                }
            }
        } else if (g->bonus[0] + 90 < g->tally[8]) {
            if (++g->tally[15] > 0) {
                g->tally[8] -= 90;
                g->tally[15] = 0;
                if (g->tally[8] == g->bonus[0]) {
                    MenuSfx_Play(0xE);
                } else {
                    MenuSfx_Play(0xD);
                }
            }
        } else if (g->bonus[0] < g->tally[8]) {
            if (++g->tally[15] > 0) {
                g->tally[8] -= 1;
                g->tally[15] = 0;
                if (g->tally[8] == g->bonus[0]) {
                    MenuSfx_Play(0xE);
                } else {
                    MenuSfx_Play(0xD);
                }
            }
        }
    }
    {
        MenuState* g = &gMenuState;

        sprintf(buf, D_8005C584, g->tally[8]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, 1);
        if (g->tally[8] == g->bonus[0]) {
            r.x = *(u16*)s + 0xA0;
            r.y += 0xE;
            if (g->tally[9] < g->bonus[1] - 90) {
                if (++g->tally[15] > 0) {
                    g->tally[9] += 90;
                    g->tally[15] = 0;
                    if (g->tally[9] == g->bonus[1]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->tally[9] < g->bonus[1] - 15) {
                if (++g->tally[15] > 0) {
                    g->tally[9] += 15;
                    g->tally[15] = 0;
                    if (g->tally[9] == g->bonus[1]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->tally[9] < g->bonus[1]) {
                if (++g->tally[15] > 0) {
                    g->tally[9] += 1;
                    g->tally[15] = 0;
                    if (g->tally[9] == g->bonus[1]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->bonus[1] + 90 < g->tally[9]) {
                if (++g->tally[15] > 0) {
                    g->tally[9] -= 90;
                    g->tally[15] = 0;
                    if (g->tally[9] == g->bonus[1]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->bonus[1] < g->tally[9]) {
                if (++g->tally[15] > 0) {
                    g->tally[9] -= 1;
                    g->tally[15] = 0;
                    if (g->tally[9] == g->bonus[1]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            }
            sprintf(buf, D_8005C584, MS->tally[9]);
            Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, 1);
        }
    }
    {
        MenuState* g = &gMenuState;

        if (*(s32*)&g->tally[8] == *(s32*)&g->bonus[0]) {
            r.x = *(u16*)s + 0xA0;
            r.y += 0xE;
            if (g->tally[10] < g->bonus[2] - 15) {
                if (++g->tally[15] > 0) {
                    g->tally[10] += 15;
                    g->tally[15] = 0;
                    if (g->tally[10] == g->bonus[2]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->tally[10] < g->bonus[2] - 450) {
                if (++g->tally[15] > 0) {
                    g->tally[10] += 450;
                    g->tally[15] = 0;
                    if (g->tally[10] == g->bonus[2]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->tally[10] < g->bonus[2] - 90) {
                if (++g->tally[15] > 0) {
                    g->tally[10] += 90;
                    g->tally[15] = 0;
                    if (g->tally[10] == g->bonus[2]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->tally[10] < g->bonus[2]) {
                if (++g->tally[15] > 0) {
                    g->tally[10] += 1;
                    g->tally[15] = 0;
                    if (g->tally[10] == g->bonus[2]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->bonus[2] + 450 < g->tally[10]) {
                if (++g->tally[15] > 0) {
                    g->tally[10] -= 450;
                    g->tally[15] = 0;
                    if (g->tally[10] == g->bonus[2]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->bonus[2] + 90 < g->tally[10]) {
                if (++g->tally[15] > 0) {
                    g->tally[10] -= 90;
                    g->tally[15] = 0;
                    if (g->tally[10] == g->bonus[2]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            } else if (g->bonus[2] < g->tally[10]) {
                if (++g->tally[15] > 0) {
                    g->tally[10] -= 1;
                    g->tally[15] = 0;
                    if (g->tally[10] == g->bonus[2]) {
                        MenuSfx_Play(0xE);
                    } else {
                        MenuSfx_Play(0xD);
                    }
                }
            }
            {
                MenuState* g = &gMenuState;

                sprintf(buf, D_8005C584, g->tally[10]);
                Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, 1);
                if (*(s32*)&g->tally[8] == *(s32*)&g->bonus[0] && g->tally[10] == g->bonus[2] && g->award[0] != 0) {
                    r.x = *(u16*)s + 5;
                    r.y += 0x1C;
                    Font_DrawStrId(gMenuFontSlots[0], 0x5FE, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
                    r.x = *(u16*)s + 0x72;
                    Font_DrawStrId(gMenuFontSlots[0], g->award[0], &r, font, 0x1C058E, *(u16*)(s + 0xA));
                    if (g->award[1] != 0) {
                        r.x = *(u16*)s + 5;
                        r.y -= 0xE;
                        Font_DrawStrId(gMenuFontSlots[0], 0x5FE, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
                        r.x = *(u16*)s + 0x72;
                        Font_DrawStrId(gMenuFontSlots[0], g->award[1], &r, font, 0x1C058E, *(u16*)(s + 0xA));
                    }
                }
            }
        }
    }
    return 1;
}


// Season results table: labels 0x5EF–0x5F3 and three pairs of counters MS->tally[0]/[1], [2]/[3], [4]/[5] that grow by
// one every 6 frames (tally[7]) to the values of entry gPlayerRecs[0].unk18 (bytes 0 and 4, words 2 and 6, bytes 1 and
// 5). The next pair appears when the previous ones have finished counting
// Таблиця результатів сезону: підписи 0x5EF–0x5F3 і три пари лічильників MS->tally[0]/[1], [2]/[3], [4]/[5], які по
// одному на кожні 6 кадрів (tally[7]) доростають до значень запису gPlayerRecs[0].unk18 (байти 0 і 4, слова 2 і 6,
// байти 1 і 5). Наступна пара з'являється, коли попередні дійшли до кінця
s32 Results_DrawCombatStats(u8* m, u8* p) {
    u8* s = p + 0x10;
    u32* font;
    Rect16 r;
    char buf[0x80];
    u8* t;

    {
        u8* fonts = D_8009CFC8;
        MenuState* g = MS;

        font = (u32*)(fonts + (g->otLayer * 4 + 4));
        gFonts[gMenuFontSlots[0]].clut = 0;
        r.x = *(u16*)(p + 0x10) + 0xA;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        r.x = *(u16*)(p + 0x10) + 0x78;
        Font_DrawStrId(gMenuFontSlots[0], 0x5EF, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0xAA;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F0, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0xA;
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F1, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F2, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F3, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        r.x = *(u16*)(p + 0x10) + 0x78;
        r.y = *(u16*)(s + 2) + 0xE;
        t = gPlayerRecs[0].unk18;
        if (g->tally[0] < t[0] || g->tally[1] < t[4]) {
            if (++g->tally[7] >= 6) {
                g->tally[7] = 0;
                if (g->tally[0] < t[0]) {
                    (g->tally[0])++;
                }
                if (g->tally[1] < t[4]) {
                    (g->tally[1])++;
                }
            }
        }
    }
    {
        MenuState* g = MS;

        sprintf(buf, D_8005C57C, g->tally[0]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, *(u16*)(s + 0xA));
        r.x = *(u16*)s + 0xAA;
        sprintf(buf, D_8005C57C, g->tally[1]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, *(u16*)(s + 0xA));
        if (g->tally[0] == t[0]) {
            if (g->tally[1] == t[4]) {
                r.x = *(u16*)s + 0x78;
                r.y += 0xE;
                if (g->tally[2] < *(u16*)(t + 2) || g->tally[3] < *(u16*)(t + 6)) {
                    if (++g->tally[7] >= 6) {
                        g->tally[7] = 0;
                        if (g->tally[2] < *(u16*)(t + 2)) {
                            (g->tally[2])++;
                        }
                        if (g->tally[3] < *(u16*)(t + 6)) {
                            (g->tally[3])++;
                        }
                    }
                }
                {
                    MenuState* g = MS;

                    sprintf(buf, D_8005C57C, g->tally[2]);
                    Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, *(u16*)(s + 0xA));
                    r.x = *(u16*)s + 0xAA;
                    sprintf(buf, D_8005C57C, g->tally[3]);
                    Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, *(u16*)(s + 0xA));
                }
            }
            {
                MenuState* g = MS;

                if (g->tally[0] == t[0] && g->tally[1] == t[4] && g->tally[2] == *(u16*)(t + 2) &&
                    g->tally[3] == *(u16*)(t + 6)) {
                    r.x = *(u16*)s + 0x78;
                    r.y += 0xE;
                    if (g->tally[4] < t[1] || g->tally[5] < t[5]) {
                        if (++g->tally[7] >= 6) {
                            g->tally[7] = 0;
                            if (g->tally[4] < t[1]) {
                                (g->tally[4])++;
                            }
                            if (g->tally[5] < t[5]) {
                                (g->tally[5])++;
                            }
                        }
                    }
                    {
                        MenuState* g = MS;

                        sprintf(buf, D_8005C57C, g->tally[4]);
                        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, *(u16*)(s + 0xA));
                        r.x = *(u16*)s + 0xAA;
                        sprintf(buf, D_8005C57C, g->tally[5]);
                        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, *(u16*)(s + 0xA));
                    }
                }
            }
        }
    }
    return 1;
}

// Menu lines with counters: label 0x605 and rank (Rank_NameStrId), then counters MS->tally[16], [17], [18] that grow by
// one every 6 frames (tallyTimer) to gSave.qualified, wins[0] (wins by capture) and wins[1] (by quota): line 0x5E6 +
// the first counter, and when it has finished — label 0x5ED with the second, and then 0x5EE with the third ("%02d")
// Рядки меню з лічильниками: підпис 0x605 і звання (Rank_NameStrId), далі лічильники MS->tally[16], [17], [18], які по
// одному на кожні 6 кадрів (tallyTimer) доростають до gSave.qualified, wins[0] (перемоги захопленням) і wins[1] (за
// нормою): рядок 0x5E6 + перший лічильник, а коли він дійшов до кінця — підпис 0x5ED із другим, а потім 0x5EE із третім
// ("%02d")
s32 Career_DrawRank(u8* m, u8* p) {
    u8* s = p + 0x10;
    u32* font;
    Rect16 r;
    char buf[0x80];

    {
        u8* fonts = D_8009CFC8;
        MenuState* g = &gMenuState;
        s8* t;

        font = (u32*)(fonts + (g->otLayer * 4 + 4));
        gFonts[gMenuFontSlots[0]].clut = 0;
        r.x = *(u16*)(p + 0x10) + 0xA;
        r.y = *(u16*)(s + 2);
        r.w = *(u16*)(s + 4);
        r.h = *(u16*)(s + 6);
        Font_DrawStrId(gMenuFontSlots[0], 0x605, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        t = (s8*)&gSave;
        r.x += 0xA0;
        Font_DrawStrId(gMenuFontSlots[0], (s16)Rank_NameStrId(((SaveData*)t)->rank, ((SaveData*)t)->mode), &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        if (g->tally[16] < ((SaveData*)t)->qualified) {
            if (++g->tallyTimer >= 6) {
                g->tallyTimer = 0;
                (g->tally[16])++;
            }
        }
    }
    r.x = *(u16*)s + 0xA;
    r.y += 0xE;
    {
        MenuState* g = &gMenuState;
        u8* t;

        Font_DrawStrId(gMenuFontSlots[0], (s16)((u16)g->tally[16] + 0x5E6), &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
        t = (u8*)&gSave;
        if (g->tally[16] == ((SaveData*)t)->qualified) {
            if (g->tally[17] < ((SaveData*)t)->wins[0]) {
                if (++g->tallyTimer >= 6) {
                    g->tallyTimer = 0;
                    (g->tally[17])++;
                }
            }
            r.y += 0xE;
            Font_DrawStrId(gMenuFontSlots[0], 0x5ED, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
            {
                MenuState* g = &gMenuState;
                u8* t;

                r.x += 0xA0;
                sprintf(buf, D_8005C57C, g->tally[17]);
                Font_DrawStr(gMenuFontSlots[0], buf, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
                t = (u8*)&gSave;
                if (g->tally[16] == ((SaveData*)t)->qualified && g->tally[17] == ((SaveData*)t)->wins[0]) {
                    if (g->tally[18] < ((SaveData*)t)->wins[1]) {
                        if (++g->tallyTimer >= 6) {
                            g->tallyTimer = 0;
                            (g->tally[18])++;
                        }
                    }
                    r.x = *(u16*)s + 0xA;
                    r.y += 0xE;
                    {
                        MenuState* g = &gMenuState;

                        Font_DrawStrId(gMenuFontSlots[0], 0x5EE, &r, (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4)),
                                      *(s32*)(s + 0xC), *(u16*)(s + 0xA));
                        r.x += 0xA0;
                        sprintf(buf, D_8005C57C, g->tally[18]);
                        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, *(s32*)(s + 0xC), *(u16*)(s + 0xA));
                    }
                }
            }
        }
    }
    return 1;
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005C57C);

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005C584);

#ifdef NON_MATCHING
// Profile_Draw (F, 2026-10-28, via Ghidra): 66 structural differences out of 466 — register allocation: in the original
// gPlayerRecs is in s0 (ours recomputes it), and in the icon loop gap, dx, dy and &f are in s-registers, while ours has
// the jump table address there;
// 2026-12-13: FrameF4 moved out from under #ifdef MemCard_DrawMessage — the draft now compiles on its own: 431 (213
// aligned); tried line order, variables for 0xAA and gSave, pointers to the frame, permuter for 15 min
// The icon frame is FrameF4 (defined above, in MemCard_DrawMessage)
// Checked against asm 2026-12-14: the logic matches.
// Profile_Draw (F, 2026-10-28, з Ghidra): 66 структурних розбіжностей з 466 — розподіл регістрів: в оригіналі
// gPlayerRecs у s0 (у нас перераховується), а в циклі значків у s-регістрах gap, dx, dy і &f, тоді як у нас адреса
// таблиці переходів;
// 2026-12-13: FrameF4 винесено з-під #ifdef MemCard_DrawMessage — тепер чернетка компілюється окремо: 431 (вирівняних
// 213); пробував порядок рядків, змінні для 0xAA і gSave, покажчики на рамку, permuter 15 хв
// Рамка значка — FrameF4 (визначено вище, у MemCard_DrawMessage)
// Звірено з asm 2026-12-14: логіка збігається.

// Level of weapon i (nibble i of field rec.d of the first player; outside 0–7 — 0)
// Рівень зброї i (тетрада i поля rec.d першого гравця; поза 0–7 — 0)
#define WEAPON_LV(i) ((i) < 8 ? ((u32)gPlayerRecs[0].rec.d >> ((i) * 4)) & 0xF : 0)

// Player profile screen: alias, gang, rank, bike, qualifications (gSave.qualified, out of 9), value
// gPlayerRecs[0].nitroStock (0x631 / 0x632 — singular or plural) and weapons with level; below — a row of icons of 9
// weapon kinds (bits rec.a) in frames, for the first six with a level — also a second «HALO» image and the level digit.
// Returns 1
// Екран профілю гравця: прізвисько, банда, звання, мотоцикл, кваліфікації (gSave.qualified, з 9), значення
// gPlayerRecs[0].nitroStock (0x631 / 0x632 — однина чи множина) і зброї з рівнем; нижче — рядок значків 9 видів зброї
// (біти rec.a) у рамках, для перших шести з рівнем — ще друга картинка «HALO» і цифра рівня. Повертає 1
s32 Profile_Draw(u16* a, u8* b) {
    char buf[0x80];
    Rect16 r[4];
    ImgDesc ic;
    ImgDesc ic2;
    FrameF4 f;
    PlayerRec* p;
    u8* s;
    u8* ot;
    s32 id;
    u8 n;
    s32 i;
    s32 gap;
    s32 dx;
    s32 dy;
    LineRect* in;
    LineRect* out;

    ot = D_8009CFC8 + (MS->otLayer * 4 + 4);
    p = gPlayerRecs;
    gFonts[gMenuFontSlots[0]].clut = 0;
    s = b + 0x10;
    r[0].x = *(u16*)s + 0x5F;
    r[0].y = *(u16*)(s + 2);
    r[0].w = *(u16*)(s + 4);
    r[0].h = *(u16*)(s + 6);
    *(u32*)(s + 0xC) = 0xFF00FF;
    r[1].x = 0x92;
    r[1].y = 0x37;
    r[1].w = 0xDC;
    r[1].h = 0x82;
    r[2].x = 0x1E;
    r[2].y = 0x37;
    r[2].w = 0x6B;
    r[2].h = 0x82;
    r[3].x = 0xAA;
    r[3].y = 0x37;
    r[3].w = 0x6E;
    r[3].h = 0x82;
    id = (s16)Alias_NameStrId(p->gang, p->alias);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDA, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    id = (s16)Gang_NameStrId(p->gang);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDB, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDC, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], Rank_NameStrId(gSave.rank, gSave.mode), &r[3], ot, 0xB9A096, 0);
    id = Bike_NameStrId(p->bike);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDD, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    sprintf(buf, "%1d/9", gSave.qualified);
    Font_DrawStrId(gMenuFontSlots[0], 0xDE, &r[2], ot, 0x286EB4, 0);
    Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0x630, &r[2], ot, 0x286EB4, 0);
    r[2].x = 200;
    r[3].x = 0xAA;
    sprintf(buf, "%1d", p->nitroStock);
    Font_DrawStrId(gMenuFontSlots[0], p->nitroStock == 1 ? 0x631 : 0x632, &r[2], ot, 0xB9A096, 0);
    Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    n = 0;
    r[2].x = 0x127;
    r[3].x = 0x109;
    for (i = 5; i >= 0; i--) {
        if (WEAPON_LV(i) != 0) {
            n++;
        }
    }
    sprintf(buf, "%1d", n);
    Font_DrawStrId(gMenuFontSlots[0], n == 1 ? 0x633 : 0x634, &r[2], ot, 0xB9A096, 0);
    Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    dx = 0;
    dy = 0;
    gap = 0xB;
    r[2].w = 0x200;
    r[2].x = 0;
    r[3].y += 0x14;
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDF, &r[2], ot, 0x286EB4, 2);
    ic.col = 0x1808080;
    ic2.col = 0x3808080;
    ic2.id = 0x4F4C4148; // "HALO"
    for (i = 0; i < 9; i++) {
        ic.x = (gap + 0x2E) * i + gap;
        ic.y = r[2].y + 0x14;
        if ((gPlayerRecs[0].rec.a >> i) & 1) {
            switch (i) {
                case 0:
                    ic.id = 0x4E414843; // "CHAN"
                    break;
                case 1:
                    ic.id = 0x42554C43; // "CLUB"
                    break;
                case 2:
                    ic.id = 0x45504950; // "PIPE"
                    break;
                case 3:
                    ic.id = 0x444F4F57; // "WOOD"
                    break;
                case 4:
                    ic.id = 0x4B48434E; // "NCHK"
                    break;
                case 5:
                    ic.id = 0x52414243; // "CBAR"
                    break;
                case 6:
                    ic.id = 0x444F5250; // "PROD"
                    break;
                case 7:
                    ic.id = 0x4E555453; // "STUN"
                    break;
                case 8:
                    ic.id = 0x59525053; // "SPRY"
                    break;
            }
            if (i < 6 && WEAPON_LV(i) != 0) {
                ic2.x = ic.x - dx;
                ic2.y = ic.y - dy;
                r[3].x = ic2.x + 0x24;
                r[3].y = ic2.y + 0x18;
                sprintf(buf, "%1d", WEAPON_LV(i));
                Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
                Img_DrawToOt(a, &ic, ot);
                Img_DrawToOt(a, &ic2, ot);
            } else {
                Img_DrawToOt(a, &ic, ot);
            }
        }
        f.flags = 1;
        in = &f.inner;
        out = &f.outer;
        in->f0 = 0;
        in->f2 = 1;
        in->f8 = ic.x - dx;
        in->f4 = 0x1E1414;
        in->fC = ic.x + 0x2E;
        in->fA = ic.y - dy;
        in->fE = ic.y + 0x20;
        out->f0 = 0;
        out->f2 = 0;
        out->f4 = 0x1E1414;
        out->f8 = ic.x - dx - 4;
        out->fA = ic.y - dy - 2;
        out->fC = ic.x + 0x32;
        out->fE = ic.y + 0x22;
        Prim_AddFrameF4((s32)a, (u8*)out, (u32*)ot);
    }
    return 1;
}

#undef WEAPON_LV
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Profile_Draw);
#endif


// Records table of track MS->recordTrack (entry D_80053A88, 0xB0 bytes): headers 0xE1–0xE5 and 8 rows — place, name,
// bike (Bike_NameStrId), time "min:s.hundredths" and marks 0xE6–0xE8
// Таблиця рекордів траси MS->recordTrack (запис D_80053A88, 0xB0 байтів): заголовки 0xE1–0xE5 і 8 рядків — місце, ім'я,
// мотоцикл (Bike_NameStrId), час "хв:с.соті" і позначки 0xE6–0xE8
s32 Records_Draw(u8* m, u8* p) {
    static const char zero[] = "00:00.00";
    static const char fmt[16] = "%02d:%02d.%02d"; // explicit size: after the string in rodata, alignment to 4 / явний розмір: за рядком у rodata вирівнювання на 4
    Rect16 hdr;
    char buf[0x80];
    Rect16 c[5];
    s32* fs = gMenuFontSlots;
    MenuState* g = &gMenuState;
    u32* font;
    BestTbl* rec;
    s32 col; // color of the name and bike (the same 0x286EB4 as for the time) / колір імені й мотоцикла (той самий 0x286EB4, що й у часу)
    s32 i;
    s32 t;
    s32 k;

    font = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4));
    gFonts[fs[2]].clut = 0;
    hdr.x = 0x1F;
    hdr.y = 0x3D;
    hdr.w = 0x1C2;
    hdr.h = 0x8D;
    c[1].x = 0x35;
    c[2].x = 0xBD;
    c[3].x = 0x154;
    c[4].x = 0x1A3;
    c[0].x = hdr.x;
    c[0].y = c[1].y = c[2].y = c[3].y = c[4].y = hdr.y + 0xE;
    c[0].w = c[1].w = c[2].w = c[3].w = c[4].w = 0x78;
    c[0].h = c[1].h = c[2].h = c[3].h = c[4].h = 0x78;
    hdr.y += 0xE;
    Font_DrawStrId(fs[2], 0xE1, &c[0], font, 0xB9A096, 0);
    Font_DrawStrId(fs[2], 0xE2, &c[1], font, 0xB9A096, 0);
    Font_DrawStrId(fs[2], 0xE3, &c[2], font, 0xB9A096, 0);
    Font_DrawStrId(fs[2], 0xE4, &c[3], font, 0xB9A096, 0);
    Font_DrawStrId(fs[2], 0xE5, &c[4], font, 0xB9A096, 0);
    col = 0x286EB4;
    k = (s8)g->recordTrack - 0x38;
    rec = (BestTbl*)D_80053A88 + k;
    for (i = 0; i < 8; i++) {
        s32* fs;

        c[0].y = c[1].y = c[2].y = c[3].y = c[4].y += 0xE;
        sprintf(buf, D_8005C584, i + 1);
        fs = gMenuFontSlots;
        Font_DrawStr(fs[2], buf, &c[0], font, 0xB9A096, 0);
        Font_DrawStr(fs[2], rec->rows[i].name, &c[1], font, col, 0);
        Font_DrawStrId(fs[2], Bike_NameStrId(rec->rows[i].bike), &c[2], font, col, 0);
        t = rec->rows[i].time;
        if (t == 9999) {
            sprintf(buf, zero);
        } else {
            sprintf(buf, fmt, t / 18000, t / 300 - t / 18000 * 60, t / 3 - t / 300 * 100);
        }
        Font_DrawStr(fs[2], buf, &c[3], font, 0x286EB4, 0);
        if (rec->rows[i].flagE6) {
            Font_DrawStrId(fs[2], 0xE6, &c[4], font, 0x286EB4, 0);
        }
        if (rec->rows[i].flagE7) {
            Font_DrawStrId(fs[2], 0xE7, &c[4], font, 0x286EB4, 0);
        }
        if (rec->rows[i].flagE8) {
            Font_DrawStrId(fs[2], 0xE8, &c[4], font, 0x286EB4, 0);
        }
    }
    return 1;
}

extern char D_80088CC0[];

// On-screen keyboard for name entry: a semi-transparent cursor frame (bottom-row buttons have their own width) and
// position D_80088DF0 in the name, 8 characters of name D_80088C84, grid D_80088C9C 4×9 (cursor in color 0x40ACFF) and
// the bottom-row buttons: two characters of D_80088CC0 and glyphs 0xE9–0xEB
// Екранна клавіатура введення імені: напівпрозора рамка курсора (кнопки нижнього рядка — своєї ширини) і позиції
// D_80088DF0 в імені, 8 символів імені D_80088C84, сітка D_80088C9C 4×9 (курсор — кольором 0x40ACFF) і кнопки нижнього
// рядка: два символи D_80088CC0 і гліфи 0xE9–0xEB
s32 NameEntry_DrawKeys(u8* m, u8* e) {
    char str[] = "A\0";
    Rect16 cur;
    Rect16 bar; // filled in but not drawn / заповнюється, але не малюється
    Rect16 name;
    Rect16 sel;
    Rect16 btn;
    Rect16 box; // rectangle of item e + 0x10 shifted by 0x5F; not used afterwards / прямокутник пункту e + 0x10 зі зсувом 0x5F; далі не використовується
    Rect16* r;
    MenuState* g;
    u32* font;
    u32* ot;
    PolyF4* p;
    s32 col;
    s32 i;
    s32 j;

    gFonts[gMenuFontSlots[0]].clut = 0;
    r = (Rect16*)(e + 0x10);
    box.x = r->x + 0x5F;
    box.y = r->y;
    box.w = r->w;
    box.h = r->h;
    cur.h = 0xE;
    name.h = 0xE;
    cur.w = 0x18;
    name.w = 0x18;
    bar.h = 0xE;
    name.x = 0xA0;
    bar.w = 0xD4;
    name.y = 0x39;
    bar.x = 0x96;
    bar.y = 0x39;
    cur.x = D_8009CCD4 * 0x18 + 0x94;
    cur.y = D_8009CCD8 * 0xE + 0x55;
    g = MS;
    font = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4));
    if (gDisp->primNext + 0x30 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x30);
    }
    p = (PolyF4*)gDisp->primNext;
    gDisp->primNext = (u8*)p + 0x30;
    ot = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 0x14));
    p->tag.len = 5;
    p->code = 0x28;
    RODATA_PAD(); // in the original TU 4 more zero bytes follow the string / у TU оригіналу після рядка ще 4 нульові байти
    if (D_8009CCD8 == 4) {
        sel.y = cur.y;
        sel.h = cur.h;
        switch (D_8009CCD4) {
            case 0:
            case 1:
                sel.x = 0x94;
                sel.w = 0x24;
                break;
            case 2:
                sel.w = 0x24;
                sel.x = 0xB8;
                break;
            case 3:
            case 4:
                sel.x = 0xDC;
                sel.w = 0x30;
                break;
            case 5:
            case 6:
                sel.w = 0x30;
                sel.x = 0x10C;
                break;
            case 7:
            case 8:
                sel.w = 0x30;
                sel.x = 0x13C;
                break;
        }
        sel.x += 1;
        sel.y -= 2;
        p->x0 = sel.x;
        p->y0 = sel.y;
        p->x1 = sel.x + sel.w;
        p->y1 = sel.y;
        p->x2 = sel.x;
        p->y2 = sel.y + sel.h;
        p->x3 = sel.x + sel.w;
        p->y3 = sel.y + sel.h;
    } else {
        cur.x += 1;
        cur.y -= 2;
        p->x0 = cur.x;
        p->y0 = cur.y;
        p->x1 = cur.x + 0x19;
        p->y1 = cur.y;
        p->x2 = cur.x;
        p->y2 = cur.y + 0xE;
        p->x3 = cur.x + 0x18;
        p->y3 = cur.y + 0xE;
    }
    p->r0 = 0x80;
    p->g0 = 0x80;
    p->b0 = 0xFF;
    SetSemiTrans(p, 1);
    AddPrim(ot, p);
    p++;
    name.x += 1;
    name.y -= 3;
    p->tag.len = 5;
    p->code = 0x28;
    p->x0 = name.x + D_80088DF0 * name.w;
    p->y0 = name.y;
    p->x1 = name.w + (name.x + D_80088DF0 * name.w);
    p->y1 = name.y;
    p->x2 = name.x + D_80088DF0 * name.w;
    p->y2 = name.y + name.h;
    p->x3 = name.w + (name.x + D_80088DF0 * name.w);
    p->y3 = name.y + name.h;
    p->r0 = 0x80;
    p->g0 = 0x80;
    p->b0 = 0xFF;
    SetSemiTrans(p, 1);
    AddPrim(ot, p);
    name.x -= 1;
    name.y += 3;
    for (i = 0; i < 8; i++) {
        str[0] = D_80088C84[i];
        Font_DrawStr(gMenuFontSlots[0], str, &name, font, 0xB9A096, 2);
        name.x += name.w;
    }
    for (i = 0; i < 4; i++) {
        cur.y = i * 0xE + 0x55;
        for (j = 0; j < 9; j++) {
            str[0] = D_80088C9C[i * 9 + j];
            col = 0x606060;
            cur.x = j * 0x18 + 0x94;
            if (j == D_8009CCD4 && i == D_8009CCD8) {
                col = 0x40ACFF;
            }
            Font_DrawStr(gMenuFontSlots[0], str, &cur, font, col, 2);
        }
    }
    col = 0x606060;
    cur.x = 0x94;
    cur.y = 0x8D;
    btn.x = cur.x;
    btn.y = cur.y;
    btn.w = 0x24;
    btn.h = cur.h;
    str[0] = D_80088CC0[0];
    if ((D_8009CCD4 == 0 || D_8009CCD4 == 1) && D_8009CCD8 == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStr(gMenuFontSlots[0], str, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    str[0] = D_80088CC0[1];
    if (D_8009CCD4 == 2 && D_8009CCD8 == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStr(gMenuFontSlots[0], str, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    btn.w = 0x30;
    if ((D_8009CCD4 == 3 || D_8009CCD4 == 4) && D_8009CCD8 == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStrId(gMenuFontSlots[0], 0xE9, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    if ((D_8009CCD4 == 5 || D_8009CCD4 == 6) && D_8009CCD8 == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStrId(gMenuFontSlots[0], 0xEA, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    if ((D_8009CCD4 == 7 || D_8009CCD4 == 8) && D_8009CCD8 == 4) {
        col = 0xC4C4C4;
    }
    Font_DrawStrId(gMenuFontSlots[0], 0xEB, &btn, font, col, 2);
    RODATA_PAD(); // in the original TU the jump table of the next function is aligned to 8 / у TU оригіналу таблиця переходів наступної функції вирівняна на 8
    return 1;
}

s32 func_800758D4(s32 a, u8* b) {
    Rect16 r;
    Rect16* s;

    gFonts[gMenuFontSlots[0]].clut = 0;
    s = (Rect16*)(b + 0x10);
    r.x = s->x + 0x5F;
    r.y = s->y;
    r.w = s->w;
    r.h = s->h;
    return 1;
}

extern u32 D_80088DF4[];

// Menu item text box (+0x10 of the element): rectangle, string, flags and color for Font_DrawStrId
// Текстове поле пункту меню (+0x10 елемента): прямокутник, рядок, прапорці й колір для Font_DrawStrId
typedef struct {
    /* 0x0 */ Rect16 rect;
    /* 0x8 */ u16 label;
    /* 0xA */ u16 flags;
    /* 0xC */ s32 color;
} TextBox;

// Controls screen (menu item e): header — string 0xD3, then six lines «button icon D_80088DF4[k] + label 0xD4+k» with
// step 0xC. Note: the OT address is computed before the font clut reset, q.x is written before q.y — this way the
// instruction order matches the original
// Екран керування (пункт меню e): заголовок — рядок 0xD3, далі шість рядків «значок кнопки D_80088DF4[k] + підпис
// 0xD4+k» з кроком 0xC. Примітка: адресу OT рахують до скидання clut шрифту, q.x записують перед q.y — так порядок
// інструкцій збігається з оригіналом
s32 Controls_Draw(u16* a, u8* b) {
    TextBox* s = (TextBox*)(b + 0x10);
    u8* ot;
    Rect16 r;
    ImgDesc q;
    s32 i;

    ot = D_8009CFC8 + (MS->otLayer * 4 + 4);
    gFonts[gMenuFontSlots[2]].clut = 0;
    r.x = s->rect.x + 0x10;
    r.y = s->rect.y;
    r.w = s->rect.w;
    r.h = s->rect.h;
    Font_DrawStrId(gMenuFontSlots[0], 0xD3, &s->rect, (u32*)ot, 0xB9A096, 2);
    q.id = 300;
    q.col = 0x808080;
    r.y += 0xE;
    q.x = s->rect.x;
    q.y = r.y;
    for (i = 0xD4; i < 0xDA; i++) {
        q.id = D_80088DF4[i - 0xD4];
        Img_DrawToOt(a, &q, D_8009CFC8 + (MS->otLayer * 4 + 0x14));
        Font_DrawStrId(gMenuFontSlots[2], i, &r, (u32*)ot, s->color, s->flags);
        r.y += 0xC;
        q.y += 0xC;
    }
    return 1;
}

s32 func_80075AFC(s32 a, u8* b) {
    FontSlot* t = gFonts;
    s32* fs = gMenuFontSlots;
    Rect16 r;
    TextBox* s;
    MenuState* g;

    t[fs[2]].clut = 0;
    s = (TextBox*)(b + 0x10);
    r.x = s->rect.x;
    r.y = s->rect.y;
    r.w = s->rect.w;
    r.h = s->rect.h;
    r.y += 14;
    g = MS;
    Font_DrawStrId(fs[0], *Menu_LabelForId(s->label), &s->rect, (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4)), s->color, s->flags);
    return 1;
}

// Passes to Img_DrawToOt for item p the descriptor {identifier, color 0x808080, position pos} and OT D_8009CCE4 by
// layer p[0xC].
// Identifier: if func_80072100 for the current element gives 8 or -1 — «DG01»–«DG03» / «AN01»–«AN02» by byte 8 of the
// gPlayerRecs entry of player MS->player, otherwise «BAC1».
// The case 12 value is not visible in the comparison tree, but without it GCC builds a different tree
// Передає Img_DrawToOt для пункту p опис {ідентифікатор, колір 0x808080, позиція pos} і OT D_8009CCE4 за шаром p[0xC].
// Ідентифікатор: якщо func_80072100 для поточного елемента дає 8 чи -1 — «DG01»–«DG03» / «AN01»–«AN02» за байтом 8
// запису gPlayerRecs гравця MS->player, інакше «BAC1».
// Значення case 12 у дереві порівнянь не видно, але без нього GCC будує інше дерево
s32 func_80075BD0(u16* p, s32 b, u16* pos) {
    ImgDesc s;
    u8* ot;
    PlayerRec* t;

    ot = D_8009CCE4 + (((s8*)p)[0xC] * 4 + 0x1C);
    s.x = pos[0];
    s.y = pos[1];
    s.col = 0x808080;
    switch (func_80072100(*(u8* P32*)((u8*)p + 0x10) + *(s16*)((u8*)p + 4) * 0x78)) {
        default:
        case 12:
            s.id = 0x31434142;
            break;
        case 8:
        case -1:
            t = gPlayerRecs;
            switch (t[MS->player].padLayout) {
                default:
                case 0:
                    s.id = 0x31304744;
                    break;
                case 1:
                    s.id = 0x32304744;
                    break;
                case 2:
                    s.id = 0x33304744;
                    break;
                case 3:
                    s.id = 0x31304E41;
                    break;
                case 4:
                    s.id = 0x32304E41;
                    break;
            }
            break;
    }
    return Img_DrawToOt(p, &s, ot);
}

#ifdef NON_MATCHING
// Jukebox_Draw (F): table of five lines of menu gMenuDescs[31] (headers 0x616–0x618, lines 0x27/0x39/0x3A, note 0x3B).
// 2026-12-13 (wave 5): 175 → 12 aligned (14 differing). Direct gMenuDescs[31], gMenuFontSlots[2] and MS->songSelPos
// instead of variables menus/fs/g (loop.c hoists their addresses, the threshold drops, and &d2 stays in the loop in
// s0); ot/ot3/ot4 before the clut write (D_8009CFC8 is read once); saved before sel; r.x before r.w; Font_DrawStrId in
// each branch for 0x39/0x3A.
// Remaining: lui %hi(D_8009CFC8) in the prologue 3 instructions later and the order of lbu saved / lw gMenuDescs[31]
// before the first loop (sel before saved gives the right order, but i/sel/fs swap s-registers — 45)
// Checked against asm 2026-12-14: the logic matches.
// Jukebox_Draw (F): таблиця з п'яти рядків меню gMenuDescs[31] (заголовки 0x616–0x618, рядки 0x27/0x39/0x3A, примітка
// 0x3B).
// 2026-12-13 (хвиля 5): 175 → 12 вирівняних (14 розбіжних). Прямі gMenuDescs[31], gMenuFontSlots[2] і MS->songSelPos
// замість змінних menus/fs/g (loop.c виносить їхні адреси, поріг падає, і &d2 лишається в циклі в s0); ot/ot3/ot4 до
// запису clut (D_8009CFC8 читається раз); saved перед sel; r.x перед r.w; Font_DrawStrId у кожній гілці для 0x39/0x3A.
// Лишилося: lui %hi(D_8009CFC8) у пролозі на 3 інструкції пізніше і порядок lbu saved / lw gMenuDescs[31] перед першим
// циклом (sel перед saved дає правильний порядок, але i/sel/fs міняються s-регістрами — 45)
// Звірено з asm 2026-12-14: логіка збігається.
extern u8* P32 D_8009C52C;

// 2026-12-13 (wave 6): saved as u8/s16/u16/u32, sel before saved with u8, saved = MS->song — 14…262; hill climbing over
// 12 prologue lines (d1/g/s/ot/ot3/ot4/clut/r) — 14 with no improvement
// 2026-12-13 (хвиля 6): saved як u8/s16/u16/u32, sel перед saved з u8, saved = MS->song — 14…262; сходження по 12
// рядках прологу (d1/g/s/ot/ot3/ot4/clut/r) — 14 без поліпшень
// 2026-12-15: d1.x and saved after the OT pointers (order search) — 14 → 11: the rest is the scheduling of the
// gMenuDescs[31] loads before the song list loop.
// 2026-12-15: d1.x і saved після покажчиків OT (пошук порядку) — 14 → 11: решта — планування завантажень
// gMenuDescs[31] перед циклом списку пісень.
s32 Jukebox_Draw(u16* m, u8* e) {
    Rect16 r;
    ImgDesc d2;
    ImgDesc d1;
    u8* s;
    MenuState* g;
    u32* ot;
    u8* ot3;
    u8* ot4;
    s32 sel;
    s32 saved;
    s32 i;
    s16* str;

    d1.col = d2.col = 0x808080;
    g = MS;
    s = e + 0x10;
    ot = (u32*)(D_8009CFC8 + (g->otLayer * 4 + 4));
    ot3 = D_8009CFC8 + (g->otLayer * 4 + 0xC);
    ot4 = D_8009CFC8 + (g->otLayer * 4 + 0x10);
    d1.x = 0x1B;
    saved = g->song;
    gFonts[gMenuFontSlots[1]].clut = 0;
    r.y = *(s16*)(s + 2);
    r.h = *(s16*)(s + 6);
    r.x = *(s16*)(e + 0x10);
    r.w = 0x28;
    Font_DrawStrId(1, 0x616, &r, ot, 0xB9A096, 2);
    r.x = *(s16*)(e + 0x10) + 0x5F;
    r.w = 0xA0;
    Font_DrawStrId(1, 0x617, &r, ot, 0xB9A096, 2);
    r.x = *(s16*)(e + 0x10) + 0xFF;
    r.w = 0xDC;
    Font_DrawStrId(1, 0x618, &r, ot, 0xB9A096, 2);
    r.y += 0x14;
    sel = gMenuDescs[31]->sel;
    for (i = 0; i < MS->songSelPos; i++) {
        gMenuDescs[31]->sel = Menu_PrevItem(gMenuDescs[31]);
    }
    gFonts[gMenuFontSlots[2]].clut = 0;
    MS->menus[0] = gMenuDescs[31];
    for (i = 0; i < 5; i++) {
        MS->song = gMenuDescs[31]->items[gMenuDescs[31]->sel].id;
        r.x = *(s16*)s;
        r.w = 0x28;
        str = Menu_LabelForId(0x27);
        if (str != NULL) {
            d1.y = r.y - 3;
            if (sel == gMenuDescs[31]->sel) {
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0xA08C8C, 2);
                d1.id = 0x48544253;
                Img_DrawToOt(m, (u8*)&d1, ot4);
                d2.id = 0x5752414C;
                d2.x = 0xD;
                d2.y = r.y - 3;
                Img_DrawToOt(m, (u8*)&d2, ot3);
                d2.id = 0x57524152;
                d2.x = 0x44;
                d2.y = r.y - 3;
                Img_DrawToOt(m, (u8*)&d2, ot3);
            } else {
                d1.id = 0x4E544253;
                Img_DrawToOt(m, (u8*)&d1, ot4);
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0x286EB4, 2);
            }
        }
        r.x = *(s16*)s + 0x5F;
        r.w = 0xA0;
        str = Menu_LabelForId(0x39);
        if (str != NULL) {
            if (sel == gMenuDescs[31]->sel) {
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0xA08C8C, 2);
            } else {
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0x286EB4, 2);
            }
        }
        r.x = *(s16*)s + 0xFF;
        r.w = 0xDC;
        str = Menu_LabelForId(0x3A);
        if (str != NULL) {
            if (sel == gMenuDescs[31]->sel) {
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0xA08C8C, 2);
            } else {
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0x286EB4, 2);
            }
        }
        gMenuDescs[31]->sel = Menu_NextItem(gMenuDescs[31]);
        r.y += 0xE;
    }
    D_8009C52C[3] = sel;
    MS->song = saved;
    str = Menu_LabelForId(0x3B);
    if (str != NULL) {
        r.x = 0x2D;
        r.y = 0x96;
        r.w = 0x1AC;
        r.h = 0x50;
        Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0xA08C8C, 3);
    }
    MS->menus[0] = NULL;
    return 1;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Jukebox_Draw);
#endif

extern u8* P32 D_8009D3F0[];
extern u8 D_800897E4[];
extern u8 D_80089CA0[];
extern u8 D_80089CA4[];
extern u8 D_80089CA8[];
extern u8 D_80089CAC[];
extern u8 D_80089CB0[];
extern u8 D_80089CB4[];
extern u8 D_80089CB8[];
extern u8 D_80089CBC[];
extern u8 D_80089CC0[];
extern u8 D_80089CC4[];
extern u8 D_80089CC8[];

// Resets the menu resource tables: zeroes D_8009DDE0 and the loaded resource list D_800A0970 (counter D_8009D4DC),
// fills 59 pointers D_8009D3F0 with default values and clears flags 2|4|8 (including «loaded» and «loading») in 37
// entries of D_800897E4
// Скидає таблиці ресурсів меню: обнуляє D_8009DDE0 і список завантажених ресурсів D_800A0970 (лічильник D_8009D4DC),
// заповнює 59 вказівників D_8009D3F0 типовими значеннями і знімає прапорці 2|4|8 (зокрема «завантажено» і
// «завантажується») у 37 записах D_800897E4
void MenuRes_Reset(void) {
    s32 i;
    u8* e;

    Mem_Set32(D_8009DDE0, 0, 0x2A30);
    D_8009D4DC = 0;
    for (i = 99; i >= 0; i--) {
        D_800A0970[i] = 0;
    }
    for (i = 58; i >= 0; i--) {
        D_8009D3F0[i] = 0;
    }
    D_8009D3F0[3] = D_80089CBC;
    D_8009D3F0[7] = D_80089CA0;
    D_8009D3F0[8] = D_80089CA4;
    D_8009D3F0[27] = D_80089CC0;
    D_8009D3F0[24] = D_80089CA8;
    D_8009D3F0[38] = D_80089CA8;
    D_8009D3F0[36] = D_80089CAC;
    D_8009D3F0[30] = D_80089CB0;
    D_8009D3F0[32] = D_80089CB4;
    D_8009D3F0[34] = D_80089CB8;
    D_8009D3F0[49] = D_80089CC4;
    D_8009D3F0[10] = D_80089CC8;
    D_8009D3F0[13] = D_80089CC8;
    D_8009D3F0[14] = D_80089CC8;
    D_8009D3F0[17] = D_80089CC8;
    D_8009D3F0[18] = D_80089CC8;
    D_8009D3F0[23] = D_80089CC8;
    D_8009D3F0[28] = D_80089CC8;
    D_8009D3F0[37] = D_80089CC8;
    for (i = 0, e = D_800897E4; i < 37; i++, e += 0x20) {
        *(u16*)e &= 0xFFF1;
    }
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005C618);

#ifdef NON_MATCHING
// MenuTex_Register (F): 459 structural differences (2026-10-29, via Ghidra). Part of them is only a shift of the
// overlay data addresses (our function is shorter, and the D_800892xx tables «drift»). Real ones: flags 0xD0x00000 are
// reloaded in the original for each image (ours loop.c hoists into a register), x/y are written after w (ours earlier,
// as constants), u/v in Tex_RegVram. The field order matches: blk, file (read from p+4 after writing blk), flags, id,
// w, x, y, h.
// Checked against asm 2026-12-14: the logic matches (the extra andi 0xFF in the original are byte masks in SWAP16, the
// result is the same).
// MenuTex_Register (F): 459 структурних розбіжностей (2026-10-29, з Ghidra). Частина — лише зсув адрес даних оверлея
// (наша функція коротша, і таблиці D_800892xx «їдуть»). Реальні: прапорці 0xD0x00000 в оригіналі завантажуються заново
// на кожну картинку (у нас loop.c виносить у регістр), x/y записуються після w (у нас — раніше як сталі), u/v у
// Tex_RegVram. Порядок полів збігається: blk, file (читається з p+4 після запису blk), flags, id, w, x, y, h.
// Звірено з asm 2026-12-14: логіка збігається (зайві andi 0xFF в оригіналі — маски байтів у SWAP16, результат той
// самий).
extern s32 D_800892BC[];
extern s32 D_800892C4[];
extern s32 D_800892D8[];
extern s32 D_800892E8[];
extern s32 D_800892F8[];
extern s32 D_800892FC[];
extern s32 D_8008932C[];
extern s32 D_80089388[];
extern s32 D_800893BC[];
extern s32 D_800893DC[];
extern s32 D_80089404[];
extern s32 D_8008942C[];
extern s32 D_80089454[];
extern s32 D_8008947C[];
extern s32 D_800894D0[];
extern s32 D_800894E8[];
extern s32 D_80089508[];
extern s32 D_80089520[];
extern s32 D_8008954C[];
extern s32 D_80089560[];
extern s32 D_80089574[];
extern s32 D_80089588[];
extern s32 D_800895B8[];
extern s32 D_8008969C[];

// Big-endian byte order (menu files)
// Порядок байтів big-endian (файли меню)
#define SWAP16(x) ((x) >> 8 | (x) << 8)
#define SWAP32(x) ((x) >> 24 | ((x) >> 8 & 0xFF00) | ((x) & 0xFF00) << 8 | (x) << 24)

// Registers image id (block blk of file file; width and height — big-endian u16 at +8/+10) in table D_8009DDE0: x =
// 0x200, y — VRAM row, flags fl
// Реєструє картинку id (блок blk файлу file; ширина й висота — big-endian u16 на +8/+10) у таблиці D_8009DDE0: x =
// 0x200, y — рядок VRAM, прапорці fl
static inline void Tex_RegBlk(s32* tbl, s32 k, u8* blk, u8* p, u32 fl, u16 y) {
    s32 i;
    TexLoad* d;

    for (i = 0; i < 300; i++) {
        if (D_80088E0C[i] == tbl[k]) {
            break;
        }
    }
    if (i != 300) {
        d = (TexLoad*)(D_8009DDE0 + i * 0x24);
        d->blk = blk;
        d->file = *(u8* P32*)(p + 4);
        d->flags = fl;
        d->id = tbl[k];
        d->w = SWAP16(*(u16*)(blk + 8));
        d->x = 0x200;
        d->y = y;
        d->h = SWAP16(*(u16*)(blk + 10));
    }
}

// Registers image id that is already in VRAM (rectangle from MenuPic_VramPos), with texture page and u/v
// Реєструє картинку id, що вже лежить у VRAM (прямокутник із MenuPic_VramPos), зі сторінкою текстури й u/v
static inline void Tex_RegVram(s32 id) {
    s32 i;
    TexLoad* d;
    u16* q;

    for (i = 0; i < 300; i++) {
        if (D_80088E0C[i] == id) {
            break;
        }
    }
    if (i != 300) {
        d = (TexLoad*)(D_8009DDE0 + i * 0x24);
        d->blk = NULL;
        d->file = NULL;
        d->flags = 0xC0200002;
        d->id = id;
        q = (u16*)MenuPic_VramPos(id, 0);
        d->tpage = (s16)(q[1] & 0x100) >> 4 | (q[0] & 0x3FF) >> 6 | 0x100 | (q[1] & 0x200) << 2;
        d->u = (s16)q[0] % 64;
        d->v = (s16)q[1] % 256;
        d->clut = 0;
        d->x = q[0];
        d->y = q[1];
        d->w = q[2];
        d->h = q[3];
    }
}

// n images of file p+4 (blocks follow each other, length — big-endian word +4) with names tbl[0..n)
// n картинок файлу p+4 (блоки йдуть підряд, довжина — big-endian слово +4) з іменами tbl[0..n)
#define TEX_FILE(tbl, n, fl, y)                                     \
    {                                                               \
        blk = *(u8* P32*)(p + 4);                                       \
        for (k = 0; k < (n); k++) {                                 \
            if (k != 0) {                                           \
                x = *(u32*)(blk + 4);                               \
                blk += SWAP32(x);                                   \
            }                                                       \
            Tex_RegBlk(tbl, k, blk, p, fl, y);         \
        }                                                           \
    }

// Registers the images of menu file p (kind p[3]: 0..0x17) in texture table D_8009DDE0 using the name lists D_800892xx;
// for some kinds adds images that are already in VRAM ('SPLH', D_800892BC, D_800892C4)
// Реєструє картинки файлу меню p (вид p[3]: 0..0x17) у таблиці текстур D_8009DDE0 за списками імен D_800892xx; для
// деяких видів додає картинки, що вже лежать у VRAM ('SPLH', D_800892BC, D_800892C4)
void MenuTex_Register(u8* p) {
    s32 k;
    u8* blk;
    u32 x;

    switch (p[3]) {
    case 0:
        TEX_FILE(D_800892D8, 4, 0xD0200000, 0);
        Tex_RegVram(0x484C5053);
        break;
    case 1:
        TEX_FILE(D_800892BC, 2, 0xD0200000, 0);
        break;
    case 2:
        TEX_FILE(D_800892E8, 4, 0xD0200000, 0);
        for (k = 0; k < 2; k++) {
            Tex_RegVram(D_800892BC[k]);
        }
        break;
    case 3:
        TEX_FILE(D_800892F8, 1, 0xD0200000, 0);
        break;
    case 4:
        TEX_FILE(D_800892FC, 12, 0xD0200000, 0);
        for (k = 0; k < 5; k++) {
            Tex_RegVram(D_800892C4[k]);
        }
        break;
    case 5:
        TEX_FILE(D_8008932C, 0x17, 0xD0800000, 0x1E0);
        break;
    case 6:
        blk = *(u8* P32*)(p + 4);
        {
            s32 i;
            TexLoad* d;

            for (i = 0; i < 300; i++) {
                if (D_80088E0C[i] == 0x524C5443) {
                    break;
                }
            }
            if (i != 300) {
                d = (TexLoad*)(D_8009DDE0 + i * 0x24);
                d->blk = blk;
                d->id = 0x524C5443;
                d->flags = 0xD0800000;
                d->file = *(u8* P32*)(p + 4);
                d->w = SWAP16(*(u16*)(blk + 8));
                d->x = 0x200;
                d->y = 0x1E0;
                d->h = SWAP16(*(u16*)(blk + 10));
            }
        }
        break;
    case 7:
        TEX_FILE(D_80089388, 0xD, 0xD0400000, 0x100);
        break;
    case 8:
        TEX_FILE(D_800893BC, 8, 0xD0400000, 0x100);
        break;
    case 9:
        TEX_FILE(D_800893DC, 10, 0xD0400000, 0x100);
        break;
    case 10:
        TEX_FILE(D_80089404, 10, 0xD0400000, 0x100);
        break;
    case 11:
        TEX_FILE(D_8008942C, 10, 0xD0400000, 0x100);
        break;
    case 12:
        TEX_FILE(D_80089454, 10, 0xD0400000, 0x100);
        break;
    case 13:
        TEX_FILE(D_8008947C, 0x15, 0xD0400000, 0x100);
        break;
    case 14:
        TEX_FILE(D_800894D0, 6, 0xD0400000, 0x100);
        break;
    case 15:
        TEX_FILE(D_80089520, 0xB, 0xD0400000, 0x100);
        break;
    case 16:
        TEX_FILE(D_8008954C, 5, 0xD0400000, 0x100);
        break;
    case 17:
        TEX_FILE(D_80089560, 5, 0xD0400000, 0x100);
        break;
    case 18:
        TEX_FILE(D_80089574, 5, 0xD0400000, 0x100);
        break;
    case 19:
        TEX_FILE(D_800894E8, 8, 0xD0400000, 0x100);
        break;
    case 20:
        TEX_FILE(D_80089508, 6, 0xD0400000, 0x100);
        break;
    case 21:
        TEX_FILE(D_80089588, 0xC, 0xD0400000, 0x100);
        break;
    case 22:
        TEX_FILE(D_800895B8, 0x39, 0xD0400000, 0x100);
        break;
    case 23:
        TEX_FILE(D_8008969C, 0x24, 0xD0400000, 0x100);
        break;
    }
}
#undef SWAP16
#undef SWAP32
#undef TEX_FILE
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", MenuTex_Register);
#endif

void func_800781A8(s32 a, s32 b, u8* p) {
    if (*(u16*)p & 8) {
        File_CloseFd(*(s32*)(p + 0x18));
        *(s32*)(p + 0x18) = -1;
        *(u16*)p = (*(u16*)p | 4) & 0xFFF7;
        switch (p[2]) {
        case 1:
            MenuTex_LoadFile(p);
            break;
        case 2:
            MenuTex_Register(p);
            break;
        case 3:
            MenuFont_Attach(p);
            break;
        case 4:
            StrFile_Attach(p);
            break;
        }
        if (*(u16*)p & 0x400) {
            D_800A0970[D_8009D4DC++] = p;
        }
    }
}

// Menu resource from table D_800897E4 (37 entries of 0x20 bytes)
// Ресурс меню з таблиці D_800897E4 (37 записів по 0x20 байтів)
typedef struct {
    /* 0x00 */ u16 flags; // 1 — buffer not from the heap, 4 — loaded, 8 — loading, 0x100 — from the menu pool, 0x200 — wait, 0x1000 — permanent / 1 — буфер не з купи, 4 — завантажено, 8 — завантажується, 0x100 — з пулу меню, 0x200 — чекати, 0x1000 — постійний
    /* 0x02 */ u8 type;
    /* 0x03 */ u8 sub;
    /* 0x04 */ void* P32 data;
    /* 0x08 */ char name[0x10];
    /* 0x18 */ s32 fd;
    /* 0x1C */ u32 size;
} MenuResEnt;

#ifdef NON_MATCHING
// MenuRes_Load (F): 78 structural differences (2026-10-28, via Ghidra). The main one: in 9 copies of the inlined
// MenuTex_Unhide the original does not hoist the D_8009DDE0 address and constant 0xEFFFFFFF out of the loop (our GCC
// does); ids as a moving pointer gave 267→98, pool fields MenuState.pool/poolLeft (re-read after writing e->data) — 81.
// Also: the shared tail `e->flags &= ~8` after the StrmCmd_Push retry (the original merges only sh) and the place of `r
// = 0`.
// Checked against asm 2026-12-14: the logic matches.
// MenuRes_Load (F): 78 структурних розбіжностей (2026-10-28, з Ghidra). Головне — у 9 копіях вбудованого MenuTex_Unhide
// оригінал не виносить адресу D_8009DDE0 і сталу 0xEFFFFFFF з циклу (наш GCC виносить); ids як рухомий покажчик дав
// 267→98, поля пулу MenuState.pool/poolLeft (перечитування після запису e->data) — 81. Ще: спільний хвіст `e->flags &=
// ~8` після повтору StrmCmd_Push (оригінал зливає лише sh) і місце `r = 0`.
// Звірено з asm 2026-12-14: логіка збігається.
extern s32 D_800892C4[];
extern s32 D_800892FC[];
extern s32 D_800893BC[];
extern s32 D_800894D0[];
extern s32 D_800895B8[];
extern s32 D_8008969C[];
void MenuStrm_Init(void);
s32 StrmCmd_Push(StreamReq* r);

// Clears bit 0x10000000 in the D_8009DDE0 entries for n images with identifiers ids (if they are in D_80088E0C)
// Знімає біт 0x10000000 із записів D_8009DDE0 для n картинок з ідентифікаторами ids (якщо такі є в D_80088E0C)
static inline void MenuTex_Unhide(s32* ids, s32 n) {
    s32 i;
    s32 k;

    for (i = 0; i < n; i++, ids++) {
        for (k = 0; k < 300; k++) {
            if (D_80088E0C[k] == *ids) {
                break;
            }
        }
        if (k != 300) {
            ((TexLoad*)(D_8009DDE0 + k * 0x24))->flags &= ~0x10000000;
        }
    }
}

// Loads resource i from D_800897E4 (0 — number outside the table): nothing if it is already loaded or loading; type 5 —
// menu sound (MenuStrm_Init), 6 — nothing; for type 2 (backgrounds), by subtype, first unhides the needed images and
// unloads the previous background (MS->bgMain / bgAlt). Opens «DATA\FE\<name>», takes a buffer from the menu pool (flag
// 0x100) or from the heap and queues an asynchronous read with callback func_800781A8; with flag 0x200 or b waits for
// the CD
// Завантажує ресурс i з D_800897E4 (0 — номер поза таблицею): нічого, якщо він уже завантажений чи завантажується; тип
// 5 — звук меню (MenuStrm_Init), 6 — нічого; для типу 2 (фони) за підтипом спершу відкриває потрібні картинки й
// вивантажує попередній фон (MS->bgMain / bgAlt). Відкриває «DATA\FE\<ім'я>», бере буфер із пулу меню (прапорець 0x100)
// чи з купи й ставить асинхронне читання з колбеком func_800781A8; з прапорцем 0x200 чи b чекає CD
s32 MenuRes_Load(s16 i, s32 b) {
    StreamReq q;
    char path[0x80];
    MenuResEnt* e;
    s32 r = 1;
    s32 size = 0;
    s32 fd;
    s32 res;

    if (i < 37) {
        e = &((MenuResEnt*)D_800897E4)[i];
        if (e->flags & 0xE) {
            goto end;
        }
        switch (e->type) {
            case 5:
                MenuStrm_Init();
                MS->musicOn = 1;
                e->flags |= 4;
                goto end;
            case 6:
                goto end;
            case 2:
                switch (e->sub) {
                    case 0x16:
                        if (MS->bgMain == 0x17) {
                            MenuTex_Unhide(D_8008969C, 0x24);
                            MenuRes_Unload(0xF, 1);
                        } else if (MS->bgMain == 4) {
                            MenuTex_Unhide(D_800892C4, 5);
                            MenuTex_Unhide(D_800892FC, 0xC);
                            MenuRes_Unload(8, 1);
                        }
                        MS->bgMain = 0x16;
                        size = 250000;
                        break;
                    case 0x17:
                        if (MS->bgMain == 0x16) {
                            MenuTex_Unhide(D_800895B8, 0x39);
                            MenuRes_Unload(0x10, 1);
                        } else if (MS->bgMain == 4) {
                            MenuTex_Unhide(D_800892C4, 5);
                            MenuTex_Unhide(D_800892FC, 0xC);
                            MenuRes_Unload(8, 1);
                        }
                        MS->bgMain = 0x17;
                        size = 250000;
                        break;
                    case 4:
                        if (MS->bgMain == 0x16) {
                            MenuTex_Unhide(D_800895B8, 0x39);
                            MenuRes_Unload(0x10, 1);
                        } else if (MS->bgMain == 0x17) {
                            MenuTex_Unhide(D_8008969C, 0x24);
                            MenuRes_Unload(0xF, 1);
                        }
                        MS->bgMain = 4;
                        size = 250000;
                        break;
                    case 8:
                        if (MS->bgAlt == 0xE) {
                            MenuTex_Unhide(D_800894D0, 6);
                            MenuRes_Unload(0x13, 1);
                        }
                        MS->bgAlt = 8;
                        size = 50000;
                        break;
                    case 0xE:
                        if (MS->bgAlt == 8) {
                            MenuTex_Unhide(D_800893BC, 8);
                            MenuRes_Unload(0xC, 1);
                        }
                        MS->bgAlt = 0xE;
                        size = 50000;
                        break;
                }
                break;
        }
        sprintf(path, "%s%s", D_8005248C, e->name);
        fd = File_OpenOnDevice(path, gFileDevice);
        e->fd = fd;
        if (fd < 0) {
            goto end;
        }
        if (size != 0) {
            e->size = size;
        } else {
            e->size = File_SizeFd(fd);
        }
        if ((e->flags & 0x100) && e->size <= MS->poolLeft) {
            e->data = MS->pool;
            MS->poolLeft -= e->size;
            MS->pool += e->size;
            e->flags |= 1;
        } else {
            e->data = Mem_Alloc(e->size, 1);
        }
        if (e->data == NULL) {
            goto end;
        }
        Mem_Set32(&q, 0, 0x20);
        q.fd = e->fd;
        q.kind = 0x200;
        q.pos = 0;
        q.unkC = 0;
        q.buf = e->data;
        q.unk14 = (s32)e;
        q.cb = (void (*)(s32, s32, s32))func_800781A8;
        q.size = e->size;
        e->flags |= 8;
        res = StrmCmd_Push(&q);
        if (res == -100) {
            if (Cd_WaitIdle(2) != 0) {
                D_8005ACAC = 0;
                e->flags &= ~8;
            } else if (StrmCmd_Push(&q) == res) {
                e->flags &= ~8;
            } else {
                goto ok;
            }
        } else {
        ok:
            if ((e->flags & 0x200) || b != 0) {
                Cd_WaitIdle(2);
                D_8005ACAC = 0;
            }
        }
    } else {
        r = 0;
    }
end:
    return r;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", MenuRes_Load);
#endif

s32 func_80078BD8(s16* list, s32 b) {
    s32 r = 1;

    while (*list != -1 && r != 0) {
        if (MenuRes_Load(*list, b) == 0) {
            r = 0;
        }
        list++;
    }
    return r;
}

void MenuStrm_Free(void);
void MenuMusic_Stop(s32 reset);

// Frees the font in slot n (gMenuFontSlots[0][0..2]) and marks the slot empty
// Звільняє шрифт у слоті n (gMenuFontSlots[0][0..2]) і позначає слот порожнім
static inline void MenuRes_FreeFont(s32 n) {
    gFonts[gMenuFontSlots[n]].unk4 = NULL;
    Font_Free(gMenuFontSlots[n]);
    gMenuFontSlots[n] = -1;
}

// Unloads resource i from D_800897E4 (permanent ones, with flag 0x1000, only when force): waits for the CD, closes the
// file, frees the buffer and, depending on the type, resets the font, string table, menu music or stream. Returns 1
// Вивантажує ресурс i з D_800897E4 (постійні, з прапорцем 0x1000, — лише коли force): чекає CD, закриває файл, звільняє
// буфер і залежно від типу скидає шрифт, таблицю рядків, музику меню чи потік. Повертає 1
s32 MenuRes_Unload(s16 i, s32 force) {
    MenuResEnt* e;

    if (i < 37) {
        e = &((MenuResEnt*)D_800897E4)[i];
        if (force != 0 || !(e->flags & 0x1000)) {
            Cd_WaitIdle(2);
            *(volatile s32*)&D_8005ACAC = 0;
            if (e->fd != -1) {
                File_CloseFd(e->fd);
                e->fd = -1;
            }
            e->flags &= ~0xC;
            if (e->data != NULL) {
                if (!(e->flags & 1)) {
                    Mem_Free(e->data);
                }
                e->data = NULL;
                e->flags &= ~1;
            }
            switch (e->type) {
            case 1:
            case 2:
                break;
            case 5:
                MS->musicOn = 0;
                MenuStrm_Free();
                break;
            case 6:
                MenuMusic_Stop(1);
                break;
            case 3:
                switch (e->sub) {
                case 1:
                    MenuRes_FreeFont(0);
                    break;
                case 2:
                    MenuRes_FreeFont(2);
                    break;
                case 3:
                    MenuRes_FreeFont(1);
                    break;
                }
                break;
            case 4:
                D_8005AE78 = NULL;
                Font_FreeStrings();
                break;
            }
        }
    }
    return 1;
}

s32 func_80078E80(s16* list) {
    s32 r = 1;

    while (*list != -1 && r != 0) {
        r = MenuRes_Unload(*list, 0);
        list++;
    }
    return r;
}

void func_80078EF4(void) {
    s32 i;

    func_80022A1C(2);
    for (i = 0; i < 37; i++) {
        MenuRes_Unload(i, 1);
    }
    D_8008972C = 0;
}


// Menu background state in gMenuTexState: [2] — background kind, [3..6] — quadrant textures (top left, top right,
// bottom left, bottom right)
// Стан фону меню в gMenuTexState: [2] — вид фону, [3..6] — текстури чвертей (верхня ліва, верхня права, нижня ліва,
// нижня права)
#define BG_KIND (gMenuTexState[2])
#define BG_UL (gMenuTexState[3])
#define BG_UR (gMenuTexState[4])
#define BG_LL (gMenuTexState[5])
#define BG_LR (gMenuTexState[6])

// Background texture slot cur: if it holds neither find nor name, looks up find in D_80088E0C and queues the entry
// under name name
// Слот cur текстури фону: якщо в ньому ні find, ні name, шукає find у D_80088E0C і ставить запис у чергу під іменем
// name
#define TEX_FIND(cur, find, name)                                   \
    if ((cur) != (find) && (cur) != (name)) {                       \
        for (i = 0; i < 300; i++) {                                 \
            if (D_80088E0C[i] == (find)) {                          \
                break;                                              \
            }                                                       \
        }                                                           \
        if (i != 300) {                                             \
            e = (u32*)(D_8009DDE0 + i * 0x24);                      \
            *e &= ~0x20000000;                                      \
            r = AnimTex_Enqueue((u8*)e, name);                      \
            if (r == 1) {                                           \
                (cur) = (name);                                     \
            }                                                       \
        }                                                           \
    }

// The same, but a queue error ends parsing (the code is returned from the function)
// Те саме, але помилка черги завершує розбір (код повертається з функції)
#define TEX_SLOT(cur, find, name)                                   \
    TEX_FIND(cur, find, name)                                       \
    if (r != 1) {                                                   \
        break;                                                      \
    }

// Last slot; after success also stores background kind id
// Останній слот; після успіху запам'ятовує і вид фону id
#define TEX_LAST(name, id)                                          \
    TEX_FIND(BG_LR, name, name)                                     \
    if (r == 1) {                                                   \
        BG_KIND = id;                                               \
    }                                                               \
    break;

// Menu background by kind id (four quadrants: top and bottom, left and right): queues the needed textures via
// AnimTex_Enqueue; returns 1 or the queue error code
// Фон меню за видом id (чотири чверті: верхня й нижня ліва та права): ставить потрібні текстури в чергу
// AnimTex_Enqueue; повертає 1 або код помилки черги
s32 Menu_QueueBackground(s32 a, u32 id) {
    s32 r = 1;
    s32 i;
    u32* e;

    switch (id) {
    case 0x32304742:
    default:
        TEX_SLOT(BG_UL, 0x4C554742, 0x4C554742)
        TEX_SLOT(BG_UR, 0x52554742, 0x52554742)
        TEX_SLOT(BG_LL, 0x4C4C4742, 0x4C4C4742)
        TEX_LAST(0x524C4742, id)
    case 0x32434142:
        TEX_SLOT(BG_UL, 0x4C554742, 0x4C553242)
        TEX_SLOT(BG_UR, 0x52554742, 0x52553242)
        TEX_SLOT(BG_LL, 0x4C4C4742, 0x4C4C3242)
        if (BG_LR != 0x524C3242) {
            for (i = 0; i < 300; i++) {
                if (D_80088E0C[i] == 0x524C3242) {
                    break;
                }
            }
            if (i != 300) {
                e = (u32*)(D_8009DDE0 + i * 0x24);
                *e &= ~0x20000000;
                r = AnimTex_Enqueue((u8*)e, 0x524C3242);
                if (r == 1) {
                    // the BAC2 set is written only as a whole, when the last quadrant has been queued
                    // набір BAC2 записується лише цілим, коли стала в чергу остання чверть
                    s32* bg = gMenuTexState;

                    bg[3] = 0x4C553242;
                    bg[4] = 0x52553242;
                    bg[5] = 0x4C4C3242;
                    bg[6] = 0x524C3242;
                }
            }
        }
        if (r == 1) {
            BG_KIND = id;
        }
        break;
    case 0x484C5053:
        TEX_SLOT(BG_UL, 0x4C55474C, 0x4C55474C)
        TEX_SLOT(BG_UR, 0x5255474C, 0x5255474C)
        TEX_SLOT(BG_LL, 0x4C4C474C, 0x4C4C474C)
        TEX_LAST(0x524C474C, id)
    case 0x31304744:
        TEX_SLOT(BG_UL, 0x4C554742, 0x4C554742)
        TEX_SLOT(BG_UR, 0x52553144, 0x52553144)
        TEX_SLOT(BG_LL, 0x4C544744, 0x4C544744)
        TEX_LAST(0x524C3144, id)
    case 0x32304744:
        TEX_SLOT(BG_UL, 0x4C554742, 0x4C554742)
        TEX_SLOT(BG_UR, 0x52553244, 0x52553244)
        TEX_SLOT(BG_LL, 0x4C544744, 0x4C544744)
        TEX_LAST(0x524C3244, id)
    case 0x33304744:
        TEX_SLOT(BG_UL, 0x4C554742, 0x4C554742)
        TEX_SLOT(BG_UR, 0x52553344, 0x52553344)
        TEX_SLOT(BG_LL, 0x4C544744, 0x4C544744)
        TEX_LAST(0x524C3344, id)
    case 0x31304E41:
        TEX_SLOT(BG_UL, 0x4C554742, 0x4C554742)
        TEX_SLOT(BG_UR, 0x52553153, 0x52553153)
        TEX_SLOT(BG_LL, 0x4B485344, 0x4B485344)
        TEX_LAST(0x524C3153, id)
    case 0x32304E41:
        TEX_SLOT(BG_UL, 0x4C554742, 0x4C554742)
        TEX_SLOT(BG_UR, 0x52553253, 0x52553253)
        TEX_SLOT(BG_LL, 0x4B485344, 0x4B485344)
        TEX_LAST(0x524C3253, id)
    }
    return r;
}

// Texture of primitive p by the flags of word 0. Without 0x10000000 — nothing, returns 0. With 0x40000000 and the top
// bit, if not yet marked 0x20000000, — queues to D_8009C2F8 (kind 4, coordinates from MenuPic_VramPos, while there is
// room), marks 0x20000002 and computes tpage/u/v/clut in p+0x18..0x1E; returns 1. With 0x40000000 without the top bit —
// queue D_8009C3D0 (kind 3), returns 0. Otherwise, if not yet marked 0x20000000, — func_80065768; returns 1
// Текстура примітиву p за прапорцями слова 0. Без 0x10000000 — нічого, повертає 0. З 0x40000000 і старшим бітом, якщо
// ще не позначено 0x20000000, — ставить у чергу D_8009C2F8 (вид 4, координати з MenuPic_VramPos, поки є місце),
// позначає 0x20000002 і рахує tpage/u/v/clut у p+0x18..0x1E; повертає 1. З 0x40000000 без старшого біта — черга
// D_8009C3D0 (вид 3), повертає 0. Інакше, якщо ще не позначено 0x20000000, — func_80065768; повертає 1
s32 AnimTex_Enqueue(u8* p, s32 a) {
    s32 r = 1;
    u32 fl = *(u32*)p;
    s16* xy;

    if (!(fl & 0x10000000)) {
        r = 0;
    } else if (fl & 0x40000000) {
        if ((s32)fl < 0) {
            if (!(fl & 0x20000000)) {
                xy = MenuPic_VramPos(a, 0);
                if (D_8009C2F0 < 6) {
                    D_8009C2F8[D_8009C2F0].id = *(s32*)(p + 4);
                    D_8009C2F8[D_8009C2F0].kind = 4;
                    D_8009C2F8[D_8009C2F0].active = r;
                    D_8009C2F8[D_8009C2F0].frame = 0;
                    D_8009C2F8[D_8009C2F0].x = xy[0];
                    D_8009C2F8[D_8009C2F0].y = xy[1];
                    D_8009C2F0++;
                }
                *(u32*)p |= 0x20000002;
                *(u16*)(p + 0x1C) = 0x100 | (s16)(xy[1] & 0x100) >> 4 | (xy[0] & 0x3FF) >> 6 | (xy[1] & 0x200) << 2;
                *(u16*)(p + 0x18) = xy[0] % 64;
                *(u16*)(p + 0x1A) = xy[1] % 256;
                *(u16*)(p + 0x1E) = 0;
            }
        } else {
            xy = MenuPic_VramPos(a, 0);
            if (D_8009C2F4 < 6) {
                D_8009C3D0[D_8009C2F4].id = *(s32*)(p + 4);
                D_8009C3D0[D_8009C2F4].kind = 3;
                D_8009C3D0[D_8009C2F4].active = r;
                D_8009C3D0[D_8009C2F4].frame = 0;
                D_8009C3D0[D_8009C2F4].x = xy[0];
                D_8009C3D0[D_8009C2F4].y = xy[1];
                D_8009C2F4++;
            }
            r = 0;
        }
    } else if (!(fl & 0x20000000)) {
        func_80065768(p);
    }
    return r;
}

void func_8007A5EC(void) {
    Mem_Set8(gMenuTexState, 0, 0x20);
}

s32 func_8007A618(u32 id) {
    s32 r = 0;

    switch (id) {
        case 0x53414853:
        case 0x53414353:
        case 0x5341424A:
        case 0x53414848:
        case 0x53415243:
        case 0x53414F35:
        case 0x53415252:
        case 0x53415454:
            r = 1;
            break;
    }
    return r;
}

// NON_MATCHING: 23 structural differences — in three places cross-jumping keeps the later copy of the shared tail `ori
// …; beq; move v0,v1; j` (the original keeps the earlier one), hence an 8-byte shift; the permuter did not help
// NON_MATCHING: 23 структурні розбіжності — у трьох місцях cross-jumping лишає пізнішу копію спільного хвоста `ori …;
// beq; move v0,v1; j` (в оригіналі — ранішу), звідси зсув на 8 байтів; пермутатор не допоміг
#ifdef NON_MATCHING
// Checked against asm 2026-12-14: the logic matches.
// Звірено з asm 2026-12-14: логіка збігається.
extern s16 D_80089CCC[];
extern s16 D_80089CD4[];
extern s16 D_80089CDC[];
extern s16 D_80089CE4[];
extern s16 D_80089CEC[];
extern s16 D_80089CF4[];
extern s16 D_80089CFC[];
extern s16 D_80089D04[];
extern s16 D_80089D0C[];
extern s16 D_80089D14[];
extern s16 D_80089D1C[];
extern s16 D_80089D24[];
extern s16 D_80089D2C[];
extern s16 D_80089D34[];
extern s16 D_80089D3C[];
extern s16 D_80089D44[];
extern s16 D_80089D4C[];
extern s16 D_80089D54[];
extern s16 D_80089D5C[];
extern s16 D_80089D64[];
extern s16 D_80089D6C[];
extern s16 D_80089D74[];
extern s16 D_80089D7C[];
extern s16 D_80089D84[];
extern s16 D_80089D8C[];
extern s16 D_80089D94[];
extern s16 D_80089D9C[];
extern s16 D_80089DA4[];
extern s16 D_80089DAC[];
extern s16 D_80089DB4[];
extern s16 D_80089DBC[];
extern s16 D_80089DC4[];
extern s16 D_80089DCC[];
extern s16 D_80089DD4[];

// VRAM coordinates of image id (s16 entry) from tables D_80089CCC–D_80089DD4; unknown id — NULL
// Координати картинки id у VRAM (запис s16) з таблиць D_80089CCC–D_80089DD4; невідомий id — NULL
s16* MenuPic_VramPos(s32 a, s32 b) {
    s16* r = NULL;

    switch ((u32)a) {
    case 0x4E4E5442:
        r = D_80089CCC;
        break;
    case 0x484E5442:
        r = D_80089CD4;
        break;
    case 0x57414C42:
        r = D_80089CEC;
        break;
    case 0x57415242:
        r = D_80089CF4;
        break;
    case 0x4E544253:
        r = D_80089CDC;
        break;
    case 0x48544253:
        r = D_80089CE4;
        break;
    case 0x57524155:
        r = D_80089CFC;
        break;
    case 0x57524144:
        r = D_80089D04;
        break;
    case 0x5752414C:
        r = D_80089D0C;
        break;
    case 0x57524152:
        r = D_80089D14;
        break;
    case 0x31304744:
    case 0x31304E41:
    case 0x31434142:
    case 0x32304744:
    case 0x32304E41:
    case 0x32434142:
    case 0x33304744:
    case 0x484C5053:
        r = D_80089D24;
        break;
    case 0x4C553242:
    case 0x4C554742:
    case 0x4C55474C:
        r = D_80089D64;
        break;
    case 0x52553144:
    case 0x52553153:
    case 0x52553242:
    case 0x52553244:
    case 0x52553253:
    case 0x52553344:
    case 0x52554742:
    case 0x5255474C:
        r = D_80089D6C;
        break;
    case 0x4B485344:
    case 0x4C4C3242:
    case 0x4C4C4742:
    case 0x4C4C474C:
    case 0x4C544744:
        r = D_80089D74;
        break;
    case 0x524C3144:
    case 0x524C3153:
    case 0x524C3244:
    case 0x524C3253:
    case 0x524C3344:
    case 0x524C4742:
    case 0x524C474C:
        r = D_80089D7C;
        break;
    case 0x524C3242:
        r = D_80089D84;
        break;
    case 0x44414F4C:
    case 0x44455243:
    case 0x444B5257:
    case 0x44545342:
    case 0x454B554A:
    case 0x454D4954:
    case 0x45564153:
    case 0x45564946:
    case 0x4C474E53:
    case 0x4C49414A:
    case 0x4C554B53:
    case 0x4E49414D:
    case 0x4E54504F:
    case 0x504C564C:
    case 0x52414353:
    case 0x524C5443:
    case 0x524E4E57:
    case 0x52534F4C:
    case 0x53494F4E:
    case 0x53504152:
    case 0x53504F43:
    case 0x544C5352:
    case 0x544C554D:
    case 0x59505254:
        r = D_80089D1C;
        break;
    case 0x45525153:
        r = D_80089D34;
        break;
    case 0x47495254:
        r = D_80089D3C;
        break;
    case 0x4C435243:
        r = D_80089D44;
        break;
    case 0x585F504A:
        r = D_80089D4C;
        break;
    case 0x4455504A:
        r = D_80089D54;
        break;
    case 0x524C504A:
        r = D_80089D5C;
        break;
    case 0x4B48434E:
        r = D_80089D8C;
        break;
    case 0x42554C43:
        r = D_80089D94;
        break;
    case 0x444F4F57:
        r = D_80089D9C;
        break;
    case 0x52414243:
        r = D_80089DA4;
        break;
    case 0x4E414843:
        r = D_80089DAC;
        break;
    case 0x45504950:
        r = D_80089DB4;
        break;
    case 0x444F5250:
        r = D_80089DBC;
        break;
    case 0x4E555453:
        r = D_80089DC4;
        break;
    case 0x59525053:
        r = D_80089DCC;
        break;
    case 0x4F4C4148:
        r = D_80089DD4;
        break;
    case 0x31305345:
    case 0x32305345:
    case 0x33305345:
    case 0x34305345:
    case 0x35305345:
    case 0x36305345:
        r = D_80089D2C;
        break;
    case 0x30315346:
    case 0x30315353:
    case 0x30315542:
    case 0x30325346:
    case 0x30335346:
    case 0x30345346:
    case 0x30345353:
    case 0x30355346:
    case 0x30355353:
    case 0x30365346:
    case 0x3130424A:
    case 0x31304C4A:
    case 0x31304E57:
    case 0x31304F4C:
    case 0x31305053:
    case 0x31305250:
    case 0x31305257:
    case 0x31305346:
    case 0x31305353:
    case 0x31305450:
    case 0x31305542:
    case 0x31315346:
    case 0x31315353:
    case 0x31315542:
    case 0x31325346:
    case 0x31345346:
    case 0x31345353:
    case 0x31355346:
    case 0x31355353:
    case 0x31365346:
    case 0x31415053:
    case 0x31415243:
    case 0x31425053:
    case 0x31425243:
    case 0x3146414B:
    case 0x31504344:
    case 0x3150434B:
    case 0x31504F43:
    case 0x31524744:
    case 0x3152474B:
    case 0x31534544:
    case 0x31535053:
    case 0x31535243:
    case 0x31544C44:
    case 0x31544C4B:
    case 0x3230424A:
    case 0x32304C4A:
    case 0x32304E57:
    case 0x32304F4C:
    case 0x32305053:
    case 0x32305250:
    case 0x32305257:
    case 0x32305346:
    case 0x32305353:
    case 0x32305450:
    case 0x32305542:
    case 0x32315346:
    case 0x32315353:
    case 0x32325346:
    case 0x32345346:
    case 0x32345353:
    case 0x32355346:
    case 0x32355353:
    case 0x32365346:
    case 0x32415053:
    case 0x32415243:
    case 0x32425053:
    case 0x32425243:
    case 0x3246414B:
    case 0x32504344:
    case 0x3250434B:
    case 0x32504F43:
    case 0x32524744:
    case 0x3252474B:
    case 0x32534544:
    case 0x32535053:
    case 0x32535243:
    case 0x32544C44:
    case 0x32544C4B:
    case 0x3330424A:
    case 0x33304C4A:
    case 0x33304E57:
    case 0x33304F4C:
    case 0x33305250:
    case 0x33305257:
    case 0x33305346:
    case 0x33305353:
    case 0x33305542:
    case 0x33315346:
    case 0x33315353:
    case 0x33325346:
    case 0x33345346:
    case 0x33345353:
    case 0x33355346:
    case 0x33355353:
    case 0x33365346:
    case 0x33415053:
    case 0x33415243:
    case 0x33425053:
    case 0x33425243:
    case 0x3346414B:
    case 0x33504F43:
    case 0x33534544:
    case 0x33535053:
    case 0x33535243:
    case 0x3430424A:
    case 0x34304C4A:
    case 0x34304E57:
    case 0x34304F4C:
    case 0x34305250:
    case 0x34305257:
    case 0x34305346:
    case 0x34305353:
    case 0x34305542:
    case 0x34315346:
    case 0x34315353:
    case 0x34325346:
    case 0x34345346:
    case 0x34345353:
    case 0x34355346:
    case 0x34355353:
    case 0x34365346:
    case 0x3530424A:
    case 0x35304C4A:
    case 0x35304E57:
    case 0x35304F4C:
    case 0x35305250:
    case 0x35305257:
    case 0x35305346:
    case 0x35305353:
    case 0x35305542:
    case 0x35315346:
    case 0x35315353:
    case 0x35325346:
    case 0x35345346:
    case 0x35345353:
    case 0x35355346:
    case 0x35355353:
    case 0x3630424A:
    case 0x36304C4A:
    case 0x36305250:
    case 0x36305346:
    case 0x36305353:
    case 0x36305542:
    case 0x36315346:
    case 0x36315353:
    case 0x36325346:
    case 0x36345346:
    case 0x36345353:
    case 0x36355346:
    case 0x3730424A:
    case 0x37305346:
    case 0x37305353:
    case 0x37305542:
    case 0x37315346:
    case 0x37315353:
    case 0x37325346:
    case 0x37345346:
    case 0x37345353:
    case 0x37355346:
    case 0x3830424A:
    case 0x38305346:
    case 0x38305353:
    case 0x38305542:
    case 0x38315346:
    case 0x38315353:
    case 0x38325346:
    case 0x38335346:
    case 0x38335353:
    case 0x38345346:
    case 0x38345353:
    case 0x38355346:
    case 0x39305346:
    case 0x39305353:
    case 0x39305542:
    case 0x39315346:
    case 0x39325346:
    case 0x39335346:
    case 0x39335353:
    case 0x39345346:
    case 0x39345353:
    case 0x39355346:
    case 0x414B4C4A:
    case 0x44474E47:
    case 0x474C424A:
    case 0x474C4353:
    case 0x474C4848:
    case 0x474C4853:
    case 0x474C4E43:
    case 0x474C4F35:
    case 0x474C5243:
    case 0x474C5252:
    case 0x474C5454:
    case 0x474C5954:
    case 0x4B474E47:
    case 0x504C424A:
    case 0x504C5444:
    case 0x504C5447:
    case 0x53444C4A:
        r = D_80089D2C;
        break;
    }
    return r;
}
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", MenuPic_VramPos);
#endif

#ifdef NON_MATCHING
// Career_RaceSummary (F): 384 structural differences (2026-10-29, via Ghidra). The layout of all five switches, the
// choice of the award mode and the shared UPGRADE tail already match. The rest: in the «mode» block our GCC merges more
// tails `sb unk14; li 0x5F9; sh` (in the original sb stays in each case), so everything after is shifted by 5
// instructions; index i for Rand_Next() & 3 is in a3 in ours, in s1 in the original. Campaign fields —
// gSave.rank/course/qualified/awardStep (fields gSave.rank/awardStep).
// Checked against asm 2026-12-14: the logic matches (normalized comparison, selectively — jump tables by
// gSave.awardStep, nitro branches and line selection; the only difference is in merging identical tails).
// Career_RaceSummary (F): 384 структурні розбіжності (2026-10-29, з Ghidra). Розкладка всіх п'яти switch, вибір режиму
// нагород і спільний хвіст UPGRADE уже збігаються. Решта: у блоці «mode» наш GCC зливає більше хвостів `sb unk14; li
// 0x5F9; sh` (в оригіналі sb лишається в кожному case), тож далі все зсунуто на 5 інструкцій; індекс i для Rand_Next()
// & 3 у нас у a3, а в оригіналі в s1. Поля кампанії — gSave.rank/course/qualified/awardStep (поля
// gSave.rank/awardStep).
// Звірено з asm 2026-12-14: логіка збігається (нормалізоване порівняння, вибірково — таблиці переходів за
// gSave.awardStep, гілки нітро й вибір реплік; різниця лише в злитті однакових хвостів).
extern s32 D_80089DDC[];
extern s32 D_80089DF4[];
extern s32 D_80089E0C[];
extern s32 gNitroPack[]; // nitro pack by level («Nitro Pack!»; subtracted on «Lost Nitros!») / пакет нітро за рівнем («Nitro Pack!»; віднімається в разі «Lost Nitros!»)
extern s32 gNitroPack2[]; // second pack size / другий розмір пакета
extern s32 gNitroMinStock[]; // minimum stock at the level / мінімум запасу на рівні
extern s32 gNitroLowBonus[]; // extra if stock < 2 / добавка, якщо запас < 2
extern s32 gNitroCap[]; // stock limit («Nitro topped off!») / межа запасу («Nitro topped off!»)
extern s32 D_80089E9C[];
extern s32 D_80089EB4[];
extern s32 D_80089ECC[];
extern s32 D_80089EE4[];
extern s32 D_80089EFC[];
extern s32 D_80089F14[];
extern s32 D_80089F2C[];
extern s32 D_80089F44[][6];
extern s32 D_8008A0C4[];
extern s32 D_8008A0DC[];
extern s32 D_8008A0F4[];
extern s32 D_8008A10C[];
extern s32 D_8008A124[][6];
extern s32 D_8008A16C[][6];
extern s32 D_8008A1B4[][6];
extern s32 D_8008A1FC[][6];
extern s32 D_800893DC[];
extern s32 D_80089404[];
extern s32 D_8008942C[];
extern s32 D_80089454[];
extern s32 D_80089520[];
extern s32 D_80089574[];

// Win: marks track course as won (coursesWon) and counts qualifications at the level
// Перемога: позначає трасу course виграною (coursesWon) і рахує кваліфікації на рівні
#define COURSE_QUALIFY()                                                         \
    {                                                                            \
        gSave.coursesWon[gSave.course >> 3] |= 1 << (gSave.course & 7); \
        gSave.qualified++;                                                  \
    }

#define ME (&gPlayerRecs[0])
#define HAS(k) ((ME->rec.a >> (k)) & 1)
#define NIB(k) ((k) < 8 ? ((u32)ME->rec.d >> ((k) * 4)) & 0xF : 0)

// Raises level n (4 bits of rec.d) by ADD[gSave.rank], no higher than D_80089ECC[gSave.rank]; *out — the line (0x5F8 —
// new, 0x63A — upgraded, 0x63B — already maximum). ENT — the table entry with number n
// Підвищує рівень n (4 біти rec.d) на ADD[gSave.rank], не вище D_80089ECC[gSave.rank]; *out — репліка (0x5F8 — нове,
// 0x63A — покращено, 0x63B — уже найвищий). ENT — запис таблиці з номером n
#define UPGRADE(ENT, ADD, SUB)                     \
    {                                              \
        v = NIB(n);                                \
        v += ADD[gSave.rank];                 \
        mx = D_80089ECC[gSave.rank];          \
        if (v > mx) {                              \
            v = mx;                                \
            *out = 0x63B;                          \
        } else if (v - SUB[gSave.rank] > 0) { \
            *out = 0x63A;                          \
        } else {                                   \
            *out = 0x5F8;                          \
        }                                          \
        ME->rec.d &= ~(0xF << (ENT * 4));          \
        ME->rec.d |= (v & 0xF) << (ENT * 4);       \
        if (ME->rec.b == ENT) {                    \
            ME->rec.c = v;                         \
        }                                          \
    }




// Race summary in the Jail Break campaign (mode 0x20): updates the win and loss counters by place gPlayerRecs[0].place,
// computes the points (MS->bonus[0..2]), gives awards (award[0], award[1] — lines), moves to the next level and selects
// the line (+0x1C), entry (+0xAC) and result tag (+0xB0). Returns the next screen
// Підсумок гонки в кампанії Jail Break (режим 0x20): оновлює лічильники перемог і поразок за місцем
// gPlayerRecs[0].place, рахує очки (MS->bonus[0..2]), дає нагороди (award[0], award[1] — репліки), переводить на
// наступний рівень і вибирає репліку (+0x1C), запис (+0xAC) і тег результату (+0xB0). Повертає наступний екран
s32 Career_RaceSummary(void) {
    s32 ret;
    s32 mode;
    s32 res;
    s32 i;
    s32 k;
    s32 upg;
    s32 cop;
    s32 maxed;
    s32 r;
    s16 msg;
    u8* cnt;
    s16* out;
    s32 v;
    s32 n;
    s32 mx;

    ret = 10;
    mode = 0;
    upg = 0;
    cop = 0;
    maxed = 0;
    cnt = ME->unk18;
    gSave.unk2C[0] = cnt[1];
    gSave.unk2C[1] = cnt[5];
    for (i = 0; i < 1; i++) {
        if (!HAS(i) && i < 8 && (((u32)ME->rec.d >> (i * 4)) & 0xF)) {
            ME->rec.d &= ~(0xF << (i * 4));
        }
    }
    ME->rec.a = D_800D5758[0].rec.a;
    ME->rec.b = D_800D5758[0].rec.b;
    ME->rec.c = D_800D5758[0].rec.c;
    ME->rec.d = D_800D5758[0].rec.d;
    for (i = 0; i < 16; i++) {
        gSave.rec[i].a = D_800D5758[i + 2].rec.a;
        gSave.rec[i].b = D_800D5758[i + 2].rec.b;
        gSave.rec[i].c = D_800D5758[i + 2].rec.c;
        gSave.rec[i].d = D_800D5758[i + 2].rec.d;
    }
    Rand_Seed(((GetRCnt(0xF2000002) & 0xFF) * 0xCE9) >> 6);
    MS->line = 300;
    MS->resultTag = 300;
    MS->bonus[1] = 0;
    MS->bonus[0] = 0;
    MS->bonus[2] = 0;
    MS->award[0] = 0;
    MS->award[1] = 0;
    MS->msg = 0;
    switch (ME->place) {
    case 0xFB:
        res = 1;
        MS->bonus[0] = D_80089F44[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xF8:
        res = 1;
        MS->bonus[0] = D_80089F44[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xF9:
        res = 1;
        MS->bonus[0] = D_80089F44[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xFA:
        res = 2;
        MS->bonus[0] = D_8008A10C[gSave.rank];
        gSave.losses++;
        break;
    case 0xFC:
    case 0xFD:
    case 0xFF:
        res = 4;
        MS->bonus[0] = D_8008A0DC[gSave.rank];
        gSave.wrecked++;
        break;
    case 0xFE:
        res = 3;
        MS->bonus[0] = D_8008A0F4[gSave.rank];
        gSave.busted++;
        break;
    case 1:
        res = 1;
        MS->bonus[0] = D_80089F44[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 2:
        res = 1;
        MS->bonus[0] = D_80089F44[1][gSave.rank];
        gSave.wins[1]++;
        COURSE_QUALIFY();
        break;
    case 3:
        res = 1;
        MS->bonus[0] = D_80089F44[2][gSave.rank];
        gSave.wins[2]++;
        COURSE_QUALIFY();
        break;
    case 4 ... 16:
        res = 2;
        MS->bonus[0] = D_80089F44[ME->place - 1][gSave.rank];
        gSave.losses++;
        break;
    default:
        res = 2;
        MS->bonus[0] = D_8008A0C4[gSave.rank];
        gSave.losses++;
        break;
    }
    MS->bonus[0] += Rand_Next() % 9;
    MS->bonus[1] = (cnt[1] - D_80089F2C[gSave.rank] * cnt[5]) * D_80089EE4[gSave.rank] +
                (cnt[0] - D_80089F2C[gSave.rank] * cnt[4]) * D_80089EFC[gSave.rank] +
                (*(u16*)&cnt[2] - D_80089F2C[gSave.rank] * *(u16*)&cnt[6]) * D_80089F14[gSave.rank] + Rand_Next() % 9;
    if (MS->bonus[0] + MS->bonus[1] > 0) {
        MS->bonus[2] = MS->bonus[0] + MS->bonus[1];
    } else {
        MS->bonus[2] = 0;
    }
    if (ME->nitroStock < gNitroMinStock[gSave.rank]) {
        ME->nitroStock = gNitroMinStock[gSave.rank];
    }
    r = MS->bonus[2];
    if (r < 0x3F || res == 4 || res == 3) {
        // Bad race: no points, and for a crash or arrest the racer loses part of the progress
        // Погана гонка: очок немає, а за аварію чи арешт гонщик втрачає частину досягнутого
        mode = -1;
        MS->bonus[1] = 0;
        MS->bonus[2] = 0;
        if (gSave.awardStep > 0) {
            k = -1;
            for (i = 5; i >= 0; i--) {
                if (i < 8 && (((u32)ME->rec.d >> (i * 4)) & 0xF)) {
                    k = i;
                    break;
                }
            }
            if (res == 4) {
                if (ME->nitroStock > gNitroMinStock[gSave.rank]) {
                    if (ME->nitroStock > gNitroPack[gSave.rank]) {
                        ME->nitroStock -= gNitroPack[gSave.rank];
                    } else {
                        ME->nitroStock = gNitroMinStock[gSave.rank];
                    }
                    MS->award[0] = 0x5F5;
                }
            } else if (res == 3) {
                if (k >= 0) {
                    ME->rec.d &= ~(0xF << (k * 4));
                    if (ME->rec.b == k) {
                        ME->rec.c = 0;
                    }
                    MS->award[0] = 0x5F6;
                } else {
                    for (i = 8; i >= 0; i--) {
                        if (HAS(i)) {
                            ME->rec.a &= ~(1 << i);
                            ME->rec.b = 9;
                            ME->rec.c = 0;
                            MS->award[0] = 0x5F4;
                            break;
                        }
                    }
                }
            }
            gSave.awardStep--;
        }
    } else if (ME->place == 0xF8 || ME->place == 0xFB) {
        maxed = 1;
    } else if (r >= D_80089E0C[gSave.rank]) {
        if (res == 1) {
            mode = 1;
            upg = 1;
            cop = 0;
        } else {
            mode = 1;
            upg = 0;
            cop = 0;
        }
    } else if (r >= D_80089DF4[gSave.rank]) {
        mode = 1;
        if (ME->place < 10) {
            upg = 0;
            cop = 0;
            gSave.awardStep++;
        } else {
            mode = 0;
            upg = 0;
            cop = 1;
        }
    } else if (r >= D_80089DDC[gSave.rank] && ME->place <= 10) {
        mode = 0;
        upg = 0;
        cop = 1;
    } else {
        mode = 0;
        upg = 0;
        cop = 0;
    }
    out = &MS->award[0];
    if (maxed > 0) {
        if (gSave.rank == 1) {
            ME->nitroStock = 3;
        } else if (gSave.rank == 3) {
            ME->nitroStock = 6;
        }
        *out = 0x636;
    }
    if (cop > 0) {
        gSave.awardStep %= 8;
        switch (gSave.awardStep) {
        default:
        case 0:
            gSave.awardStep++;
        case 1:
            if (!HAS(D_8008A124[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << D_8008A124[ME->gang][gSave.rank];
                *out = 0x5F7;
                break;
            }
            gSave.awardStep++;
        case 2:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 3:
            gSave.awardStep++;
        case 4:
        case 5:
            if (!HAS(D_8008A16C[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << D_8008A16C[ME->gang][gSave.rank];
                *out = 0x5F7;
                break;
            }
            gSave.awardStep++;
        case 6:
        case 7:
            if (gNitroCap[gSave.rank] < ME->nitroStock) {
                ME->nitroStock++;
                *out = 0x635;
            } else {
                ME->nitroStock++;
                *out = 0x5F9;
            }
            break;
        }
    }
    if (mode > 0) {
        gSave.awardStep++;
        gSave.awardStep %= 8;
        switch (gSave.awardStep) {
        default:
        case 0:
            gSave.awardStep++;
        case 1:
            n = D_8008A124[ME->gang][gSave.rank];
            if (n < 6) {
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(D_8008A124[ME->gang][gSave.rank], D_80089EB4, D_80089EB4);
                }
                break;
            }
            gSave.awardStep++;
        case 2:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 3:
            if (D_8008A124[ME->gang][gSave.rank] < 6) {
                n = D_8008A16C[ME->gang][gSave.rank];
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(D_8008A16C[ME->gang][gSave.rank], D_80089E9C, D_80089E9C);
                }
                break;
            }
            gSave.awardStep++;
        case 4:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 5:
            if (!HAS(D_8008A1FC[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << D_8008A1FC[ME->gang][gSave.rank];
                *out = 0x5F7;
                break;
            }
            gSave.awardStep++;
        case 6:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
            gSave.awardStep++;
        case 7:
            if (D_8008A16C[ME->gang][gSave.rank] < 6) {
                n = D_8008A1B4[ME->gang][gSave.rank];
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(D_8008A1B4[ME->gang][gSave.rank], D_80089E9C, D_80089E9C);
                }
            } else if (gNitroCap[gSave.rank] < ME->nitroStock) {
                ME->nitroStock++;
                *out = 0x635;
            } else {
                ME->nitroStock++;
                *out = 0x5F9;
            }
            break;
        }
    }
    out = &MS->award[1];
    if (upg > 0) {
        gSave.awardStep++;
        gSave.awardStep %= 8;
        switch (gSave.awardStep) {
        default:
        case 0:
            gSave.awardStep++;
        case 1:
            n = D_8008A124[ME->gang][gSave.rank];
            if (n < 6) {
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(D_8008A124[ME->gang][gSave.rank], D_80089EB4, D_80089EB4);
                }
                break;
            }
            gSave.awardStep++;
        case 2:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 3:
            if (D_8008A124[ME->gang][gSave.rank] < 6) {
                n = D_8008A16C[ME->gang][gSave.rank];
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(D_8008A16C[ME->gang][gSave.rank], D_80089E9C, D_80089E9C);
                }
                break;
            }
            gSave.awardStep++;
        case 4:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 5:
            if (ME->gang == 0) {
                n = D_8008A124[1][gSave.rank];
                if (HAS(n)) {
                    UPGRADE(D_8008A124[1][gSave.rank], D_80089E9C, D_80089E9C);
                    break;
                }
            } else {
                n = D_8008A124[0][gSave.rank];
                if (HAS(n)) {
                    UPGRADE(D_8008A124[0][gSave.rank], D_80089E9C, D_80089E9C);
                    break;
                }
            }
            ME->rec.a |= 1 << n;
            *out = 0x5F7;
            break;
        case 6:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
            gSave.awardStep++;
        case 7:
            if (D_8008A16C[ME->gang][gSave.rank] > 5) {
                if (ME->nitroStock++ > gNitroCap[gSave.rank]) {
                    *out = 0x635;
                } else {
                    *out = 0x5F9;
                    gSave.awardStep++;
                }
                break;
            }
            n = D_8008A1B4[ME->gang][gSave.rank];
            if (!HAS(n)) {
                ME->rec.a |= 1 << n;
                *out = 0x5F7;
            } else {
                UPGRADE(D_8008A1B4[ME->gang][gSave.rank], D_80089EB4, D_80089E9C);
            }
            break;
        }
    }
    // Move to the next level when all level flags are collected; otherwise a line for the 3rd or 6th win
    // Перехід на наступний рівень, коли зібрано всі прапорці рівня; інакше репліка за 3-ю або 6-ю перемогою
    switch (gSave.rank) {
    case 0:
        if (Progress_AllCoursesWon(1, 9)) {
            ret = 0xB;
            gSave.rank++;
            MenuRes_Load(9, 1);
            MS->line = 0x3430424A; // "JB04"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4A6;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x48E;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x49A;
                break;
            }
        }
        break;
    case 1:
        ret = 0xE;
        if (Progress_AllCoursesWon(0x1C, 0x1C)) {
            ret = 0xC;
            gSave.qualified = 0;
            gSave.rank++;
            gSave.optFlags |= 0x10;
            MenuRes_Load(9, 1);
            MS->line = 0x3330424A; // "JB03"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4AA;
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x32305450; // "PT02"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4AE;
        }
        break;
    case 2:
        if (Progress_AllCoursesWon(10, 0x12)) {
            ret = 0xF;
            gSave.rank++;
            MenuRes_Load(9, 1);
            MS->line = 0x3130424A; // "JB01"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4B2;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x492;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x49E;
                break;
            }
        }
        break;
    case 3:
        ret = 0x12;
        if (Progress_AllCoursesWon(0x1D, 0x1D)) {
            ret = 0x10;
            gSave.qualified = 0;
            gSave.rank++;
            gSave.optFlags |= 0x10;
            MenuRes_Load(9, 1);
            MS->line = 0x3530424A; // "JB05"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4B6;
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x32305053; // "SP02"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4BA;
        }
        break;
    case 4:
        if (Progress_AllCoursesWon(0x13, 0x1B)) {
            ret = 0x13;
            gSave.rank++;
            gSave.optFlags |= 0x10;
            MenuRes_Load(9, 1);
            MS->line = 0x3230424A; // "JB02"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4BE;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x496;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x4A2;
                break;
            }
        }
        break;
    case 5:
        ret = 0x17;
        if (Progress_AllCoursesWon(0x1E, 0x1E)) {
            ret = 0x14;
            gSave.coursesWon[gSave.course >> 3] &= ~(1 << (gSave.course & 7));
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x3830424A; // "JB08"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4C2;
        }
        break;
    }
    // Regular line by result, if there is no special one
    // Звичайна репліка за результатом, якщо особливої немає
    if (MS->msg == 0) {
        switch (res) {
        case 1:
            if (ME->gang == 0) {
                MenuRes_Load(0x1A, 1);
                k = Rand_Next() & 7;
                if (k >= 3) {
                    k = Rand_Next() & 7;
                }
                MS->line = D_800893DC[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x462;
                } else {
                    msg = k * 4 + 0x46E;
                }
            } else {
                MenuRes_Load(0x1B, 1);
                k = Rand_Next() & 7;
                if (k >= 3) {
                    k = Rand_Next() & 7;
                }
                MS->line = D_80089404[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x46E;
                } else {
                    msg = k * 4 + 0x46E;
                }
            }
            MS->msg = msg + i;
            break;
        case 3:
            MenuRes_Load(0x14, 1);
            k = Rand_Next() % 11;
            MS->line = D_80089520[k];
            MS->msg = k * 4 + 0x522 + (Rand_Next() & 3);
            break;
        case 4:
            MenuRes_Load(0x17, 1);
            k = Rand_Next() % 5;
            MS->line = D_80089574[k];
            MS->msg = k * 4 + 0x4FA + (Rand_Next() & 3);
            break;
        default:
            if (ME->gang == 0) {
                MenuRes_Load(0x1C, 1);
                k = Rand_Next() % 10;
                if (k >= 5) {
                    k = Rand_Next() % 10;
                }
                MS->line = D_8008942C[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x4C6;
                    MS->msg = msg + i;
                    break;
                }
            } else {
                MenuRes_Load(0x1D, 1);
                k = Rand_Next() % 10;
                if (k >= 5) {
                    k = Rand_Next() % 10;
                }
                MS->line = D_80089454[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x4D2;
                    MS->msg = msg + i;
                    break;
                }
            }
            MS->msg = k * 4 + 0x4D2 + i;
            if (k < 5 && ME->nitroStock < 2 && i == 0) {
                ME->nitroStock += gNitroLowBonus[gSave.rank];
            }
            break;
        }
    }
    switch (res) {
    case 1:
        MS->resultTag = 0x524E4E57; // "WNNR"
        break;
    case 3:
        MS->resultTag = 0x44545342; // "BSTD"
        break;
    case 4:
        MS->resultTag = 0x444B5257; // "WRKD"
        break;
    default:
        MS->resultTag = 0x52534F4C; // "LOSR"
        break;
    }
    return ret;
}
#undef COURSE_QUALIFY
#undef ME
#undef HAS
#undef NIB
#undef UPGRADE
#else
INCLUDE_ASM("asm/ovl_f/nonmatchings/ovl_f", Career_RaceSummary);
#endif

extern s32 D_80089520[];
extern s32 D_8008954C[];
extern s32 D_80089560[];
extern s32 D_80089574[];

// Race summary of the first player: copies the results (D_800D5758 → gPlayerRecs, bytes +0x19/+0x1D of both players to
// gSave), by place (250 — «LOSR», 251–253 and 255 — «WRKD», 254 — «BSTD», 1–3 — «WNNR» with the track mark in the bits
// of gSave.coursesWon) updates a counter, sets the tag (+0xB0), a random line (+0xAC, +0x1C) and sound MenuRes_Load.
// Then, if all tracks of the level are won (Progress_AllCoursesWon), moves to the next level. Returns 0x25, and after
// the last level — 0x15
// Note on the form: the random part of the line is separate in u32 n — mixing signed k*4 + C with unsigned n keeps GCC
// from moving the constant to n (addiu on k*4 in s0, as in the original)
// Підсумок гонки першого гравця: копіює результати (D_800D5758 → gPlayerRecs, байти +0x19/+0x1D обох гравців у gSave),
// за місцем (250 — «LOSR», 251–253 і 255 — «WRKD», 254 — «BSTD», 1–3 — «WNNR» з позначкою траси в бітах
// gSave.coursesWon) оновлює лічильник, ставить тег (+0xB0), випадкову репліку (+0xAC, +0x1C) і звук MenuRes_Load.
// Потім, якщо виграно всі траси рівня (Progress_AllCoursesWon), переводить на наступний рівень. Повертає 0x25, а після
// останнього рівня — 0x15
// Примітка до форми: випадкова частина репліки окремо в u32 n — змішування знакового k*4 + C з беззнаковим n не дає GCC
// переставити сталу до n (addiu на k*4 в s0, як в оригіналі)
s32 Results_StoreP1(void) {
    MenuState* g = &gMenuState;
    SaveData* t;
    s32 res = 0x25;
    s32 k;
    u32 n;
    u8* p;

    g->resultTag = 300;
    t = &gSave;
    p = gPlayerRecs[1].unk18;
    t->unk3C[0] = p[1];
    t->unk3C[1] = p[5];
    p = gPlayerRecs[0].unk18;
    t->unk2C[0] = p[1];
    t->unk2C[1] = p[5];
    gPlayerRecs[0].rec.a = D_800D5758[0].rec.a;
    gPlayerRecs[0].rec.b = D_800D5758[0].rec.b;
    gPlayerRecs[0].rec.c = D_800D5758[0].rec.c;
    gPlayerRecs[0].rec.d = D_800D5758[0].rec.d;
    gPlayerRecs[1].rec.a = D_800D5758[1].rec.a;
    gPlayerRecs[1].rec.b = D_800D5758[1].rec.b;
    gPlayerRecs[1].rec.c = D_800D5758[1].rec.c;
    gPlayerRecs[1].rec.d = D_800D5758[1].rec.d;
    Rand_Seed((GetRCnt(0xF2000002) & 0xFF) * 3305 >> 6);
    switch (gPlayerRecs[0].place) {
    case 250: {
        SaveData* c = &gSave;
        MenuState* m = &gMenuState;

        c->losses++;
        m->resultTag = 0x52534F4C;
        MenuRes_Load(0x15, 1);
        k = Rand_Next() % 5;
        m->line = D_8008954C[k];
        n = Rand_Next() & 3;
        m->msg = k * 4 + 0x4E6 + n;
        break;
    }
    case 251:
    case 252:
    case 253:
    case 255: {
        SaveData* c = &gSave;
        MenuState* m = &gMenuState;

        c->wrecked++;
        m->resultTag = 0x444B5257;
        MenuRes_Load(0x17, 1);
        k = Rand_Next() % 5;
        m->line = D_80089574[k];
        n = Rand_Next() & 3;
        m->msg = k * 4 + 0x4FA + n;
        break;
    }
    case 254: {
        SaveData* c = &gSave;
        MenuState* m = &gMenuState;

        c->busted++;
        m->resultTag = 0x44545342;
        MenuRes_Load(0x14, 1);
        k = Rand_Next() % 11;
        m->line = D_80089520[k];
        n = Rand_Next() & 3;
        m->msg = k * 4 + 0x522 + n;
        break;
    }
    default:
        if (gPlayerRecs[0].place < 4) {
            SaveData* c;
            MenuState* m;

            if (gPlayerRecs[0].place == 1) {
                t->wins[0]++;
            } else if (gPlayerRecs[0].place == 2) {
                t->wins[1]++;
            } else {
                t->wins[2]++;
            }
            c = &gSave;
            m = &gMenuState;
            c->coursesWon[c->course >> 3] |= 1 << (c->course & 7);
            c->qualified++;
            m->resultTag = 0x524E4E57;
            MenuRes_Load(0x16, 1);
            k = Rand_Next() % 5;
            m->line = D_80089560[k];
            n = Rand_Next() & 3;
            m->msg = k * 4 + 0x47A + n;
        } else {
            g->resultTag = 0x52534F4C;
            t->losses++;
            MenuRes_Load(0x15, 1);
            k = Rand_Next() % 5;
            g->line = D_8008954C[k];
            n = Rand_Next() & 3;
            g->msg = k * 4 + 0x4E6 + n;
        }
        break;
    }
    switch (gSave.rank) {
    case 0:
    case 1:
    case 3:
    case 5:
    default:
        if (Progress_AllCoursesWon(1, 6)) {
            SaveData* c = &gSave;

            c->rank = 2;
            c->qualified = 0;
            c->optFlags |= 0x10;
        }
        break;
    case 2:
        if (Progress_AllCoursesWon(10, 15)) {
            SaveData* c = &gSave;

            c->rank = 4;
            c->qualified = 0;
            c->optFlags |= 0x10;
        }
        break;
    case 4:
        if (Progress_AllCoursesWon(0x13, 0x18)) {
            SaveData* c = &gSave;

            res = 0x15;
            c->coursesWon[c->course >> 3] &= ~(1 << (c->course & 7));
        }
        break;
    }
    return res;
}

extern s32 D_80089508[];
extern s32 D_800894E8[];
extern s32 D_80089574[];
s32 func_8007E7EC(s32 k);
// Whether all fugitives a..b are caught (bits fugitivesCaught)
// Чи спіймано всіх утікачів a..b (біти fugitivesCaught)
s32 Progress_AllFugitivesCaught(s32 a, s32 b);

// Jail Break campaign race summary: copies the player data to gSave, seeds the generator, by race result
// (gPlayerRecs[0].place: 0xFA, 0xFC, 0xFD, other) updates the counters, marks the fugitive in fugitivesCaught and
// selects the video (MS->resultTag, line) and string msg. When all fugitives of the level are caught
// (Progress_AllFugitivesCaught), raises the level; returns the next screen (0x1C, or 0x15 after the last level). Note:
// t and g are block variables of each case, and r is a function variable (u32; in case 0xFD it lives across a call) —
// this way the s-register allocation and the order of addition into msg match the original
// Підсумок перегонів кампанії Jail Break: копіює дані гравця в gSave, засіває генератор, за результатом гонки
// (gPlayerRecs[0].place: 0xFA, 0xFC, 0xFD, інше) оновлює лічильники, позначає втікача у fugitivesCaught і вибирає відео
// (MS->resultTag, line) та рядок msg. Коли всіх утікачів рівня спіймано (Progress_AllFugitivesCaught), підвищує рівень;
// повертає наступний екран (0x1C, або 0x15 після останнього рівня).
// Примітка: t і g — змінні блоку кожного case, а r — змінна функції (u32; у case 0xFD її значення потрібне й після
// виклику) — так розподіл s-регістрів і порядок додавання в msg збігаються з оригіналом
s32 Career_StoreResults(void) {
    s32 next = 0x1C;
    u8* q = gPlayerRecs[0].unk18;
    PlayerRec* e;
    SaveData* t;
    u32 r;

    {
        SaveData* d = &gSave;

        d->unk2C[0] = q[1];
        d->unk2C[1] = q[5];
    }
    Rand_Seed((u8)GetRCnt(0xF2000002) * 3305 >> 6);
    e = gPlayerRecs;
    e->rec.a = D_800D5758[0].rec.a;
    e->rec.b = D_800D5758[0].rec.b;
    e->rec.c = D_800D5758[0].rec.c;
    e->rec.d = D_800D5758[0].rec.d;
    switch (e->place) {
    case 0xFA: {
        SaveData* t = &gSave;
        MenuState* g;

        g = MS;
        g->resultTag = 0x52534F4C;
        t->losses++;
        MenuRes_Load(0x19, 1);
        g->line = D_80089508[(s8)(t->fugitive % 6)];
        r = Rand_Next() & 3;
        g->msg = t->fugitive * 8 + 0x55A + r;
        break;
    }
    case 0xFC: {
        SaveData* t = &gSave;
        MenuState* g;

        gSave.fugitivesCaught[t->fugitive >> 3] |= 1 << (t->fugitive & 7);
        g = MS;
        g->resultTag = 0x524E4E57;
        t->qualified++;
        t->wins[0]++;
        MenuRes_Load(0x18, 1);
        g->line = D_800894E8[(s8)(t->fugitive % 6)];
        r = Rand_Next() & 3;
        g->msg = t->fugitive * 8 + 0x556 + r;
        break;
    }
    case 0xFD: {
        SaveData* t = &gSave;
        MenuState* g;

        gSave.fugitivesCaught[t->fugitive >> 3] |= 1 << (t->fugitive & 7);
        g = MS;
        g->resultTag = 0x524E4E57;
        t->qualified++;
        t->wins[1]++;
        MenuRes_Load(0x18, 1);
        r = Rand_Next() & 3;
        if (func_8007E7EC(t->fugitive) != 1) {
            g->line = 0x53444C4A;
            g->msg = r + 0x54E;
        } else {
            g->line = 0x414B4C4A;
            g->msg = r + 0x552;
        }
        break;
    }
    case 0xFB:
    case 0xFE:
    case 0xFF:
    default: {
        SaveData* t = &gSave;
        MenuState* g;

        g = MS;
        g->resultTag = 0x444B5257;
        t->wrecked++;
        MenuRes_Load(0x17, 1);
        {
            u32 k = Rand_Next() % 5;

            g->line = D_80089574[k];
            r = Rand_Next() & 3;
            g->msg = k * 4 + 0x50E + r;
        }
        break;
    }
    }
    t = &gSave;
    switch (t->rank) {
    case 0:
        if (Progress_AllFugitivesCaught(0, 5)) {
            t->rank = 2;
            t->qualified = 0;
            t->optFlags |= 0x10;
        }
        break;
    case 2:
        if (Progress_AllFugitivesCaught(6, 0xB)) {
            t->rank = 4;
            t->qualified = 0;
            t->optFlags |= 0x10;
        }
        break;
    case 4:
        if (Progress_AllFugitivesCaught(0xC, 0x11)) {
            Progress_ClearFugitivesCaught();
            next = 0x15;
            t->rank = 0;
        }
        break;
    }
    return next;
}

// Whether all tracks a..b are won (bits coursesWon)
// Чи виграно всі траси a..b (біти coursesWon)
s32 Progress_AllCoursesWon(s32 a, s32 b) {
    for (; a <= b; a++) {
        if (!((gSave.coursesWon[a >> 3] >> (a & 7)) & 1)) {
            return 0;
        }
    }
    return 1;
}

// Whether all fugitives a..b are caught (bits fugitivesCaught)
// Чи спіймано всіх утікачів a..b (біти fugitivesCaught)
s32 Progress_AllFugitivesCaught(s32 a, s32 b) {
    for (; a <= b; a++) {
        if (!((gSave.fugitivesCaught[a >> 3] >> (a & 7)) & 1)) {
            return 0;
        }
    }
    return 1;
}

typedef struct {
    u8 pad[0xA8];
    s32 unkA8;
    u8 padAC[4];
} Unk7E7BC;

// Whether v is less than field 0xA8 of entry k − 0x38 in D_80053A88 (entries of 0xB0 bytes)
// Чи v менше за поле 0xA8 запису k − 0x38 у D_80053A88 (записи по 0xB0 байтів)
s32 Rec_BelowLimit(s32 k, s32 v) {
    k -= 0x38;
    return v < ((Unk7E7BC*)D_80053A88)[k].unkA8;
}

// Whether k is an odd number in 1..17 (0 for other values).
// splat wrongly split off the shared body of the odd cases as func_8007E81C.
// Чи k — непарне число з 1..17 (для решти значень 0).
// splat помилково виокремив спільне тіло непарних case як func_8007E81C.
s32 func_8007E7EC(s32 k) {
    switch (k) {
    default:
    case 0:
        return 0;
    case 1:
    case 3:
    case 5:
    case 7:
    case 9:
    case 11:
    case 13:
    case 15:
    case 17:
        return 1;
    }
}

void func_8007E958(void);
s32 StrmCmd_Push(StreamReq* r);

// Prepares menu sound: two 16 KB stream buffers, an asynchronous read of sound bank «FrontEnd.VUK» (0xF0DC bytes) into
// D_800810A4 with callback func_8007E958 that loads the bank, and the open music album «FEAlbum.alb»; counterpart of
// MenuStrm_Free
// Готує звук меню: два буфери потоку по 16 КБ, асинхронне читання звукового банку «FrontEnd.VUK» (0xF0DC байтів) у
// D_800810A4 з колбеком func_8007E958, що завантажує банк, і відкритий альбом музики «FEAlbum.alb»; пара до
// MenuStrm_Free
void MenuStrm_Init(void) {
    StreamReq q;

    Snd_ResetVoices();
    D_800A0870[0] = Mem_Alloc(0x4000, 0);
    D_800A0870[1] = Mem_Alloc(0x4000, 0);
    D_800A0868 = File_OpenOnDevice("DATA\\FrontEnd.VUK", gFileDevice);
    D_800A0860 = Mem_Alloc(0x13C, 0);
    D_800A0854 = -1;
    q.kind = 0x200;
    q.fd = D_800A0868;
    q.pos = 0;
    q.unkC = 0;
    q.buf = (void*)(u32)D_800810A4;
    q.unk14 = 0;
    q.cb = (void (*)(s32, s32, s32))func_8007E958;
    q.size = 0xF0DC;
    if (StrmCmd_Push(&q) == -100) {
        Cd_WaitIdle(2);
        StrmCmd_Push(&q);
    }
    D_800A0830[7] = File_OpenOnDevice("DATA\\FEAlbum.alb", gFileDevice);
    D_800A0830[0] = -1;
    Snd_SetReverb(0);
    D_800A085C = 0;
    Sfx_Pause(0);
    D_800A0878 = 0;
}

void func_8007E958(void) {
    Mem_Copy32(D_800A0860, (void*)(u32)D_800810A4, 0x13C);
    Snd_LoadBank(D_800A0860, D_800810A4 + 0x13C, -1, func_8007E9D0, 0, 0);
    File_CloseFd(D_800A0868);
    D_800A0868 = -1;
}

void func_8007E9D0(s32 a) {
    D_800A0854 = a;
}

// Frees the menu sound buffers and sample, closes the stream files
// Звільняє буфери і семпл звуку меню, закриває файли потоку
void MenuStrm_Free(void) {
    if (D_800A0870[0] != NULL) {
        Mem_Free(D_800A0870[0]);
        Mem_Free(D_800A0870[1]);
        D_800A0870[0] = NULL;
        D_800A0870[1] = NULL;
    }
    if (D_800A0854 >= 0) {
        Snd_ReleaseSample(D_800A0854);
        D_800A0854 = -1;
    }
    if (D_800A0860 != NULL) {
        Mem_Free(D_800A0860);
        D_800A0860 = NULL;
    }
    if (D_800A0830[7] >= 0) {
        File_CloseFd(D_800A0830[7]);
        D_800A0830[7] = -1;
    }
    if (D_800A0868 >= 0) {
        File_CloseFd(D_800A0868);
        D_800A0868 = -1;
    }
    D_800A0830[0] = -1;
}

void MenuSfx_Play(u32 id) {
    SfxParams s;

    if (id < 15) {
        s.pan = 0x40;
        s.vol = D_800D6C0C;
        s.pitch = -1;
        Sfx_Play(D_800A0854, id, 0, 0, &s);
    }
}

// Menu sound k with volume v (scale D_80052638): 0 — updates the parameters of the sound pair D_800A0830[5]/[6] (left
// and right channels), 1–5 — sounds 5–9 of bank D_800A0854. Starts a new sound only if D_800A085C is empty, otherwise
// updates the one that is playing; the handle of looped ones (2–4) stays in D_800A085C, for the rest it is reset
// Звук меню k з гучністю v (масштаб D_80052638): 0 — оновлює параметри пари звуків D_800A0830[5]/[6] (лівий і правий
// канали), 1–5 — звуки 5–9 банку D_800A0854. Новий звук запускає, лише якщо D_800A085C порожній, інакше оновлює той, що
// грає; дескриптор циклічних (2–4) лишається в D_800A085C, для решти його скидає
void MenuSfx_PlayVol(u32 k, s32 v) {
    SfxParams s;
    s32 loop = 0;
    s32 id = 0;

    switch (k) {
    case 1:
        v = v * D_80052638[3] >> 4;
        id = 5;
        break;
    case 2:
        v = v * D_80052638[0] >> 4;
        loop = 1;
        id = 6;
        break;
    case 3:
        v = v * D_80052638[1] >> 4;
        loop = 1;
        id = 7;
        break;
    case 4:
        v = v * D_80052638[2] >> 4;
        loop = 1;
        id = 8;
        break;
    case 5:
        v = v * D_80052638[4] >> 4;
        id = 9;
        break;
    case 0:
        v = v * D_80052638[5] >> 4;
        s.pan = 0;
        s.pitch = 0x5CE;
        s.vol = v * D_80052638[6] >> 7;
        Sfx_SetVolPitch(D_800A0830[5], &s);
        s.pan = 0x7F;
        Sfx_SetVolPitch(D_800A0830[6], &s);
        return;
    }
    s.pan = 0x40;
    s.vol = v * D_80052638[6] >> 7;
    s.pitch = SndBank_GetPitch(D_800A0854, id, 0);
    if (D_800A085C == 0) {
        D_800A085C = Sfx_Play(D_800A0854, id, 0, loop, &s);
    } else {
        Sfx_SetVolPitch(D_800A085C, &s);
    }
    if (!loop) {
        D_800A085C = 0;
    }
}

void func_8007ECFC(void) {
    if (D_800A085C != 0) {
        Sfx_Stop(D_800A085C);
        D_800A085C = 0;
    }
}

void MenuSfx_AudioModeDemo(s32 a) {
    SfxParams s;

    s.pitch = -1;
    s.vol = D_800D6C0C;
    if (a != 0) {
        s.pan = 0;
        Sfx_Play(D_800A0854, 11, 0, 0, &s);
        s.pan = 0x7F;
        Sfx_Play(D_800A0854, 12, 0, 0, &s);
    } else {
        s.pan = 0x40;
        Sfx_Play(D_800A0854, 10, 0, 0, &s);
    }
}

void MenuMusic_Play(s32 a) {
    SfxParams p;

    if ((u32)a < 18) {
        s32* s = D_800A0830;

        if (s[0] != a) {
            MenuMusic_StartStream(a);
            s[2] = 1;
        } else if (s[1] == 0) {
            if (D_800A0858 >= 12) {
                p.pan = 0;
                p.pitch = 0x5CE;
                p.vol = D_800D6C14;
                s[5] = Snd_StartRawVoice(1, &p, 0xFFB0);
                p.pan = 0x7F;
                s[6] = Snd_StartRawVoice(1, &p, 0x47FB0);
                Sfx_StopList(2, (u32*)&s[5]);
                s[1] = 1;
                s[2] = 0;
            } else {
                s[2] = 1;
            }
        }
    }
}

void MenuMusic_Stop(s32 a);

void MenuStrm_QueueRead(void);
void MenuMusic_StartStream(u32 k) {
    if (k < 0x12) {
        s32* g = D_800A0830;

        if (D_800A0830[0] != k) {
            s32 i;

            D_800A0864 = 0;
            D_800A0858 = 0;
            MenuMusic_Stop(1);
            g[8] = (k * 7) << 16;
            if (D_800A0878 != 0) {
                func_80022A1C(2);
            }
            D_800A0878 = 1;
            for (i = 0; i < 28; i++) {
                MenuStrm_QueueRead();
            }
        }
        D_800A0830[0] = k;
    }
}

// Queues a read of the next 0x4000 bytes of the music stream into one of the two buffers
// Ставить у чергу читання наступних 0x4000 байтів музичного потоку в один із двох буферів
void MenuStrm_QueueRead(void) {
    StreamReq q;

    q.unkC = 0;
    q.kind = 0x200;
    q.fd = D_800A0830[7];
    q.pos = D_800A0830[8];
    q.buf = D_800A0870[D_800A0864 & 1];
    q.unk14 = D_800A0864;
    q.cb = func_8007F028;
    q.size = 0x4000;
    if (StrmCmd_Push(&q) == -100) {
        Cd_WaitIdle(2);
        StrmCmd_Push(&q);
    }
    D_800A0830[8] += 0x4000;
    D_800A0864++;
}

void MenuMusic_OnBlockLoaded(s32 a);
void Spu_QueueTransfer(SpuXfer* x, s32 crit);

void func_8007F028(s32 a, s32 b, s32 k) {
    SpuXfer x;

    x.spuAddr = k * 0x2000 + 0xFFB0;
    x.size = 0x2000;
    x.buf = D_800A0870[k & 1];
    x.cb = NULL;
    x.dir = 1;
    Spu_QueueTransfer(&x, 0);
    x.cb = MenuMusic_OnBlockLoaded;
    x.cbArg = k;
    x.spuAddr += 0x38000;
    x.buf += 0x2000;
    Spu_QueueTransfer(&x, 0);
}

void MenuMusic_OnBlockLoaded(s32 a) {
    if (D_800A0858 == a) {
        D_800A0858++;
        if (D_800A0858 >= 12 && D_800A0830[2] != 0) {
            MenuMusic_Play(D_800A0830[0]);
        }
        if (D_800A0858 >= 28) {
            D_800A0878 = 0;
        }
    }
}

extern s32 D_800D6C34;

// Handles the request flags in D_800A0830: [2] resets; if [1] — toggles the two channels [5], [6] via Snd_StopLoop
// (enabled on screen 0x2F); if [4] — copies D_800D6C34 to D_800D6C14; with reset sets [0] = −1
// Обробляє прапорці запитів у D_800A0830: [2] скидає; якщо [1] — перемикає два канали [5], [6] через Snd_StopLoop
// (увімкнено на екрані 0x2F); якщо [4] — копіює D_800D6C34 у D_800D6C14; за reset ставить [0] = −1
void MenuMusic_Stop(s32 reset) {
    s32* g = D_800A0830;

    if (g[2] != 0) {
        g[2] = 0;
    }
    if (g[1] != 0) {
        s32 b = MS->screen == 0x2F;

        Snd_StopLoop(g[5], b);
        Snd_StopLoop(g[6], b);
    }
    g[1] = 0;
    if (g[4] != 0) {
        *(volatile s32*)&g[4] = 0;
        D_800D6C14 = D_800D6C34;
    }
    if (reset != 0) {
        g[0] = -1;
    }
}

// Volume of channel i: v is scaled by setting D_80052638[i] and the global [6], limits 0..0x80
// Гучність каналу i: v масштабується налаштуванням D_80052638[i] і загальним [6], межі 0..0x80
void Snd_SetChannelVol(s32 i, s32 v) {
    v = (v * D_80052638[i]) >> 4;
    v = (v * D_80052638[6]) >> 7;
    if (i == 5 && v < 0) {
        v = D_800D6C14;
    }
    v = CLAMP0(v, 0x80);
    D_800D6C00[i] = v;
    D_800D6C20[i] = v;
}

s32 func_8007F2A8(s32 a) {
    s32 r = 0;

    switch (a) {
        case 0x26:
        case 0x2C:
        case 0x32:
            r = 9;
            break;
        case 0x27:
        case 0x2D:
        case 0x33:
            r = 10;
            break;
        case 0x28:
        case 0x2E:
        case 0x34:
            r = 3;
            break;
        case 0x29:
        case 0x2F:
        case 0x35:
            r = 4;
            break;
        case 0x2A:
        case 0x2B:
        case 0x30:
        case 0x31:
        case 0x36:
        case 0x37:
            r = 1;
            break;
    }
    return r;
}

void func_8007F304(void) {
    gGameState->raceFlags |= 1;
    gGameState->raceFlags |= 2;
    D_8005ACC0 = 1;
    D_8005ACC4 = 1;
    gGameState->unk38 = 3;
    gGameState->unk39 = 0;
    gGameState->monkey[0] = 0;
    gGameState->monkey[1] = 0;
}

extern s32 D_80099518[]; // second half of table D_80099500 / друга половина таблиці D_80099500
extern s16 D_8009953C[]; // second half of table D_80099530 / друга половина таблиці D_80099530

// Transfers the menu settings gSave and the player entries gPlayerRecs to the game state before a ride: controllers
// (Pad_SetLayout, vibration D_800D7428), screen layout (Views_Select), difficulty (+0x3A/+0x3C), mode and flags; then,
// by mode gSave.mode — entries D_800D5758, number of players, opponent and limits. Nothing if D_8005B220 != 0
// Переносить налаштування меню gSave і записи гравців gPlayerRecs у стан гри перед заїздом: контролери (Pad_SetLayout,
// вібрація D_800D7428), розкладку екранів (Views_Select), складність (+0x3A/+0x3C), режим і прапорці; далі за режимом
// gSave.mode — записи D_800D5758, кількість гравців, суперника й межі. Нічого, якщо D_8005B220 != 0
void Menu_ApplyToGame(void) {
    s32 i;
    s32 v;

    if (D_8005B220 != 0) {
        return;
    }
    func_8007F304();
    for (i = 0; i < 6; i++) {
        Mem_Set32(gPlayerRecs[i].unk18, 0, 8);
    }
    for (i = 0; i < gGameState->numPads; i++) {
        Pad_SetLayout(&gPadsLive[i], gPlayerRecs[i].padLayout);
        D_800D7428[i].unk8 = gPlayerRecs[i].unk17;
    }
    Views_Select((s8)gSave.viewLayout);
    switch (gSave.rank) {
        case 0:
        case 1:
            gGameState->difficulty = 0;
            gGameState->rankTier = 0;
            break;
        case 2:
        case 3:
            gGameState->difficulty = 1;
            gGameState->rankTier = 1;
            break;
        case 4:
            gGameState->difficulty = 2;
            gGameState->rankTier = 2;
            break;
        case 5:
            gGameState->rankTier = 3;
            gGameState->difficulty = 2;
            break;
    }
    gGameState->raceMode = gSave.mode;
    gGameState->course = gSave.course;
    gGameState->qualified = gSave.qualified;
    if (gSave.optFlags & 0x10) {
        gGameState->raceFlags |= 1;
    } else {
        gGameState->raceFlags &= ~1;
    }
    if (gSave.optFlags & 0x20) {
        gGameState->raceFlags |= 2;
    } else {
        gGameState->raceFlags &= ~2;
    }
    gGameState->unk48[0] = gPlayerRecs[0].bike;
    gGameState->unk48[1] = gPlayerRecs[1].bike;
    if (gPlayerRecs[0].bike != gPlayerRecs[0].unk6) {
        gGameState->raceFlags |= 2;
        gPlayerRecs[0].unk6 = gPlayerRecs[0].bike;
    }
    gSave.catchUpSaved = gSave.catchUp;
    switch (gSave.mode) {
        case 1:
            D_800D5758[0].rec.a = gPlayerRecs[0].rec.a;
            D_800D5758[0].rec.b = gPlayerRecs[0].rec.b;
            D_800D5758[0].rec.c = gPlayerRecs[0].rec.c;
            D_800D5758[0].rec.d = gPlayerRecs[0].rec.d;
            gGameState->numPlayers = 1;
            gSave.catchUp = 0;
            gGameState->rival = func_8007F2A8(gSave.course);
            gGameState->arrestQuota = gSave.quota = D_80099530[gSave.rank];
            gGameState->unk48[0] = D_80099518[gSave.rank];
            gGameState->unk8 = D_80099500[gSave.rank];
            gPlayerRecs[0].alias = 2;
            break;
        case 0x20:
            if (gCheatFlags & 0x20) { // cheat code CMB / чит-код CMB
                gSave.bonusNitros = 4;
            }
            D_800D5758[0].rec.a = gPlayerRecs[0].rec.a;
            D_800D5758[0].rec.b = gPlayerRecs[0].rec.b;
            D_800D5758[0].rec.c = gPlayerRecs[0].rec.c;
            D_800D5758[0].rec.d = gPlayerRecs[0].rec.d;
            for (i = 0; i < 0x10; i++) {
                D_800D5758[i + 2].rec.a = gSave.rec[i].a;
                D_800D5758[i + 2].rec.b = gSave.rec[i].b;
                D_800D5758[i + 2].rec.c = gSave.rec[i].c;
                D_800D5758[i + 2].rec.d = gSave.rec[i].d;
            }
            switch (gSave.rank) {
                case 0:
                case 2:
                case 4:
                    gGameState->raceMode = 0x22;
                    break;
                case 1:
                    gGameState->raceMode = 0x24;
                    gGameState->unk8 = 0x8C;
                    break;
                case 3:
                    gGameState->raceMode = 0x21;
                    break;
                case 5:
                    gGameState->raceMode = 0x2C;
                    gGameState->monkey[0] = 0;
                    gGameState->unk39 = 0;
                    D_8005ACC0 = 0;
                    switch (gPlayerRecs[0].gang) {
                        case 0:
                            gPlayerRecs[0].bike = 8;
                            break;
                        case 1:
                            gPlayerRecs[0].bike = 0x11;
                            break;
                    }
                    gGameState->unk48[0] = gPlayerRecs[0].bike;
                    break;
            }
            gGameState->numPlayers = 1;
            gSave.catchUp = 0;
            break;
        case 8:
            D_800D5758[0].rec.a = gPlayerRecs[0].rec.a;
            D_800D5758[0].rec.b = gPlayerRecs[0].rec.b;
            D_800D5758[0].rec.c = gPlayerRecs[0].rec.c;
            D_800D5758[0].rec.d = gPlayerRecs[0].rec.d;
            D_800D5758[1].rec.a = gPlayerRecs[1].rec.a;
            D_800D5758[1].rec.b = gPlayerRecs[1].rec.b;
            D_800D5758[1].rec.c = gPlayerRecs[1].rec.c;
            D_800D5758[1].rec.d = gPlayerRecs[1].rec.d;
            gGameState->numPlayers = 1;
            gSave.catchUp = 0;
            gGameState->monkey[0] = gPlayerRecs[0].monkey;
            gPlayerRecs[0].alias = 2;
            gPlayerRecs[1].alias = 2;
            gPlayerRecs[2].alias = 2;
            gPlayerRecs[3].alias = 2;
            break;
        case 4:
            gGameState->numPlayers = 1;
            gGameState->unk48[0] = gPlayerRecs[gSave.curPlayer].bike;
            gSave.catchUp = 0;
            gGameState->raceFlags |= 1;
            gGameState->raceFlags |= 2;
            D_8005ACC4 = gSave.traffic;
            D_8005ACC0 = gSave.cops;
            if (D_8005ACC0 == 0) {
                gGameState->unk38 &= ~2;
            }
            if (gSave.opponents == 0) {
                gGameState->unk38 &= ~1;
            }
            gPlayerRecs[0].alias = 2;
            break;
        case 0x10:
            gGameState->numPlayers = 2;
            gGameState->raceFlags |= 1;
            gGameState->raceFlags |= 2;
            gPlayerRecs[0].alias = 2;
            gPlayerRecs[1].alias = 2;
            break;
        case 0x11:
            gGameState->numPlayers = 2;
            gGameState->arrestQuota = gSave.quota = D_8009953C[gSave.rank];
            gGameState->raceFlags |= 1;
            gGameState->raceFlags |= 2;
            if (gPlayerRecs[0].bike >= 0x12) {
                gGameState->rival = 1;
            } else {
                gGameState->rival = 0;
            }
            gPlayerRecs[0].alias = 2;
            gPlayerRecs[1].alias = 2;
            break;
        case 0x18:
            gGameState->numPlayers = 2;
            gGameState->raceFlags |= 1;
            gGameState->raceFlags |= 2;
            gGameState->monkey[0] = gPlayerRecs[0].monkey;
            gGameState->monkey[1] = gPlayerRecs[1].monkey;
            gPlayerRecs[0].alias = 2;
            gPlayerRecs[1].alias = 2;
            gPlayerRecs[2].alias = 2;
            gPlayerRecs[3].alias = 2;
            break;
    }
}

// Prepares a single race (D_8005B220 = 1; func_8007FD20 restores the settings): stores the menu selection in the
// settings (0xC, 0xD), sets menu state 0x39, mode 0x22 for one player, func_8007F304; track 0xF (instead of 0x21 — the
// next one) sets course 0x40 and after it parameters 0x48 and 0x3A/0x3C
// Готує окремий заїзд (D_8005B220 = 1; налаштування відновлює func_8007FD20): запам'ятовує в налаштуваннях вибір меню
// (0xC, 0xD), ставить стан меню 0x39, режим 0x22 на одного гравця, func_8007F304; трек 0xF (замість 0x21 — наступний)
// задає трасу 0x40 і за нею параметри 0x48 і 0x3A/0x3C
void Menu_SetupSingleRace(void) {
    u8* t = (u8*)&gSave;

    D_8005B220 = 1;
    ((SaveData*)t)->savedScreen = *(u8*)&gMenuState.screen;
    ((SaveData*)t)->savedItem = gMenuScreens[MS->screen]->sel;
    MS->next = 0x39;
    gGameState->raceMode = 0x22;
    gGameState->numPlayers = 1;
    gGameState->qualified = 0;
    func_8007F304();
    if ((s8)t[0xF] == 0x21) {
        ((SaveData*)t)->demoCourse++;
        if ((s8)t[0xF] >= 0x26) {
            ((SaveData*)t)->demoCourse = 0x20;
        }
    }
    // rankTier/difficulty are written via byte offsets, as in func_8007FD20: with fields GCC moves the read after the
    // write
    // rankTier/difficulty записано через байтові зміщення, як у func_8007FD20: з полями GCC переставляє читання після
    // запису
    switch (gGameState->course = gSave.demoCourse) {
    default:
        gGameState->course = 0x20;
    case 0x20:
        gGameState->unk48[0] = 3;
        *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = 0;
        break;
    case 0x21:
        gGameState->unk48[0] = 0xC;
        *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = 0;
        break;
    case 0x22:
        gGameState->unk48[0] = 0xD;
        *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = 1;
        break;
    case 0x23:
        gGameState->unk48[0] = 4;
        *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = 1;
        break;
    case 0x24:
        gGameState->unk48[0] = 5;
        *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = 2;
        break;
    case 0x25:
        gGameState->unk48[0] = 0xE;
        *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = 2;
        break;
    }
}

void func_8007FD20(void) {
    D_8005B220 = 0;
    gGameState->raceMode = *(u8*)&gSave;
    gGameState->numPlayers = gSave.numPlayers;
    gGameState->course = gSave.course;
    // With fields rankTier and difficulty the code does not match: GCC treats a write via (u8*) as a possible alias, so
    // it does not hoist the next read of D_800D81DF above it (with fields it does)
    // Із полями rankTier і difficulty код не збігається: запис через (u8*) GCC вважає можливим псевдонімом, тож не
    // піднімає наступне читання D_800D81DF вище за нього (з полями — піднімає)
    *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = gSave.rank;
    gGameState->unk48[0] = D_800D81DF;
    gMenuScreens[gSave.savedScreen]->sel = gSave.savedItem;
}

// Default game settings in gSave: mode 0x20, one player, rank 0, 6 gPlayerRecs entries,
// volume of seven channels from D_80088BD0, 18 flag bytes songOn from 0xC0 and a random track demoCourse 0x20–0x25
// Типові налаштування гри в gSave: режим 0x20, один гравець, звання 0, 6 записів gPlayerRecs, гучність семи каналів із
// D_80088BD0, 18 байтів-прапорців songOn від 0xC0 і випадкову трасу demoCourse 0x20–0x25
void Settings_InitDefault(void) {
    s32 i;
    SaveData* t;
    u8* e;
    s32* src;
    s32* dst;

    gSave.mode = 0x20;
    t = &gSave;
    t->numPlayers = 1;
    t->rank = 0;
    t->opponents = 1;
    t->traffic = 1;
    t->cops = 1;
    t->surround = 1;
    t->viewLayout = 0;
    t->catchUp = 1;
    t->catchUpSaved = 1;
    t->unk1B = 0;
    t->unk1C = 0;
    t->raceDone = 0;
    t->hotseatPlayers = 1;
    t->bonusNitros = 0;
    for (i = 0; i < 6; i++) {
        PlayerRec* e = &gPlayerRecs[i];

        e->unk17 = 1;
        e->padLayout = 0;
    }
    for (i = 0, src = D_80088BD0[0], dst = (s32*)&gSave; i < 7; i++) {
        Snd_SetChannelVol(i, dst[0x35] = src[3]);
        src += 4;
        dst++;
    }
    {
        u8* b = (u8*)&gSave;

        for (i = 0; i < 18; i++) {
            (b + i)[0xC0] = 1;
        }
    }
    gSave.demoCourse = Rand_Next() % 6 + 0x20;
}

void func_8007FEDC(void) {
    GameState_Init();
    func_80080CC8();
    Settings_InitDefault();
    func_80080544();
    Menu_Init();
    Menu_InitScreens();
    MenuScreens_ResetTo(0);
    func_80080C04();
    Menu_Loop();
    Menu_ApplyToGame();
    func_80080220();
}

s32 Career_StoreResults(void);
s32 Career_RaceSummary(void);
s32 Results_StoreP1(void);
void Menu_SyncSelections(void);
void MenuScreen_Activate(s32 i);

// Selects the starting menu screen. After a game (D_8005B220) — the next track 0x20–0x25 in a cycle and the screen from
// gSave.savedScreen; otherwise the screen by game mode (gSave.mode), for mode 4 — by counter gSave.curPlayer and the
// Rec_BelowLimit check. Then calls MenuScreens_ResetTo for that screen and MenuScreen_Activate for each of its parents
// in gMenuScreens
// Вибір стартового екрана меню. Після гри (D_8005B220) — наступна траса 0x20–0x25 по колу і екран із gSave.savedScreen;
// інакше екран за режимом гри (gSave.mode), для режиму 4 — за лічильником gSave.curPlayer і перевіркою Rec_BelowLimit.
// Далі викликає MenuScreens_ResetTo для цього екрана і MenuScreen_Activate для кожного з його батьків у gMenuScreens
void func_8007FF4C(void) {
    s32 s;
    MenuState* g;

    func_80080544();
    Menu_Init();
    Menu_InitScreens();
    if (D_8005B220 != 0) {
        s8* t = (s8*)&gSave;

        if (++((SaveData*)t)->demoCourse >= 0x26) {
            ((SaveData*)t)->demoCourse = 0x20;
        }
        func_8007FD20();
        s = ((SaveData*)t)->savedScreen;
    } else {
        SaveData* p = &gSave;

        p->optFlags &= 0xC7;
        p->catchUp = p->catchUpSaved;
        switch (gSave.mode) {
        case 1:
            gSave.raceDone = 1;
            s = Career_StoreResults();
            break;
        case 0x20:
            gSave.raceDone = 1;
            s = Career_RaceSummary();
            break;
        case 8:
            gSave.raceDone = 1;
            s = Results_StoreP1();
            break;
        case 4:
            g = &gMenuState;
            {
                s8* t = (s8*)&gSave;

                g->newGamePending = 0;
                if (((SaveData*)t)->newCareer != 0) {
                    g->newGamePending = 1;
                    g->pendingNext = 0x18;
                    if (Rec_BelowLimit(((SaveData*)t)->course, gPlayerRecs[0].unk0)) {
                        ((SaveData*)t)->raceDone = 1;
                        s = 0x34;
                    } else {
                        s = 0x18;
                        Menu_ResetNewGame(s);
                    }
                    break;
                }
                g->stage = (u8)t[0x13] + 1;
                if (g->stage < (u8)t[0x12]) {
                    s = 0x28;
                    g->newGamePending = 0;
                    g->pendingNext = s;
                } else {
                    s = 0x26;
                    g->newGamePending = 1;
                    g->pendingNext = s;
                }
            }
            {
                s8* t = (s8*)&gSave;

                if (Rec_BelowLimit(((SaveData*)t)->course, gPlayerRecs[(u8)t[0x13]].unk0)) {
                    ((SaveData*)t)->raceDone = 1;
                    s = 0x34;
                } else if (MS->newGamePending != 0) {
                    Menu_ResetNewGame(0x26);
                }
            }
            break;
        case 0x10:
            s = 0x1E;
            break;
        case 0x11:
            s = 0x20;
            break;
        case 0x18:
            s = 0x22;
            break;
        default:
            s = 4;
            break;
        }
    }
    Menu_SyncSelections();
    MenuScreens_ResetTo((s16)s);
    for (s = gMenuScreens[s]->parent; s != -1; s = gMenuScreens[s]->parent) {
        MenuScreen_Activate(s);
    }
    Menu_Loop();
    Menu_ApplyToGame();
    func_80080220();
}

void func_80080220(void) {
    func_80078EF4();
    func_80065C38();
    func_8005FB1C();
    func_8001BDB0();
    Disp_SetupBuffers(0, 0, 0x180, 0xF0);
    LoadBar_Init(1);
}

extern s32 D_8005AE04;

void Menu_FlipOT(void);
void ResList_FreeAll(void);
// Menu loop while gGameState->mode == 2: frame (Pad_Frame, Frame_Tick), switching primitive buffer D_8005AE00, updating
// and drawing the menu, waiting for the frame (or skipping while MS->skipFrames > 0), animated texture queues
// D_8009C2F8 / D_8009C3D0 via Movie_DecodeQueue, freeing resources (ResList_FreeAll) and switching the OT
// Цикл меню, поки gGameState->mode == 2: кадр (Pad_Frame, Frame_Tick), перемикання буфера примітивів D_8005AE00,
// оновлення й малювання меню, очікування кадру (або пропуск, поки MS->skipFrames > 0), черги анімованих текстур
// D_8009C2F8 / D_8009C3D0 через Movie_DecodeQueue, звільнення ресурсів (ResList_FreeAll) і перемикання OT
void Menu_Loop(void) {
    while (gGameState->mode == 2) {
        PORT_FRAME_2D();
        Pad_Frame();
        Frame_Tick();
        D_8005AE00 ^= 1;
        D_8005AE04 = D_8005AE00;
        D_800D75C0[D_8005AE00] = D_8005B46C;
        gPrimFrameStart[D_8005AE00] = gDisp->primNext - 0x3C;
        Menu_Step();
        Menu_Frame();
        if (MS->skipFrames > 0) {
            gMenuState.skipFrames--;
        } else {
            Frame_ClearFlip();
            Frame_WaitFlip();
            D_80088C44 = 0;
        }
        if (D_8009C2F0 != 0) {
            Movie_DecodeQueue(D_8009C2F8, D_8009C2F0);
        }
        DrawOTag((u32*)(D_8009CCE4 + 0x11C));
        func_8006711C();
        DrawSync(0);
        if (D_8009C2F4 != 0) {
            Movie_DecodeQueue(D_8009C3D0, D_8009C2F4);
        }
        ResList_FreeAll();
        D_8009C2F0 = 0;
        D_8009C2F4 = 0;
        Menu_FlipOT();
    }
}

// Draws the current ordering table and swaps the OT double buffer
// Малює поточну таблицю впорядкування і перемикає подвійний буфер OT
void Menu_FlipOT(void) {
    s32 i;

    DrawOTag((u32*)(D_8009CFC8 + 0x11C));
    D_800A0B00++;
    i = D_800A0B00 & 1;
    D_8009CFC8 = D_8009CCE8 + i * 0x120;
    D_800A0B04 = i;
    D_8009CCE4 = D_8009D1B0 + i * 0x120;
    ClearOTagR((u32*)D_8009CFC8, 0x48);
    ClearOTagR((u32*)D_8009CCE4, 0x48);
}

// With interrupts disabled frees the data of all resources from list D_800A0970,
// clears flag 4 on them and empties the list (counter D_8009D4DC)
// Під вимкненими перериваннями звільняє дані всіх ресурсів зі списку D_800A0970,
// знімає з них прапорець 4 і спорожнює список (лічильник D_8009D4DC)
void ResList_FreeAll(void) {
    s32 i;

    DrawSync(0);
    EnterCriticalSection();
    for (i = 0; i < D_8009D4DC; i++) {
        if (((MenuResEnt* P32*)D_800A0970)[i]->data != 0) {
            Mem_Free(((MenuResEnt* P32*)D_800A0970)[i]->data);
            ((MenuResEnt* P32*)D_800A0970)[i]->data = 0;
        }
        ((MenuResEnt* P32*)D_800A0970)[i]->flags &= ~4;
    }
    D_8009D4DC = 0;
    ExitCriticalSection();
}

void func_80080544(void) {
    gGameState->numPads = 4;
    Menu_InitDisplay();
    func_8007A5EC();
    func_80065B10();
    MenuDesc_InitTable();
    func_8001B6A8();
    Pad_SetLayout(&gPadsLive[0], 0);
    Pad_SetLayout(&gPadsLive[1], 0);
    func_8005FABC(1);
    D_8009C2F0 = 0;
    D_8009C2F4 = 0;
    MenuRes_Reset();
}

// Resets the menu screen double buffer, clears VRAM and both ordering tables
// Скидає подвійний буфер екрана меню, очищає VRAM і обидві таблиці впорядкування
void Menu_InitDisplay(void) {
    gDisp->dispIdx = 0;
    gDisp->drawIdx = 1;
    gDisp->unk7 = 0;
    gDisp->unk4 = 1;
    gDisp->primNext = (u8*)PHYS_ADDR(gDisp->unkF0);
    Frame_ClearVram();
    Disp_SetupBuffers(0, 0, 0x200, 0xF0);
    Disp_SetBgColor(1, 0, 0, 0);
    Frame_ClearFlip();
    Frame_WaitFlip();
    func_80064BE4();
    SetDispMask(1);
    func_8001BDEC();
    D_800A0B00 = 0;
    D_800A0B04 = 0;
    D_8009CFC8 = D_8009CCE8;
    ClearOTagR((u32*)D_8009CCE8, 0x48);
    D_8009CCE4 = D_8009D1B0 + D_800A0B04 * 0x120;
    ClearOTagR((u32*)D_8009CCE4, 0x48);
}

extern u16 D_80099064[];
extern u16 D_80099078[];
extern u16 D_8009908C[];
extern u16 D_800990A0[];
extern u16 D_800990B4[];
extern u16 D_800990C8[];
extern u16 D_800990DC[];
extern u16 D_800990F0[];
extern u16 D_80099104[];
extern u16 D_80099118[];
extern u16 D_8009912C[];
extern u16 D_800993E8[];
extern u16 D_80099140[];
extern u16 D_80099154[];
extern u16 D_80099168[];
extern u16 D_8009917C[];
extern u16 D_80099190[];
extern u16 D_800991A4[];
extern u16 D_800991B8[];
extern u16 D_800991CC[];
extern u16 D_800991E0[];
extern u16 D_800991F4[];
extern u16 D_80099208[];
extern u16 D_8009921C[];
extern u16 D_800992E4[];
extern u16 D_800992F8[];
extern u16 D_8009926C[];
extern u16 D_80099280[];
extern u16 D_80099294[];
extern u16 D_800992A8[];
extern u16 D_800992BC[];
extern u16 D_800992D0[];
extern u16 D_8009930C[];
extern u16 D_80099320[];
extern u16 D_80099334[];
extern u16 D_80099348[];
extern u16 D_8009935C[];
extern u16 D_80099370[];
extern u16 D_80099384[];
extern u16 D_80099398[];
extern u16 D_800993AC[];
extern u16 D_800993C0[];
extern u16 D_800993D4[];
extern u16 D_80099230[];
extern u16 D_80099258[];
extern u16 D_80099244[];
extern u16 D_800993FC[];
extern u16 D_80099410[];
extern u16 D_80099424[];
extern u16 D_80099438[];
extern u16 D_8009944C[];
extern u16 D_80099460[];
extern u16 D_80099474[];
extern u16 D_80099488[];
extern u16 D_8009949C[];
extern u16 D_800994B0[];
extern u16 D_800994C4[];
extern u16 D_800994D8[];
extern u16 D_800994EC[];
extern u16* P32 D_800A0880[];

// Fills the menu screen table D_800A0880 (pointed to by gMenuScreens) with screen descriptors D_80099064…D_800994EC
// Заповнює таблицю екранів меню D_800A0880 (на неї вказує gMenuScreens) описами екранів D_80099064…D_800994EC
void Menu_InitScreens(void) {
    gMenuScreens = (MenuScreen* P32*)D_800A0880;
    D_800A0880[0] = D_80099064;
    D_800A0880[1] = D_80099078;
    D_800A0880[2] = D_8009908C;
    D_800A0880[3] = D_800990A0;
    D_800A0880[4] = D_800990B4;
    D_800A0880[5] = D_800990C8;
    D_800A0880[7] = D_800990DC;
    D_800A0880[8] = D_800990F0;
    D_800A0880[9] = D_80099104;
    D_800A0880[24] = D_80099118;
    D_800A0880[25] = D_8009912C;
    D_800A0880[51] = D_800993E8;
    D_800A0880[39] = D_80099140;
    D_800A0880[27] = D_80099154;
    D_800A0880[29] = D_80099168;
    D_800A0880[30] = D_8009917C;
    D_800A0880[31] = D_80099190;
    D_800A0880[32] = D_800991A4;
    D_800A0880[33] = D_800991B8;
    D_800A0880[36] = D_800991CC;
    D_800A0880[34] = D_800991E0;
    D_800A0880[35] = D_800991F4;
    D_800A0880[38] = D_80099208;
    D_800A0880[40] = D_8009921C;
    D_800A0880[58] = D_800992E4;
    D_800A0880[6] = D_800992F8;
    D_800A0880[10] = D_8009926C;
    D_800A0880[13] = D_80099280;
    D_800A0880[14] = D_80099294;
    D_800A0880[17] = D_800992A8;
    D_800A0880[18] = D_800992BC;
    D_800A0880[23] = D_800992D0;
    D_800A0880[12] = D_8009930C;
    D_800A0880[11] = D_80099320;
    D_800A0880[16] = D_80099334;
    D_800A0880[15] = D_80099348;
    D_800A0880[20] = D_8009935C;
    D_800A0880[21] = D_80099370;
    D_800A0880[22] = D_80099384;
    D_800A0880[19] = D_80099398;
    D_800A0880[28] = D_800993AC;
    D_800A0880[37] = D_800993C0;
    D_800A0880[42] = D_800993D4;
    D_800A0880[50] = D_80099230;
    D_800A0880[48] = D_80099258;
    D_800A0880[47] = D_80099244;
    D_800A0880[43] = D_800993FC;
    D_800A0880[44] = D_80099410;
    D_800A0880[45] = D_80099424;
    D_800A0880[46] = D_80099438;
    D_800A0880[49] = D_8009944C;
    D_800A0880[26] = D_80099460;
    D_800A0880[41] = D_80099474;
    D_800A0880[53] = D_80099488;
    D_800A0880[54] = D_8009949C;
    D_800A0880[55] = D_800994B0;
    D_800A0880[52] = D_800994C4;
    D_800A0880[56] = D_800994D8;
    D_800A0880[57] = D_800994EC;
}

// Sets bits 0 and 1 in the flags of screen gMenuScreens[i], timer = 0x7FFF
// Ставить біти 0 і 1 у flags екрана gMenuScreens[i], timer = 0x7FFF
void MenuScreen_Activate(s32 i) {
    MenuScreen* P32* t = gMenuScreens;

    t[i]->flags |= 3;
    t[i]->timer = 0x7FFF;
}

// Clears the low byte of flags and timer in all 0x3B screens of gMenuScreens, sets current screen k in gMenuState (+0
// and +2), entry k in gActiveScreen and marks it via MenuScreen_Activate
// Скидає молодший байт flags і timer в усіх 0x3B екранах gMenuScreens, ставить поточний екран k у gMenuState (+0 і +2),
// запис k — у gActiveScreen і позначає його через MenuScreen_Activate
void MenuScreens_ResetTo(s32 k) {
    s32 i;
    s16* P32* t; // flags is read as s16 (lh): with a u16 field the function is one instruction shorter / flags читається як s16 (lh): з полем u16 функція на інструкцію коротша
    MenuState* g;

    for (i = 0, t = (s16* P32*)gMenuScreens; i < 0x3B; i++, t++) {
        (*t)[0] &= ~0xFF; // flags
        (*t)[1] = 0; // timer
    }
    g = MS;
    g->screen = k;
    g->next = k;
    gActiveScreen = gMenuScreens[(s16)k];
    MenuScreen_Activate((s16)k);
}

// Index of the first item of p->items with flag 0x1000 in flags; if there is none — 0
// Індекс першого пункту p->items з прапорцем 0x1000 у flags; якщо такого немає — 0
s16 MenuItem_FindMarked(MenuScreen* p) {
    s16 r = 0;
    s32 i;
    SceneElem* b = p->items;

    if (b != NULL) {
        for (i = 0; i < p->count; i++) {
            if (b[i].flags & 0x1000) {
                r = i;
                break;
            }
        }
    }
    return r;
}

// Index of the first available element of type 12, 13 or 0x11 of array p->unk10 (0x78 bytes each); conditions by the
// flags in word 0: 0x40000000 — only when the controller type (D_800D70E0[1] >> 4) equals 8; the rest — as in
// MenuItem_FindPrev. If there is none — 0
// The second parameter is unused, but Menu_ValidateBeforeShow passes it (a1 = s3 in the original)
// Індекс першого доступного елемента типу 12, 13 чи 0x11 масиву p->unk10 (по 0x78 байтів); умови за прапорцями в слові
// 0: 0x40000000 — лише коли тип контролера (D_800D70E0[1] >> 4) дорівнює 8; решта — як у MenuItem_FindPrev. Якщо такого
// немає — 0
// Другий параметр не використовується, але Menu_ValidateBeforeShow його передає (a1 = s3 в оригіналі)
s16 MenuItem_FindFirstAvail(u8* p, s32 unused) {
    s16 r = 0;
    s32 i;
    u8* b = *(u8* P32*)(p + 0x10);

    if (b != NULL) {
        for (i = 0; i < *(s16*)(p + 8); i++) {
            u8* e = b + i * 0x78;

            if ((*(s16*)(e + 8) == 12 || *(s16*)(e + 8) == 13) || *(s16*)(e + 8) == 0x11) {
                u32 fl = *(u32*)e;

                if ((fl & 0x40000000) && (D_800D70E0[1] >> 4) != 8) {
                    continue;
                }
                if ((fl & 0x2000000) && D_800D7428[MS->player].unk4 != 1) {
                    continue;
                }
                if ((fl & 0x10000000) && gSave.unk1B == 0) {
                    continue;
                }
                if ((fl & 0x8000000) && gSave.mode != 4) {
                    continue;
                }
                if ((fl & 0x4000000) && gSave.mode == 4) {
                    continue;
                }
                r = i;
                break;
            }
        }
    }
    return r;
}

void func_80080C04(void) {
    u8 s = MS->song;

    func_80080C50();
    Menu_SetItemMask(0);
    func_80063BFC();
    MS->song = s;
}

void func_80080C50(void) {
    s32 i;

    for (i = 0; i < 59; i++) {
        gActiveScreen = gMenuScreens[i];
        if (gActiveScreen != NULL) {
            gActiveScreen->sel = MenuItem_FindMarked(gActiveScreen);
        }
    }
}

void func_80080CC8(void) {
    Mem_Set32(gPlayerRecs, 0, 0xD8);
    Mem_Set32(&gSave, 0, 0x100);
}

// Fills a 512×512 VRAM area from (0, 0) with black and waits for the frame to change
// Заливає чорним ділянку VRAM 512×512 від (0, 0) і чекає зміни кадру
void Frame_ClearVram(void) {
    ClearImage(&D_80088C7C, 0, 0, 0);
    Frame_ClearFlip();
    Frame_WaitFlip();
}
