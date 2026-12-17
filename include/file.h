#ifndef FILE_H
#define FILE_H

#include "common.h"
#include "psyq.h"

#define FILE_MAX 16

// Open file in the gFiles table
// Відкритий файл у таблиці gFiles
typedef struct {
    /* 0x00 */ u32 flags; // bit 0 — busy, bit 1 — end of file / біт 0 — зайнятий, біт 1 — кінець файлу
    /* 0x04 */ s32 lba; // first sector of the file (from the track start) / перший сектор файлу (від початку доріжки)
    /* 0x08 */ s32 pos;
    /* 0x0C */ s32 size;
    /* 0x10 */ s32 handle; // upper 16 bits — type (1 — PCdrv), lower — id / старші 16 бітів — тип (1 — PCdrv), молодші — id
} FileEntry;

extern FileEntry gFiles[FILE_MAX];
extern s32 gFileVerbose; // print debug messages / друкувати налагоджувальні повідомлення

// File_* level: fd is an index into gFiles. Only File_Close and PSXFILE_Read check fd bounds.
// Рівень File_*: fd — індекс у gFiles. Межі fd перевіряють лише File_Close і PSXFILE_Read.
s32 File_Init(s32, s32, void*);
s32 File_Exists(char* name);
s32 File_OpenOnDevice(char* name, s32 device);
s32 File_OpenOnDevice2(char* name, s32 device);
s32 File_CloseFd(s32 fd);
s32 File_SetDataDir(void*);
s32 File_SeekFd(s32 fd, s32 offset, s32 whence);
s32 File_LoadAllocOnDevice(char* name, s32 device, void* P32* buf, s32* size, s32 arg4);
s32 File_ReadFileDeviceToBuf(char* path, s32 device, void* addr, s32* size);
s32 File_ReadUnaligned(s32 fd, u8* dst, s32 len, s32 unused);
s32 File_ReadAsync(s32 fd, void* buf, u32 size, void (*cb)(void));
s32 File_SizeFd(s32 fd);
s32 File_GetCdLoc(CdlLOC* loc, s32 fd);
void File_InitTable(void);
s32 File_Open(char* name);
s32 File_OpenAlt(char* name);
void File_Close(u32 fd);
s32 File_LoadAlloc(char* name, void* P32* buf);
s32 File_SeekCd(s32 fd, s32 offset, s32 whence);
s32 File_IsEof(s32 fd);
s32 File_GetLba(s32 fd);
// An absolute path ('\' or 'X:') is copied as is, otherwise dir and name are joined
// Абсолютний шлях ('\' або 'X:') копіює як є, інакше склеює dir і name
void File_MakePath(char* dst, char* dir, char* name);

// PSXFILE_* level: CD or PCdrv. For the port it is replaced by an stdio implementation.
// Рівень PSXFILE_*: CD або PCdrv. Для порту його замінює реалізація на stdio.
void PSXFILE_Init(void);
s32 PSXFILE_Open(char* name, s32* lba, s32* size, s32 mode);
void PSXFILE_Close(u32 handle);
s32 PSXFILE_Read(u32 fd, u32 size, void* buf);
s32 PSXFILE_ReadAsync(s32 fd, u32 size, void* buf, void (*cb)(void));
s32 PSXFILE_Filesize(s32 fd);
s32 PSXFILE_Seek(s32 fd, s32 offset, s32 whence);
s32 PSXFILE_Tell(s32 fd);
s32 PSXFILE_Handle(s32 fd);
void PSXFILE_UpdateEof(s32 fd);
void PSXFILE_AsyncDone(void);
s32 PSXFILE_Write(void);
void PSXFILE_SyncReadDone(void);
s32 PSXFILE_ReadSync(s32 handle, s32 lba, s32 pos, void* buf, s32 size);
s32 PSXFILE_ReadAsyncRaw(s32 handle, s32 lba, s32 pos, void* buf, s32 size, void (*cb)(void));
void PSXFILE_SeekRaw(s32 handle, s32 lba, s32 pos);
void PSXFILE_InitCd(s32);
void PCclose(s32);

// CD directory cache (cddir.c)
// Кеш каталогу CD (cddir.c)
void CdDir_Init(s32 n);
s32 CdDir_Find(char* path, s32* lba, s32* size);

#endif /* FILE_H */
