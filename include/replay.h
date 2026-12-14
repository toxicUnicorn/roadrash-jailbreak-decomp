#ifndef REPLAY_H
#define REPLAY_H

// replay.c types needed by other TUs
// Типи replay.c, потрібні іншим TU
#include "common.h"
#include "game.h"
#include "cddir.h"

typedef struct {
    /* 0x0 */ u8 pad0[4];
    /* 0x4 */ Ent6 ent[4];
} Ent6List;

// replay.c functions called by other TUs
// Функції replay.c, які викликають інші TU
void Replay_ApplyEnt6List(Ent6List* l, s32 idx);

#endif // REPLAY_H
