// func_800662BC (G): 27 differences, only registers — in the loop the original keeps dir in a0 and a copy of gPanoState
// in a2 (ours the other way round), len in a1. Needs the PanoState fields mode, chunk, out and volatile unk18 (decoding
// state).
// Findings: the `sw/sh zero` chain in each exit separately (crossjumping merges tails with different bases), the unk1E
// update duplicated in both branches (so %hi(gPanoState) stays shared), d = k - d.
// Loads the next compressed panorama block: from the strip beyond edge unk34/unk36 (direction unk1C) looks for a
// non-empty entry ent, shifts the strip bounds by the skipped ones, unpacks the block via DecDCTvlc and starts MDEC
// (DecDCTin/DecDCTout)
// func_800662BC (G): 27 розбіжностей, лише регістри — у циклі оригінал тримає dir в a0, а копію gPanoState в a2 (у нас
// навпаки), len — в a1. Потрібні поля PanoState mode, chunk, out і volatile unk18 (стан декодування). Знахідки:
// ланцюжок `sw/sh zero` у кожному виході окремо (crossjumping зливає хвости з різними базами), оновлення unk1E
// продубльоване в обох гілках (так %hi(gPanoState) лишається спільним), d = k - d.
// Підвантажує наступний стиснений блок панорами: від смуги за краєм unk34/unk36 (напрям unk1C) шукає непорожній запис
// ent, зсуває межі смуг на пропущені, розпаковує блок через DecDCTvlc і запускає MDEC (DecDCTin/DecDCTout)
s32 func_800657A8(void);
void DecDCTinSync(s32 mode);         // DecDCTReset
void DecDCToutSync(void (*cb)(void)); // DecDCToutCallback
void DecDCTin(u32* buf, s32 mode); // DecDCTin
void DecDCTout(u32* buf, s32 size); // DecDCTout

#define PANO gPanoState

void func_800662BC(void) {
    s32 lo = PANO->ringLo / 2;
    s32 hi = PANO->ringHi / 2;
    s32 k;
    s32 i;
    s32 dir;
    s32 n;
    s32 d;
    s32 sz;
    s32 len;
    u32* buf;
    s32* e;
    u8* p;

    if (PANO->unk1C == 0) {
        k = PANO->ringLo - 1;
        if (k < 0) {
            k = 0x6D;
        }
    } else if (PANO->unk1C == 1) {
        k = PANO->ringHi + 1;
        if (k >= 0x6E) {
            k = 0;
        }
    } else {
        PANO->unk18 = 0;
        PANO->unk1E = 0;
        return;
    }
    i = k / 2;
    dir = PANO->unk20;
    if (i != PANO->unk14) {
        p = *(PANO->ent + i);
        if (p == NULL) {
            PANO->unk18 = 0;
            PANO->unk1E = 0;
            return;
        }
        e = (s32*)(p + 8);
        n = 0;
        d = 0;
        while (e[1] == 0) {
            if (++n == 0x37) {
                PANO->ringLo = 0;
                PANO->ringHi = 0x6D;
                PANO->unk18 = 0;
            PANO->unk1E = 0;
            return;
            }
            if (PANO->unk1C == 1) {
                if (dir == 0) {
                    if (i == lo) {
                        PANO->unk18 = 0;
                        PANO->unk1E = 0;
                        PANO->ringHi = PANO->ringLo - 1;
                        if (PANO->ringHi < 0) {
                            PANO->ringHi = 0x6D;
                        }
                        return;
                    }
                } else {
                    d = i * 2 - 1;
                    k = PANO->ringHi;
                    dir = 0;
                    PANO->ringHi = d;
                    PANO->ringLo = i * 2;
                    d = k - d;
                }
                if (++i >= 0x37) {
                    i = 0;
                }
            } else {
                if (dir == 0) {
                    if (i == hi) {
                        PANO->unk18 = 0;
                        PANO->unk1E = 0;
                        PANO->ringLo = PANO->ringHi + 1;
                        if (PANO->ringHi >= 0x6E) {
                            PANO->ringHi = 0;
                        }
                        return;
                    }
                } else {
                    d = (i + 1) * 2;
                    dir = 0;
                    k = PANO->ringLo;
                    PANO->ringLo = d;
                    PANO->ringHi = d - 1;
                    d -= k;
                }
                if (--i < 0) {
                    i = 0x36;
                }
            }
            p = *(PANO->ent + i);
            if (p == NULL) {
                PANO->unk18 = 0;
                PANO->unk1E = 0;
                return;
            }
            e = (s32*)(p + 8);
        }
        if (n != 0) {
            n *= 2;
            if (PANO->unk1C == 1) {
                PANO->ringHi += n;
                if (PANO->ringHi > 0x6E) {
                    PANO->ringHi -= 0x6E;
                }
                PANO->unk1E = PANO->unk1E - n + d;
                if (PANO->unk1E <= 0) {
                    PANO->unk1E = 0;
                    PANO->unk18 = 0;
                    return;
                }
            } else {
                PANO->ringLo -= n;
                if (PANO->ringLo < 0) {
                    PANO->ringLo += 0x6E;
                }
                PANO->unk1E = PANO->unk1E - n + d;
                if (PANO->unk1E <= 0) {
                    PANO->unk1E = 0;
                    PANO->unk18 = 0;
                    return;
                }
            }
        }
        sz = e[1] * e[0];
        if ((u32)(sz - 1) >= 0x1000) {
            PANO->unk18 = 0;
            PANO->unk1E = 0;
            return;
        }
        len = *(u16*)(e + 2) * 4;
    buf = (u32*)((u8*)PANO - (len - 0x26C0));
        DecDCTinSync(0);
        DecDCToutSync(0);
        PANO->unk18 = 2;
        if (Vlc_Decode((u16*)(e + 2), (u16*)buf) != 0) {
            PANO->unk18 = 0;
            PANO->unk1E = 0;
            return;
        }
        PANO->chunk = e;
        PANO->unk14 = i;
        PANO->unk18 = 1;
        DecDCTin(buf, PANO->mode);
        DecDCTout(PANO->out, e[1] * e[0] / 2);
    } else {
        func_800657A8();
    }
}

#undef PANO
