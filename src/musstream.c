#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

u32 gMusicMidPos;
s32 gMusicBlocksLeft;
s32 gSongNo;

INCLUDE_RODATA("rodata/musstream", D_80010BF0);

char* P32 gAlbumFile1; // names of the two music stream files / імена двох файлів музичного потоку
char* P32 gAlbumFile2;
extern s32 gMusicOpening;

// Opens both music stream files and starts the SPU stream
// Відкриває обидва файли музичного потоку й запускає SPU-потік
void Music_Open(void) {
    s32 fd0;
    s32 fd1;

    PairQueue_Reset();
    gMusicOpening = 0;
    gPairQueueLocked = 0;
    fd0 = Strm_OpenFile(gAlbumFile1);
    if (fd0 < 0) {
        return;
    }
    fd1 = Strm_OpenFile(gAlbumFile2);
    if (fd1 < 0) {
        return;
    }
    gMusicStrm.curBlock = -1;
    gMusicStrm.nextSong = 1;
    gMusicStrm.fd = fd0;
    gMusicStrm.pos = 0;
    gMusicStrm.unk8 = 8;
    gMusicStrm.base = 0;
    gMusicStrm.end = File_SizeFd(fd0);
    gMusicStrm.fd0 = fd0;
    gMusicStrm.fd1 = fd1;
    gMusicStrm.songEnd = 0;
    gSongNo = 0;
    gMusicStrm.flags |= 1;
    if (SpuStrm_Init(1, 0x3E80, 2, 0x2000, 3, 8, 4, 0, 7, Music_TakeBlock, 5, 0, 6, 0, 0) >= 0) {
        gMusicStrm.state = 0;
    }
}

// Stops the music stream and closes both its files
// Зупиняє потік музики й закриває обидва його файли
void Music_Close(void) {
    SpuStrm_Quit();
    File_CloseFd(gMusicStrm.fd0);
    File_CloseFd(gMusicStrm.fd1);
}

// Starts the race music; the read-ahead threshold is the middle of the stream
// Запускає музику гонки; поріг читання наперед — середина потоку
void Music_Start(void) {
    gMusicStrm.state = 2;
    gMusicMidPos = (gMusicStrm.end + gReplayFileSize) >> 1;
    Music_StartRandom(2);
}

// Music stream state machine step (gMusicStrm.unk24)
// Крок машини станів музичного потоку (gMusicStrm.unk24)
void Music_Step(void) {
    switch (gMusicStrm.state) {
        case 1:
            gMusicStrm.state = 2;
            ((void (*)(void))Music_StartRandom)(); // called without an argument / викликають без аргументу
            break;
        case 0:
            break;
        case 2:
            if (gSpuStrm.freeBufs == 0) {
                gSpuStrm.ready = 1;
                SpuStrm_StartIfReady();
                gMusicStrm.state = 3;
                if (gIntroStrm.fd >= 0) {
                    File_CloseFd(gIntroStrm.fd);
                }
            } else if (gMusicBlocksLeft > 0) {
                MusStrm_Feed(gMusicBlocksLeft);
            }
            break;
        case 3:
            if (Music_CountPending() < 4 && Music_RequestNext()) {
                Music_ReadAhead(Music_WantedBlocks());
            }
            break;
    }
}

// A music block has been read: queues it and starts playing if the stream is idle
// Прочитано блок музики: ставить його в чергу й починає відтворення, якщо потік простоює
void Music_OnBlockRead(s32 a, s32 b) {
    PairQueue_Push(a, b);
    Music_PlayIfIdle();
}

// Puts song i on the playlist or takes it off
// Додає пісню i до списку відтворення або прибирає з нього
void MusSong_SetInPlaylist(s32 i, s32 on) {
    if (i >= 0 && i < gMusSongs.count) {
        if (on) {
            gMusSongs.ent[i].flags |= 1;
        } else {
            gMusSongs.ent[i].flags &= ~1;
        }
    }
}

// Whether song i is on the playlist
// Чи є пісня i у списку відтворення
u32 MusSong_InPlaylist(s32 i) {
    u32 r = 0;

    if (i >= 0 && i < gMusSongs.count) {
        r = gMusSongs.ent[i].flags & 1;
    }
    return r;
}

// Sets flag unk34, as Music_Step reads it
// Встановлює прапорець unk34, який читає Music_Step
s32 Music_RequestNext(void) {
    return gMusicStrm.nextSong = 1;
}

// Starts the next queued block if the SPU stream is idle and can take it
// Запускає наступний блок із черги, якщо потік SPU вільний і може його прийняти
void Music_PlayIfIdle(void) {
    s32 buf;

    if (gMusicStrm.state >= 2 && SpuStrm_IsIdle() && gSpuStrm.canWrite && gSpuStrm.freeBufs) {
        gMusicStrm.curBlock = PairQueue_PopLocked(&buf);
        gMusicStrm.starved = 0;
        Music_SetBlock(buf);
        SpuStrm_Kick();
    }
}

// Picks a random song and begins to read it: the intro, then 8 blocks; without songs turns the music off
// Вибирає випадкову пісню й починає її читати: вступ, тоді 8 блоків; якщо пісень немає, вимикає музику
void Music_StartRandom(s32 unused) {
    if (Music_SelectSong(-1)) {
        Music_OpenIntro();
        gMusicBlocksLeft = 8;
        MusStrm_Feed(8);
    } else {
        gMusicStrm.state = 0;
    }
}

// Hands a block to the idle SPU stream: 0x2000 bytes for each of the two channels
// Віддає блок вільному потоку SPU: по 0x2000 байтів на кожен із двох каналів
void Music_SetBlock(s32 p) {
    if (SpuStrm_IsIdle()) {
        SpuStrm_SetActive(p, 0x2000, 0);
        SpuStrm_SetActive(p + 0x2000, 0x2000, 1);
    }
}

// Start and end of song i in the music file
// Початок і кінець пісні i у файлі музики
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

extern s32 gMusicHold;
extern u32 gReplayStart;

// Reads ahead the next music stream blocks (at most max blocks of 16 KB)
// Дочитує наступні блоки музичного потоку (не більше max блоків по 16 КБ)
void Music_ReadAhead(u32 max) {
    u32 left;
    u32 n;
    u32 t;

    if (gMusicHold != 0) {
        return;
    }
    left = gMusicStrm.songEnd - Strm_Tell((Strm*)&gMusicStrm);
    if (left == 0) {
        if (Music_SelectSong(-1)) {
            left = gMusicStrm.songEnd - Strm_Tell((Strm*)&gMusicStrm);
        } else {
            gMusicStrm.state = 0;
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
        MusicStrm* m = &gMusicStrm;

        m->fd = gReplayStart < gMusicMidPos + m->pos ? m->fd0 : m->fd1;
    }
    Strm_QueueBlocks((Strm*)&gMusicStrm, n, 1, 0);
}

extern s8 gSongStartBlock[];

// Opens DATA\INTRO.ALB as a stream
// Відкриває DATA\INTRO.ALB як потік
void Music_OpenIntro(void) {
    s32 fd;

    gIntroStrm.fd = -1;
    if (gGameState->raceMode & 1) {
        return;
    }
    gIntroStrm.fd = fd = File_OpenOnDevice("DATA\\INTRO.ALB", gFileDevice);
    if (fd < 0) {
        return;
    }
    gIntroStrm.kind = 8;
    gIntroStrm.base = 0;
    gIntroStrm.end = File_SizeFd(fd);
    gIntroStrm.flags = 1;
    gIntroStrm.pos = gSongNo << 17;
    gMusicStrm.pos += gSongStartBlock[gSongNo] << 14;
}

// Queues n blocks of the music stream: of the song file gIntroStrm if it is open, otherwise (or in a mode with bit 1 of
// raceMode) of the main file gMusicStrm; gMusicBlocksLeft counts down the blocks (16 KB) still to be queued
// Ставить у чергу n блоків музичного потоку: з файлу пісні gIntroStrm, якщо його відкрито, інакше (або в режимі з бітом
// 1 у raceMode) з основного файлу gMusicStrm; gMusicBlocksLeft зменшується на кількість поставлених блоків (по 16 КБ)
void MusStrm_Feed(s32 n) {
    Strm* st = &gIntroStrm;
    u32 before;
    s32 blocks;

    if (gIntroStrm.fd < 0 || (gGameState->raceMode & 1)) {
        Strm* music = (Strm*)&gMusicStrm;

        before = music->pos;
        Strm_QueueBlocks(music, n, 0, 0);
        blocks = (music->pos - before) >> 14;
    } else {
        before = st->pos;
        Strm_QueueBlocks(st, n, 0, 0);
        blocks = (st->pos - before) >> 14;
    }
    gMusicBlocksLeft -= blocks;
}

// Puts the stream at the start of song i (negative — a random one). 0 — no such song
// Ставить потік на початок пісні i (від'ємне — випадкова). 0 — такої пісні немає
s32 Music_SelectSong(s32 i) {
    s32 start;
    s32 end;

    if (i < 0) {
        gSongNo = Music_PickRandom();
    } else {
        gSongNo = i;
    }
    if (gSongNo < 0 || gSongNo >= gMusSongs.count) {
        return 0;
    }
    MusSong_GetRange(gSongNo, &start, &end);
    gMusicStrm.songEnd = end;
    Strm_Seek((Strm*)&gMusicStrm, start);
    return 1;
}

// In states 3 and 4 releases the block that has been playing and takes the next one from the queue
// У станах 3 і 4 звільняє блок, що грав, і бере з черги наступний
void Music_TakeBlock(s32 x) {
    s32 buf;

    if (x >= 3) {
        if (x < 5) {
            if (gMusicStrm.curBlock >= 0) {
                Blk_ReleaseNoCS(gMusicStrm.curBlock);
                gMusicStrm.curBlock = -1;
            }
            gMusicStrm.curBlock = PairQueue_PopLocked(&buf);
            if (gMusicStrm.curBlock >= 0) {
                Music_SetBlock(buf);
                gMusicStrm.starved = 0;
            } else {
                gMusicStrm.starved = 1;
            }
        }
    }
}

// Empties the queue of music blocks
// Спорожнює чергу блоків музики
void PairQueue_Reset(void) {
    s32 i;

    gMusicBlocks.count = 0;
    gMusicBlocks.tail = 0;
    gMusicBlocks.head = 0;
    for (i = 0; i < 30; i++) {
        gMusicBlocks.ent[i].a = -1;
        gMusicBlocks.ent[i].b = 0;
    }
}

// Adds the pair (a, b) to the ring of 30 entries
// Додає пару (a, b) до кільця з 30 записів
void PairQueue_Push(s32 a, s32 b) {
    gMusicBlocks.ent[gMusicBlocks.head].a = a;
    gMusicBlocks.ent[gMusicBlocks.head].b = b;
    gMusicBlocks.head = ++gMusicBlocks.head < 30 ? gMusicBlocks.head : 0;
    gMusicBlocks.count++;
}

// PairQueue_Pop with flag gPairQueueLocked raised
// PairQueue_Pop із піднятим прапорцем gPairQueueLocked
s32 PairQueue_PopLocked(s32* out) {
    s32 r;

    gPairQueueLocked = 1;
    r = PairQueue_Pop(out);
    gPairQueueLocked = 0;
    return r;
}

// Takes a pair from queue gMusicBlocks: returns a, stores b in *b; -1 if the queue is empty
// Бере пару з черги gMusicBlocks: повертає a, у *b — b; -1, якщо черга порожня
s32 PairQueue_Pop(s32* b) {
    s32 i;

    if (gMusicBlocks.count > 0) {
        i = gMusicBlocks.tail;
        gMusicBlocks.tail = ++gMusicBlocks.tail < 30 ? gMusicBlocks.tail : 0;
        if (!gPairQueueLocked) {
            EnterCriticalSection();
        }
        gMusicBlocks.count--;
        if (!gPairQueueLocked) {
            ExitCriticalSection();
        }
        *b = gMusicBlocks.ent[i].b;
        return gMusicBlocks.ent[i].a;
    }
    *b = 0;
    return -1;
}

// Blocks in the SPU buffer, in the queue and still being read
// Скільки блоків у буфері SPU, у черзі та ще читається
s32 Music_CountPending(void) {
    s32 d = gSpuStrm.numBufs - gSpuStrm.freeBufs;

    return d + (gMusicPending[0] + Stream_CountMusicReads());
}

// How many blocks should be pending
// Скільки блоків має бути в роботі
s32 Music_WantedBlocks(void) {
    return gSpuStrm.freeBufs + 2;
}
