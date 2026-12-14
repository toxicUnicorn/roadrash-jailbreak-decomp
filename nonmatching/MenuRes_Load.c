// MenuRes_Load (F): 78 structural mismatches (2026-10-28, from Ghidra). The main one — in 9 copies of the inlined
// MenuTex_Unhide the original does not hoist the address D_8009DDE0 and the constant 0xEFFFFFFF out of the loop (our
// GCC does); ids as a moving pointer gave 267→98, the pool fields MenuState.pool/poolLeft (reread after writing
// e->data) — 81. Also: the shared tail `e->flags &= ~8` after the StrmCmd_Push retry (the original merges only sh) and
// the position of `r = 0`.
// MenuRes_Load (F): 78 структурних розбіжностей (2026-10-28, з Ghidra). Головне — у 9 копіях вбудованого MenuTex_Unhide
// оригінал не виносить адресу D_8009DDE0 і сталу 0xEFFFFFFF з циклу (наш GCC виносить); ids як рухомий покажчик дав
// 267→98, поля пулу MenuState.pool/poolLeft (перечитування після запису e->data) — 81. Ще: спільний хвіст `e->flags &=
// ~8` після повтору StrmCmd_Push (оригінал зливає лише sh) і місце `r = 0`.
extern s32 D_800892C4[];
extern s32 D_800892FC[];
extern s32 D_800893BC[];
extern s32 D_800894D0[];
extern s32 D_800895B8[];
extern s32 D_8008969C[];
void MenuStrm_Init(void);
s32 StrmCmd_Push(StreamReq* r);

// Clears bit 0x10000000 from D_8009DDE0 entries for n pictures with identifiers ids (if they exist in D_80088E0C)
// Знімає біт 0x10000000 із записів D_8009DDE0 для n картинок з ідентифікаторами ids (якщо такі є в D_80088E0C)
static inline void MenuTex_Unhide(s32* ids, s32 n) {
    s32 i;
    s32 k;

    for (i = 0; i < n; i++, ids++) {
        for (k = 0; k < 300; k++) {
            if (D_80088E0C[k] == *ids) {
                break;
            }
        }
        if (k != 300) {
            ((TexLoad*)(D_8009DDE0 + k * 0x24))->flags &= ~0x10000000;
        }
    }
}

// Loads resource i from D_800897E4 (0 — number outside the table): nothing if it is already loaded or loading; type 5 —
// menu sound (MenuStrm_Init), 6 — nothing; for type 2 (backgrounds), by subtype it first unhides the required pictures
// and unloads the previous background (MS->bgMain / bgAlt). Opens «DATA\FE\<name>», takes a buffer from the menu pool
// (flag 0x100) or from the heap and starts an async read with callback func_800781A8; with flag 0x200 or b waits for
// the CD
// Завантажує ресурс i з D_800897E4 (0 — номер поза таблицею): нічого, якщо він уже завантажений чи завантажується;
// тип 5 — звук меню (MenuStrm_Init), 6 — нічого; для типу 2 (фони) за підтипом спершу робить видимими потрібні картинки
// й вивантажує попередній фон (MS->bgMain / bgAlt). Відкриває «DATA\FE\<ім'я>», бере буфер із пулу меню (прапорець
// 0x100) чи з купи й запускає асинхронне читання з колбеком func_800781A8; з прапорцем 0x200 чи b чекає на CD
s32 MenuRes_Load(s16 i, s32 b) {
    StreamReq q;
    char path[0x80];
    MenuResEnt* e;
    s32 r = 1;
    s32 size = 0;
    s32 fd;
    s32 res;

    if (i < 37) {
        e = &((MenuResEnt*)D_800897E4)[i];
        if (e->flags & 0xE) {
            goto end;
        }
        switch (e->type) {
            case 5:
                MenuStrm_Init();
                MS->musicOn = 1;
                e->flags |= 4;
                goto end;
            case 6:
                goto end;
            case 2:
                switch (e->sub) {
                    case 0x16:
                        if (MS->bgMain == 0x17) {
                            MenuTex_Unhide(D_8008969C, 0x24);
                            MenuRes_Unload(0xF, 1);
                        } else if (MS->bgMain == 4) {
                            MenuTex_Unhide(D_800892C4, 5);
                            MenuTex_Unhide(D_800892FC, 0xC);
                            MenuRes_Unload(8, 1);
                        }
                        MS->bgMain = 0x16;
                        size = 250000;
                        break;
                    case 0x17:
                        if (MS->bgMain == 0x16) {
                            MenuTex_Unhide(D_800895B8, 0x39);
                            MenuRes_Unload(0x10, 1);
                        } else if (MS->bgMain == 4) {
                            MenuTex_Unhide(D_800892C4, 5);
                            MenuTex_Unhide(D_800892FC, 0xC);
                            MenuRes_Unload(8, 1);
                        }
                        MS->bgMain = 0x17;
                        size = 250000;
                        break;
                    case 4:
                        if (MS->bgMain == 0x16) {
                            MenuTex_Unhide(D_800895B8, 0x39);
                            MenuRes_Unload(0x10, 1);
                        } else if (MS->bgMain == 0x17) {
                            MenuTex_Unhide(D_8008969C, 0x24);
                            MenuRes_Unload(0xF, 1);
                        }
                        MS->bgMain = 4;
                        size = 250000;
                        break;
                    case 8:
                        if (MS->bgAlt == 0xE) {
                            MenuTex_Unhide(D_800894D0, 6);
                            MenuRes_Unload(0x13, 1);
                        }
                        MS->bgAlt = 8;
                        size = 50000;
                        break;
                    case 0xE:
                        if (MS->bgAlt == 8) {
                            MenuTex_Unhide(D_800893BC, 8);
                            MenuRes_Unload(0xC, 1);
                        }
                        MS->bgAlt = 0xE;
                        size = 50000;
                        break;
                }
                break;
        }
        sprintf(path, "%s%s", D_8005248C, e->name);
        fd = File_OpenOnDevice(path, gFileDevice);
        e->fd = fd;
        if (fd < 0) {
            goto end;
        }
        if (size != 0) {
            e->size = size;
        } else {
            e->size = File_SizeFd(fd);
        }
        if ((e->flags & 0x100) && e->size <= MS->poolLeft) {
            e->data = MS->pool;
            MS->poolLeft -= e->size;
            MS->pool += e->size;
            e->flags |= 1;
        } else {
            e->data = Mem_Alloc(e->size, 1);
        }
        if (e->data == NULL) {
            goto end;
        }
        Mem_Set32(&q, 0, 0x20);
        q.fd = e->fd;
        q.kind = 0x200;
        q.pos = 0;
        q.unkC = 0;
        q.buf = e->data;
        q.unk14 = (s32)e;
        q.cb = (void (*)(s32, s32, s32))func_800781A8;
        q.size = e->size;
        e->flags |= 8;
        res = StrmCmd_Push(&q);
        if (res == -100) {
            if (Cd_WaitIdle(2) != 0) {
                D_8005ACAC = 0;
                e->flags &= ~8;
            } else if (StrmCmd_Push(&q) == res) {
                e->flags &= ~8;
            } else {
                goto ok;
            }
        } else {
        ok:
            if ((e->flags & 0x200) || b != 0) {
                Cd_WaitIdle(2);
                D_8005ACAC = 0;
            }
        }
    } else {
        r = 0;
    }
end:
    return r;
}
