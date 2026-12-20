#ifndef CDIO_H
#define CDIO_H

// CD access: directory cache, sector reads, the stream command queue and open streams (cddir.c, file.c,
// stream.c)
// Доступ до CD: кеш каталогу, читання секторів, черга команд потоку й відкриті потоки (cddir.c, file.c,
// stream.c)
#include "common.h"
#include "game.h"
#include "main.h"

// CD directory cache entry: a file is looked up by the path hash
// Запис кешу каталогу CD: файл шукають за хешем шляху
typedef struct {
    /* 0x0 */ s32 lba;
    /* 0x4 */ s32 size;
    /* 0x8 */ u32 hash;
} CdDirEntry;

// ISO 9660 directory record; multi-byte fields are unaligned
// Запис каталогу ISO 9660; багатобайтові поля не вирівняні
typedef struct {
    /* 0x00 */ u8 len;
    /* 0x01 */ u8 extLen;
    /* 0x02 */ s32 lba __attribute__((packed));
    /* 0x06 */ s32 lbaBE __attribute__((packed));
    /* 0x0A */ s32 size __attribute__((packed));
    /* 0x0E */ s32 sizeBE __attribute__((packed));
    /* 0x12 */ u8 date[7];
    /* 0x19 */ u8 flags; // bit 1 — directory / біт 1 — каталог
    /* 0x1A */ u8 unitSize;
    /* 0x1B */ u8 gap;
    /* 0x1C */ u8 volSeq[4];
    /* 0x20 */ u8 nameLen;
    /* 0x21 */ char name[1];
} IsoDirRec;

extern char gPathCdRoot[]; // "" — root / "" — корінь

extern char gFmtCdPath[]; // "%s\\%s"

s32 Cd_PosToLba(CdlLOC* loc);

void CdRead_SetLba(s32 lba);

void CdRead_Sync(void* buf, s32 size);

void CdRead_Resume(void);

void walkCDDirectory(s32 lba, s32 size, s32 arg2, char* path);

int toupper(int c);

u32 CdDir_Hash(char* path);

void CdDir_Alloc(s32 n);

void CdDir_ReadSector(s32 lba, void* buf);

extern char gPathGlobals[]; // data directory / каталог даних

// gStrmCmds stream queue command: asynchronous file read. kind is passed to cb;
// for kind 0x200 the free slot is not checked, kind 8 commands are counted by gNumMusicReads
// Команда черги потоку gStrmCmds: асинхронне читання файлу. kind передають у cb;
// для kind 0x200 вільний слот не перевіряють, команди kind 8 лічить gNumMusicReads
typedef struct {
    /* 0x00 */ s32 kind;
    /* 0x04 */ s32 fd;
    /* 0x08 */ s32 pos;
    /* 0x0C */ s32 arg0;
    /* 0x10 */ void* P32 buf;
    /* 0x14 */ s32 arg2;
    /* 0x18 */ void (* P32 cb)(s32, s32, s32); // after the read / після читання
    /* 0x1C */ u32 size;
} StreamReq;

s32 StrmCmd_Pop(StreamReq* P32* out);

extern volatile s32 gCdBusy; // CD busy flag, cleared by the callback / зайнятість CD, скидає колбек

void Stream_ClearQueue(void);

s32 Cd_WaitIdle(s32);

s32 Stream_Cancel(s32);

void Stream_NextCmd(s32);

void Stream_ReadDone(void);

extern s32 gStrmCmdWrite;

extern u32 gStrmCmdRead; // gStrmCmds queue head / голова черги gStrmCmds

extern s32 gStrmCmdCount;

extern s32 gNumMusicReads;

// Open stream: position within [base, end)
// Відкритий потік: позиція в межах [base, end)
typedef struct {
    /* 0x00 */ s32 fd;
    /* 0x04 */ u32 pos;
    /* 0x08 */ s32 kind;
    /* 0x0C */ u32 base;
    /* 0x10 */ u32 end;
    /* 0x14 */ u32 flags; // bit 1 — end / біт 1 — кінець
} Strm;

void Strm_InitFiles(void);

void Strm_SetEof(Strm* s);

void Strm_ClearEof(Strm* s);

char* strcat(char*, const char*);

typedef struct {
    /* 0x00 */ volatile u32 flags; // bit 8 — stream paused (?) / біт 8 — потік на паузі (?)
    /* 0x04 */ u8 pad4[0x18 - 0x4];
} StrmFlags;

typedef struct {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ s32 unk4;
} BlkRef;

extern StrmFlags gStrmFlags[];

s32 CdReadCallback(s32);

s32 Strm_QueueBlocks(Strm* s, s32 n, s32 a, s32 b);

s32 Stream_CountMusicReads(void);

void CdDir_Init(s32 n);
s32 CdDir_Find(char* path, s32* lba, s32* size);

void Stream_Init(void);
s32 Stream_Shutdown(s32 a);
void Stream_StartRead(StreamReq* r);
s32 Stream_CheckTimeout(void);
void Cd_SetDoubleSpeed(void);
void Race_OpenStreams(void);
void Race_CloseStreams(void);
void Race_StartStreams(void);
void Race_StepStreams(void);
s32 Strm_OpenFile(char* name);
u32 Strm_Tell(Strm* s);
u32 Strm_Seek(Strm* s, u32 off);
u32 Strm_CheckEof(Strm* s);
void Blk_ReleaseList(BlkRef* P32* list, s32 n);

#endif // CDIO_H
