// Draft (overlay G): 64 differing instructions, of which 4 are real (the rest is a 2-instruction shift). The original
// computes unk2E as 1 − 1 at run time (`move a0,a1; addiu a0,a0,-1`, where a1 = 1), while ours has GCC fold it to zero.
// Did not help (2026-10-30): unk2C = unk1C/unk20/unk24 (33, but 18 structural — GCC re-reads the field), (unk2C = 1) -
// 1, (unk2C = unk1C) - 1, unk24 = unk2C = 1 (31/23)
// Updates the panorama strips for player 1's camera angle: columns col0/col1 (110 per circle), the route segment from
// gReplayCur; on a new segment recomputes the strips (like Pano_IndexStrips) and resets the decoding window, otherwise
// shifts it via Pano_RingBandShift
// Чернетка (оверлей G): 64 розбіжні інструкції, з них справжніх 4 (решта — зсув на 2 інструкції). Оригінал рахує unk2E
// як 1 − 1 під час виконання (`move a0,a1; addiu a0,a0,-1`, де a1 = 1), а в нас GCC згортає це в нуль.
// Не допомогли (2026-10-30): unk2C = unk1C/unk20/unk24 (33, але 18 структурних — GCC перечитує поле), (unk2C =
// 1) - 1, (unk2C = unk1C) - 1, unk24 = unk2C = 1 (31/23)
// Оновлює смуги панорами для кута камери гравця 1: колонки col0/col1 (110 на коло), відрізок маршруту з gReplayCur; на
// новому відрізку перераховує смуги (як Pano_IndexStrips) і скидає вікно декодування, інакше зсуває його за
// Pano_RingBandShift
extern Unk3478* gReplayCur;
extern s32 gPanoVramX;
extern s32 gPanoVramY;
s32 Pano_SelectSlot(s32 id, s32 y);
s32 Pano_RingBandShift(s16 a, s16 b, s16 c, s16 d);
void func_800662BC(void);

void func_80065174(void) {
    s32 v;
    s32 seg;
    s32 pos;
    s16 r;
    s32 cnt;
    s32 acc;
    s32 i;
    u8* src;

    if (gPanoState->unk18 != 0) {
        return;
    }
    v = ((*(s16*)((u8*)gCams[0] + 0x7C) - 0x1BB) & 0xFFF) * 110 / 4096;
    gPanoState->col1 = v + 0x18;
    gPanoState->col0 = v;
    if (v + 0x18 >= 110) {
        gPanoState->col1 = v - 0x56;
    }
    seg = gReplayCur->unk48;
    pos = gReplayCur->unk44 << 6;
    gPanoState->cur = Pano_SelectSlot(seg, pos);
    if (gPanoState->cur == -1) {
        gPanoState->prev = -1;
        return;
    }
    gPanoState->seg = seg;
    gPanoState->pos = pos;
    if (gPanoState->cur != gPanoState->prev) {
        ((void (*)(s32))Pano_CameraStub)(0xFF00);
        cnt = 0;
        acc = 0;
        i = 0;
        src = gPanoState->bits + 8;
        gPanoState->prev = gPanoState->cur;
        for (; i < 110; i++) {
            u8* e;

            if (!(i & 1)) {
                acc = 0;
            }
            gPanoState->acc[i] = acc;
            gPanoState->total[i] = cnt;
            e = *(gPanoState->ent + i / 2);
            if (e != NULL) {
                u8* h = e + 8;
                s32 n = 0;
                s32 sh = 6;
                s32 first = 1;
                s32 j;

                gPanoState->first[i] = 0;
                for (j = 0; j < 8; j++) {
                    s32 b = (*src >> sh) & 3;

                    if (b != 0) {
                        n++;
                        if (b == 2) {
                            cnt++;
                        }
                        if (first) {
                            first = 0;
                            gPanoState->first[i] = j;
                        }
                    }
                    sh -= 2;
                    if (sh < 0) {
                        sh = 6;
                        src++;
                    }
                }
                if (*(s32*)(h + 4) != 0 || n == 0) {
                    acc += n << 9;
                    gPanoState->count[i] = n;
                }
            }
        }
        gPanoState->unk1E = 0x1A;
        gPanoState->unk24 = 1;
        gPanoState->unk26 = 0;
        gPanoState->unk20 = 1;
        gPanoState->unk1C = 1;
        gPanoState->loX = gPanoVramX;
        gPanoState->loY = gPanoVramY;
        gPanoState->hiX = gPanoVramX;
        gPanoState->hiY = gPanoVramY + 0x10;
        gPanoState->unk14 = -1;
        gPanoState->ringLo = gPanoState->col0 / 2 * 2;
        gPanoState->ringHi = gPanoState->ringLo - 1;
        gPanoState->unk2C = 1;
        gPanoState->unk2E = gPanoState->unk2C - 1;
        gPanoState->unk2A = gPanoState->col0;
        func_800662BC();
    } else if (gPanoState->col0 != gPanoState->unk2A) {
        r = Pano_RingBandShift(gPanoState->ringLo, gPanoState->ringHi, gPanoState->col0, gPanoState->col1);
        gPanoState->unk1E = r;
        if (r != 0) {
            if (r < 0) {
                gPanoState->unk1E = -r;
                gPanoState->unk1C = 0;
            } else {
                gPanoState->unk1C = 1;
            }
            func_800662BC();
        }
        gPanoState->unk2A = gPanoState->col0;
    }
}
