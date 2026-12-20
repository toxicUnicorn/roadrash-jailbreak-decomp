// Draft (solo, 2026-10-29): 115 structural of 707 (the first version per Ghidra — 154). Streaming of panorama strips
// (gPanoState) forwards and backwards via LoadImage into rectangle gPanoStripRect. In the "backwards" branch for i >= 0x6D
// the original has a loop with no effect (skipping fields 2 in bits) — that is how it is in the binary. Remaining: n on
// the stack, lim in s8 (ours the other way round).
// Чернетка (соло, 2026-10-29): 115 структурних з 707 (перша версія за Ghidra — 154). Підвантаження смуг панорами
// (gPanoState) уперед і назад через LoadImage у прямокутник gPanoStripRect. У гілці «назад» для i >= 0x6D оригінал має цикл
// без жодного ефекту (пропуск полів 2 у bits) — так у бінарнику. Лишилося: n на стеку, lim у s8 (у нас навпаки).
extern Rect16 gPanoStripRect;
extern s32 gPanoVramX;
extern s32 gPanoVramY;
s32 LoadImage(Rect16* r, u32* p);
s32 DrawSync(s32 mode);
void func_800102A4(u8* out, u8* hdr);

// Lower Y bound of a panorama column (in VRAM) for x — colEnd
// Нижня межа Y стовпця панорами (у VRAM) для x — colEnd
#define PANO_COL(x) (gPanoState->colEnd[((x) - gPanoVramX) / 64])

void Pano_UploadStub(void);
s32 func_800657A8(void) {
    u8* bits;
    u8* out;
    u8* hdr;
    u8* p;
    s32 n;
    s32 i;
    s32 k;
    s32 sh;
    s32 s;
    s32 b;
    s32 sum;
    s16 lim;
    s16 top;

    gPanoStripRect.w = 16;
    gPanoStripRect.h = 16;
    if (gPanoState->unk1C == 1) {
        i = gPanoState->ringHi + 1;
        if (i > 0x6D) {
            i = 0;
        }
        n = 2 - i % 2;
        if (gPanoState->unk1E < n) {
            n = gPanoState->unk1E;
        }
        for (n--; n != -1; n--) {
            k = gPanoState->count[i];
            if (k != 0) {
                gPanoStripRect.x = gPanoState->hiX;
                gPanoStripRect.y = gPanoState->hiY;
                sh = 6;
                lim = PANO_COL(gPanoState->hiX);
                bits = gPanoState->bits + 8 + i * 2;
                out = (u8*)gPanoState->out + gPanoState->acc[i];
                while (((*bits >> sh) & 3) == 0) {
                    sh -= 2;
                    if (sh < 0) {
                        sh = 6;
                        bits++;
                    }
                }
                hdr = gPanoState->unk3E4 + 0x48 + gPanoState->total[i] * 8;
                for (; k != 0; k--) {
                    if (++gPanoState->unk2E > gPanoState->nTiles - 1) {
                        gPanoState->unk2E = 0;
                    }
                    if (gPanoState->unk20 == 0 && gPanoState->unk2E == gPanoState->unk2C) {
                        sum = 0;
                        if (k > 0) {
                            do {
                                sum += gPanoState->count[gPanoState->ringLo];
                                if (++gPanoState->ringLo == 110) {
                                    gPanoState->ringLo = 0;
                                }
                            } while (sum < k);
                        }
                        top = PANO_COL(gPanoState->loX);
                        gPanoState->loY += sum * gPanoStripRect.h;
                        if (gPanoState->loY >= top) {
                            do {
                                gPanoState->loY = gPanoVramY + (gPanoState->loY - top);
                                gPanoState->loX += gPanoStripRect.w;
                                if (gPanoState->loX >= (s16)(gPanoVramX + 0xC0)) {
                                    gPanoState->loX = gPanoVramX;
                                }
                            } while (gPanoState->loY >= top);
                        }
                        gPanoState->unk24 += sum;
                        if (gPanoState->unk24 >= gPanoState->unk26) {
                            gPanoState->unk24 -= gPanoState->unk26;
                        }
                        gPanoState->unk2C += sum;
                        if (gPanoState->unk2C >= gPanoState->unk26) {
                            gPanoState->unk2C -= gPanoState->unk26;
                        }
                    }
                    b = *bits;
                    s = sh;
                    sh -= 2;
                    if (sh < 0) {
                        sh = 6;
                        bits++;
                    }
                    if (((b >> s) & 3) == 2) {
                        func_800102A4(out, hdr);
                        hdr += 8;
                    }
                    LoadImage(&gPanoStripRect, (u32*)out);
                    if (++gPanoState->unk26 > gPanoState->nTiles) {
                        gPanoState->unk26 = gPanoState->nTiles;
                    }
                    out += 0x200;
                    gPanoStripRect.y += gPanoStripRect.h;
                    if (gPanoStripRect.y >= lim) {
                        gPanoStripRect.y = gPanoVramY;
                        gPanoStripRect.x += gPanoStripRect.w;
                        if (gPanoStripRect.x >= (s16)(gPanoVramX + 0xC0)) {
                            gPanoStripRect.x = gPanoVramX;
                        }
                        lim = PANO_COL(gPanoStripRect.x);
                    }
                }
                gPanoState->hiX = gPanoStripRect.x;
                gPanoState->unk20 = 0;
                gPanoState->hiY = gPanoStripRect.y;
            }
            gPanoState->ringHi = i;
            i++;
            if (--gPanoState->unk1E <= 0) {
                gPanoState->unk18 = 0;
                gPanoState->unk1E = 0;
                return 1;
            }
            if (i > 0x6D) {
                i = 0;
            }
        }
    } else {
        i = gPanoState->ringLo - 1;
        if (i < 0) {
            i = 0x6D;
        }
        n = i % 2;
        if (gPanoState->unk1E < n + 1) {
            n = gPanoState->unk1E - 1;
        }
        for (; n != -1; n--) {
            k = gPanoState->count[i];
            if (k != 0) {
                gPanoStripRect.x = gPanoState->loX;
                gPanoStripRect.y = gPanoState->loY;
                sh = 0;
                bits = gPanoState->bits + i * 2 + 9;
                out = (u8*)gPanoState->out + gPanoState->acc[i] + (k - 1) * 0x200;
                while (((*bits >> sh) & 3) == 0) {
                    sh += 2;
                    if (sh > 6) {
                        sh = 0;
                        bits--;
                    }
                }
                hdr = gPanoState->unk3E4 + 0x48;
                if (i >= 0x6D) {
                    hdr += gPanoState->total[i] * 8;
                    s = sh + 2;
                    p = bits;
                    if (s > 6) {
                        s = 0;
                        p--;
                    }
                    while (((*p >> s) & 3) == 2) {
                        s += 2;
                        if (s > 6) {
                            s = 0;
                            p--;
                        }
                    }
                } else {
                    hdr += (gPanoState->total[i + 1] - 1) * 8;
                }
                for (; k != 0; k--) {
                    if (--gPanoState->unk2C < 0) {
                        gPanoState->unk2C = gPanoState->nTiles - 1;
                    }
                    if (gPanoState->unk20 == 0 && gPanoState->unk2E == gPanoState->unk2C) {
                        sum = 0;
                        if (k > 0) {
                            do {
                                sum += gPanoState->count[gPanoState->ringHi];
                                if (--gPanoState->ringHi < 0) {
                                    gPanoState->ringHi = 0x6D;
                                }
                            } while (sum < k);
                        }
                        gPanoState->hiY -= sum * gPanoStripRect.h;
                        if (gPanoState->hiY < gPanoVramY) {
                            do {
                                gPanoState->hiX -= gPanoStripRect.w;
                                if (gPanoState->hiX < (s16)gPanoVramX) {
                                    gPanoState->hiX = gPanoVramX - (gPanoStripRect.w - 0xC0);
                                }
                                gPanoState->hiY = gPanoState->hiY + PANO_COL(gPanoState->hiX) - gPanoVramY;
                            } while (gPanoState->hiY < gPanoVramY);
                        }
                        gPanoState->unk2E -= sum;
                        if (gPanoState->unk2E < 0) {
                            gPanoState->unk2E += gPanoState->unk26;
                        }
                    }
                    b = *bits;
                    s = sh;
                    sh += 2;
                    if (sh > 6) {
                        sh = 0;
                        bits--;
                    }
                    if (((b >> s) & 3) == 2) {
                        func_800102A4(out, hdr);
                        hdr -= 8;
                    }
                    LoadImage(&gPanoStripRect, (u32*)out);
                    gPanoStripRect.y -= gPanoStripRect.h;
                    out -= 0x200;
                    if (gPanoStripRect.y < gPanoVramY) {
                        gPanoStripRect.x -= gPanoStripRect.w;
                        if (gPanoStripRect.x < (s16)gPanoVramX) {
                            gPanoStripRect.x = gPanoVramX - (gPanoStripRect.w - 0xC0);
                            gPanoState->unk26 = gPanoState->nTiles;
                        }
                        gPanoStripRect.y = PANO_COL(gPanoStripRect.x) - gPanoStripRect.h;
                    }
                    if (--gPanoState->unk24 < 0) {
                        gPanoState->unk24 = gPanoState->nTiles - 1;
                    }
                }
                gPanoState->unk20 = 0;
                gPanoState->loX = gPanoStripRect.x;
                gPanoState->loY = gPanoStripRect.y;
            }
            if (gPanoState->unk26 > gPanoState->nTiles) {
                gPanoState->unk26 = gPanoState->nTiles;
            }
            gPanoState->ringLo = i;
            i--;
            if (--gPanoState->unk1E <= 0) {
                gPanoState->unk18 = 0;
                gPanoState->unk1E = 0;
                return 1;
            }
            if (i < 0) {
                i = 0x6D;
            }
        }
    }
    while (DrawSync(1) != 0) {
        Pano_UploadStub();
    }
    func_800662BC();
    return 0;
}
