#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

u32 D_8005B524;
s32 D_8005B520;
s32 D_8005B1F0;

INCLUDE_RODATA("rodata/musstream", D_80010BF0);

char* P32 D_8005AE68; // names of the two music stream files / імена двох файлів музичного потоку
char* P32 D_8005AE6C;
extern s32 D_8005B4E8;

// Opens both music stream files and starts the SPU stream
// Відкриває обидва файли музичного потоку й запускає SPU-потік
void Music_Open(void) {
    s32 fd0;
    s32 fd1;

    func_80024FF8();
    D_8005B4E8 = 0;
    D_80053658 = 0;
    fd0 = Strm_OpenFile(D_8005AE68);
    if (fd0 < 0) {
        return;
    }
    fd1 = Strm_OpenFile(D_8005AE6C);
    if (fd1 < 0) {
        return;
    }
    D_800CD670.unk30 = -1;
    D_800CD670.unk34 = 1;
    D_800CD670.fd = fd0;
    D_800CD670.pos = 0;
    D_800CD670.unk8 = 8;
    D_800CD670.base = 0;
    D_800CD670.end = File_SizeFd(fd0);
    D_800CD670.fd0 = fd0;
    D_800CD670.fd1 = fd1;
    D_800CD670.unk2C = 0;
    D_8005B1F0 = 0;
    D_800CD670.flags |= 1;
    if (SpuStrm_Init(1, 0x3E80, 2, 0x2000, 3, 8, 4, 0, 7, func_80024F78, 5, 0, 6, 0, 0) >= 0) {
        D_800CD670.unk24 = 0;
    }
}

void func_80024760(void) {
    SpuStrm_Quit();
    File_CloseFd(D_800CD670.fd0);
    File_CloseFd(D_800CD670.fd1);
}

void func_800247A0(void) {
    D_800CD670.unk24 = 2;
    D_8005B524 = (D_800CD670.end + D_8005B510) >> 1;
    func_80024A54(2);
}

// Music stream state machine step (D_800CD670.unk24)
// Крок машини станів музичного потоку (D_800CD670.unk24)
void Music_Step(void) {
    switch (D_800CD670.unk24) {
        case 1:
            D_800CD670.unk24 = 2;
            ((void (*)(void))func_80024A54)(); // called without an argument / викликають без аргументу
            break;
        case 0:
            break;
        case 2:
            if (gSpuStrm.unk40 == 0) {
                gSpuStrm.unk2 = 1;
                func_80020DEC();
                D_800CD670.unk24 = 3;
                if (D_800D7F90.unk0 >= 0) {
                    File_CloseFd(D_800D7F90.unk0);
                }
            } else if (D_8005B520 > 0) {
                MusStrm_Feed(D_8005B520);
            }
            break;
        case 3:
            if (func_80025190() < 4 && func_800249B8()) {
                Music_ReadAhead(func_800251D4());
            }
            break;
    }
}

void func_800248E4(s32 a, s32 b) {
    func_80025038(a, b);
    func_800249C8();
}

void MusSong_SetInPlaylist(s32 i, s32 on) {
    if (i >= 0 && i < gMusSongs.count) {
        if (on) {
            gMusSongs.ent[i].flags |= 1;
        } else {
            gMusSongs.ent[i].flags &= ~1;
        }
    }
}

u32 MusSong_InPlaylist(s32 i) {
    u32 r = 0;

    if (i >= 0 && i < gMusSongs.count) {
        r = gMusSongs.ent[i].flags & 1;
    }
    return r;
}

s32 func_800249B8(void) {
    return D_800CD670.unk34 = 1;
}

void func_800249C8(void) {
    s32 buf;

    if (D_800CD670.unk24 >= 2 && SpuStrm_IsIdle() && gSpuStrm.unk58 && gSpuStrm.unk40) {
        D_800CD670.unk30 = PairQueue_PopLocked(&buf);
        D_800CD670.unk20 = 0;
        func_80024AA0(buf);
        func_80020F9C();
    }
}

void func_80024A54(s32 unused) {
    if (func_80024EF4(-1)) {
        Music_OpenIntro();
        D_8005B520 = 8;
        MusStrm_Feed(8);
    } else {
        D_800CD670.unk24 = 0;
    }
}

void func_80024AA0(s32 p) {
    if (SpuStrm_IsIdle()) {
        SpuStrm_SetActive(p, 0x2000, 0);
        SpuStrm_SetActive(p + 0x2000, 0x2000, 1);
    }
}

void MusSong_GetRange(s32 i, s32* start, s32* end) {
    s32 st = gMusSongs.ent[i].start;

    *start = st;
    *end = st + gMusSongs.ent[i].len;
}

// Random song from the jukebox playlist (bit 0) that has not been played yet (bit 1); when all are played, clears bit
// 1. Returns the index or -1
// Випадкова пісня з плейлиста джукбокса (біт 0), яку ще не грали (біт 1); коли зіграно всі — скидає біт 1. Повертає
// індекс або -1
s32 Music_PickRandom(void) {
    u32 fresh;
    u32 on;
    u32 i;
    u32 f;
    u32 n;
    s32 k;
    u32 t;

    on = 0;
    fresh = 0;
    for (i = 0; i < gMusSongs.count; i++) {
        f = gMusSongs.ent[i].flags;
        on += f & 1;
        k = 0;
        if (f & 1) {
            t = f & 2; // via a variable: otherwise GCC turns !(f & 2) into a shift / через змінну: інакше GCC перетворює !(f & 2) на зсув
            k = t == 0;
        }
        fresh += k;
    }
    if (on == 0) {
        return -1;
    }
    if (fresh == 0) {
        for (i = 0; i < gMusSongs.count; i++) {
            gMusSongs.ent[i].flags &= ~2;
        }
    }
    i = (gMusSongs.count * (GetRCnt(0xF2000002) & 0xFF)) >> 8;
    n = 0;
    while (!(gMusSongs.ent[i].flags & 1) || (gMusSongs.ent[i].flags & 2)) {
        if (n >= gMusSongs.count) {
            break;
        }
        i++;
        n++;
        if (i >= gMusSongs.count) {
            i = 0;
        }
    }
    if (n >= gMusSongs.count) {
        return -1;
    }
    gMusSongs.ent[i].flags |= 2;
    return i;
}

extern s32 D_800CE5D4;
extern u32 D_8005B514;

// Reads ahead the next music stream blocks (at most max blocks of 16 KB)
// Дочитує наступні блоки музичного потоку (не більше max блоків по 16 КБ)
void Music_ReadAhead(u32 max) {
    u32 left;
    u32 n;
    u32 t;

    if (D_800CE5D4 != 0) {
        return;
    }
    left = D_800CD670.unk2C - Strm_Tell((Strm*)&D_800CD670);
    if (left == 0) {
        if (func_80024EF4(-1)) {
            left = D_800CD670.unk2C - Strm_Tell((Strm*)&D_800CD670);
        } else {
            D_800CD670.unk24 = 0;
            SpuStrm_Quit();
        }
    }
    t = left >> 14;
    if (t >= max) {
        n = max;
    } else {
        n = t;
    }
    {
        UnkCD670* m = &D_800CD670;

        m->fd = D_8005B514 < D_8005B524 + m->pos ? m->fd0 : m->fd1;
    }
    Strm_QueueBlocks((Strm*)&D_800CD670, n, 1, 0);
}

extern s8 D_8005365C[];

// Opens DATA\INTRO.ALB as a stream
// Відкриває DATA\INTRO.ALB як потік
void Music_OpenIntro(void) {
    s32 fd;

    D_800D7F90.unk0 = -1;
    if (gGameState->raceMode & 1) {
        return;
    }
    D_800D7F90.unk0 = fd = File_OpenOnDevice("DATA\\INTRO.ALB", gFileDevice);
    if (fd < 0) {
        return;
    }
    D_800D7F90.unk8 = 8;
    D_800D7F90.base = 0;
    D_800D7F90.end = File_SizeFd(fd);
    D_800D7F90.flags = 1;
    D_800D7F90.pos = D_8005B1F0 << 17;
    D_800CD670.pos += D_8005365C[D_8005B1F0] << 14;
}

#ifdef NON_MATCHING
// 21 differences: different s0/s1 allocation and evaluation order of D_8005B520 (the original loads it after the srl).
// Did not help (2026-10-30): declaration order, a separate variable for the difference (20), after = st->pos (21),
// u32/s32 casts, volatile probes of pos and D_8005B520 (19–21); permuter (5 min, 580 → 90) — only with do {} while (0)
// and new_var
// 2026-12-13: s32 before with a (u32) cast, st as a separate assignment, reversed declarations, volatile reads of pos
// and D_8005B520 together — 21 (some differences are a 4-byte data shift due to the function length)
// 2026-12-13 (wave 2): before in a block, st in a block, if/else for st, st->unk0 in the condition, goto, register, the
// difference in before — 18…20 (s0/s1 swapped, D_8005B520 is loaded before the srl)
// Checked against asm 2026-12-14: the logic matches (block by block: operand order, signedness, store sizes and
// offsets).
// 21 розбіжність: інший розподіл s0/s1 і порядок обчислення D_8005B520 (оригінал завантажує його після srl).
// Не допомогли (2026-10-30): порядок оголошень, окрема змінна для різниці (20), after = st->pos (21), касти u32/s32,
// volatile-проби pos і D_8005B520 (19–21); permuter (5 хв, 580 → 90) — лише з do {} while (0) і new_var
// 2026-12-13: s32 before з (u32)-кастом, st окремим присвоєнням, оголошення навпаки, volatile-читання pos і D_8005B520
// разом — 21 (частина розбіжностей — зсув даних на 4 байти через довжину функції)
// 2026-12-13 (хвиля 2): before у блоці, st у блоці, if/else для st, st->unk0 в умові, goto, register, різниця в before
// — 18…20 (s0/s1 навпаки, D_8005B520 завантажено до srl)
// Звірено з asm 2026-12-14: логіка збігається (поблоково: порядок операндів, знаковість, розміри й зміщення записів).
void MusStrm_Feed(s32 n) {
    Strm* st = &D_800D7F90;
    u32 before;

    if (D_800D7F90.unk0 < 0 || (gGameState->raceMode & 1)) {
        st = (Strm*)&D_800CD670;
    }
    before = st->pos;
    Strm_QueueBlocks(st, n, 0, 0);
    D_8005B520 -= (st->pos - before) >> 14;
}
#else
INCLUDE_ASM("asm/nonmatchings/musstream", MusStrm_Feed);
#endif

s32 func_80024EF4(s32 i) {
    s32 start;
    s32 end;

    if (i < 0) {
        D_8005B1F0 = Music_PickRandom();
    } else {
        D_8005B1F0 = i;
    }
    if (D_8005B1F0 < 0 || D_8005B1F0 >= gMusSongs.count) {
        return 0;
    }
    MusSong_GetRange(D_8005B1F0, &start, &end);
    D_800CD670.unk2C = end;
    Strm_Seek((Strm*)&D_800CD670, start);
    return 1;
}

void func_80024F78(s32 x) {
    s32 buf;

    if (x >= 3) {
        if (x < 5) {
            if (D_800CD670.unk30 >= 0) {
                Blk_ReleaseNoCS(D_800CD670.unk30);
                D_800CD670.unk30 = -1;
            }
            D_800CD670.unk30 = PairQueue_PopLocked(&buf);
            if (D_800CD670.unk30 >= 0) {
                func_80024AA0(buf);
                D_800CD670.unk20 = 0;
            } else {
                D_800CD670.unk20 = 1;
            }
        }
    }
}

void func_80024FF8(void) {
    s32 i;

    D_800D7E90.count = 0;
    D_800D7E90.unkF4 = 0;
    D_800D7E90.head = 0;
    for (i = 0; i < 30; i++) {
        D_800D7E90.ent[i].a = -1;
        D_800D7E90.ent[i].b = 0;
    }
}

void func_80025038(s32 a, s32 b) {
    D_800D7E90.ent[D_800D7E90.head].a = a;
    D_800D7E90.ent[D_800D7E90.head].b = b;
    D_800D7E90.head = ++D_800D7E90.head < 30 ? D_800D7E90.head : 0;
    D_800D7E90.count++;
}

s32 PairQueue_PopLocked(s32* out) {
    s32 r;

    D_80053658 = 1;
    r = PairQueue_Pop(out);
    D_80053658 = 0;
    return r;
}

// Takes a pair from queue D_800D7E90: returns a, stores b in *b; -1 if the queue is empty
// Бере пару з черги D_800D7E90: повертає a, у *b — b; -1, якщо черга порожня
s32 PairQueue_Pop(s32* b) {
    s32 i;

    if (D_800D7E90.count > 0) {
        i = D_800D7E90.unkF4;
        D_800D7E90.unkF4 = ++D_800D7E90.unkF4 < 30 ? D_800D7E90.unkF4 : 0;
        if (!D_80053658) {
            EnterCriticalSection();
        }
        D_800D7E90.count--;
        if (!D_80053658) {
            ExitCriticalSection();
        }
        *b = D_800D7E90.ent[i].b;
        return D_800D7E90.ent[i].a;
    }
    *b = 0;
    return -1;
}

s32 func_80025190(void) {
    s32 d = gSpuStrm.numBufs - gSpuStrm.unk40;

    return d + (D_800D7F88[0] + func_80022CEC());
}

s32 func_800251D4(void) {
    return gSpuStrm.unk40 + 2;
}
