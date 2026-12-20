// Results_DrawRecords (G, 2026-10-29): 66 structural of 492 (was 110). Results table: both place blocks are in the
// original's order (the plain place sprintf first; in the second — 0x1D, time, 0x1C), as the call sequence shows.
// Results_DrawRecords (G, 2026-10-29): 66 структурних з 492 (було 110). Таблиця результатів: обидва блоки місця — у
// порядку оригіналу (звичайне місце sprintf першим; у другому — 0x1D, час, 0x1C), як показує послідовність викликів.
extern char D_8005BCF0[];
extern u8 gRecordMsg;
extern u8 gResultOrder[];
extern PlayerRec gSortedRecs[];

// Summary of a time race (mode with bit 4): string 0xA8 with the track's best time gTrackRecords (record t[7]; if the
// player beat it — gRecordMsg = 1 and string 0x76, if they got into the top eight (t[0x2A]) — 2 and string 0x75). Then
// copies the gPlayerRecs entries to gSortedRecs, sorts them by time (gResultOrder — name order, fp — the player's row),
// numbers the places and prints the table: place (for 0xFA/0xFF — string 0x1D, 0xFE — 0x1C), name 0xA2 + number and
// time
// Підсумок гонки на час (режим із бітом 4): рядок 0xA8 з найкращим часом траси gTrackRecords (рекорд t[7]; якщо гравець
// його побив — gRecordMsg = 1 і рядок 0x76, якщо потрапив до восьми найкращих (t[0x2A]) — 2 і рядок 0x75). Далі копіює
// записи gPlayerRecs у gSortedRecs, сортує їх за часом (gResultOrder — порядок імен, fp — рядок гравця), нумерує місця й
// виводить таблицю: місце (для 0xFA/0xFF — рядок 0x1D, 0xFE — 0x1C), ім'я 0xA2 + номер і час
void Results_DrawRecords(Rect16 r) {
    char tbuf[0x18];
    char buf[0x80];
    PlayerRec tmp;
    Racer* p = gRacerTbl;
    TrackRec* rec;
    ObjSlotInfo* q;
    s32 best;
    s32 y;
    s32 w;
    s32 dy;
    s32 col;
    s32 c;
    char* l;
    s32 me;
    s32 i;
    s32 j;
    s32 k;
    s32 pl;
    s32 n;

    r.y += 15;
    y = r.y;
    n = gSave.course - 0x38;
    rec = &gTrackRecords[n];
    best = rec->t[7];
    q = p->unk43C;
    if (p->unk43C->place != 0xFA && p->unk43C->place != 0xFF && p->unk43C->place != 0xFE) {
        if (q->unk28 <= best) {
            best = q->unk28;
            gRecordMsg = 1;
        } else if (q->unk28 <= rec->t[0x2A]) {
            gRecordMsg = 2;
        }
    } else if (p->unk43C->place == 0xFF) {
        p->unk43C->unk28 = 99999999;
    } else if (p->unk43C->place == 0xFE) {
        p->unk43C->unk28 = 99999998;
    } else if (p->unk43C->place == 0xFA) {
        p->unk43C->unk28 = 99999999;
    }
    l = gStrings[0xA8];
    col = 0x505A50;
    sprintf(tbuf, D_8005BCF0, l, best / 18000, best / 300 - best / 18000 * 60, best / 3 - best / 300 * 100);
    if (gRecordMsg) {
        r.y = y;
        c = gResultsPulse2;
        switch (gRecordMsg) {
        case 1:
            Font_DrawStrId(gGameFont, 0x76, &r, gHudOt, c, 2);
            col = gResultsPulse2;
            break;
        case 2:
            Font_DrawStrId(gGameFont, 0x75, &r, gHudOt, c, 2);
            break;
        }
    }
    r.y = y + 15;
    Font_DrawStr(gGameFont, tbuf, &r, gHudOt, col, 2);
    {
        u8* g = (u8*)&gSave;

        Results_SavePlayer((u8*)p, g[0x13]);

        for (i = 0; i < g[0x13] + 1; i++) {
            gSortedRecs[i] = gPlayerRecs[i];
            gResultOrder[i] = i;
        }
    }
    {
        u8* g = (u8*)&gSave;

        k = 1;
        me = g[0x13];
        for (i = 0; i < g[0x13] + 1; i++) {
            for (j = i + 1; j < g[0x13] + 1; j++) {
                if (gSortedRecs[j].unk0 < gSortedRecs[i].unk0) {
                    u8 t;

                    tmp = gSortedRecs[j];
                    gSortedRecs[j] = gSortedRecs[i];
                    gSortedRecs[i] = tmp;
                    t = gResultOrder[i];
                    gResultOrder[i] = gResultOrder[j];
                    gResultOrder[j] = t;
                    if (j == me) {
                        me = i;
                    }
                }
            }
            if (gSortedRecs[i].place != 0xFA && gSortedRecs[i].place != 0xFF && gSortedRecs[i].place != 0xFE) {
                gSortedRecs[i].place = (u8)k;
                k++;
            }
        }
    }

    r.w = w = r.w / 3;
    for (i = 0, dy = 0x1E; i < gSave.curPlayer + 1; i++, dy += 15) {
        PlayerRec* e = &gSortedRecs[i];

        if (i == me) {
            c = gResultsPulse2;
        } else {
            c = 0x14506E;
        }
        r.y = y + dy;
        r.x = 0x43;
        pl = e->place;
        if (pl != 0xFA && pl != 0xFF && pl != 0xFE) {
            sprintf(buf, D_8005BCEC, pl);
            Font_DrawStr(gGameFont, buf, &r, gHudOt, c, 2);
        } else if (e->place == 0xFF || e->place == 0xFA) {
            Font_DrawStrId(gGameFont, 0x1D, &r, gHudOt, gResultsPulse1, 2);
        } else if (e->place == 0xFE) {
            Font_DrawStrId(gGameFont, 0x1C, &r, gHudOt, gResultsPulse1, 2);
        }
        r.x += w;
        Font_DrawStrId(gGameFont, gResultOrder[i] + 0xA2, &r, gHudOt, gResultsPulse1, 2);
        r.x += w;
        if (e->place == 0xFF || e->place == 0xFA) {
            Font_DrawStrId(gGameFont, 0x1D, &r, gHudOt, gResultsPulse1, 2);
        } else if (e->place != 0xFE) {
            Hud_PrintTime(e->unk0, 2, r, gResultsPulse1);
        } else {
            Font_DrawStrId(gGameFont, 0x1C, &r, gHudOt, gResultsPulse1, 2);
        }
    }
}
