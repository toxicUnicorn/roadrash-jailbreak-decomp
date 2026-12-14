#ifndef VLC_H
#define VLC_H

// vlc.c types needed by other TUs
// Типи vlc.c, потрібні іншим TU
#include "common.h"
#include "game.h"
#include "cddir.h"

// vlc.c functions called by other TUs
// Функції vlc.c, які викликають інші TU
void Vlc_Follow(Racer* o);

s32 Vlc_Decode(u16* src, u16* dst);

#endif // VLC_H
