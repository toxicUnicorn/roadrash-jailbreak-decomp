#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

DataHdr* P32 D_8005AE64;
s32 D_8005AE60;
extern char D_800D7E80[]; // stream file name / ім'я файлу потоку

// Loads STREAM1.GRF or STREAM2.GRF (for two players)
// Завантажує STREAM1.GRF або STREAM2.GRF (для двох гравців)
void StreamGrf_Load(void) {
    s32 fd;
    s32 size;

    if (gGameState->numPlayers == 2) {
        sprintf(D_800D7E80, "STREAM2.GRF");
    } else {
        sprintf(D_800D7E80, "STREAM1.GRF");
    }
    fd = Strm_OpenFile(D_800D7E80);
    size = File_SizeFd(fd);
    if (D_8005AE64 == NULL) {
        D_8005AE64 = Mem_Alloc(size, 0);
    }
    File_ReadUnaligned(fd, (u8*)D_8005AE64, size, 0);
    File_CloseFd(fd);
    DataHdr_Relocate(D_8005AE64, size);
    D_8005AE60 = D_8005AE64->unk8;
}

void func_800245B4(void) {
    if (D_8005AE64 != NULL) {
        Mem_Free(D_8005AE64);
    }
    D_8005AE64 = NULL;
}

TrackSeg* TrackSeg_Get(s32 i) {
    return &D_8005AE64->segs[i];
}

TrackJunction* TrackJunction_Get(s32 i) {
    return &D_8005AE64->junctions[i];
}

s32 DataHdr_Relocate(DataHdr* h, s32 size) {
    h->junctions = (TrackJunction*)((u8*)h + (u32)h->junctions);
    h->segs = (TrackSeg*)((u8*)h + (u32)h->segs);
    return 1;
}
