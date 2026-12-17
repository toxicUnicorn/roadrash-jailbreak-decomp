#ifndef HEAP_H
#define HEAP_H

#include "common.h"

// Free heap block; in an allocated block the first word is the size, the data follows it.
// Port: the header assumes 32-bit pointers; on 64 bits it must be widened.
// Вільний блок купи; у зайнятому блоці перше слово — розмір, дані йдуть за ним.
// Порт: заголовок розрахований на 32-бітні вказівники, на 64 бітах його треба розширити.
typedef struct HeapBlock {
    /* 0x0 */ struct HeapBlock* P32 next;
    /* 0x4 */ u32 size;
} HeapBlock;

// Heap arena
// Арена купи
typedef struct {
    /* 0x0 */ HeapBlock* P32 free;
    /* 0x4 */ s32 unk4;
    /* 0x8 */ u8* P32 end;
    /* 0xC */ u8* P32 start;
} Heap;

extern Heap gHeaps[];
extern u8* P32 gHeapBase;
extern u32 gHeapSize;

void Heap_Init(u8* base, u32 size, s32 idx);
void* Heap_Alloc(u32 size, s32 idx);
void Heap_Free(HeapBlock* b);
void Heap_InitDefault(void);
void* Mem_Alloc(u32 size, u32 kind);
s32 Mem_Free(void* p);
void* Mem_Alloc1(u32 size);
s32 Mem_Free1(void* p);
void* Mem_Copy8(void* dst, void* src, s32 size); // byte by byte / побайтово
void* Mem_Copy32(void* dst, void* src, s32 size); // by words / словами
void* Mem_Set8(void* dst, s32 c, s32 size);
void* Mem_Set32(void* dst, u32 c, s32 size); // size is a multiple of 4 / size кратний 4

#endif /* HEAP_H */
