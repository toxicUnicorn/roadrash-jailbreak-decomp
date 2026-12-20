// Coll_Step (G): 1148 mismatched lines by GNU diff of normalized opcodes (2026-10-29, sketch from Ghidra; the
// structural opdiff metric is unstable here — it jumps by hundreds from a single instruction). The call order matches
// fully. Lookup of a node in a cell (Grid_Find) and choice of the smallest id (Grid_Next) are inlined functions in the
// original: corners c[0..3] and the o/cur pair on the stack, addresses passed in registers (sp+0x20…0x2C,
// sp+0x30/0x34). Remaining: frame 104 instead of 112 (in the original the first-phase node counter shares slot sp+0x20
// with c[0], and there are more spills), the build is ~90 instructions longer, so the jump tables are 8 bytes shorter
// and everything shifts. gCollHits here is addressed from gCollDt + 0x10 because HitRec is declared further down in
// ovl_g.c; when moving to src the declaration must be raised.
// Coll_Step (G): 1148 розбіжних рядків за GNU diff нормалізованих опкодів (2026-10-29, нарис з Ghidra; структурна міра
// opdiff тут нестійка — стрибає на сотні від однієї інструкції). Порядок викликів збігається повністю. Пошук вузла в
// клітинці (Grid_Find) і вибір найменшого id (Grid_Next) в оригіналі — вбудовані функції: кути c[0..3] і пара o/cur на
// стеку, адреси передано в регістрах (sp+0x20…0x2C, sp+0x30/0x34). Лишилось: кадр 104 замість 112 (в оригіналі
// лічильник вузлів першої фази ділить слот sp+0x20 з c[0] і більше спілів), збірка довша на ~90 інструкцій, через що
// таблиці переходів коротші на 8 байтів і все зсувається. gCollHits тут адресовано від gCollDt + 0x10, бо HitRec
// оголошено нижче в ovl_g.c; при перенесенні в src оголошення треба підняти.
extern s32 gGridOriginX[2];
extern s32 gGridOriginZ[2];
extern u8 gCollGrid[48][24];
extern s32 gCollRanges[];
extern s32 gNumCollHits;
extern u32 gCollMasksCopy[];
extern s32 gCollGroup3Mask;
void Coll_RacerOneSided(u8* r, u8* o);
void Coll_RacerProp(u8* r, u8* o);
s32 func_800AB7A0(u8* r, u8* q, s32 noRec);
void Coll_RacerVsRacer(u8* r, u8* o);
void Coll_RacerTraffic(u8* r, u8* q);
void func_800AE794(u8* r, u8* o);
void func_800B208C(u8* r);
void Coll_Stub();
void Coll_TrafficPair(u8* r, u8* o);
void Coll_ModelObject(u8* r, u8* o);
void Coll_PushApart(s32 a, s32 b);
void Coll_PushProp(u8* a, u8* b);
void Racer_HitRumble(u8* r, u8* a, s32 b, s32 c, s32 d);
void Racer_CollideGround(u8* r);
void Coll_ProcessTable(void);
s32 Prop_BounceOffPlane(u8* r, u8* p, s16* n, s32 mode);
#define D_800CCE48_ADDR ((u8*)&gCollDt + 0x10)

// Grid cell 24×24 (per player) for point p: from the start of gGridOriginX/gGridOriginZ of the first player, and outside
// his square in the two-player game — from the second, in the lower half of the grid (rows 24–47)
// Клітинка сітки 24×24 (на гравця) для точки p: від початку gGridOriginX/gGridOriginZ першого гравця, а поза його квадратом
// у грі вдвох — від другого, у нижній половині сітки (рядки 24–47)
#define GRID_CELL(p, cx, cz)                                                                                           \
    cx = ((((s32*)(p))[0] - gGridOriginX[0]) >> 21) + 11;                                                                \
    cz = ((((s32*)(p))[2] - gGridOriginZ[0]) >> 21) + 11;                                                                \
    if (gGameState->numPlayers != 1 && (cx >= 24 || (u32)cz >= 24)) {                                                       \
        cx = ((((s32*)(p))[0] - gGridOriginX[1]) >> 21) + 11;                                                            \
        cz = ((((s32*)(p))[2] - gGridOriginZ[1]) >> 21) + 11;                                                            \
        cz += 24 << (cz >> 31);                                                                                        \
    }

// First node after its own (id) in the cell of point p; 0x80 — point outside the grid
// Перший вузол після власного (id) у клітинці точки p; 0x80 — точка поза сіткою
static inline void Grid_Find(s32* p, u32 id, u32* out) {
    u32 cx;
    s32 cz;
    u32 n;

    GRID_CELL(p, cx, cz)
    if (cx < 24 && (u32)cz < (u32)(24 << (gGameState->numPlayers - 1))) {
        n = gCollGrid[cz][cx];
        while (n != 0x80 && gGridNodes[n * 2 + 1] != id) {
            n = gGridNodes[n * 2];
        }
        *out = gGridNodes[n * 2];
    } else {
        *out = 0x80;
    }
}

// Four corners of the object's rectangle (p — 4 points of 0xC bytes)
// Чотири кути прямокутника об'єкта (p — 4 точки по 0xC байтів)
#define GRID_FIND4(p, id)                                                                                              \
    Grid_Find((s32*)(p), id, &c[0]);                                                                                   \
    Grid_Find((s32*)(p) + 3, id, &c[1]);                                                                               \
    Grid_Find((s32*)(p) + 6, id, &c[2]);                                                                               \
    Grid_Find((s32*)(p) + 9, id, &c[3]);

#define NODE_ID(k) gGridNodes[(k) * 2 + 1]
#define NODE_NEXT(k) gGridNodes[(k) * 2]
#define MIN_ID(a, b) ((a) + (((b) - (a)) & ((s32)((b) - (a)) >> 31)))

// Smallest id among the heads of the four lists c (sentinel 0x80 has id 0xFF) — into *cur, its object — into *out;
// returns the object's position
// Найменший id серед голів чотирьох списків c (вартовий 0x80 має id 0xFF) — у *cur, його об'єкт — у *out; повертає
// позицію об'єкта
static inline s32* Grid_Next(u32* c, u32* cur, u8** out) {
    u32 id;
    u8* o;
    s32* q;
    RacerList* l;

    id = MIN_ID(NODE_ID(c[0]), NODE_ID(c[1]));
    id = MIN_ID(id, MIN_ID(NODE_ID(c[2]), NODE_ID(c[3])));
    if ((id >> 5) != 6) {
        l = &gRacerList[id >> 5];
        o = (u8*)l->first + l->stride * (id & 0x1F);
        q = (s32*)(o + 0xB8);
    } else {
        o = (u8*)gPoolObj118.items + (id & 0x1F) * 0x118;
        q = (s32*)(o + 0xC);
    }
    *out = o;
    *cur = id;
    return q;
}

// Next neighbor o (id — cur) and the approximate in-plane distance d to it from r: max + min / 2
// Наступний сусід o (id — cur) і наближена відстань d до нього в площині від r: max + min / 2
#define GRID_NEXT(r)                                                                                                   \
    q = Grid_Next(c, &cur, &o);                                                                                        \
    dx = q[0] - *(s32*)((r) + 0xB8);                                                                                   \
    dz = q[2] - *(s32*)((r) + 0xC0);                                                                                   \
    dx = ABS(dx);                                                                                                      \
    dz = ABS(dz);                                                                                                      \
    mn = dz;                                                                                                           \
    if (dx < dz) {                                                                                                     \
        mn = dx;                                                                                                       \
    }                                                                                                                  \
    d = dx + dz - mn / 2;

// Removes node cur from the list heads where it stands
// Знімає вузол cur з голів списків, де він стоїть
#define GRID_ADVANCE()                                                                                                 \
    if (NODE_ID(c[0]) == cur) {                                                                                        \
        c[0] = NODE_NEXT(c[0]);                                                                                        \
    }                                                                                                                  \
    if (NODE_ID(c[1]) == cur) {                                                                                        \
        c[1] = NODE_NEXT(c[1]);                                                                                        \
    }                                                                                                                  \
    if (NODE_ID(c[2]) == cur) {                                                                                        \
        c[2] = NODE_NEXT(c[2]);                                                                                        \
    }                                                                                                                  \
    if (NODE_ID(c[3]) == cur) {                                                                                        \
        c[3] = NODE_NEXT(c[3]);                                                                                        \
    }

#define GRID_ANY() (c[0] != 0x80 || c[1] != 0x80 || c[2] != 0x80 || c[3] != 0x80)

// Whether racer r is in a hard collision: hit kind 0x1E0 in 0x238 and (bit 0x200000 or |speed 0x28C| > 0xB2B8)
// Чи гонщик r у сильному зіткненні: вид удару 0x1E0 у 0x238 і (біт 0x200000 або |швидкість 0x28C| > 0xB2B8)
#define HARD_HIT(r)                                                                                                    \
    ((*(u32*)((r) + 0x238) & 0x1E0) && ((*(u32*)((r) + 0x238) & 0x200000) || ABS(*(s32*)((r) + 0x28C)) > 0xB2B8))

// Frame collision grid (dt — in gCollDt). Resets grid gCollGrid (48×24 list heads, 0x80 — empty) and puts into it
// gGridNodes nodes {next, id} for the points of active objects of groups 6..0 of the gRacerList list (id — group << 5 |
// number; group 6 — pool gPoolObj118.items with 1 or 4 points, the rest — 4 corners from 0xC4), at most 0x80 nodes. For
// racers of group 0 it first clears bit 0x02000000 in 0x238 (and sets bit 24 if 0x268 or 0x2A4 is nonzero) and clears
// 0x228.
// Then, if there is at least one node, it resets the collision table gCollHits and counters gNumCollHits–gNumCollObjs and
// for each object of groups 0–4 walks the four lists of its corners together (by increasing id, starting after its own
// node): for neighbors closer than gCollRanges[group] (0xA0000 more in state 0x184 bit 0 or 0x174 when 0x188 ≠ 4) calls
// the collision handler for the group pair; group 0 first goes separately with racers only (func_800AB7A0 or the
// one-sided Coll_RacerOneSided by HARD_HIT and a zero 0x220 of the owner). After the group 0 pass, Coll_ProcessTable
// processes the table
// Сітка зіткнень кадру (dt — у gCollDt). Скидає сітку gCollGrid (48×24 голів списків, 0x80 — порожньо) і заносить у
// неї вузли gGridNodes {наступний, id} для точок активних об'єктів груп 6..0 списку gRacerList (id — група << 5 |
// номер; група 6 — пул gPoolObj118.items з 1 або 4 точками, решта — 4 кути від 0xC4), не більше 0x80 вузлів. Гонщикам
// групи 0 спершу знімає біт 0x02000000 у 0x238 (і ставить біт 24, якщо 0x268 чи 0x2A4 ненульові) та чистить 0x228.
// Тоді, якщо є хоч один вузол, скидає таблицю зіткнень gCollHits і лічильники gNumCollHits–gNumCollObjs і для кожного
// об'єкта груп 0–4 обходить разом чотири списки його кутів (за зростанням id, починаючи після власного вузла): для
// сусідів, ближчих за gCollRanges[група] (на 0xA0000 більше в стані 0x184 біт 0 або 0x174 при 0x188 ≠ 4), викликає
// обробник зіткнення за парою груп; група 0 спершу проходить окремо лише з гонщиками (func_800AB7A0 або однобічний
// Coll_RacerOneSided за HARD_HIT і нульовим 0x220 власника). Після обходу групи 0 таблицю обробляє Coll_ProcessTable
void Coll_Step(s32 dt) {
    u8* r;
    s32* p;
    RacerList* l;
    u8* o;
    s32* q;
    u32 c[4];
    u32 cx;
    s32 cz;
    u32 n;
    u32 cur;
    s32 dx;
    s32 dz;
    s32 mn;
    s32 d;
    s32 range;
    s32 g;
    s32 i;
    s32 j;
    s32 k;
    s32 cnt;
    s32 a;
    s32 b;
    u16 id;
    s16 nv[3];

    p = NULL;
    gCollDt = dt;
    for (i = 0; i < 0x30; i++) {
        ((u32*)gCollGrid[i])[0] = 0x80808080;
        ((u32*)gCollGrid[i])[1] = 0x80808080;
        ((u32*)gCollGrid[i])[2] = 0x80808080;
        ((u32*)gCollGrid[i])[3] = 0x80808080;
        ((u32*)gCollGrid[i])[4] = 0x80808080;
        ((u32*)gCollGrid[i])[5] = 0x80808080;
    }
    gGridOriginX[0] = *(s32*)((u8*)gPlayer1Racer + 0xB8) + 0xF0000;
    gGridOriginZ[0] = *(s32*)((u8*)gPlayer1Racer + 0xC0) + 0xF0000;
    if (gGameState->numPlayers >= 2) {
        gGridOriginX[1] = *(s32*)((u8*)gPlayer2Racer + 0xB8) + 0xF0000;
        gGridOriginZ[1] = *(s32*)((u8*)gPlayer2Racer + 0xC0) + 0xF0000;
    }

    cnt = 0;
    k = 1;
    for (g = 6; g >= 0; g--, k = 4) {
        l = &gRacerList[g];
        if (*l->count == 0) {
            continue;
        }
        if (g != 6) {
            p = (s32*)((u8*)l->first + 0xC4);
        }
        r = (u8*)l->first;
        for (i = *l->lastIndex; i >= 0; i--, r += l->stride, p = (s32*)((u8*)p + l->stride)) {
            if (g == 1 && *(u32*)(r + 0x25C) < 2) {
                continue;
            }
            if (g == 6) {
                id = *(u16*)r;
                if (id == 0 || *(s16*)(r + 0x94) == 0) {
                    continue;
                }
                if (*(s32*)(r + 8) != 1) {
                    p = (s32*)(r + 0x18);
                    k = 4;
                } else {
                    p = (s32*)(r + 0xC);
                    k = 1;
                }
            } else {
                id = *(u16*)(r + 0xAC);
                if (*(s16*)(r + 0x140) == 0) {
                    continue;
                }
                if (g == 0) {
                    a = 0;
                    *(u32*)(r + 0x238) &= ~0x02000000;
                    if (*(s32*)(r + 0x268) != 0 || *(s32*)(r + 0x2A4) != 0) {
                        a = 1;
                    }
                    *(u32*)(r + 0x228) = 0;
                    *(u32*)(r + 0x238) |= a << 24;
                } else if (id == 0) {
                    continue;
                }
            }
            for (j = 0; j != k; j++) {
                GRID_CELL(p + j * 3, cx, cz)
                if (cx < 24 && (u32)cz < (u32)(24 << (gGameState->numPlayers - 1))) {
                    n = gCollGrid[cz][cx];
                    if (n == 0x80 || NODE_ID(n) != id) {
                        NODE_NEXT(cnt) = n;
                        NODE_ID(cnt) = id;
                        gCollGrid[cz][cx] = cnt;
                        cnt++;
                        if (cnt == 0x80) {
                            goto full;
                        }
                    }
                }
            }
        }
    }
full:
    if (cnt == 0) {
        return;
    }
    gNumCollHits = 0;
    Mem_Set32(D_800CCE48_ADDR, 0, 0x120);
    gCollMasksCopy[0] = gCollMasks[0];
    gCollMasksCopy[1] = gCollMasks[1];
    gCollMasks[0] = 1;
    gCollGroup3Mask = 0;
    gNumCollObjs = 0;
    gCollMasks[1] = 0;
    Mem_Set32(gCollObjs, 0, 8);

    // Racer vs racer
    // Гонщик з гонщиком
    l = gRacerList;
    if (*l->count != 0) {
        p = (s32*)((u8*)l->first + 0xC4);
        r = (u8*)l->first;
        for (i = *l->lastIndex; i >= 0; i--, r += l->stride, p = (s32*)((u8*)p + l->stride)) {
            if (*(s16*)(r + 0x140) == 0) {
                continue;
            }
            id = *(u16*)(r + 0xAC);
            range = gCollRanges[0];
            GRID_FIND4(p, id)
            while (GRID_ANY()) {
                GRID_NEXT(r)
                if (d < range && (cur >> 5) == 0) {
                    a = 0;
                    if (HARD_HIT(r)) {
                        a = 1;
                    }
                    b = 0;
                    if (HARD_HIT(o)) {
                        b = 1;
                    }
                    if ((!b && a) || *(s16*)(*(u8**)(r + 0x354) + 0x220) == 0) {
                        Coll_RacerOneSided(o, r + 0xAC);
                    } else if ((!a && b) || *(s16*)(*(u8**)(o + 0x354) + 0x220) == 0) {
                        Coll_RacerOneSided(r, o + 0xAC);
                    } else {
                        func_800AB7A0(r, o, 0);
                    }
                }
                GRID_ADVANCE()
            }
        }
    }

    // Each group vs everything nearby
    // Кожна група з усім, що поруч
    for (g = 0, l = gRacerList; g < 5; g++, l++) {
        if (*l->count == 0) {
            continue;
        }
        r = (u8*)l->first;
        p = (s32*)(r + 0xC4);
        for (i = *l->lastIndex; i >= 0; i--, r += l->stride, p = (s32*)((u8*)p + l->stride)) {
            if (*(s16*)(r + 0x140) == 0 || (g != 0 && *(u16*)(r + 0xAC) == 0) ||
                (g == 1 && *(u32*)(r + 0x25C) < 2)) {
                continue;
            }
            a = 0;
            if ((*(u32*)(r + 0x184) & 1) || (*(s32*)(r + 0x174) != 0 && *(s16*)(r + 0x188) != 4)) {
                a = 1;
            }
            id = *(u16*)(r + 0xAC);
            range = gCollRanges[g] + (-a & 0xA0000);
            switch (g) {
            case 0:
                GRID_FIND4(p, id)
                while (GRID_ANY()) {
                    GRID_NEXT(r)
                    if (d < range) {
                        switch (cur >> 5) {
                        case 0:
                            break;
                        case 1:
                        case 2:
                            if ((u16)(*(u16*)(o + 0x220) - 0x3C) > 3) {
                                Coll_RacerVsRacer(r, o);
                            }
                            break;
                        case 3:
                            Coll_RacerTraffic(r, o);
                            break;
                        case 4:
                            if ((*(u16*)(*(u8**)o + 0xE) & 2) && !(*(u32*)(o + 0x250) & 0x1A06)) {
                                func_800AE794(r, o + 0xAC);
                            } else {
                                Coll_RacerOneSided(r, o + 0xAC);
                            }
                            break;
                        case 5:
                            if (*(s32*)(o + 0x130) > 0x10000 && *(s32*)(o + 0x134) > 0x10000) {
                                Coll_RacerProp(r, o + 0xAC);
                            } else {
                                Coll_RacerOneSided(r, o + 0xAC);
                            }
                            break;
                        case 6:
                            if (*(s32*)(o + 8) == 0) {
                                if (*(s32*)(o + 0x84) > 0x10000 && *(s32*)(o + 0x88) > 0x10000) {
                                    Coll_RacerProp(r, o);
                                } else {
                                    Coll_RacerOneSided(r, o);
                                }
                            } else {
                                func_800AE794(r, o);
                            }
                            break;
                        }
                    }
                    GRID_ADVANCE()
                }
                k = func_800B3AD0(r, (*(u32*)(r + 0x238) & 0x600) != 0);
                if (*(u8**)(r + 0x358) != NULL &&
                    ((k & 1) != ((k & 2) >> 1) || (k == 0 && ((*(s32*)(r + 0x184) >> 20) & 0xF)))) {
                    func_800B3AD0(*(u8**)(r + 0x358), (*(u32*)(r + 0x238) & 0x600) != 0);
                }
                if ((*(u32*)(r + 0x238) & 0x600) && !(*(u32*)(r + 0x234) & 0x800000)) {
                    Racer_CollideGround(r);
                } else {
                    if ((*(u32*)(r + 0x234) & 0x400000) && !(*(u32*)(r + 0x238) & 0xF) &&
                        Racer_CollideObstacle(r, r + 0xAC, (s16*)(r + 0x334), 4)) {
                        Sfx_PlayWorld(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), (*(u32*)(r + 0x234) & 0xE) ? 0x11 : 3,
                                      0);
                        if (*(u16*)(r + 0xAC) < gGameState->numPlayers &&
                            *(u32*)(*(u8**)(r + 0x354) + 0x25C) < 2 && gDemoMode == 0) {
                            Racer_HitRumble(r, NULL, *(s32*)(r + 0x1E0), 0x165A1C, 1);
                        }
                    }
                }
                break;
            case 1:
                if (*(u32*)(r + 0x25C) < 2) {
                    break;
                }
                // then as group 2
                // далі як група 2
            case 2:
                GRID_FIND4(p, id)
                while (GRID_ANY()) {
                    GRID_NEXT(r)
                    if (d < range) {
                        switch (cur >> 5) {
                        case 1:
                        case 2:
                            Coll_Stub(r, o);
                            break;
                        case 3:
                            Coll_TrafficPair(r, o);
                            break;
                        case 4:
                        case 5:
                            Coll_ModelObject(r, o + 0xAC);
                            break;
                        case 6:
                            Coll_ModelObject(r, o);
                            break;
                        }
                    }
                    GRID_ADVANCE()
                }
                func_800B3AD0(r, (*(u32*)(r + 0x228) >> 30) & 1);
                if ((*(u32*)(r + 0x228) & 0xC0000000) == 0x40000000 &&
                    Vec3_DotS((s16*)(r + 0x20A), (s16*)(r + 0x1C2)) > 0) {
                    func_800B208C(r);
                }
                break;
            case 3:
                GRID_FIND4(p, id)
                while (GRID_ANY()) {
                    GRID_NEXT(r)
                    if (d < range) {
                        if ((cur >> 5) == 3) {
                            Coll_PushApart((s32)r, (s32)o);
                        } else if ((cur >> 5) == 4) {
                            Coll_PushProp(r, o);
                        }
                    }
                    GRID_ADVANCE()
                }
                break;
            case 4:
                if (*(s32*)(r + 0x1E0) == 0) {
                    break;
                }
                GRID_FIND4(p, id)
                while (GRID_ANY()) {
                    GRID_NEXT(r)
                    if (d < range) {
                        if ((cur >> 5) == 5) {
                            Coll_Grp4Object(r, o + 0xAC);
                        } else if ((cur >> 5) == 6) {
                            Coll_Grp4Object(r, o);
                        }
                    }
                    GRID_ADVANCE()
                }
                func_800B3AD0(r, (*(u32*)(r + 0x250) >> 1) & 1);
                if ((*(u32*)(r + 0x250) & 3) == 2 && Vec3_DotS((s16*)(r + 0x20A), (s16*)(r + 0x1C2)) > 0) {
                    nv[0] = -*(s16*)(r + 0x20A);
                    nv[1] = -*(s16*)(r + 0x20C);
                    nv[2] = -*(s16*)(r + 0x20E);
                    Prop_BounceOffPlane(r, r + 0x1F8, nv, 1);
                }
                break;
            }
        }
        if (g == 0 && gNumCollHits != 0) {
            Coll_ProcessTable();
        }
    }
}

#undef GRID_CELL
#undef GRID_FIND4
#undef NODE_ID
#undef NODE_NEXT
#undef MIN_ID
#undef GRID_NEXT
#undef GRID_ADVANCE
#undef GRID_ANY
#undef HARD_HIT
