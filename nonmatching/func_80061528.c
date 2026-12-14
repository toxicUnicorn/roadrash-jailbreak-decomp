// func_80061528 (I): 19 instructions — after copying the header (*buf = hdr) the original re-reads buf from the stack
// for File_ReadUnaligned(buf + 0x20), ours has GCC take it from v0; permuter found only a hack with an extra read of
// buf
// 2026-12-13: 21 → 19 — the Clut_Upload arguments as (s16), as in ovl_f (the original loads with lh). Re-reading buf
// from the stack comes from wrapping buf/size in a local struct, but then GCC re-reads buf after the stores to
// D_8005B554 too (21); size = … before *buf = hdr — 15 in the quick estimate, but with a different order and an extra
// move
// Font file header (0x20 bytes)
// func_80061528 (I): 19 інструкцій — оригінал після копіювання заголовка (*buf = hdr) перечитує buf зі стека для
// File_ReadUnaligned(buf + 0x20), у нас GCC бере його з v0; permuter знайшов лише хак із зайвим читанням buf
// 2026-12-13: 21 → 19 — аргументи Clut_Upload як (s16), як у ovl_f (оригінал завантажує через lh). Повторне читання buf
// зі стека дає обгортка buf/size у локальну структуру, але тоді GCC перечитує buf і після записів у D_8005B554 (21);
// size = … перед *buf = hdr — 15 у швидкій оцінці, але з іншим порядком і зайвим move
// Заголовок файлу шрифту (0x20 байт)
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ s32 size; // file size / розмір файлу
    /* 0x08 */ u16 pad8;
    /* 0x0A */ u16 count; // glyph count / кількість гліфів
    /* 0x0C */ u8 padC[8];
    /* 0x14 */ s32 glyphs; // glyph table offset (11 bytes each) / зміщення таблиці гліфів (по 11 байт)
    /* 0x18 */ u8 pad18[4];
    /* 0x1C */ s32 hdrSize; // image offset / зміщення зображення
} FontFile;
extern char D_8005B744[];
void func_80066188(s8 slot);
s8 func_80061528(char* name, s32 show, s32 split) {
    char path[0x80];
    FontFile hdr;
    FontFile* buf;
    s32 size;
    u8* img;
    s32 fd;
    s32 n;
    s32 m;
    s32 i;
    s8 slot;
    u8* g;
    s8 h;

    slot = -1;
    if (gClutNext == 0) {
        D_8005B554->clut = Clut_Upload(D_80053A68, (s16)D_8005B54E, (s16)D_8005B550);
        D_8005B550++;
    }
    i = D_8005B540 + 1;
    if (i >= 4) {
        i = 0;
    }
    if (gFonts[i].unk0 == 0) {
        slot = i;
    } else {
        for (i = 0; i < 4; i++) {
            if (gFonts[i].unk0 == 0) {
                slot = i;
                break;
            }
        }
    }
    if (split != 0) {
        sprintf(path, D_8005B744, D_80052478, name);
        fd = File_OpenOnDevice(path, gFileDevice);
        if (fd < 0) {
            return -1;
        }
        if (File_ReadUnaligned(fd, (u8*)&hdr, 0x20, 0) != 0x20) {
            goto fail;
        }
        m = hdr.hdrSize;
        n = hdr.size - m;
        buf = Mem_Alloc(m, 1);
        if (buf == NULL) {
            goto fail;
        }
        *buf = hdr;
        size = m - 0x20;
        if (File_ReadUnaligned(fd, (u8*)buf + 0x20, size, 0) != size) {
            goto fail;
        }
        if ((img = Mem_Alloc(n, 1)) == NULL) {
            goto fail;
        }
        if (File_ReadUnaligned(fd, img, n, 0) != n) {
        fail:
            File_CloseFd(fd);
            return -1;
        }
        File_CloseFd(fd);
        if (slot != -1) {
            D_8005B540 = slot;
            D_8005B554 = &gFonts[slot];
            D_8005B554->unk0 = 1;
            D_8005B554->unk4 = buf;
            D_8005B554->unk8 = (u8*)buf + buf->glyphs;
            D_8005B554->hdr = img;
            if (gGameState->mode == 2) {
                func_80066188(slot);
            } else {
                Font_Upload(slot);
            }
            Mem_Free(img);
        }
    } else {
        sprintf(path, D_8005B744, D_80052478, name);
        if (File_LoadAllocOnDevice(path, gFileDevice, (void**)&buf, &size, 0) < 0) {
            return 0;
        }
        if (slot != -1) {
            D_8005B540 = slot;
            D_8005B554 = &gFonts[slot];
            D_8005B554->unk0 = 1;
            D_8005B554->unk4 = buf;
            D_8005B554->unk8 = (u8*)buf + buf->glyphs;
            D_8005B554->hdr = (u8*)buf + buf->hdrSize;
            if (show != 0) {
                if (gGameState->mode == 2) {
                    func_80066188(slot);
                } else {
                    Font_Upload(slot);
                }
            }
        }
    }
    if (D_8005B554->unk0 == 1) {
        D_8005B554->maxW = 0;
        D_8005B554->maxH = 0;
        for (i = 0; i < ((FontFile*)D_8005B554->unk4)->count; i++) {
            g = D_8005B554->unk8 + i * 11;
            if (g[3] > D_8005B554->maxW) {
                D_8005B554->maxW = g[3];
            }
            h = g[8];
            if (D_8005B554->maxH < h) {
                D_8005B554->maxH = h;
            }
        }
    }
    return slot;
}
