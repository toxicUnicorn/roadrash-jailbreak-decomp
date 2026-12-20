#include "common.h"
#include "main.h"
#include "heap.h"

// Heap: gHeaps arenas (Heap_*), Mem_* wrappers for the main arena and arena 1
// Купа: арени gHeaps (Heap_*), обгортки Mem_* для основної арени та арени 1
s32 gHeapFreedBytes; // how many bytes were returned to the heap / скільки байтів повернуто в купу

// Initializes arena idx: all the space (aligned to 8) becomes one free block
// Ініціалізує арену idx: увесь простір (вирівняний до 8) стає одним вільним блоком
void Heap_Init(u8* base, u32 size, s32 idx) {
    HeapBlock* b;

    size &= ~7;
    gHeaps[idx].start = base;
    gHeaps[idx].end = base + size;
    b = (HeapBlock*)gHeaps[idx].start;
    gHeaps[idx].free = b;
    b->next = NULL;
    b->size = gHeaps[idx].end - gHeaps[idx].start;
}

// First free block of heap idx that is big enough (sizes are multiples of 8); NULL — no memory
// Перший вільний блок купи idx достатнього розміру (розміри кратні 8); NULL — пам'яті немає
void* Heap_Alloc(u32 size, s32 idx) {
    Heap* h = &gHeaps[idx];
    HeapBlock* P32* link = &h->free;
    HeapBlock* b = h->free;
    HeapBlock* rest;

    size = (size + 11) & ~7;
    while (b != NULL) {
        if (b->size == size) {
            *link = b->next;
            *(u32*)b = size;
            return &b->size;
        }
        if (size < b->size) {
            rest = (HeapBlock*)((u8*)b + size);
            *link = rest;
            rest->next = b->next;
            rest->size = b->size - size;
            *(u32*)b = size;
            return &b->size;
        }
        link = &b->next;
        b = b->next;
    }
    printf("Malloc Failed trying to allocate %ld(%x) bytes\n", size, size);
    return NULL;
}

// Returns a block to the free list of arena 0 (sorted by address) and merges it with its neighbors
// Повертає блок у вільний список арени 0 (відсортований за адресою) і зливає із сусідами
void Heap_Free(HeapBlock* b) {
    HeapBlock* prev;
    HeapBlock* cur;
    u32 size;
    s32 h = 0; // arena; as a variable (rather than 0 in the index) it gives `move v0,zero; sll`, as in the original / арена; як змінна (а не 0 в індексі) дає `move v0,zero; sll`, як в оригіналі

    if (b != NULL) {
        b = (HeapBlock*)((u8*)b - 4);
        size = *(u32*)b;
        gHeapFreedBytes += size;
        cur = gHeaps[h].free;
        prev = NULL;
        while (cur != NULL && cur < b) {
            prev = cur;
            cur = cur->next;
        }
        if (prev != NULL && (u8*)prev + prev->size == (u8*)b) {
            prev->size += size;
        } else {
            b->size = size;
            b->next = cur;
            if (prev != NULL) {
                prev->next = b;
            } else {
                gHeaps[h].free = b;
            }
            prev = b;
        }
        if (cur != NULL && (u8*)prev + prev->size == (u8*)cur) {
            prev->size += cur->size;
            prev->next = cur->next;
        }
    }
}

// Prepares the only heap
// Готує єдину купу
void Heap_InitDefault(void) {
    Heap_Init(gHeapBase, gHeapSize, 0);
}

// Allocates size bytes; kinds 0 and 1 use the same heap. NULL — no memory or size 0
// Виділяє size байтів; види 0 і 1 беруть ту саму купу. NULL — пам'яті немає або розмір 0
void* Mem_Alloc(u32 size, u32 kind) {
    void* p = NULL;

    if (size == 0) {
        return p;
    }
    if (kind < 2) {
        p = Heap_Alloc(size, 0);
    }
    return p;
}

// Frees p; -1 for NULL
// Звільняє p; для NULL повертає -1
s32 Mem_Free(void* p) {
    if (p == NULL) {
        return -1;
    }
    Heap_Free(p);
    return 0;
}

// Mem_Alloc of kind 1
// Mem_Alloc виду 1
void* Mem_Alloc1(u32 size) {
    return Mem_Alloc(size, 1);
}

// The same as Mem_Free
// Те саме, що Mem_Free
s32 Mem_Free1(void* p) {
    return Mem_Free(p);
}
