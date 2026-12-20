#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"

DataHdr* P32 gStreamGrf;
s32 gStreamGrfWord8;
extern char gStreamGrfName[]; // stream file name / ім'я файлу потоку

// Loads STREAM1.GRF or STREAM2.GRF (for two players)
// Завантажує STREAM1.GRF або STREAM2.GRF (для двох гравців)
void StreamGrf_Load(void) {
    s32 fd;
    s32 size;

    if (gGameState->numPlayers == 2) {
        sprintf(gStreamGrfName, "STREAM2.GRF");
    } else {
        sprintf(gStreamGrfName, "STREAM1.GRF");
    }
    fd = Strm_OpenFile(gStreamGrfName);
    size = File_SizeFd(fd);
    if (gStreamGrf == NULL) {
        gStreamGrf = Mem_Alloc(size, 0);
    }
    File_ReadUnaligned(fd, (u8*)gStreamGrf, size, 0);
    File_CloseFd(fd);
    DataHdr_Relocate(gStreamGrf, size);
    gStreamGrfWord8 = gStreamGrf->unk8;
}

// Frees the track graph
// Звільняє граф траси
void StreamGrf_Free(void) {
    if (gStreamGrf != NULL) {
        Mem_Free(gStreamGrf);
    }
    gStreamGrf = NULL;
}

// Segment i of the track graph
// Сегмент i графа траси
TrackSeg* TrackSeg_Get(s32 i) {
    return &gStreamGrf->segs[i];
}

// Junction i of the track graph
// Перехрестя i графа траси
TrackJunction* TrackJunction_Get(s32 i) {
    return &gStreamGrf->junctions[i];
}

// Turns the offsets in the header of the track graph into addresses
// Перетворює зміщення в заголовку графа траси на адреси
s32 DataHdr_Relocate(DataHdr* h, s32 size) {
    h->junctions = (TrackJunction*)((u8*)h + (u32)h->junctions);
    h->segs = (TrackSeg*)((u8*)h + (u32)h->segs);
    return 1;
}
