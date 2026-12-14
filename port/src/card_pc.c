// PC port: memory card. Slot 1 (chan 0) is the file named by RRJ_MCD, or else memcard1.mcd in the player data
// folder (128 KB: 1024 frames of 128 bytes, the format emulators use); there are no other cards. As on the PS1,
// an operation completes with an event. The event is delivered ~2 ms later from a separate thread, under the
// interrupt lock: the game's handlers start the next operation themselves, so delivering it synchronously would
// recurse.
// _card_info/_card_load raise software events (SwCARD 0xF4000001); _card_read/_card_write/_card_clear raise
// hardware ones (HwCARD 0xF0000011). The game starts a read or write sequence from its software event handler
// and ignores the first hardware IOE that follows (counter 0x994 in MemCard_OnIoEnd), so a _card_read/_card_write
// called from that handler posts one extra IOE before its own. Specifiers: 4 — IOE (done), 0x8000 — error,
// 0x100 — timeout (no card), 0x2000 — new card.
// ПК-порт: карта пам'яті. Гніздо 1 (chan 0) — це файл, заданий у RRJ_MCD, або ж memcard1.mcd у теці даних гравця
// (128 КБ: 1024 кадри по 128 байтів, формат емуляторів); інших карт немає. Як і на PS1, операція завершується
// подією. Подію доставляємо через ~2 мс з окремого потоку, під замком переривань: обробники гри самі запускають
// наступну операцію, тож синхронна доставка призвела б до рекурсії.
// _card_info/_card_load дають програмні події (SwCARD 0xF4000001), _card_read/_card_write/_card_clear — апаратні
// (HwCARD 0xF0000011). Послідовність читання чи запису гра починає з обробника програмної події й першу апаратну
// IOE після цього ігнорує (лічильник 0x994 у MemCard_OnIoEnd), тож _card_read/_card_write, викликана з цього
// обробника, надсилає одну зайву IOE перед власною. Специфікатори: 4 — IOE (готово), 0x8000 — помилка, 0x100 —
// тайм-аут (немає карти), 0x2000 — нова карта.
#include <SDL.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "port.h"

#define PATH_LEN 260

#define CARD_SIZE 0x20000
#define EV_SW 0xF4000001u
#define EV_HW 0xF0000011u
// event specifiers / специфікатори подій
#define SPEC_IOE 4         // operation done / операцію виконано
#define SPEC_TIMEOUT 0x100 // no card / немає карти
#define SPEC_NEWCARD 0x2000
#define SPEC_ERROR 0x8000
#define CARD_FRAMES 1024   // 128-byte frames / кадрів по 128 байтів

static unsigned char sCard[CARD_SIZE];
static int sCardOk = -1;
static int sCardNew = 1;
static char sCardPath[PATH_LEN];
static SDL_sem* sCardEv;    // wakes the card thread / будить потік карти
static SDL_mutex* sCardCs;  // guards the event queue / захищає чергу подій
static struct { unsigned int desc; int spec; } sCardQ[32];
static int sCardHead, sCardTail;
static SDL_atomic_t sCardDirty; // the card has changed since it was last saved to the file / карта змінилася після останнього збереження у файл
static int sCardLog = -1;        // RRJ_CARDLOG

static void CardChecksum(unsigned char* f) {
    unsigned char x = 0;
    int i;
    for (i = 0; i < 127; i++) x ^= f[i];
    f[127] = x;
}

// Makes an empty formatted card: "MC" in frame 0, 15 free directory entries and an empty list of bad sectors
// Створює порожню відформатовану карту: «MC» у кадрі 0, 15 вільних записів каталогу й порожній список
// пошкоджених секторів
static void CardFormat(void) {
    int i;
    memset(sCard, 0, CARD_SIZE);
    sCard[0] = 'M';
    sCard[1] = 'C';
    CardChecksum(sCard);
    for (i = 1; i < 16; i++) {
        unsigned char* f = sCard + i * 128;
        f[0] = 0xA0;
        f[8] = f[9] = 0xFF;
        CardChecksum(f);
    }
    for (i = 16; i < 36; i++) {
        unsigned char* f = sCard + i * 128;
        memset(f, 0xFF, 4);
        f[8] = f[9] = 0xFF;
        CardChecksum(f);
    }
    memcpy(sCard + 63 * 128, sCard, 128);
}

// Saves the card: writes a temporary file and then replaces the card file with it, so a crash in the middle of
// saving cannot leave a truncated card. What is written is a snapshot taken under the interrupt lock, so the
// game can keep writing to the card meanwhile.
// Зберігає карту: пише тимчасовий файл і вже ним замінює файл карти, тож збій посеред збереження не лишить
// обрізаної карти. Записуємо знімок, зроблений під замком переривань, тож гра тим часом може писати на карту
// далі.
static void CardSave(void) {
    static unsigned char snap[CARD_SIZE];
    char tmp[PATH_LEN + 8];
    FILE* f;
    int ok;
    if (sCardPath[0] == 0) return; // saves are off / збереження вимкнено
    PortIrq_Lock();
    memcpy(snap, sCard, CARD_SIZE);
    SDL_AtomicSet(&sCardDirty, 0);
    PortIrq_Unlock();
    snprintf(tmp, sizeof(tmp), "%s.tmp", sCardPath);
    f = fopen(tmp, "wb");
    if (f == NULL) {
        fprintf(stderr, "CARD: cannot write %s\n", tmp);
        return;
    }
    ok = fwrite(snap, 1, CARD_SIZE, f) == CARD_SIZE;
    ok = fclose(f) == 0 && ok;
    if (!ok || !Plat_ReplaceFile(tmp, sCardPath)) {
        fprintf(stderr, "CARD: save to %s failed\n", sCardPath);
        Plat_DeleteFile(tmp);
    }
}

static int sInSw; // the software event handler is running now / зараз працює обробник програмної події

static void CardDeliver(unsigned int desc, int spec) {
    sInSw = desc == EV_SW;
    Port_DeliverEvent(desc, spec);
    sInSw = 0;
}

// One save by the game is a burst of ~70 frame writes, so the file is written once, 200 ms after the last of them
// Одне збереження в грі — це серія з ~70 записів кадрів, тож файл пишемо один раз, через 200 мс після
// останнього з них
#define CARD_SAVE_DELAY_MS 200

static void CardFlush(void) {
    if (SDL_AtomicGet(&sCardDirty)) CardSave();
}

static int CardThread(void* arg) {
    (void)arg;
    for (;;) {
        int r = SDL_AtomicGet(&sCardDirty) ? SDL_SemWaitTimeout(sCardEv, CARD_SAVE_DELAY_MS) : SDL_SemWait(sCardEv);
        if (r == SDL_MUTEX_TIMEDOUT) {
            CardSave();
            continue;
        }
        for (;;) {
            unsigned int desc;
            int spec;
            SDL_LockMutex(sCardCs);
            if (sCardTail == sCardHead) {
                SDL_UnlockMutex(sCardCs);
                break;
            }
            desc = sCardQ[sCardTail & 31].desc;
            spec = sCardQ[sCardTail & 31].spec;
            sCardTail++;
            SDL_UnlockMutex(sCardCs);
            SDL_Delay(2);
            PortIrq_Lock();
            CardDeliver(desc, spec);
            PortIrq_Unlock();
        }
    }
    return 0;
}

static void CardPost(unsigned int desc, int spec) {
    if (sCardLog) fprintf(stderr, "[%.2f] CARD: event %s %X\n", PortClock_Seconds(), desc == EV_SW ? "Sw" : "Hw", spec);
    SDL_LockMutex(sCardCs);
    if (sCardHead - sCardTail >= 32) { // the queue is full; never seen, as the game waits for each event / черга повна; не траплялося, бо гра чекає на кожну подію
        SDL_UnlockMutex(sCardCs);
        fprintf(stderr, "CARD: event queue full, event dropped\n");
        return;
    }
    sCardQ[sCardHead & 31].desc = desc;
    sCardQ[sCardHead & 31].spec = spec;
    sCardHead++;
    SDL_UnlockMutex(sCardCs);
    SDL_SemPost(sCardEv);
}

static void CardOpen(void) {
    FILE* f;
    if (sCardOk >= 0) return;
    sCardLog = getenv("RRJ_CARDLOG") != NULL;
    sCardCs = SDL_CreateMutex();
    atexit(CardFlush); // in case the window is closed right after a save / на випадок, якщо вікно закриють одразу після збереження
    sCardEv = SDL_CreateSemaphore(0);
    SDL_DetachThread(SDL_CreateThread(CardThread, "rrj_card", NULL)); // runs until exit / працює до виходу
    if (getenv("RRJ_MCD") != NULL) {
        snprintf(sCardPath, sizeof(sCardPath), "%s", getenv("RRJ_MCD"));
    } else {
        // started from the repository root: the card is port/memcard1.mcd; otherwise it is memcard1.mcd in the
        // player data folder (Documents)
        // запуск із кореня репозиторію: карта — port/memcard1.mcd; інакше це memcard1.mcd у теці даних гравця
        // (Документи)
        if (Plat_PathKind("port/src/api_pc.c") == 1) { // started from the repository root / запуск з кореня репозиторію
            snprintf(sCardPath, sizeof(sCardPath), "port/memcard1.mcd");
        } else {
            snprintf(sCardPath, sizeof(sCardPath), "%s/memcard1.mcd", gPortDataDir);
        }
    }
    f = fopen(sCardPath, "rb");
    if (f != NULL && fread(sCard, 1, CARD_SIZE, f) == CARD_SIZE) {
        fclose(f);
        fprintf(stderr, "CARD: %s\n", sCardPath);
    } else {
        if (f != NULL) {
            // a damaged card is kept as .bad, not overwritten / пошкоджену карту зберігаємо як .bad, не перезаписуємо
            char bad[PATH_LEN + 8];
            fclose(f);
            snprintf(bad, sizeof(bad), "%s.bad", sCardPath);
            Plat_ReplaceFile(sCardPath, bad);
            fprintf(stderr, "CARD: %s is damaged, kept as %s\n", sCardPath, bad);
        } else if (Plat_PathKind(sCardPath) != 0) {
            fprintf(stderr, "CARD: cannot read %s, saves are off for this run\n", sCardPath);
            CardFormat();
            sCardPath[0] = 0;
            sCardOk = 1;
            return;
        }
        CardFormat();
        CardSave();
        fprintf(stderr, "CARD: new empty card %s\n", sCardPath);
    }
    sCardOk = 1;
}

// Checks the slot: chan 0 has a card; for any other slot a timeout event is posted
// Перевіряє гніздо: у chan 0 карта є; для будь-якого іншого гнізда надсилаємо подію тайм-ауту
static int CardValid(int chan, unsigned int desc) {
    CardOpen();
    if (chan != 0) {
        CardPost(desc, SPEC_TIMEOUT);
        return 0;
    }
    return 1;
}

void InitCARD(int val) {
    (void)val;
    CardOpen();
}
int StartCARD(void) {
    return 1;
}
int StopCARD(void) {
    return 1;
}
void _bu_init(void) {
}
int _card_auto(int val) {
    return 1;
}
int _card_info(int chan) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_info(%d)\n", chan);
    if (CardValid(chan, EV_SW)) {
        CardPost(EV_SW, sCardNew ? SPEC_NEWCARD : SPEC_IOE);
        sCardNew = 0;
    }
    return 1;
}
int _card_load(int chan) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_load(%d)\n", chan);
    if (CardValid(chan, EV_SW)) {
        CardPost(EV_SW, SPEC_IOE);
    }
    return 1;
}
int _card_clear(int chan) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_clear(%d)\n", chan);
    if (CardValid(chan, EV_HW)) CardPost(EV_HW, SPEC_IOE);
    return 1;
}
int _card_read(int chan, int block, unsigned char* buf) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_read(%d, %d)\n", chan, block);
    if (CardValid(chan, EV_HW)) {
        if (sInSw) CardPost(EV_HW, SPEC_IOE);
        if (block >= 0 && block < CARD_FRAMES) memcpy(buf, sCard + block * 128, 128);
        CardPost(EV_HW, block >= 0 && block < CARD_FRAMES ? SPEC_IOE : SPEC_ERROR);
    }
    return 1;
}
int _card_write(int chan, int block, unsigned char* buf) {
    if (sCardLog > 0) fprintf(stderr, "CARD: _card_write(%d, %d)\n", chan, block);
    if (CardValid(chan, EV_HW)) {
        if (sInSw) CardPost(EV_HW, SPEC_IOE);
        if (block >= 0 && block < CARD_FRAMES) {
            memcpy(sCard + block * 128, buf, 128);
            SDL_AtomicSet(&sCardDirty, 1); // CardThread saves the file once the burst of writes ends / CardThread збереже файл, коли серія записів закінчиться
        }
        CardPost(EV_HW, block >= 0 && block < CARD_FRAMES ? SPEC_IOE : SPEC_ERROR);
    }
    return 1;
}
