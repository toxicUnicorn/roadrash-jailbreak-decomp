// Strm_CdReadyCb (F): 24 instructions — only the tail after "STRM->unk0 == 0": the original loads STRM->next (a0) first
// and keeps STRM in t0, ours reads 0x430 later and STRM is in a3; variable lba is reused for STRM->unk0 to land in s1
// Strm_CdReadyCb (F): 24 інструкції — лише хвіст після «STRM->unk0 == 0»: оригінал завантажує STRM->next (a0) першим і
// тримає STRM у t0, у нас 0x430 читається пізніше, а STRM — в a3; змінна lba повторно використана для STRM->unk0, щоб
// потрапити в s1
extern volatile u32* gMdecDmaReg;

// The stream's CdReadyCallback handler
// Обробник CdReadyCallback потоку
void Strm_CdReadyCb(u8 status) {
    u8 hdr[0x20];
    s32 lba;
    s32 i;
    s32 w;
    s32 n;
    s32 rem;

    if (status != CdlDataReady) {
        gCdStats[0]++;
        STRM->retries++;
        return;
    }
    if (STRM->retries >= 2) {
        return;
    }
    STRM->retries = 0;
    if (STRM->unk414 != 2) {
        return;
    }
    if (STRM->unk0 == 0) {
        return;
    }
    if (gMovieWaitDma != 0) {
        i = 0;
        while (*gMdecDmaReg & 0x1000000) {
            if (++i == 0x10001) {
                break;
            }
        }

    }
    if ((STRM->unk4 & 3) == 0) {
        CdGetSector(hdr, 3);
        CdDataSync(0);
        lba = CdPosToInt((s32)hdr);
        Cd_AddSectors((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->unk8);
        if (CdPosToInt((s32)&STRM->next->pos) != lba) {
            gCdStats[2]++;
            CdGetSector((void*)STRM->unk4, 0x200);
            CdDataSync(0);
            CdGetSector(STRM->extra, 0x46);
            CdDataSync(0);
            Cd_AddSectors((s32)&STRM->next->loc, (s32)&STRM->next->pos, STRM->next->unk8);
            STRM->unk428++;
            STRM->unk418 = 2;
            STRM->unk414 = 1;
            gCdStats[3]++;
            CdQueue_Push(0x15, (s32)&STRM->next->pos, 0);
            Strm_SeekQueued(STRM->unk4, STRM->unk0, (s32)&STRM->next->pos);
        } else {
            CdGetSector((void*)STRM->unk4, 0x200);
            CdDataSync(0);
            CdGetSector(STRM->extra, 0x46);
            CdDataSync(0);
            STRM->unk4 += 0x800;
            STRM->unk0--;
            STRM->next->unk8++;
            STRM->unk448++;
            if (STRM->unk0 == 0) {
                lba = STRM->unk0;
                rem = STRM->next->nsect - (STRM->next->unk8 + lba);
                w = STRM->unk448 + lba;
                n = Math_MinS32(Math_MinS32(STRM->sect + gStrmRingSects - w, gStrmRingSects - w % gStrmRingSects), rem);
                if (n != 0) {
                    if (STRM->unk4 == (s32)(STRM->next->buf + (gStrmRingSects << 11))) {
                        STRM->unk4 = (s32)STRM->next->buf;
                    }
                    STRM->unk0 = n;
                } else {
                    STRM->unk0 = 0;
                    STRM->unk414 = 0;
                }
            }
        }
    } else {
        STRM->unk414 = 0;
    }
}
