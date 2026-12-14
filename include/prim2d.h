#ifndef PRIM2D_H
#define PRIM2D_H

// prim2d.c functions (screen primitives, sun glare, marker) called by other TUs
// Функції prim2d.c (екранні примітиви, відблиск сонця, маркер), які викликають інші TU
#include "trackobj.h"

void Mat3_SetIdentity(Mat* m);
void SunFlare_Init(void);
void Marker_Draw(SVec16* v, u32* ot, s32 k);
void Sun_DrawFlare(Point16* a, u32* ot, s32 k);
void SunFlare_ReadVram(s32 i, Point16* p);

#endif // PRIM2D_H
