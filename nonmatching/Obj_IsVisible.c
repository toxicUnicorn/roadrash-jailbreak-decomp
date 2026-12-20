// Draft (solo, 2026-10-29): 118 structural out of 617. For comparison the prototype in src (line ~4410) must be changed
// to `s32 Obj_IsVisible(u8* o, s32 g);` — the function returns the visibility bit. Visibility of object o for camera k:
// kind 1 (s8 o+0x48) — always; otherwise distance o+0x2C[k] against gDrawDistLimits[type], model variant for the camera
// (Model_SetVariant), flag 0x80 in o+0x24, position via the matrix stack 0x1F8002BC (copies — gte_CopyMatrix, as in the
// original: t0/t1), view frustum with radius o+0x28; visible — bit 1 << k in o+9, matrix in o+0x88 and list gVisibleList.
// Remaining: the frame (0x78 in the original, more s-registers), load order at the start.
// Чернетка (соло, 2026-10-29): 118 структурних з 617. Для порівняння прототип у src (рядок ~4410) треба змінити на `s32
// Obj_IsVisible(u8* o, s32 g);` — функція повертає біт видимості. Видимість об'єкта o для камери k: вид 1 (s8 o+0x48) —
// завжди; інакше відстань o+0x2C[k] проти gDrawDistLimits[тип], варіант моделі для камери (Model_SetVariant), прапорець 0x80
// у o+0x24, положення через стек матриць 0x1F8002BC (копії — gte_CopyMatrix, як в оригіналі: t0/t1), піраміда видимості
// з радіусом o+0x28; видимий — біт 1 << k в o+9, матриця в o+0x88 і список gVisibleList. Лишилися: кадр (в оригіналі
// 0x78, більше s-регістрів), порядок завантажень на початку.
extern s32 gDrawDistLimits[];

#define MSTK (*(Mat**)0x1F8002BC)
#define OBJ_FLAGS(o) (*(u32*)((o) + 0x24))
#define OBJ_KIND(o) ((*(u16*)(*(u8**)(o) + 0xE) & 0x78) >> 3)

// Visibility of object o for camera k: for kind 1 (o+0x48) — always (position in camera space in o+0x50); otherwise —
// by distance o+0x2C[k] (limit gDrawDistLimits by model type), model variant for the camera, flag 0x80 (shadow/details),
// position via the matrix stack 0x1F8002BC and a view frustum check with radius o+0x28. A visible object gets bit 1 <<
// k in o+9, a copy of the matrix in o+0x88 and, if o+0x34 is zero, is added to the list (*(u8**)&gVisibleList)
// Видимість об'єкта o для камери k: для виду 1 (o+0x48) — завжди (положення в просторі камери в o+0x50); інакше — за
// відстанню o+0x2C[k] (межа gDrawDistLimits за типом моделі), варіант моделі для камери, прапорець 0x80 (тінь/деталі),
// положення через стек матриць 0x1F8002BC і перевірка піраміди видимості з радіусом o+0x28. Видимий об'єкт отримує біт
// 1 << k у o+9, копію матриці в o+0x88 і, якщо o+0x34 нуль, стає в список (*(u8**)&gVisibleList)
s32 Obj_IsVisible(u8* o, s32 k) {
    s16 d[4];
    s16 sv[4];
    s32 t[4];
    s32 pos[3];
    Cam* c;
    u32 kind;
    Mat* view;
    s32* out;
    s32 sh;
    s32 x;
    s32 y;
    s32 r;
    s32 j;

    out = (s32*)(o + 0x50);
    c = gCams[k];
    kind = OBJ_KIND(o);
    view = &c->view;
    if (*(s32*)(o + 0x34) == 0 && *(s32*)(o + 0xB0) == -1) {
        return 0;
    }
    MSTK = (Mat*)0x1F8002E0;
    if (*(s8*)(o + 0x48) == 1) {
        u16 fl;

        o[9] |= 1 << k;
        fl = *(u16*)(*(u8**)o + 0xE);
        gte_CopyMatrix(o + 0x88, o + 0x68);
        if (kind != 5) {
            sh = 10 - (fl >> 12);
            d[0] = *(s32*)(o + 0xC) - (gCams[k]->pos[0] >> sh);
            d[1] = *(s32*)(o + 0x10) - (gCams[k]->pos[1] >> sh);
            d[2] = *(s32*)(o + 0x14) - (gCams[k]->pos[2] >> sh);
            gte_SetRotMatrix(view);
            gte_ldv0(d);
            gte_rtv0();
            gte_stlvnl(out);
        } else {
            out[0] = *(s32*)(o + 0x9C);
            out[1] = *(s32*)(o + 0xA0);
            out[2] = *(s32*)(o + 0xA4);
            *(s32*)(o + 0xA4) = 0;
            *(s32*)(o + 0xA0) = 0;
            *(s32*)(o + 0x9C) = 0;
        }
        goto vis;
    }
    {
        s32 lim = gDrawDistLimits[kind];
        s32 dist = *(s32*)(o + 0x2C + k * 4);
        s32 far = lim < dist;

        if (kind == 6) {
            if (*(s8*)(o + 8) == 0) {
                far = lim + 32000 < dist;
            } else {
                far = lim < dist;
            }
        }
        if (!far && *(s32*)(o + 0x2C + k * 4) >= 0) {
            if (*(s32*)(o + 0x64) != 0) {
                Model_SetVariant(o, (s8)o[10 + k]);
                OBJ_FLAGS(o) &= ~0x80;
            }
            for (j = 0; j < 2; j++) {
                u8* ch = *(u8**)(o + 0x38 + j * 8);

                if (ch != NULL && *(s32*)(ch + 0x64) != 0) {
                    Model_SetVariant(ch, (s8)ch[10 + k]);
                    OBJ_FLAGS(ch) &= ~0x80;
                }
            }
            if (((OBJ_FLAGS(o) >> 5) & 3) != 1 && (u32)(*(s32*)(o + 0x2C + k * 4) - 0x81) < 0x27F) {
                if (gGameState->numPlayers == 1 && kind != 3) {
                    s8 n = *(s32*)(*(u8**)o + 0x2C) != 0;

                    if (n) {
                        OBJ_FLAGS(o) |= 0x80;
                    }
                    for (j = 0; j < 2; j++) {
                        u8* ch = *(u8**)(o + 0x38 + j * 8);

                        if (ch != NULL && *(s32*)(ch + 0x64) != 0 && *(s32*)(*(u8**)ch + 0x2C) != 0) {
                            n++;
                            OBJ_FLAGS(ch) |= 0x80;
                        }
                    }
                    o[9] = (n << 4) | (o[9] & 0xCF);
                } else {
                    OBJ_FLAGS(o) = (OBJ_FLAGS(o) & ~0x80) | (((u32)(kind - 1) < 2) << 7);
                }
            }
            sh = *(u16*)(*(u8**)o + 0xE) >> 12;
            if (*(s8*)(o + 0x48) == 3) {
                Mat* m;

                pos[0] = *(s32*)(o + 0xC) << sh;
                pos[1] = *(s32*)(o + 0x10) << sh;
                pos[2] = *(s32*)(o + 0x14) << sh;
                if (o[9] & 4) {
                    if (sh != 4) {
                        sv[0] = *(s16*)(o + 0x1C) >> (4 - sh);
                        sv[1] = *(s16*)(o + 0x1E) >> (4 - sh);
                        sv[2] = *(s16*)(o + 0x20) >> (4 - sh);
                        gte_SetRotMatrix(o + 0x68);
                        gte_ldv0(sv);
                        gte_rtv0();
                        gte_stlvnl(t);
                    } else {
                        gte_SetRotMatrix(o + 0x68);
                        gte_ldv0(o + 0x1C);
                        gte_rtv0();
                        gte_stlvnl(t);
                    }
                    pos[0] += t[0];
                    pos[2] += t[2];
                    pos[1] += t[1];
                    *(s32*)(o + 0xC) += t[0] >> sh;
                    *(s32*)(o + 0x10) += t[1] >> sh;
                    *(s32*)(o + 0x14) += t[2] >> sh;
                }
                m = MSTK + 1;
                MSTK = m;
                gte_CopyMatrix(m, view);
                d[0] = pos[0] - (gCams[k]->pos[0] >> (10 - sh));
                d[1] = pos[1] - (gCams[k]->pos[1] >> (10 - sh));
                d[2] = pos[2] - (gCams[k]->pos[2] >> (10 - sh));
                gte_SetRotMatrix(m);
                gte_ldv0(d);
                gte_rtv0();
                gte_stlvnl(out);
            } else {
                Mat* m;

                d[0] = (*(s32*)(o + 0xB8) - gCams[k]->pos[0]) >> 10;
                d[1] = (*(s32*)(o + 0xBC) - gCams[k]->pos[1]) >> 10;
                m = MSTK + 1;
                d[2] = (*(s32*)(o + 0xC0) - gCams[k]->pos[2]) >> 10;
                MSTK = m;
                gte_CopyMatrix(m, view);
                gte_SetRotMatrix(m);
                gte_ldv0(d);
                gte_rtv0();
                gte_stlvnl(out);
                out[0] <<= sh;
                out[2] <<= sh;
                out[1] <<= sh;
            }
            x = out[0];
            y = out[1];
            r = *(s32*)(o + 0x28);
            if (kind != 3) {
                x = (x + (x >= 0 ? -r : r)) >> sh;
                y = (y + (y >= 0 ? -r : r)) >> sh;
                r = out[2] + r;
            } else {
                x >>= sh;
                r = out[2];
                y >>= sh;
            }
            if (x <= r && -x <= r && y <= r && -y <= r && r > 0x27) {
                o[9] |= 1 << k;
                gte_CopyMatrix(o + 0x88, MSTK);
                MSTK--;
                goto vis;
            }
            MSTK--;
        }
    }
    {
        u32 b = 1 << k;
        u32 f = o[9] & ~b;

        o[9] = f;
        return f & b;
    }
vis:
    if (*(s32*)(o + 0x34) == 0) {
        if ((*(u8**)&gVisibleList) == NULL) {
            (*(u8**)&gVisibleList) = o;
            *(u8**)(o + 0xA8) = NULL;
        } else {
            *(u8**)(o + 0xA8) = (*(u8**)&gVisibleList);
            (*(u8**)&gVisibleList) = o;
        }
    }
    return o[9] & (1 << k);
}
#undef MSTK
#undef OBJ_FLAGS
#undef OBJ_KIND
