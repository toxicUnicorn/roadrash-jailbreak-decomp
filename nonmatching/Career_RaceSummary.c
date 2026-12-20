// Career_RaceSummary (F): 384 structural mismatches (2026-10-29, from Ghidra). The layout of all five switches, the
// reward mode choice and the shared UPGRADE tail already match. Remaining: in the «mode» block our GCC merges more
// tails `sb unk14; li 0x5F9; sh` (in the original sb stays in each case), so everything after is shifted by 5
// instructions; index i for Rand_Next() & 3 is in a3 for us, but in s1 in the original. Campaign fields used here:
// gSave.rank/course/qualified/awardStep.
// Career_RaceSummary (F): 384 структурні розбіжності (2026-10-29, з Ghidra). Розкладка всіх п'яти switch, вибір режиму
// нагород і спільний хвіст UPGRADE уже збігаються. Решта: у блоці «mode» наш GCC зливає більше хвостів `sb unk14; li
// 0x5F9; sh` (в оригіналі sb лишається в кожному case), тож далі все зсунуто на 5 інструкцій; індекс i для Rand_Next()
// & 3 у нас у a3, а в оригіналі в s1. Поля кампанії, які тут ужито: gSave.rank/course/qualified/awardStep.
extern s32 gRankPointsA[];
extern s32 gRankPointsB[];
extern s32 gRankPointsC[];
extern s32 gNitroPack[]; // nitro pack by level («Nitro Pack!»; subtracted on «Lost Nitros!») / пакет нітро за рівнем («Nitro Pack!»; віднімається при «Lost Nitros!»)
extern s32 gNitroPack2[]; // second pack size / другий розмір пакета
extern s32 gNitroMinStock[]; // minimum stock at the level / мінімум запасу на рівні
extern s32 gNitroLowBonus[]; // bonus if stock < 2 / надбавка, якщо запас < 2
extern s32 gNitroCap[]; // stock cap («Nitro topped off!») / межа запасу («Nitro topped off!»)
extern s32 gAwardAdd1[];
extern s32 gAwardAdd2[];
extern s32 gAwardMax[];
extern s32 gBonusMulA[];
extern s32 gBonusMulB[];
extern s32 gBonusMulC[];
extern s32 gBonusLossMul[];
extern s32 gRankBonus[][6];
extern s32 gPlaceBonusA[];
extern s32 gPlaceBonusB[];
extern s32 gPlaceBonusC[];
extern s32 gPlaceBonusD[];
extern s32 gAwardItems1[][6];
extern s32 gAwardItems2[][6];
extern s32 gAwardItems3[][6];
extern s32 gAwardItems4[][6];
extern s32 gPicIds09[];
extern s32 gPicIds10[];
extern s32 gPicIds11[];
extern s32 gPicIds12[];
extern s32 gPicIds15[];
extern s32 gPicIds18[];

// Win: marks track course as won (coursesWon) and counts qualifications at the level
// Перемога: позначає трасу course виграною (coursesWon) і рахує кваліфікації на рівні
#define COURSE_QUALIFY()                                                         \
    {                                                                            \
        gSave.coursesWon[gSave.course >> 3] |= 1 << (gSave.course & 7); \
        gSave.qualified++;                                                  \
    }

#define ME (&gPlayerRecs[0])
#define HAS(k) ((ME->rec.a >> (k)) & 1)
#define NIB(k) ((k) < 8 ? ((u32)ME->rec.d >> ((k) * 4)) & 0xF : 0)

// Raises level n (4 bits of rec.d) by ADD[gSave.rank], not above gAwardMax[gSave.rank]; *out — the line
// (0x5F8 — new, 0x63A — improved, 0x63B — already the highest). ENT — the table entry with number n
// Підвищує рівень n (4 біти rec.d) на ADD[gSave.rank], не вище gAwardMax[gSave.rank]; *out — репліка
// (0x5F8 — нове, 0x63A — покращено, 0x63B — уже найвищий). ENT — запис таблиці з номером n
#define UPGRADE(ENT, ADD, SUB)                     \
    {                                              \
        v = NIB(n);                                \
        v += ADD[gSave.rank];                 \
        mx = gAwardMax[gSave.rank];          \
        if (v > mx) {                              \
            v = mx;                                \
            *out = 0x63B;                          \
        } else if (v - SUB[gSave.rank] > 0) { \
            *out = 0x63A;                          \
        } else {                                   \
            *out = 0x5F8;                          \
        }                                          \
        ME->rec.d &= ~(0xF << (ENT * 4));          \
        ME->rec.d |= (v & 0xF) << (ENT * 4);       \
        if (ME->rec.b == ENT) {                    \
            ME->rec.c = v;                         \
        }                                          \
    }




// Race summary in the Jail Break campaign (mode 0x20): updates win and loss counters by place gPlayerRecs[0].place,
// counts points (MS->bonus[0..2]), grants rewards (award[0], award[1] — lines), advances to the next level and picks
// the line (+0x1C), entry (+0xAC) and result tag (+0xB0). Returns the next screen
// Підсумок гонки в кампанії Jail Break (режим 0x20): оновлює лічильники перемог і поразок за місцем
// gPlayerRecs[0].place, рахує очки (MS->bonus[0..2]), дає нагороди (award[0], award[1] — репліки), переводить на
// наступний рівень і вибирає репліку (+0x1C), запис (+0xAC) і тег результату (+0xB0). Повертає наступний екран
s32 Career_RaceSummary(void) {
    s32 ret;
    s32 mode;
    s32 res;
    s32 i;
    s32 k;
    s32 upg;
    s32 cop;
    s32 maxed;
    s32 r;
    s16 msg;
    u8* cnt;
    s16* out;
    s32 v;
    s32 n;
    s32 mx;

    ret = 10;
    mode = 0;
    upg = 0;
    cop = 0;
    maxed = 0;
    cnt = ME->unk18;
    gSave.unk2C[0] = cnt[1];
    gSave.unk2C[1] = cnt[5];
    for (i = 0; i < 1; i++) {
        if (!HAS(i) && i < 8 && (((u32)ME->rec.d >> (i * 4)) & 0xF)) {
            ME->rec.d &= ~(0xF << (i * 4));
        }
    }
    ME->rec.a = gRacerProfiles[0].rec.a;
    ME->rec.b = gRacerProfiles[0].rec.b;
    ME->rec.c = gRacerProfiles[0].rec.c;
    ME->rec.d = gRacerProfiles[0].rec.d;
    for (i = 0; i < 16; i++) {
        gSave.rec[i].a = gRacerProfiles[i + 2].rec.a;
        gSave.rec[i].b = gRacerProfiles[i + 2].rec.b;
        gSave.rec[i].c = gRacerProfiles[i + 2].rec.c;
        gSave.rec[i].d = gRacerProfiles[i + 2].rec.d;
    }
    Rand_Seed(((GetRCnt(0xF2000002) & 0xFF) * 0xCE9) >> 6);
    MS->line = 300;
    MS->resultTag = 300;
    MS->bonus[1] = 0;
    MS->bonus[0] = 0;
    MS->bonus[2] = 0;
    MS->award[0] = 0;
    MS->award[1] = 0;
    MS->msg = 0;
    switch (ME->place) {
    case 0xFB:
        res = 1;
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xF8:
        res = 1;
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xF9:
        res = 1;
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 0xFA:
        res = 2;
        MS->bonus[0] = gPlaceBonusD[gSave.rank];
        gSave.losses++;
        break;
    case 0xFC:
    case 0xFD:
    case 0xFF:
        res = 4;
        MS->bonus[0] = gPlaceBonusB[gSave.rank];
        gSave.wrecked++;
        break;
    case 0xFE:
        res = 3;
        MS->bonus[0] = gPlaceBonusC[gSave.rank];
        gSave.busted++;
        break;
    case 1:
        res = 1;
        MS->bonus[0] = gRankBonus[0][gSave.rank];
        gSave.wins[0]++;
        COURSE_QUALIFY();
        break;
    case 2:
        res = 1;
        MS->bonus[0] = gRankBonus[1][gSave.rank];
        gSave.wins[1]++;
        COURSE_QUALIFY();
        break;
    case 3:
        res = 1;
        MS->bonus[0] = gRankBonus[2][gSave.rank];
        gSave.wins[2]++;
        COURSE_QUALIFY();
        break;
    case 4 ... 16:
        res = 2;
        MS->bonus[0] = gRankBonus[ME->place - 1][gSave.rank];
        gSave.losses++;
        break;
    default:
        res = 2;
        MS->bonus[0] = gPlaceBonusA[gSave.rank];
        gSave.losses++;
        break;
    }
    MS->bonus[0] += Rand_Next() % 9;
    MS->bonus[1] = (cnt[1] - gBonusLossMul[gSave.rank] * cnt[5]) * gBonusMulA[gSave.rank] +
                (cnt[0] - gBonusLossMul[gSave.rank] * cnt[4]) * gBonusMulB[gSave.rank] +
                (*(u16*)&cnt[2] - gBonusLossMul[gSave.rank] * *(u16*)&cnt[6]) * gBonusMulC[gSave.rank] + Rand_Next() % 9;
    if (MS->bonus[0] + MS->bonus[1] > 0) {
        MS->bonus[2] = MS->bonus[0] + MS->bonus[1];
    } else {
        MS->bonus[2] = 0;
    }
    if (ME->nitroStock < gNitroMinStock[gSave.rank]) {
        ME->nitroStock = gNitroMinStock[gSave.rank];
    }
    r = MS->bonus[2];
    if (r < 0x3F || res == 4 || res == 3) {
        // Bad race: no points, and for a crash or arrest the racer loses part of his progress
        // Погана гонка: очок немає, а за аварію чи арешт гонщик втрачає частину досягнутого
        mode = -1;
        MS->bonus[1] = 0;
        MS->bonus[2] = 0;
        if (gSave.awardStep > 0) {
            k = -1;
            for (i = 5; i >= 0; i--) {
                if (i < 8 && (((u32)ME->rec.d >> (i * 4)) & 0xF)) {
                    k = i;
                    break;
                }
            }
            if (res == 4) {
                if (ME->nitroStock > gNitroMinStock[gSave.rank]) {
                    if (ME->nitroStock > gNitroPack[gSave.rank]) {
                        ME->nitroStock -= gNitroPack[gSave.rank];
                    } else {
                        ME->nitroStock = gNitroMinStock[gSave.rank];
                    }
                    MS->award[0] = 0x5F5;
                }
            } else if (res == 3) {
                if (k >= 0) {
                    ME->rec.d &= ~(0xF << (k * 4));
                    if (ME->rec.b == k) {
                        ME->rec.c = 0;
                    }
                    MS->award[0] = 0x5F6;
                } else {
                    for (i = 8; i >= 0; i--) {
                        if (HAS(i)) {
                            ME->rec.a &= ~(1 << i);
                            ME->rec.b = 9;
                            ME->rec.c = 0;
                            MS->award[0] = 0x5F4;
                            break;
                        }
                    }
                }
            }
            gSave.awardStep--;
        }
    } else if (ME->place == 0xF8 || ME->place == 0xFB) {
        maxed = 1;
    } else if (r >= gRankPointsC[gSave.rank]) {
        if (res == 1) {
            mode = 1;
            upg = 1;
            cop = 0;
        } else {
            mode = 1;
            upg = 0;
            cop = 0;
        }
    } else if (r >= gRankPointsB[gSave.rank]) {
        mode = 1;
        if (ME->place < 10) {
            upg = 0;
            cop = 0;
            gSave.awardStep++;
        } else {
            mode = 0;
            upg = 0;
            cop = 1;
        }
    } else if (r >= gRankPointsA[gSave.rank] && ME->place <= 10) {
        mode = 0;
        upg = 0;
        cop = 1;
    } else {
        mode = 0;
        upg = 0;
        cop = 0;
    }
    out = &MS->award[0];
    if (maxed > 0) {
        if (gSave.rank == 1) {
            ME->nitroStock = 3;
        } else if (gSave.rank == 3) {
            ME->nitroStock = 6;
        }
        *out = 0x636;
    }
    if (cop > 0) {
        gSave.awardStep %= 8;
        switch (gSave.awardStep) {
        default:
        case 0:
            gSave.awardStep++;
        case 1:
            if (!HAS(gAwardItems1[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << gAwardItems1[ME->gang][gSave.rank];
                *out = 0x5F7;
                break;
            }
            gSave.awardStep++;
        case 2:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 3:
            gSave.awardStep++;
        case 4:
        case 5:
            if (!HAS(gAwardItems2[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << gAwardItems2[ME->gang][gSave.rank];
                *out = 0x5F7;
                break;
            }
            gSave.awardStep++;
        case 6:
        case 7:
            if (gNitroCap[gSave.rank] < ME->nitroStock) {
                ME->nitroStock++;
                *out = 0x635;
            } else {
                ME->nitroStock++;
                *out = 0x5F9;
            }
            break;
        }
    }
    if (mode > 0) {
        gSave.awardStep++;
        gSave.awardStep %= 8;
        switch (gSave.awardStep) {
        default:
        case 0:
            gSave.awardStep++;
        case 1:
            n = gAwardItems1[ME->gang][gSave.rank];
            if (n < 6) {
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems1[ME->gang][gSave.rank], gAwardAdd2, gAwardAdd2);
                }
                break;
            }
            gSave.awardStep++;
        case 2:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 3:
            if (gAwardItems1[ME->gang][gSave.rank] < 6) {
                n = gAwardItems2[ME->gang][gSave.rank];
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems2[ME->gang][gSave.rank], gAwardAdd1, gAwardAdd1);
                }
                break;
            }
            gSave.awardStep++;
        case 4:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 5:
            if (!HAS(gAwardItems4[ME->gang][gSave.rank])) {
                ME->rec.a |= 1 << gAwardItems4[ME->gang][gSave.rank];
                *out = 0x5F7;
                break;
            }
            gSave.awardStep++;
        case 6:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
            gSave.awardStep++;
        case 7:
            if (gAwardItems2[ME->gang][gSave.rank] < 6) {
                n = gAwardItems3[ME->gang][gSave.rank];
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems3[ME->gang][gSave.rank], gAwardAdd1, gAwardAdd1);
                }
            } else if (gNitroCap[gSave.rank] < ME->nitroStock) {
                ME->nitroStock++;
                *out = 0x635;
            } else {
                ME->nitroStock++;
                *out = 0x5F9;
            }
            break;
        }
    }
    out = &MS->award[1];
    if (upg > 0) {
        gSave.awardStep++;
        gSave.awardStep %= 8;
        switch (gSave.awardStep) {
        default:
        case 0:
            gSave.awardStep++;
        case 1:
            n = gAwardItems1[ME->gang][gSave.rank];
            if (n < 6) {
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems1[ME->gang][gSave.rank], gAwardAdd2, gAwardAdd2);
                }
                break;
            }
            gSave.awardStep++;
        case 2:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 3:
            if (gAwardItems1[ME->gang][gSave.rank] < 6) {
                n = gAwardItems2[ME->gang][gSave.rank];
                if (!HAS(n)) {
                    ME->rec.a |= 1 << n;
                    *out = 0x5F7;
                } else {
                    UPGRADE(gAwardItems2[ME->gang][gSave.rank], gAwardAdd1, gAwardAdd1);
                }
                break;
            }
            gSave.awardStep++;
        case 4:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
        case 5:
            if (ME->gang == 0) {
                n = gAwardItems1[1][gSave.rank];
                if (HAS(n)) {
                    UPGRADE(gAwardItems1[1][gSave.rank], gAwardAdd1, gAwardAdd1);
                    break;
                }
            } else {
                n = gAwardItems1[0][gSave.rank];
                if (HAS(n)) {
                    UPGRADE(gAwardItems1[0][gSave.rank], gAwardAdd1, gAwardAdd1);
                    break;
                }
            }
            ME->rec.a |= 1 << n;
            *out = 0x5F7;
            break;
        case 6:
            if (ME->nitroStock <= gNitroCap[gSave.rank]) {
                ME->nitroStock += gNitroPack2[gSave.rank];
                *out = 0x5F9;
                break;
            }
            gSave.awardStep++;
        case 7:
            if (gAwardItems2[ME->gang][gSave.rank] > 5) {
                if (ME->nitroStock++ > gNitroCap[gSave.rank]) {
                    *out = 0x635;
                } else {
                    *out = 0x5F9;
                    gSave.awardStep++;
                }
                break;
            }
            n = gAwardItems3[ME->gang][gSave.rank];
            if (!HAS(n)) {
                ME->rec.a |= 1 << n;
                *out = 0x5F7;
            } else {
                UPGRADE(gAwardItems3[ME->gang][gSave.rank], gAwardAdd2, gAwardAdd1);
            }
            break;
        }
    }
    // Advance to the next level once all level flags are collected; otherwise a line for the 3rd or 6th win
    // Перехід на наступний рівень, коли зібрано всі прапорці рівня; інакше репліка за 3-ю або 6-ю перемогою
    switch (gSave.rank) {
    case 0:
        if (Progress_AllCoursesWon(1, 9)) {
            ret = 0xB;
            gSave.rank++;
            MenuRes_Load(9, 1);
            MS->line = 0x3430424A; // "JB04"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4A6;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x48E;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x49A;
                break;
            }
        }
        break;
    case 1:
        ret = 0xE;
        if (Progress_AllCoursesWon(0x1C, 0x1C)) {
            ret = 0xC;
            gSave.qualified = 0;
            gSave.rank++;
            gSave.optFlags |= 0x10;
            MenuRes_Load(9, 1);
            MS->line = 0x3330424A; // "JB03"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4AA;
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x32305450; // "PT02"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4AE;
        }
        break;
    case 2:
        if (Progress_AllCoursesWon(10, 0x12)) {
            ret = 0xF;
            gSave.rank++;
            MenuRes_Load(9, 1);
            MS->line = 0x3130424A; // "JB01"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4B2;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x492;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x49E;
                break;
            }
        }
        break;
    case 3:
        ret = 0x12;
        if (Progress_AllCoursesWon(0x1D, 0x1D)) {
            ret = 0x10;
            gSave.qualified = 0;
            gSave.rank++;
            gSave.optFlags |= 0x10;
            MenuRes_Load(9, 1);
            MS->line = 0x3530424A; // "JB05"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4B6;
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x32305053; // "SP02"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4BA;
        }
        break;
    case 4:
        if (Progress_AllCoursesWon(0x13, 0x1B)) {
            ret = 0x13;
            gSave.rank++;
            gSave.optFlags |= 0x10;
            MenuRes_Load(9, 1);
            MS->line = 0x3230424A; // "JB02"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4BE;
        } else if (res == 1) {
            switch (gSave.qualified) {
            case 3:
                MenuRes_Load(9, 1);
                MS->line = 0x31305450; // "PT01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x496;
                break;
            case 6:
                MenuRes_Load(9, 1);
                MS->line = 0x31305053; // "SP01"
                i = Rand_Next() & 3;
            MS->msg = i + 0x4A2;
                break;
            }
        }
        break;
    case 5:
        ret = 0x17;
        if (Progress_AllCoursesWon(0x1E, 0x1E)) {
            ret = 0x14;
            gSave.coursesWon[gSave.course >> 3] &= ~(1 << (gSave.course & 7));
        } else {
            MenuRes_Load(9, 1);
            MS->line = 0x3830424A; // "JB08"
            i = Rand_Next() & 3;
            MS->msg = i + 0x4C2;
        }
        break;
    }
    // Regular line by result if there is no special one
    // Звичайна репліка за результатом, якщо особливої немає
    if (MS->msg == 0) {
        switch (res) {
        case 1:
            if (ME->gang == 0) {
                MenuRes_Load(0x1A, 1);
                k = Rand_Next() & 7;
                if (k >= 3) {
                    k = Rand_Next() & 7;
                }
                MS->line = gPicIds09[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x462;
                } else {
                    msg = k * 4 + 0x46E;
                }
            } else {
                MenuRes_Load(0x1B, 1);
                k = Rand_Next() & 7;
                if (k >= 3) {
                    k = Rand_Next() & 7;
                }
                MS->line = gPicIds10[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x46E;
                } else {
                    msg = k * 4 + 0x46E;
                }
            }
            MS->msg = msg + i;
            break;
        case 3:
            MenuRes_Load(0x14, 1);
            k = Rand_Next() % 11;
            MS->line = gPicIds15[k];
            MS->msg = k * 4 + 0x522 + (Rand_Next() & 3);
            break;
        case 4:
            MenuRes_Load(0x17, 1);
            k = Rand_Next() % 5;
            MS->line = gPicIds18[k];
            MS->msg = k * 4 + 0x4FA + (Rand_Next() & 3);
            break;
        default:
            if (ME->gang == 0) {
                MenuRes_Load(0x1C, 1);
                k = Rand_Next() % 10;
                if (k >= 5) {
                    k = Rand_Next() % 10;
                }
                MS->line = gPicIds11[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x4C6;
                    MS->msg = msg + i;
                    break;
                }
            } else {
                MenuRes_Load(0x1D, 1);
                k = Rand_Next() % 10;
                if (k >= 5) {
                    k = Rand_Next() % 10;
                }
                MS->line = gPicIds12[k];
                i = Rand_Next() & 3;
                if (k < 3) {
                    msg = k * 4 + 0x4D2;
                    MS->msg = msg + i;
                    break;
                }
            }
            MS->msg = k * 4 + 0x4D2 + i;
            if (k < 5 && ME->nitroStock < 2 && i == 0) {
                ME->nitroStock += gNitroLowBonus[gSave.rank];
            }
            break;
        }
    }
    switch (res) {
    case 1:
        MS->resultTag = 0x524E4E57; // "WNNR"
        break;
    case 3:
        MS->resultTag = 0x44545342; // "BSTD"
        break;
    case 4:
        MS->resultTag = 0x444B5257; // "WRKD"
        break;
    default:
        MS->resultTag = 0x52534F4C; // "LOSR"
        break;
    }
    return ret;
}
#undef gSave.rank
#undef COURSE_QUALIFY
#undef gSave.awardStep
#undef ME
#undef HAS
#undef NIB
#undef UPGRADE
