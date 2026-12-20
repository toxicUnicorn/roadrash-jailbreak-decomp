// MenuTex_Register (F): 459 structural mismatches (2026-10-29, from Ghidra). Part of it is only a shift of overlay data
// addresses (our function is shorter, and the D_800892xx tables «drift»). Real ones: the flags 0xD0x00000 are reloaded
// in the original for each picture (our loop.c hoists them into a register), x/y are written after w (ours — earlier as
// constants), u/v in Tex_RegVram. The field order matches: blk, file (read from p+4 after writing blk), flags, id, w,
// x, y, h.
// MenuTex_Register (F): 459 структурних розбіжностей (2026-10-29, з Ghidra). Частина — лише зсув адрес даних оверлея
// (наша функція коротша, і таблиці D_800892xx «їдуть»). Реальні: прапорці 0xD0x00000 в оригіналі завантажуються заново
// на кожну картинку (у нас loop.c виносить у регістр), x/y записуються після w (у нас — раніше як сталі), u/v у
// Tex_RegVram. Порядок полів збігається: blk, file (читається з p+4 після запису blk), flags, id, w, x, y, h.
extern s32 gPicIds01[];
extern s32 gPicIds05[];
extern s32 gPicIds00[];
extern s32 gPicIds02[];
extern s32 gPicIds03[];
extern s32 gPicIds04[];
extern s32 gPicIds06[];
extern s32 gPicIds07[];
extern s32 gPicIds08[];
extern s32 gPicIds09[];
extern s32 gPicIds10[];
extern s32 gPicIds11[];
extern s32 gPicIds12[];
extern s32 gPicIds13[];
extern s32 gPicIds14[];
extern s32 gPicIds19[];
extern s32 gPicIds20[];
extern s32 gPicIds15[];
extern s32 gPicIds16[];
extern s32 gPicIds17[];
extern s32 gPicIds18[];
extern s32 gPicIds21[];
extern s32 gPicIds22[];
extern s32 gPicIds23[];

// Big-endian byte order (menu files)
// Порядок байтів big-endian (файли меню)
#define SWAP16(x) ((x) >> 8 | (x) << 8)
#define SWAP32(x) ((x) >> 24 | ((x) >> 8 & 0xFF00) | ((x) & 0xFF00) << 8 | (x) << 24)

// Registers picture id (block blk of file file; width and height — big-endian u16 at +8/+10) in table gMenuTex: x =
// 0x200, y — VRAM row, flags fl
// Реєструє картинку id (блок blk файлу file; ширина й висота — big-endian u16 на +8/+10) у таблиці gMenuTex: x =
// 0x200, y — рядок VRAM, прапорці fl
static inline void Tex_RegBlk(s32* tbl, s32 k, u8* blk, u8* p, u32 fl, u16 y) {
    s32 i;
    TexLoad* d;

    for (i = 0; i < 300; i++) {
        if (gMenuTexIds[i] == tbl[k]) {
            break;
        }
    }
    if (i != 300) {
        d = (TexLoad*)(gMenuTex + i * 0x24);
        d->blk = blk;
        d->file = *(u8**)(p + 4);
        d->flags = fl;
        d->id = tbl[k];
        d->w = SWAP16(*(u16*)(blk + 8));
        d->x = 0x200;
        d->y = y;
        d->h = SWAP16(*(u16*)(blk + 10));
    }
}

// Registers picture id that is already in VRAM (rectangle from MenuPic_VramPos), with a texture page and u/v
// Реєструє картинку id, що вже лежить у VRAM (прямокутник із MenuPic_VramPos), зі сторінкою текстури й u/v
static inline void Tex_RegVram(s32 id) {
    s32 i;
    TexLoad* d;
    u16* q;

    for (i = 0; i < 300; i++) {
        if (gMenuTexIds[i] == id) {
            break;
        }
    }
    if (i != 300) {
        d = (TexLoad*)(gMenuTex + i * 0x24);
        d->blk = NULL;
        d->file = NULL;
        d->flags = 0xC0200002;
        d->id = id;
        q = (u16*)MenuPic_VramPos(id, 0);
        d->tpage = (s16)(q[1] & 0x100) >> 4 | (q[0] & 0x3FF) >> 6 | 0x100 | (q[1] & 0x200) << 2;
        d->u = (s16)q[0] % 64;
        d->v = (s16)q[1] % 256;
        d->clut = 0;
        d->x = q[0];
        d->y = q[1];
        d->w = q[2];
        d->h = q[3];
    }
}

// n pictures of file p+4 (blocks go in a row, length — big-endian word +4) with names tbl[0..n)
// n картинок файлу p+4 (блоки йдуть підряд, довжина — big-endian слово +4) з іменами tbl[0..n)
#define TEX_FILE(tbl, n, fl, y)                                     \
    {                                                               \
        blk = *(u8**)(p + 4);                                       \
        for (k = 0; k < (n); k++) {                                 \
            if (k != 0) {                                           \
                x = *(u32*)(blk + 4);                               \
                blk += SWAP32(x);                                   \
            }                                                       \
            Tex_RegBlk(tbl, k, blk, p, fl, y);         \
        }                                                           \
    }

// Registers the pictures of menu file p (kind p[3]: 0..0x17) in texture table gMenuTex by name lists D_800892xx; for
// some kinds adds pictures that are already in VRAM ('SPLH', gPicIds01, gPicIds05)
// Реєструє картинки файлу меню p (вид p[3]: 0..0x17) у таблиці текстур gMenuTex за списками імен D_800892xx; для
// деяких видів додає картинки, що вже лежать у VRAM ('SPLH', gPicIds01, gPicIds05)
void MenuTex_Register(u8* p) {
    s32 k;
    u8* blk;
    u32 x;

    switch (p[3]) {
    case 0:
        TEX_FILE(gPicIds00, 4, 0xD0200000, 0);
        Tex_RegVram(0x484C5053);
        break;
    case 1:
        TEX_FILE(gPicIds01, 2, 0xD0200000, 0);
        break;
    case 2:
        TEX_FILE(gPicIds02, 4, 0xD0200000, 0);
        for (k = 0; k < 2; k++) {
            Tex_RegVram(gPicIds01[k]);
        }
        break;
    case 3:
        TEX_FILE(gPicIds03, 1, 0xD0200000, 0);
        break;
    case 4:
        TEX_FILE(gPicIds04, 12, 0xD0200000, 0);
        for (k = 0; k < 5; k++) {
            Tex_RegVram(gPicIds05[k]);
        }
        break;
    case 5:
        TEX_FILE(gPicIds06, 0x17, 0xD0800000, 0x1E0);
        break;
    case 6:
        blk = *(u8**)(p + 4);
        {
            s32 i;
            TexLoad* d;

            for (i = 0; i < 300; i++) {
                if (gMenuTexIds[i] == 0x524C5443) {
                    break;
                }
            }
            if (i != 300) {
                d = (TexLoad*)(gMenuTex + i * 0x24);
                d->blk = blk;
                d->id = 0x524C5443;
                d->flags = 0xD0800000;
                d->file = *(u8**)(p + 4);
                d->w = SWAP16(*(u16*)(blk + 8));
                d->x = 0x200;
                d->y = 0x1E0;
                d->h = SWAP16(*(u16*)(blk + 10));
            }
        }
        break;
    case 7:
        TEX_FILE(gPicIds07, 0xD, 0xD0400000, 0x100);
        break;
    case 8:
        TEX_FILE(gPicIds08, 8, 0xD0400000, 0x100);
        break;
    case 9:
        TEX_FILE(gPicIds09, 10, 0xD0400000, 0x100);
        break;
    case 10:
        TEX_FILE(gPicIds10, 10, 0xD0400000, 0x100);
        break;
    case 11:
        TEX_FILE(gPicIds11, 10, 0xD0400000, 0x100);
        break;
    case 12:
        TEX_FILE(gPicIds12, 10, 0xD0400000, 0x100);
        break;
    case 13:
        TEX_FILE(gPicIds13, 0x15, 0xD0400000, 0x100);
        break;
    case 14:
        TEX_FILE(gPicIds14, 6, 0xD0400000, 0x100);
        break;
    case 15:
        TEX_FILE(gPicIds15, 0xB, 0xD0400000, 0x100);
        break;
    case 16:
        TEX_FILE(gPicIds16, 5, 0xD0400000, 0x100);
        break;
    case 17:
        TEX_FILE(gPicIds17, 5, 0xD0400000, 0x100);
        break;
    case 18:
        TEX_FILE(gPicIds18, 5, 0xD0400000, 0x100);
        break;
    case 19:
        TEX_FILE(gPicIds19, 8, 0xD0400000, 0x100);
        break;
    case 20:
        TEX_FILE(gPicIds20, 6, 0xD0400000, 0x100);
        break;
    case 21:
        TEX_FILE(gPicIds21, 0xC, 0xD0400000, 0x100);
        break;
    case 22:
        TEX_FILE(gPicIds22, 0x39, 0xD0400000, 0x100);
        break;
    case 23:
        TEX_FILE(gPicIds23, 0x24, 0xD0400000, 0x100);
        break;
    }
}
#undef SWAP16
#undef SWAP32
#undef TEX_FILE
