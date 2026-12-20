#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "vlc.h"
#include "ovl_f.h"

// Whether the memory card is busy: an operation is running (phase) or there is a request (request)
// Note: exactly the form `if (a == 0 && b == 0) return 0; return 1;` gives the result directly in v0 (with || or a
// result variable GCC adds move v0,a0)
// Чи зайнята картка пам'яті: іде операція (phase) або є запит (request)
// Примітка: саме форма `if (a == 0 && b == 0) return 0; return 1;` дає результат одразу у v0 (з || чи змінною
// результату GCC додає move v0,a0)
s32 MemCard_IsBusy(void) {
    McState* mc = (McState*)gMemCard;

    if (mc->phase == 0 && mc->request == 0) {
        return 0;
    }
    return 1;
}

// Card state fields: MC — volatile (BIOS event handlers change them), MCP — the buf buffer pointer (not volatile)


// Starts reading size d to buf from block a, or sets the error flag if the card is busy
// Починає читання d байтів у buf із блока a або ставить прапорець помилки, якщо карта зайнята
void MemCard_BeginRead(s32 a, s32 b, u8* buf, s32 d) {
    if (MemCard_IsBusy() == 0) {
        CARD->block = a;
        CARD->blocksLeft = b;
        CARD->buf = buf;
        CARD->checked = d;
        CARD->ioEvents = 0;
        CARD->error = 0;
        CARD->request = 2;
    } else {
        CARD->error = 1;
    }
}

// Whether a memory card operation is in progress
// Чи триває операція з картою пам'яті
s32 MemCard_Busy(void) {
    return MemCard_IsBusy() != 0;
}

// Waits until the memory card operation ends
// Чекає, доки скінчиться операція з картою пам'яті
void MemCard_Wait(void) {
    while (MemCard_Busy() != 0) {
    }
}

// The same for writing
// Те саме для запису
void MemCard_BeginWrite(s32 a, s32 b, u8* buf, s32 d) {
    if (MemCard_IsBusy() == 0) {
        CARD->block = a;
        CARD->blocksLeft = b;
        CARD->buf = buf;
        CARD->checked = d;
        CARD->ioEvents = 0;
        CARD->error = 0;
        CARD->request = 3;
    } else {
        CARD->error = 1;
    }
}

// Starts a memory card operation (code 6 in request) with parameters a–d if the card is free; otherwise sets error = 1.
// State fields are volatile (shared with BIOS event handlers, like MC in MemCard_OnIoEnd); buf is a buffer pointer,
// not volatile (like MCP), so the scheduler moves its store after dirBlock, as in the original (matched
// 2026-10-30)
// Запускає операцію карти пам'яті (код 6 у request) з параметрами a–d, якщо карта вільна; інакше ставить error = 1.
// Поля стану — volatile (спільні з обробниками BIOS-подій, як MC у MemCard_OnIoEnd); buf — покажчик буфера, не
// volatile (як MCP), тому планувальник відсуває його запис за dirBlock, як в оригіналі (збіг 2026-10-30)
void MemCard_BeginCreate(u32 a, s32 b, u8* buf, s32 d) {
    if (MemCard_IsBusy() == 0) {
        CARD->block = a;
        CARD->blocksLeft = b;
        CARD->buf = buf;
        CARD->checked = d;
        CARD->ioEvents = 0;
        CARD->error = 0;
        CARD->dirBlock = a >> 6;
        CARD->request = 6;
    } else {
        CARD->error = 1;
    }
}

// The same as MemCard_Busy (a separate copy)
// Те саме, що MemCard_Busy (окрема копія)
s32 MemCard_Busy2(void) {
    return MemCard_IsBusy() != 0;
}

// Same as MemCard_Wait, with a separate copy of the wrapper
// Те саме, що MemCard_Wait, з окремою копією обгортки
void MemCard_Wait2(void) {
    while (MemCard_Busy2() != 0) {
    }
}

// 1 if the last operation was rejected (the card was busy)
// 1, якщо останню операцію відхилено (карта була зайнята)
s32 MemCard_GetError(void) {
    return CARD->error;
}

long _card_read(long chan, long block, unsigned char* buf);
long _card_write(long chan, long block, unsigned char* buf);

// Card state fields: both the card event handlers (interrupts) and the main code modify them, hence volatile (except
// the buf pointer, see MCP)
// Поля стану карти: їх змінюють і обробники подій карти (переривання), і основний код, тому volatile (крім покажчика
// buf, див. MCP)

// HwCARD EvSpIOE event handler (frame read or written). The first event after an operation starts (ioEvents == 1) is
// only counted. Read (phase = 2): after checked checks the frame number and checksum (retry while tries > 0), copies
// the frame data to buf and reads the next one until blocksLeft is exhausted. Write (3, 6): prepares the next frame
// (after checked — with number and checksum) and writes it; on completion, write 6 moves on to writing frame dirBlock
// Обробник події HwCARD EvSpIOE (кадр прочитано чи записано). Перша подія після запуску операції (ioEvents == 1) лише
// рахується. Читання (phase = 2): за checked перевіряє номер кадру й контрольну суму (повтор, поки tries > 0), копіює
// дані кадру в buf і читає наступний, доки blocksLeft не вичерпано. Запис (3, 6): готує наступний кадр (за checked — із
// номером і контрольною сумою) і пише його; по завершенні запис 6 переходить до запису кадру dirBlock
s32 MemCard_OnIoEnd(void) {
    u32 k;

    CARD->idleVSyncs = 0;
    CARD->infoTries = 1;
    switch ((u32)CARD->phase) {
    case 2: {
        s32 sum = 0;

        CARD->ioEvents++;
        if (CARD->ioEvents == 1) {
            break;
        }
        for (k = 2; k < 32; k++) {
            sum += (CARD->frame[k] ^ CARD->frame[32 - k]) + k;
        }
        if (CARD->checked != 0 && (CARD->frame[0] != CARD->block || CARD->frame[1] != sum)) {
            if (CARD->tries > 0) {
                CARD->tries--;
                _card_read(CARD->chan, CARD->block, (u8*)CARD->frame);
            } else {
                CARD->error = 1;
                CARD->phase = 0;
                _card_info(CARD->chan);
            }
            break;
        }
        if (CARD->checked != 0) {
            Mem_Copy8(CARD->buf, (u8*)&CARD->frame[2], 0x78);
            CARD->buf += 0x78;
        } else {
            Mem_Copy8(CARD->buf, (u8*)CARD->frame, 0x80);
            CARD->buf += 0x80;
        }
        CARD->tries = 3;
        CARD->block++;
        CARD->blocksLeft--;
        if (CARD->blocksLeft <= 0) {
            if (CARD->request == 1) {
                CARD->request = 0;
            }
            CARD->status = CARD->chan;
            CARD->phase = 0;
            _card_info(CARD->chan);
        } else {
            _card_read(CARD->chan, CARD->block, (u8*)CARD->frame);
        }
        break;
    }
    case 1:
        break;
    case 3:
    case 6: {
        s32 sum = 0;

        CARD->ioEvents++;
        if (CARD->ioEvents == 1) {
            break;
        }
        CARD->blocksLeft--;
        if (CARD->blocksLeft <= 0) {
            if (CARD->phase == 6) {
                CARD->block = CARD->dirBlock;
                CARD->blocksLeft = 1;
                CARD->buf = gMemCard + (CARD->dirBlock * 128 + 0x9B0);
                CARD->checked = 0;
                CARD->ioEvents = 0;
                CARD->error = 0;
                CARD->request = 3;
            } else {
                CARD->status = CARD->chan;
            }
            CARD->phase = 0;
            _card_info(CARD->chan);
        } else {
            CARD->tries = 3;
            CARD->block++;
            if (CARD->checked != 0) {
                CARD->buf += 0x78;
                Mem_Copy8((u8*)&CARD->frame[2], CARD->buf, 0x78);
                for (k = 2; k < 32; k++) {
                    sum += (CARD->frame[k] ^ CARD->frame[32 - k]) + k;
                }
                CARD->frame[0] = CARD->block;
                CARD->frame[1] = sum;
            } else {
                CARD->buf += 0x80;
                Mem_Copy8((u8*)CARD->frame, CARD->buf, 0x80);
            }
            _card_write(CARD->chan, CARD->block, (u8*)CARD->frame);
        }
        break;
    }
    default:
        CARD->phase = 0;
        _card_info(CARD->chan);
        break;
    }
    return 0;
}


// HwCARD EvSpNEW handler (new card): resets idleVSyncs, retry counter infoTries = 1; in states 2, 3, 6 clears the
// request and repeats _card_info for channel chan
// Обробник HwCARD EvSpNEW (нова карта): скидає idleVSyncs, лічильник спроб infoTries = 1; у станах 2, 3, 6 скидає запит
// і повторює _card_info для каналу chan
s32 MemCard_OnHwNewCard(void) {
    CARD->idleVSyncs = 0;
    CARD->infoTries = 1;
    switch ((u32)CARD->phase) {
        case 2:
        case 3:
        case 6:
            CARD->phase = 0;
            CARD->request = 0;
            CARD->loaded = 0;
            CARD->error = 1;
            _card_info(CARD->chan);
            break;
        default:
            CARD->request = 0;
            CARD->phase = 0;
            _card_info(CARD->chan);
            break;
    }
    return 0;
}

// HwCARD EvSpTIMOUT event handler: during a frame read (phase = 2) or write (3, 6) retries
// until counter tries is exhausted (for writes checks != 0); otherwise aborts the operation with error -3
// Обробник події HwCARD EvSpTIMOUT: під час читання (phase = 2) або запису (3, 6) кадру повторює спробу,
// поки лічильник tries не вичерпано (для запису перевіряє != 0); інакше скидає операцію з помилкою -3
s32 MemCard_OnHwTimeout(void) {
    CARD->idleVSyncs = 0;
    switch ((u32)CARD->phase) {
        case 2:
            if (CARD->tries > 0) {
                CARD->tries--;
                _card_read(CARD->chan, CARD->block, (u8*)CARD->frame);
            } else {
                CARD->error = 1;
                CARD->request = 0;
                CARD->phase = 0;
                CARD->loaded = 0;
                CARD->status = -3;
                _card_info(CARD->chan);
            }
            break;
        case 3:
        case 6:
            if (CARD->tries != 0) {
                CARD->tries--;
                _card_write(CARD->chan, CARD->block, (u8*)CARD->frame);
            } else {
                CARD->error = 1;
                CARD->request = 0;
                CARD->phase = 0;
                CARD->loaded = 0;
                CARD->status = -3;
                _card_info(CARD->chan);
            }
            break;
        default:
            CARD->error = 1;
            CARD->request = 0;
            CARD->phase = 0;
            _card_info(CARD->chan);
            break;
    }
    return 0;
}

// HwCARD EvSpERROR event handler: same as MemCard_OnHwTimeout, but for writes also checks the counter as > 0
// Обробник події HwCARD EvSpERROR: те саме, що MemCard_OnHwTimeout, але й для запису перевіряє лічильник як > 0
s32 MemCard_OnHwError(void) {
    CARD->idleVSyncs = 0;
    switch ((u32)CARD->phase) {
        case 2:
            if (CARD->tries > 0) {
                CARD->tries--;
                _card_read(CARD->chan, CARD->block, (u8*)CARD->frame);
            } else {
                CARD->error = 1;
                CARD->request = 0;
                CARD->phase = 0;
                CARD->loaded = 0;
                CARD->status = -3;
                _card_info(CARD->chan);
            }
            break;
        case 3:
        case 6:
            if (CARD->tries > 0) {
                CARD->tries--;
                _card_write(CARD->chan, CARD->block, (u8*)CARD->frame);
            } else {
                CARD->error = 1;
                CARD->request = 0;
                CARD->phase = 0;
                CARD->loaded = 0;
                CARD->status = -3;
                _card_info(CARD->chan);
            }
            break;
        default:
            CARD->error = 1;
            CARD->request = 0;
            CARD->phase = 0;
            _card_info(CARD->chan);
            break;
    }
    return 0;
}

// Memory card state step (phase): 1 — after a read (_card_read of the header or a _card_info retry), otherwise
// — load (_card_load) or handling of result request: 2 — read again, 3/6 — write 0x80 bytes (with a word checksum if
// checked), the rest — _card_info. The `<< 2` shift in index [0x20 - i] gives the original addu order
// Крок стану картки пам'яті (phase): 1 — після читання (_card_read заголовка або повтор _card_info), інакше —
// завантаження (_card_load) або обробка результату request: 2 — повторне читання, 3/6 — запис 0x80 байтів (з
// контрольною сумою слів, якщо checked), решта — _card_info. Зсув `<< 2` в індексі [0x20 - i] дає оригінальний порядок
// addu
long _card_load(long chan);


// Event «software I/O is over»: goes on to the next step of the current operation (load, directory, read, write with a
// checksum)
// Подія «програмне введення-виведення завершено»: переходить до наступного кроку операції (завантаження, каталог,
// читання, запис із контрольною сумою)
s32 MemCard_OnSwIoEnd(void) {
    u32 i;
    s32 sum;

    CARD->idleVSyncs = 0;
    CARD->infoTries = 1;
    if ((i = CARD->phase) == 1) {
        CARD->loaded = 1;
        if (CARD->request != 0) {
            CARD->status = -3;
            CARD->request = 0;
            CARD->phase = 0;
            CARD->loaded = 0;
            _card_info(CARD->chan);
        } else {
            CARD->block = 0;
            CARD->blocksLeft = 0x10;
            CARD->checked = 0;
            CARD->ioEvents = 0;
            CARD->error = 0;
            CARD->tries = 3;
            CARD->phase = 2;
            CARD->request = 1;
            CARD->buf = (u8*)CARD->dir;
            _card_read(CARD->chan, CARD->block, (u8*)CARD->frame);
        }
    } else {
        sum = 0;
        if (CARD->changed != 0 && CARD->loaded == 0) {
        CARD->changed = 1;
        CARD->phase = 1;
        _card_load(CARD->chan);
    } else {
        if (CARD->request == 5) {
            CARD->loaded = 1;
            CARD->request = 6;
        }
        if (CARD->request == 2) {
            CARD->tries = 3;
            CARD->phase = 2;
            CARD->request = 0;
            CARD->status = -4;
            _card_read(CARD->chan, CARD->block, (u8*)CARD->frame);
        } else if (CARD->request == 3 || CARD->request == 6) {
            CARD->tries = 3;
            CARD->phase = CARD->request;
            CARD->request = 0;
            if (CARD->checked != 0) {
                Mem_Copy8((u8*)&CARD->frame[2], CARD->buf, 0x78);
                for (i = 2; i < 0x20; i++) {
                    sum += (((s32*)CARD->frame)[i] ^ *(s32*)(gMemCard + ((0x20 - i) << 2) + 0x914)) + i;
                }
                CARD->frame[0] = CARD->block;
                CARD->frame[1] = sum;
            } else {
                Mem_Copy8((u8*)CARD->frame, CARD->buf, 0x80);
            }
            CARD->status = -5;
            _card_write(CARD->chan, CARD->block, (u8*)CARD->frame);
        } else {
            CARD->phase = 0;
            _card_info(CARD->chan);
        }
    }
    }
    return 0;
}


INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005B5E8);

long _card_clear(long chan);

// SwCARD EvSpNEW event handler (new or unformatted card) depending on the current operation 8F4: read or write (2, 3,
// 6) aborts with error -3; for 1 sets -1 and, if formatting is in progress (8F8 = 5), moves it to state 6; for 1 and 4
// (after _card_clear) requests _card_info again; for the rest sets -2 and starts _card_clear (phase = 4)
// Обробник події SwCARD EvSpNEW (нова або неформатована карта) залежно від поточної операції 8F4: читання чи запис (2,
// 3, 6) скидає з помилкою -3; для 1 ставить -1 і, якщо йде форматування (8F8 = 5), переводить його в стан 6; для 1 і 4
// (після _card_clear) знову запитує _card_info; для решти ставить -2 і запускає _card_clear (phase = 4)
s32 MemCard_OnSwNewCard(void) {
    CARD->idleVSyncs = 0;
    CARD->infoTries = 1;
    switch ((u32)CARD->phase) {
        case 2:
        case 3:
        case 6:
            CARD->status = -3;
            CARD->request = 0;
            CARD->phase = 0;
            CARD->loaded = 0;
            CARD->error = 1;
            _card_info(CARD->chan);
            break;
        case 1:
            CARD->status = -1;
            if (CARD->request == 5) {
                CARD->loaded = 1;
                CARD->request = 6;
            } else {
                CARD->request = 0;
            }
        case 4:
            CARD->phase = 0;
            _card_info(CARD->chan);
            break;
        case 5:
        default:
            CARD->status = -2;
            CARD->request = 0;
            CARD->phase = 4;
            CARD->loaded = 0;
            _card_clear(CARD->chan);
            break;
    }
    return 0;
}

// SwCARD EvSpTIMOUT handler: in state 0 decrements retry counter infoTries, and when it is exhausted, aborts the
// request with error -3 and sets the counter to 1; in other states aborts the request with error -3 at once.
// At the end calls _card_info for the channel from field chan. Same form as MemCard_OnSwError: _card_info in each
// branch, case 1–3 and 4–6 + default in two groups (this yields jump table 0..6)
// Обробник SwCARD EvSpTIMOUT: у стані 0 зменшує лічильник спроб infoTries, а коли він вичерпаний, скидає запит із
// помилкою
// -3 і ставить лічильник 1; в інших станах одразу скидає запит з помилкою -3. Наприкінці викликає _card_info для каналу
// з поля chan. Та сама форма, що й MemCard_OnSwError: _card_info у кожній гілці, case 1–3 і 4–6 + default — двома
// групами (так виходить таблиця переходів 0..6)
s32 MemCard_OnSwTimeout(void) {
    CARD->idleVSyncs = 0;
    CARD->error = 1;
    switch ((u32)CARD->phase) {
        case 0:
            if (CARD->infoTries > 0) {
                CARD->infoTries = CARD->infoTries - 1;
            } else {
                CARD->status = -3;
                CARD->request = 0;
                CARD->phase = 0;
                CARD->loaded = 0;
                CARD->infoTries = 1;
            }
            _card_info(CARD->chan);
            break;
        case 1:
        case 2:
        case 3:
            CARD->status = -3;
            CARD->request = 0;
            CARD->phase = 0;
            CARD->loaded = 0;
            _card_info(CARD->chan);
            break;
        case 4:
        case 5:
        case 6:
        default:
            CARD->status = -3;
            CARD->request = 0;
            CARD->phase = 0;
            CARD->loaded = 0;
            _card_info(CARD->chan);
            break;
    }
    RODATA_PAD(); // in the original TU the MemCard_OnSwError jump table is 8-aligned / у TU оригіналу таблиця переходів MemCard_OnSwError вирівняна на 8
    return 0;
}

// SwCARD EvSpERROR handler: in state 0 decrements retry counter infoTries, and when it is exhausted, aborts the request
// with error -3 and sets the counter to 1; in other states aborts the request with error -3 at once.
// At the end calls _card_info for the channel from field chan
// Обробник SwCARD EvSpERROR: у стані 0 зменшує лічильник спроб infoTries, а коли він вичерпаний, скидає запит із
// помилкою
// -3 і ставить лічильник 1; в інших станах одразу скидає запит з помилкою -3. Наприкінці викликає _card_info для каналу
// з поля chan
s32 MemCard_OnSwError(void) {
    CARD->idleVSyncs = 0;
    CARD->error = 1;
    switch ((u32)CARD->phase) {
        case 0:
            if (CARD->infoTries > 0) {
                CARD->infoTries = CARD->infoTries - 1;
            } else {
                CARD->status = -3;
                CARD->request = 0;
                CARD->phase = 0;
                CARD->loaded = 0;
                CARD->infoTries = 1;
            }
            _card_info(CARD->chan);
            break;
        case 1:
        case 2:
        case 3:
            CARD->status = -3;
            CARD->request = 0;
            CARD->phase = 0;
            CARD->loaded = 0;
            _card_info(CARD->chan);
            break;
        case 4:
        case 5:
        case 6:
        default:
            CARD->status = -3;
            CARD->request = 0;
            CARD->phase = 0;
            CARD->loaded = 0;
            _card_info(CARD->chan);
            break;
    }
    return 0;
}

// Memory card VSync handler: if a request has been pending for over 60 frames, aborts it with error -3, then calls the
// previous handler
// Обробник VSync карти пам'яті: якщо запит очікує понад 60 кадрів, скидає його з помилкою -3, далі викликає попередній
// обробник
void MemCard_VSyncHandler(void) {
    if ((u32)CARD->idleVSyncs++ >= 0x3D) {
        CARD->idleVSyncs = 0;
        CARD->request = 0;
        CARD->phase = 0;
        CARD->loaded = 0;
        CARD->status = -3;
        CARD->error = 1;
        _card_info(CARD->chan);
    }
    {
        void (*fn)(void) = (void (*)(void))CARD->prevVSyncCb;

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
    if (CARD->eventUsers == 0) {
        DisableInterrupts();
        CARD->events[0] = OpenEvent(0xF4000001, 4, 0x1000, MemCard_OnSwIoEnd);
        CARD->events[1] = OpenEvent(0xF4000001, 0x8000, 0x1000, MemCard_OnSwError);
        CARD->events[2] = OpenEvent(0xF4000001, 0x100, 0x1000, MemCard_OnSwTimeout);
        CARD->events[3] = OpenEvent(0xF4000001, 0x2000, 0x1000, MemCard_OnSwNewCard);
        CARD->events[4] = OpenEvent(0xF0000011, 4, 0x1000, MemCard_OnIoEnd);
        CARD->events[5] = OpenEvent(0xF0000011, 0x8000, 0x1000, MemCard_OnHwError);
        CARD->events[6] = OpenEvent(0xF0000011, 0x100, 0x1000, MemCard_OnHwTimeout);
        CARD->events[7] = OpenEvent(0xF0000011, 0x2000, 0x1000, MemCard_OnHwNewCard);
        EnableEvent(CARD->events[0]);
        EnableEvent(CARD->events[1]);
        EnableEvent(CARD->events[2]);
        EnableEvent(CARD->events[3]);
        EnableEvent(CARD->events[4]);
        EnableEvent(CARD->events[5]);
        EnableEvent(CARD->events[6]);
        EnableEvent(CARD->events[7]);
        EnableInterrupts();
    }
    CARD->eventUsers += 1;
}

s32 DisableEvent(s32 ev);
s32 CloseEvent(s32 ev);

// Decrements open counter 0x8C8 and, when it reaches zero, disables and closes the eight memory card events
// (gMemCard+0x8D4…0x8F0)
// Зменшує лічильник відкриттів 0x8C8 і, коли той доходить до нуля, вимикає й закриває вісім подій карти пам'яті
// (gMemCard+0x8D4…0x8F0)
void MemCard_CloseEvents(void) {
    if (--CARD->eventUsers == 0) {
        DisableInterrupts();
        DisableEvent(CARD->events[0]);
        DisableEvent(CARD->events[1]);
        DisableEvent(CARD->events[2]);
        DisableEvent(CARD->events[3]);
        DisableEvent(CARD->events[4]);
        DisableEvent(CARD->events[5]);
        DisableEvent(CARD->events[6]);
        DisableEvent(CARD->events[7]);
        CloseEvent(CARD->events[0]);
        CloseEvent(CARD->events[1]);
        CloseEvent(CARD->events[2]);
        CloseEvent(CARD->events[3]);
        CloseEvent(CARD->events[4]);
        CloseEvent(CARD->events[5]);
        CloseEvent(CARD->events[6]);
        CloseEvent(CARD->events[7]);
        EnableInterrupts();
    }
}

// Installs the card's VSync handler; nested calls are counted
// Встановлює обробник VSync для карти; вкладені виклики лічить
void MemCard_HookVSync(void) {
    if (CARD->vsyncHooks == 0) {
        DisableInterrupts();
        CARD->prevVSyncCb = VSyncCallback(MemCard_VSyncHandler);
        EnableInterrupts();
    }
    CARD->vsyncHooks += 1;
}

// Restores the previous VSync handler after the last user
// Повертає попередній обробник VSync після останнього користувача
void MemCard_UnhookVSync(void) {
    if (--CARD->vsyncHooks == 0) {
        DisableInterrupts();
        VSyncCallback(CARD->prevVSyncCb);
        CARD->prevVSyncCb = 0;
        EnableInterrupts();
    }
}

// Forgets the state of the card module
// Забуває стан модуля карти
void MemCard_ClearState(void) {
    gMemCard = NULL;
}

// Memory the card module needs
// Скільки пам'яті потребує модуль карти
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
        *(s32*)(m) = port << 4;
        return (s32)m;
    } else {
        return 0;
    }
}

// Resets the memory card state (port from the first word of the state), installs the VSync handler and requests
// _card_info
// Скидає стан карти пам'яті (порт із першого слова стану), ставить обробник VSync і запитує _card_info
void MemCard_Start(void) {
    McState* m = (McState*)gMemCard;
    s32 c = *(volatile s32*)m;

    m->phase = 0;
    m->request = 0;
    *(u8* P32 volatile*)((u8*)m + 0x910) = NULL;
    m->chan = c;
    m->status = -2;
    m->loaded = 0;
    m->changed = 1;
    m->checked = 0;
    m->ioEvents = 0;
    m->block = 0;
    m->tries = 3;
    m->unk9AC = 3;
    m->infoTries = 1;
    m->error = 0;
    m->idleVSyncs = 0;
    bzero((u8*)m + 0x914, 0x80);
    bzero((u8*)CARD->dir, 0x800);
    MemCard_HookVSync();
    MemCard_OpenEvents();
    _card_info(CARD->chan);
}

// Closes the card events and restores the previous VSync handler
// Закриває події карти й повертає попередній обробник VSync
void MemCard_Shutdown(void) {
    MemCard_CloseEvents();
    MemCard_UnhookVSync();
}

// State of the card: 0 and above — working, negative — error codes; port is not used
// Стан карти: від 0 — працює, від'ємні — коди помилок; port не використано
s32 MemCard_GetStatus(s32 port) {
    return CARD->status;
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

// Polls the memory card state (MemCard_GetStatus — word status); on -3 polls once more. Returns 1 if the state is
// -2, -1 or ≥ 0, otherwise 0 (other negative codes).
// Опитує стан карти пам'яті (MemCard_GetStatus — слово status); на -3 опитує ще раз. Повертає 1, якщо стан -2, -1
// або ≥ 0, інакше 0 (інші від'ємні коди).
s32 MemCard_StatusOk(s32 x) {
    s32 r;

    r = MemCard_GetStatus(x);
    if (r == -2) {
        return 1;
    }
    if (r == -3) {
        r = MemCard_GetStatus(x);
        if (r == -2) {
            return 1;
        }
        if (r == -1) {
            return 1;
        }
        if (r >= 0) {
            return 1;
        }
        return 0;
    }
    if (r == -1) {
        return 1;
    }
    if (r >= 0) {
        return 1;
    }
    return 0;
}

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
            *(volatile u8*)((u8*)CARD->dir) = 'M';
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
        McState* s = (McState*)gMemCard;

        s->block = 1;
        s->blocksLeft = 0xF;
        s->buf = (u8*)s + 0xA30;
        s->checked = 0;
        s->ioEvents = 0;
        s->error = 0;
        s->dirBlock = 0;
        s->request = 5;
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
            if (CARD->used[i] == 1 && strcmp(name, CARD->names[i]) == 0) {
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
// (the path string in format gFmtCardPath is built but not used afterwards)
// Запускає читання файлу name з карти в buf (size байтів, кадрами по 128; MemCard_BeginRead — операція 2, читання).
// Повертає кількість кадрів або 0
// (рядок шляху за форматом gFmtCardPath будується, але далі не використовується)
s32 MemCard_ReadFile(u8* name, void* buf, u32 size) {
    char path[0x100];
    s32 r = 0;
    s32 n;
    u32 blocks;

    if (size != 0) {
        n = MemCard_FindFile((char*)name);
        if (n != 0) {
            sprintf(path, gFmtCardPath, (u32)CARD->port >> 4, name);
            blocks = (size + 0x7F) >> 7;
            MemCard_BeginRead(n << 6, blocks, buf, r);
            if (MemCard_GetError() == 0) {
                r = blocks;
            }
        }
    }
    return r;
}

// State of block i in the card's directory (read if needed); -1 — there is no such block
// Стан блока i в каталозі карти (за потреби читає каталог); -1 — такого блока немає
s32 MemCard_DirState(u32 i) {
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
            if (MemCard_DirState(j) != 2) {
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
    u8* d = (u8*)CARD->dir;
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

    sprintf(path, gFmtCardPath, (u32)CARD->port >> 4, name);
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

// Recomputes the checksums of all ten save slots
// Перераховує контрольні суми всіх десяти слотів збереження
void Save_UpdateChecksums(void) {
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
    Mem_Copy32(gSaveFile->hdr, gSaveHeader, 0x200);
    m = (u8*)gSaveFile;
    for (i = 0; i < 10; i++) {
        *(s32*)(m + i * 0x1E4 + 0x854) = 1;
    }
    MemCard_OpenState(0, gSaveFile->mcState);
}

// Forgets the state of the card module
// Забуває стан модуля карти
void SaveMenu_FreeCard(void) {
    MemCard_ClearState();
}

extern s32 gSaveScreenFrames;
void Save_Write(void);
extern s32 gCardOpBusy;
extern s32 gCardOpDone;
extern s32 gCardOpRetries;
extern s32 gCardOp;

// Memory card operation step: a != 0 starts operation a (gCardOp) with three retries; while flag gCardOpBusy is set,
// calls Save_Write and writes a to gSaveFile + 8. Otherwise, on a card error, repeats Save_Write while retries
// remain, and when there are none or the card is free, sets code -2 at gSaveFile + 0x10, state 4/5 (error) or 8/9 (for
// operation 0x11 — 5 and 9) at +8 and finishes the operation (gCardOpDone = 1)
// Крок операції з картою пам'яті: a != 0 починає операцію a (gCardOp) з трьома повторами; поки прапорець gCardOpBusy
// стоїть, викликає Save_Write і пише a в gSaveFile + 8. Інакше за помилки карти повторює Save_Write, поки є
// спроби, а коли їх немає чи карта вільна — ставить у gSaveFile + 0x10 код -2, у +8 стан 4/5 (помилка) чи 8/9 (для
// операції 0x11 — 5 і 9) і завершує операцію (gCardOpDone = 1)
void MemCard_StepOp(s32 a) {
    if (a != 0) {
        gCardOpBusy = 1;
        gCardOpDone = 0;
        gCardOpRetries = 3;
        gCardOp = a;
    } else if (gCardOpBusy == 0) {
        goto check;
    }
    Save_Write();
    gSaveScreenFrames = 0;
    gCardOpBusy = 0;
    gSaveFile->state = a;
    return;
check:
    if (MemCard_GetError() != 0) {
        if (gCardOpRetries != 0) {
            gCardOpRetries--;
            Save_Write();
            return;
        }
        gSaveFile->cardRes = -2;
        if (gCardOp == 0x11) {
            gSaveFile->state = 5;
        } else {
            gSaveFile->state = 4;
        }
    } else {
        if (MemCard_Busy2() != 0) {
            return;
        }
        gSaveFile->cardRes = -2;
        if (gCardOp == 0x11) {
            gSaveFile->state = 9;
        } else {
            gSaveFile->state = 8;
        }
    }
    gSaveScreenFrames = 0;
    gCardOpDone = 1;
    gCardOpBusy = 0;
    gCardOpRetries = 0;
}

extern s32 gFormatBusy;
extern s32 gFormatDone;
extern s32 gFormatRetries;

// Memory card format step (like MemCard_StepOp): a != 0 starts it with five attempts. While flag gFormatBusy is set: if
// MemCard_GetStatus(0) gives -1 and attempts remain — MemCard_StartFormat (success — state 0x10, failure — one attempt
// less), otherwise finishes with state 6. Without the flag: result -3 — error -2 and state 6; -6, -1, -5 — nothing; the
// rest — error -2 and state 0x15
// Крок форматування карти пам'яті (як MemCard_StepOp): a != 0 починає його з п'ятьма спробами. Поки прапорець
// gFormatBusy стоїть: якщо MemCard_GetStatus(0) дає -1 і спроби є — MemCard_StartFormat (успіх — стан 0x10, невдача —
// на одну спробу менше), інакше завершує зі станом 6. Без прапорця: результат -3 — помилка -2 і стан 6; -6, -1, -5 —
// нічого; решта — помилка -2 і стан 0x15
void MemCard_StepFormat(s32 a) {
    s32 r;

    if (a != 0) {
        gFormatBusy = 1;
        gFormatDone = 0;
        gFormatRetries = 5;
    } else if (gFormatBusy == 0) {
        goto check;
    }
    if (MemCard_GetStatus(0) == -1 && gFormatRetries != 0) {
        if (MemCard_StartFormat() == 0) {
            gFormatBusy = 0;
            gSaveScreenFrames = 0;
            gSaveFile->state = 0x10;
        } else {
            gFormatRetries--;
        }
    } else {
        gFormatDone = 1;
        gFormatBusy = 0;
        gFormatRetries = 0;
        gSaveScreenFrames = 0;
        gSaveFile->state = 6;
    }
    return;
check:
    r = MemCard_GetStatus(0);
    if (r == -3) {
        gFormatDone = 1;
        gFormatRetries = 0;
        gSaveScreenFrames = 0;
        gFormatBusy = 0;
        gSaveFile->cardRes = -2;
        gSaveFile->state = 6;
    } else if (r != -6 && r != -1 && r != -5) {
        gFormatDone = 1;
        gFormatRetries = 0;
        gSaveScreenFrames = 0;
        gFormatBusy = 0;
        gSaveFile->cardRes = -2;
        gSaveFile->state = 0x15;
    }
}

void MemCard_SaveFileBuf(void);
// Polls the memory card in port 0 (MemCard_GetStatus) and, if the state changed relative to gSaveFile + 0x10, updates
// flags 0–6 of gSaveFile: [0] — card present (1) / new or unformatted (2) / absent (0); for a working card looks up the
// save file: found after state -4 — verifies ten entries (corrupted — [6] = 1), otherwise reads the file; not found —
// there is space ([5]) or not ([4]).
// Returns byte [0]
// Опитує карту пам'яті в порту 0 (MemCard_GetStatus) і, якщо стан змінився щодо gSaveFile + 0x10, оновлює прапорці 0–6
// gSaveFile: [0] — карта є (1) / нова чи не відформатована (2) / немає (0); для робочої карти шукає файл збереження:
// знайдено після стану -4 — перевіряє десять записів (зіпсовані — [6] = 1), інакше читає файл; не знайдено — є місце
// ([5]) чи ні ([4]).
// Повертає байт [0]
u8 SaveMenu_UpdateCard(void) {
    s32 r = MemCard_GetStatus(0);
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
            if (MemCard_FindFile((char*)gSaveFileName) != 0) {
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

// Creates an empty save file and starts the card module
// Створює порожній файл збережень і запускає модуль карти
void SaveMenu_Open(void) {
    Save_InitDefault();
    MemCard_Start();
}

// Stops the card module
// Зупиняє модуль карти
void SaveMenu_Close(void) {
    MemCard_Shutdown();
    SaveMenu_FreeCard();
}

// Save file on the card: 0x1B24 bytes from buffer gSaveFile + 0x20
// Файл збереження на карті: 0x1B24 байти з буфера gSaveFile + 0x20
void MemCard_SaveFileBuf(void) {
    MemCard_ReadFile(gSaveFileName, gSaveFile->hdr, 0x1B24);
}

// Writes the save file to the card
// Записує файл збережень на карту
void Save_Write(void) {
    Save_UpdateChecksums();
    MemCard_WriteFile(gSaveFileName, gSaveFile->hdr, 0x1B24, 0);
}

extern s32 gSaveScreenFrames;

// Polls the card (SaveMenu_UpdateCard) and by its state (bytes 0–6 of gSaveFile) chooses the next save menu state
// (s16 at gSaveFile + 8), resetting frame counter gSaveScreenFrames; in states 4–9 and 0x19 changes nothing
// Опитує карту (SaveMenu_UpdateCard) і за її станом (байти 0–6 gSaveFile) вибирає наступний стан меню збереження
// (s16 у gSaveFile + 8), скидаючи лічильник кадрів gSaveScreenFrames; у станах 4–9 і 0x19 нічого не змінює
void SaveMenu_PollCard(void) {
    s16 st;
    u8* p;

    SaveMenu_UpdateCard();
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
            gSaveScreenFrames = 0;
            gSaveFile->state = 0x17;
            return;
        }
        *(s16*)(p + 8) = 0xF;
        gSaveScreenFrames = 0;
    } else if (p[0] == 0) {
        *(s16*)(p + 8) = 0x16;
        gSaveScreenFrames = 0;
    } else if (p[0] == 2) {
        *(s16*)(p + 8) = 0x15;
        gSaveScreenFrames = 0;
    } else if (p[2] == 0) {
        *(s16*)(p + 8) = 1;
        gSaveScreenFrames = 0;
    } else if (p[4] == 1) {
        *(s16*)(p + 8) = 0x14;
        gSaveScreenFrames = 0;
    } else {
        *(s16*)(p + 8) = 2;
        gSaveScreenFrames = 0;
    }
}

void Movie_SetRgb24(void);
void Movie_SetRgb16(void);
// Starts a stream from file a: b selects the mode (Movie_SetRgb24 or Movie_SetRgb16), Strm_Setup sets up CD reading
// (always returns 1); with c it also prepares SPU voices and interrupts (SndRing_Init), then Strm_ParseBlocks
// Запускає потік із файлу a: b вибирає режим (Movie_SetRgb24 чи Movie_SetRgb16), Strm_Setup налаштовує читання з CD
// (завжди повертає 1); з c ще й готує SPU-голоси та переривання (SndRing_Init), далі Strm_ParseBlocks
s32 Strm_Start(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g, s32 h, s32 k) {
    s32 ok = 1;
    s32 n;

    if (b == 0) {
        Movie_SetRgb24();
    } else {
        Movie_SetRgb16();
    }
    if (Strm_Setup(gMovieRing, SndRing_StopClock, a, k, 0x800) == 0) {
        return ok;
    }
    if (c != 0) {
        ok = SndRing_Init(gMovieSndRing, 0x400000, gMovieSpuL, 0x800000, gMovieSpuR, f, 1);
    }
    if (ok != 0) {
        n = g * h;
        Strm_WaitData(&n);
        Strm_ParseBlocks(d, e, c, b, 0);
    }
    return ok;
}

// Animated texture queue entry (6 each in gTexUploads and gTexLoads)
// Запис черги анімованих текстур (по 6 у gTexUploads і gTexLoads)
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

extern AnimTex gTexUploads[6];
extern AnimTex gTexLoads[6];

void SndBlk_CopyToRing(u8* p);

#define BSWAP32(v) ((v) >> 24 | ((v) >> 8 & 0xFF00) | ((v) & 0xFF00) << 8 | (v) << 24)

void Strm_StartSound(void);
void SndRing_StartClock(void);
void StrmBlk_CopyToRing(u8* p);
void Strm_Consume(s32 n);
// Parses stream blocks: a header of big-endian tag and size, followed by data. Sound ('Ad1x', 'ad1x', 'ad2x' —
// SndBlk_CopyToRing, 'au0x' — StrmBlk_CopyToRing) is handled only if c != 0, 'VLC0' rebuilds the VLC tables, the rest
// is skipped.
// On a video frame ('MDEC', 'MDC2') queues it into gTexLoads (kind 0, or 2 if e != 0) with coordinates a, b, for e ==
// 1 and c != 0 calls Strm_StartSound, then SndRing_StartClock and returns the frame size. 0 if the stream has ended
// Розбирає блоки потоку: заголовок із big-endian тегу й розміру, далі дані. Звук ('Ad1x', 'ad1x', 'ad2x' —
// SndBlk_CopyToRing, 'au0x' — StrmBlk_CopyToRing) обробляє лише за c != 0, 'VLC0' перебудовує таблиці VLC, решту
// пропускає.
// На кадрі відео ('MDEC', 'MDC2') ставить його в чергу gTexLoads (вид 0, а за e != 0 — 2) з координатами a, b, для e
// == 1 і c != 0 викликає Strm_StartSound, далі SndRing_StartClock і повертає розмір кадру. 0, якщо потік скінчився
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
                    if (gNumTexLoads < 6) {
                        gTexLoads[gNumTexLoads].id = (s32)p;
                        gTexLoads[gNumTexLoads].kind = 0;
                        gTexLoads[gNumTexLoads].active = d;
                        gTexLoads[gNumTexLoads].x = a;
                        gTexLoads[gNumTexLoads].y = b;
                        gTexLoads[gNumTexLoads].frame = n;
                        gNumTexLoads++;
                    }
                } else {
                    if (gNumTexLoads < 6) {
                        gTexLoads[gNumTexLoads].id = (s32)p;
                        gTexLoads[gNumTexLoads].kind = 2;
                        gTexLoads[gNumTexLoads].active = d;
                        gTexLoads[gNumTexLoads].x = a;
                        gTexLoads[gNumTexLoads].y = b;
                        gTexLoads[gNumTexLoads].frame = n;
                        gNumTexLoads++;
                    }
                }
                if (e == 1 && c != 0) {
                    Strm_StartSound();
                }
                SndRing_StartClock();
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

// Stops the movie and its sound (a) and returns the CD to the file reader
// Зупиняє відео та його звук (a) і повертає CD читачеві файлів
void Strm_StopPlayback(s32 a) {
    if (a != 0) {
        StrmSnd_Stop();
    }
    Strm_RestoreCd();
    Movie_ResetDecoder();
    CdRead_Resume();
}

s32 Strm_BufSize(s32 a, s32 b, s32 c);
s32 Movie_StateSize(void);

// Allocates streaming video and sound buffers (only missing ones: frame 0x2FD00, Movie_StateSize, ring 0x40×0x4400,
// Strm_StateSize), prepares VLC (Vlc_Init) and sets SPU addresses 0xFFB0 and 0x47FB0; if all are present —
// Movie_ResetDecoder and 1, otherwise Movie_FreeBuffers and 0
// Виділяє буфери потокового відео й звуку (лише відсутні: кадр 0x2FD00, Movie_StateSize, кільце 0x40×0x4400,
// Strm_StateSize), готує VLC (Vlc_Init) і задає адреси SPU 0xFFB0 і 0x47FB0; якщо все є — Movie_ResetDecoder і 1,
// інакше Movie_FreeBuffers і 0
s32 Movie_AllocBuffers(void) {
    if (gMovieBuf == 0) {
        gMovieBuf = (s32)Mem_Alloc(0x2FD00, 0);
    }
    if (gMovieState == 0) {
        gMovieState = (s32)Mem_Alloc(Movie_StateSize(), 0);
    }
    if (gMovieRing == 0) {
        gMovieRing = (s32)Mem_Alloc(Strm_BufSize(0x40, 0x4400, 2), 0);
    }
    if (gMovieSndRing == 0) {
        gMovieSndRing = (s32)Mem_Alloc(Strm_StateSize(), 0);
    }
    Vlc_Init();
    if (gMovieSpuL == 0) {
        gMovieSpuL = 0xFFB0;
    }
    if (gMovieSpuR == 0) {
        gMovieSpuR = 0x47FB0;
    }
    if (gMovieBuf != 0 && gMovieState != 0 && gMovieRing != 0 && gMovieSndRing != 0 && gMovieSpuL != 0 &&
        gMovieSpuR != 0) {
        Movie_ResetDecoder();
        return 1;
    }
    Movie_FreeBuffers();
    return 0;
}

// Rebuilds the VLC tables and resets the MDEC
// Перебудовує таблиці VLC і скидає MDEC
void Movie_ResetDecoder(void) {
    Vlc_Build(0);
    Mdec_Reset(0);
}

// Frees the buffers of the movie player in SPU and main memory
// Звільняє буфери програвача відео в пам'яті SPU та основній
void Movie_FreeBuffers(void) {
    if (gMovieSpuR != 0) {
        SpuFree(gMovieSpuR);
    }
    if (gMovieSpuL != 0) {
        SpuFree(gMovieSpuL);
    }
    gMovieSpuR = 0;
    gMovieSpuL = 0;
    Vlc_Free();
    if (gMovieSndRing != 0) {
        Mem_Free((void*)(u32)gMovieSndRing);
    }
    if (gMovieRing != 0) {
        Mem_Free((void*)(u32)gMovieRing);
    }
    if (gMovieState != 0) {
        Mem_Free((void*)(u32)gMovieState);
    }
    if (gMovieBuf != 0) {
        Mem_Free((void*)(u32)gMovieBuf);
    }
    gMovieSndRing = 0;
    gMovieRing = 0;
    gMovieState = 0;
    gMovieBuf = 0;
}

// Allocates the buffers and starts the movie player
// Виділяє буфери й запускає програвач відео
void Movie_Start(s32 a) {
    Movie_AllocBuffers();
    Movie_Init(gMovieState, gMovieBuf, gMovieBuf + 0xF000, gMovieBuf + 0x1E000, gMovieBuf + 0x2D000, a);
}

// Frees the buffers and removes the decoder callbacks
// Звільняє буфери й знімає зворотні виклики декодера
void Movie_Shutdown(void) {
    Movie_FreeBuffers();
    Movie_RemoveCallbacks();
}

// Converts sound time x into movie time for the rate of the stream
// Перераховує час звуку x у час відео для частоти потоку
s32 StrmSnd_ScaleTime(u32 x) {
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

// SPU transfer finished: writes the pending half or moves the write position on
// Передачу в SPU завершено: записує відкладену половину або просуває позицію запису
void SndRing_OnTransfer(void) {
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
                gSndRing->playPos = StrmSnd_ScaleTime(k);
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

// VSync tick of the movie sound: moves the play position
// Такт VSync для звуку відео: просуває позицію відтворення
void SndRing_Tick(void) {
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

// Chooses the time correction of StrmSnd_ScaleTime
// Вибирає поправку часу для StrmSnd_ScaleTime
void SndRing_SetRateMode(s32 a) {
    gSndRing->rateMode = a;
}

// From now on SndRing_Tick counts
// Відтепер SndRing_Tick лічить такти
void SndRing_StartClock(void) {
#ifdef PC_PORT
    if (gSndRing == NULL) { // a movie without sound; the original wrote to address 0x7B20 / ролик без звуку; оригінал писав за адресою 0x7B20
        return;
    }
#endif
    gSndRing->ticking = 1;
}

// SndRing_Tick no longer counts
// SndRing_Tick більше не лічить такти
void SndRing_StopClock(void) {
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

    tag = BSWAP32(*(u32*)(p));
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

// Copies ADPCM frames of 15 bytes as frames of 16: inserts a zero flag byte
// Копіює кадри ADPCM по 15 байтів як кадри по 16: вставляє нульовий байт прапорців
void Adpcm_ExpandFrames(u8* dst, u8* src, u32 n) {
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

// Copies stream block p into the gSndRing ring (Adpcm_ExpandFrames makes a 16-byte ADPCM block out of 15 bytes): data
// size is the big-endian word +4 minus the 0x10 header, half per channel, a multiple of 15. Waits until space frees up
// in the ring (0x3C00 bytes per channel) and writes both halves with Adpcm_ExpandFrames to position unk4 % 0x3C00 of
// channels +0x10 and +0x3C10 (wrapping around the ring end); unk4 += written
// Копіює блок потоку p у кільце gSndRing (Adpcm_ExpandFrames робить із 15 байтів 16-байтовий блок ADPCM): розмір даних
// — big-endian слово +4 мінус заголовок 0x10, половина на канал, кратна 15. Чекає, поки в кільці (0x3C00 байтів на
// канал) звільниться місце, і пише обидві половини Adpcm_ExpandFrames у позицію unk4 % 0x3C00 каналів +0x10 і +0x3C10
// (з переходом через кінець кільця); unk4 += записане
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
        Adpcm_ExpandFrames(&gSndRing->data[0][gSndRing->end % 0x3C00], a, n);
        Adpcm_ExpandFrames(&gSndRing->data[1][gSndRing->end % 0x3C00], b, n);
    } else {
        Adpcm_ExpandFrames(&gSndRing->data[0][gSndRing->end % 0x3C00], a, k);
        Adpcm_ExpandFrames(gSndRing->data[0], a + k, n - k);
        Adpcm_ExpandFrames(&gSndRing->data[1][gSndRing->end % 0x3C00], b, k);
        Adpcm_ExpandFrames(gSndRing->data[1], b + k, n - k);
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

// Always 0xC00 (the original does not call it)
// Завжди 0xC00 (в оригіналі її не викликано)
s32 Strm_SectorBufSize(void) {
    return 0xC00;
}

// Memory the stream player needs
// Скільки пам'яті потребує програвач потоку
s32 Strm_StateSize(void) {
    return 0x7B80;
}


// Initializes the streaming sound state in buf (0x7B80 bytes, becomes gSndRing); in mode 1 with all addresses set,
// marks the ring slots, stores SPU addresses a/c (voices) and b/d (buffers) and pitch, and sets up two voices; in mode
// 1 it also removes the SPU IRQ callback and installs transfer callback SndRing_OnTransfer (saving the previous ones in
// prevIrqCb/prevXferCb). Returns 1, or 0 without buf
// Ініціалізує стан потокового звуку в buf (0x7B80 байтів, стає gSndRing); у режимі 1 з усіма адресами — позначає слоти
// кільця, запам'ятовує адреси SPU a/c (голоси) і b/d (буфери) та висоту pitch і налаштовує два голоси; у режимі 1 також
// знімає колбек IRQ SPU і ставить колбек передавання SndRing_OnTransfer (попередні зберігає в prevIrqCb/prevXferCb).
// Повертає 1, або 0 без buf
s32 SndRing_Init(s32 buf, s32 a, s32 b, s32 c, s32 d, s32 pitch, s32 mode) {
    u32 i;

    if (buf != 0) {
        gSndRing = (SndRing*)(u32)buf;
        ((SndRing*)(u32)buf)->ticking = 0;
        bzero((void*)(u32)buf, 0x7B80);
        SndRing_SetRateMode(0);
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
            gSndRing->prevXferCb = SpuSetTransferCallback(SndRing_OnTransfer);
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
    q = (CdQueue*)gStrmState;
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
    CdQueue* q = (CdQueue*)gStrmState;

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

// Stores a and b and queues CD command 6 with parameter c; interrupts are already off
// Зберігає a і b та ставить у чергу команду CD 6 з параметром c; переривання вже вимкнено
void Strm_SeekNoIrq(s32 a, s32 b, s32 c) {
    STRM->unk450 = a;
    STRM->unk454 = b;
    CdQueue_PushNoIrq(6, (u8*)(u32)c, NULL);
}

// The same through the ordinary queue
// Те саме через звичайну чергу
void Strm_SeekQueued(s32 a, s32 b, s32 c) {
    STRM->unk450 = a;
    STRM->unk454 = b;
    CdQueue_Push(6, c, 0);
}

// Adds c sectors to CD time a, result in b
// Додає c секторів до часу CD a, результат — у b
void Cd_AddSectors(s32 a, s32 b, s32 c) {
    Cd_IntToLoc(CdPosToInt(a) + c, b);
}

extern volatile u32* P32 gMdecDmaReg;

// Stream CdReadyCallback handler. After the last sector of a block, lba holds STRM->unk0 (zero here), as in the
// original.
// Обробник CdReadyCallback потоку. Після останнього сектора блоку lba тримає STRM->unk0 (тут нуль), як в оригіналі.
void Strm_CdReadyCb(u8 status) {
    u8 hdr[0x20];
    s32 lba;
    s32 done;
    s32 pos;
    s32 room;
    s32 rem;
    s32 i;
    s32 n;

    if (status != CdlDataReady) {
        gCdStats[0]++;
        STRM->retries++;
        return;
    }
    if (STRM->retries >= 2) {
        return;
    }
    STRM->retries = 0;
    if (STRM->status != 2) {
        return;
    }
    if (STRM->sectLeft == 0) {
        return;
    }
    if (gMovieWaitDma != 0) {
        i = 0;
        while (*gMdecDmaReg & 0x1000000) {
            if (++i == 0x10001) {
                break;
            }
        }

    }
    if ((STRM->dest & 3) == 0) {
        CdGetSector(hdr, 3);
        CdDataSync(0);
        lba = CdPosToInt((s32)hdr);
        Cd_AddSectors((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->sect);
        if (CdPosToInt((s32)&STRM->next->pos) != lba) {
            gCdStats[2]++;
            CdGetSector((void*)(u32)STRM->dest, 0x200);
            CdDataSync(0);
            CdGetSector(STRM->extra, 0x46);
            CdDataSync(0);
            Cd_AddSectors((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->sect);
            STRM->unk428++;
            STRM->waitTicks = 2;
            STRM->status = 1;
            gCdStats[3]++;
            CdQueue_Push(0x15, (s32)&STRM->next->pos, 0);
            Strm_SeekQueued(STRM->dest, STRM->sectLeft, (s32)&STRM->next->pos);
        } else {
            CdGetSector((void*)(u32)STRM->dest, 0x200);
            CdDataSync(0);
            CdGetSector(STRM->extra, 0x46);
            CdDataSync(0);
            STRM->dest += 0x800;
            STRM->sectLeft--;
            STRM->next->sect++;
            STRM->curSect++;
            if (STRM->sectLeft == 0) {
                lba = STRM->sectLeft;
                done = STRM->next->sect;
                pos = STRM->curSect + lba;
                rem = STRM->next->nsect - (done + lba);
                room = STRM->sect + gStrmRingSects - pos;
                n = Math_MinS32(Math_MinS32(room, gStrmRingSects - pos % gStrmRingSects), rem);
                if (n != 0) {
                    if (STRM->dest == (s32)(STRM->next->buf + (gStrmRingSects << 11))) {
                        STRM->dest = (s32)STRM->next->buf;
                    }
                    STRM->sectLeft = n;
                } else {
                    STRM->sectLeft = 0;
                    STRM->status = 0;
                }
            }
        }
    } else {
        STRM->status = 0;
    }
}

// CdSyncCallback handler for the CdQueue queue. Error (status != 2) — increments gCdStats[1] and retries. Success —
// does nothing if retries ≥ 2, 0x41C == 0 or the queue is empty; otherwise resets retries, decrements counter 0x418
// (when it reaches zero, copies 0x450 to 0x4, 0x454 to 0x0 and sets 0x414 = 2), removes the command from the queue and
// sends the next one (CdControlF, until it is accepted)
// Обробник CdSyncCallback для черги CdQueue. Помилка (status != 2) — збільшує gCdStats[1] і retries. Успіх — нічого
// не робить, якщо retries ≥ 2, 0x41C == 0 або черга порожня; інакше скидає retries, зменшує лічильник 0x418 (коли він
// доходить до нуля — копіює 0x450 у 0x4, 0x454 у 0x0 і ставить 0x414 = 2), знімає команду з черги й надсилає наступну
// (CdControlF, доки не прийме)
void CdQueue_OnSync(u8 status) {
    CdQueue* q;
    s32 param;
    u8 com;
    s32 c;

    if (status != 2) {
        gCdStats[1]++;
        ((CdQueue*)gStrmState)->retries++;
        return;
    }
    q = (CdQueue*)gStrmState;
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
    if (q->waitTicks != 0) {
        q->waitTicks--;
        if (q->waitTicks == 0) {
            q->dest = q->unk450;
            q->sectLeft = q->unk454;
            q->status = status;
        }
    }
    q = (CdQueue*)gStrmState;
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

// Opens the next frame entry of the ring and clears its counters; non-zero — flag 0x43C forbids it
// Відкриває наступний запис кадру в кільці й обнуляє його лічильники; не нуль — це забороняє прапорець 0x43C
s32 Strm_BeginFrame(void) {
    s32 b = STRM->unk43C;

    if (b != 0) {
        return b;
    }
    STRM->next = gStrmDescs + STRM->unk434 * 56;
    if (*(s32*)((u8*)STRM + 0x42C) == 0) {
        STRM->cur = (u8*)STRM->next;
    }
    {
        CdQueue* q = STRM;

        *(u32*)q->next = ((u32)q->next->size + 0x7FF) >> 11;
        q->next->filled = 0;
        q->next->sect = 0;
        q->next->ofs = 0;
        q->ofs = 0;
        q->sect = 0;
        q->curSect = 0;
        q->unk44C = 0;
        q->unk434 += 1;
        q->next->unk34 = 0;
        q->next->unk2C = gStrmBufA;
        *(s32*)((u8*)q->next + 0x30) = gStrmBufB;
        q->unk43C = 0;
    }
    return 0;
}

// Next stream block: if there is data (0x438), switches the current descriptor 0x430 between two gStrmDescs entries of
// 0x38, copies 0x42C into it and prepares it like Strm_BeginFrame; otherwise state 0x43C = 2. Returns state 0x43C
// Наступний блок потоку: якщо є дані (0x438), перемикає поточний опис 0x430 між двома записами gStrmDescs по 0x38,
// копіює в нього 0x42C і готує як Strm_BeginFrame; інакше стан 0x43C = 2. Повертає стан 0x43C
s32 Strm_NextBlock(void) {
    s32 b = STRM->unk43C;

    if (b != 0) {
        return b;
    }
    if (STRM->unk438 != 0) {
        if ((u8*)STRM->next == gStrmDescs) {
            STRM->next = gStrmDescs + 0x38;
        } else {
            STRM->next = gStrmDescs;
        }
        Mem_Copy32((u8*)STRM->next, (u8*)STRM->cur, 0x38);
        {
            CdQueue* q = STRM;

            *(u32*)q->next = ((u32)q->next->size + 0x7FF) >> 11;
            q->next->filled = 0;
            q->next->sect = 0;
            q->next->ofs = 0;
            q->unk434 += 1;
            q->next->unk34 = 0;
            q->next->unk2C = gStrmBufA;
            *(s32*)((u8*)q->next + 0x30) = gStrmBufB;
            q->unk43C = 0;
        }
    } else {
        STRM->unk43C = 2;
    }
    return STRM->unk43C;
}

// Stream read restart. If the CD has hung (retries ≥ 2): calls handler 0x570, resets the queue and callbacks,
// CdControl(8), waits for the drive, sets mode 0xA0 and its own callbacks; if the stream has already been reading
// (0x414 and 0x0), repeats the last read. Then, when the drive is free (0x414 == 0), requests the next batch of sectors
// of file 0x430: no more than the free space in the ring (gStrmRingSects sectors), the distance to the end of the ring
// and the rest of the file. A failed CdlSeekL (0x15) — error state 0x43C = 1
// Перезапуск потокового читання. Якщо CD завис (retries ≥ 2): викликає обробник 0x570, скидає чергу й колбеки,
// CdControl(8), чекає на привід, ставить режим 0xA0 і власні колбеки; якщо потік уже читав (0x414 і 0x0), повторює
// останнє читання. Потім, коли привід вільний (0x414 == 0), замовляє наступну порцію секторів файлу 0x430: не більшу за
// вільне місце в кільці (gStrmRingSects секторів), за відстань до кінця кільця й за залишок файлу. Невдалий CdlSeekL
// (0x15) — стан помилки 0x43C = 1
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
        STRM->status = 1;
        STRM->retries = 0;
        EnableInterrupts();
        if (STRM->status != 0 && STRM->sectLeft != 0) {
            Cd_AddSectors((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->sect);
            STRM->waitTicks = 2;
            gCdStats[3]++;
            if (CdQueue_PushNoIrq(0x15, (u8*)&STRM->next->pos, NULL) == 0) {
                STRM->unk43C = 1;
                return;
            }
            n = STRM->sectLeft;
            Strm_SeekNoIrq(STRM->dest, n, (s32)&STRM->next->pos);
        } else {
            STRM->status = 0;
        }
    }
    if (STRM->status == 0) {
        n = STRM->next->nsect - STRM->next->sect;
        if (n == 0) {
            Strm_NextBlock();
        }
        n = Math_MinS32(
            Math_MinS32(STRM->sect + gStrmRingSects - STRM->curSect, gStrmRingSects - STRM->curSect % gStrmRingSects),
            n);
        if (n != 0) {
            Cd_AddSectors((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->sect);
            STRM->unk44C = STRM->curSect + n;
            STRM->waitTicks = 2;
            gCdStats[3]++;
            if (CdQueue_PushNoIrq(0x15, (u8*)&STRM->next->pos, NULL) == 0) {
                STRM->unk43C = 1;
                return;
            }
            e = STRM->next;
            dst = e->buf + (((STRM->curSect + e->unk34) % gStrmRingSects) << 11);
            STRM->status = 1;
            Strm_SeekNoIrq((s32)dst, n, (s32)&STRM->next->pos);
        }
    }
}

extern s32 gStrmPaused;

// Consumes n stream bytes: advances the position in the ring (sector 0x440, offset 0x444) and the file counter; calls
// Strm_Restart, and when the file is fully read and there is a next one (0x438), switches to it. If gStrmPaused != 0,
// draws the ring fill indicator: two full-width white bars and yellow ones by the amount of data read but not yet
// consumed
// Споживає n байтів потоку: зсуває позицію в кільці (сектор 0x440, зсув 0x444) і лічильник файлу; викликає
// Strm_Restart, а коли файл дочитано й є наступний (0x438) — перемикається на нього. Якщо gStrmPaused != 0, малює
// індикатор заповнення кільця: дві білі смуги на всю ширину й жовті — за обсягом прочитаних, але ще не спожитих даних
void Strm_Consume(s32 n) {
    s32 left;
    FillPrim f;
    s32 total;
    s32 scale;
    s32 fill;
    s32 cnt;

    left = 0x800 - STRM->ofs;
    STRM->cur->filled += n;
    if (n < left) {
        STRM->ofs += n;
    } else {
        n -= left;
        STRM->ofs = n & 0x7FF;
        cnt = ((u32)n >> 11) + 1;
        STRM->sect += cnt;
    }
    Strm_Restart();
    if (STRM->cur->filled == STRM->cur->size && STRM->unk438 != 0) {
        STRM->unk44C = 0;
        STRM->cur = STRM->next;
        if (STRM->ofs != 0) {
            STRM->sect++;
        }
        STRM->ofs = STRM->cur->ofs;
    }
    if (gStrmPaused != 0) {
        total = gStrmRingSects << 11;
        scale = total / 420;
        total = total / scale;
        fill = (STRM->curSect << 11) - ((STRM->sect << 11) + STRM->ofs);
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

#define CQ(off) (*(volatile s32*)(gStrmState + (off)))

// Waits until the stream read ring (gStrmRingSects sectors) accumulates *p bytes of the current file (*p is clamped by
// Math_MinS32 to the remainder). If the CD is stalled (0x414 == 0 or retries ≥ 2; after 4,000,000 idle spins retries
// increases by 2), restarts reading (Strm_Restart) at most twice, and gives up on the third time. Returns the data
// address (a chunk that wraps around the ring end is copied before its start) or NULL — also when 0x43C != 0
// Чекає, доки в кільці потокового читання (gStrmRingSects секторів) набереться *p байтів поточного файлу (*p обмежує
// Math_MinS32 залишком). Якщо CD стоїть (0x414 == 0 або retries ≥ 2; після 4 000 000 холостих кроків retries
// збільшується на 2), перезапускає читання (Strm_Restart) щонайбільше двічі, а втретє здається. Повертає адресу даних
// (шматок, що переходить через кінець кільця, копіює перед його початок) або NULL — і тоді, коли 0x43C != 0
u8* Strm_WaitData(s32* p) {
    u32 spins = 0;
    u32 tries = 0;
    s32 avail;
    u8* pos;
    u32 rem;

    *p = Math_MinS32(*(s32*)((u8*)STRM->cur + 0x10) - *(s32*)((u8*)STRM->cur + 4), *p);
    avail = (CQ(0x448) << 11) - ((CQ(0x440) << 11) + CQ(0x444)); // the value is not needed, but the original reads the counters / значення не потрібне, але оригінал читає лічильники
    for (;;) {
        avail = (CQ(0x448) << 11) - ((CQ(0x440) << 11) + CQ(0x444));
        if (avail < 0) {
            avail = 0;
        }
        if (avail >= *p) {
            break;
        }
        if (STRM->unk43C != 0) {
            return NULL;
        }
        spins++;
        PORT_SPIN();
        if (spins > 4000000) {
            ((CdQueue*)gStrmState)->retries += 2;
        }
        if (((CdQueue*)gStrmState)->status != 0 && ((CdQueue*)gStrmState)->retries < 2) {
            continue;
        }
        tries++;
        if (tries >= 3) {
            return NULL;
        }
        Strm_Restart();
        spins = 0;
    }
    rem = 0x800 - CQ(0x444) + ((-1 - (u32)CQ(0x440) % gStrmRingSects + gStrmRingSects) << 11);
    pos = *(u8* P32*)((u8*)STRM->cur + 0x30) +
          ((((u32)(CQ(0x440) + *(s32*)((u8*)STRM->cur + 0x34)) % gStrmRingSects) << 11) + CQ(0x444));
    if (rem < (u32)*p) {
        Mem_Copy32(pos - (gStrmRingSects << 11), pos, rem);
        pos -= gStrmRingSects << 11;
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
        STRM->count = 0;
        STRM->tail = 0;
        STRM->head = 0;
        gPrevCdSyncCb = CdSyncCallback((CdlCB)CdQueue_OnSync);
        gPrevCdReadyCb = CdReadyCallback((CdlCB)Strm_CdReadyCb);
        STRM->unk420 = 1;
        STRM->unk41C = 1;
    } else {
        s32 b;

        DisableInterrupts();
        b = STRM->unk420;
        STRM->unk41C = 0;
        STRM->count = 0;
        STRM->tail = 0;
        STRM->head = 0;
        if (b != 0) {
            CdSyncCallback(gPrevCdSyncCb);
            CdReadyCallback(gPrevCdReadyCb);
            gPrevCdSyncCb = NULL;
            gPrevCdReadyCb = NULL;
            STRM->unk420 = 0;
        }
    }
    EnableInterrupts();
}

extern s32 gStrmHdrSize;
extern s32 gStrmNumDescs;

// Stores a, b, c in gStrmRingSects..E8 and returns the required buffer size: b + a·0x800 + 0x57C + c·56
// Запам’ятовує a, b, c у gStrmRingSects..E8 і повертає потрібний розмір буфера: b + a·0x800 + 0x57C + c·56
s32 Strm_BufSize(s32 a, s32 b, s32 c) {
    s32 off = a * 0x800 + 0x57C;

    gStrmRingSects = a;
    gStrmHdrSize = b;
    gStrmNumDescs = c;
    return b + off + c * 56;
}

// CD stream state in buffer gStrmState (the start is shared with CdQueue)
// Стан потоку з CD у буфері gStrmState (початок спільний із CdQueue)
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

// Prepares a stream from file c in buffer a (size see Strm_BufSize): zeroes the buffer, points gStrmState..DC at its
// parts, stores callback fn and d, copies the file position and size to 0x588 and 0x5C0, removes the CdDataCallback and
// CdReadCallback callbacks (previous ones in 0x574/0x578), calls Strm_BeginFrame and enables Cd_InstallCallbacks
// Готує потік із файлу c у буфері a (розмір див. Strm_BufSize): обнуляє буфер, ставить gStrmState..DC на його частини,
// запам'ятовує колбек fn і d, копіює позицію й розмір файлу в 0x588 і 0x5C0, знімає колбеки CdDataCallback і
// CdReadCallback (попередні — у 0x574/0x578), викликає Strm_BeginFrame і вмикає Cd_InstallCallbacks
s32 Strm_Setup(s32 a, void (*fn)(void), s32 c, s32 d, s32 e) {
    struct {
        CdlLOC loc;
        s32 size;
        u8 pad8[0x10];
    } f;
    StrmCtl* s = (StrmCtl*)(u32)a;

    File_GetCdLoc(&f.loc, c);
    f.size = File_SizeFd(c);
    bzero(s, gStrmHdrSize + 0x57C + gStrmRingSects * 0x800 + gStrmNumDescs * 56);
    gStrmState = (u8*)s;
    gStrmDescs = (u8*)s + 0x57C;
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
    gStrmBufA = (s32)(gStrmDescs + gStrmNumDescs * 56);
    gStrmBufB = gStrmBufA + gStrmHdrSize;
    Mem_Copy32(s->info, &f, 0x18);
    Mem_Copy32(gStrmDescs + 0x44, &f, 0x18);
    ((StrmCtl*)gStrmState)->unk438 = d;
    ((StrmCtl*)gStrmState)->unk424 = 0;
    ((StrmCtl*)gStrmState)->unk428 = 0;
    ((StrmCtl*)gStrmState)->unk574 = CdDataCallback(0);
    ((StrmCtl*)gStrmState)->unk578 = CdReadCallback(0);
    Strm_BeginFrame();
    Cd_InstallCallbacks(1);
    return 1;
}

// Returns the CD callbacks that were there before the movie
// Повертає зворотні виклики CD, що були до відео
void Strm_RestoreCd(void) {
    if (STRM->unk420 != 0) {
        CdDataCallback(*(void* P32*)((u8*)STRM + 0x574));
        CdReadCallback(*(s32*)((u8*)STRM + 0x578));
        Cd_InstallCallbacks(0);
    }
}

// Decoder output of 24 bits: 3 bytes per pixel
// Вихід декодера — 24 біти: 3 байти на піксель
void Movie_SetRgb24(void) {
    gMovieDctMode = 1;
    gMoviePixBytes = 3;
    gMovieWaitDma = 1;
}

// Decoder output of 16 bits: 2 bytes per pixel
// Вихід декодера — 16 бітів: 2 байти на піксель
void Movie_SetRgb16(void) {
    gMovieDctMode = 2;
    gMoviePixBytes = 2;
}

// Size of the decoder state
// Розмір стану декодера
s32 Movie_StateSize(void) {
    return 0x134;
}

// Waits for the decoder to stop and restores the previous MDEC and GPU callbacks
// Чекає на зупинку декодера й повертає попередні зворотні виклики MDEC і GPU
void Movie_RemoveCallbacks(void) {
    if (gMovie != NULL) {
        DecDCTinSync(0);
        DecDCToutSync(0);
        DrawSync(0);
        DisableInterrupts();
        DecDCToutCallback(*(s32*)(gMovie + 0x124));
        DecDCTinCallback(*(s32*)(gMovie + 0x128));
        DrawSyncCallback(*(s32*)(gMovie + 0x12C));
        *(s32*)(gMovie + 0x124) = 0;
        *(s32*)(gMovie + 0x128) = 0;
        *(s32*)(gMovie + 0x12C) = 0;
        EnableInterrupts();
        Mdec_Reset(1);
        gMovie = NULL;
    }
}

void Movie_DecodeCb(void);

// Prepares video decoding (counterpart of Movie_RemoveCallbacks): state in buffer a (0x134 bytes), frame buffers b–e;
// saves the previous callbacks and, if f, installs its own Movie_DecodeCb, otherwise leaves them empty. 0 — one of the
// buffers is not set
// Готує декодування відео (пару до Movie_RemoveCallbacks): стан у буфері a (0x134 байти), буфери кадрів b–e;
// запам'ятовує попередні колбеки й, якщо f, ставить власний Movie_DecodeCb, інакше лишає їх порожніми. 0 — не задано
// котрийсь із буферів
s32 Movie_Init(s32 a, s32 b, s32 c, s32 d, s32 e, s32 f) {
    s32 cb;

    if (a != 0 && b != 0 && c != 0 && d != 0 && e != 0) {
        bzero((void*)(u32)a, 0x134);
        gMovie = (u8*)(u32)a;
        DrawSync(0);
        DecDCTinSync(0);
        DecDCToutSync(0);
        *(s32*)(gMovie + 0x118) = 0;
        *(s32*)(gMovie + 0x28) = b;
        *(s32*)(gMovie + 0x2C) = c;
        *(s32*)(gMovie + 0x30) = d;
        *(s32*)(gMovie + 0x24) = e;
        Mdec_Reset(0);
        DisableInterrupts();
        *(s32*)(gMovie + 0x130) = f;
        if (f != 0) {
            *(s32*)(gMovie + 0x124) = DecDCToutCallback((s32)Movie_DecodeCb);
            *(s32*)(gMovie + 0x128) = DecDCTinCallback(0);
            *(s32*)(gMovie + 0x12C) = DrawSyncCallback(0);
            if (gMovieDctMode == 1) {
                gMovieWaitDma = gMovieDctMode;
            }
        } else {
            *(s32*)(gMovie + 0x124) = DecDCToutCallback(0);
            *(s32*)(gMovie + 0x128) = DecDCTinCallback(0);
            cb = DrawSyncCallback(0);

            gMovieWaitDma = 0;
            *(s32*)(gMovie + 0x12C) = cb;
        }
        EnableInterrupts();
        return 1;
    }
    return 0;
}

void DecDCTout(s32 a, s32 n);

// Video decoding state gMovie (0x134 bytes, see Movie_Init)
// Стан декодування відео gMovie (0x134 байти, див. Movie_Init)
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

// Video decoder callback: uploads the finished strip cur to VRAM and shifts it right by gMoviePixBytes * 8.
// While the strip stays within area rc[idx], calls DecDCTout for buf with size w * h / 2,
// otherwise sets done and returns cur to the top-left corner of the area
// Колбек декодера відео: вивантажує готову смугу cur у VRAM і зсуває її праворуч на gMoviePixBytes * 8.
// Поки смуга лишається в межах області rc[idx], викликає DecDCTout для buf з розміром w * h / 2,
// інакше ставить done і повертає cur у лівий верхній кут області
void Movie_DecodeCb(void) {
    MovieState* m;

    LoadImage((Rect16*)(gMovie + 0x1C), *(u32* P32*)(gMovie + 0x24));
    m = (MovieState*)gMovie;
    m->cur.x += gMoviePixBytes * 8;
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
    if (*(s32*)(gMovie + 0x130) != 0) {
        Movie_DecodeFrames(q, n);
    } else {
        Movie_Stub();
    }
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", gFmtCardPath);

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", gSaveFileName);

extern u32 gMovieMaxFrameTime;
s32 DecDCTBufSize(u8* p);
void DecDCTin(s32 buf, s32 mode);

#define MOVIE ((MovieState*)gMovie)

// Decodes video frames from animated texture queue q (n entries): skips blocks up to 'MDEC' (on 'VLC0' rebuilds the
// tables if the entry is inactive), takes width and height from the frame header and, by entry kind: 0 — only unpacks
// VLC into the current buffer; 1, 3 — with the gDisp draw area offset, 4 — without the offset, 2 — with double
// buffering — sets up the frame area and strip gMovie, starts MDEC and waits for done (at most 200000 checks)
// Декодує кадри відео з черги анімованих текстур q (n записів): пропускає блоки до 'MDEC' (на 'VLC0' перебудовує
// таблиці, якщо запис неактивний), бере з заголовка кадру ширину й висоту і за видом запису: 0 — лише розпаковує VLC у
// поточний буфер; 1, 3 — зі зсувом області малювання gDisp, 4 — без зсуву, 2 — з подвійною буферизацією — налаштовує
// область кадру й смугу gMovie, запускає MDEC і чекає на done (не довше 200000 перевірок)
void Movie_DecodeFrames(AnimTex* q, s32 n) {
    s32 i;

    Mdec_Reset(1);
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
            Movie_SetRgb24();
        } else {
            Movie_SetRgb16();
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

            if (gMovieMaxFrameTime < v) {
                gMovieMaxFrameTime = v;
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
            MOVIE->cur.w = gMoviePixBytes * 8;
            MOVIE->cur.h = h;
            MOVIE->idx = 0;
            MOVIE->rc[0].w = w * gMoviePixBytes >> 1;
            {
                s32 buf = MOVIE->bufs[2];

                if (tag == 0x4D444543) {
                    Vlc_Decode((u16*)(d + 8), (u16*)(u32)buf);
                }
                MOVIE->done = 0;
                DecDCTin(buf, gMovieDctMode);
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
            MOVIE->cur.w = gMoviePixBytes * 8;
            MOVIE->cur.h = h;
            MOVIE->idx = 0;
            MOVIE->done = 0;
            MOVIE->rc[0].w = w * gMoviePixBytes >> 1;
            DecDCTin(MOVIE->bufs[1 - MOVIE->page], gMovieDctMode);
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

// Empty in the original
// В оригіналі порожня
void Movie_Stub(void) {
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
        if (!(fl & 0x80) || (gPadBufs[1] >> 4) == 8) {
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
            if (!(fl & 0x80) || (gPadBufs[1] >> 4) == 8) {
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
        Menu_SelectById(MENU(0x23), gPlayerRecs[MS->player].vibration);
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
        gPlayerRecs[MS->player].vibration = VAL;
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

extern MenuDesc gMenuDesc00;
extern MenuDesc gMenuDesc01;
extern MenuDesc gMenuDesc02;
extern MenuDesc gMenuDesc03;
extern MenuDesc gMenuDesc04;
extern MenuDesc gMenuDesc05;
extern MenuDesc gMenuDesc07;
extern MenuDesc gMenuDesc09;
extern MenuDesc gMenuDesc33;
extern MenuDesc gMenuDesc34;
extern MenuDesc gMenuDesc08;
extern MenuDesc gMenuDesc10;
extern MenuDesc gMenuDesc06;
extern MenuDesc gMenuDesc14;
extern MenuDesc gMenuDesc15;
extern MenuDesc gMenuDesc16;
extern MenuDesc gMenuDesc17;
extern MenuDesc gMenuDesc18;
extern MenuDesc gMenuDesc19;
extern MenuDesc gMenuDesc21;
extern MenuDesc gMenuDesc20;
extern MenuDesc gMenuDesc23;
extern MenuDesc gMenuDesc24;
extern MenuDesc gMenuDesc25;
extern MenuDesc gMenuDesc22;
extern MenuDesc gMenuDesc26;
extern MenuDesc gMenuDesc27;
extern MenuDesc gMenuDesc35;
extern MenuDesc gMenuDesc11;
extern MenuDesc gMenuDesc12;
extern MenuDesc gMenuDesc13;
extern MenuDesc gMenuDesc36;
extern MenuDesc gMenuDesc30;
extern MenuDesc gMenuDesc29;
extern MenuDesc gMenuDesc28;
extern MenuDesc gMenuDesc32;
extern MenuDesc gMenuDesc31;

// Menu descriptor table gMenuDescs (37 entries): zeroes it and fills it with descriptor addresses
// Таблиця описів меню gMenuDescs (37 записів): обнуляє й заповнює адресами описів
void MenuDesc_InitTable(void) {
    s32 i;

    for (i = 0; i < 37; i++) {
        gMenuDescs[i] = NULL;
    }
    gMenuDescs[0] = &gMenuDesc00;
    gMenuDescs[1] = &gMenuDesc01;
    gMenuDescs[2] = &gMenuDesc02;
    gMenuDescs[3] = &gMenuDesc03;
    gMenuDescs[4] = &gMenuDesc04;
    gMenuDescs[5] = &gMenuDesc05;
    gMenuDescs[6] = &gMenuDesc06;
    gMenuDescs[9] = &gMenuDesc09;
    gMenuDescs[11] = &gMenuDesc11;
    gMenuDescs[12] = &gMenuDesc12;
    gMenuDescs[13] = &gMenuDesc13;
    gMenuDescs[36] = &gMenuDesc36;
    gMenuDescs[8] = &gMenuDesc08;
    gMenuDescs[10] = &gMenuDesc10;
    gMenuDescs[7] = &gMenuDesc07;
    gMenuDescs[14] = &gMenuDesc14;
    gMenuDescs[15] = &gMenuDesc15;
    gMenuDescs[16] = &gMenuDesc16;
    gMenuDescs[17] = &gMenuDesc17;
    gMenuDescs[18] = &gMenuDesc18;
    gMenuDescs[19] = &gMenuDesc19;
    gMenuDescs[20] = &gMenuDesc20;
    gMenuDescs[21] = &gMenuDesc21;
    gMenuDescs[22] = &gMenuDesc22;
    gMenuDescs[23] = &gMenuDesc23;
    gMenuDescs[24] = &gMenuDesc24;
    gMenuDescs[25] = &gMenuDesc25;
    gMenuDescs[26] = &gMenuDesc26;
    gMenuDescs[27] = &gMenuDesc27;
    gMenuDescs[28] = &gMenuDesc28;
    gMenuDescs[29] = &gMenuDesc29;
    gMenuDescs[30] = &gMenuDesc30;
    gMenuDescs[32] = &gMenuDesc32;
    gMenuDescs[31] = &gMenuDesc31;
    gMenuDescs[33] = &gMenuDesc33;
    gMenuDescs[34] = &gMenuDesc34;
    gMenuDescs[35] = &gMenuDesc35;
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
                id = r->vibration;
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

// Selects the first available item in every option list
// Вибирає перший доступний пункт у кожному списку параметрів
void Menu_SelectDefaults(void) {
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

extern TextRec gLabelItem;
extern TextRec gLabelRank;
extern TextRec gLabelA;
extern TextRec gLabelB;
extern TextRec gLabelC;
extern TextRec gLabelD;
extern TextRec gLabelE;
s32 MenuItem_HintKind(SceneElem* p);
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
            if (MenuItem_HintKind((SceneElem*)m->curItem) == 1) {
                switch (gSave.rank) {
                case 0:
                case 2:
                case 4:
                default:
                    gLabelItem.str = *(u16*)(MS->curItem + 0x14) + 1;
                    break;
                case 1:
                    gLabelItem.str = 0x609;
                    break;
                case 3:
                    gLabelItem.str = 0x60A;
                    break;
                case 5:
                    gLabelItem.str = 0x60B;
                    break;
                }
            } else {
                gLabelItem.str = *(u16*)(m->curItem + 0x14) + 1;
            }
            gLabelItem.unk2 = 3;
            gLabelItem.col = 0xA08C8C;
            r = &gLabelItem;
        }
        break;
    case 0x22:
        gLabelRank.str = Rank_NameStrId(gSave.rank, gSave.mode);
        r = &gLabelRank;
        break;
    case 0x26:
        switch (gSave.hotseatPlayers) {
        case 1:
        default:
            gLabelD.str = 8;
            break;
        case 2:
            gLabelD.str = 9;
            break;
        case 3:
            gLabelD.str = 0xA;
            break;
        case 4:
            gLabelD.str = 0xB;
            break;
        case 5:
            gLabelD.str = 0xC;
            break;
        case 6:
            gLabelD.str = 0xD;
            break;
        }
        r = &gLabelD;
        break;
    case 0x29:
        switch (gPlayerRecs[0].monkey) {
        case 0:
        default:
            gLabelE.str = 0xC6;
            break;
        case 1:
            gLabelE.str = 0xC4;
            break;
        case 2:
            gLabelE.str = 0xC5;
            break;
        }
        r = &gLabelE;
        break;
    case 0x2A:
        switch (gPlayerRecs[1].monkey) {
        case 0:
        default:
            gLabelE.str = 0xC6;
            break;
        case 1:
            gLabelE.str = 0xC4;
            break;
        case 2:
            gLabelE.str = 0xC5;
            break;
        }
        r = &gLabelE;
        break;
    case 0x23:
        if (gSave.opponents != 0) {
            gLabelA.str = 6;
        } else {
            gLabelA.str = 7;
        }
        r = &gLabelA;
        break;
    case 0x20:
        switch ((s8)gSave.viewLayout) {
        case 1:
            break;
        case 0:
            gLabelE.str = 0xC8;
            r = &gLabelE;
            break;
        case 2:
            gLabelE.str = 0xC9;
            r = &gLabelE;
            break;
        }
        break;
    case 0x21:
        if ((s8)gSave.catchUp != 0) {
            gLabelE.str = 6;
        } else {
            gLabelE.str = 7;
        }
        r = &gLabelE;
        break;
    case 0x24:
        if (gSave.traffic != 0) {
            gLabelB.str = 6;
        } else {
            gLabelB.str = 7;
        }
        r = &gLabelB;
        break;
    case 0x2B:
        if (gSave.surround != 0) {
            gLabelB.str = 0xB8;
        } else {
            gLabelB.str = 0xB7;
        }
        r = &gLabelB;
        break;
    case 0x2C:
        if (gPlayerRecs[MS->player].vibration != 0) {
            gLabelE.str = 6;
        } else {
            gLabelE.str = 7;
        }
        r = &gLabelE;
        break;
    case 0x25:
        if (gSave.cops != 0) {
            gLabelC.str = 6;
        } else {
            gLabelC.str = 7;
        }
        r = &gLabelC;
        break;
    case 0x27:
        if (gSave.songOn[MS->song] != 0) {
            gLabelE.str = 6;
        } else {
            gLabelE.str = 7;
        }
        r = &gLabelE;
        break;
    case 0x38:
        if (MS->confirmYes != 0) {
            gLabelB.str = 4;
        } else {
            gLabelB.str = 5;
        }
        r = &gLabelB;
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
// Записує в MS->itemMask біт 1 << k для k = 1..5; для 0 і решти значень — 1.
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
        if (!(fl & 0x80) || (gPadBufs[1] >> 4) == 8) {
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
        if (!(fl & 0x80) || (gPadBufs[1] >> 4) == 8) {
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
        if (!(fl & 0x80) || (gPadBufs[1] >> 4) == 8) {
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
        if (!(fl & 0x80) || (gPadBufs[1] >> 4) == 8) {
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
        if ((fl & 0x80) && (gPadBufs[1] >> 4) != 8) {
            continue;
        }
        n++;
    }
    return n;
}

// Binds the volume slider of item p to its value; other items have none
// Прив'язує повзунок гучності пункту p до його значення; в інших пунктів повзунка немає
void Menu_BindSlider(s32 a, u8* p) {
    MenuState* g = MS;

    g->slider = NULL;
    g->sliderOut = NULL;
    if (p != NULL && *(s16*)(p + 8) == 0x11) {
        s32 k;

        p += 0x10;
        k = *(u16*)(p + 0x54);
        if (k < 6) {
            if (k >= 0) {
                Slider* e = (Slider*)(gChanCfgs + p[0x56] * 16);

                g->slider = (struct Slider*)e;
                g->sliderOut = &gSaveChanVol[p[0x56]];
                e->val = *g->sliderOut;
            }
        }
    }
}

// Entry gChanCfgs[r[0x56]] (16 bytes) if r->unk54 < 6, otherwise NULL
// Запис gChanCfgs[r[0x56]] (16 байтів), якщо r->unk54 < 6, інакше NULL
u8* Menu_ProfileEntry(ElemSlider* r) {
    s32 k = r->no;
    u8* p = NULL;

    if (k < 6) {
        if (k >= 0) {
            p = &gChanCfgs[r->chan * 16];
        }
    }
    return p;
}

// Installs the VSync handler of the menu
// Встановлює обробник VSync для меню
void Menu_InstallVSync(void) {
    gMenuTicks = 0;
    gMenuVBlanks = 0;
    EnterCriticalSection();
    VSync_Install();
    VSync_SetCb(Menu_VSyncHandler);
    ExitCriticalSection();
}

extern volatile s32 gSaveScreenDelay;

// Menu VSync handler: increments the frame counters and calls Frame_VSyncCb; while gDisp->flipped == 0 and fewer than 2
// VSyncs (4 if bit 0 is set in MS->flags) have passed since the frame start, calls it with unk4 temporarily set to 1.
// Also decrements timer gSaveScreenDelay and calls SndRing_Tick
// Обробник VSync меню: збільшує лічильники кадрів і викликає Frame_VSyncCb; поки gDisp->flipped == 0 і з початку кадру
// минуло менш як 2 VSync (4, якщо в MS->flags біт 0), викликає його, тимчасово поставивши unk4 = 1.
// Також зменшує таймер gSaveScreenDelay і викликає SndRing_Tick
void Menu_VSyncHandler(void) {
    gMenuTicks++;
    gMenuVBlanks++;
    if (gDisp->flipped == 0 && (MS->flags & 1) && (u32)gMenuVBlanks < 4) {
        gDisp->flipped = 1;
        Frame_VSyncCb();
        gDisp->flipped = 0;
    } else if (gDisp->flipped == 0 && (u32)gMenuVBlanks < 2) {
        gDisp->flipped = 1;
        Frame_VSyncCb();
        gDisp->flipped = 0;
    } else {
        Frame_VSyncCb();
    }
    gMenuIdleFrames++;
    (*(volatile u32*)&gMenuFrames)++;
    (*(volatile s32*)&gSaveScreenFrames)++;
    if (gSaveScreenDelay != 0) {
        gSaveScreenDelay--;
    }
    SndRing_Tick();
}


extern s32 gMenuTexIds[];
extern u8 gMenuTex[];
s16* MenuPic_VramPos(s32 a, s32 b);
s32 MenuTex_IsShadow(u32 id);

// For a block with a palette (0x40, 0x41): VRAM coordinates, texture page (mode — color depth bits), u/v in it (shift —
// x shift per pixel) and depth flag fl in d->flags. With fl = 0 GCC keeps the d->flags read, as in the original
// Для блоку з палітрою (0x40, 0x41): координати у VRAM, сторінка текстури (mode — біти глибини кольору), u/v у ній
// (shift — зсув x на піксель) і прапорець глибини fl у d->flags. З fl = 0 GCC лишає читання d->flags, як в оригіналі
static inline void TexLoad_SetBlk(TexLoad* d, TimBlk* blk, s32 mode, s32 shift, u32 fl) {
    d->x = blk->x;
    d->y = *(u16*)((u8*)blk + 0xE) & 0xFFF;
    d->w = blk->w;
    d->h = blk->h;
    d->tpage = (s16)(d->y & 0x100) >> 4 | ((d->x & 0x3FF) >> 6 | mode) | (d->y & 0x200) << 2;
    d->u = (*(s32*)((u8*)blk + 0xC) & 0xFFF) % 64 << shift;
    d->v = (*(s16*)((u8*)blk + 0xE) & 0xFFF) % 256;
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
    TimBlk* blk;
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
        blk = (TimBlk*)(file + *(s32*)(ent + 4));
        d->id = *(s32*)(ent);
        d->type = ((u8*)blk)[0];
        d->file = file;
        d->blk = blk;
        switch (((u8*)blk)[0]) {
        case 0x23:
            break;
        case 0x40:
            TexLoad_SetBlk(d, blk, 0x100, 2, 0);
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = (s16)d->w >> 2;
                r.h = d->h;
                LoadImage(&r, (u8*)blk + 0x10);
            }
            n = blk->hdr >> 8;
            if (n != 0) {
                blk = (TimBlk*)((u8*)blk + n);
                if (((u8*)blk)[0] == 0x23 && up) {
                    r.x = blk->x;
                    r.y = *(u16*)((u8*)blk + 0xE) & 0xFFF;
                    r.w = blk->w;
                    r.h = blk->h;
                    LoadImage(&r, (u8*)blk + 0x10);
                    d->clut = (*(u32*)((u8*)blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)blk + 0xC) >> 4 & 0x3F);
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
                LoadImage(&r, (u8*)blk + 0x10);
            }
            n = blk->hdr >> 8;
            if (n != 0) {
                blk = (TimBlk*)((u8*)blk + n);
                if (((u8*)blk)[0] == 0x23 && up) {
                    r.x = blk->x;
                    r.y = *(u16*)((u8*)blk + 0xE) & 0xFFF;
                    r.w = blk->w;
                    r.h = blk->h;
                    LoadImage(&r, (u8*)blk + 0x10);
                    d->clut = (*(u32*)((u8*)blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)blk + 0xC) >> 4 & 0x3F);
                }
            }
            break;
        case 0x42:
            d->x = blk->x;
            d->y = *(u16*)((u8*)blk + 0xE) & 0xFFF;
            d->w = blk->w;
            d->h = blk->h;
            d->tpage = 0x100 | (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
            d->clut = 0;
            d->u = (*(s32*)((u8*)blk + 0xC) & 0xFFF) % 64;
            d->v = (*(s16*)((u8*)blk + 0xE) & 0xFFF) % 256;
            d->flags |= 2;
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = d->w;
                r.h = d->h;
                LoadImage(&r, (u8*)blk + 0x10);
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
static inline void TexLoad_SetPos(TexLoad* d, TimBlk* blk, s16* q, s32 mode, s32 shift, u32 fl) {
    *(Rect16*)&d->x = *(Rect16*)(q);
    d->w = blk->w;
    d->h = blk->h;
    d->tpage = (s16)(d->y & 0x100) >> 4 | ((d->x & 0x3FF) >> 6 | mode) | (d->y & 0x200) << 2;
    d->u = (s16)d->x % 64 << shift;
    d->v = (s16)d->y % 256;
    d->flags |= fl;
}

// Loads textures of file p+4 into table gMenuTex (entry by id in gMenuTexIds, VRAM position from MenuPic_VramPos) and,
// with bit 11 in p[0], uploads them to VRAM; marks entries with flags 0x10000000/0x20000000/0x100000
// Завантажує текстури файлу p+4 у таблицю gMenuTex (запис — за ідентифікатором у gMenuTexIds, положення у VRAM — з
// MenuPic_VramPos) і, з бітом 11 у p[0], вивантажує їх у VRAM; позначає записи прапорцями
// 0x10000000/0x20000000/0x100000
void MenuTex_LoadFile(u8* p) {
    s32 up = *(u16*)(p) >> 11 & 1;
    u8* file = *(u8* P32*)(p + 4);
    s32 k;
    s32 i;
    u8* ent;
    TimBlk* blk;
    TexLoad* d;
    s16* q;
    Rect16 r;
    u32 n;

    for (k = 0; k < *(s32*)(file + 8); k++) {
        ent = file + 0x10 + k * 8;
        blk = (TimBlk*)(file + *(s32*)(ent + 4));
        for (i = 0; i < 0x12C; i++) {
            if (gMenuTexIds[i] == *(s32*)(ent)) {
                break;
            }
        }
        if (i == 0x12C) {
            continue;
        }
        d = (TexLoad*)(gMenuTex + i * 0x24);
        d->id = *(s32*)(ent);
        d->type = ((u8*)blk)[0];
        d->file = file;
        d->blk = blk;
        q = MenuPic_VramPos(*(s32*)(ent), 0);
        if (q == NULL) {
            continue;
        }
        switch (((u8*)blk)[0]) {
        case 0x23:
            break;
        case 0x40:
            TexLoad_SetPos(d, blk, q, 0, 2, 0);
            if (up) {
                r.x = d->x;
                r.y = d->y;
                r.w = (s16)d->w >> 2;
                r.h = d->h;
                LoadImage(&r, (u8*)blk + 0x10);
            }
            n = blk->hdr >> 8;
            if (n != 0) {
                blk = (TimBlk*)((u8*)blk + n);
                if (((u8*)blk)[0] == 0x23 && up) {
                    r.x = blk->x;
                    r.y = *(u16*)((u8*)blk + 0xE) & 0xFFF;
                    r.w = blk->w;
                    r.h = blk->h;
                    LoadImage(&r, (u8*)blk + 0x10);
                    d->clut = (*(u32*)((u8*)blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)blk + 0xC) >> 4 & 0x3F);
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
                LoadImage(&r, (u8*)blk + 0x10);
            }
            n = blk->hdr >> 8;
            if (n != 0) {
                blk = (TimBlk*)((u8*)blk + n);
                if (((u8*)blk)[0] == 0x23 && up) {
                    r.x = blk->x;
                    r.y = *(u16*)((u8*)blk + 0xE) & 0xFFF;
                    r.w = blk->w;
                    r.h = blk->h;
                    LoadImage(&r, (u8*)blk + 0x10);
                    d->clut = (*(u32*)((u8*)blk + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)blk + 0xC) >> 4 & 0x3F);
                }
            }
            break;
        case 0x42:
            *(Rect16*)&d->x = *(Rect16*)(q);
            d->w = blk->w;
            d->h = blk->h;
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
                LoadImage(&r, (u8*)blk + 0x10);
            }
            break;
        }
        ((TexLoad*)(gMenuTex + i * 0x24))->flags |= 0x10000000;
        if (up) {
            ((TexLoad*)(gMenuTex + i * 0x24))->flags |= 0x20000000;
        } else {
            ((TexLoad*)(gMenuTex + i * 0x24))->flags &= ~0x20000000;
        }
        if (MenuTex_IsShadow(((TexLoad*)(gMenuTex + i * 0x24))->id)) {
            ((TexLoad*)(gMenuTex + i * 0x24))->flags |= 0x100000;
        }
    }
}

// Uploads the picture of animated texture p to VRAM
// Вивантажує картинку анімованої текстури p у VRAM
void AnimTex_Upload(TexLoad* p) {
    Rect16 r;

    r.x = (s16)p->x;
    r.y = (s16)p->y;
    r.w = (s16)p->w;
    r.h = (s16)p->h;
    LoadImage(&r, (u32*)(p->blk + 0x10));
}

// Uploads image block t (0x40 — 4-bit, 0x41 — 8-bit, 0x42 — 16-bit) to VRAM at the coordinates from d
// and computes the texture page and u/v; for a 4- or 8-bit block also uploads the following palette 0x23
// Вивантажує у VRAM блок зображення t (0x40 — 4-бітний, 0x41 — 8-бітний, 0x42 — 16-бітний) за координатами з d
// і рахує сторінку текстури та u/v; для 4- й 8-бітного блоку вивантажує ще й палітру 0x23, що йде за ним
void MenuTex_Upload(TimBlk* t, TexLoad* d) {
    Rect16 r;
    u32 n;

    switch (((u8*)t)[0]) {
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
        LoadImage(&r, (u8*)t + 0x10);
        n = t->hdr >> 8;
        if (n != 0) {
            t = (TimBlk*)((u8*)t + n);
            if (((u8*)t)[0] == 0x23) {
                r.x = t->x;
                r.y = *(u16*)((u8*)t + 0xE) & 0xFFF;
                r.w = t->w;
                r.h = t->h;
                LoadImage(&r, (u8*)t + 0x10);
                d->clut = (*(u32*)((u8*)t + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)t + 0xC) >> 4 & 0x3F);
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
        LoadImage(&r, (u8*)t + 0x10);
        n = t->hdr >> 8;
        if (n != 0) {
            t = (TimBlk*)((u8*)t + n);
            if (((u8*)t)[0] == 0x23) {
                r.x = t->x;
                r.y = *(u16*)((u8*)t + 0xE) & 0xFFF;
                r.w = t->w;
                r.h = t->h;
                LoadImage(&r, (u8*)t + 0x10);
                d->clut = (*(u32*)((u8*)t + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)t + 0xC) >> 4 & 0x3F);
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
        LoadImage(&r, (u8*)t + 0x10);
        break;
    }
}

// Prepares the font table and the place for fonts in VRAM; the menu font slots are empty
// Готує таблицю шрифтів і місце для них у VRAM; слоти шрифтів меню порожні
void Fonts_InitMenu(void) {
    s32 i = 0;

    if (gFontsLoaded == 0) {
        GameState* gs;

        gFontsLoaded = 1;
        for (; i < 4; i++) {
            gFonts[i].used = 0;
            gFonts[i].file = NULL;
        }
        gCurFont = 0;
        gLastFontSlot = 0;
        gClutNext = 0;
        gStrings = NULL;
        gStrTbl = 0;
        gs = gGameState;
        gFontVramX = (gVramLayout[gs->numPlayers - 1].slot[19].page & 0xF) << 6;
        {
            u8* e = (u8*)gVramLayout + (gs->numPlayers - 1) * 0x58;
            s32 hi = e[0x4E];
            s32 lo = e[0x4D];

            gFontClutX = 0x3C0;
            gFontClutY = 0x100;
            gFontVramY = lo + ((hi & 0x10) << 4);
        }
    }
    for (i = 0; i < 3; i++) {
        gMenuFontSlots[i] = -1;
    }
}

// Frees the menu fonts and strings
// Звільняє шрифти й рядки меню
void Fonts_FreeMenu(void) {
    s32 i;

    if (gFontsLoaded != 0) {
        for (i = 0; i < 4; i++) {
            Font_Free(i);
        }
        gCurFont = 0;
        gLastFontSlot = 0;
        gStrings = 0;
        gClutNext = 0;
    }
    Font_FreeStrings();
    gFontsLoaded = 0;
}

void MenuFont_Upload(s8 slot);

// Attaches the font of resource p: takes a free one of the four gFonts slots (first the one after gLastFontSlot), makes
// it current (gCurFont), stores data p+4, the character table (+0x14) and the header (+0x1C); with flag 0x800 uploads
// it to VRAM at once (MenuFont_Upload). Subtype p[3] 1–3 writes the slot to gMenuFontSlots[0][0], [2], [1]; for a used
// font computes the largest bytes +3 and +8 of the character entries (maxW, maxH). Returns the slot or -1
// Підключає шрифт ресурсу p: бере вільний із чотирьох слотів gFonts (спершу наступний після gLastFontSlot), робить його
// поточним (gCurFont), запам'ятовує дані p+4, таблицю символів (+0x14) і заголовок (+0x1C); з прапорцем 0x800 одразу
// вивантажує у VRAM (MenuFont_Upload). Підтип p[3] 1–3 записує слот у gMenuFontSlots[0][0], [2], [1]; для зайнятого
// шрифту рахує найбільші байти +3 і +8 записів символів (maxW, maxH). Повертає слот або -1
s8 MenuFont_Attach(u8* p) {
    s8 slot = -1;
    s32 i;
    u8* d;

    if (gClutNext == 0) {
#ifdef PC_PORT
        // a bug of the original: before the first font there is no current one, and the write went to address 3
        // помилка оригіналу: до першого шрифту поточного немає, і запис ішов за адресою 3
        u16 clut = Clut_Upload(gFontClut, (s16)gFontClutX, (s16)gFontClutY);

        if (gCurFont != NULL) {
            gCurFont->clut = clut;
        }
#else
        gCurFont->clut = Clut_Upload(gFontClut, (s16)gFontClutX, (s16)gFontClutY);
#endif
        gFontClutY++;
    }
    i = gLastFontSlot + 1;
    if (i >= 4) {
        i = 0;
    }
    if (gFonts[i].used == 0) {
        slot = i;
    } else {
        for (i = 0; i < 4; i++) {
            if (gFonts[i].used == 0) {
                slot = i;
                break;
            }
        }
    }
    d = *(u8* P32*)(p + 4);
    if (slot != -1) {
        gLastFontSlot = slot;
        gCurFont = &gFonts[slot];
        gCurFont->used = 1;
        gCurFont->file = d;
        gCurFont->glyphs = d + *(s32*)(d + 0x14);
        gCurFont->hdr = d + *(s32*)(d + 0x1C);
        if (*(u16*)(p) & 0x800) {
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
    if (gCurFont->used == 1) {
        gCurFont->maxW = 0;
        gCurFont->maxH = 0;
        for (i = 0; i < *(u16*)((u8*)gCurFont->file + 0xA); i++) {
            u8* c = gCurFont->glyphs + i * 11;

            if (c[3] > gCurFont->maxW) {
                gCurFont->maxW = c[3];
            }
            if (gCurFont->maxH < (s8)c[8]) {
                gCurFont->maxH = (s8)c[8];
            }
        }
    }
    return slot;
}

// Attaches the loaded string file (pointer at p+4): the offsets in the table become pointers, the table becomes
// gStrings (StrEnt — so that the write to the table does not alias gStrTbl and the loop condition reads its copy)
// Підключає завантажений файл рядків (покажчик у p+4): зміщення в таблиці стають покажчиками, таблиця — gStrings
// (StrEnt — щоб запис у таблицю не перетинався з gStrTbl і умова циклу читала її копію)
void StrFile_Attach(u8* p) {
    StrEnt* t;
    s32 i;

    gStrTbl = *(StrHdr* P32*)(p + 4);
    t = (StrEnt*)((u8*)gStrTbl + (gStrTbl->unk10 + 0x10));
    for (i = 0; i < gStrTbl->count; i++) {
        t[i].ofs += (s32)gStrTbl + gStrTbl->unk10;
    }
    gStrings = (void* P32*)t;
}

// Image block 0x40 in a texture file: VRAM coordinates, texture page and u/v in it, upload (LoadImage); if a palette
// block 0x23 follows, uploads the palette too and computes clut. Returns t
// Блок зображення 0x40 у файлі текстур: координати у VRAM, сторінка текстури й u/v у ній, вивантаження (LoadImage);
// якщо за ним іде блок палітри 0x23 — вивантажує й палітру та рахує clut. Повертає t
u8* TexBlk_Upload(TimBlk* t, TexLoad* d) {
    Rect16 r;
    TimBlk* c;
    u32 n;

    switch (((u8*)t)[0]) {
    case 0x23:
        break;
    case 0x40:
        d->x = t->x;
        d->y = *(u16*)((u8*)t + 0xE) & 0xFFF;
        d->w = t->w;
        d->h = t->h;
        d->tpage = (s16)(d->y & 0x100) >> 4 | (d->x & 0x3FF) >> 6 | (d->y & 0x200) << 2;
        d->u = (*(s32*)((u8*)t + 0xC) & 0xFFF) % 64 << 2;
        d->v = (*(s16*)((u8*)t + 0xE) & 0xFFF) % 256;
        r.x = d->x;
        r.y = d->y;
        r.w = (s16)d->w >> 2;
        r.h = d->h;
        LoadImage(&r, (u8*)t + 0x10);
        n = t->hdr >> 8;
        if (n != 0) {
            c = (TimBlk*)((u8*)t + n * 16);
            if (((u8*)c)[0] != 0x23) {
                return (u8*)t;
            }
            r.x = c->x;
            r.y = *(u16*)((u8*)c + 0xE) & 0xFFF;
            r.w = c->w;
            r.h = c->h;
            LoadImage(&r, (u8*)c + 0x10);
            d->clut = (*(u32*)((u8*)c + 0xC) >> 16 & 0xFFF) << 6 | (*(u32*)((u8*)c + 0xC) >> 4 & 0x3F);
        }
        break;
    case 0x41:
    case 0x42:
        break;
    }
    return (u8*)t;
}

// Like Font_Upload (I): uploads font slot to VRAM at x = gFontClutX, y = gFontClutY (then y advances by the height) and
// makes it current (gCurFont). If gClutNext == 0, first stores into clut the result of Clut_Upload for gFontClut at
// the same coordinates and advances y by 1
// Як Font_Upload (I): вивантажує шрифт slot у VRAM за координатами x = gFontClutX, y = gFontClutY (далі y зсувається на
// висоту) і робить його поточним (gCurFont). Якщо gClutNext == 0, спершу кладе в clut результат Clut_Upload для
// gFontClut у тих самих координатах і зсуває y на 1
void MenuFont_Upload(s8 slot) {
    TexLoad d;

    gCurFont = &gFonts[slot];
    if (gClutNext == 0) {
        gCurFont->clut = Clut_Upload(gFontClut, (s16)gFontClutX, (s16)gFontClutY);
        gFontClutY++;
    }
    ((TimBlk*)gCurFont->hdr)->x = gFontClutX;
    ((TimBlk*)gCurFont->hdr)->y = gFontClutY;
    gFontClutY += ((TimBlk*)gCurFont->hdr)->h;
    TexBlk_Upload((TimBlk*)gCurFont->hdr, &d);
    gCurFont->tpage = d.tpage;
    gCurFont->u = d.u;
    gCurFont->v = d.v;
    gCurFont->clut = 0;
    gCurFont->unk2 = 3;
}

void Text_DrawWrapped(s32 font, char* str, s16* rect, s16 gap, u32* ot, u32 col);

// Prints string idx from table gStrings (if the table is loaded) via Text_DrawWrapped
// Виводить рядок idx з таблиці gStrings (якщо таблицю завантажено) через Text_DrawWrapped
void Text_DrawStrId(s32 a, s32 idx, s32 c, s16 d, s32 e, s32 f) {
    void* str;

    if (gStrings != NULL) {
        str = gStrings[idx];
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
    g = Font_FindGlyph(' ', fe->file, fe->glyphs);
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
            g = Font_FindGlyph(c, fe->file, fe->glyphs);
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

// Start state of the menu: a random song, empty counters, tables of screens and handlers
// Початковий стан меню: випадкова пісня, порожні лічильники, таблиці екранів та обробників
void Menu_Init(void) {
    s32 i;

    MS->screen = 0;
    MS->next = 0;
    gMenuIdleFrames = 0;
    gMenuFrames = 0;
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



// Current item of screen m (items[sel])
// Поточний пункт екрана m (items[sel])
#define SCR_CUR(m) (((MenuScreen*)(m))->items[((MenuScreen*)(m))->sel])

extern u8 gSaveCurPlayer;
extern u8 gSave1B;
extern s32 gCheatFlags;
extern MenuScreenFn P32 gMenuStepFns[];
extern MenuScreenFn P32 gMenuButtonFns[];
void Menu_StopMovie(void);
void Menu_SelectForItem(u16* m, SceneElem* item);
void Menu_ApplyModeFlags(SceneElem* p);
void Menu_ValidateBeforeShow(s32 a);

// Menu step: makes screen MS->screen current (gActiveScreen), for screens with music starts (MenuMusic_Play) or stops
// (MenuMusic_Stop) it, computes the current item (+0x84), calls item handler gMenuStepFns and then the gMenuButtonFns
// handlers of the parent screen chain (+0xA) until one returns nonzero. Then by buttons (gCheatFlags) switches rank
// gSave.rank, draws the menu (Menu_ValidateBeforeShow, Menu_ApplyModeFlags, Menu_StoreSelection) and after 0x709 frames
// on screen 4 goes to 0x3A.
// Note: in case 40 a separate block variable h (with g assigned many times, GCC does not move the musicOn read above
// the store to gSaveCurPlayer); direct MS->… near Menu_SelectForItem and in the chain loop keep %hi(gActiveScreen) in
// s1 until the loop end
// Крок меню: робить поточним екран MS->screen (gActiveScreen), для екранів з музикою вмикає (MenuMusic_Play) чи вимикає
// (MenuMusic_Stop) її, рахує поточний пункт (+0x84), викликає обробник пункту gMenuStepFns і далі обробники
// gMenuButtonFns ланцюжка батьківських екранів (+0xA), поки котрийсь не поверне не нуль. Потім за кнопками
// (gCheatFlags) перемикає звання gSave.rank, малює меню (Menu_ValidateBeforeShow, Menu_ApplyModeFlags,
// Menu_StoreSelection) і після 0x709 кадрів на екрані 4 переходить на 0x3A.
// Примітка: у case 40 окрема змінна блоку h (з g, присвоєною багато разів, GCC не переносить читання musicOn вище
// запису gSaveCurPlayer); прямі MS->… біля Menu_SelectForItem і в циклі ланцюжка тримають %hi(gActiveScreen) в s1 до
// кінця циклу
void Menu_Step(void) {
    s32 res = 0;
    MenuState* g;
    SaveData* t;
    s32 k;
    MenuScreenFn fn;

    MS->inputEvents = 0;
    if (gPads[0].buttons != 0 || gPads[1].buttons != 0) {
        gMenuIdleFrames = 0;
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

        gSaveCurPlayer = h->stage;
        if (h->musicOn != 0 && h->musicPlaying == 0 && !(MS->flags & 1)) {
            MenuMusic_Play(h->song);
            h->musicPlaying = 1;
        }
        break;
    }
    case 4:
    case 5:
    case 29:
        gSave1B = 0;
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
        Menu_StopMovie();
    }
    if (gActiveScreen->items != NULL) {
        g->curItem = (u8*)(gActiveScreen->items + gActiveScreen->sel);
    } else {
        g->curItem = NULL;
    }
    Menu_SelectForItem((u16*)gActiveScreen, (SceneElem*)MS->curItem);
    g = &gMenuState;
    if (g->menus[0] != NULL && gMenuStepFns[g->menus[0]->menuNo] != NULL) {
        res = PCALL(MenuScreenFn, gMenuStepFns[g->menus[0]->menuNo])((u8*)gActiveScreen);
    }
    Menu_BindSlider((s32)gActiveScreen, MS->curItem);
    if (MS->iter != -1 && res == 0) {
        do {
            gActiveScreen = gMenuScreens[MS->iter];
            fn = gMenuButtonFns[gActiveScreen->id];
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
    Menu_ApplyModeFlags((SceneElem*)g->curItem);
    Menu_StoreSelection(g->menus[0]);
    if (gMenuIdleFrames > 0x708 && MS->screen == 4) {
        g->next = 0x3A;
    }
    RODATA_PAD(); // in the original TU 4 more zero bytes follow the jump table / у TU оригіналу після таблиці переходів ще 4 нульові байти
}

extern u8* P32 gMenuResLists[];
extern s16 gCommonResList[];
s32 MenuRes_LoadList(s16* list, s32 b);
s32 MenuRes_UnloadList(s16* list);


// Menu frame: for each of the 59 screens except the current one calls handler gMenuHiddenFns (while timer +2 is
// nonzero; without a handler the timer is reset) or gMenuVisibleFns (screen visible, bit 1), and for a hidden screen
// whose resources are still loaded (bit 2) frees its list gMenuResLists (MenuRes_UnloadList). For the current screen
// loads its resources if they are not loaded yet (MenuRes_LoadList, bit 2 — "loaded"), with bit 0x1000 — the shared
// list gCommonResList (once, gMenuInputLock), and calls its handler; bit 0x8000 first waits for the CD
// Кадр меню: для кожного з 59 екранів, крім поточного, викликає обробник gMenuHiddenFns (поки таймер +2 не нуль; без
// обробника таймер скидається) або gMenuVisibleFns (екран видимий, біт 1), а прихованому екрану, ресурси якого ще
// завантажено (біт 2), звільняє список gMenuResLists (MenuRes_UnloadList). Поточному екрану завантажує ресурси, якщо їх
// ще не завантажено (MenuRes_LoadList, біт 2 — «завантажено»), за бітом 0x1000 — спільний список gCommonResList (раз,
// gMenuInputLock), і викликає його обробник; біт 0x8000 спершу чекає на CD
void Menu_Frame(void) {
    MenuScreen* d;

    for (MS->iter = 0; MS->iter < 59; MS->iter++) {
        if (MS->iter != MS->screen) {
            d = gMenuScreens[MS->iter];
            if (d->timer != 0) {
                if (gMenuHiddenFns[MS->iter] != NULL) {
                    PCALL(MenuScreenFn, gMenuHiddenFns[MS->iter])((u8*)d);
                } else {
                    d->timer = 0;
                }
            } else if (d->flags & 2) {
                if (gMenuVisibleFns[MS->iter] != NULL) {
                    PCALL(MenuScreenFn, gMenuVisibleFns[MS->iter])((u8*)d);
                }
            } else if (d->flags & 4) {
                d->flags &= ~4;
                MenuRes_UnloadList((s16*)gMenuResLists[d->id]);
            }
        }
    }
    MS->iter = MS->screen;
    d = gMenuScreens[MS->iter];
    if (!(d->flags & 4)) {
        if (gMenuResLists[d->id] != NULL && MenuRes_LoadList((s16*)gMenuResLists[d->id], (d->flags >> 14) & 1) != 0) {
            d->flags |= 4;
        }
    }
    if (gMenuInputLock == 0 && (d->flags & 0x1000)) {
        if (MenuRes_LoadList(gCommonResList, (d->flags >> 13) & 1) != 0) {
            gMenuInputLock = 1;
        }
    }
    MS->iter = MS->screen;
    d = gMenuScreens[MS->iter];
    if (d->timer != 0) {
        if ((s16)d->flags & 0x8000) {
            Cd_WaitIdle(2);
            gMenuIdleFrames = 0;
        }
        if (gMenuHiddenFns[MS->iter] != NULL) {
            PCALL(MenuScreenFn, gMenuHiddenFns[MS->iter])((u8*)d);
        } else {
            d->timer = 0;
        }
    } else if (d->flags & 2) {
        if (gMenuVisibleFns[MS->iter] != NULL) {
            PCALL(MenuScreenFn, gMenuVisibleFns[MS->iter])((u8*)d);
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
        gMenuIdleFrames = 0;
        gMenuFrames = 0;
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

// Goes on from the current screen; from screens 5 and 0x1D the progress starts over
// Переходить далі з поточного екрана; з екранів 5 і 0x1D прогрес починається спочатку
void Menu_Leave(void) {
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

// Item of type 0xC with number id and its index, or NULL
// Пункт типу 0xC з номером id та його індекс або NULL
u8* MenuScreen_FindItem(MenuScreen* p, s32 id, s32* idx) {
    SceneElem* r = NULL;

    if (p->items != NULL) {
        for (*idx = 0; *idx < p->count; (*idx)++) {
            SceneElem* e = (SceneElem*)((u8*)p->items + *idx * 0x78);

            if (e->type == 0xC && e->id == id) {
                r = e;
                break;
            }
        }
    }
    return (u8*)r;
}

// First available element of type type (only 12, 13 or 0x11) of array p->unk10 (0x78 bytes each), conditions as in
// MenuItem_FindFirstAvail; the index is written to *idx. If there is none — NULL
// Перший доступний елемент типу type (лише 12, 13 чи 0x11) масиву p->unk10 (по 0x78 байтів), умови як у
// MenuItem_FindFirstAvail; індекс пишеться в *idx. Якщо такого немає — NULL
u8* MenuItem_FindAvailOfType(MenuScreen* p, s32 type, s32* idx) {
    SceneElem* r = NULL;

    *idx = 0;
    if (p->items != NULL) {
        for (*idx = 0; *idx < p->count; (*idx)++) {
            SceneElem* e = (SceneElem*)((u8*)p->items + *idx * 0x78);

            if (e->type == type && ((e->type == 12 || e->type == 13) || e->type == 0x11)) {
                u32 fl = e->cond;

                if ((fl & 0x40000000) && (gPadBufs[1] >> 4) != 8) {
                    continue;
                }
                if ((fl & 0x2000000) && gPadActuators[MS->player].status != 1) {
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
    return (u8*)r;
}

#define CUR_ITEM(t) (*(u8* P32*)((t) + 4) + (s8)(t)[3] * 12)
// Whether menu item it is unavailable (conditions as in Menu_FirstAvailItem); g is the gMenuState menu state
// Чи недоступний пункт it меню (умови як у Menu_FirstAvailItem); g — стан меню gMenuState
#define ITEM_OFF(it, g) \
    (!((it)[3] & (g)->itemMask) || \
     ((s8)(it)[0] == 4 && ((gSave.coursesWon[(s8)(it)[1] >> 3] >> ((it)[1] & 7)) & 1)) || \
     ((s8)(it)[0] == 8 && ((gSave.fugitivesCaught[(s8)(it)[1] >> 3] >> ((it)[1] & 7)) & 1)) || \
     (((it)[2] & 0x40) && gPads[(g)->player].analog == 0) || \
     (((it)[2] & 0x20) && gPads[(g)->player].analog != 0) || \
     (((it)[2] & 0x80) && (gPadBufs[1] >> 4) != 8))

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
    MenuDesc* t;
    u8* e;
    u8* it;
    MenuScreen* scr;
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
        if (t != NULL && t->items != NULL) {
            it = CUR_ITEM((u8*)t);

            if (ITEM_OFF(it, g)) {
                t->sel = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    {
        MenuState* g = &gMenuState;

        t = g->menus[2];
        if (t != NULL && t->items != NULL) {
            it = CUR_ITEM((u8*)t);

            if (ITEM_OFF(it, g)) {
                t->sel = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    {
        MenuState* g = &gMenuState;

        t = g->menus[3];
        if (t != NULL && t->items != NULL) {
            it = CUR_ITEM((u8*)t);

            if (ITEM_OFF(it, g)) {
                t->sel = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    if (gSave.mode == 1) {
        t = (MenuDesc*)MENU(0xE);
        if (t != NULL && t->items != NULL) {
            MenuState* g = &gMenuState;
            it = CUR_ITEM((u8*)t);

            if (ITEM_OFF(it, g)) {
                t->sel = Menu_FirstAvailItem(t);
            }
            Menu_StoreSelection(t);
        }
    }
    {
        MenuState* g = &gMenuState;

        t = g->menus[0];
        if (t != NULL && t->items != NULL) {
            it = CUR_ITEM((u8*)t);

            if (ITEM_OFF(it, g)) {
                t->sel = Menu_FirstAvailItem(t);
            }
        }
    }
    if ((gPadBufs[1] >> 4) != 8) {
        if (gSave.mode == 8) {
            gPlayerRecs[0].monkey = 1;
        } else {
            if (gPlayerRecs[0].monkey == 1) {
                t = (MenuDesc*)MENU(0x1A);
                gPlayerRecs[0].monkey = 2;
                Menu_SelectById(t, 2);
            }
            if (gPlayerRecs[1].monkey == 1) {
                t = (MenuDesc*)MENU(0x1B);
                gPlayerRecs[1].monkey = 2;
                Menu_SelectById(t, 2);
            }
        }
    }
    scr = (MenuScreen*)gMenuScreens[MS->screen];
    cur = scr->sel;
    gActiveScreen = scr;
    e = (u8*)(u32)(cur * 0x78 + *(s32*)((u8*)scr + 0x10));
#ifdef PC_PORT
    // a screen without a table of items: the original read the first one at address 8
    // екран без таблиці пунктів: оригінал читав перший за адресою 8
    if (*(s32*)((u8*)scr + 0x10) == 0) {
        gActiveScreen->sel = 0;
    } else
#endif
    if (!(*(u16*)(e + 8) == 0xC || *(u16*)(e + 8) == 0xD || *(s16*)(e + 8) == 0x11) ||
        ((*(u32*)(e) & 0x40000000) && (gPadBufs[1] >> 4) != 8) ||
        ((*(u32*)(e) & 0x2000000) && gPadActuators[MS->player].status != 1) ||
        ((*(u32*)(e) & 0x10000000) && gSave.unk1B == 0) ||
        ((*(u32*)(e) & 0x8000000) && gSave.mode != 4) ||
        ((*(u32*)(e) & 0x4000000) && gSave.mode == 4)) {
        gActiveScreen->sel = MenuItem_FindFirstAvail((MenuScreen*)gActiveScreen, a);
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
    t = (MenuDesc*)MENU(0x21);
    if (t != NULL && t->items != NULL) {
        MenuState* g = &gMenuState;
        it = CUR_ITEM((u8*)t);

        if (ITEM_OFF(it, g)) {
            t->sel = Menu_FirstAvailItem(t);
            Menu_SelectById(t, MS->player);
        }
    }
    t = (MenuDesc*)MENU(0x22);
    if (t != NULL && t->items != NULL) {
        MenuState* g = &gMenuState;
        it = CUR_ITEM((u8*)t);

        if (ITEM_OFF(it, g)) {
            t->sel = Menu_FirstAvailItem(t);
            Menu_SelectById(t, gPlayerRecs[MS->player].padLayout);
        }
    }
}

#undef CUR_ITEM
#undef ITEM_OFF

// Selects the gMenuDescs menu for item item of type 13 by its value +0x12 (for 10 and 13 also by byte 9 of gPlayerRecs,
// for 43 by byte 7) and makes it current (MS->menus[0]); the previous item pointer +0xA8 moves to +0xA4, the new one
// points at the selected menu item, and +0x17 gets the number of available items (Menu_CountItems)
// Вибирає меню gMenuDescs для пункту item типу 13 за його значенням +0x12 (для 10 і 13 — ще й за байтом 9 gPlayerRecs,
// для 43 — за байтом 7) і робить його поточним (MS->menus[0]); попередній покажчик пункту +0xA8 переходить у +0xA4,
// новий — на вибраний пункт меню, а +0x17 — кількість доступних пунктів (Menu_CountItems)
void Menu_SelectForItem(u16* m, SceneElem* item) {
    MenuState* g = MS;

    g->menus[0] = NULL;
    g->itemCount = 0;
    if (item == NULL) {
        return;
    }
    if (item->type == 13) {
        switch (item->id) {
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

extern s8 gPlayer1Gang;

// By game mode (gSave.mode) selects menu descriptors MS->menus[1..3] from table gMenuDescs; in mode 32 the second
// depends on gPlayer1Gang, in mode 17 the third on gPlayer1Bike (< 0x12 or not); otherwise all NULL.
// case 1 is visible only from the jump table (it starts at 1)
// За режимом гри (gSave.mode) вибирає з таблиці gMenuDescs описи меню MS->menus[1..3];
// у режимі 32 другий залежить від gPlayer1Gang, у режимі 17 третій — від gPlayer1Bike (< 0x12 чи ні); інакше всі NULL.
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
            switch (gPlayer1Gang) {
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
            if (gPlayer1Bike >= 0x12) {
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
void Menu_ApplyModeFlags(SceneElem* p) {
    if (p != NULL && p->type < 14 && p->type >= 12) {
        switch (p->id) {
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
    pl[0].prevBike = 0x7F;
    pl[1].prevBike = 0x7F;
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
    Menu_SelectById(gMenuDescs[7], gPlayer1Bike);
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
        gPlayerRecs[0].prevBike = 0x7F;
        gPlayerRecs[1].prevBike = 0x7F;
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


extern s32 gMenuItemTarget[];
extern s32 gMenuItemFocus[];
extern s32 gMenuPadTarget[];
extern s32 gMenuTriangleTarget[];
extern MenuScreenFn P32 gMenuButtonFns[];
extern MenuScreenFn P32 gMenuStepFns[];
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
s32 Screen_StepTimeout(MenuScreen* p);
s32 Menu_CheckAnyButton(MenuScreen* m);
s32 Menu_CheckSecretCombo(MenuScreen* m);
void Screen_StepList(s8* p);
s32 Screen_StepSongs(MenuScreen* p);
s32 SaveScreen_Step(MenuScreen* p);
s32 SaveScreen_Step2(MenuScreen* p);
s32 SaveScreen_Step3(MenuScreen* p);
s32 SaveScreen_Step4(MenuScreen* p);
s32 Menu_ExitToGame(void);

// Initial fill of the menu tables: gMenuItemTarget, gMenuItemFocus (81 entries), gMenuPadTarget (6), gMenuMappedTarget,
// gMenuTriangleTarget (59 entries, one per screen) with screen numbers, the rest -1; screen handlers gMenuButtonFns
// (default Menu_HandleItemButtons) and item handlers gMenuStepFns (default Screen_StepList)
// Початкове заповнення таблиць меню: gMenuItemTarget, gMenuItemFocus (81 запис), gMenuPadTarget (6), gMenuMappedTarget,
// gMenuTriangleTarget (59 записів, по одному на екран) номерами екранів, решта -1; обробники екранів gMenuButtonFns
// (типово Menu_HandleItemButtons) і пунктів gMenuStepFns (типово Screen_StepList)
void Menu_InitTables(void) {
    s32 i;

    for (i = 0; i <= 0x50; i++) {
        gMenuItemTarget[i] = -1;
    }
    gMenuItemTarget[2] = 5;
    gMenuItemTarget[3] = 29;
    gMenuItemTarget[4] = 42;
    gMenuItemTarget[5] = 6;
    gMenuItemTarget[7] = 24;
    gMenuItemTarget[6] = 27;
    gMenuItemTarget[27] = 30;
    gMenuItemTarget[28] = 32;
    gMenuItemTarget[29] = 36;
    gMenuItemTarget[30] = 34;
    gMenuItemTarget[31] = 38;
    gMenuItemTarget[63] = 43;
    gMenuItemTarget[64] = 44;
    gMenuItemTarget[65] = 45;
    gMenuItemTarget[66] = 46;
    gMenuItemTarget[70] = 50;
    gMenuItemTarget[69] = 47;
    gMenuItemTarget[68] = 48;
    gMenuItemTarget[67] = 49;
    gMenuItemTarget[71] = 51;
    gMenuItemTarget[8] = 8;
    gMenuItemTarget[14] = 9;
    gMenuItemTarget[11] = 57;
    gMenuItemTarget[20] = 25;
    gMenuItemTarget[60] = 39;
    gMenuItemTarget[25] = 57;
    gMenuItemTarget[15] = 57;
    gMenuItemTarget[19] = 26;
    gMenuItemTarget[32] = 31;
    gMenuItemTarget[55] = 40;
    gMenuItemTarget[36] = 57;
    gMenuItemTarget[61] = 57;
    gMenuItemTarget[59] = 26;
    gMenuItemTarget[38] = 33;
    gMenuItemTarget[42] = 57;
    gMenuItemTarget[44] = 57;
    gMenuItemTarget[47] = 35;
    gMenuItemTarget[52] = 57;
    for (i = 0; i <= 0x50; i++) {
        gMenuItemFocus[i] = -1;
    }
    gMenuItemFocus[9] = 8;
    gMenuItemFocus[10] = 8;
    gMenuItemFocus[12] = 11;
    gMenuItemFocus[13] = 11;
    gMenuItemFocus[26] = 25;
    gMenuItemFocus[16] = 15;
    gMenuItemFocus[17] = 15;
    gMenuItemFocus[18] = 15;
    gMenuItemFocus[33] = 32;
    gMenuItemFocus[34] = 32;
    gMenuItemFocus[35] = 32;
    gMenuItemFocus[37] = 36;
    gMenuItemFocus[39] = 38;
    gMenuItemFocus[40] = 38;
    gMenuItemFocus[41] = 38;
    gMenuItemFocus[43] = 42;
    gMenuItemFocus[45] = 44;
    gMenuItemFocus[46] = 44;
    gMenuItemFocus[48] = 47;
    gMenuItemFocus[49] = 47;
    gMenuItemFocus[50] = 47;
    gMenuItemFocus[51] = 47;
    gMenuItemFocus[53] = 52;
    gMenuItemFocus[54] = 52;
    gMenuItemFocus[56] = 55;
    gMenuItemFocus[57] = 55;
    gMenuItemFocus[58] = 55;
    gMenuItemFocus[62] = 61;
    for (i = 0; i <= 5; i++) {
        gMenuPadTarget[i] = -1;
    }
    for (i = 0; i <= 0x3A; i++) {
        ((s32*)gMenuMappedTarget)[i] = -1;
    }
    ((s32*)gMenuMappedTarget)[0] = 1;
    ((s32*)gMenuMappedTarget)[1] = 3;
    ((s32*)gMenuMappedTarget)[3] = 2;
    ((s32*)gMenuMappedTarget)[2] = 4;
    ((s32*)gMenuMappedTarget)[6] = 7;
    ((s32*)gMenuMappedTarget)[12] = 13;
    ((s32*)gMenuMappedTarget)[16] = 17;
    ((s32*)gMenuMappedTarget)[22] = 4;
    ((s32*)gMenuMappedTarget)[20] = 21;
    ((s32*)gMenuMappedTarget)[21] = 22;
    ((s32*)gMenuMappedTarget)[11] = 10;
    ((s32*)gMenuMappedTarget)[15] = 10;
    ((s32*)gMenuMappedTarget)[19] = 10;
    ((s32*)gMenuMappedTarget)[10] = 8;
    ((s32*)gMenuMappedTarget)[13] = 8;
    ((s32*)gMenuMappedTarget)[14] = 8;
    ((s32*)gMenuMappedTarget)[17] = 8;
    ((s32*)gMenuMappedTarget)[28] = 27;
    ((s32*)gMenuMappedTarget)[18] = 8;
    ((s32*)gMenuMappedTarget)[23] = 8;
    ((s32*)gMenuMappedTarget)[37] = 36;
    ((s32*)gMenuMappedTarget)[51] = 42;
    ((s32*)gMenuMappedTarget)[50] = 42;
    ((s32*)gMenuMappedTarget)[48] = 42;
    ((s32*)gMenuMappedTarget)[47] = 42;
    ((s32*)gMenuMappedTarget)[49] = 42;
    ((s32*)gMenuMappedTarget)[25] = 24;
    ((s32*)gMenuMappedTarget)[39] = 38;
    ((s32*)gMenuMappedTarget)[26] = 24;
    ((s32*)gMenuMappedTarget)[41] = 40;
    ((s32*)gMenuMappedTarget)[9] = 8;
    ((s32*)gMenuMappedTarget)[56] = 42;
    ((s32*)gMenuMappedTarget)[58] = 4;
    for (i = 0; i <= 0x3A; i++) {
        gMenuTriangleTarget[i] = -1;
    }
    gMenuTriangleTarget[5] = 4;
    gMenuTriangleTarget[29] = 4;
    gMenuTriangleTarget[42] = 4;
    gMenuTriangleTarget[6] = 5;
    gMenuTriangleTarget[25] = 24;
    gMenuTriangleTarget[30] = 29;
    gMenuTriangleTarget[36] = 29;
    gMenuTriangleTarget[7] = 5;
    gMenuTriangleTarget[8] = 5;
    gMenuTriangleTarget[34] = 29;
    gMenuTriangleTarget[32] = 29;
    gMenuTriangleTarget[24] = 5;
    gMenuTriangleTarget[27] = 5;
    gMenuTriangleTarget[31] = 30;
    gMenuTriangleTarget[35] = 34;
    gMenuTriangleTarget[33] = 32;
    gMenuTriangleTarget[38] = 29;
    gMenuTriangleTarget[39] = 38;
    gMenuTriangleTarget[43] = 42;
    gMenuTriangleTarget[44] = 42;
    gMenuTriangleTarget[45] = 42;
    gMenuTriangleTarget[40] = 38;
    gMenuTriangleTarget[46] = 42;
    gMenuTriangleTarget[51] = 42;
    gMenuTriangleTarget[50] = 42;
    gMenuTriangleTarget[47] = 42;
    gMenuTriangleTarget[48] = 42;
    gMenuTriangleTarget[49] = 42;
    gMenuTriangleTarget[26] = 24;
    gMenuTriangleTarget[9] = 8;
    gMenuTriangleTarget[41] = 40;
    gMenuTriangleTarget[56] = 42;
    gMenuTriangleTarget[58] = 4;
    for (i = 0; i <= 0x3A; i++) {
        ((s32*)gMenuButtonFns)[i] = (s32)Menu_HandleItemButtons;
    }
    gMenuButtonFns[0] = MenuItem_GotoMapped;
    gMenuButtonFns[1] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[3] = Screen_StepTimeout;
    gMenuButtonFns[42] = Menu_CheckSecretCombo;
    gMenuButtonFns[53] = Menu_CheckAnyButton;
    gMenuButtonFns[54] = Menu_ConfirmBack;
    gMenuButtonFns[55] = Menu_ConfirmBack;
    gMenuButtonFns[43] = SaveScreen_Step;
    gMenuButtonFns[44] = SaveScreen_Step2;
    gMenuButtonFns[45] = SaveScreen_Step3;
    gMenuButtonFns[46] = SaveScreen_Step4;
    gMenuButtonFns[49] = MenuItem_HandlePlayerOpts;
    gMenuButtonFns[51] = MenuItem_HandleSplitOpts;
    gMenuButtonFns[48] = VolumeScreen_Step;
    gMenuButtonFns[47] = Jukebox_Step;
    gMenuButtonFns[50] = MenuItem_GotoMappedBtn;
    gMenuButtonFns[21] = MenuItem_GotoMappedBtn;
    gMenuButtonFns[52] = Records_NameEntryStep;
    gMenuButtonFns[56] = (MenuScreenFn)NameEntry_Step;
    gMenuButtonFns[26] = MenuItem_HandleCourseSel;
    gMenuButtonFns[57] = (MenuScreenFn)Menu_ExitToGame;
    gMenuButtonFns[2] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[6] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[12] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[16] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[20] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[22] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[11] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[15] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[19] = Menu_CheckAnyKeySfx;
    gMenuButtonFns[25] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    gMenuButtonFns[39] = (MenuScreenFn)MenuItem_HandleTrioOpts;
    gMenuButtonFns[58] = Menu_CheckAnyKeySfx;
    for (i = 0; i <= 0x24; i++) {
        ((s32*)gMenuStepFns)[i] = (s32)Screen_StepList;
    }
    gMenuStepFns[31] = Screen_StepSongs;
}

// Buttons of the pads the item belongs to
// Кнопки контролерів, яким належить пункт
s32 Menu_HandleItemButtons(s8* p) {
    return Menu_HandleButtons(p, p[0xE], p[0xE] + p[0xF]);
}

extern u8 gPrevOpponents;
extern u8 gPrevTraffic;
extern u8 gPrevCops;

// Menu item with three gSave settings (bytes 9–11). For p+2 == 0x7FFF saves them in gPrevOpponents–gPrevCops; after
// Menu_HandleItemButtons, on code MS->inputEvents == 4 (and result 1) restores the saved values and selects them in
// menus gMenuDescs[11]–[13]. Other menu codes do nothing. Returns the result of Menu_HandleItemButtons, with 2 instead
// of 0
// Пункт меню з трьома налаштуваннями gSave (байти 9–11). Для p+2 == 0x7FFF зберігає їх у gPrevOpponents–gPrevCops;
// після Menu_HandleItemButtons за кодом MS->inputEvents == 4 (і результату 1) повертає збережені значення й вибирає їх
// у меню gMenuDescs[11]–[13]. Решта кодів меню нічого не робить. Повертає результат Menu_HandleItemButtons, а замість 0
// — 2
s32 MenuItem_HandleTrioOpts(s8* p) {
    s32 r;

    if (*(s16*)(p + 2) == 0x7FFF) {
        SaveData* t = &gSave;

        gPrevOpponents = t->opponents;
        gPrevTraffic = t->traffic;
        gPrevCops = t->cops;
    }
    r = Menu_HandleItemButtons(p);
    switch (MS->inputEvents) {
    case 4:
        if (r == 1) {
            SaveData* t = &gSave;

            t->opponents = gPrevOpponents;
            Menu_SelectById(gMenuDescs[11], (s8)gPrevOpponents);
            t->traffic = gPrevTraffic;
            Menu_SelectById(gMenuDescs[12], (s8)gPrevTraffic);
            t->cops = gPrevCops;
            Menu_SelectById(gMenuDescs[13], (s8)gPrevCops);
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

extern s32 gNameGridRow;
extern s32 gNameGridCol;
extern s32 gNameEntryPos;
// The name being entered (9 bytes with the terminating zero), word-aligned: the inlined strcpy copies it by words
// Ім'я, яке вводять (9 байтів із нулем), вирівняне на слово: вбудований strcpy копіює його словами
extern char gNameEntryBuf[] ALIGNED(4);
extern char gCheatEntry[];
extern u8 gNameGridChars[]; // character grid, 5 rows of 9 / сітка символів, 5 рядків по 9
extern char* P32 gCheatNames[]; // cheat codes entered as the player name: HAMZNX, GPOWOP, FDMFG, EQWJD, DIEOF, CMB, BDK, KLFSDA / чит-коди, що вводяться як ім’я гравця: HAMZNX, GPOWOP, FDMFG, EQWJD, DIEOF, CMB, BDK, KLFSDA
extern s32 gCheatFlags; // bit k — gCheatNames[k] entered; the game checks only 0x01, 0x02, 0x04 and 0x20 / біт k — введено gCheatNames[k]; гра перевіряє лише 0x01, 0x02, 0x04 і 0x20
extern s32 gMenuTriangleTarget[];

// Name entry: character grid gNameGridChars (5 rows of 9, cursor gNameGridRow / gNameGridCol), name gNameEntryBuf with
// position gNameEntryPos. For p+2 == 0x7FFF it first resets everything and fills the name with «_». Buttons in the
// bottom row: 0–1 — back, 2 — forward, 3–4 — space, 5–6 — delete, 7–8 — done (copies the name to gCheatEntry and, if it
// is in gCheatNames, sets the matching bit in gCheatFlags). Returns 1 to exit, otherwise 2
// Введення імені: сітка символів gNameGridChars (5 рядків по 9, курсор gNameGridRow / gNameGridCol), ім'я gNameEntryBuf
// з позицією gNameEntryPos. Для p+2 == 0x7FFF спершу скидає все й заповнює ім'я «_». У нижньому рядку кнопки: 0–1 —
// назад, 2 — вперед, 3–4 — пробіл, 5–6 — стерти, 7–8 — готово (копіює ім'я в gCheatEntry і, якщо воно є в gCheatNames,
// ставить відповідний біт у gCheatFlags). Повертає 1 для виходу, інакше 2
s32 NameEntry_Step(s8* p) {
    s32 r = 0;
    s32 i;
    s32 k;

    if (*(s16*)(p + 2) == 0x7FFF) {
        gMenuIdleFrames = 0;
        gNameGridRow = 0;
        gNameGridCol = 0;
        gNameEntryPos = 0;
        __builtin_strcpy(gNameEntryBuf, "________"); // the original was built with the builtin strcpy / оригінал зібрано з вбудованим strcpy
        RODATA_PAD(); // in the original TU 4 more zero bytes follow the string / у TU оригіналу після рядка ще 4 нульові байти
    }
    for (i = p[0xE]; i < p[0xE] + p[0xF] && r == 0; i++) {
        if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
            MenuSfx_Play(3);
            r = 1;
            {
                MenuState* m = &gMenuState;

                m->next = *(u16*)&gMenuTriangleTarget[*(s16*)(p + 6)];
            }
        } else if (gPads[i].ent[PADK_CROSS].pressed > 0) {
            r = 2;
            if (gNameGridCol == 4) {
                switch (gNameGridRow) {
                case 3:
                case 4:
                    if ((u32)gNameEntryPos < 8) {
                        gNameEntryBuf[gNameEntryPos] = ' ';
                        if (gNameEntryPos < 7) {
                            gNameEntryPos++;
                        }
                    }
                    break;
                case 5:
                case 6:
                    gNameEntryBuf[gNameEntryPos] = '_';
                case 0:
                case 1:
                    if (gNameEntryPos > 0) {
                        gNameEntryPos--;
                    }
                    break;
                case 7:
                case 8:
                    if (gNameEntryBuf[gNameEntryPos] == '_') {
                        gNameEntryBuf[gNameEntryPos] = 0;
                    } else {
                        gNameEntryBuf[gNameEntryPos + 1] = 0;
                    }
                    strcpy(gCheatEntry, gNameEntryBuf);
                    for (k = 0; k < 8; k++) {
                        if (strcmp(gCheatEntry, gCheatNames[k]) == 0) {
                            gCheatFlags |= 1 << k;
                            break;
                        }
                    }
                    r = 1;
                    {
                        MenuState* m = &gMenuState;

                        m->next = *(u16*)(gMenuMappedTarget + *(s16*)(p + 6) * 4);
                    }
                    break;
                case 2:
                    if (gNameEntryPos < 7) {
                        gNameEntryPos++;
                    }
                    break;
                }
            } else {
                s32 cell = gNameGridCol * 9 + gNameGridRow;

                gNameEntryBuf[gNameEntryPos] = gNameGridChars[cell];
                if (gNameEntryPos < 7) {
                    gNameEntryPos++;
                }
            }
        } else if (gPads[i].ent[PADK_RIGHT].pressed != 0) {
            r = 2;
            switch (gNameGridRow) {
            case 0:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                if (gNameGridCol == 4) {
                    gNameGridRow += 2;
                } else {
                    gNameGridRow += 1;
                }
                break;
            default:
                gNameGridRow++;
                break;
            }
            if (gNameGridRow >= 9) {
                gNameGridRow = 0;
            }
        } else if (gPads[i].ent[PADK_LEFT].pressed != 0) {
            r = 2;
            switch (gNameGridRow) {
            case 1:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
                if (gNameGridCol == 4) {
                    gNameGridRow -= 2;
                } else {
                    gNameGridRow -= 1;
                }
                break;
            default:
                gNameGridRow--;
                break;
            }
            if (gNameGridRow < 0) {
                gNameGridRow = 8;
            }
        } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
            r = 2;
            if (++gNameGridCol >= 5) {
                gNameGridCol = 0;
            }
        } else if (gPads[i].ent[PADK_UP].pressed != 0) {
            r = 2;
            if (--gNameGridCol < 0) {
                gNameGridCol = 4;
            }
        }
    }
    if (r == 0) {
        r = 2;
    }
    RODATA_PAD(); // in the original TU the jump table of the next function is aligned to 8 / у TU оригіналу таблиця переходів наступної функції вирівняна на 8
    return r;
}

// Track records table row (0x14 bytes, 8 of them from +0x10 of a gTrackRecords entry)
// Рядок таблиці рекордів траси (0x14 байтів, по 8 від +0x10 запису gTrackRecords)
typedef struct {
    /* 0x00 */ char name[0xC];
    /* 0x0C */ s32 time; // in 1/300 s; 9999 — empty / у 1/300 с; 9999 — порожньо
    /* 0x10 */ s8 bike; // byte for Bike_NameStrId / байт для Bike_NameStrId
    /* 0x11 */ s8 flagE7;
    /* 0x12 */ s8 flagE8;
    /* 0x13 */ s8 flagE6;
} BestRow;

// Track entry in gTrackRecords (0xB0 bytes): from +0x10 — 8 records rows
// Запис траси в gTrackRecords (0xB0 байтів): від +0x10 — 8 рядків рекордів
typedef struct {
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ BestRow rows[8];
} BestTbl;

extern s32 gSplitFrames[];

// Name entry for the records table: the same character grid as in NameEntry_Step, but «done» (7–8) inserts the result
// of player gSave.curPlayer (gPlayerRecs time, bike, opponents/traffic/cops marks) into the track table gTrackRecords
// and, if it is first place, copies it to the table header gSplitFrames. Returns 1 to exit, otherwise 2
// Variable n is shared by the grid cell number and the table place, as in the original
// Введення імені для таблиці рекордів: та сама сітка символів, що й у NameEntry_Step, але «готово» (7–8) вставляє
// результат гравця gSave.curPlayer (час gPlayerRecs, мотоцикл, позначки opponents/traffic/cops) у таблицю траси
// gTrackRecords і, якщо це перше місце, копіює в заголовок таблиці gSplitFrames. Повертає 1 для виходу, інакше 2
// Змінна n спільна для номера клітинки сітки й місця в таблиці, як в оригіналі
s32 Records_NameEntryStep(MenuScreen* p) {
    s32 r = 0;
    s32 i;
    s32 k;
    s32 n;
    s8* t = (s8*)&gSave;

    if (p->timer == 0x7FFF) {
        gMenuIdleFrames = 0;
        gNameGridRow = 0;
        gNameGridCol = 0;
        gNameEntryPos = 0;
    }
    for (i = (s8)p->firstPlayer; i < (s8)p->firstPlayer + (s8)p->numPlayers && r == 0; i++) {
        if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
            MenuSfx_Play(3);
            MS->next = 0x1A;
            r = 1;
        } else if (gPads[i].ent[PADK_CROSS].pressed > 0) {
            r = 2;
            if (gNameGridCol == 4) {
                switch (gNameGridRow) {
                case 3:
                case 4:
                    if ((u32)gNameEntryPos < 8) {
                        gNameEntryBuf[gNameEntryPos] = ' ';
                        if (gNameEntryPos < 7) {
                            gNameEntryPos++;
                        }
                    }
                    break;
                case 5:
                case 6:
                    gNameEntryBuf[gNameEntryPos] = '_';
                case 0:
                case 1:
                    if (gNameEntryPos > 0) {
                        gNameEntryPos--;
                    }
                    break;
                case 7:
                case 8: {
                    BestTbl* tb;
                    s32 pl;
                    s32 trk;

                    gNameEntryBuf[8] = 0;
                    n = 0;
                    pl = (u8)t[0x13];
                    trk = ((SaveData*)t)->course - 0x38;
                    tb = (BestTbl*)gTrackRecords + trk;
                    k = 7;
                    do {
                        if (tb->rows[k].time >= gPlayerRecs[pl].time) {
                            n = k;
                        }
                    } while (--k >= 0);
                    for (k = 7; n < k; k--) {
                        tb->rows[k].flagE6 = tb->rows[k - 1].flagE6;
                        tb->rows[k].flagE7 = tb->rows[k - 1].flagE7;
                        tb->rows[k].flagE8 = tb->rows[k - 1].flagE8;
                        tb->rows[k].time = tb->rows[k - 1].time;
                        tb->rows[k].bike = tb->rows[k - 1].bike;
                        strcpy(tb->rows[k].name, tb->rows[k - 1].name);
                    }
                    tb->rows[n].bike = gPlayerRecs[pl].bike;
                    tb->rows[n].time = gPlayerRecs[pl].time;
                    tb->rows[n].flagE6 = ((SaveData*)t)->cops;
                    tb->rows[n].flagE7 = ((SaveData*)t)->opponents;
                    tb->rows[n].flagE8 = ((SaveData*)t)->traffic;
                    for (k = 0; k < 8; k++) {
                        if (gNameEntryBuf[k] == '_') {
                            gNameEntryBuf[k] = ' ';
                        }
                    }
                    strcpy(tb->rows[n].name, gNameEntryBuf);
                    if (n == 0) {
                        for (k = 0; k < 4; k++) {
                            ((s32*)tb->pad0)[k] = gSplitFrames[k];
                        }
                    }
                    MS->next = 0x1A;
                    r = 1;
                    break;
                }
                case 2:
                    if (gNameEntryPos < 7) {
                        gNameEntryPos++;
                    }
                    break;
                }
            } else {
                n = gNameGridCol * 9 + gNameGridRow;
                gNameEntryBuf[gNameEntryPos] = gNameGridChars[n];
                if (gNameEntryPos < 7) {
                    gNameEntryPos++;
                }
            }
        } else if (gPads[i].ent[PADK_RIGHT].pressed != 0) {
            r = 2;
            switch (gNameGridRow) {
            case 0:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                if (gNameGridCol == 4) {
                    gNameGridRow += 2;
                } else {
                    gNameGridRow += 1;
                }
                break;
            default:
                gNameGridRow++;
                break;
            }
            if (gNameGridRow >= 9) {
                gNameGridRow = 0;
            }
        } else if (gPads[i].ent[PADK_LEFT].pressed != 0) {
            r = 2;
            switch (gNameGridRow) {
            case 1:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
                if (gNameGridCol == 4) {
                    gNameGridRow -= 2;
                } else {
                    gNameGridRow -= 1;
                }
                break;
            default:
                gNameGridRow--;
                break;
            }
            if (gNameGridRow < 0) {
                gNameGridRow = 8;
            }
        } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
            r = 2;
            if (++gNameGridCol >= 5) {
                gNameGridCol = 0;
            }
        } else if (gPads[i].ent[PADK_UP].pressed != 0) {
            r = 2;
            if (--gNameGridCol < 0) {
                gNameGridCol = 4;
            }
        }
    }
    if (r == 0) {
        r = 2;
    }
    RODATA_PAD();
    return r;
}

extern s32 gChanCfgDefaults[][4];
extern s32 gVolumeChanged;
extern s32 gPrevSurround;
extern u8* P32 gVolumeItem;
extern MenuDesc* P32 gVolumeDesc;
void Snd_SetChannelVol(s32 i, s32 v);
void MenuSfx_PlayVol(u32 k, s32 v);
void VolumeScreen_StopSfx(void);

// Sound channel settings entry (gChanCfgDefaults, copy in gChanCfgs); +0xC — volume
// Запис налаштувань каналу звуку (gChanCfgDefaults, копія в gChanCfgs); +0xC — гучність
typedef struct {
    s32 v[4];
} ChanCfg;

// Channel volume screen. On entry (p+2 == 0x7FFF) saves gSave.surround and the settings of seven channels
// (gChanCfgDefaults → gChanCfgs) and sets flag gVolumeChanged; when the flag is set, the function clears it and plays
// the sound of item MS->slider. After Menu_HandleItemButtons, by MS->inputEvents: 1 — restore the saved volumes, 4 —
// restore everything together with gSave.surround (both only when the result is 1), 0x10/0x20 — VolumeScreen_StopSfx
// (if gVolumeItem is set) and the flag again, 0x40/0x80 — apply volume MS->sliderOut to the channel of item gVolumeItem
// and play the sound. Returns the result of Menu_HandleItemButtons
// Екран гучності каналів. Під час входу (p+2 == 0x7FFF) запам'ятовує gSave.surround і налаштування семи каналів
// (gChanCfgDefaults → gChanCfgs) і ставить прапорець gVolumeChanged; поставлений прапорець функція скидає і грає звук
// пункту MS->slider. Після Menu_HandleItemButtons за MS->inputEvents: 1 — повернути збережені гучності, 4 — повернути
// все разом із gSave.surround (обидва лише за результату 1), 0x10/0x20 — VolumeScreen_StopSfx (якщо є gVolumeItem) і
// знову прапорець, 0x40/0x80 — застосувати гучність MS->sliderOut до каналу пункту gVolumeItem і зіграти звук. Повертає
// результат Menu_HandleItemButtons
s32 VolumeScreen_Step(MenuScreen* p) {
    s32 r;
    s32 i;
    MenuState* g;

    if (p->timer == 0x7FFF) {
        SaveData* t = &gSave;

        gPrevSurround = t->surround;
        for (i = 0; i < 7; i++) {
            gChanCfgDefaults[i][3] = t->chanVol[i];
            ((ChanCfg*)gChanCfgs)[i] = ((ChanCfg*)gChanCfgDefaults)[i];
            Snd_SetChannelVol(i, t->chanVol[i]);
        }
        gVolumeChanged = 1;
    }
    if (gVolumeChanged != 0) {
        Slider* e;

        g = MS;
        e = g->slider;
        gVolumeChanged = 0;
        if (e != NULL) {
            MenuSfx_PlayVol(e->chan, *g->sliderOut);
        }
    }
    r = Menu_HandleItemButtons((s8*)p);
    switch (MS->inputEvents) {
    case 0x10:
    case 0x20:
        if (gVolumeItem != NULL) {
            VolumeScreen_StopSfx();
        }
        gVolumeChanged = 1;
        break;
    case 0x40:
    case 0x80:
        switch ((s8)gVolumeItem[0xB]) {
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
            VolumeScreen_StopSfx();
            for (i = 0; i < 7; i++) {
                Snd_SetChannelVol(i, gSave.chanVol[i] = gChanCfgDefaults[i][3] = ((ChanCfg*)gChanCfgs)[i].v[3]);
            }
        }
        break;
    case 0:
    case 2:
    case 8:
        break;
    case 4:
        if (r == 1) {
            VolumeScreen_StopSfx();
            {
                SaveData* t = &gSave;

                t->surround = gPrevSurround;
                Menu_SelectById(gVolumeDesc, (s8)gPrevSurround);
                for (i = 0; i < 7; i++) {
                    Snd_SetChannelVol(i, t->chanVol[i] = gChanCfgDefaults[i][3]);
                }
            }
        }
        break;
    }
    return r;
}

extern s8 gPrevPadLayouts[];
extern s8 gPrevVibration[];

// Menu item with the settings of six gPlayerRecs entries (bytes 8 and 0x17). For p+2 == 0x7FFF saves them to
// gPrevPadLayouts/gPrevVibration; after Menu_HandleItemButtons, for code MS->inputEvents == 4 (and result 1) restores
// the saved values and selects the values of entry MS->player in menus gMenuDescs[34], [35]. Other menu codes do
// nothing
// Пункт меню з налаштуваннями шести записів gPlayerRecs (байти 8 і 0x17). Для p+2 == 0x7FFF зберігає їх у
// gPrevPadLayouts/gPrevVibration; після Menu_HandleItemButtons за кодом MS->inputEvents == 4 (і результату 1) повертає
// збережені значення й вибирає в меню gMenuDescs[34], [35] значення запису MS->player. Решта кодів меню нічого не
// робить
s32 MenuItem_HandlePlayerOpts(MenuScreen* p) {
    s32 r;
    s32 i;
    PlayerRec* t;

    if (p->timer == 0x7FFF) {
        for (i = 0; i < 6; i++) {
            gPrevPadLayouts[i] = gPlayerRecs[i].padLayout;
            gPrevVibration[i] = gPlayerRecs[i].vibration;
        }
    }
    r = Menu_HandleItemButtons((s8*)p);
    switch (MS->inputEvents) {
    case 4:
        if (r == 1) {
            for (i = 0; i < 6; i++) {
                gPlayerRecs[i].padLayout = gPrevPadLayouts[i];
                gPlayerRecs[i].vibration = gPrevVibration[i];
            }
            t = gPlayerRecs;
            Menu_SelectById(gMenuDescs[34], t[MS->player].padLayout);
            Menu_SelectById(gMenuDescs[35], t[MS->player].vibration);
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

extern u8 gPrevCatchUp;
extern u8 gPrevViewLayout;

// Menu item with two settings values (gSave.catchUp, unk17). For p+2 == 0x7FFF saves them to
// gPrevCatchUp/gPrevViewLayout; after Menu_HandleItemButtons, for code MS->inputEvents == 4 (and result 1) restores the
// saved values and selects them in menus gMenuDescs[30], [29]. Other menu codes do nothing (switch tree, as in
// Jukebox_Step)
// Пункт меню з двома значеннями налаштувань (gSave.catchUp, unk17). Для p+2 == 0x7FFF зберігає їх у
// gPrevCatchUp/gPrevViewLayout; після Menu_HandleItemButtons за кодом MS->inputEvents == 4 (і результату 1) повертає
// збережені значення й вибирає їх у меню gMenuDescs[30], [29]. Решта кодів меню нічого не робить (дерево switch, як у
// Jukebox_Step)
s32 MenuItem_HandleSplitOpts(MenuScreen* p) {
    s32 r;

    if (p->timer == 0x7FFF) {
        gPrevCatchUp = gSave.catchUp;
        gPrevViewLayout = gSave.viewLayout;
    }
    r = Menu_HandleItemButtons((s8*)p);
    switch (MS->inputEvents) {
    case 4:
        if (r == 1) {
            gSave.catchUp = gPrevCatchUp;
            Menu_SelectById(gMenuDescs[30], (s8)gPrevCatchUp);
            gSave.viewLayout = gPrevViewLayout;
            Menu_SelectById(gMenuDescs[29], (s8)gPrevViewLayout);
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
s32 Screen_StepSongs(MenuScreen* p);

// Jukebox menu item (gMenuDescs[31], [32]). For p+2 == 0x7FFF sets MS->songSelPos = 2, selects the current song and its
// state and saves songOn[] to gJukeboxSongOnBackup. Then tries Screen_StepSongs, Menu_HandleListButtons and
// Menu_HandleItemButtons until one of them returns nonzero. By code MS->inputEvents: 0x10/0x20 move MS->songSelPos
// within 0..4, 4 (with result 1) restores the saved songOn[]. Other menu codes (0–2, 8, 0x40, 0x80) do nothing: it is
// with them that GCC builds a comparison tree rather than a jump table
// Пункт меню джукбокса (gMenuDescs[31], [32]). Для p+2 == 0x7FFF ставить MS->songSelPos = 2, вибирає поточну пісню і її
// стан і зберігає songOn[] у gJukeboxSongOnBackup. Далі пробує Screen_StepSongs, Menu_HandleListButtons і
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
    r = Screen_StepSongs(p);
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
// 3) in MS->flags; if the item did not fire and the flag is set, transfers the value from gMenuMappedTarget and returns
// 1
// Як MenuItem_GotoMapped для пункту p, але через Menu_HandleItemButtons: для p->unk2 == 0x7FFF спершу знімає прапорець
// 8 (біт 3) у MS->flags; якщо пункт не спрацював, а прапорець стоїть — переносить значення з gMenuMappedTarget і
// повертає 1
s32 MenuItem_GotoMappedBtn(MenuScreen* p) {
    s32 r = p->timer;

    gMenuIdleFrames = 0;
    if (r == 0x7FFF) {
        MenuState* m = &gMenuState;

        m->flags &= ~8;
    }
    r = Menu_HandleItemButtons((s8*)p);
    if (r == 0) {
        MenuState* m = &gMenuState;

        if (m->flags & 8) {
            m->next = *(u16*)(gMenuMappedTarget + m->screen * 4);
            r = 1;
        }
    }
    return r;
}

// After 181 ticks waits for any button
// Через 181 такт чекає на будь-яку кнопку
s32 Screen_StepAnyKey(MenuScreen* p) {
    s32 r = 0;

    if (gMenuFrames >= 0xB5) {
        r = Menu_CheckAnyKeySfx(p);
    }
    return r;
}

// Menu item p: if p->unk2 == 0, checks players p[0xE]..p[0xE]+p[0xF] in gPads — when at least one of 14 buttons is
// pressed (pressed > 0), plays sound 2 and sets bit 4 in the menu state flags. Without bit 1 in the flags returns 1 and
// transfers the value from gMenuMappedTarget
// Пункт меню p: якщо p->unk2 == 0, перевіряє гравців p[0xE]..p[0xE]+p[0xF] у gPads — коли хоч одна з 14 кнопок
// натиснута (pressed > 0), грає звук 2 і ставить біт 4 у прапорцях стану меню. Без біта 1 у прапорцях повертає 1 і
// переносить значення з gMenuMappedTarget
s32 Menu_CheckAnyKeySfx(MenuScreen* p) {
    s32 k = p->timer;
    s32 r;
    s32 i;

    gMenuIdleFrames = 0;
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

        m->next = *(u16*)(gMenuMappedTarget + m->screen * 4);
    }
    return r;
}

// Resets counter gMenuIdleFrames. If r->unk2 == 0 and MS->flags is even, copies the value from gMenuMappedTarget for
// the current screen to gMenuState + 2 and returns 1, otherwise 0
// Скидає лічильник gMenuIdleFrames. Якщо r->unk2 == 0 і MS->flags парне, копіює в gMenuState + 2 значення з
// gMenuMappedTarget за поточним екраном і повертає 1, інакше 0
s32 MenuItem_GotoMapped(MenuScreen* r) {
    s32 res = 0;
    s32 k = r->timer;

    gMenuIdleFrames = 0;
    if (k == 0) {
        res = MS->flags % 2 == 0;
    }
    if (res == 1) {
        MenuState* g = MS;

        g->next = *(u16*)(gMenuMappedTarget + g->screen * 4);
    }
    return res;
}

// Input step of the “yes/no” screen: at the start resets the choice (menu 36); cross — with “yes” to the back screen,
// with “no” to the parent screen, triangle — to the parent screen. Returns 1 — chosen, 2 — nothing pressed
// Крок уведення екрана «так/ні»: на початку скидає вибір (меню 36); хрестик — з «так» на екран повернення, з «ні» на
// батьківський, трикутник — на батьківський. Повертає 1 — вибрано, 2 — нічого не натиснуто
s32 Menu_ConfirmBack(MenuScreen* p) {
    s32 r;
    s32 i;
    s32 snd;

    r = 0;
    if (p->timer != 0) {
        MS->confirmYes = 0;
        Menu_SelectById(gMenuDescs[36], 0);
    }
    for (i = (s8)p->firstPlayer; i < (s8)p->firstPlayer + (s8)p->numPlayers && r == 0; i++) {
        MenuState* g = &gMenuState;
        PadCtl* e = &gPads[i];

        if (e->ent[PADK_CROSS].pressed > 0) {
            snd = 2;
            if (g->confirmYes) {
                r = 1;
                g->next = g->backScreen;
            } else {
                r = 1;
                g->next = (u16)p->parent;
            }
        } else if (e->ent[PADK_TRIANGLE].pressed > 0) {
            snd = 3;
            r = 1;
            g->next = (u16)p->parent;
        } else {
            continue;
        }
        MenuSfx_Play(snd);
    }
    if (r == 0) {
        r = 2;
    }
    return r;
}

// After 301 ticks goes to the next screen
// Через 301 такт переходить до наступного екрана
s32 Screen_StepTimeout(MenuScreen* p) {
    s32 r = 0;

    if (p->timer == 0x7FFF) {
        MS->idleStart = gMenuTicks;
    } else if ((u32)(gMenuTicks - MS->idleStart) >= 0x12D) {
        Cd_WaitIdle(2);
        gMenuIdleFrames = 0;
        r = 1;
    }
    if (r == 1) {
        MenuState* g = MS;

        g->next = *(u16*)(gMenuMappedTarget + g->screen * 4);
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
        gMenuIdleFrames = 0;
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
        if (gMenuIdleFrames > 900) {
            gMenuIdleFrames = 0;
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
// switches to screen 0x38 and 1. Otherwise the first player m[0xE]..m[0xE]+m[0xF] with △ pressed (if
// gMenuTriangleTarget is not
// -1 for the current screen) gives sound 3, a switch to screen gSave.returnScreen and 1; with no action — the result of
// Menu_HandleButtons
// Пункт m: якщо в гравця 0 утримано L1, R1, R2 і Left та натиснуто ×, а поточний елемент — тип 12 з id 0x47, перехід на
// екран 0x38 і 1. Інакше перший гравець m[0xE]..m[0xE]+m[0xF] з натиснутим △ (якщо для поточного екрана
// gMenuTriangleTarget не
// -1) дає звук 3, перехід на екран gSave.returnScreen і 1; без дії — результат Menu_HandleButtons
s32 Menu_CheckSecretCombo(MenuScreen* m) {
    s32 r = 0;
    SceneElem* b = (u8*)m->items;
    s32 i;

    if (b != NULL) {
        SceneElem* e = (SceneElem*)((u8*)b + m->sel * 0x78);

        if (gPads[0].ent[PADK_L1].timer > 0 && gPads[0].ent[PADK_R1].timer > 0 && gPads[0].ent[PADK_R2].timer > 0 && gPads[0].ent[PADK_LEFT].timer > 0 &&
            gPads[0].ent[PADK_CROSS].pressed > 0 && e->type == 12 && e->id == 0x47) {
            MS->next = 0x38;
            r = 1;
        }
        for (i = (s8)m->firstPlayer; i < (s8)m->firstPlayer + (s8)m->numPlayers && r == 0; i++) {
            if (gPads[i].ent[PADK_TRIANGLE].pressed > 0 && gMenuTriangleTarget[MS->screen] != -1) {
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

extern s32 gMenuItemTarget[]; // target screen for an item of type 0xC/0xD by id (-1 — none) / екран переходу для пункту типу 0xC/0xD за id (-1 — немає)
extern s32 gMenuItemFocus[]; // item to go to within the screen, by id (-1 — none) / пункт, на який перейти в межах екрана, за id (-1 — немає)
extern s32 gMenuPadTarget[]; // the same for items of type 0x11 by field +0x64 / те саме для пунктів типу 0x11 за полем +0x64
void Menu_SelectNext(MenuScreen* m);
void Menu_SelectPrev(MenuScreen* m);



// Button handling on menu screen m without an item list: button 0x4A of players 0–1 leads to screen gMenuTriangleTarget
// (or to 0x36/0x37 with return, with bit 0x400), then players a..b-1: 0x2A/0x32 — previous/next item (Menu_SelectPrev,
// Menu_SelectNext), 0x1A/0x22 — decrease/increase the value of slider MS->slider within limits, 0x52 — select (screen
// gMenuMappedTarget or a transition by item), 0x4A — back, 0x3A — screen 0x2A or track, 0x42 — screen 0x35. Returns 1
// on a transition, 2 on a press, otherwise 0
// Обробка кнопок на екрані меню m без списку пунктів: кнопка 0x4A гравців 0–1 веде на екран gMenuTriangleTarget (або на
// 0x36/0x37 з поверненням, за біта 0x400), далі гравці a..b-1: 0x2A/0x32 — попередній/наступний пункт (Menu_SelectPrev,
// Menu_SelectNext), 0x1A/0x22 — зменшити/збільшити значення повзунка MS->slider у межах, 0x52 — вибір (екран
// gMenuMappedTarget або перехід за пунктом), 0x4A — назад, 0x3A — екран 0x2A або трек, 0x42 — екран 0x35. Повертає 1 у
// разі переходу, 2 у разі натискання, інакше 0
s32 Menu_HandleButtons(s8* m, s32 a, s32 b) {
    s32 r = 0;
    s32 i;

    if (*(u8* P32*)(m + 0x10) != NULL) {
        for (i = 0; i < 2 && r == 0; i++) {
            if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
                r = 2;
                if (gMenuTriangleTarget[MS->screen] != -1) {
                    if ((*(u16*)(m) & 0x400) && gSave.raceDone != 0) {
                        if (gGameState->raceMode == 4) {
                            MS->next = 0x37;
                            MS->backScreen = gMenuTriangleTarget[MS->screen];
                            gMenuScreens[0x37]->parent = MS->screen;
                            gMenuScreens[0x37]->firstPlayer = m[0xE];
                            gMenuScreens[0x37]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        } else {
                            MS->next = 0x36;
                            MS->backScreen = gMenuTriangleTarget[MS->screen];
                            gMenuScreens[0x36]->parent = MS->screen;
                            gMenuScreens[0x36]->firstPlayer = m[0xE];
                            gMenuScreens[0x36]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        }
                    } else {
                        MS->next = gMenuTriangleTarget[MS->screen];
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
                Menu_SelectPrev((MenuScreen*)m);
            } else if (gPads[i].ent[PADK_DOWN].pressed != 0) {
                r = 2;
                MS->inputEvents |= 0x20;
                Menu_SelectNext((MenuScreen*)m);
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
                if (((s32*)gMenuMappedTarget)[MS->screen] != -1) {
                    MS->next = ((s32*)gMenuMappedTarget)[MS->screen];
                    MenuSfx_Play(r);
                    r = 1;
                } else {
                    SceneElem* e = &((MenuScreen*)m)->items[*(s16*)(m + 4)];

                    switch (e->type) {
                    case 0xC:
                    case 0xD:
                        if (gMenuItemTarget[e->id] != -1) {
                            MS->next = gMenuItemTarget[e->id];
                            MenuSfx_Play(2);
                            r = 1;
                        } else if (gMenuItemFocus[e->id] != -1) {
                            *(s16*)(m + 4) = Scene_FindElem((MenuScreen*)m, gMenuItemFocus[e->id]);
                            MenuSfx_Play(2);
                        } else {
                            MenuSfx_Play(4);
                        }
                        break;
                    case 0x11:
                        if (gMenuPadTarget[e->chanNo] != -1) {
                            *(s16*)(m + 4) = Scene_FindElem((MenuScreen*)m, gMenuPadTarget[e->chanNo]);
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
                if (gMenuTriangleTarget[MS->screen] != -1) {
                    if ((*(u16*)(m) & 0x400) && gSave.raceDone != 0) {
                        if (gGameState->raceMode == 4) {
                            MS->next = 0x37;
                            MS->backScreen = gMenuTriangleTarget[MS->screen];
                            gMenuScreens[0x37]->parent = MS->screen;
                            gMenuScreens[0x37]->firstPlayer = m[0xE];
                            gMenuScreens[0x37]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        } else {
                            MS->next = 0x36;
                            MS->backScreen = gMenuTriangleTarget[MS->screen];
                            gMenuScreens[0x36]->parent = MS->screen;
                            gMenuScreens[0x36]->firstPlayer = m[0xE];
                            gMenuScreens[0x36]->numPlayers = m[0xF];
                            r = 1;
                            MS->inputEvents |= 4;
                            MenuSfx_Play(3);
                        }
                    } else {
                        MS->next = gMenuTriangleTarget[MS->screen];
                        MenuSfx_Play(3);
                        r = 1;
                        MS->inputEvents |= 4;
                    }
                } else {
                    MenuSfx_Play(4);
                }
            } else if (gPads[i].ent[PADK_SQUARE].pressed > 0) {
                r = 2;
                if (!(*(u16*)(m) & 0x100)) {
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
                if (!(*(u16*)(m) & 0x200)) {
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


// Buttons of list menus[0]
// Кнопки списку menus[0]
void Screen_StepList(s8* p) {
    MS->inList = 1;
    Menu_HandleListButtons((MenuScreen*)p, MS->menus[0], p[0xE], p[0xE] + p[0xF]);
    MS->inList = 0;
}


// Button handling on menu screen a with item list b: first (if MS->inList is not set) button 0x4A of players 0–1 leads
// to screen gMenuTriangleTarget (or to 0x36/0x37 with return, with bit 0x400), then players c..d-1: 0x1A/0x22 —
// previous/next item of b, 0x52 — item select (transition by gMenuItemTarget, gMenuItemFocus, gMenuPadTarget or by id),
// 0x4A — back (gMenuTriangleTarget), 0x3A — screen 0x2A or track, 0x42 — screen 0x35. Returns 1 on a transition, 2 on a
// press, otherwise 0
// Обробка кнопок на екрані меню a зі списком пунктів b: спершу (якщо MS->inList не задано) кнопка 0x4A гравців 0–1 веде
// на екран gMenuTriangleTarget (або на 0x36/0x37 з поверненням, за біта 0x400), далі гравці c..d-1: 0x1A/0x22 —
// попередній/наступний пункт b, 0x52 — вибір пункту (перехід за gMenuItemTarget, gMenuItemFocus, gMenuPadTarget або за
// id), 0x4A — назад (gMenuTriangleTarget), 0x3A — екран 0x2A або трек, 0x42 — екран 0x35. Повертає 1 у разі переходу, 2
// у разі натискання, інакше 0
s32 Menu_HandleListButtons(MenuScreen* a, MenuDesc* b, s32 c, s32 d) {
    s32 r = 0;
    s32 i;

    if (b != NULL) {
        if (MS->inList == 0) {
            for (i = 0; i < 2 && r == 0; i++) {
                if (gPads[i].ent[PADK_TRIANGLE].pressed > 0) {
                    r = 2;
                    if (gMenuTriangleTarget[MS->screen] != -1) {
                        if ((a->flags & 0x400) && gSave.raceDone != 0) {
                            if (gGameState->raceMode == 4) {
                                MS->next = 0x37;
                                MS->backScreen = gMenuTriangleTarget[MS->screen];
                                gMenuScreens[0x37]->parent = MS->screen;
                                gMenuScreens[0x37]->firstPlayer = a->firstPlayer;
                                gMenuScreens[0x37]->numPlayers = a->numPlayers;
                                r = 1;
                                MS->inputEvents |= 4;
                                MenuSfx_Play(3);
                            } else {
                                MS->next = 0x36;
                                MS->backScreen = gMenuTriangleTarget[MS->screen];
                                gMenuScreens[0x36]->parent = MS->screen;
                                gMenuScreens[0x36]->firstPlayer = a->firstPlayer;
                                gMenuScreens[0x36]->numPlayers = a->numPlayers;
                                r = 1;
                                MS->inputEvents |= 4;
                                MenuSfx_Play(3);
                            }
                        } else {
                            MS->next = gMenuTriangleTarget[MS->screen];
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

                        if (gMenuItemTarget[id] != -1) {
                            MS->next = gMenuItemTarget[id];
                            MenuSfx_Play(2);
                            r = 1;
                        } else if (gMenuItemFocus[id] != -1) {
                            a->sel = Scene_FindElem(a, gMenuItemFocus[id]);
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
                        if (gMenuPadTarget[e->chanNo] != -1) {
                            a->sel = Scene_FindElem(a, gMenuPadTarget[e->chanNo]);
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
                    if (gMenuTriangleTarget[MS->screen] != -1) {
                        MS->next = gMenuTriangleTarget[MS->screen];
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



// Song screen: list 31 chooses the song, list 32 shows whether it is on
// Екран пісень: список 31 вибирає пісню, список 32 показує, чи її ввімкнено
s32 Screen_StepSongs(MenuScreen* p) {
    MenuDesc* P32* q = gMenuDescs;
    s32 r = MenuList_HandleUpDown((s32)p, q[31], (s8)p->firstPlayer, (s8)p->firstPlayer + (s8)p->numPlayers);

    if (MS->inputEvents & 0x30) {
        MenuState* g = MS;
        s8* t;

        Menu_StoreSelection(q[31]);
        t = (s8*)&gSave + g->song;
        Menu_SelectById((MenuDesc*)q[32], t[0xC0]);
    }
    return r;
}

// Up and Down of pads i..n-1 move the selection in list b; 2 — it has moved
// «Вгору» і «вниз» на контролерах i..n-1 пересувають вибір у списку b; 2 — вибір змінено
s32 MenuList_HandleUpDown(s32 a, MenuDesc* b, s32 i, s32 n) {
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

// List buttons of the first controller
// Кнопки списку на першому контролері
s32 Screen_StepPad1(s32 a) {
    s32 r = Menu_HandleListButtons((MenuScreen*)(u32)a, gCurMenu, 0, 1);

    if (r == 0) {
        r = 2;
    }
    return r;
}

// List buttons of the second controller
// Кнопки списку на другому контролері
s32 Screen_StepPad2(s32 a) {
    s32 r = Menu_HandleListButtons((MenuScreen*)(u32)a, gCurMenu, 1, 2);

    if (r == 0) {
        r = 2;
    }
    return r;
}

s32 MemCard_MenuStep(MenuScreen* p);

// Menu item p: if p->unk2 is nonzero — SaveMenu_Open, delay gSaveScreenDelay = 0x78, screen state of gSaveFile (+8) and
// its copy in +0xA — 0x15, returns 2; otherwise, once the delay has passed, waits for MemCard_MenuStep and on result 1
// closes (SaveMenu_Close)
// Пункт меню p: якщо p->unk2 ненульове — SaveMenu_Open, затримка gSaveScreenDelay = 0x78, стан екрана gSaveFile (+8) і
// копія в +0xA — 0x15, повертає 2; інакше, коли затримка минула, чекає MemCard_MenuStep і за результату 1 закриває
// (SaveMenu_Close)
s32 SaveScreen_Step(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    gMenuIdleFrames = 0;
    r = 0;
    if (k != 0) {
        SaveFile* s;

        r = 2;
        SaveMenu_Open();
        gSaveScreenDelay = 0x78;
        s = (SaveFile*)gSaveFile;
        ((u8*)s)[7] = 0;
        s->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (gSaveScreenDelay == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            SaveMenu_Close();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Same as SaveScreen_Step (a separate copy in the original)
// Те саме, що SaveScreen_Step (в оригіналі окрема копія)
s32 SaveScreen_Step2(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    gMenuIdleFrames = 0;
    r = 0;
    if (k != 0) {
        SaveFile* s;

        r = 2;
        SaveMenu_Open();
        gSaveScreenDelay = 0x78;
        s = (SaveFile*)gSaveFile;
        ((u8*)s)[7] = 0;
        s->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (gSaveScreenDelay == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            SaveMenu_Close();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Same as SaveScreen_Step; differs only in code: gSaveFile is re-read each time
// Те саме, що SaveScreen_Step; відрізняється лише кодом: gSaveFile щоразу читається заново
s32 SaveScreen_Step3(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    gMenuIdleFrames = 0;
    r = 0;
    if (k != 0) {
        r = 2;
        SaveMenu_Open();
        gSaveScreenDelay = 0x78;
        gSaveFile->card[7] = 0;
        gSaveFile->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (gSaveScreenDelay == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            SaveMenu_Close();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Like SaveScreen_Step3, but first zeroes MS->cardFlag0 and cardFlag1
// Як SaveScreen_Step3, але спершу обнуляє MS->cardFlag0 і cardFlag1
s32 SaveScreen_Step4(MenuScreen* p) {
    s32 r;
    s32 k = p->timer;

    gMenuIdleFrames = 0;
    r = 0;
    if (k != 0) {
        MenuState* g = MS;

        g->cardFlag0 = 0;
        g->cardFlag1 = 0;
        SaveMenu_Open();
        r = 2;
        gSaveScreenDelay = 0x78;
        gSaveFile->card[7] = 0;
        gSaveFile->state = 0x15;
        gSaveFile->prevState = gSaveFile->state;
        gSaveFile->slot = 0;
    } else if (gSaveScreenDelay == 0) {
        r = MemCard_MenuStep(p);
        if (r == 1) {
            SaveMenu_Close();
            gSaveFile->state = 0;
            gSaveFile->card[7] = 0;
        }
    }
    return r;
}

// Resets gMenuIdleFrames; if bit 1 is set in MS->flags — adds bit 4 and MS->skipFrames = 1, otherwise skipFrames = 0
// and the first byte of gGameState = 3
// Скидає gMenuIdleFrames; якщо у MS->flags стоїть біт 1 — додає біт 4 і MS->skipFrames = 1, інакше skipFrames = 0 і
// перший байт gGameState = 3
s32 Menu_ExitToGame(void) {
    MenuState* g;
    u16 fl;

    gMenuIdleFrames = 0;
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
void Menu_SelectNext(MenuScreen* m) {
    s32 i = m->sel + 1;

    if (m->sel == 0x7FFF) {
        m->sel = 0;
        i = 0;
    } else if (i >= m->count) {
        i = 0;
    }
    while (i != m->sel) {
        SceneElem* e = (SceneElem*)((u8*)m->items + i * 0x78);

        if ((e->type == 12 || e->type == 13) || e->type == 0x11) {
            u32 fl = e->cond;

            if ((fl & 0x40000000) && (gPadBufs[1] >> 4) != 8) {
                goto next;
            }
            if ((fl & 0x2000000) && gPadActuators[MS->player].status != 1) {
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
        if (i >= m->count) {
            i = 0;
        }
    }
    if (i == m->sel) {
        MenuSfx_Play(4);
    } else {
        MenuSfx_Play(0);
    }
    m->sel = i;
}

// The previous (wrapping around) available item of type 12, 13 or 0x11 of menu m (conditions as in
// MenuItem_FindFirstAvail) becomes current (m+4); value 0x7FFF is first reset to 0. Sound 0 if the item changed,
// otherwise 4
// Попередній (по колу) доступний пункт типу 12, 13 чи 0x11 меню m (умови як у MenuItem_FindFirstAvail) стає поточним
// (m+4); значення 0x7FFF спершу скидається в 0. Звук 0, якщо пункт змінився, інакше 4
void Menu_SelectPrev(MenuScreen* m) {
    s32 i;

    if (m->sel == 0x7FFF) {
        m->sel = 0;
    }
    i = m->sel - 1;
    if (i < 0) {
        i = m->count - 1;
    }
    while (i != m->sel) {
        SceneElem* e = (SceneElem*)((u8*)m->items + i * 0x78);

        if ((e->type == 12 || e->type == 13) || e->type == 0x11) {
            u32 fl = e->cond;

            if ((fl & 0x40000000) && (gPadBufs[1] >> 4) != 8) {
                goto next;
            }
            if ((fl & 0x2000000) && gPadActuators[MS->player].status != 1) {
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
            i = m->count - 1;
        }
    }
    if (i == m->sel) {
        MenuSfx_Play(4);
    } else {
        MenuSfx_Play(0);
    }
    m->sel = i;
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

extern s8 gSaveRaceDone;
extern s32 gCardMenuNext[]; // next state of the memory card menu: 3 actions (0 — select, 1, 2 — back) per state / наступний стан меню карти: 3 дії (0 — вибір, 1, 2 — назад) на кожен стан
s32 SaveSlot_Restore(s16 k);
s32 SaveMenu_LoadRecords(void);
void SaveMenu_KeepState(void);
void SaveSlot_Store(s32 k);
void MemCard_ResetSlotData(void);

// Memory card menu (state gSaveFile->state): buttons of players p[0xE]..p[0xE]+p[0xF] select an action (transitions by
// gCardMenuNext) or scroll slot unkE (0–9) in state 0xF; then, by state, polls the card, reads or writes the save.
// Returns
// 1 when the menu must close, 2 if a button is pressed, otherwise 0
// Notes on the form: in branch 0x2E act is reused for MS (one variable, as in the original), otherwise s2/s3 swap. The
// card state bytes c = gSaveFile + 0x220 are one variable for both 0x2E branches: otherwise it lives in one block and
// local-alloc merges it with the gSaveFile load (lw s0 instead of lw v0)
// Меню карти пам'яті (стан gSaveFile->state): кнопки гравців p[0xE]..p[0xE]+p[0xF] вибирають дію (переходи за
// gCardMenuNext) або перегортають слот unkE (0–9) у стані 0xF; далі за станом опитує карту, читає чи пише збереження.
// Повертає 1, коли меню треба закрити, 2 — якщо натиснуто кнопку, інакше 0
// Примітки до форми: у гілці 0x2E змінну act повторно використано для MS (одна змінна, як в оригіналі), інакше s2/s3
// міняються місцями. Байти стану карти c = gSaveFile + 0x220 — одна змінна на обидві гілки 0x2E: інакше вона живе в
// одному блоці й local-alloc зливає її з завантаженням gSaveFile (lw s0 замість lw v0)
s32 MemCard_MenuStep(MenuScreen* p) {
    s32 r = 0;
    s32 act = -1;
    s32 sel = r;
    s32 i;
    s8* c; // card state bytes gSaveFile->cardState / байти стану карти gSaveFile->cardState

    for (i = (s8)p->firstPlayer; i < (s8)p->firstPlayer + (s8)p->numPlayers && r == 0; i++) {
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
            if (p->id != 0x2C) {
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
            if (p->id != 0x2C) {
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
        s32 next = gCardMenuNext[m->state * 3 + act];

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
        if (p->id == 0x2D) {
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
        SaveMenu_KeepState();
    case 0:
    default:
        SaveMenu_PollCard();
        return r;
    case 8:
        gSaveRaceDone = 0;
        MS->cardFlag0 = 1;
        break;
    case 0xF:
        *(volatile s32*)&gSaveScreenFrames = 0; // the counter is incremented by the VSync handler / лічильник збільшує обробник VSync
        SaveMenu_PollCard();
        if (sel != 0) {
            s32 id = p->id;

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
                    r = SaveMenu_LoadRecords();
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
            s32 id = p->id;

            if (id == 0x2C) {
                if (gSaveFile->cardState[1] != 0) {
                    gSaveFile->state = 7;
                    r = SaveMenu_LoadRecords();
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

RODATA_PAD(); // in the original TU the jump table of SaveMenu_KeepState is aligned to 8 / у TU оригіналу таблиця переходів SaveMenu_KeepState вирівняна на 8

// Replaces the previous state with the current one, unless the previous one belongs to the listed cases
// Замінює попередній стан поточним, якщо попередній не належить до перелічених
void SaveMenu_KeepState(void) {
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

// Marks gSaveFile[0x221] = 1 and copies 0x630 bytes from gTrackRecords to gSaveFile + 0x224
// Позначає gSaveFile[0x221] = 1 і копіює 0x630 байтів із gTrackRecords у gSaveFile + 0x224
void MemCard_ResetSlotData(void) {
    u8* p = (u8*)gSaveFile;

    p[0x221] = 1;
    Mem_Copy8(p + 0x224, gTrackRecords, 0x630);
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
    gGameState->playerBike[0] = gPlayerRecs[0].bike;
    gMenuScreens[gSave.returnScreen]->sel = gSave.savedItem;
    MS->next = gSave.returnScreen;
    return 1;
}

// Takes the records from the save file and clears the results of the players
// Бере рекорди з файлу збережень і очищає результати гравців
s32 SaveMenu_LoadRecords(void) {
    s32 v;
    s32 i;
    u8* s = (u8*)gSaveFile;

    Mem_Copy8(gTrackRecords, s + 0x224, 0x630);
    v = 0x7FFFFFFF;
    for (i = 5; i >= 0; i--) {
        gPlayerRecs[i].time = v;
    }
    gSave1C = 1;
    return 2;
}

extern MenuItemFn P32 gMenuItemFns[];
extern MenuItemFn P32 gMenuItemFnsAlt[];
s32 Screen_DrawLayered(MenuScreen* p);
s32 Screen_DrawItems(MenuScreen* p);
s32 MenuScreen_Video(MenuScreen* m);
s32 MenuItem_StepStream(MenuScreen* m);
s32 MenuScreen_DrawFixedOfs(MenuScreen* p);
void MenuItem_ToggleMovie(u16* a, u8* b);
s32 MenuItem_PickStream(u16* m, SceneElem* e);
s32 MenuScreen_DrawSlide(MenuScreen* m);
s32 LoadScreen_Step(MenuScreen* m);
s32 MenuItem_StreamTick(u8* a, SceneElem* p);
s32 MenuItem_DrawDynImage(u16* m, SceneElem* e);
s32 MenuItem_DrawText(u16* m, SceneElem* e);
s32 MenuItem_DrawSlider(u16* m, SceneElem* e);
s32 MenuItem_DrawVolume(MenuScreen* m, SceneElem* e);
s32 MenuItem_DrawImage(u16* a, SceneElem* b);
s32 MenuItem_DrawLabel(u16* a, SceneElem* b);
void MenuItem_DrawRect(s32 a, u8* b);
void MenuItem_DrawFrame(s32 a, u8* b);
s32 MenuItem_DrawButton(u16* p, SceneElem* e);
s32 MenuItem_DrawSelector(u16* p, SceneElem* e);
s32 MenuItem_DrawStrAt(s32 a, SceneElem* p);
s32 MenuItem_DrawStrBox(s32 a, SceneElem* p);
void MenuItem_DrawSprite(u8* a, u8* b);

// Fills the menu handler tables: for 59 screens gMenuHiddenFns (default Screen_DrawLayered) and gMenuVisibleFns
// (default Screen_DrawItems) with special ones for screens 0–2, 6, 11, 12, 15, 16, 19, 20, 22, 25, 39, 51, 53–55, 57,
// 58; for 20 item types — gMenuItemFns (when m->unk2 == 0) and gMenuItemFnsAlt (otherwise; see MenuItems_Dispatch)
// Заповнює таблиці обробників меню: для 59 екранів gMenuHiddenFns (типово Screen_DrawLayered) і gMenuVisibleFns (типово
// Screen_DrawItems) з особливими для екранів 0–2, 6, 11, 12, 15, 16, 19, 20, 22, 25, 39, 51, 53–55, 57, 58; для 20
// типів пунктів — gMenuItemFns (коли m->unk2 == 0) і gMenuItemFnsAlt (інакше; див. MenuItems_Dispatch)
void Menu_InitHandlers(void) {
    s32 i;

    for (i = 0; i < 59; i++) {
        gMenuHiddenFns[i] = Screen_DrawLayered;
        gMenuVisibleFns[i] = Screen_DrawItems;
    }
    gMenuHiddenFns[6] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[6] = MenuItem_StepStream;
    gMenuHiddenFns[0] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[0] = MenuItem_StepStream;
    gMenuHiddenFns[1] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[1] = MenuItem_StepStream;
    gMenuHiddenFns[2] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[2] = MenuItem_StepStream;
    gMenuHiddenFns[12] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[12] = MenuItem_StepStream;
    gMenuHiddenFns[16] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[16] = MenuItem_StepStream;
    gMenuHiddenFns[20] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[20] = MenuItem_StepStream;
    gMenuHiddenFns[22] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[22] = MenuItem_StepStream;
    gMenuHiddenFns[11] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[11] = MenuItem_StepStream;
    gMenuHiddenFns[15] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[15] = MenuItem_StepStream;
    gMenuHiddenFns[19] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[19] = MenuItem_StepStream;
    gMenuHiddenFns[58] = (MenuScreenFn)MenuScreen_Video;
    gMenuVisibleFns[58] = MenuItem_StepStream;
    gMenuHiddenFns[57] = LoadScreen_Step;
    gMenuVisibleFns[57] = LoadScreen_Step;
    gMenuHiddenFns[51] = (MenuScreenFn)MenuScreen_DrawSlide;
    gMenuVisibleFns[51] = MenuScreen_DrawFixedOfs;
    gMenuHiddenFns[25] = (MenuScreenFn)MenuScreen_DrawSlide;
    gMenuVisibleFns[25] = MenuScreen_DrawFixedOfs;
    gMenuHiddenFns[39] = (MenuScreenFn)MenuScreen_DrawSlide;
    gMenuVisibleFns[39] = MenuScreen_DrawFixedOfs;
    gMenuHiddenFns[53] = (MenuScreenFn)MenuScreen_DrawSlide;
    gMenuVisibleFns[53] = MenuScreen_DrawFixedOfs;
    gMenuHiddenFns[54] = (MenuScreenFn)MenuScreen_DrawSlide;
    gMenuVisibleFns[54] = MenuScreen_DrawFixedOfs;
    gMenuHiddenFns[55] = (MenuScreenFn)MenuScreen_DrawSlide;
    gMenuVisibleFns[55] = MenuScreen_DrawFixedOfs;
    for (i = 0; i < 20; i++) {
        gMenuItemFnsAlt[i] = NULL;
        gMenuItemFns[i] = NULL;
    }
    gMenuItemFnsAlt[1] = (MenuItemFn)MenuItem_ToggleMovie;
    gMenuItemFns[1] = (MenuItemFn)MenuItem_StreamTick;
    gMenuItemFnsAlt[2] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFns[2] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFnsAlt[3] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFns[3] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFnsAlt[5] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFns[5] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFnsAlt[4] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFns[4] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFnsAlt[6] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFns[6] = (MenuItemFn)MenuItem_PickStream;
    gMenuItemFnsAlt[7] = (MenuItemFn)MenuItem_DrawImage;
    gMenuItemFns[7] = (MenuItemFn)MenuItem_DrawImage;
    gMenuItemFnsAlt[8] = (MenuItemFn)MenuItem_DrawDynImage;
    gMenuItemFns[8] = (MenuItemFn)MenuItem_DrawDynImage;
    gMenuItemFnsAlt[9] = (MenuItemFn)MenuItem_DrawLabel;
    gMenuItemFns[9] = (MenuItemFn)MenuItem_DrawLabel;
    gMenuItemFnsAlt[10] = (MenuItemFn)MenuItem_DrawRect;
    gMenuItemFns[10] = (MenuItemFn)MenuItem_DrawRect;
    gMenuItemFnsAlt[11] = (MenuItemFn)MenuItem_DrawFrame;
    gMenuItemFns[11] = (MenuItemFn)MenuItem_DrawFrame;
    gMenuItemFnsAlt[12] = (MenuItemFn)MenuItem_DrawButton;
    gMenuItemFns[12] = (MenuItemFn)MenuItem_DrawButton;
    gMenuItemFnsAlt[13] = (MenuItemFn)MenuItem_DrawSelector;
    gMenuItemFns[13] = (MenuItemFn)MenuItem_DrawSelector;
    gMenuItemFnsAlt[14] = (MenuItemFn)MenuItem_DrawStrAt;
    gMenuItemFns[14] = (MenuItemFn)MenuItem_DrawStrAt;
    gMenuItemFnsAlt[15] = (MenuItemFn)MenuItem_DrawStrBox;
    gMenuItemFns[15] = (MenuItemFn)MenuItem_DrawStrBox;
    gMenuItemFnsAlt[16] = (MenuItemFn)MenuItem_DrawText;
    gMenuItemFns[16] = (MenuItemFn)MenuItem_DrawText;
    gMenuItemFnsAlt[17] = (MenuItemFn)MenuItem_DrawSlider;
    gMenuItemFns[17] = (MenuItemFn)MenuItem_DrawSlider;
    gMenuItemFnsAlt[18] = (MenuItemFn)MenuItem_DrawVolume;
    gMenuItemFns[18] = (MenuItemFn)MenuItem_DrawVolume;
    gMenuItemFnsAlt[19] = MenuItem_DrawSprite;
    gMenuItemFns[19] = MenuItem_DrawSprite;
}

// For each available item of menu m (conditions as in MenuItem_FindPrev; with bit 31 — only when gMenuState +0 and +8
// are equal) calls the handler for the item type from table gMenuItemFns (m->unk2 == 0) or gMenuItemFnsAlt, passing m
// and the item
// Для кожного доступного пункту меню m (умови як у MenuItem_FindPrev; з бітом 31 — лише коли gMenuState +0 і +8 рівні)
// викликає обробник за типом пункту з таблиці gMenuItemFns (m->unk2 == 0) чи gMenuItemFnsAlt, передаючи m і пункт
void MenuItems_Dispatch(MenuScreen* m) {
    void (* P32* tbl)(u8*, u8*);
    s32 i;

    if (m->timer == 0) {
        tbl = gMenuItemFns;
    } else {
        tbl = gMenuItemFnsAlt;
    }
    if (m->items != NULL) {
        for (i = 0; i < m->count; i++) {
            SceneElem* e = (SceneElem*)((u8*)m->items + i * 0x78);
            void (*fn)(u8*, u8*) = tbl[e->type];

            if (fn != NULL) {
                s32 fl = e->shown;

                if (!(((fl & 0x3F00) >> 8) & (u32)(1 << gSave.rank))) {
                    continue;
                }
                if ((fl & 0x2000000) && gPadActuators[MS->player].status != 1) {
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

// Draws the items on the first or the second layer, depending on the screen's state
// Малює пункти на першому чи другому шарі залежно від стану екрана
s32 Screen_DrawLayered(MenuScreen* p) {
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

// Draws the items on the first layer
// Малює пункти на першому шарі
s32 Screen_DrawItems(MenuScreen* p) {
    MS->otLayer = p->otLayer[0];
    MenuItems_Dispatch(p);
    return 1;
}

void SetDrawOffset(u32* p, u16* ofs);

// Adds primitive p to ordering table ot (like addPrim from libgpu)
// Додає примітив p у таблицю впорядкування ot (як addPrim з libgpu)
#define ADD_PRIM(ot, p) (((PTag*)(p))->addr = ((PTag*)(ot))->addr, ((PTag*)(ot))->addr = (u32)(p))

// Draws item p with a draw offset (0xE6, 0x6F): into layers p->otLayer[0] of both tables gMenuOt/gMenuOtPrev puts the
// offset of the current buffer, calls Screen_DrawItems, and into the layers 8 further — the offset increased by
// MS->scrollX/scrollY
// Малює пункт p зі зсувом малювання (0xE6, 0x6F): у шари p->otLayer[0] обох таблиць gMenuOt/gMenuOtPrev ставить зсув
// поточного буфера, викликає Screen_DrawItems, а в шари на 8 далі — зсув, збільшений на MS->scrollX/scrollY
s32 MenuScreen_DrawFixedOfs(MenuScreen* p) {
    u32* ot;
    u32* ot2;
    u32* prim;
    u16 ofs[2];
    s32 r;
    MenuState* g = MS;

    g->scrollX = 0xE6;
    g->scrollY = 0x6F;
    ot = (u32*)(gMenuOt + (s8)p->otLayer[0] * 4);
    ot2 = (u32*)(gMenuOtPrev + (s8)p->otLayer[0] * 4);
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
    r = Screen_DrawItems(p);
    ofs[0] += g->scrollX;
    ofs[1] += g->scrollY;
    ot = (u32*)(gMenuOt + ((s8)p->otLayer[0] * 4 + 0x20));
    ot2 = (u32*)(gMenuOtPrev + ((s8)p->otLayer[0] * 4 + 0x20));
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
s32 MenuScreen_DrawSlide(MenuScreen* m) {
    s32 r = 1;
    u32* ot;
    u32* prim;
    u16 ofs[2];

    if (m->flags & 2) {
        if (m->timer == 0x7FFF) {
            m->timer = r;
        } else {
            (*(u16*)&m->timer)++;
        }
    } else if (m->timer == 0x7FFE) {
        m->timer = 0xF;
    } else {
        (*(u16*)&m->timer)--;
    }
    {
        MenuState* g = MS;

        g->scrollX = m->timer * -282 / 16 + 0x200;
        g->scrollY = 0x6F;
        if (m->flags & 2) {
            g->otLayer = m->otLayer[0];
        } else {
            g->otLayer = m->otLayer[1];
        }
    }
    ot = (u32*)(gMenuOt + MS->otLayer * 4);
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
    if ((m->flags & 2) || *(s16*)((u8*)m + 2) != 0) {
        MenuItems_Dispatch(m);
    }
    {
        MenuState* g = MS;

        ofs[0] += g->scrollX;
        ofs[1] += g->scrollY;
        ot = (u32*)(gMenuOt + (g->otLayer * 4 + 0x20));
    }
    SetDrawOffset(prim, ofs);
    ADD_PRIM(ot, prim);
    if (m->timer >= 0x10) {
        m->timer = 0;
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
extern char gFmtDataPath[];
extern char* P32 gMovieNames[];

// Movie screen: starts the movie when the screen opens, plays its next frame, and on closing returns the menu's display
// mode
// Екран із відео: запускає відео, коли екран відкрито, грає наступний кадр, а після закриття повертає режим екрана меню
s32 MenuScreen_Video(MenuScreen* m) {
    SceneElem* e = m->items;
    ElemVideo* s;
    MenuState* g;
    s32 fd;
    char path[0x80];

    if (e == NULL) {
        return 0;
    }
    s = ELEM_BODY(ElemVideo, e);
    if (m->flags & 2) {
        if (m->timer == 0x7FFF) {
            if (Cd_WaitIdle(0) != 0) {
                return 0;
            }
            g = &gMenuState;
            if (g->flags & 1) {
                return 0;
            }
            sprintf(path, gFmtDataPath, (char*)gMovieNames[s->movie]);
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
                *(s32*)((u8*)s + 0x10) = 0;
                g->strmAudio = s->audio;
                // strmFd is re-read from memory (volatile), although it was just written from fd — as in the original
                // strmFd перечитується з пам'яті (volatile), хоча щойно записаний із fd — як в оригіналі
                if (Strm_Start(*(volatile s32*)&g->strmFd, s->start, g->strmAudio, s->x, s->y, 0x800, 0x40, 0x400,
                               s->unkA) == 0) {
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
                    s->unk10++;
                    g->flags |= 1;
                }
            }
            MS->skipFrames = 2;
            m->timer = 3;
        } else {
            m->timer -= 1;
            MenuItem_StepStream(m);
            return 0;
        }
    } else {
        s = (ElemVideo*)MS;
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
    ElemVideo* s;

    if (!(g->flags & 1)) {
        return 1;
    }
    if (((u8*)m->items) == NULL) {
        return 1;
    }
    s = (ElemVideo*)(((u8*)m->items) + 0x10);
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
    if (Strm_ParseBlocks(s->x, s->y, g->strmAudio, s->start, s->unk10) == 0) {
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
    s->unk10++;
    return r;
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", gFmtDataPath);

extern char gPathLoadScreens[];

// Frame table entry of the splash screen file: size and offset in the file
// Запис таблиці кадрів файлу заставки: розмір і зсув у файлі
typedef struct {
    s32 size;
    s32 ofs;
} TcmFrame;

// Loading splash screen handler (when MS->skipFrames == 0): reads an MDEC frame from ssload.tcm (mode 0x10; number —
// gSave.course, from 0x26 minus 0x13) or fsload.tcm (gSave.demoCourse after a game, otherwise .course) using the file's
// frame table (up to 100 entries), clears the screen and shows the frame via queue gTexUploads (kind 3). 0 — read error
// Обробник екрана заставки завантаження (за MS->skipFrames == 0): читає кадр MDEC із ssload.tcm (режим 0x10; номер —
// gSave.course, від 0x26 мінус 0x13) або fsload.tcm (gSave.demoCourse після гри, інакше .course) за таблицею кадрів
// файлу (до 100 записів), очищає екран і показує кадр через чергу gTexUploads (вид 3). 0 — помилка читання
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
    MenuRes_UnloadAll();
    t = &gSave;
    if (gSave.mode & 0x10) {
        sprintf(path, fmt, gPathLoadScreens, ssName);
        k = t->course;
        if (k < 0x26) {
            frame = k;
        } else {
            frame = k - 0x13;
        }
    } else {
        sprintf(path, fmt, gPathLoadScreens, fsName);
        if (gDemoMode != 0) {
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
        if (gNumTexUploads < 6) {
            gTexUploads[gNumTexUploads].id = (s32)buf;
            gTexUploads[gNumTexUploads].kind = 3;
            gTexUploads[gNumTexUploads].active = 1;
            gTexUploads[gNumTexUploads].frame = 0;
            gTexUploads[gNumTexUploads].x = 0;
            gTexUploads[gNumTexUploads].y = 0;
            gNumTexUploads++;
        }
        if (gNumTexUploads != 0) {
            Movie_DecodeQueue(gTexUploads, gNumTexUploads);
        }
        gNumTexUploads = 0;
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

// Opens the item's movie if bit 2 of the screen is set, otherwise stops it
// Відкриває відео пункту, якщо в екрана стоїть біт 2, інакше зупиняє його
void MenuItem_ToggleMovie(u16* a, u8* b) {
    ElemVideo* q = ELEM_BODY(ElemVideo, b);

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
// gMenuItemFns)
// Крок відтворення потоку меню (запис p + 0x10): з прапорцем 4 — зупинка ролика, без 1 — відкриття потоку або позначка
// 2; інакше розбір блоків (Strm_ParseBlocks), за невдачі знімає 1 і ставить 2. r — результат у всіх гілках (збіг
// 2026-10-30)
// Тіло — вбудована копія MenuStream_Step(p + 0x10); a не використано — підпис обробника пункту меню (слот 1
// gMenuItemFns)
s32 MenuItem_StreamTick(u8* a, SceneElem* p) {
    MenuState* m = &gMenuState;
    s32 r = 1;
    ElemVideo* e = ELEM_BODY(ElemVideo, p);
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
    if (Strm_ParseBlocks(e->x, e->y, m->strmAudio, e->start, e->unk10) == 0) {
        r = 0;
        m->flags = (m->flags & ~1) | 2;
    }
    e->unk10 += 1;
    return r;
}

s32 MenuItem_HintKind(SceneElem* p);
s32 MenuItem_PlayStream(u16* m, ElemVideo* p);

// Selects the stream identifier for element e from descriptor m and passes it to MenuItem_PlayStream (with no selection
// returns 1).
// Type 2 — own entry e+0x10; 3 — 0x14 or 0xB by MenuItem_HintKind; 4 and 6 — the MenuItem_FindResType4 entry with the
// coordinates of e; 5 (and 6 without an entry, when MenuItem_HintKind is not 4–7) — 0x13 or a number by game mode gSave
// Вибирає ідентифікатор потоку для елемента e за описом m і передає його MenuItem_PlayStream (без вибору — повертає 1).
// Тип 2 — власний запис e+0x10; 3 — 0x14 або 0xB за MenuItem_HintKind; 4 і 6 — запис MenuItem_FindResType4 з
// координатами e; 5 (і 6 без запису, коли MenuItem_HintKind не 4–7) — 0x13 або номер за режимом гри gSave
s32 MenuItem_PickStream(u16* m, SceneElem* e) {
    ElemVideo* s = ELEM_BODY(ElemVideo, e);
    s32 k;
    s32 r = 1;
    ElemVideo* p = NULL;

    switch (e->type) {
    case 2:
        RODATA_PAD(); // in the original TU the second jump table is aligned to 8 / у TU оригіналу друга таблиця переходів вирівняна на 8
        p = s;
        break;
    case 3:
        p = s;
        if (MenuItem_HintKind((SceneElem*)(*(u8* P32*)((u8*)m + 0x10) + *(s16*)((u8*)m + 4) * 0x78)) == 3) {
            p->movie = 0x14;
        } else {
            p->movie = 0xB;
        }
        break;
    case 4:
        p = (ElemVideo*)MenuItem_FindResType4();
        if (p == NULL) {
            break;
        }
        goto copy;
    case 6:
        p = (ElemVideo*)MenuItem_FindResType4();
        if (p != NULL) {
        copy:
            p->x = (u16)s->x;
            p->y = (u16)s->y;
            break;
        }
        k = MenuItem_HintKind((SceneElem*)(*(u8* P32*)((u8*)m + 0x10) + *(s16*)((u8*)m + 4) * 0x78));
        if (k == 6 || k == 4 || k == 5 || k == 7) {
            break;
        }
    case 5:
        p = s;
        if (MenuItem_HintKind((SceneElem*)(*(u8* P32*)((u8*)m + 0x10) + *(s16*)((u8*)m + 4) * 0x78)) == 2) {
            p->movie = 0x13;
            break;
        }
        switch (gSave.mode) {
        case 32:
            p->movie = 0xC;
            break;
        case 4:
            p->movie = 0xE;
            break;
        case 16:
            p->movie = 0xF;
            break;
        case 1:
        case 17:
            p->movie = 0xD;
            break;
        case 8:
        case 24:
            p->movie = 0x11;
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

// Handles element p by descriptor m: without bit 1 in m[0] or when gMenuIdleFrames < 0x97 returns the result of
// MenuMovie_Stop, otherwise calls MenuStream_Step (bit 0 in the menu flags) or Stream_Open, if m[3] matches the menu
// screen, and returns 1 (also 1 if p == NULL)
// Обробка елемента p за описом m: без біта 1 у m[0] чи коли gMenuIdleFrames < 0x97 повертає результат MenuMovie_Stop,
// інакше викликає MenuStream_Step (біт 0 у прапорцях меню) або Stream_Open, якщо m[3] збігається з екраном меню, і
// повертає 1 (так само 1, якщо p == NULL)
s32 MenuItem_PlayStream(u16* m, ElemVideo* p) {
    s32 r = 1;

    if (p != NULL) {
        if ((m[0] & 2) && gMenuIdleFrames >= 0x97) {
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
s32 MenuItem_DrawLabel(u16* a, SceneElem* b) {
    ImgDesc* s;
    FontSlot* tbl;
    s32* fs;
    u8* t;

    if ((b->flags & 0x20) && !(*a & 2)) {
        return 1;
    }
    s = ELEM_BODY(ImgDesc, b);
    tbl = gFonts;
    fs = gMenuFontSlots;
    t = (u8*)b + 0x1C;
    if (tbl[fs[2]].used != 0) {
        Font_DrawStrId(fs[2], *(u16*)(t), (Rect16*)(t + 4), MENU_OT(4), *(s32*)(t + 0xC), *(u16*)(t + 2));
    }
    return Img_DrawToOt(a, s, gMenuOt + (MS->otLayer * 4 + 0x14));
}

// Draws the picture of item b; with flag 0x20, only on the active screen
// Малює картинку пункту b; з прапорцем 0x20 — лише на активному екрані
s32 MenuItem_DrawImage(u16* a, SceneElem* b) {
    if ((b->flags & 0x20) && !(*a & 2)) {
        return 1;
    }
    return Img_DrawToOt(a, ELEM_BODY(ImgDesc, b), gMenuOt + (MS->otLayer * 4 + 0x1C));
}

extern s32 gDynImageNo;
s32 MenuItem_DrawPadImage(u16* p, s32 b, u16* pos);

// Animated menu sprite: image id from table gMenuTexIds / gMenuTex, frames of width w and height h go along the
// texture rows (`frames` of them; the frame changes every delay + 1 screen frames)
// Анімований спрайт меню: картинка id з таблиці gMenuTexIds / gMenuTex, кадри шириною w і висотою h ідуть по рядках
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
// Menu_SelectForItem); 0x31 — «GLYT» or an image by game mode (for 32 — by gSave.rank); 0x32 — MenuItem_DrawPadImage;
// 0x33 — «GLNC»/«GLRR»; 0x34, 0x35 — identifier from MS->line / gDynImageNo (0x12C — none). Passes the descriptor
// {identifier, color 0x808080, position} to Img_DrawToOt and returns its result
// Кнопка-картинка пункту e (тип s+4 = 0x30–0x35): з бітом 0x20 у +0xA і без біта 1 у m[0] — 1. 0x30 — запис
// MenuItem_FindRes з координатами e (стан меню 0x94, 0xA8, 0x17 зберігається навколо Menu_SelectForItem); 0x31 — «GLYT»
// або картинка за режимом гри (для 32 — за gSave.rank); 0x32 — MenuItem_DrawPadImage; 0x33 — «GLNC»/«GLRR»; 0x34, 0x35
// — ідентифікатор із MS->line / gDynImageNo (0x12C — немає). Опис {ідентифікатор, колір 0x808080, позиція} передає
// Img_DrawToOt і повертає її результат
s32 MenuItem_DrawDynImage(u16* m, SceneElem* e) {
    ImgDesc desc;
    s32 r = 1;
    ImgDesc* d = NULL;
    u8* s;
    s32 k;

    if ((e->flags & 0x20) && !(m[0] & 2)) {
        return r;
    }
    s = (u8*)e + 0x10;
    switch (*(u16*)(s + 4)) {
    case 0x34:
        k = MS->line;
        if (k == 0x12C) {
            break;
        }
        d = &desc;
        d->x = *(u16*)(s);
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        d->id = k;
        break;
    case 0x35:
        k = gDynImageNo;
        if (k == 0x12C) {
            break;
        }
        d = &desc;
        d->x = *(u16*)(s);
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        d->id = k;
        break;
    case 0x30: {
        MenuState* g = MS;
        MenuDesc* a = g->menus[0];
        MenuItem* b = g->menuItem;
        u8 c = g->itemCount;

        Menu_SelectForItem(m, (SceneElem*)ITEM(m));
        d = (ImgDesc*)MenuItem_FindRes(*(u16*)(s + 4));
        if (d != NULL) {
            d->x = *(u16*)(s);
            d->y = *(u16*)(s + 2);
        }
        g->menus[0] = a;
        g->menuItem = b;
        g->itemCount = c;
        break;
    }
    case 0x33:
        d = &desc;
        if (MenuItem_HintKind((SceneElem*)ITEM(m)) == 3) {
            d->id = 0x474C4E43;
        } else {
            d->id = 0x474C5252;
        }
        d->x = *(u16*)(s);
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        break;
    case 0x32:
        r = MenuItem_DrawPadImage(m, (s32)e, (u16*)s);
        break;
    case 0x31:
        if ((*(u16*)(s + 6) & 0x1000) && !(SCR_CUR(m).flags & 0x100)) {
            return r;
        }
        d = &desc;
        d->x = *(u16*)(s);
        d->y = *(u16*)(s + 2);
        d->col = 0x808080;
        if (MenuItem_HintKind((SceneElem*)ITEM(m)) == 2) {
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
        r = Img_DrawToOt(m, d, gMenuOt + (MS->otLayer * 4 + 0x18));
    }
    return r;
}

#undef ITEM

s32 Prim_AddFrameF4(s32 a, u8* b, u32* ot);

// Frame around rectangle b + 0x10 in ordering table layer MS->otLayer
// Рамка навколо прямокутника b + 0x10 у шар таблиці впорядкування MS->otLayer
void MenuItem_DrawFrame(s32 a, u8* b) {
    Prim_AddFrameF4(a, b + 0x10, MENU_OT(0x14));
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
    Prim_AddRectF4(b + 0x10, MENU_OT(0x14));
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

s32 MenuItem_DrawButton(u16* p, SceneElem* e);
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
s32 MenuItem_DrawSelector(u16* p, SceneElem* e) {
    s32 r;
    u32* ot;
    u8* q;

    if ((e->flags & 0x20) && !(*p & 2)) {
        return 1;
    }
    r = MenuItem_DrawButton(p, e);
    if (r != 0) {
        MenuState* g = &gMenuState;

        ot = (u32*)(gMenuOt + (g->otLayer * 4 + 0xC));
        if (*(u8* P32*)((u8*)p + 0x10) + (s16)p[2] * 0x78 == e && (s8)g->itemCount >= 2) {
            if (g->inputEvents == 0x40) {
                r = MenuSprite_Draw((AnimSpr*)((u8*)e + 0x34), ot, 1);
                r &= MenuSprite_Draw((AnimSpr*)((u8*)e + 0x4C), ot, 0);
            } else if (g->inputEvents == 0x80) {
                r = MenuSprite_Draw((AnimSpr*)((u8*)e + 0x34), ot, 0);
                if (r != 0) {
                    r = MenuSprite_Draw((AnimSpr*)((u8*)e + 0x4C), ot, 1);
                }
            } else {
                q = g->prevItem;
                if (q != (u8*)e) {
                    r = MenuSprite_Draw((AnimSpr*)((u8*)e + 0x34), ot, 3);
                    r &= MenuSprite_Draw((AnimSpr*)((u8*)e + 0x4C), ot, 3);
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

extern BarRange gVolumeBars[3];
extern s32 gVolumeBarTargets[][3];
extern s8 gPlayer2Bike;

// Three volume bars of item e (selection 4 — first player gPlayer1Bike, 5 — second): a frame and two fills per bar,
// values MS->bars smoothly approach gVolumeBarTargets[sel]. Returns 1.
// Bars go through MS->bars[i] (re-reading gMenuState in the loop), not through variable g: with g loop.c hoists
// constants 0x3000000/0x62000000 out of the loop. Divisor d is a separate block variable; txt is declared before sel
// (order of stack slots); the first comparison is `tgt > bars` (otherwise a v1/a0 swap)
// Три шкали гучності пункту e (вибір 4 — перший гравець gPlayer1Bike, 5 — другий): рамка й дві заливки на шкалу,
// значення MS->bars плавно наближаються до gVolumeBarTargets[sel]. Повертає 1.
// Смуги — через MS->bars[i] (повторне читання gMenuState у циклі), а не через змінну g: з g loop.c виносить сталі
// 0x3000000/0x62000000 з циклу. Дільник d — окрема змінна блоку; txt оголошено перед sel (порядок слотів на стеку);
// перше порівняння — `tgt > bars` (інакше обмін v1/a0)
s32 MenuItem_DrawVolume(MenuScreen* m, SceneElem* e) {
    u8* b = (u8*)e + 0x10;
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

    k = MenuItem_HintKind((SceneElem*)&m->items[m->sel]);
    if (k == 4) {
        sel = gPlayer1Bike;
    } else if (k == 5) {
        sel = gPlayer2Bike;
    } else {
        return 1;
    }
    if (gFonts[gMenuFontSlots[0]].used == 0) {
        return 1;
    }
    g = &gMenuState;
    gFonts[gMenuFontSlots[0]].clut = 0;
    y = *(s16*)(b);
    txt = (u32*)(gMenuOt + (g->otLayer * 4 + 4));
    ot = (u32*)(gMenuOt + (g->otLayer * 4 + 0x14));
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
        Font_DrawStrIdAt(gMenuFontSlots[0], gVolumeBars[i].x, *(s16*)(b + 2), y, txt, *(s32*)(b + 8));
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
        if (gVolumeBarTargets[sel][i] > MS->bars[i]) {
            if (MS->bars[i] < gVolumeBars[i].lo) {
                MS->bars[i] = gVolumeBars[i].lo;
            }
            MS->bars[i]++;
        } else if (gVolumeBarTargets[sel][i] < MS->bars[i]) {
            if (gVolumeBars[i].hi < MS->bars[i]) {
                MS->bars[i] = gVolumeBars[i].hi;
            }
            MS->bars[i]--;
        }
        {
            s32 d = gVolumeBars[i].hi - gVolumeBars[i].lo;
            w = MS->bars[i] - gVolumeBars[i].lo;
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
s32 MenuItem_DrawSlider(u16* m, SceneElem* e) {
    SliderView* s = (SliderView*)((u8*)e + 0x10);
    s32 r = 1;
    u32* ot;
    s32* v;
    u16 w;
    u32* q;
    u32* b;

    if (s->flags & r) {
        r = MenuItem_DrawSelector(m, e);
    }
    ot = MENU_OT(0x14);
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
s32 MenuItem_DrawButton(u16* p, SceneElem* e) {
    ElemButton* s = ELEM_BODY(ElemButton, e);
    s32 f;

    if ((e->flags & 0x20) && !(*p & 2)) {
        return 1;
    }
    if (*(u8* P32*)((u8*)p + 0x10) + (s16)p[2] * 0x78 == e) {
        f = s->selColor;
        s->img.id = (s32)s->img.id ? 0x484E5442 : 0;
    } else if ((e->type != 12 && e->type != 13 && e->type != 0x11) ||
               ((e->cond & 0x40000000) && (gPadBufs[1] >> 4) != 8) ||
               ((e->cond & 0x2000000) && gPadActuators[MS->player].status != 1) ||
               ((e->cond & 0x10000000) && gSave.unk1B == 0) || ((e->cond & 0x8000000) && gSave.mode != 4) ||
               ((e->cond & 0x4000000) && gSave.mode == 4)) {
        f = s->offColor;
        s->img.id = (s32)s->img.id ? 0x4E4E5442 : 0;
    } else {
        f = s->color;
        s->img.id = (s32)s->img.id ? 0x4E4E5442 : 0;
    }
    if (gFonts[gMenuFontSlots[0]].used != 0) {
        u32* ot = MENU_OT(8);

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrIdAt(gMenuFontSlots[0], s->strId, s->x, s->y, ot, f);
    }
    return Img_DrawToOt(p, &s->img, gMenuOt + (MS->otLayer * 4 + 0x10));
}

// Draws a string at a point in menu font 2
// Малює рядок у точці шрифтом меню 2
s32 MenuItem_DrawStrAt(s32 a, SceneElem* p) {
    FontSlot* tbl = gFonts;
    s32* fs;
    FontSlot* e;
    u8* s;

    fs = gMenuFontSlots;
    e = &tbl[fs[2]];
    s = (u8*)p + 0x10;
    if (e->used != 0) {
        e->clut = 0;
        Font_DrawStrIdAt(fs[2], p->bodyX, *(s16*)(s + 4), *(s16*)(s + 6), MENU_OT(4), *(s32*)(s + 8));
    }
    return 1;
}

// Draws a string in a rectangle in menu font 2
// Малює рядок у прямокутнику шрифтом меню 2
s32 MenuItem_DrawStrBox(s32 a, SceneElem* p) {
    FontSlot* tbl = gFonts;
    s32* fs;
    FontSlot* e;
    ElemText* s;

    fs = gMenuFontSlots;
    e = &tbl[fs[2]];
    s = ELEM_BODY(ElemText, p);
    if (e->used != 0) {
        e->clut = 0;
        Font_DrawStrId(fs[2], s->x, (Rect16*)((u8*)s + 4), MENU_OT(4), s->color, s->y);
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

s32 MenuItem_DrawRank(u8* m, SceneElem* p);
s32 MenuItem_DrawRankWide(u8* m, SceneElem* p);
s32 MenuItem_DrawQualify(u8* m, SceneElem* p);
s32 MenuItem_DrawCourse(u8* m, SceneElem* p);
s32 MenuItem_DrawBike(u8* m, SceneElem* p, s32 c);
s32 MenuItem_DrawMonkey(u8* m, SceneElem* p, s32 c);
s32 Controls_Draw(u16* a, SceneElem* b);
s32 MenuItem_DrawPlayerName(u8* p, SceneElem* q);
s32 MenuItem_DrawPlayers(u8* m, SceneElem* p);
s32 MenuItem_DrawFugitive(u8* m, SceneElem* p);
s32 MenuItem_DrawTime(u8* m, SceneElem* p);
s32 MenuItem_DrawQuota(u8* m, SceneElem* p);
s32 MenuItem_DrawGang(u8* m, SceneElem* p);
s32 MenuItem_DrawAlias(u8* m, SceneElem* p);
s32 Results_DrawBonus(u8* m, SceneElem* p);
s32 Results_DrawCombatStats(u8* m, SceneElem* p);
s32 Career_DrawRank(u8* m, SceneElem* p);
s32 Profile_Draw(u16* a, SceneElem* b);
s32 MenuItem_DrawNothing(s32 a, SceneElem* b);
s32 Jukebox_Draw(u16* m, SceneElem* e);
s32 MemCard_DrawMessage(u8* a, u8* b, u32 k);
s32 SaveSlot_Draw(ElemText* p, s32 type, u16* m);
s32 Credits_Draw(u16* m, CreditsItem* p);
s32 Records_Draw(u8* m, SceneElem* p);
s32 NameEntry_DrawKeys(u8* m, SceneElem* e);
s32 MenuItem_DrawTextBox(s32 a, SceneElem* b);

// Text item e: with bit 0x20 in +0xA and without bit 1 in m[0] — 1; likewise if fonts 2 and 1 are not loaded.
// With bit 0x2000 in +0xA kind s+8 (1–56) selects a line handler (rank, players, time etc.; 26 — string MS->msg),
// otherwise prints string Menu_LabelForId(s+8) with font gMenuFontSlots[0]. Always returns 1
// Текстовий пункт e: з бітом 0x20 у +0xA і без біта 1 у m[0] — 1; так само, якщо шрифти 2 і 1 не завантажено. З
// бітом 0x2000 у +0xA вид s+8 (1–56) вибирає обробник рядка (звання, гравці, час тощо; 26 — рядок MS->msg), інакше
// виводить рядок Menu_LabelForId(s+8) шрифтом gMenuFontSlots[0]. Завжди повертає 1
s32 MenuItem_DrawText(u16* m, SceneElem* e) {
    ElemText* s;

    if ((e->flags & 0x20) && !(m[0] & 2)) {
        return 1;
    }
    if (gFonts[gMenuFontSlots[2]].used == 0) {
        return 1;
    }
    if (gFonts[gMenuFontSlots[1]].used == 0) {
        return 1;
    }
    s = ELEM_BODY(ElemText, e);
    if (e->flags & 0x2000) {
        switch (s->labelId) {
        case 45:
            MemCard_DrawMessage(m, (u8*)s, gSaveFile->state);
            return 1;
        case 46:
            SaveSlot_Draw(s, gSaveFile->state, m);
            return 1;
        case 47:
            Credits_Draw(m, ELEM_BODY(CreditsItem, e));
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
            MenuItem_DrawBike((u8*)m, e, s->labelId);
            return 1;
        case 8:
        case 9:
            MenuItem_DrawMonkey((u8*)m, e, s->labelId);
            return 1;
        case 15:
            MenuItem_DrawPlayerName((u8*)m, e);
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
                Font_DrawStrId(gMenuFontSlots[0], g->msg, (Rect16*)s, (u32*)(gMenuOt + (g->otLayer * 4 + 4)), s->color,
                               s->align);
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
            MenuItem_DrawNothing((s32)m, e);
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
            MenuItem_DrawTextBox((s32)m, e);
            return 1;
        case 40:
            Jukebox_Draw((u8*)m, e);
            return 1;
        }
    } else {
        s16* t = Menu_LabelForId(s->labelId);

        if (t != NULL) {
            gFonts[gMenuFontSlots[0]].clut = 0;
            Font_DrawStrId(gMenuFontSlots[0], t[0], (Rect16*)s, MENU_OT(4), *(s32*)(t + 2), ((s8*)t)[2]);
        }
    }
    return 1;
}

// Stops the menu movie, if it plays
// Зупиняє відео меню, якщо воно грає
s32 MenuMovie_Stop(ElemVideo* q) {
    MenuState* p = MS;

    if (p->flags & 1) {
        Strm_StopPlayback(p->strmAudio);
        File_CloseFd(p->strmFd);
        p->strmFd = -1;
        p->flags &= 0xFFF8;
    }
    return 1;
}

// Stops the menu movie
// Зупиняє відео меню
void Menu_StopMovie(void) {
    MenuMovie_Stop(NULL);
}

extern char gFmtDataPath[];
extern char* P32 gMovieNames[];

// Opens stream file p (name from gMovieNames by p->unk0) and starts it; 0 — CD busy or a stream is already playing
// Відкриває файл потоку p (назва з gMovieNames за p->unk0) і запускає його; 0 — CD зайнятий або потік уже йде
s32 Stream_Open(ElemVideo* p) {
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
    sprintf(path, gFmtDataPath, (char*)gMovieNames[p->movie]);
    fd = File_OpenOnDevice(path, 0);
    g->strmFd = fd;
    if (fd >= 0) {
        p->unk10 = 0;
        g->flags |= 1;
        g->strmAudio = p->audio;
        if (Strm_Start(*(volatile s32*)&g->strmFd, p->start, g->strmAudio, p->x, p->y, 0x800, 0x40, 0x400, p->unkA) ==
            0) {
            MenuMovie_Stop(p);
            ok = 0;
        } else {
            p->unk10++;
        }
    }
    return ok;
}

// The same for entry e (twin of MenuItem_StreamTick; match 2026-10-30)
// Те саме для запису e (близнюк MenuItem_StreamTick; збіг 2026-10-30)
s32 MenuStream_Step(ElemVideo* e) {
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
    if (Strm_ParseBlocks(e->x, e->y, m->strmAudio, e->start, e->unk10) == 0) {
        r = 0;
        m->flags = (m->flags & ~1) | 2;
    }
    e->unk10 += 1;
    return r;
}

extern s32 gMenuTexIds[];
extern u8 gMenuTex[];
s32 AnimTex_Enqueue(TexLoad* p, s32 a);

// Draws image d (ImgDesc) into ot: looks up d->id in gMenuTexIds, by the flags of the gMenuTex entry (0x100000,
// 0x200000, 0x400000, 0x800000) selects a gMenuOtPrev layer and reloads the texture via AnimTex_Enqueue /
// Menu_QueueBackground; an image wider than 256 is split into two SPRTs (the second texture page — _get_mode/getTPage
// from PsyQ). Match 2026-10-30: drawing under `if (r != 0)`, gMenuTexState — s32[] (base in s1), parameter ImgDesc*
// Малює картинку d (ImgDesc) у ot: шукає d->id у gMenuTexIds, за прапорцями запису gMenuTex (0x100000, 0x200000,
// 0x400000, 0x800000) вибирає шар gMenuOtPrev і перезавантажує текстуру через AnimTex_Enqueue / Menu_QueueBackground;
// картинку ширшу за 256 ділить на два SPRT (друга сторінка текстури — _get_mode/getTPage з PsyQ). Збіг 2026-10-30:
// малювання під `if (r != 0)`, gMenuTexState — s32[] (база в s1), параметр ImgDesc*
s32 Img_DrawToOt(u16* m, ImgDesc* d, u8* c) {
    u32* ot = (u32*)c;
    s32 r = 1;
    s32 i;
    TexLoad* t;
    s32 wide;
    u32 fl;
    u32* p;

    for (i = 0; i < 0x12C; i++) {
        if (gMenuTexIds[i] == d->id) {
            break;
        }
    }
    if (i == 0x12C) {
        return r;
    }
    t = (TexLoad*)(gMenuTex + i * 0x24);
    wide = (s16)t->w > 0x100;
    fl = t->flags;
    if (fl & 0x100000) {
        if (gMenuTexState[0] != d->id) {
            if (!(fl & 0x10000000)) {
                r = 0;
            } else {
                t->flags = fl & ~0x20000000;
                r = AnimTex_Enqueue(t, d->id);
                if (r != 0) {
                    gMenuTexState[0] = d->id;
                }
            }
        }
    } else if (fl & 0x200000) {
        ot = (u32*)(gMenuOtPrev + (((s8*)m)[0xC] * 4 + 0x1C));
        if (gMenuTexState[2] != d->id) {
            r = Menu_QueueBackground((s32)t, d->id);
        }
    } else if (fl & 0x400000) {
        if (MS->flags & 1) {
            ot = (u32*)(gMenuOtPrev + (((s8*)m)[0xC] * 4 + 0x14));
        }
        if (gMenuTexState[1] != d->id) {
            t->flags = fl & ~0x20000000;
            r = AnimTex_Enqueue(t, d->id);
            if (r != 0) {
                gMenuTexState[1] = d->id;
            }
        }
    } else if (fl & 0x800000) {
        ot = (u32*)(gMenuOtPrev + (((s8*)m)[0xC] * 4 + 0x18));
        if (gMenuTexState[7] != d->id) {
            t->flags = fl & ~0x20000000;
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
        p[1] = _get_mode(0, 1, t->tpage);
        *(u16*)((u8*)p + 0x12) = t->clut;
        p[2] = d->col | 0x64000000;
        *(s16*)((u8*)p + 0xC) = d->x;
        *(s16*)((u8*)p + 0xE) = d->y;
        *((u8*)p + 0x10) = ((u8*)t)[0x18];
        *((u8*)p + 0x11) = ((u8*)t)[0x1A];
        if (wide) {
            *(u16*)((u8*)p + 0x14) = 0x100;
        } else {
            *(u16*)((u8*)p + 0x14) = t->w;
        }
        *(u16*)((u8*)p + 0x16) = t->h;
        *ot = (u32)p;
        if (wide) {
            p += 6;
            p[0] = *ot | 0x5000000;
            *(u16*)((u8*)p + 0x12) = t->clut;
            p[2] = d->col | 0x64000000;
            *(s16*)((u8*)p + 0xC) = d->x + 0x100;
            *(s16*)((u8*)p + 0xE) = d->y;
            *((u8*)p + 0x10) = ((u8*)t)[0x18];
            *((u8*)p + 0x11) = ((u8*)t)[0x1A];
            *(u16*)((u8*)p + 0x14) = t->w - 0x100;
            *(u16*)((u8*)p + 0x16) = t->h;
            switch (t->flags & 3) {
            case 0:
                p[1] = _get_mode(0, 1, getTPage(0, 0, (s16)t->x + 0x40, (s16)t->y));
                break;
            case 1:
                p[1] = _get_mode(0, 1, getTPage(1, 0, (s16)t->x + 0x80, (s16)t->y));
                break;
            case 2:
                p[1] = _get_mode(0, 1, getTPage(2, 0, (s16)t->x + 0x100, (s16)t->y));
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
    AnimSpr* r = ELEM_BODY(AnimSpr, b);
    u32* ot = MENU_OT(0x14);

    if (*(s16*)(a + 2) != 0) {
        MenuSprite_Draw(r, ot, 1);
    } else {
        MenuSprite_Draw(r, ot, 0);
    }
}

// Draws animated sprite s into ot: looks up image s->img.id in gMenuTexIds (300 entries; returns 1 if it is absent);
// without bit 0x10000000 in the gMenuTex entry — 1. Like AnimTex_Enqueue, queues it to gTexUploads (kind 4) or
// gTexLoads (kind 3, then returns 1 without drawing) or unloads it. Mode f: 1 — from the start, 2 — pause, 3 — from
// the start, paused. Then updates the animation frame and adds a primitive with the texture page and an SPRT; returns 1
// Малює анімований спрайт s у ot: шукає картинку s->img.id у gMenuTexIds (300 записів; якщо її немає, повертає 1); без
// біта 0x10000000 у записі gMenuTex — 1. Як і AnimTex_Enqueue, ставить у чергу gTexUploads (вид 4) чи gTexLoads (вид
// 3, тоді повертає 1 без малювання) або вивантажує її. Режим f: 1 — з початку, 2 — пауза, 3 — з початку на паузі. Далі
// оновлює кадр анімації й додає примітив зі сторінкою текстури та SPRT; повертає 1
s32 MenuSprite_Draw(AnimSpr* s, u32* ot, s32 f) {
    s32 ret = 1;
    ImgDesc* d = &s->img;
    s32 i;
    TexLoad* t;
    s16* rc;
    u32* p;

    for (i = 0; i < 0x12C; i++) {
        if (gMenuTexIds[i] == s->img.id) {
            break;
        }
    }
    if (i == 0x12C) {
        return ret;
    }
    t = (TexLoad*)(gMenuTex + i * 0x24);
    if (!(t->flags & 0x10000000)) {
        return ret;
    }
    rc = (s16*)((u8*)t + 0x10);
    if (t->flags & 0x100000) {
        if (gMenuTexState[0] != s->img.id) {
            gMenuTexState[0] = s->img.id;
            t->flags &= ~0x20000000;
        }
    }
    if (t->flags & 0x40000000) {
        if ((s32) * (u32*)t < 0) {
            if (!(t->flags & 0x20000000)) {
                if (gNumTexUploads < 6) {
                    gTexUploads[gNumTexUploads].id = *(s32*)((u8*)t + 4);
                    gTexUploads[gNumTexUploads].kind = 4;
                    gTexUploads[gNumTexUploads].active = 1;
                    gTexUploads[gNumTexUploads].frame = 0;
                    gTexUploads[gNumTexUploads].x = (s16)t->x;
                    gTexUploads[gNumTexUploads].y = (s16)t->y;
                    gNumTexUploads++;
                }
                t->flags |= 0x20000002;
                t->tpage = 0x100 | (s16)(t->y & 0x100) >> 4 | (t->x & 0x3FF) >> 6 |
                                    (t->y & 0x200) << 2;
                t->u = (s16)t->x % 64;
                t->v = (s16)t->y % 256;
                t->clut = 0;
            }
        } else {
            if (gNumTexLoads < 6) {
                gTexLoads[gNumTexLoads].id = *(s32*)((u8*)t + 4);
                gTexLoads[gNumTexLoads].kind = 3;
                gTexLoads[gNumTexLoads].active = 1;
                gTexLoads[gNumTexLoads].frame = 0;
                gTexLoads[gNumTexLoads].x = d->x;
                gTexLoads[gNumTexLoads].y = d->y;
                gNumTexLoads++;
            }
            return ret;
        }
    } else if (!(t->flags & 0x20000000)) {
        AnimTex_Upload(t);
        t->flags |= 0x20000000;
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
    p[1] = (t->tpage & 0x9FF) | 0xE1000200;
    *(u16*)((u8*)p + 0x12) = t->clut;
    p[2] = d->col | 0x64000000;
    *(s16*)((u8*)p + 0xC) = d->x;
    *(s16*)((u8*)p + 0xE) = d->y;
    *((u8*)p + 0x10) = ((u8*)t)[0x18] + s->u;
    *((u8*)p + 0x11) = ((u8*)t)[0x1A] + s->v;
    *(u16*)((u8*)p + 0x14) = s->w;
    *(u16*)((u8*)p + 0x16) = s->h;
    *ot = (u32)p;
    return ret;
}

// The next (wrapping around, forward from the current p+4) available element of type type; the conditions are the same
// as in MenuItem_FindPrev
// Наступний (по колу, від поточного p+4 уперед) доступний елемент типу type; умови ті самі, що й у MenuItem_FindPrev
s32 MenuItem_FindNext(MenuScreen* p, s16 type) {
    s16 cur = p->sel;
    s32 i = cur + 1;

    if (i >= p->count) {
        i = 0;
    }
    while (i != cur) {
        SceneElem* e = (SceneElem*)((u8*)p->items + i * 0x78);

        if (e->type == type) {
            s32 fl = e->shown;

            if (((fl & 0x3F00) >> 8) & (u32)(1 << gSave.rank)) {
                if ((fl & 0x2000000) && gPadActuators[MS->player].status != 1) {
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
        if (i >= p->count) {
            i = 0;
        }
    }
    return i;
}

// The previous (wrapping around, backward from the current p+4) element of array p->unk10 (0x78 bytes each) of type
// type, available by the flags in word +4: bits 8–13 — a mask where the gSave.rank bit must be set; 0x2000000 —
// requires gPadActuators[MS->player].unk4 == 1; 0x8000000 / 0x4000000 — only in mode 4 / only not in it; 0x10000000 —
// only when gSave.unk1B is not 0. If there is none — the current one
// Попередній (по колу, від поточного p+4 назад) елемент масиву p->unk10 (по 0x78 байтів) типу type, доступний за
// прапорцями у слові +4: біти 8–13 — маска, де має стояти біт gSave.rank; 0x2000000 — потрібно
// gPadActuators[MS->player].unk4 == 1; 0x8000000 / 0x4000000 — лише за режиму 4 / лише не за ним; 0x10000000 — лише
// коли gSave.unk1B не 0. Якщо такого немає — поточний
s32 MenuItem_FindPrev(MenuScreen* p, s16 type) {
    s16 cur = p->sel;
    s32 i = cur - 1;

    if (i < 0) {
        i = p->count - 1;
    }
    while (i != cur) {
        SceneElem* e = (SceneElem*)((u8*)p->items + i * 0x78);

        if (e->type == type) {
            s32 fl = e->shown;

            if (((fl & 0x3F00) >> 8) & (u32)(1 << gSave.rank)) {
                if ((fl & 0x2000000) && gPadActuators[MS->player].status != 1) {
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
            i = p->count - 1;
        }
    }
    return i;
}

// String for states 20–23 of the save menu; -1 — none
// Рядок для станів 20–23 меню збережень; -1 — немає
s32 SaveMenu_TitleStrId(void) {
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
    u32* ot = MENU_OT(4);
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

#define MC_TEXT(id) \
    Font_DrawStrId(gMenuFontSlots[0], id, &r, MENU_OT(4), *(s32*)(b + 0xC), *(u16*)(b + 0xA))
#define MC_STR(s) \
    Font_DrawStr(gMenuFontSlots[0], s, &r, MENU_OT(4), *(s32*)(b + 0xC), *(u16*)(b + 0xA))
#define MC_NEXT() (r.y += gFonts[gMenuFontSlots[0]].maxW * 2)

// Memory card message k in a frame around the rectangle of item b (lines: glyphs 0x93-0xA9, 0x62E-0x62F, for k = 20
// text): each next line is lower by double the font height; for 0x2D / 0x2E (screen a+6) some lines are different.
// k = 0 and 21 repeat message gSaveFile+0xA. Returns the result of Prim_AddFrameF4 (1)
// Повідомлення карти пам'яті k у рамці навколо прямокутника пункту b (рядки: гліфи 0x93-0xA9, 0x62E-0x62F, для k = 20
// текстові): кожен наступний рядок нижче на подвійну висоту шрифту; для 0x2D / 0x2E (екран a+6) частина рядків своя.
// k = 0 і 21 повторюють повідомлення gSaveFile+0xA. Повертає результат Prim_AddFrameF4 (1)
s32 MemCard_DrawMessage(u8* a, u8* b, u32 k) {
    Rect16 r;
    FrameF4 f;
    u32* ot;
    s32 otOfs;
    u16 bottom;
    s32 ret = 1;
    LineRect* p;
    LineRect* in;

    otOfs = MS->otLayer * 4 + 0x14;
    r = *(Rect16*)(b);
    RODATA_PAD_VAR(
        b); // in the original TU the jump table is 8-aligned / у TU оригіналу таблиця переходів вирівняна на 8
    f.flags = 0;
    p = &f.inner;
    p->f0 = 0;
    p->f2 = 1;
    p->f4 = 0x1E1414;
    p->f8 = r.x;
    p->fC = r.x + r.w;
    p->fA = r.y - 0x14;
    bottom = r.y + (r.h - 0x14);
    p->fE = bottom;
    p = &f.outer;
    p->f0 = 0;
    p->f2 = 0;
    p->f4 = 0x1E1414;
    p->f8 = r.x - 10;
    p->fC = r.x + r.w + 10;
    p->fA = r.y - 0x1A;
    p->fE = bottom + 6;
    ot = (u32*)(gMenuOt + otOfs);
    gFonts[gMenuFontSlots[0]].clut = 0;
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

extern char gFmtQualified[];
s32 Rank_NameStrId(u32 a, s32 b);
s32 RaceMode_NameStrId(s32 a);
s32 Alias_NameStrId(s32 a, s32 b);

// List of 10 save slots of gSaveFile (+0x854, 0x1E4 bytes each) for an item with type 15: headers 0xAC–0xAF in columns
// +0, +0x78, +0xDC, +0x154, then a line per slot (the current gSaveFile+0xE — in color 0xB9A096): empty — 0xAA and
// three 0xAB; otherwise game mode (0x126/0x127 or gang alias), RaceMode_NameStrId for the mode, rank (Rank_NameStrId)
// and string "%01d%s%01d" (settings byte 0x11, line 1 of table gStrings, 6 or 9). m is not read
// Список 10 слотів збереження gSaveFile (+0x854, по 0x1E4 байти) для пункту з типом 15: заголовки 0xAC–0xAF у колонках
// +0, +0x78, +0xDC, +0x154, далі рядок на слот (поточний gSaveFile+0xE — кольором 0xB9A096): порожній — 0xAA і три
// 0xAB; інакше режим гри (0x126/0x127 або прізвисько банди), RaceMode_NameStrId для режиму, звання (Rank_NameStrId) і
// рядок "%01d%s%01d" (байт 0x11 налаштувань, рядок 1 таблиці gStrings, 6 чи 9). m не читається
s32 SaveSlot_Draw(ElemText* p, s32 type, u16* m) {
    u32* font = MENU_OT(4);
    Rect16 r;
    char buf[0x40];

    if (type == 15) {
        s32* fs;
        FontSlot* tbl;
        s32 i;
        s32 col;
        s32 n;
        s32 id;

        r = *(Rect16*)((u8*)p);
        tbl = gFonts;
        fs = gMenuFontSlots;
        tbl[fs[1]].clut = 0;
        r.x = p->x;
        Font_DrawStrId(fs[1], 0xAC, &r, font, p->color, p->align);
        r.x = p->x + 0x78;
        Font_DrawStrId(fs[1], 0xAD, &r, font, p->color, p->align);
        r.x = p->x + 0xDC;
        Font_DrawStrId(fs[1], 0xAE, &r, font, p->color, p->align);
        r.x = p->x + 0x154;
        Font_DrawStrId(fs[1], 0xAF, &r, font, p->color, p->align);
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
                r.x = p->x;
                Font_DrawStrId(gMenuFontSlots[0], 0xAA, &r, font, col, p->align);
                r.x = p->x + 0x78;
                Font_DrawStrId(gMenuFontSlots[0], 0xAB, &r, font, col, p->align);
                r.x = p->x + 0xDC;
                Font_DrawStrId(gMenuFontSlots[0], 0xAB, &r, font, col, p->align);
                r.x = p->x + 0x154;
                Font_DrawStrId(gMenuFontSlots[0], 0xAB, &r, font, col, p->align);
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
                    r.x = p->x;
                    Font_DrawStrId(gMenuFontSlots[0], name, &r, font, col, p->align);
                }
                id = RaceMode_NameStrId(*t);
                if (id >= 0) {
                    r.x = p->x + 0x78;
                    Font_DrawStrId(gMenuFontSlots[0], id, &r, font, col, p->align);
                }
                id = Rank_NameStrId(((s8*)t)[4], *t);
                if (id >= 0) {
                    r.x = p->x + 0xDC;
                    Font_DrawStrId(gMenuFontSlots[0], id, &r, font, col, p->align);
                }
                sprintf(buf, gFmtQualified, ((u8*)t)[0x11], (char*)gStrings[1], n);
                r.x = p->x + 0x154;
                Font_DrawStr(gMenuFontSlots[0], buf, &r, font, col, p->align);
            }
            r.y += 0xC;
        }
    }
    return 1;
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", gFmtQualified);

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

// String with the name of game mode a; -1 — none
// Рядок із назвою режиму гри a; -1 — немає
s32 RaceMode_NameStrId(s32 a) {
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

// String with the name of bike i, -1 — none
// Рядок із назвою мотоцикла i, -1 — немає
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

// String of the name of track a (from 1, 6 strings per card): from 0x195 («Rush Hour»), and for two players
// (gSaveNumPlayers = 2) from 0x315 («Downtown») modulo 19
// Рядок назви траси a (з 1, по 6 рядків на картку): з 0x195 («Rush Hour»), а для двох гравців (gSaveNumPlayers = 2) з
// 0x315 («Downtown») за модулем 19
s32 Course_NameStrId(s32 a) {
    a--;
    if (gSaveNumPlayers == 2) {
        if (a >= 19) {
            a -= 19;
        }
        return a * 6 + 0x315;
    }
    return a * 6 + 0x195;
}

// Which set of button hints item p needs; -1 — none
// Який набір підказок кнопок потрібен пункту p; -1 — жоден
s32 MenuItem_HintKind(SceneElem* p) {
    s32 r = -1;

    if ((u32)((u16)p->type - 12) < 2) {
        switch (p->id) {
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

// On screens with flag 0x100 draws the string of the current player
// На екранах із прапорцем 0x100 малює рядок поточного гравця
s32 MenuItem_DrawPlayerName(u8* p, SceneElem* q) {
    if (SCR_CUR(p).flags & 0x100) {
        FontSlot* tbl = gFonts;
        ElemText* s = (ElemText*)((u8*)q + 0x10);

        ((u8*)&tbl[gMenuFontSlots[0]])[3] = 0;
        Font_DrawStrId(gMenuFontSlots[0], gSave.curPlayer + 0x12, (Rect16*)s, MENU_OT(4), s->color, s->align);
    }
    return 1;
}

// Menu line «Players:»: if the current item has flag 0x100, prints the label (string 0x1D from FESTRING.LOC)
// and 0x5F to the right the number of players — string «1»…«6» (7 + settings byte 0x12)
// Рядок меню «Players:»: якщо в поточного пункту прапорець 0x100, виводить підпис (рядок 0x1D з FESTRING.LOC)
// і праворуч на 0x5F кількість гравців — рядок «1»…«6» (7 + байт 0x12 налаштувань)
s32 MenuItem_DrawPlayers(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x1D, (Rect16*)s, MENU_OT(4), s->color, s->align);
        r.x = p->bodyX + 0x5F;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], gSave.hotseatPlayers + 7, &r, MENU_OT(4), s->color, s->align);
    }
    return 1;
}

// Menu line «Fugitive:» (0x1E): fugitive name — string 0x129 + 6 * settings byte 7 (6 strings per card)
// Рядок меню «Fugitive:» (0x1E): ім'я втікача — рядок 0x129 + 6 * байт 7 налаштувань (по 6 рядків на картку)
s32 MenuItem_DrawFugitive(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x1E, (Rect16*)s, MENU_OT(4), s->color, s->align);
        r.x = p->bodyX + 0x5F;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], gSave.fugitive * 6 + 0x129, &r, MENU_OT(4), s->color, s->align);
    }
    return 1;
}

extern s32 gRankTimeLimits[];

// Menu line «Time:» (0x637): time for the current rank — gRankTimeLimits[settings byte 4] in seconds, in format
// "%d:%02d"
// Рядок меню «Time:» (0x637): час для поточного звання — gRankTimeLimits[байт 4 налаштувань] у секундах, у форматі
// "%d:%02d"
s32 MenuItem_DrawTime(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;
        char buf[0x40];
        s32 t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x637, (Rect16*)s, MENU_OT(4), s->color, s->align);
        r.x = p->bodyX + 0x5F;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        t = gRankTimeLimits[gSave.rank];
        sprintf(buf, "%d:%02d", t / 60, t % 60);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, MENU_OT(4), s->color, s->align);
    }
    return 1;
}

extern char gFmtInt2[];
extern s16 gRankQuotas[];

// Menu line «Quota:» (0x638): quota for the current rank — gRankQuotas[settings byte 4] in format "%02d"
// Рядок меню «Quota:» (0x638): норма для поточного звання — gRankQuotas[байт 4 налаштувань] у форматі "%02d"
s32 MenuItem_DrawQuota(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;
        char buf[0x40];

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x638, (Rect16*)s, MENU_OT(4), s->color, s->align);
        r.x = p->bodyX + 0x5F;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        sprintf(buf, gFmtInt2, gRankQuotas[gSave.rank]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, MENU_OT(4), s->color, s->align);
    }
    return 1;
}

s32 Gang_NameStrId(s32 a);
// Menu line «Gang:» (0x1F): gang name by byte 9 of entry gPlayerRecs[0] (string from Gang_NameStrId), 0x3C to the right
// Рядок меню «Gang:» (0x1F): назва банди за байтом 9 запису gPlayerRecs[0] (рядок дає Gang_NameStrId), праворуч на 0x3C
s32 MenuItem_DrawGang(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x1F, (Rect16*)s, MENU_OT(4), s->color, s->align);
        r.x = p->bodyX + 0x3C;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], (s16)Gang_NameStrId(gPlayerRecs[0].gang), &r, MENU_OT(4), s->color, s->align);
    }
    return 1;
}

// Menu line «Alias:» (0x20): alias of the gang racer (Alias_NameStrId by bytes 9 and 10 of gPlayerRecs[0]), 0x3C to the
// right
// Рядок меню «Alias:» (0x20): прізвисько гонщика банди (Alias_NameStrId за байтами 9 і 10 gPlayerRecs[0]), праворуч на
// 0x3C
s32 MenuItem_DrawAlias(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;
        PlayerRec* t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x20, (Rect16*)s, MENU_OT(4), s->color, s->align);
        t = gPlayerRecs;
        r.x = p->bodyX + 0x3C;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], (s16)Alias_NameStrId(t->gang, t->alias), &r, MENU_OT(4), s->color, s->align);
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
s32 MenuItem_DrawRank(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;
        s8* t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x18, (Rect16*)s, MENU_OT(4), s->color, s->align);
        t = (s8*)&gSave;
        r.x = p->bodyX + 0x5F;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], (s16)Rank_NameStrId(((SaveData*)t)->rank, *(s32*)(t)), &r, MENU_OT(4),
                       s->color, s->align);
    }
    return 1;
}

// Like MenuItem_DrawRank, but the value is 0x78 to the right
// Як MenuItem_DrawRank, але значення праворуч на 0x78
s32 MenuItem_DrawRankWide(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;
        s8* t;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x18, (Rect16*)s, MENU_OT(4), s->color, s->align);
        t = (s8*)&gSave;
        r.x = p->bodyX + 0x78;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], (s16)Rank_NameStrId(((SaveData*)t)->rank, *(s32*)(t)), &r, MENU_OT(4),
                       s->color, s->align);
    }
    return 1;
}

// Menu item «Qualifications:» (0xDE): if the current item has bit 0x100, draws the label and, to the right (+0x78),
// text «%01d%s%01d» (gFmtQualified): gSave byte 0x11, line 1 of table gStrings and N (9 for mode 0x20, otherwise 6).
// Returns 1
// Пункт меню «Qualifications:» (0xDE): якщо в поточного пункту біт 0x100, малює підпис і праворуч (+0x78) текст
// «%01d%s%01d» (gFmtQualified): байт 0x11 gSave, рядок 1 таблиці gStrings і N (9 для режиму 0x20, інакше 6). Повертає 1
s32 MenuItem_DrawQualify(u8* m, SceneElem* p) {
    s32 ret = 1; // as in other menu items (s32 r = 1); with return 1 the code does not match / як в інших пунктах меню (s32 r = 1); з return 1 код не збігається

    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;
        char buf[0x40];
        s32 n;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0xDE, (Rect16*)s, MENU_OT(4), s->color, s->align);
        r.x = p->bodyX + 0x78;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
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
        sprintf(buf, gFmtQualified, gSave.qualified, (char*)gStrings[1], n);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, MENU_OT(4), s->color, s->align);
    }
    return ret;
}

// Menu line «Course:» (0x19): track name (Course_NameStrId by settings byte 8) 0x5F to the right
// Рядок меню «Course:» (0x19): назва траси (Course_NameStrId за байтом 8 налаштувань) праворуч на 0x5F
s32 MenuItem_DrawCourse(u8* m, SceneElem* p) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0x19, (Rect16*)s, MENU_OT(4), s->color, s->align);
        r.x = p->bodyX + 0x5F;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], (s16)Course_NameStrId(gSave.course), &r, MENU_OT(4), s->color, s->align);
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
s32 MenuItem_DrawBike(u8* m, SceneElem* p, s32 c) {
    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 r;
        s32 i;
        s16 id;

        gFonts[gMenuFontSlots[0]].clut = 0;
        if (c == 5) {
            i = 0;
            Font_DrawStrId(gMenuFontSlots[0], 0x1A, (Rect16*)s, MENU_OT(4), s->color, s->align);
        } else if (c == 6) {
            i = 0;
            Font_DrawStrId(gMenuFontSlots[0], 0x1B, (Rect16*)s, MENU_OT(4), s->color, s->align);
        } else {
            i = 1;
            Font_DrawStrId(gMenuFontSlots[0], 0x1C, (Rect16*)s, MENU_OT(4), s->color, s->align);
        }
        r.x = s->x + 0x5F;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        if (gSave.mode == 4) {
            id = Bike_NameStrId(gPlayerRecs[gSave.curPlayer].bike);
        } else {
            id = Bike_NameStrId(gPlayerRecs[i].bike);
        }
        Font_DrawStrId(gMenuFontSlots[0], id, &r, MENU_OT(4), s->color, s->align);
    }
    return 1;
}

// Menu item «Monkey:»: if the current item has bit 0x100, draws label 0xC7 in rectangle p+0x10 and to the right (+0x5F)
// «Human»/«AI»/«None» (0xC4/0xC5/0xC6) by the monkey field of the player entry (the second if c is not 8). Returns 1
// Пункт меню «Monkey:»: якщо в поточного пункту біт 0x100, малює підпис 0xC7 у прямокутнику p+0x10 і праворуч (+0x5F)
// «Human»/«AI»/«None» (0xC4/0xC5/0xC6) за полем monkey запису гравця (другого, якщо c не 8). Повертає 1
s32 MenuItem_DrawMonkey(u8* m, SceneElem* p, s32 c) {
    s32 r = 1;

    if (SCR_CUR(m).flags & 0x100) {
        ElemText* s = ELEM_BODY(ElemText, p);
        Rect16 rc;
        s32 k;
        s32 row;

        gFonts[gMenuFontSlots[0]].clut = 0;
        Font_DrawStrId(gMenuFontSlots[0], 0xC7, (Rect16*)s, MENU_OT(4), s->color, s->align);
        rc.x = p->bodyX + 0x5F;
        rc.y = s->y;
        rc.w = s->w;
        rc.h = s->h;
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
        Font_DrawStrId(gMenuFontSlots[0], k, &rc, MENU_OT(4), s->color, s->align);
    }
    return r;
}

extern char gFmtNumber[];


// Race bonuses: labels 0x5FB–0x5FD («Race/Combat/Total Bonus:») and three counters MS->tally[8..10] that grow in steps
// (±90, 15, 1; for the third also ±450) to +0x70, +0x72, +0x74, one step each time +0x62 becomes positive (sound 0xE on
// the last step, otherwise 0xD). When all have finished counting, shows 0x5FE («Rash Cash:») and lines +0x78, +0x7A
// Бонуси за гонку: підписи 0x5FB–0x5FD («Race/Combat/Total Bonus:») і три лічильники MS->tally[8..10], які кроками
// (±90, 15, 1; для третього ще ±450) доростають до +0x70, +0x72, +0x74, по кроку, коли +0x62 стає додатним (звук 0xE на
// останньому кроці, інакше 0xD). Коли всі три дійшли до кінця, показує 0x5FE («Rash Cash:») і рядки +0x78, +0x7A
s32 Results_DrawBonus(u8* m, SceneElem* p) {
    ElemText* s = ELEM_BODY(ElemText, p);
    u32* font;
    Rect16 r;
    char buf[0x80];

    {
        u8* fonts = gMenuOt;
        MenuState* g = &gMenuState;

        font = (u32*)(fonts + (g->otLayer * 4 + 4));
        gFonts[gMenuFontSlots[0]].clut = 0;
        r.x = p->bodyX + 5;
        r.y = s->y;
        r.w = 0x2A;
        r.h = s->h;
        r.x = p->bodyX + 5;
        Font_DrawStrId(gMenuFontSlots[0], 0x5FB, &r, font, s->color, s->align);
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5FC, &r, font, s->color, s->align);
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5FD, &r, font, s->color, s->align);
        r.x = p->bodyX + 0xA0;
        r.y = s->y;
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

        sprintf(buf, gFmtNumber, g->tally[8]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, 1);
        if (g->tally[8] == g->bonus[0]) {
            r.x = s->x + 0xA0;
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
            sprintf(buf, gFmtNumber, MS->tally[9]);
            Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, 1);
        }
    }
    {
        MenuState* g = &gMenuState;

        if (*(s32*)&g->tally[8] == *(s32*)&g->bonus[0]) {
            r.x = s->x + 0xA0;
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

                sprintf(buf, gFmtNumber, g->tally[10]);
                Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, 1);
                if (*(s32*)&g->tally[8] == *(s32*)&g->bonus[0] && g->tally[10] == g->bonus[2] && g->award[0] != 0) {
                    r.x = s->x + 5;
                    r.y += 0x1C;
                    Font_DrawStrId(gMenuFontSlots[0], 0x5FE, &r, font, s->color, s->align);
                    r.x = s->x + 0x72;
                    Font_DrawStrId(gMenuFontSlots[0], g->award[0], &r, font, 0x1C058E, s->align);
                    if (g->award[1] != 0) {
                        r.x = s->x + 5;
                        r.y -= 0xE;
                        Font_DrawStrId(gMenuFontSlots[0], 0x5FE, &r, font, s->color, s->align);
                        r.x = s->x + 0x72;
                        Font_DrawStrId(gMenuFontSlots[0], g->award[1], &r, font, 0x1C058E, s->align);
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
s32 Results_DrawCombatStats(u8* m, SceneElem* p) {
    ElemText* s = ELEM_BODY(ElemText, p);
    u32* font;
    Rect16 r;
    char buf[0x80];
    u8* t;

    {
        u8* fonts = gMenuOt;
        MenuState* g = MS;

        font = (u32*)(fonts + (g->otLayer * 4 + 4));
        gFonts[gMenuFontSlots[0]].clut = 0;
        r.x = p->bodyX + 0xA;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        r.x = p->bodyX + 0x78;
        Font_DrawStrId(gMenuFontSlots[0], 0x5EF, &r, font, s->color, s->align);
        r.x = p->bodyX + 0xAA;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F0, &r, font, s->color, s->align);
        r.x = p->bodyX + 0xA;
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F1, &r, font, s->color, s->align);
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F2, &r, font, s->color, s->align);
        r.y += 0xE;
        Font_DrawStrId(gMenuFontSlots[0], 0x5F3, &r, font, s->color, s->align);
        r.x = p->bodyX + 0x78;
        r.y = s->y + 0xE;
        t = gPlayerRecs[0].tally;
        if (g->tally[0] < t[0] || g->tally[1] < t[4]) {
            if (++g->tally[7] >= 6) {
                g->tally[7] = 0;
                if (g->tally[0] < t[0]) {
                    g->tally[0]++;
                }
                if (g->tally[1] < t[4]) {
                    g->tally[1]++;
                }
            }
        }
    }
    {
        MenuState* g = MS;

        sprintf(buf, gFmtInt2, g->tally[0]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, s->align);
        r.x = s->x + 0xAA;
        sprintf(buf, gFmtInt2, g->tally[1]);
        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, s->align);
        if (g->tally[0] == t[0]) {
            if (g->tally[1] == t[4]) {
                r.x = s->x + 0x78;
                r.y += 0xE;
                if (g->tally[2] < *(u16*)(t + 2) || g->tally[3] < *(u16*)(t + 6)) {
                    if (++g->tally[7] >= 6) {
                        g->tally[7] = 0;
                        if (g->tally[2] < *(u16*)(t + 2)) {
                            g->tally[2]++;
                        }
                        if (g->tally[3] < *(u16*)(t + 6)) {
                            g->tally[3]++;
                        }
                    }
                }
                {
                    MenuState* g = MS;

                    sprintf(buf, gFmtInt2, g->tally[2]);
                    Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, s->align);
                    r.x = s->x + 0xAA;
                    sprintf(buf, gFmtInt2, g->tally[3]);
                    Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, s->align);
                }
            }
            {
                MenuState* g = MS;

                if (g->tally[0] == t[0] && g->tally[1] == t[4] && g->tally[2] == *(u16*)(t + 2) &&
                    g->tally[3] == *(u16*)(t + 6)) {
                    r.x = s->x + 0x78;
                    r.y += 0xE;
                    if (g->tally[4] < t[1] || g->tally[5] < t[5]) {
                        if (++g->tally[7] >= 6) {
                            g->tally[7] = 0;
                            if (g->tally[4] < t[1]) {
                                g->tally[4]++;
                            }
                            if (g->tally[5] < t[5]) {
                                g->tally[5]++;
                            }
                        }
                    }
                    {
                        MenuState* g = MS;

                        sprintf(buf, gFmtInt2, g->tally[4]);
                        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, s->align);
                        r.x = s->x + 0xAA;
                        sprintf(buf, gFmtInt2, g->tally[5]);
                        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, 0x1C058E, s->align);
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
s32 Career_DrawRank(u8* m, SceneElem* p) {
    ElemText* s = ELEM_BODY(ElemText, p);
    u32* font;
    Rect16 r;
    char buf[0x80];

    {
        u8* fonts = gMenuOt;
        MenuState* g = &gMenuState;
        s8* t;

        font = (u32*)(fonts + (g->otLayer * 4 + 4));
        gFonts[gMenuFontSlots[0]].clut = 0;
        r.x = p->bodyX + 0xA;
        r.y = s->y;
        r.w = s->w;
        r.h = s->h;
        Font_DrawStrId(gMenuFontSlots[0], 0x605, &r, font, s->color, s->align);
        t = (s8*)&gSave;
        r.x += 0xA0;
        Font_DrawStrId(gMenuFontSlots[0], (s16)Rank_NameStrId(((SaveData*)t)->rank, ((SaveData*)t)->mode), &r, font,
                       s->color, s->align);
        if (g->tally[16] < ((SaveData*)t)->qualified) {
            if (++g->tallyTimer >= 6) {
                g->tallyTimer = 0;
                g->tally[16]++;
            }
        }
    }
    r.x = s->x + 0xA;
    r.y += 0xE;
    {
        MenuState* g = &gMenuState;
        SaveData* t;

        Font_DrawStrId(gMenuFontSlots[0], (s16)((u16)g->tally[16] + 0x5E6), &r, font, s->color, s->align);
        t = (u8*)&gSave;
        if (g->tally[16] == t->qualified) {
            if (g->tally[17] < t->wins[0]) {
                if (++g->tallyTimer >= 6) {
                    g->tallyTimer = 0;
                    g->tally[17]++;
                }
            }
            r.y += 0xE;
            Font_DrawStrId(gMenuFontSlots[0], 0x5ED, &r, font, s->color, s->align);
            {
                MenuState* g = &gMenuState;
                SaveData* t;

                r.x += 0xA0;
                sprintf(buf, gFmtInt2, g->tally[17]);
                Font_DrawStr(gMenuFontSlots[0], buf, &r, font, s->color, s->align);
                t = (u8*)&gSave;
                if (g->tally[16] == t->qualified && g->tally[17] == t->wins[0]) {
                    if (g->tally[18] < t->wins[1]) {
                        if (++g->tallyTimer >= 6) {
                            g->tallyTimer = 0;
                            g->tally[18]++;
                        }
                    }
                    r.x = s->x + 0xA;
                    r.y += 0xE;
                    {
                        MenuState* g = &gMenuState;

                        Font_DrawStrId(gMenuFontSlots[0], 0x5EE, &r, (u32*)(gMenuOt + (g->otLayer * 4 + 4)), s->color,
                                       s->align);
                        r.x += 0xA0;
                        sprintf(buf, gFmtInt2, g->tally[18]);
                        Font_DrawStr(gMenuFontSlots[0], buf, &r, font, s->color, s->align);
                    }
                }
            }
        }
    }
    return 1;
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", gFmtInt2);

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", gFmtNumber);

// Level of weapon i (nibble i of field rec.d of the first player; outside 0-7 it is 0)
// Рівень зброї i (півбайт i поля rec.d першого гравця; поза 0-7 це 0)
#define WEAPON_LV(i) ((i) < 8 ? ((u32)gPlayerRecs[0].rec.d >> ((i) * 4)) & 0xF : 0)

// Player profile screen: alias, gang, rank, bike, qualifications (gSave.qualified, out of 9), value
// gPlayerRecs[0].nitroStock (0x631 / 0x632: singular or plural) and the number of weapons with a level; below, a row of
// icons of 9 weapon kinds (bits rec.a) in frames, for the first six with a level also the second image "HALO" and the
// level digit. Returns 1
// Екран профілю гравця: прізвисько, банда, звання, мотоцикл, кваліфікації (gSave.qualified, з 9), значення
// gPlayerRecs[0].nitroStock (0x631 / 0x632: однина чи множина) і кількість зброї з рівнем; нижче ряд піктограм 9 видів
// зброї (біти rec.a) у рамках, для перших шести з рівнем ще й друге зображення «HALO» та цифра рівня. Повертає 1
s32 Profile_Draw(u16* a, SceneElem* b) {
    char buf[0x80];
    Rect16 r[4];
    ImgDesc ic;
    ImgDesc ic2;
    FrameF4 f;
    PlayerRec* p;
    s32 ret = 1;
    u8* s;
    u8* ot;
    s32 id;
    u8 n;
    s32 i;
    s32 gap;
    s32 dx;
    s32 dy; // string number, then the vertical offset of the icon / номер рядка, далі зсув піктограми по вертикалі
    LineRect* q;

    ot = gMenuOt + (MS->otLayer * 4 + 4);
    p = gPlayerRecs;
    gFonts[gMenuFontSlots[0]].clut = 0;
    s = (u8*)b + 0x10;
    r[0].x = *(u16*)(s) + 0x5F;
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
    dy = Alias_NameStrId(p->gang, p->alias);
    id = (s16)dy;
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDA, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    id = Gang_NameStrId(p->gang);
    id = (s16)id;
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDB, &r[2], ot, 0x286EB4, 0);
    Font_DrawStrId(gMenuFontSlots[0], id, &r[3], ot, 0xB9A096, 0);
    r[3].y += 0xE; // next line / наступний рядок
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDC, &r[2], ot, 0x286EB4, 0);
    dy = Rank_NameStrId(gSave.rank, gSave.mode);
    Font_DrawStrId(gMenuFontSlots[0], dy, &r[3], ot, 0xB9A096, 0);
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
    if (p->nitroStock == 1) {
        Font_DrawStrId(gMenuFontSlots[0], 0x631, &r[2], ot, 0xB9A096, 0);
        Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    } else {
        Font_DrawStrId(gMenuFontSlots[0], 0x632, &r[2], ot, 0xB9A096, 0);
        Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    }
    n = 0;
    r[2].x = 0x127;
    r[3].x = 0x109;
    for (i = 5; i >= 0; i--) {
        if (WEAPON_LV(i) != 0) {
            n++;
        }
    }
    sprintf(buf, "%1d", n);
    if (n == 1) {
        Font_DrawStrId(gMenuFontSlots[0], 0x633, &r[2], ot, 0xB9A096, 0);
        Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    } else {
        Font_DrawStrId(gMenuFontSlots[0], 0x634, &r[2], ot, 0xB9A096, 0);
        Font_DrawStr(gMenuFontSlots[0], buf, &r[3], ot, 0xB9A096, 0);
    }
    r[2].w = 0x200;
    r[2].x = 0;
    r[3].y += 0x14;
    r[2].y += 0xE;
    Font_DrawStrId(gMenuFontSlots[0], 0xDF, &r[2], ot, 0x286EB4, 2);
    ic.col = 0x1808080;
    ic2.col = 0x3808080;
    ic2.id = 0x4F4C4148; // "HALO"
    gap = 0xB;
    dx = 0;
    dy = 0;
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
        q = &f.inner;
        q->f0 = 0;
        q->f2 = 1;
        q->f4 = 0x1E1414;
        q->f8 = ic.x - dx;
        q->fA = ic.y - dy;
        q->fC = ic.x + 0x2E;
        q->fE = ic.y + 0x20;
        q = &f.outer;
        q->f0 = 0;
        q->f2 = 0;
        q->f4 = 0x1E1414;
        q->f8 = ic.x - dx - 4;
        q->fA = ic.y - dy - 2;
        q->fC = ic.x + 0x32;
        q->fE = ic.y + 0x22;
        Prim_AddFrameF4((s32)a, (u8*)&f, (u32*)ot);
    }
    return ret;
}

#undef WEAPON_LV


// Records table of track MS->recordTrack (entry gTrackRecords, 0xB0 bytes): headers 0xE1–0xE5 and 8 rows — place, name,
// bike (Bike_NameStrId), time "min:s.hundredths" and marks 0xE6–0xE8
// Таблиця рекордів траси MS->recordTrack (запис gTrackRecords, 0xB0 байтів): заголовки 0xE1–0xE5 і 8 рядків — місце,
// ім'я, мотоцикл (Bike_NameStrId), час "хв:с.соті" і позначки 0xE6–0xE8
s32 Records_Draw(u8* m, SceneElem* p) {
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

    font = (u32*)(gMenuOt + (g->otLayer * 4 + 4));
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
    rec = (BestTbl*)gTrackRecords + k;
    for (i = 0; i < 8; i++) {
        s32* fs;

        c[0].y = c[1].y = c[2].y = c[3].y = c[4].y += 0xE;
        sprintf(buf, gFmtNumber, i + 1);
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

extern char gNameKeyStrs[];

// On-screen keyboard for name entry: a semi-transparent cursor frame (bottom-row buttons have their own width) and
// position gNameEntryPos in the name, 8 characters of name gNameEntryBuf, grid gNameGridChars 4×9 (cursor in color
// 0x40ACFF) and the bottom-row buttons: two characters of gNameKeyStrs and glyphs 0xE9–0xEB
// Екранна клавіатура введення імені: напівпрозора рамка курсора (кнопки нижнього рядка — своєї ширини) і позиції
// gNameEntryPos в імені, 8 символів імені gNameEntryBuf, сітка gNameGridChars 4×9 (курсор — кольором 0x40ACFF) і кнопки
// нижнього рядка: два символи gNameKeyStrs і гліфи 0xE9–0xEB
s32 NameEntry_DrawKeys(u8* m, SceneElem* e) {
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
    r = (Rect16*)((u8*)e + 0x10);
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
    cur.x = gNameGridRow * 0x18 + 0x94;
    cur.y = gNameGridCol * 0xE + 0x55;
    g = MS;
    font = (u32*)(gMenuOt + (g->otLayer * 4 + 4));
    if (gDisp->primNext + 0x30 >= gPrimEnd) {
        gDisp->primNext = PrimBuf_Alloc(gDisp->primNext, 0x30);
    }
    p = (PolyF4*)gDisp->primNext;
    gDisp->primNext = (u8*)p + 0x30;
    ot = (u32*)(gMenuOt + (g->otLayer * 4 + 0x14));
    p->tag.len = 5;
    p->code = 0x28;
    RODATA_PAD(); // in the original TU 4 more zero bytes follow the string / у TU оригіналу після рядка ще 4 нульові байти
    if (gNameGridCol == 4) {
        sel.y = cur.y;
        sel.h = cur.h;
        switch (gNameGridRow) {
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
    p->x0 = name.x + gNameEntryPos * name.w;
    p->y0 = name.y;
    p->x1 = name.w + (name.x + gNameEntryPos * name.w);
    p->y1 = name.y;
    p->x2 = name.x + gNameEntryPos * name.w;
    p->y2 = name.y + name.h;
    p->x3 = name.w + (name.x + gNameEntryPos * name.w);
    p->y3 = name.y + name.h;
    p->r0 = 0x80;
    p->g0 = 0x80;
    p->b0 = 0xFF;
    SetSemiTrans(p, 1);
    AddPrim(ot, p);
    name.x -= 1;
    name.y += 3;
    for (i = 0; i < 8; i++) {
        str[0] = gNameEntryBuf[i];
        Font_DrawStr(gMenuFontSlots[0], str, &name, font, 0xB9A096, 2);
        name.x += name.w;
    }
    for (i = 0; i < 4; i++) {
        cur.y = i * 0xE + 0x55;
        for (j = 0; j < 9; j++) {
            str[0] = gNameGridChars[i * 9 + j];
            col = 0x606060;
            cur.x = j * 0x18 + 0x94;
            if (j == gNameGridRow && i == gNameGridCol) {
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
    str[0] = gNameKeyStrs[0];
    if ((gNameGridRow == 0 || gNameGridRow == 1) && gNameGridCol == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStr(gMenuFontSlots[0], str, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    str[0] = gNameKeyStrs[1];
    if (gNameGridRow == 2 && gNameGridCol == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStr(gMenuFontSlots[0], str, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    btn.w = 0x30;
    if ((gNameGridRow == 3 || gNameGridRow == 4) && gNameGridCol == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStrId(gMenuFontSlots[0], 0xE9, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    if ((gNameGridRow == 5 || gNameGridRow == 6) && gNameGridCol == 4) {
        col = 0x40ACFF;
    }
    Font_DrawStrId(gMenuFontSlots[0], 0xEA, &btn, font, col, 2);
    col = 0x606060;
    btn.x += btn.w;
    if ((gNameGridRow == 7 || gNameGridRow == 8) && gNameGridCol == 4) {
        col = 0xC4C4C4;
    }
    Font_DrawStrId(gMenuFontSlots[0], 0xEB, &btn, font, col, 2);
    RODATA_PAD(); // in the original TU the jump table of the next function is aligned to 8 / у TU оригіналу таблиця переходів наступної функції вирівняна на 8
    return 1;
}

// Computes a rectangle and draws nothing
// Обчислює прямокутник і нічого не малює
s32 MenuItem_DrawNothing(s32 a, SceneElem* b) {
    Rect16 r;
    Rect16* s;

    gFonts[gMenuFontSlots[0]].clut = 0;
    s = (Rect16*)((u8*)b + 0x10);
    r.x = s->x + 0x5F;
    r.y = s->y;
    r.w = s->w;
    r.h = s->h;
    return 1;
}

extern u32 gControlsPicIds[];

// Menu item text box (+0x10 of the element): rectangle, string, flags and color for Font_DrawStrId
// Текстове поле пункту меню (+0x10 елемента): прямокутник, рядок, прапорці й колір для Font_DrawStrId
typedef struct {
    /* 0x0 */ Rect16 rect;
    /* 0x8 */ u16 label;
    /* 0xA */ u16 flags;
    /* 0xC */ s32 color;
} TextBox;

// Controls screen (menu item e): header — string 0xD3, then six lines «button icon gControlsPicIds[k] + label 0xD4+k»
// with step 0xC. Note: the OT address is computed before the font clut reset, q.x is written before q.y — this way the
// instruction order matches the original
// Екран керування (пункт меню e): заголовок — рядок 0xD3, далі шість рядків «значок кнопки gControlsPicIds[k] + підпис
// 0xD4+k» з кроком 0xC. Примітка: адресу OT рахують до скидання clut шрифту, q.x записують перед q.y — так порядок
// інструкцій збігається з оригіналом
s32 Controls_Draw(u16* a, SceneElem* b) {
    TextBox* s = (TextBox*)((u8*)b + 0x10);
    u8* ot;
    Rect16 r;
    ImgDesc q;
    s32 i;

    ot = gMenuOt + (MS->otLayer * 4 + 4);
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
        q.id = gControlsPicIds[i - 0xD4];
        Img_DrawToOt(a, &q, gMenuOt + (MS->otLayer * 4 + 0x14));
        Font_DrawStrId(gMenuFontSlots[2], i, &r, (u32*)ot, s->color, s->flags);
        r.y += 0xC;
        q.y += 0xC;
    }
    return 1;
}

// Draws the label of text box b
// Малює напис текстового поля b
s32 MenuItem_DrawTextBox(s32 a, SceneElem* b) {
    FontSlot* t = gFonts;
    s32* fs = gMenuFontSlots;
    Rect16 r;
    TextBox* s;
    MenuState* g;

    t[fs[2]].clut = 0;
    s = (TextBox*)((u8*)b + 0x10);
    r.x = s->rect.x;
    r.y = s->rect.y;
    r.w = s->rect.w;
    r.h = s->rect.h;
    r.y += 14;
    g = MS;
    Font_DrawStrId(fs[0], *Menu_LabelForId(s->label), &s->rect, (u32*)(gMenuOt + (g->otLayer * 4 + 4)), s->color,
                   s->flags);
    return 1;
}

// Passes to Img_DrawToOt for item p the descriptor {identifier, color 0x808080, position pos} and OT gMenuOtPrev by
// layer p[0xC].
// Identifier: if MenuItem_HintKind for the current element gives 8 or -1 — «DG01»–«DG03» / «AN01»–«AN02» by byte 8 of
// the gPlayerRecs entry of player MS->player, otherwise «BAC1».
// The case 12 value is not visible in the comparison tree, but without it GCC builds a different tree
// Передає Img_DrawToOt для пункту p опис {ідентифікатор, колір 0x808080, позиція pos} і OT gMenuOtPrev за шаром p[0xC].
// Ідентифікатор: якщо MenuItem_HintKind для поточного елемента дає 8 чи -1 — «DG01»–«DG03» / «AN01»–«AN02» за байтом 8
// запису gPlayerRecs гравця MS->player, інакше «BAC1».
// Значення case 12 у дереві порівнянь не видно, але без нього GCC будує інше дерево
s32 MenuItem_DrawPadImage(u16* p, s32 b, u16* pos) {
    ImgDesc s;
    u8* ot;
    PlayerRec* t;

    ot = gMenuOtPrev + (((s8*)p)[0xC] * 4 + 0x1C);
    s.x = pos[0];
    s.y = pos[1];
    s.col = 0x808080;
    switch (MenuItem_HintKind((SceneElem*)(*(u8* P32*)((u8*)p + 0x10) + *(s16*)((u8*)p + 4) * 0x78))) {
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

// Moves a text rectangle h pixels down; a macro because the original has the traces of do { } while (0) here
// Зсуває прямокутник тексту на h пікселів униз; макрос, бо в оригіналі тут слід do { } while (0)
#define RECT_MOVE_DOWN(r, h) do { (r).y += (h); } while (0)

// Jukebox_Draw (F): a table of five rows from menu gMenuDescs[31] (headers 0x616-0x618, strings 0x27/0x39/0x3A, note
// 0x3B). sel and the song id are saved and restored, since the string lookup reads the current song from them
// Jukebox_Draw (F): таблиця з п'яти рядків меню gMenuDescs[31] (заголовки 0x616-0x618, рядки 0x27/0x39/0x3A, примітка
// 0x3B). sel і номер пісні зберігаються й відновлюються, бо пошук рядка бере з них поточну пісню
s32 Jukebox_Draw(u16* m, SceneElem* e) {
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
    u8* base;
    s16* str;

    base = gMenuOt;
    d1.col = d2.col = 0x808080;
    g = MS;
    s = (u8*)e + 0x10;
    ot = (u32*)(base + (g->otLayer * 4 + 4));
    ot3 = base + (g->otLayer * 4 + 0xC);
    ot4 = base + (g->otLayer * 4 + 0x10);
    d1.x = 0x1B;
    gFonts[gMenuFontSlots[1]].clut = 0;
    r.y = *(s16*)(s + 2);
    r.h = *(s16*)(s + 6);
    r.x = (s16)e->bodyX;
    r.w = 0x28;
    Font_DrawStrId(1, 0x616, &r, ot, 0xB9A096, 2);
    r.x = (s16)e->bodyX + 0x5F;
    r.w = 0xA0;
    Font_DrawStrId(1, 0x617, &r, ot, 0xB9A096, 2);
    r.x = (s16)e->bodyX + 0xFF;
    r.w = 0xDC;
    Font_DrawStrId(1, 0x618, &r, ot, 0xB9A096, 2);
    RECT_MOVE_DOWN(r, 0x14);
    sel = gMenuDescs[31]->sel;
    saved = g->song;
    for (i = 0; i < MS->songSelPos; i++) {
        gMenuDescs[31]->sel = Menu_PrevItem(gMenuDescs[31]);
    }
    gFonts[gMenuFontSlots[2]].clut = 0;
    MS->menus[0] = gMenuDescs[31];
    for (i = 0; i < 5; i++) {
        MS->song = gMenuDescs[31]->items[gMenuDescs[31]->sel].id;
        r.x = *(s16*)(s);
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
        r.x = *(s16*)(s) + 0x5F;
        r.w = 0xA0;
        str = Menu_LabelForId(0x39);
        if (str != NULL) {
            if (sel == gMenuDescs[31]->sel) {
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0xA08C8C, 2);
            } else {
                Font_DrawStrId(gMenuFontSlots[2], *str, &r, ot, 0x286EB4, 2);
            }
        }
        r.x = *(s16*)(s) + 0xFF;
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
        RECT_MOVE_DOWN(r, 0xE);
    }
    gMenuDescs[31]->sel = sel;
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

extern u8* P32 gMenuResLists[];
extern u8 gMenuResTbl[];
extern u8 gScreenRes07[];
extern u8 gScreenRes08[];
extern u8 gScreenRes24[];
extern u8 gScreenRes36[];
extern u8 gScreenRes30[];
extern u8 gScreenRes32[];
extern u8 gScreenRes34[];
extern u8 gScreenRes03[];
extern u8 gScreenRes27[];
extern u8 gScreenRes49[];
extern u8 gScreenRes10[];

// Resets the menu resource tables: zeroes gMenuTex and the loaded resource list gMenuResLoaded (counter
// gNumMenuResLoaded), fills 59 pointers gMenuResLists with default values and clears flags 2|4|8 (including «loaded»
// and «loading») in 37 entries of gMenuResTbl
// Скидає таблиці ресурсів меню: обнуляє gMenuTex і список завантажених ресурсів gMenuResLoaded (лічильник
// gNumMenuResLoaded), заповнює 59 вказівників gMenuResLists типовими значеннями і знімає прапорці 2|4|8 (зокрема
// «завантажено» і «завантажується») у 37 записах gMenuResTbl
void MenuRes_Reset(void) {
    s32 i;
    u8* e;

    Mem_Set32(gMenuTex, 0, 0x2A30);
    gNumMenuResLoaded = 0;
    for (i = 99; i >= 0; i--) {
        gMenuResLoaded[i] = 0;
    }
    for (i = 58; i >= 0; i--) {
        gMenuResLists[i] = 0;
    }
    gMenuResLists[3] = gScreenRes03;
    gMenuResLists[7] = gScreenRes07;
    gMenuResLists[8] = gScreenRes08;
    gMenuResLists[27] = gScreenRes27;
    gMenuResLists[24] = gScreenRes24;
    gMenuResLists[38] = gScreenRes24;
    gMenuResLists[36] = gScreenRes36;
    gMenuResLists[30] = gScreenRes30;
    gMenuResLists[32] = gScreenRes32;
    gMenuResLists[34] = gScreenRes34;
    gMenuResLists[49] = gScreenRes49;
    gMenuResLists[10] = gScreenRes10;
    gMenuResLists[13] = gScreenRes10;
    gMenuResLists[14] = gScreenRes10;
    gMenuResLists[17] = gScreenRes10;
    gMenuResLists[18] = gScreenRes10;
    gMenuResLists[23] = gScreenRes10;
    gMenuResLists[28] = gScreenRes10;
    gMenuResLists[37] = gScreenRes10;
    for (i = 0, e = gMenuResTbl; i < 37; i++, e += 0x20) {
        *(u16*)(e) &= 0xFFF1;
    }
}

INCLUDE_RODATA("asm/ovl_f/nonmatchings/ovl_f", D_8005C618);

extern s32 gPicIds01[];
extern s32 gPicIds05[];
extern s32 gPicIds00[];
extern s32 gPicIds02[];
extern s32 gPicIds03[];
extern s32 gPicIds04[];
extern s32 gPicIds06[];
extern s32 gPicIds07[];
extern s32 gPicIds08[];
extern s32 gPicIds09[];
extern s32 gPicIds10[];
extern s32 gPicIds11[];
extern s32 gPicIds12[];
extern s32 gPicIds13[];
extern s32 gPicIds14[];
extern s32 gPicIds19[];
extern s32 gPicIds20[];
extern s32 gPicIds15[];
extern s32 gPicIds16[];
extern s32 gPicIds17[];
extern s32 gPicIds18[];
extern s32 gPicIds21[];
extern s32 gPicIds22[];
extern s32 gPicIds23[];

// Big-endian byte order (menu files)
// Порядок байтів big-endian (файли меню)
#define SWAP16(x) ((x) >> 8 | ((x) & 0xFF) << 8)
#define SWAP32(x) ((x) >> 24 | ((x) >> 8 & 0xFF00) | ((x) & 0xFF00) << 8 | (x) << 24)

// Texture page (tpage) of VRAM point q; mode — color depth bits
// Сторінка текстури (tpage) для точки q у VRAM; mode — біти глибини кольору
static inline u16 VramPos_Page(u16* q, s32 mode) {
    return (s16)(q[1] & 0x100) >> 4 | ((q[0] & 0x3FF) >> 6 | mode) | (q[1] & 0x200) << 2;
}

// The macros below work on the variables of MenuTex_Register: i, d, k, p, blk, q
// Макроси нижче працюють зі змінними MenuTex_Register: i, d, k, p, blk, q

// Finds image name in table gMenuTexIds from entry i on; i == 300 — none
// Шукає картинку name у таблиці gMenuTexIds від запису i; i == 300 — немає
#define TEX_FIND(name)                  \
    for (; i < 300; i++) {              \
        if (gMenuTexIds[i] == (name)) {  \
            break;                      \
        }                               \
    }

// Fills entry i of table gMenuTex for image name in block blk of file p (width and height are big-endian u16 at
// +8/+10): x = 0x200, y — VRAM row, flags fl
// Заповнює запис i таблиці gMenuTex для картинки name у блоці blk файлу p (ширина й висота — big-endian u16 на
// +8/+10): x = 0x200, y — рядок VRAM, прапорці fl
#define TEX_SET_BLK(name, fl, row)                  \
    if (i != 300) {                                 \
        d = (TexLoad*)(gMenuTex + i * 0x24);      \
        d->blk = blk;                               \
        d->file = *(u8* P32*)(p + 4);               \
        d->id = name;                               \
        d->flags = fl;                              \
        d->w = SWAP16(*(u16*)(blk + 8));            \
        d->h = SWAP16(*(u16*)(blk + 10));           \
        d->x = 0x200;                               \
        d->y = row;                                 \
    }

// Position, size, texture page and u/v of entry d for image name that is already in VRAM (rectangle from
// MenuPic_VramPos)
// Положення, розмір, сторінка текстури й u/v запису d для картинки name, що вже лежить у VRAM (прямокутник від
// MenuPic_VramPos)
#define TEX_SET_POS(name)                           \
    q = (u16*)MenuPic_VramPos(name, 0);             \
    d->tpage = VramPos_Page(q, 0x100);              \
    d->u = (s16)q[0] % 64;                          \
    d->v = (s16)q[1] % 256;                         \
    d->clut = 0;                                    \
    d->x = q[0];                                    \
    d->y = q[1];                                    \
    d->w = q[2];                                    \
    d->h = q[3];

// Registers n images tbl[0..n) that are already in VRAM
// Реєструє n картинок tbl[0..n), що вже лежать у VRAM
#define TEX_VRAM(tbl, n)                            \
    for (k = 0; k < (n); k++) {                     \
        i = 0;                                      \
        TEX_FIND(tbl[k])                            \
        if (i != 300) {                             \
            d = (TexLoad*)(gMenuTex + i * 0x24);  \
            d->blk = NULL;                          \
            d->file = NULL;                         \
            d->id = tbl[k];                         \
            d->flags = 0xC0200002;                  \
            TEX_SET_POS(tbl[k])                     \
        }                                           \
    }

// n images of file p (blocks follow each other, length — big-endian word +4) with names tbl[0..n)
// n картинок файлу p (блоки йдуть підряд, довжина — big-endian слово +4) з іменами tbl[0..n)
#define TEX_FILE(tbl, n, fl, row)                   \
    blk = *(u8* P32*)(p + 4);                       \
    for (k = 0; k < (n); k++) {                     \
        i = 0;                                      \
        if (k != 0) {                               \
            blk += SWAP32(*(u32*)(blk + 4));        \
        }                                           \
        TEX_FIND(tbl[k])                            \
        TEX_SET_BLK(tbl[k], fl, row)                \
    }

// Registers the images of menu file p (kind p[3]: 0..0x17) in texture table gMenuTex using the name lists D_800892xx;
// for some kinds adds images that are already in VRAM ('SPLH', gPicIds01, gPicIds05)
// Реєструє картинки файлу меню p (вид p[3]: 0..0x17) у таблиці текстур gMenuTex за списками імен D_800892xx; для
// деяких видів додає картинки, що вже лежать у VRAM ('SPLH', gPicIds01, gPicIds05)
void MenuTex_Register(u8* p) {
    s32 k;
    u8* blk;
    s32 i;
    s32 id;
    TexLoad* d;
    u16* q;

    switch (p[3]) {
    case 0:
        TEX_FILE(gPicIds00, 4, 0xD0200000, 0)
        i = 0;
        id = 0x484C5053; // 'SPLH'
        TEX_FIND(id)
        if (i != 300) {
            d = (TexLoad*)(gMenuTex + i * 0x24);
            d->id = id;
            d->blk = NULL;
            d->file = NULL;
            d->flags = 0xC0200002;
            TEX_SET_POS(id)
        }
        break;
    case 1:
        TEX_FILE(gPicIds01, 2, 0xD0200000, 0)
        break;
    case 2:
        TEX_FILE(gPicIds02, 4, 0xD0200000, 0)
        TEX_VRAM(gPicIds01, 2)
        break;
    case 3:
        TEX_FILE(gPicIds03, 1, 0xD0200000, 0)
        break;
    case 4:
        TEX_FILE(gPicIds04, 12, 0xD0200000, 0)
        TEX_VRAM(gPicIds05, 5)
        break;
    case 5:
        TEX_FILE(gPicIds06, 0x17, 0xD0800000, 0x1E0)
        break;
    case 6:
        blk = *(u8* P32*)(p + 4);
        i = 0;
        id = 0x524C5443; // 'CTLR'
        TEX_FIND(id)
        TEX_SET_BLK(id, 0xD0800000, 0x1E0)
        break;
    case 7:
        TEX_FILE(gPicIds07, 0xD, 0xD0400000, 0x100)
        break;
    case 8:
        TEX_FILE(gPicIds08, 8, 0xD0400000, 0x100)
        break;
    case 9:
        TEX_FILE(gPicIds09, 10, 0xD0400000, 0x100)
        break;
    case 10:
        TEX_FILE(gPicIds10, 10, 0xD0400000, 0x100)
        break;
    case 11:
        TEX_FILE(gPicIds11, 10, 0xD0400000, 0x100)
        break;
    case 12:
        TEX_FILE(gPicIds12, 10, 0xD0400000, 0x100)
        break;
    case 13:
        TEX_FILE(gPicIds13, 0x15, 0xD0400000, 0x100)
        break;
    case 14:
        TEX_FILE(gPicIds14, 6, 0xD0400000, 0x100)
        break;
    case 15:
        TEX_FILE(gPicIds15, 0xB, 0xD0400000, 0x100)
        break;
    case 16:
        TEX_FILE(gPicIds16, 5, 0xD0400000, 0x100)
        break;
    case 17:
        TEX_FILE(gPicIds17, 5, 0xD0400000, 0x100)
        break;
    case 18:
        TEX_FILE(gPicIds18, 5, 0xD0400000, 0x100)
        break;
    case 19:
        TEX_FILE(gPicIds19, 8, 0xD0400000, 0x100)
        break;
    case 20:
        TEX_FILE(gPicIds20, 6, 0xD0400000, 0x100)
        break;
    case 21:
        TEX_FILE(gPicIds21, 0xC, 0xD0400000, 0x100)
        break;
    case 22:
        TEX_FILE(gPicIds22, 0x39, 0xD0400000, 0x100)
        break;
    case 23:
        TEX_FILE(gPicIds23, 0x24, 0xD0400000, 0x100)
        break;
    }
}
#undef SWAP16
#undef SWAP32
#undef TEX_FILE

// The file of menu resource p has been read: closes it and hands the data on by resource type
// Файл ресурсу меню p прочитано: закриває його й передає дані далі за типом ресурсу
void MenuRes_Finish(s32 a, s32 b, u8* p) {
    if (*(u16*)(p) & 8) {
        File_CloseFd(*(s32*)(p + 0x18));
        *(s32*)(p + 0x18) = -1;
        *(u16*)(p) = (*(u16*)(p) | 4) & 0xFFF7;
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
        if (*(u16*)(p) & 0x400) {
            gMenuResLoaded[gNumMenuResLoaded++] = p;
        }
    }
}

// Menu resource from table gMenuResTbl (37 entries of 0x20 bytes)
// Ресурс меню з таблиці gMenuResTbl (37 записів по 0x20 байтів)
typedef struct {
    /* 0x00 */ u16 flags; // 1 — buffer not from the heap, 4 — loaded, 8 — loading, 0x100 — from the menu pool, 0x200 — wait, 0x1000 — permanent / 1 — буфер не з купи, 4 — завантажено, 8 — завантажується, 0x100 — з пулу меню, 0x200 — чекати, 0x1000 — постійний
    /* 0x02 */ u8 type;
    /* 0x03 */ u8 sub;
    /* 0x04 */ void* P32 data;
    /* 0x08 */ char name[0x10];
    /* 0x18 */ s32 fd;
    /* 0x1C */ u32 size;
} MenuResEnt;

extern s32 gPicIds05[];
extern s32 gPicIds04[];
extern s32 gPicIds08[];
extern s32 gPicIds14[];
extern s32 gPicIds22[];
extern s32 gPicIds23[];
void MenuStrm_Init(void);
s32 StrmCmd_Push(StreamReq* r);
// Clears bit 0x10000000 in the gMenuTex entries for images tbl[0..n) (if they are in gMenuTexIds); works on the
// variables of MenuRes_Load: k, j, d
// Знімає біт 0x10000000 із записів gMenuTex для картинок tbl[0..n) (якщо вони є в gMenuTexIds); працює зі змінними
// MenuRes_Load: k, j, d
#define TEX_UNHIDE(tbl, n)                     \
    for (k = 0; k < (n); k++) {                    \
        for (j = 0; j < 300; j++) {                \
            if (gMenuTexIds[j] == (tbl)[k]) {       \
                break;                             \
            }                                      \
        }                                          \
        if (j != 300) {                            \
            d = (TexLoad*)(gMenuTex + j * 0x24); \
            d->flags &= ~0x10000000;               \
        }                                          \
    }

// Loads resource i from gMenuResTbl (0 — number outside the table): nothing if it is already loaded or loading; type 5
// — menu sound (MenuStrm_Init), 6 — nothing; for type 2 (backgrounds), by subtype, first unhides the needed images and
// unloads the previous background (MS->bgMain / bgAlt). Opens «DATA\FE\<name>», takes a buffer from the menu pool (flag
// 0x100) or from the heap and queues an asynchronous read with callback MenuRes_Finish; with flag 0x200 or b waits for
// the CD
// Завантажує ресурс i з gMenuResTbl (0 — номер поза таблицею): нічого, якщо він уже завантажений чи завантажується; тип
// 5 — звук меню (MenuStrm_Init), 6 — нічого; для типу 2 (фони) за підтипом спершу відкриває потрібні картинки й
// вивантажує попередній фон (MS->bgMain / bgAlt). Відкриває «DATA\FE\<ім'я>», бере буфер із пулу меню (прапорець 0x100)
// чи з купи й ставить асинхронне читання з колбеком MenuRes_Finish; з прапорцем 0x200 чи b чекає CD
s32 MenuRes_Load(s16 i, s32 b) {
    StreamReq q;
    char path[0x80];
    MenuResEnt* e;
    s32 r = 1;
    s32 size = 0;
    s32 fd;
    s32 res;
    s32 k; s32 j; TexLoad* d;

    if (i < 37) {
        e = &((MenuResEnt*)gMenuResTbl)[i];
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
                            TEX_UNHIDE(gPicIds23, 0x24);
                            MenuRes_Unload(0xF, 1);
                        } else if (MS->bgMain == 4) {
                            TEX_UNHIDE(gPicIds05, 5);
                            TEX_UNHIDE(gPicIds04, 0xC);
                            MenuRes_Unload(8, 1);
                        }
                        MS->bgMain = 0x16;
                        size = 250000;
                        break;
                    case 0x17:
                        if (MS->bgMain == 0x16) {
                            TEX_UNHIDE(gPicIds22, 0x39);
                            MenuRes_Unload(0x10, 1);
                        } else if (MS->bgMain == 4) {
                            TEX_UNHIDE(gPicIds05, 5);
                            TEX_UNHIDE(gPicIds04, 0xC);
                            MenuRes_Unload(8, 1);
                        }
                        MS->bgMain = 0x17;
                        size = 250000;
                        break;
                    case 4:
                        if (MS->bgMain == 0x16) {
                            TEX_UNHIDE(gPicIds22, 0x39);
                            MenuRes_Unload(0x10, 1);
                        } else if (MS->bgMain == 0x17) {
                            TEX_UNHIDE(gPicIds23, 0x24);
                            MenuRes_Unload(0xF, 1);
                        }
                        MS->bgMain = 4;
                        size = 250000;
                        break;
                    case 8:
                        if (MS->bgAlt == 0xE) {
                            TEX_UNHIDE(gPicIds14, 6);
                            MenuRes_Unload(0x13, 1);
                        }
                        MS->bgAlt = 8;
                        size = 50000;
                        break;
                    case 0xE:
                        if (MS->bgAlt == 8) {
                            TEX_UNHIDE(gPicIds08, 8);
                            MenuRes_Unload(0xC, 1);
                        }
                        MS->bgAlt = 0xE;
                        size = 50000;
                        break;
                }
                break;
        }
        sprintf(path, "%s%s", gPathLoadScreens, e->name);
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
        q.arg0 = 0;
        q.buf = e->data;
        q.arg2 = (s32)e;
        q.cb = (void (*)(s32, s32, s32))MenuRes_Finish;
        q.size = e->size;
        e->flags |= 8;
        res = StrmCmd_Push(&q);
        if (res == -100) {
            if (Cd_WaitIdle(2) != 0) {
                gMenuIdleFrames = 0;
                e->flags &= ~8;
                goto end;
            }
            if (StrmCmd_Push(&q) == res) {
                e->flags &= ~8;
                goto end;
            }
        }
        if ((e->flags & 0x200) || b != 0) {
            Cd_WaitIdle(2);
            gMenuIdleFrames = 0;
        }
    } else {
        r = 0;
    }
end:
    return r;
}

// Loads the resources of a list that ends with -1; 0 — one of them is not ready
// Завантажує ресурси зі списку, що закінчується на -1; 0 — один із них не готовий
s32 MenuRes_LoadList(s16* list, s32 b) {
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
    gFonts[gMenuFontSlots[n]].file = NULL;
    Font_Free(gMenuFontSlots[n]);
    gMenuFontSlots[n] = -1;
}

// Unloads resource i from gMenuResTbl (permanent ones, with flag 0x1000, only when force): waits for the CD, closes the
// file, frees the buffer and, depending on the type, resets the font, string table, menu music or stream. Returns 1
// Вивантажує ресурс i з gMenuResTbl (постійні, з прапорцем 0x1000, — лише коли force): чекає CD, закриває файл,
// звільняє буфер і залежно від типу скидає шрифт, таблицю рядків, музику меню чи потік. Повертає 1
s32 MenuRes_Unload(s16 i, s32 force) {
    MenuResEnt* e;

    if (i < 37) {
        e = &((MenuResEnt*)gMenuResTbl)[i];
        if (force != 0 || !(e->flags & 0x1000)) {
            Cd_WaitIdle(2);
            gMenuIdleFrames = 0;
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
                gStrTbl = NULL;
                Font_FreeStrings();
                break;
            }
        }
    }
    return 1;
}

// Unloads the resources of a list that ends with -1
// Вивантажує ресурси зі списку, що закінчується на -1
s32 MenuRes_UnloadList(s16* list) {
    s32 r = 1;

    while (*list != -1 && r != 0) {
        r = MenuRes_Unload(*list, 0);
        list++;
    }
    return r;
}

// Cancels the reads and unloads all menu resources
// Скасовує читання й вивантажує всі ресурси меню
void MenuRes_UnloadAll(void) {
    s32 i;

    Stream_Cancel(2);
    for (i = 0; i < 37; i++) {
        MenuRes_Unload(i, 1);
    }
    gMenuInputLock = 0;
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

// Background texture slot cur: if it holds neither find nor name, looks up find in gMenuTexIds and queues the entry
// under name name
// Слот cur текстури фону: якщо в ньому ні find, ні name, шукає find у gMenuTexIds і ставить запис у чергу під іменем
// name
#define TEX_FIND(cur, find, name)                                   \
    if ((cur) != (find) && (cur) != (name)) {                       \
        for (i = 0; i < 300; i++) {                                 \
            if (gMenuTexIds[i] == (find)) {                          \
                break;                                              \
            }                                                       \
        }                                                           \
        if (i != 300) {                                             \
            e = (u32*)(gMenuTex + i * 0x24);                      \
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
                if (gMenuTexIds[i] == 0x524C3242) {
                    break;
                }
            }
            if (i != 300) {
                e = (u32*)(gMenuTex + i * 0x24);
                *e &= ~0x20000000;
                r = AnimTex_Enqueue((TexLoad*)e, 0x524C3242);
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
// bit, if not yet marked 0x20000000, — queues to gTexUploads (kind 4, coordinates from MenuPic_VramPos, while there is
// room), marks 0x20000002 and computes tpage/u/v/clut in p+0x18..0x1E; returns 1. With 0x40000000 without the top bit —
// queue gTexLoads (kind 3), returns 0. Otherwise, if not yet marked 0x20000000, — AnimTex_Upload; returns 1
// Текстура примітиву p за прапорцями слова 0. Без 0x10000000 — нічого, повертає 0. З 0x40000000 і старшим бітом, якщо
// ще не позначено 0x20000000, — ставить у чергу gTexUploads (вид 4, координати з MenuPic_VramPos, поки є місце),
// позначає 0x20000002 і рахує tpage/u/v/clut у p+0x18..0x1E; повертає 1. З 0x40000000 без старшого біта — черга
// gTexLoads (вид 3), повертає 0. Інакше, якщо ще не позначено 0x20000000, — AnimTex_Upload; повертає 1
s32 AnimTex_Enqueue(TexLoad* p, s32 a) {
    s32 r = 1;
    u32 fl = p->flags;
    s16* xy;

    if (!(fl & 0x10000000)) {
        r = 0;
    } else if (fl & 0x40000000) {
        if ((s32)fl < 0) {
            if (!(fl & 0x20000000)) {
                xy = MenuPic_VramPos(a, 0);
                if (gNumTexUploads < 6) {
                    gTexUploads[gNumTexUploads].id = *(s32*)((u8*)p + 4);
                    gTexUploads[gNumTexUploads].kind = 4;
                    gTexUploads[gNumTexUploads].active = r;
                    gTexUploads[gNumTexUploads].frame = 0;
                    gTexUploads[gNumTexUploads].x = xy[0];
                    gTexUploads[gNumTexUploads].y = xy[1];
                    gNumTexUploads++;
                }
                p->flags |= 0x20000002;
                p->tpage = 0x100 | (s16)(xy[1] & 0x100) >> 4 | (xy[0] & 0x3FF) >> 6 | (xy[1] & 0x200) << 2;
                p->u = xy[0] % 64;
                p->v = xy[1] % 256;
                p->clut = 0;
            }
        } else {
            xy = MenuPic_VramPos(a, 0);
            if (gNumTexLoads < 6) {
                gTexLoads[gNumTexLoads].id = *(s32*)((u8*)p + 4);
                gTexLoads[gNumTexLoads].kind = 3;
                gTexLoads[gNumTexLoads].active = r;
                gTexLoads[gNumTexLoads].frame = 0;
                gTexLoads[gNumTexLoads].x = xy[0];
                gTexLoads[gNumTexLoads].y = xy[1];
                gNumTexLoads++;
            }
            r = 0;
        }
    } else if (!(fl & 0x20000000)) {
        AnimTex_Upload(p);
    }
    return r;
}

// No menu textures are loaded
// Жодної текстури меню не завантажено
void MenuTex_ResetState(void) {
    Mem_Set8(gMenuTexState, 0, 0x20);
}

// Whether texture id is one of the eight listed («SHAS», «SCAS», «JBAS»…)
// Чи належить текстура id до восьми перелічених («SHAS», «SCAS», «JBAS»…)
s32 MenuTex_IsShadow(u32 id) {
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

extern s16 gPicPos00[];
extern s16 gPicPos01[];
extern s16 gPicPos04[];
extern s16 gPicPos05[];
extern s16 gPicPos02[];
extern s16 gPicPos03[];
extern s16 gPicPos06[];
extern s16 gPicPos07[];
extern s16 gPicPos08[];
extern s16 gPicPos09[];
extern s16 gPicPos16[];
extern s16 gPicPos10[];
extern s16 gPicPos33[];
extern s16 gPicPos17[];
extern s16 gPicPos18[];
extern s16 gPicPos19[];
extern s16 gPicPos20[];
extern s16 gPicPos21[];
extern s16 gPicPos22[];
extern s16 gPicPos11[];
extern s16 gPicPos12[];
extern s16 gPicPos13[];
extern s16 gPicPos14[];
extern s16 gPicPos15[];
extern s16 gPicPos23[];
extern s16 gPicPos24[];
extern s16 gPicPos25[];
extern s16 gPicPos26[];
extern s16 gPicPos27[];
extern s16 gPicPos28[];
extern s16 gPicPos29[];
extern s16 gPicPos30[];
extern s16 gPicPos31[];
extern s16 gPicPos32[];

// VRAM coordinates of image id (s16 entry) from tables gPicPos00-gPicPos32; unknown id - NULL. Ids are four ASCII
// characters. The images of gPicPos33 come in families: ES01-ES06, characters and bikes by letter (SPA1, CRB2,
// KAF3...), logos (*LG), numbered series (SP01, FS10...) and the rest
// Координати картинки id у VRAM (запис s16) з таблиць gPicPos00-gPicPos32; невідомий id - NULL. Номери - чотири
// символи ASCII. Картинки gPicPos33 ідуть родинами: ES01-ES06, персонажі й мотоцикли за літерою (SPA1, CRB2, KAF3...),
// логотипи (*LG), нумеровані серії (SP01, FS10...) і решта
s16* MenuPic_VramPos(s32 a, s32 b) {
    s16* r = NULL;

    switch ((u32)a) {
    case 0x4E4E5442:
        r = gPicPos00;
        break;
    case 0x484E5442:
        r = gPicPos01;
        break;
    case 0x57414C42:
        r = gPicPos02;
        break;
    case 0x57415242:
        r = gPicPos03;
        break;
    case 0x4E544253:
        r = gPicPos04;
        break;
    case 0x48544253:
        r = gPicPos05;
        break;
    case 0x57524155:
        r = gPicPos06;
        break;
    case 0x57524144:
        r = gPicPos07;
        break;
    case 0x5752414C:
        r = gPicPos08;
        break;
    case 0x57524152:
        r = gPicPos09;
        break;
    case 0x31304744:
    case 0x31304E41:
    case 0x31434142:
    case 0x32304744:
    case 0x32304E41:
    case 0x32434142:
    case 0x33304744:
    case 0x484C5053:
        r = gPicPos10;
        break;
    case 0x4C553242:
    case 0x4C554742:
    case 0x4C55474C:
        r = gPicPos11;
        break;
    case 0x52553144:
    case 0x52553153:
    case 0x52553242:
    case 0x52553244:
    case 0x52553253:
    case 0x52553344:
    case 0x52554742:
    case 0x5255474C:
        r = gPicPos12;
        break;
    case 0x4B485344:
    case 0x4C4C3242:
    case 0x4C4C4742:
    case 0x4C4C474C:
    case 0x4C544744:
        r = gPicPos13;
        break;
    case 0x524C3144:
    case 0x524C3153:
    case 0x524C3244:
    case 0x524C3253:
    case 0x524C3344:
    case 0x524C4742:
    case 0x524C474C:
        r = gPicPos14;
        break;
    case 0x524C3242:
        r = gPicPos15;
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
        r = gPicPos16;
        break;
    case 0x45525153:
        r = gPicPos17;
        break;
    case 0x47495254:
        r = gPicPos18;
        break;
    case 0x4C435243:
        r = gPicPos19;
        break;
    case 0x585F504A:
        r = gPicPos20;
        break;
    case 0x4455504A:
        r = gPicPos21;
        break;
    case 0x524C504A:
        r = gPicPos22;
        break;
    case 0x4B48434E:
        r = gPicPos23;
        break;
    case 0x42554C43:
        r = gPicPos24;
        break;
    case 0x444F4F57:
        r = gPicPos25;
        break;
    case 0x52414243:
        r = gPicPos26;
        break;
    case 0x4E414843:
        r = gPicPos27;
        break;
    case 0x45504950:
        r = gPicPos28;
        break;
    case 0x444F5250:
        r = gPicPos29;
        break;
    case 0x4E555453:
        r = gPicPos30;
        break;
    case 0x59525053:
        r = gPicPos31;
        break;
    case 0x4F4C4148:
        r = gPicPos32;
        break;
    case 0x31305345:
    case 0x32305345:
    case 0x33305345:
    case 0x34305345:
    case 0x35305345:
    case 0x36305345:
        r = gPicPos33;
        break;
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
    case 0x33415053:
    case 0x33415243:
    case 0x33425053:
    case 0x33425243:
    case 0x3346414B:
    case 0x33504F43:
    case 0x33534544:
    case 0x33535053:
    case 0x33535243:
        r = gPicPos33;
        break;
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
        r = gPicPos33;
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
        r = gPicPos33;
        break;
    case 0x414B4C4A:
    case 0x44474E47:
    case 0x4B474E47:
    case 0x504C424A:
    case 0x504C5444:
    case 0x504C5447:
    case 0x53444C4A:
        r = gPicPos33;
        break;
    }
    return r;
}

extern s32 gRankPointsA[];
extern s32 gRankPointsB[];
extern s32 gRankPointsC[];
extern s32 gNitroPack[]; // nitro pack by level («Nitro Pack!»; subtracted on «Lost Nitros!») / пакет нітро за рівнем («Nitro Pack!»; віднімається в разі «Lost Nitros!»)
extern s32 gNitroPack2[]; // second pack size / другий розмір пакета
extern s32 gNitroMinStock[]; // minimum stock at the level / мінімум запасу на рівні
extern s32 gNitroLowBonus[]; // extra if stock < 2 / добавка, якщо запас < 2
extern s32 gNitroCap[]; // stock limit («Nitro topped off!») / межа запасу («Nitro topped off!»)
extern s32 gAwardAdd1[];
extern s32 gAwardAdd2[];
extern s32 gAwardMax[];
extern s32 gBonusMulA[];
extern s32 gBonusMulB[];
extern s32 gBonusMulC[];
extern s32 gBonusLossMul[];
extern s32 gRankBonus[][6];
extern s32 gPlaceBonusA[];
extern s32 gPlaceBonusB[];
extern s32 gPlaceBonusC[];
extern s32 gPlaceBonusD[];
extern s32 gAwardItems1[][6];
extern s32 gAwardItems2[][6];
extern s32 gAwardItems3[][6];
extern s32 gAwardItems4[][6];
extern s32 gPicIds09[];
extern s32 gPicIds10[];
extern s32 gPicIds11[];
extern s32 gPicIds12[];
extern s32 gPicIds15[];
extern s32 gPicIds18[];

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

// Raises level ENT (4 bits of rec.d) by ADD[gSave.rank], no higher than gAwardMax[gSave.rank]; *out — the line (0x5F8 —
// new, 0x63A — upgraded, 0x63B — already maximum). ENT is the item number
// Підвищує рівень ENT (4 біти rec.d) на ADD[gSave.rank], не вище gAwardMax[gSave.rank]; *out — репліка (0x5F8 — нове,
// 0x63A — покращено, 0x63B — уже найвищий). ENT — номер предмета
#define UPGRADE(ENT, ADD, SUB)                                                                                         \
    {                                                                                                                  \
        v = NIB(ENT);                                                                                                  \
        v += ADD[gSave.rank];                                                                                          \
        if (v > gAwardMax[gSave.rank]) {                                                                              \
            v = gAwardMax[gSave.rank];                                                                                \
            *out = 0x63B;                                                                                              \
        } else if (v - SUB[gSave.rank] > 0) {                                                                          \
            *out = 0x63A;                                                                                              \
        } else {                                                                                                       \
            *out = 0x5F8;                                                                                              \
        }                                                                                                              \
        ME->rec.d &= ~(0xF << (ENT * 4));                                                                              \
        ME->rec.d |= (v & 0xF) << (ENT * 4);                                                                           \
        if (ME->rec.b == ENT) {                                                                                        \
            ME->rec.c = v;                                                                                             \
        }                                                                                                              \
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
    u32 line;
    s32 variant;
    u8* cnt;
    s16* out;
    s32 v;
    s32 rnd;

    ret = 10;
    mode = 0;
    upg = 0;
    cop = 0;
    maxed = 0;
    cnt = ME->tally;
    gSave.unk2C[0] = cnt[1];
    gSave.unk2C[1] = cnt[5];
    for (i = 0; i < 1; i++) {
        if (!HAS(i) && i < 8 && (((u32)ME->rec.d >> (i * 4)) & 0xF)) {
            ME->rec.d &= ~(0xF << (i * 4));
        }
    }
    ME->rec.a = gRacerProfiles[0].rec.a;
    ME->rec.b = gRacerProfiles[0].rec.b;
    ME->rec.c = gRacerProfiles[0].rec.c;
    ME->rec.d = gRacerProfiles[0].rec.d;
    for (i = 0; i < 16; i++) {
        gSave.rec[i].a = gRacerProfiles[i + 2].rec.a;
        gSave.rec[i].b = gRacerProfiles[i + 2].rec.b;
        gSave.rec[i].c = gRacerProfiles[i + 2].rec.c;
        gSave.rec[i].d = gRacerProfiles[i + 2].rec.d;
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
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xF8:
        res = 1;
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xF9:
        res = 1;
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xFA:
        res = 2;
        MS->bonus[0] = gPlaceBonusD[gSave.rank];
        gSave.losses++;
        break;
    case 0xFC:
    case 0xFD:
    case 0xFF:
        res = 4;
        MS->bonus[0] = gPlaceBonusB[gSave.rank];
        gSave.wrecked++;
        break;
    case 0xFE:
        res = 3;
        MS->bonus[0] = gPlaceBonusC[gSave.rank];
        gSave.busted++;
        break;
    case 1:
        res = 1;
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 2:
        res = 1;
        MS->bonus[0] = gRankBonus[1][gSave.rank];
        gSave.wins[1]++;
        COURSE_QUALIFY();
        break;
    case 3:
        res = 1;
        MS->bonus[0] = gRankBonus[2][gSave.rank];
        gSave.wins[2]++;
        COURSE_QUALIFY();
        break;
    case 4 ... 16:
        res = 2;
        MS->bonus[0] = gRankBonus[ME->place - 1][gSave.rank];
        gSave.losses++;
        break;
    default:
        res = 2;
        MS->bonus[0] = gPlaceBonusA[gSave.rank];
        gSave.losses++;
        break;
    }
    rnd = Rand_Next() % 9;
    MS->bonus[0] += rnd;
    rnd = Rand_Next() % 9;
    MS->bonus[1] = (cnt[1] - gBonusLossMul[gSave.rank] * cnt[5]) * gBonusMulA[gSave.rank] +
                   (cnt[0] - gBonusLossMul[gSave.rank] * cnt[4]) * gBonusMulB[gSave.rank] +
                   (*(u16*)&cnt[2] - gBonusLossMul[gSave.rank] * *(u16*)&cnt[6]) * gBonusMulC[gSave.rank] + rnd;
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
    } else if (r >= gRankPointsC[gSave.rank]) {
        if (res == 1) {
            mode = 1;
            upg = 1;
            cop = 0;
        } else {
            mode = 1;
            upg = 0;
            cop = 0;
        }
    } else if (r >= gRankPointsB[gSave.rank]) {
        if (ME->place < 10) {
            mode = 1;
            upg = 0;
            cop = 0;
            gSave.awardStep++;
        } else {
            mode = 0;
            upg = 0;
            cop = 1;
        }
    } else if (r >= gRankPointsA[gSave.rank] && ME->place <= 10) {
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
            if (!HAS(gAwardItems1[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << gAwardItems1[ME->gang][gSave.rank];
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
            if (!HAS(gAwardItems2[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << gAwardItems2[ME->gang][gSave.rank];
                *out = 0x5F7;
                break;
            }
            gSave.awardStep++;
        case 6:
        case 7:
            if (ME->nitroStock > gNitroCap[gSave.rank]) {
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
            if (gAwardItems1[ME->gang][gSave.rank] < 6) {
                if (!HAS(gAwardItems1[ME->gang][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems1[ME->gang][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems1[ME->gang][gSave.rank], gAwardAdd2, gAwardAdd2);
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
            if (gAwardItems1[ME->gang][gSave.rank] < 6) {
                if (!HAS(gAwardItems2[ME->gang][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems2[ME->gang][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems2[ME->gang][gSave.rank], gAwardAdd1, gAwardAdd1);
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
            if (!HAS(gAwardItems4[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << gAwardItems4[ME->gang][gSave.rank];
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
            if (gAwardItems2[ME->gang][gSave.rank] < 6) {
                if (!HAS(gAwardItems3[ME->gang][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems3[ME->gang][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems3[ME->gang][gSave.rank], gAwardAdd1, gAwardAdd1);
                }
            } else if (ME->nitroStock > gNitroCap[gSave.rank]) {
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
            if (gAwardItems1[ME->gang][gSave.rank] < 6) {
                if (!HAS(gAwardItems1[ME->gang][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems1[ME->gang][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems1[ME->gang][gSave.rank], gAwardAdd2, gAwardAdd2);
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
            if (gAwardItems1[ME->gang][gSave.rank] < 6) {
                if (!HAS(gAwardItems2[ME->gang][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems2[ME->gang][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems2[ME->gang][gSave.rank], gAwardAdd1, gAwardAdd1);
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
                if (!HAS(gAwardItems1[1][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems1[1][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems1[1][gSave.rank], gAwardAdd1, gAwardAdd1);
                }
            } else {
                if (!HAS(gAwardItems1[0][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems1[0][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems1[0][gSave.rank], gAwardAdd1, gAwardAdd1);
                }
            }
            break;
        case 6:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
            gSave.awardStep++;
        case 7:
            if (gAwardItems2[ME->gang][gSave.rank] < 6) {
                if (!HAS(gAwardItems3[ME->gang][gSave.rank])) {
                    ME->rec.a |= 1 << gAwardItems3[ME->gang][gSave.rank];
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems3[ME->gang][gSave.rank], gAwardAdd2, gAwardAdd1);
                }
            } else if (ME->nitroStock > gNitroCap[gSave.rank]) {
                ME->nitroStock++;
                *out = 0x635;
            } else {
                ME->nitroStock++;
                *out = 0x5F9;
                gSave.awardStep++;
            }
            break;
        }
    }
    // Move to the next level when all level flags are collected; otherwise a line for the 3rd or 6th win
    // Перехід на наступний рівень, коли зібрано всі прапорці рівня; інакше репліка за 3-ю або 6-ю перемогою
    switch (gSave.rank) {
    default:
    case 0:
        if (Progress_AllCoursesWon(1, 9)) {
            ret = 0xB;
            gSave.rank++;
            MenuRes_Load(9, 1);
            MS->line = 0x3430424A; // "JB04"
            line = Rand_Next() & 3;
            MS->msg = line + 0x4A6;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                line = Rand_Next() & 3;
                MS->msg = line + 0x48E;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                line = Rand_Next() & 3;
                MS->msg = line + 0x49A;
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
            line = Rand_Next() & 3;
            MS->msg = line + 0x4AA;
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x32305450; // "PT02"
            line = Rand_Next() & 3;
            MS->msg = line + 0x4AE;
        }
        break;
    case 2:
        if (Progress_AllCoursesWon(10, 0x12)) {
            ret = 0xF;
            gSave.rank++;
            MenuRes_Load(9, 1);
            MS->line = 0x3130424A; // "JB01"
            line = Rand_Next() & 3;
            MS->msg = line + 0x4B2;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                line = Rand_Next() & 3;
                MS->msg = line + 0x492;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                line = Rand_Next() & 3;
                MS->msg = line + 0x49E;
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
            line = Rand_Next() & 3;
            MS->msg = line + 0x4B6;
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x32305053; // "SP02"
            line = Rand_Next() & 3;
            MS->msg = line + 0x4BA;
        }
        break;
    case 4:
        if (Progress_AllCoursesWon(0x13, 0x1B)) {
            ret = 0x13;
            gSave.rank++;
            gSave.optFlags |= 0x10;
            MenuRes_Load(9, 1);
            MS->line = 0x3230424A; // "JB02"
            line = Rand_Next() & 3;
            MS->msg = line + 0x4BE;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                line = Rand_Next() & 3;
                MS->msg = line + 0x496;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                line = Rand_Next() & 3;
                MS->msg = line + 0x4A2;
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
            line = Rand_Next() & 3;
            MS->msg = line + 0x4C2;
        }
        break;
    }
    // Regular line by result, if there is no special one; the lines of one speaker go by four variants
    // Звичайна репліка за результатом, якщо особливої немає; на кожну фразу чотири варіанти
    if (MS->msg == 0) {
        switch (res) {
        case 1:
            if (ME->gang == 0) {
                MenuRes_Load(0x1A, 1);
                line = Rand_Next() & 7;
                if (line >= 3) {
                    line = Rand_Next() & 7;
                }
                MS->line = gPicIds09[line];
                variant = Rand_Next() & 3;
                if (line < 3) {
                    MS->msg = line * 4 + 0x462 + variant;
                } else {
                    MS->msg = (line - 3) * 4 + 0x47A + variant;
                }
            } else {
                MenuRes_Load(0x1B, 1);
                line = Rand_Next() & 7;
                if (line >= 3) {
                    line = Rand_Next() & 7;
                }
                MS->line = gPicIds10[line];
                variant = Rand_Next() & 3;
                if (line < 3) {
                    MS->msg = line * 4 + 0x46E + variant;
                } else {
                    MS->msg = (line - 3) * 4 + 0x47A + variant;
                }
            }
            break;
        case 2:
        default:
            if (ME->gang == 0) {
                MenuRes_Load(0x1C, 1);
                line = Rand_Next() % 10;
                if (line >= 5) {
                    line = Rand_Next() % 10;
                }
                MS->line = gPicIds11[line];
                variant = Rand_Next() & 3;
                if (line < 3) {
                    MS->msg = line * 4 + 0x4C6 + variant;
                } else if (line < 5) {
                    MS->msg = (line - 3) * 4 + 0x4DE + variant;
                    if (ME->nitroStock < 2 && variant == 0) {
                        ME->nitroStock += gNitroLowBonus[gSave.rank];
                    }
                } else {
                    MS->msg = (line - 5) * 4 + 0x4E6 + variant;
                }
            } else {
                MenuRes_Load(0x1D, 1);
                line = Rand_Next() % 10;
                if (line >= 5) {
                    line = Rand_Next() % 10;
                }
                MS->line = gPicIds12[line];
                variant = Rand_Next() & 3;
                if (line < 3) {
                    MS->msg = line * 4 + 0x4D2 + variant;
                } else if (line < 5) {
                    MS->msg = (line - 3) * 4 + 0x4DE + variant;
                    if (ME->nitroStock < 2 && variant == 0) {
                        ME->nitroStock += gNitroLowBonus[gSave.rank];
                    }
                } else {
                    MS->msg = (line - 5) * 4 + 0x4E6 + variant;
                }
            }
            break;
        case 3:
            MenuRes_Load(0x14, 1);
            line = Rand_Next() % 11;
            MS->line = gPicIds15[line];
            variant = Rand_Next() & 3;
            MS->msg = line * 4 + 0x522 + variant;
            break;
        case 4:
            MenuRes_Load(0x17, 1);
            line = Rand_Next() % 5;
            MS->line = gPicIds18[line];
            variant = Rand_Next() & 3;
            MS->msg = line * 4 + 0x4FA + variant;
            break;
        }
    }
    switch (res) {
    case 1:
        MS->resultTag = 0x524E4E57; // "WNNR"
        break;
    case 2:
    default:
        MS->resultTag = 0x52534F4C; // "LOSR"
        break;
    case 3:
        MS->resultTag = 0x44545342; // "BSTD"
        break;
    case 4:
        MS->resultTag = 0x444B5257; // "WRKD"
        break;
    }
    return ret;
}
#undef COURSE_QUALIFY
#undef ME
#undef HAS
#undef NIB
#undef UPGRADE

extern s32 gPicIds15[];
extern s32 gPicIds16[];
extern s32 gPicIds17[];
extern s32 gPicIds18[];

// Race summary of the first player: copies the results (gRacerProfiles → gPlayerRecs, bytes +0x19/+0x1D of both players
// to gSave), by place (250 — «LOSR», 251–253 and 255 — «WRKD», 254 — «BSTD», 1–3 — «WNNR» with the track mark in the
// bits of gSave.coursesWon) updates a counter, sets the tag (+0xB0), a random line (+0xAC, +0x1C) and sound
// MenuRes_Load. Then, if all tracks of the level are won (Progress_AllCoursesWon), moves to the next level. Returns
// 0x25, and after the last level — 0x15
// Note on the form: the random part of the line is separate in u32 n — mixing signed k*4 + C with unsigned n keeps GCC
// from moving the constant to n (addiu on k*4 in s0, as in the original)
// Підсумок гонки першого гравця: копіює результати (gRacerProfiles → gPlayerRecs, байти +0x19/+0x1D обох гравців у
// gSave), за місцем (250 — «LOSR», 251–253 і 255 — «WRKD», 254 — «BSTD», 1–3 — «WNNR» з позначкою траси в бітах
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
    p = gPlayerRecs[1].tally;
    t->unk3C[0] = p[1];
    t->unk3C[1] = p[5];
    p = gPlayerRecs[0].tally;
    t->unk2C[0] = p[1];
    t->unk2C[1] = p[5];
    gPlayerRecs[0].rec.a = gRacerProfiles[0].rec.a;
    gPlayerRecs[0].rec.b = gRacerProfiles[0].rec.b;
    gPlayerRecs[0].rec.c = gRacerProfiles[0].rec.c;
    gPlayerRecs[0].rec.d = gRacerProfiles[0].rec.d;
    gPlayerRecs[1].rec.a = gRacerProfiles[1].rec.a;
    gPlayerRecs[1].rec.b = gRacerProfiles[1].rec.b;
    gPlayerRecs[1].rec.c = gRacerProfiles[1].rec.c;
    gPlayerRecs[1].rec.d = gRacerProfiles[1].rec.d;
    Rand_Seed((GetRCnt(0xF2000002) & 0xFF) * 3305 >> 6);
    switch (gPlayerRecs[0].place) {
    case 250: {
        SaveData* c = &gSave;
        MenuState* m = &gMenuState;

        c->losses++;
        m->resultTag = 0x52534F4C;
        MenuRes_Load(0x15, 1);
        k = Rand_Next() % 5;
        m->line = gPicIds16[k];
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
        m->line = gPicIds18[k];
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
        m->line = gPicIds15[k];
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
            m->line = gPicIds17[k];
            n = Rand_Next() & 3;
            m->msg = k * 4 + 0x47A + n;
        } else {
            g->resultTag = 0x52534F4C;
            t->losses++;
            MenuRes_Load(0x15, 1);
            k = Rand_Next() % 5;
            g->line = gPicIds16[k];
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

extern s32 gPicIds20[];
extern s32 gPicIds19[];
extern s32 gPicIds18[];
s32 Level_IsOdd(s32 k);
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
    u8* q = gPlayerRecs[0].tally;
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
    e->rec.a = gRacerProfiles[0].rec.a;
    e->rec.b = gRacerProfiles[0].rec.b;
    e->rec.c = gRacerProfiles[0].rec.c;
    e->rec.d = gRacerProfiles[0].rec.d;
    switch (e->place) {
    case 0xFA: {
        SaveData* t = &gSave;
        MenuState* g;

        g = MS;
        g->resultTag = 0x52534F4C;
        t->losses++;
        MenuRes_Load(0x19, 1);
        g->line = gPicIds20[(s8)(t->fugitive % 6)];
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
        g->line = gPicIds19[(s8)(t->fugitive % 6)];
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
        if (Level_IsOdd(t->fugitive) != 1) {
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

            g->line = gPicIds18[k];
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
} CourseRec;

// Whether v is less than field 0xA8 of entry k − 0x38 in gTrackRecords (entries of 0xB0 bytes)
// Чи v менше за поле 0xA8 запису k − 0x38 у gTrackRecords (записи по 0xB0 байтів)
s32 Rec_BelowLimit(s32 k, s32 v) {
    k -= 0x38;
    return v < ((CourseRec*)gTrackRecords)[k].unkA8;
}

// Whether k is an odd number in 1..17 (0 for other values).
// Чи k — непарне число з 1..17 (для решти значень 0).
s32 Level_IsOdd(s32 k) {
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

void MenuSnd_LoadBank(void);
s32 StrmCmd_Push(StreamReq* r);

// Prepares menu sound: two 16 KB stream buffers, an asynchronous read of sound bank «FrontEnd.VUK» (0xF0DC bytes) into
// gMovieBuf with callback MenuSnd_LoadBank that loads the bank, and the open music album «FEAlbum.alb»; counterpart of
// MenuStrm_Free
// Готує звук меню: два буфери потоку по 16 КБ, асинхронне читання звукового банку «FrontEnd.VUK» (0xF0DC байтів) у
// gMovieBuf з колбеком MenuSnd_LoadBank, що завантажує банк, і відкритий альбом музики «FEAlbum.alb»; пара до
// MenuStrm_Free
void MenuStrm_Init(void) {
    StreamReq q;

    Snd_ResetVoices();
    gMenuStrmBufs[0] = Mem_Alloc(0x4000, 0);
    gMenuStrmBufs[1] = Mem_Alloc(0x4000, 0);
    gFrontEndFd = File_OpenOnDevice("DATA\\FrontEnd.VUK", gFileDevice);
    gMovieHdr = Mem_Alloc(0x13C, 0);
    gMenuSndBank = -1;
    q.kind = 0x200;
    q.fd = gFrontEndFd;
    q.pos = 0;
    q.arg0 = 0;
    q.buf = (void*)(u32)gMovieBuf;
    q.arg2 = 0;
    q.cb = (void (*)(s32, s32, s32))MenuSnd_LoadBank;
    q.size = 0xF0DC;
    if (StrmCmd_Push(&q) == -100) {
        Cd_WaitIdle(2);
        StrmCmd_Push(&q);
    }
    gMenuMusic[7] = File_OpenOnDevice("DATA\\FEAlbum.alb", gFileDevice);
    gMenuMusic[0] = -1;
    Snd_SetReverb(0);
    gMenuSndHandle = 0;
    Sfx_Pause(0);
    gMenuStrmPlaying = 0;
}

// Uploads the menu sound bank to the SPU
// Вивантажує банк звуків меню в SPU
void MenuSnd_LoadBank(void) {
    Mem_Copy32(gMovieHdr, (void*)(u32)gMovieBuf, 0x13C);
    Snd_LoadBank(gMovieHdr, gMovieBuf + 0x13C, -1, MenuSnd_OnBankLoaded, 0, 0);
    File_CloseFd(gFrontEndFd);
    gFrontEndFd = -1;
}

// Stores the number of the uploaded bank
// Зберігає номер вивантаженого банку
void MenuSnd_OnBankLoaded(s32 a) {
    gMenuSndBank = a;
}

// Frees the menu sound buffers and sample, closes the stream files
// Звільняє буфери і семпл звуку меню, закриває файли потоку
void MenuStrm_Free(void) {
    if (gMenuStrmBufs[0] != NULL) {
        Mem_Free(gMenuStrmBufs[0]);
        Mem_Free(gMenuStrmBufs[1]);
        gMenuStrmBufs[0] = NULL;
        gMenuStrmBufs[1] = NULL;
    }
    if (gMenuSndBank >= 0) {
        Snd_ReleaseSample(gMenuSndBank);
        gMenuSndBank = -1;
    }
    if (gMovieHdr != NULL) {
        Mem_Free(gMovieHdr);
        gMovieHdr = NULL;
    }
    if (gMenuMusic[7] >= 0) {
        File_CloseFd(gMenuMusic[7]);
        gMenuMusic[7] = -1;
    }
    if (gFrontEndFd >= 0) {
        File_CloseFd(gFrontEndFd);
        gFrontEndFd = -1;
    }
    gMenuMusic[0] = -1;
}

// Menu sound id in the centre at the effects volume
// Звук меню id по центру з гучністю ефектів
void MenuSfx_Play(u32 id) {
    SfxParams s;

    if (id < 15) {
        s.pan = 0x40;
        s.vol = gMenuSfxVol;
        s.pitch = -1;
        Sfx_Play(gMenuSndBank, id, 0, 0, &s);
    }
}

// Menu sound k with volume v (scale gChanVolScale): 0 — updates the parameters of the sound pair gMenuMusic[5]/[6]
// (left and right channels), 1–5 — sounds 5–9 of bank gMenuSndBank. Starts a new sound only if gMenuSndHandle is empty,
// otherwise updates the one that is playing; the handle of looped ones (2–4) stays in gMenuSndHandle, for the rest it
// is reset
// Звук меню k з гучністю v (масштаб gChanVolScale): 0 — оновлює параметри пари звуків gMenuMusic[5]/[6] (лівий і правий
// канали), 1–5 — звуки 5–9 банку gMenuSndBank. Новий звук запускає, лише якщо gMenuSndHandle порожній, інакше оновлює
// той, що грає; дескриптор циклічних (2–4) лишається в gMenuSndHandle, для решти його скидає
void MenuSfx_PlayVol(u32 k, s32 v) {
    SfxParams s;
    s32 loop = 0;
    s32 id = 0;

    switch (k) {
    case 1:
        v = v * gChanVolScale[3] >> 4;
        id = 5;
        break;
    case 2:
        v = v * gChanVolScale[0] >> 4;
        loop = 1;
        id = 6;
        break;
    case 3:
        v = v * gChanVolScale[1] >> 4;
        loop = 1;
        id = 7;
        break;
    case 4:
        v = v * gChanVolScale[2] >> 4;
        loop = 1;
        id = 8;
        break;
    case 5:
        v = v * gChanVolScale[4] >> 4;
        id = 9;
        break;
    case 0:
        v = v * gChanVolScale[5] >> 4;
        s.pan = 0;
        s.pitch = 0x5CE;
        s.vol = v * gChanVolScale[6] >> 7;
        Sfx_SetVolPitch(gMenuMusic[5], &s);
        s.pan = 0x7F;
        Sfx_SetVolPitch(gMenuMusic[6], &s);
        return;
    }
    s.pan = 0x40;
    s.vol = v * gChanVolScale[6] >> 7;
    s.pitch = SndBank_GetPitch(gMenuSndBank, id, 0);
    if (gMenuSndHandle == 0) {
        gMenuSndHandle = Sfx_Play(gMenuSndBank, id, 0, loop, &s);
    } else {
        Sfx_SetVolPitch(gMenuSndHandle, &s);
    }
    if (!loop) {
        gMenuSndHandle = 0;
    }
}

// Stops the sample sound of the volume screen
// Зупиняє пробний звук екрана гучності
void VolumeScreen_StopSfx(void) {
    if (gMenuSndHandle != 0) {
        Sfx_Stop(gMenuSndHandle);
        gMenuSndHandle = 0;
    }
}

// Sample of the sound mode: stereo (a) — left and right, mono — centre
// Зразок режиму звуку: стерео (a) — ліворуч і праворуч, моно — по центру
void MenuSfx_AudioModeDemo(s32 a) {
    SfxParams s;

    s.pitch = -1;
    s.vol = gMenuSfxVol;
    if (a != 0) {
        s.pan = 0;
        Sfx_Play(gMenuSndBank, 11, 0, 0, &s);
        s.pan = 0x7F;
        Sfx_Play(gMenuSndBank, 12, 0, 0, &s);
    } else {
        s.pan = 0x40;
        Sfx_Play(gMenuSndBank, 10, 0, 0, &s);
    }
}

// Plays song a: starts reading it if it is a new one, and the voices when 12 blocks are ready
// Грає пісню a: починає її читати, якщо вона нова, а голоси вмикає, коли готові 12 блоків
void MenuMusic_Play(s32 a) {
    SfxParams p;

    if ((u32)a < 18) {
        s32* s = gMenuMusic;

        if (s[0] != a) {
            MenuMusic_StartStream(a);
            s[2] = 1;
        } else if (s[1] == 0) {
            if (gMenuSongNo >= 12) {
                p.pan = 0;
                p.pitch = 0x5CE;
                p.vol = gMenuMusicVol;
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
// Stops the music and queues the 28 blocks of song k
// Зупиняє музику й ставить у чергу 28 блоків пісні k
void MenuMusic_StartStream(u32 k) {
    if (k < 0x12) {
        s32* g = gMenuMusic;

        if (gMenuMusic[0] != k) {
            s32 i;

            gMenuStrmBufNo = 0;
            gMenuSongNo = 0;
            MenuMusic_Stop(1);
            g[8] = (k * 7) << 16;
            if (gMenuStrmPlaying != 0) {
                Stream_Cancel(2);
            }
            gMenuStrmPlaying = 1;
            for (i = 0; i < 28; i++) {
                MenuStrm_QueueRead();
            }
        }
        gMenuMusic[0] = k;
    }
}

// Queues a read of the next 0x4000 bytes of the music stream into one of the two buffers
// Ставить у чергу читання наступних 0x4000 байтів музичного потоку в один із двох буферів
void MenuStrm_QueueRead(void) {
    StreamReq q;

    q.arg0 = 0;
    q.kind = 0x200;
    q.fd = gMenuMusic[7];
    q.pos = gMenuMusic[8];
    q.buf = gMenuStrmBufs[gMenuStrmBufNo & 1];
    q.arg2 = gMenuStrmBufNo;
    q.cb = MenuStrm_OnBlockRead;
    q.size = 0x4000;
    if (StrmCmd_Push(&q) == -100) {
        Cd_WaitIdle(2);
        StrmCmd_Push(&q);
    }
    gMenuMusic[8] += 0x4000;
    gMenuStrmBufNo++;
}

void MenuMusic_OnBlockLoaded(s32 a);
void Spu_QueueTransfer(SpuXfer* x, s32 crit);

// Block k of menu music has been read: sends its halves to the two channels in the SPU
// Блок k музики меню прочитано: надсилає його половини у два канали SPU
void MenuStrm_OnBlockRead(s32 a, s32 b, s32 k) {
    SpuXfer x;

    x.spuAddr = k * 0x2000 + 0xFFB0;
    x.size = 0x2000;
    x.buf = gMenuStrmBufs[k & 1];
    x.cb = NULL;
    x.dir = 1;
    Spu_QueueTransfer(&x, 0);
    x.cb = MenuMusic_OnBlockLoaded;
    x.cbArg = k;
    x.spuAddr += 0x38000;
    x.buf += 0x2000;
    Spu_QueueTransfer(&x, 0);
}

// Block a has reached the SPU: after 12 blocks the waiting song starts, after 28 the read is over
// Блок a уже в SPU: після 12 блоків починається пісня, що чекає, після 28 читання завершено
void MenuMusic_OnBlockLoaded(s32 a) {
    if (gMenuSongNo == a) {
        gMenuSongNo++;
        if (gMenuSongNo >= 12 && gMenuMusic[2] != 0) {
            MenuMusic_Play(gMenuMusic[0]);
        }
        if (gMenuSongNo >= 28) {
            gMenuStrmPlaying = 0;
        }
    }
}

extern s32 gSavedMusicVol;

// Handles the request flags in gMenuMusic: [2] resets; if [1] — toggles the two channels [5], [6] via Snd_StopLoop
// (enabled on screen 0x2F); if [4] — copies gSavedMusicVol to gMenuMusicVol; with reset sets [0] = −1
// Обробляє прапорці запитів у gMenuMusic: [2] скидає; якщо [1] — перемикає два канали [5], [6] через Snd_StopLoop
// (увімкнено на екрані 0x2F); якщо [4] — копіює gSavedMusicVol у gMenuMusicVol; за reset ставить [0] = −1
void MenuMusic_Stop(s32 reset) {
    s32* g = gMenuMusic;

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
        gMenuMusicVol = gSavedMusicVol;
    }
    if (reset != 0) {
        g[0] = -1;
    }
}

// Volume of channel i: v is scaled by setting gChanVolScale[i] and the global [6], limits 0..0x80
// Гучність каналу i: v масштабується налаштуванням gChanVolScale[i] і загальним [6], межі 0..0x80
void Snd_SetChannelVol(s32 i, s32 v) {
    v = (v * gChanVolScale[i]) >> 4;
    v = (v * gChanVolScale[6]) >> 7;
    if (i == 5 && v < 0) {
        v = gMenuMusicVol;
    }
    v = CLAMP0(v, 0x80);
    gChanVol[i] = v;
    gSavedChanVol[i] = v;
}

// Number of the opponent for course a; 0 — the course has none of its own
// Номер суперника для траси a; 0 — власного суперника траса не має
s32 Course_RivalId(s32 a) {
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

// Sets both bits of raceFlags and the same switches gCopsOn and gTrafficOn; no monkeys
// Ставить обидва біти raceFlags і такі самі перемикачі gCopsOn та gTrafficOn; мавп немає
void GameState_SetDefaults(void) {
    gGameState->raceFlags |= 1;
    gGameState->raceFlags |= 2;
    gCopsOn = 1;
    gTrafficOn = 1;
    gGameState->unk38 = 3;
    gGameState->eventStage = 0;
    gGameState->monkey[0] = 0;
    gGameState->monkey[1] = 0;
}

extern s32 gRankBikes[]; // second half of table gRankTimeLimits / друга половина таблиці gRankTimeLimits
extern s16 gRankQuotas2[]; // second half of table gRankQuotas / друга половина таблиці gRankQuotas

// Transfers the menu settings gSave and the player entries gPlayerRecs to the game state before a ride: controllers
// (Pad_SetLayout, vibration gPadActuators), screen layout (Views_Select), difficulty (+0x3A/+0x3C), mode and flags;
// then, by mode gSave.mode — entries gRacerProfiles, number of players, opponent and limits. Nothing if gDemoMode != 0
// Переносить налаштування меню gSave і записи гравців gPlayerRecs у стан гри перед заїздом: контролери (Pad_SetLayout,
// вібрація gPadActuators), розкладку екранів (Views_Select), складність (+0x3A/+0x3C), режим і прапорці; далі за
// режимом gSave.mode — записи gRacerProfiles, кількість гравців, суперника й межі. Нічого, якщо gDemoMode != 0
void Menu_ApplyToGame(void) {
    s32 i;
    s32 v;

    if (gDemoMode != 0) {
        return;
    }
    GameState_SetDefaults();
    for (i = 0; i < 6; i++) {
        Mem_Set32(gPlayerRecs[i].tally, 0, 8);
    }
    for (i = 0; i < gGameState->numPads; i++) {
        Pad_SetLayout(&gPadsLive[i], gPlayerRecs[i].padLayout);
        gPadActuators[i].enabled = gPlayerRecs[i].vibration;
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
    gGameState->playerBike[0] = gPlayerRecs[0].bike;
    gGameState->playerBike[1] = gPlayerRecs[1].bike;
    if (gPlayerRecs[0].bike != gPlayerRecs[0].prevBike) {
        gGameState->raceFlags |= 2;
        gPlayerRecs[0].prevBike = gPlayerRecs[0].bike;
    }
    gSave.catchUpSaved = gSave.catchUp;
    switch (gSave.mode) {
        case 1:
            gRacerProfiles[0].rec.a = gPlayerRecs[0].rec.a;
            gRacerProfiles[0].rec.b = gPlayerRecs[0].rec.b;
            gRacerProfiles[0].rec.c = gPlayerRecs[0].rec.c;
            gRacerProfiles[0].rec.d = gPlayerRecs[0].rec.d;
            gGameState->numPlayers = 1;
            gSave.catchUp = 0;
            gGameState->rival = Course_RivalId(gSave.course);
            gGameState->arrestQuota = gSave.quota = gRankQuotas[gSave.rank];
            gGameState->playerBike[0] = gRankBikes[gSave.rank];
            gGameState->timeLimit = gRankTimeLimits[gSave.rank];
            gPlayerRecs[0].alias = 2;
            break;
        case 0x20:
            if (gCheatFlags & 0x20) { // cheat code CMB / чит-код CMB
                gSave.bonusNitros = 4;
            }
            gRacerProfiles[0].rec.a = gPlayerRecs[0].rec.a;
            gRacerProfiles[0].rec.b = gPlayerRecs[0].rec.b;
            gRacerProfiles[0].rec.c = gPlayerRecs[0].rec.c;
            gRacerProfiles[0].rec.d = gPlayerRecs[0].rec.d;
            for (i = 0; i < 0x10; i++) {
                gRacerProfiles[i + 2].rec.a = gSave.rec[i].a;
                gRacerProfiles[i + 2].rec.b = gSave.rec[i].b;
                gRacerProfiles[i + 2].rec.c = gSave.rec[i].c;
                gRacerProfiles[i + 2].rec.d = gSave.rec[i].d;
            }
            switch (gSave.rank) {
                case 0:
                case 2:
                case 4:
                    gGameState->raceMode = 0x22;
                    break;
                case 1:
                    gGameState->raceMode = 0x24;
                    gGameState->timeLimit = 0x8C;
                    break;
                case 3:
                    gGameState->raceMode = 0x21;
                    break;
                case 5:
                    gGameState->raceMode = 0x2C;
                    gGameState->monkey[0] = 0;
                    gGameState->eventStage = 0;
                    gCopsOn = 0;
                    switch (gPlayerRecs[0].gang) {
                        case 0:
                            gPlayerRecs[0].bike = 8;
                            break;
                        case 1:
                            gPlayerRecs[0].bike = 0x11;
                            break;
                    }
                    gGameState->playerBike[0] = gPlayerRecs[0].bike;
                    break;
            }
            gGameState->numPlayers = 1;
            gSave.catchUp = 0;
            break;
        case 8:
            gRacerProfiles[0].rec.a = gPlayerRecs[0].rec.a;
            gRacerProfiles[0].rec.b = gPlayerRecs[0].rec.b;
            gRacerProfiles[0].rec.c = gPlayerRecs[0].rec.c;
            gRacerProfiles[0].rec.d = gPlayerRecs[0].rec.d;
            gRacerProfiles[1].rec.a = gPlayerRecs[1].rec.a;
            gRacerProfiles[1].rec.b = gPlayerRecs[1].rec.b;
            gRacerProfiles[1].rec.c = gPlayerRecs[1].rec.c;
            gRacerProfiles[1].rec.d = gPlayerRecs[1].rec.d;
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
            gGameState->playerBike[0] = gPlayerRecs[gSave.curPlayer].bike;
            gSave.catchUp = 0;
            gGameState->raceFlags |= 1;
            gGameState->raceFlags |= 2;
            gTrafficOn = gSave.traffic;
            gCopsOn = gSave.cops;
            if (gCopsOn == 0) {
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
            gGameState->arrestQuota = gSave.quota = gRankQuotas2[gSave.rank];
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

// Prepares a single race (gDemoMode = 1; GameState_FromSave restores the settings): stores the menu selection in the
// settings (0xC, 0xD), sets menu state 0x39, mode 0x22 for one player, GameState_SetDefaults; track 0xF (instead of
// 0x21 — the next one) sets course 0x40 and after it parameters 0x48 and 0x3A/0x3C
// Готує окремий заїзд (gDemoMode = 1; налаштування відновлює GameState_FromSave): запам'ятовує в налаштуваннях вибір
// меню (0xC, 0xD), ставить стан меню 0x39, режим 0x22 на одного гравця, GameState_SetDefaults; трек 0xF (замість 0x21 —
// наступний) задає трасу 0x40 і за нею параметри 0x48 і 0x3A/0x3C
void Menu_SetupSingleRace(void) {
    SaveData* t = &gSave;

    gDemoMode = 1;
    t->savedScreen = *(u8*)&gMenuState.screen;
    t->savedItem = gMenuScreens[MS->screen]->sel;
    MS->next = 0x39;
    gGameState->raceMode = 0x22;
    gGameState->numPlayers = 1;
    gGameState->qualified = 0;
    GameState_SetDefaults();
    if (t->demoCourse == 0x21) {
        t->demoCourse++;
        if (t->demoCourse >= 0x26) {
            t->demoCourse = 0x20;
        }
    }
    switch (gGameState->course = gSave.demoCourse) {
    default:
        gGameState->course = 0x20;
    case 0x20:
        gGameState->playerBike[0] = 3;
        gGameState->rankTier = gGameState->difficulty = 0;
        break;
    case 0x21:
        gGameState->playerBike[0] = 0xC;
        gGameState->rankTier = gGameState->difficulty = 0;
        break;
    case 0x22:
        gGameState->playerBike[0] = 0xD;
        gGameState->rankTier = gGameState->difficulty = 1;
        break;
    case 0x23:
        gGameState->playerBike[0] = 4;
        gGameState->rankTier = gGameState->difficulty = 1;
        break;
    case 0x24:
        gGameState->playerBike[0] = 5;
        gGameState->rankTier = gGameState->difficulty = 2;
        break;
    case 0x25:
        gGameState->playerBike[0] = 0xE;
        gGameState->rankTier = gGameState->difficulty = 2;
        break;
    }
}

// Takes the mode, players, course and rank from gSave
// Бере режим, гравців, трасу й ранг із gSave
void GameState_FromSave(void) {
    gDemoMode = 0;
    gGameState->raceMode = *(u8*)&gSave;
    gGameState->numPlayers = gSave.numPlayers;
    gGameState->course = gSave.course;
    // With fields rankTier and difficulty the code does not match: GCC treats a write via (u8*) as a possible alias, so
    // it does not hoist the next read of gPlayer1Bike above it (with fields it does)
    // Із полями rankTier і difficulty код не збігається: запис через (u8*) GCC вважає можливим псевдонімом, тож не
    // піднімає наступне читання gPlayer1Bike вище за нього (з полями — піднімає)
    *(s16*)((u8*)gGameState + 0x3A) = *(s32*)((u8*)gGameState + 0x3C) = gSave.rank;
    gGameState->playerBike[0] = gPlayer1Bike;
    gMenuScreens[gSave.savedScreen]->sel = gSave.savedItem;
}

// Default game settings in gSave: mode 0x20, one player, rank 0, 6 gPlayerRecs entries,
// volume of seven channels from gChanCfgDefaults, 18 flag bytes songOn from 0xC0 and a random track demoCourse
// 0x20–0x25
// Типові налаштування гри в gSave: режим 0x20, один гравець, звання 0, 6 записів gPlayerRecs, гучність семи каналів із
// gChanCfgDefaults, 18 байтів-прапорців songOn від 0xC0 і випадкову трасу demoCourse 0x20–0x25
void Settings_InitDefault(void) {
    s32 i;
    SaveData* t;
    PlayerRec* e;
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

        e->vibration = 1;
        e->padLayout = 0;
    }
    for (i = 0, src = gChanCfgDefaults[0], dst = (s32*)&gSave; i < 7; i++) {
        Snd_SetChannelVol(i, dst[0x35] = src[3]);
        src += 4;
        dst++;
    }
    {
        SaveData* b = &gSave;

        for (i = 0; i < 18; i++) {
            ((u8*)b + i)[0xC0] = 1;
        }
    }
    gSave.demoCourse = Rand_Next() % 6 + 0x20;
}

// The menu after the program starts
// Меню після запуску програми
void Menu_RunFirst(void) {
    GameState_Init();
    Save_ClearAll();
    Settings_InitDefault();
    Menu_Open();
    Menu_Init();
    Menu_InitScreens();
    MenuScreens_ResetTo(0);
    Menu_ResetSelections();
    Menu_Loop();
    Menu_ApplyToGame();
    Menu_Close();
}

s32 Career_StoreResults(void);
s32 Career_RaceSummary(void);
s32 Results_StoreP1(void);
void Menu_SyncSelections(void);
void MenuScreen_Activate(s32 i);

// Selects the starting menu screen. After a game (gDemoMode) — the next track 0x20–0x25 in a cycle and the screen from
// gSave.savedScreen; otherwise the screen by game mode (gSave.mode), for mode 4 — by counter gSave.curPlayer and the
// Rec_BelowLimit check. Then calls MenuScreens_ResetTo for that screen and MenuScreen_Activate for each of its parents
// in gMenuScreens
// Вибір стартового екрана меню. Після гри (gDemoMode) — наступна траса 0x20–0x25 по колу і екран із gSave.savedScreen;
// інакше екран за режимом гри (gSave.mode), для режиму 4 — за лічильником gSave.curPlayer і перевіркою Rec_BelowLimit.
// Далі викликає MenuScreens_ResetTo для цього екрана і MenuScreen_Activate для кожного з його батьків у gMenuScreens
void Menu_RunAfterRace(void) {
    s32 s;
    MenuState* g;

    Menu_Open();
    Menu_Init();
    Menu_InitScreens();
    if (gDemoMode != 0) {
        s8* t = (s8*)&gSave;

        if (++((SaveData*)t)->demoCourse >= 0x26) {
            ((SaveData*)t)->demoCourse = 0x20;
        }
        GameState_FromSave();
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
                    if (Rec_BelowLimit(((SaveData*)t)->course, gPlayerRecs[0].time)) {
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

                if (Rec_BelowLimit(((SaveData*)t)->course, gPlayerRecs[(u8)t[0x13]].time)) {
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
    Menu_Close();
}

// Frees the menu and prepares the loading screen
// Звільняє меню й готує екран завантаження
void Menu_Close(void) {
    MenuRes_UnloadAll();
    Fonts_FreeMenu();
    Movie_Shutdown();
    Frame_InstallVSync();
    Disp_SetupBuffers(0, 0, 0x180, 0xF0);
    LoadBar_Init(1);
}

extern s32 gOldestFrame;

void Menu_FlipOT(void);
void ResList_FreeAll(void);
// Menu loop while gGameState->mode == 2: frame (Pad_Frame, Frame_Tick), switching primitive buffer gPrimFrame, updating
// and drawing the menu, waiting for the frame (or skipping while MS->skipFrames > 0), animated texture queues
// gTexUploads / gTexLoads via Movie_DecodeQueue, freeing resources (ResList_FreeAll) and switching the OT
// Цикл меню, поки gGameState->mode == 2: кадр (Pad_Frame, Frame_Tick), перемикання буфера примітивів gPrimFrame,
// оновлення й малювання меню, очікування кадру (або пропуск, поки MS->skipFrames > 0), черги анімованих текстур
// gTexUploads / gTexLoads через Movie_DecodeQueue, звільнення ресурсів (ResList_FreeAll) і перемикання OT
void Menu_Loop(void) {
    while (gGameState->mode == 2) {
        PORT_FRAME_2D();
        Pad_Frame();
        Frame_Tick();
        gPrimFrame ^= 1;
        gOldestFrame = gPrimFrame;
        gFrameShownAt[gPrimFrame] = gVSyncCount;
        gPrimFrameStart[gPrimFrame] = gDisp->primNext - 0x3C;
        Menu_Step();
        Menu_Frame();
        if (MS->skipFrames > 0) {
            gMenuState.skipFrames--;
        } else {
            Frame_ClearFlip();
            Frame_WaitFlip();
            gMenuVBlanks = 0;
        }
        if (gNumTexUploads != 0) {
            Movie_DecodeQueue(gTexUploads, gNumTexUploads);
        }
        DrawOTag((u32*)(gMenuOtPrev + 0x11C));
        Menu_Leave();
        DrawSync(0);
        if (gNumTexLoads != 0) {
            Movie_DecodeQueue(gTexLoads, gNumTexLoads);
        }
        ResList_FreeAll();
        gNumTexUploads = 0;
        gNumTexLoads = 0;
        Menu_FlipOT();
    }
}

// Draws the current ordering table and swaps the OT double buffer
// Малює поточну таблицю впорядкування і перемикає подвійний буфер OT
void Menu_FlipOT(void) {
    s32 i;

    DrawOTag((u32*)(gMenuOt + 0x11C));
    gMenuFlipCount++;
    i = gMenuFlipCount & 1;
    gMenuOt = gMenuOtBufs + i * 0x120;
    gMenuBufNo = i;
    gMenuOtPrev = gMenuOtBufs2 + i * 0x120;
    ClearOTagR((u32*)gMenuOt, 0x48);
    ClearOTagR((u32*)gMenuOtPrev, 0x48);
}

// With interrupts disabled frees the data of all resources from list gMenuResLoaded,
// clears flag 4 on them and empties the list (counter gNumMenuResLoaded)
// Під вимкненими перериваннями звільняє дані всіх ресурсів зі списку gMenuResLoaded,
// знімає з них прапорець 4 і спорожнює список (лічильник gNumMenuResLoaded)
void ResList_FreeAll(void) {
    s32 i;

    DrawSync(0);
    EnterCriticalSection();
    for (i = 0; i < gNumMenuResLoaded; i++) {
        if (((MenuResEnt* P32*)gMenuResLoaded)[i]->data != 0) {
            Mem_Free(((MenuResEnt* P32*)gMenuResLoaded)[i]->data);
            ((MenuResEnt* P32*)gMenuResLoaded)[i]->data = 0;
        }
        ((MenuResEnt* P32*)gMenuResLoaded)[i]->flags &= ~4;
    }
    gNumMenuResLoaded = 0;
    ExitCriticalSection();
}

// Prepares the display, fonts, movies and resources of the menu
// Готує екран, шрифти, відео й ресурси меню
void Menu_Open(void) {
    gGameState->numPads = 4;
    Menu_InitDisplay();
    MenuTex_ResetState();
    Fonts_InitMenu();
    MenuDesc_InitTable();
    Frame_ResetClock();
    Pad_SetLayout(&gPadsLive[0], 0);
    Pad_SetLayout(&gPadsLive[1], 0);
    Movie_Start(1);
    gNumTexUploads = 0;
    gNumTexLoads = 0;
    MenuRes_Reset();
}

// Resets the menu screen double buffer, clears VRAM and both ordering tables
// Скидає подвійний буфер екрана меню, очищає VRAM і обидві таблиці впорядкування
void Menu_InitDisplay(void) {
    gDisp->dispIdx = 0;
    gDisp->drawIdx = 1;
    gDisp->unk7 = 0;
    gDisp->flipped = 1;
    gDisp->primNext = (u8*)PHYS_ADDR(gDisp->primBase);
    Frame_ClearVram();
    Disp_SetupBuffers(0, 0, 0x200, 0xF0);
    Disp_SetBgColor(1, 0, 0, 0);
    Frame_ClearFlip();
    Frame_WaitFlip();
    Menu_InstallVSync();
    SetDispMask(1);
    PrimBuf_Rewind();
    gMenuFlipCount = 0;
    gMenuBufNo = 0;
    gMenuOt = gMenuOtBufs;
    ClearOTagR((u32*)gMenuOtBufs, 0x48);
    gMenuOtPrev = gMenuOtBufs2 + gMenuBufNo * 0x120;
    ClearOTagR((u32*)gMenuOtPrev, 0x48);
}

extern u16 gScreenDef00[];
extern u16 gScreenDef01[];
extern u16 gScreenDef02[];
extern u16 gScreenDef03[];
extern u16 gScreenDef04[];
extern u16 gScreenDef05[];
extern u16 gScreenDef07[];
extern u16 gScreenDef08[];
extern u16 gScreenDef09[];
extern u16 gScreenDef24[];
extern u16 gScreenDef25[];
extern u16 gScreenDef51[];
extern u16 gScreenDef39[];
extern u16 gScreenDef27[];
extern u16 gScreenDef29[];
extern u16 gScreenDef30[];
extern u16 gScreenDef31[];
extern u16 gScreenDef32[];
extern u16 gScreenDef33[];
extern u16 gScreenDef36[];
extern u16 gScreenDef34[];
extern u16 gScreenDef35[];
extern u16 gScreenDef38[];
extern u16 gScreenDef40[];
extern u16 gScreenDef58[];
extern u16 gScreenDef06[];
extern u16 gScreenDef10[];
extern u16 gScreenDef13[];
extern u16 gScreenDef14[];
extern u16 gScreenDef17[];
extern u16 gScreenDef18[];
extern u16 gScreenDef23[];
extern u16 gScreenDef12[];
extern u16 gScreenDef11[];
extern u16 gScreenDef16[];
extern u16 gScreenDef15[];
extern u16 gScreenDef20[];
extern u16 gScreenDef21[];
extern u16 gScreenDef22[];
extern u16 gScreenDef19[];
extern u16 gScreenDef28[];
extern u16 gScreenDef37[];
extern u16 gScreenDef42[];
extern u16 gScreenDef50[];
extern u16 gScreenDef48[];
extern u16 gScreenDef47[];
extern u16 gScreenDef43[];
extern u16 gScreenDef44[];
extern u16 gScreenDef45[];
extern u16 gScreenDef46[];
extern u16 gScreenDef49[];
extern u16 gScreenDef26[];
extern u16 gScreenDef41[];
extern u16 gScreenDef53[];
extern u16 gScreenDef54[];
extern u16 gScreenDef55[];
extern u16 gScreenDef52[];
extern u16 gScreenDef56[];
extern u16 gScreenDef57[];
extern u16* P32 gMenuScreenTbl[];

// Fills the menu screen table gMenuScreenTbl (pointed to by gMenuScreens) with screen descriptors
// gScreenDef00…gScreenDef57
// Заповнює таблицю екранів меню gMenuScreenTbl (на неї вказує gMenuScreens) описами екранів gScreenDef00…gScreenDef57
void Menu_InitScreens(void) {
    gMenuScreens = (MenuScreen* P32*)gMenuScreenTbl;
    gMenuScreenTbl[0] = gScreenDef00;
    gMenuScreenTbl[1] = gScreenDef01;
    gMenuScreenTbl[2] = gScreenDef02;
    gMenuScreenTbl[3] = gScreenDef03;
    gMenuScreenTbl[4] = gScreenDef04;
    gMenuScreenTbl[5] = gScreenDef05;
    gMenuScreenTbl[7] = gScreenDef07;
    gMenuScreenTbl[8] = gScreenDef08;
    gMenuScreenTbl[9] = gScreenDef09;
    gMenuScreenTbl[24] = gScreenDef24;
    gMenuScreenTbl[25] = gScreenDef25;
    gMenuScreenTbl[51] = gScreenDef51;
    gMenuScreenTbl[39] = gScreenDef39;
    gMenuScreenTbl[27] = gScreenDef27;
    gMenuScreenTbl[29] = gScreenDef29;
    gMenuScreenTbl[30] = gScreenDef30;
    gMenuScreenTbl[31] = gScreenDef31;
    gMenuScreenTbl[32] = gScreenDef32;
    gMenuScreenTbl[33] = gScreenDef33;
    gMenuScreenTbl[36] = gScreenDef36;
    gMenuScreenTbl[34] = gScreenDef34;
    gMenuScreenTbl[35] = gScreenDef35;
    gMenuScreenTbl[38] = gScreenDef38;
    gMenuScreenTbl[40] = gScreenDef40;
    gMenuScreenTbl[58] = gScreenDef58;
    gMenuScreenTbl[6] = gScreenDef06;
    gMenuScreenTbl[10] = gScreenDef10;
    gMenuScreenTbl[13] = gScreenDef13;
    gMenuScreenTbl[14] = gScreenDef14;
    gMenuScreenTbl[17] = gScreenDef17;
    gMenuScreenTbl[18] = gScreenDef18;
    gMenuScreenTbl[23] = gScreenDef23;
    gMenuScreenTbl[12] = gScreenDef12;
    gMenuScreenTbl[11] = gScreenDef11;
    gMenuScreenTbl[16] = gScreenDef16;
    gMenuScreenTbl[15] = gScreenDef15;
    gMenuScreenTbl[20] = gScreenDef20;
    gMenuScreenTbl[21] = gScreenDef21;
    gMenuScreenTbl[22] = gScreenDef22;
    gMenuScreenTbl[19] = gScreenDef19;
    gMenuScreenTbl[28] = gScreenDef28;
    gMenuScreenTbl[37] = gScreenDef37;
    gMenuScreenTbl[42] = gScreenDef42;
    gMenuScreenTbl[50] = gScreenDef50;
    gMenuScreenTbl[48] = gScreenDef48;
    gMenuScreenTbl[47] = gScreenDef47;
    gMenuScreenTbl[43] = gScreenDef43;
    gMenuScreenTbl[44] = gScreenDef44;
    gMenuScreenTbl[45] = gScreenDef45;
    gMenuScreenTbl[46] = gScreenDef46;
    gMenuScreenTbl[49] = gScreenDef49;
    gMenuScreenTbl[26] = gScreenDef26;
    gMenuScreenTbl[41] = gScreenDef41;
    gMenuScreenTbl[53] = gScreenDef53;
    gMenuScreenTbl[54] = gScreenDef54;
    gMenuScreenTbl[55] = gScreenDef55;
    gMenuScreenTbl[52] = gScreenDef52;
    gMenuScreenTbl[56] = gScreenDef56;
    gMenuScreenTbl[57] = gScreenDef57;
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
// flags in word 0: 0x40000000 — only when the controller type (gPadBufs[1] >> 4) equals 8; the rest — as in
// MenuItem_FindPrev. If there is none — 0
// The second parameter is unused, but Menu_ValidateBeforeShow passes it (a1 = s3 in the original)
// Індекс першого доступного елемента типу 12, 13 чи 0x11 масиву p->unk10 (по 0x78 байтів); умови за прапорцями в слові
// 0: 0x40000000 — лише коли тип контролера (gPadBufs[1] >> 4) дорівнює 8; решта — як у MenuItem_FindPrev. Якщо такого
// немає — 0
// Другий параметр не використовується, але Menu_ValidateBeforeShow його передає (a1 = s3 в оригіналі)
s16 MenuItem_FindFirstAvail(MenuScreen* p, s32 unused) {
    s16 r = 0;
    s32 i;
    SceneElem* b = p->items;

    if (b != NULL) {
        for (i = 0; i < p->count; i++) {
            SceneElem* e = (SceneElem*)((u8*)b + i * 0x78);

            if ((e->type == 12 || e->type == 13) || e->type == 0x11) {
                u32 fl = e->cond;

                if ((fl & 0x40000000) && (gPadBufs[1] >> 4) != 8) {
                    continue;
                }
                if ((fl & 0x2000000) && gPadActuators[MS->player].status != 1) {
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

// Sets every menu selection to its default, but keeps the song
// Повертає всі вибори меню до типових, але лишає пісню
void Menu_ResetSelections(void) {
    u8 s = MS->song;

    MenuScreens_SelectMarked();
    Menu_SetItemMask(0);
    Menu_SelectDefaults();
    MS->song = s;
}

// Selects the marked item on every screen
// Вибирає позначений пункт на кожному екрані
void MenuScreens_SelectMarked(void) {
    s32 i;

    for (i = 0; i < 59; i++) {
        gActiveScreen = gMenuScreens[i];
        if (gActiveScreen != NULL) {
            gActiveScreen->sel = MenuItem_FindMarked(gActiveScreen);
        }
    }
}

// Zeroes the player records and the settings
// Обнуляє записи гравців і налаштування
void Save_ClearAll(void) {
    Mem_Set32(gPlayerRecs, 0, 0xD8);
    Mem_Set32(&gSave, 0, 0x100);
}

// Fills a 512×512 VRAM area from (0, 0) with black and waits for the frame to change
// Заливає чорним ділянку VRAM 512×512 від (0, 0) і чекає зміни кадру
void Frame_ClearVram(void) {
    ClearImage(&gVramClearRect, 0, 0, 0);
    Frame_ClearFlip();
    Frame_WaitFlip();
}
