#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "vlc.h"

void* P32 gVlcTblA;
void* P32 gVlcTblB;
s32 gVlcReady;

// Allocates the VLC tables, once
// Один раз виділяє таблиці VLC
void Vlc_Init(void) {
    if (gVlcReady == 0) {
        gVlcTblA = Mem_Alloc(0x6000, 0);
        gVlcTblB = Mem_Alloc(0x600, 0);
        if (gVlcTblA != NULL && gVlcTblB != NULL) {
            gVlcReady = 1;
        } else {
            Vlc_Free();
        }
    }
}

// Frees the VLC tables
// Звільняє таблиці VLC
void Vlc_Free(void) {
    if (gVlcTblA != NULL) {
        Mem_Free(gVlcTblA);
    }
    gVlcTblA = NULL;
    if (gVlcTblB != NULL) {
        Mem_Free(gVlcTblB);
    }
    gVlcTblB = NULL;
    gVlcReady = 0;
}

// Fills the VLC tables from table arg (0 — the standard one)
// Заповнює таблиці VLC з таблиці arg (0 — стандартна)
void Vlc_Build(s32 arg) {
    if (gVlcTblA != NULL && gVlcTblB != NULL && gVlcReady != 0) {
        Vlc_BuildTables(gVlcTblA, gVlcTblB, (u16*)(u32)arg);
    }
}

// VLC code: length in bits and the code itself (left-aligned)
// Код VLC: довжина в бітах і сам код (вирівняний ліворуч)
typedef struct {
    /* 0x0 */ u8 len;
    /* 0x1 */ u8 pad1;
    /* 0x2 */ u16 code;
} VlcCode;

extern VlcCode gVlcCodesA[96];
extern VlcCode gVlcCodesB[128];
extern u16 gVlcDefaults[]; // default values for the codes / типові значення для кодів
u8* P32 gVlcOutA;
u8* P32 gVlcOutB;

// Builds direct decoding tables: a — by 13 bits (length + u16 value from a + 0x2000), b — by 9 bits (b + 0x200); vals —
// code values (NULL — defaults). -1 if there are no tables
// Будує таблиці прямого декодування: a — за 13 бітами (довжина + значення u16 з a + 0x2000), b — за 9 бітами (b +
// 0x200); vals — значення кодів (NULL — типові). -1, якщо таблиць немає
s32 Vlc_BuildTables(u8* a, u8* b, u16* vals) {
    s32 r = -1;
    s32 i;
    u16* tv;

    gVlcOutA = a;
    gVlcOutB = b;
    if (a != NULL && b != NULL) {
        tv = (u16*)(a + 0x2000);
        if (vals == NULL) {
            vals = gVlcDefaults;
        }
        for (i = 0; i < 96; i++) {
            s32 j;
            s32 n;
            s32 k;
            u16 v;
            u32 base;
            u8 len;

            v = *vals++;
            len = gVlcCodesA[i].len;
            n = 1 << (13 - len);
            // == gVlcCodesA[i].code (VlcCode is 4 bytes, code at offset 2)
            // == gVlcCodesA[i].code (VlcCode — 4 байти, code на зміщенні 2)
            k = i * 2 + 1;
            base = ((u16*)gVlcCodesA)[k] >> 3;
            for (j = 0; j < n; j++) {
                a[base | j] = len;
                tv[base | j] = v;
            }
        }
        a = b;
        tv = (u16*)(a + 0x200);
        for (i = 0; i < 128; i++) {
            s32 j;
            s32 n;
            s32 k;
            u16 v;
            u32 base;
            u8 len;

            v = *vals++;
            len = gVlcCodesB[i].len;
            n = 1 << (9 - len);
            // == gVlcCodesB[i].code (VlcCode is 4 bytes, code at offset 2)
            // == gVlcCodesB[i].code (VlcCode — 4 байти, code на зміщенні 2)
            k = i * 2 + 1;
            base = ((u16*)gVlcCodesB)[k] >> 7;
            for (j = 0; j < n; j++) {
                a[base | j] = len;
                tv[base | j] = v;
            }
        }
        r = 0;
    }
    return r;
}

// Drops n bits from buf and, when 16 have been used up, adds the next word (via w)
// Відкидає n бітів із buf, а коли використано 16, додає наступне слово (через w)
#define VLC_SKIP(n, w)     \
    buf <<= (n);           \
    bits += (n);           \
    if (bits & 0x10) {     \
        bits &= 0xF;       \
        w = *src++;        \
        w <<= bits;        \
        buf |= w;          \
    } else {               \
        bits &= 0xF;       \
    }

// Unpacks one movie frame from the bitstream src into run/level codes for the MDEC in dst: 10 bits of DC (0x1FF - the
// end), then AC codes by two tables: 13 bits (lenA/valA) or, for codes below 0x20, 9 more bits (lenB/valB). Value
// 0x7C1F - the next 16 bits as they are, 0xFE00 - the end of the block. Pads the output to 0x80 bytes with 0xFE00
// Розпаковує кадр відео з потоку бітів src у коди run/level для MDEC у dst: 10 бітів DC (0x1FF — кінець), далі коди AC
// за двома таблицями: 13 бітів (lenA/valA) або, для кодів менших за 0x20, ще 9 бітів (lenB/valB). Значення 0x7C1F —
// наступні 16 бітів як є, 0xFE00 — кінець блоку. Доповнює вихід до 0x80 байтів значенням 0xFE00
s32 Vlc_Decode(u16* src, u16* dst) {
    u32 buf;
    s32 bits;
    u16* start;
    u8* lenA;
    u8* lenB;
    u16* valA;
    u16* valB;
    u8* lp;
    u32 c;
    u32 q;
    u32 v;
    s32 t;

    bits = 0;
    start = dst;
    lenA = gVlcOutA;
    lenB = gVlcOutB;
    valA = (u16*)(lenA + 0x2000);
    valB = (u16*)(lenB + 0x200);
    *dst++ = src[0];
    *dst++ = src[1];
    q = src[2] << 10;
    buf = (src[4] << 16) | src[5];
    src += 6;
    c = buf >> 22;
dc:
    if (c == 0x1FF) {
        goto end;
    }
    VLC_SKIP(10, v);
    c |= q;
    *dst++ = c;
ac:
    c = buf >> 19;
    if (c < 0x20) {
        VLC_SKIP(8, c);
        c = buf >> 23;
        lp = lenB + c;
        // the address of the value, then the value itself
        // адреса значення, далі саме значення
        v = (u32)(valB + c);
        v = *(u16*)v;
    } else {
        lp = lenA + c;
        v = (u32)(valA + c);
        v = *(u16*)v;
    }
    t = *lp;
    VLC_SKIP(t, c);
    if (v != 0x7C1F) {
        *dst++ = v;
        if (v != 0xFE00) {
            goto ac;
        }
        c = buf >> 22;
        goto dc;
    }
    c = buf >> 16;
    *dst++ = c;
    c = *src++;
    buf <<= 16;
    c <<= bits;
    buf |= c;
    goto ac;
end:
    c = (s32)dst - (s32)start - 4;
    if (c & 0x7F) {
        if ((s32)dst & 2) {
            *dst++ = 0xFE00;
            c += 2;
        }
        while (c & 0x7F) {
            *(u32*)dst = 0xFE00FE00;
            c += 4;
            dst += 2;
        }
    }
    return 0;
}

// Motorcycle parameters (36 bytes)
// Параметри мотоцикла (36 байтів)
typedef struct {
    /* 0x00 */ u8 pad0[0x18];
    /* 0x18 */ s32 unk18;
    /* 0x1C */ s32 unk1C;
    /* 0x20 */ s32 unk20;
} RacerClass;

extern RacerClass gRacerClasses[];

s32 Fix_Mul64(s32 a, s32 b); // the callers use only v0 / з результату беруть лише v0

// The larger of a and b (inline function parameters give move copies, as in the original)
// Більше з a і b (параметри inline-функцій дають копії move, як в оригіналі)
static inline s32 Vlc_Max(s32 a, s32 b) {
    return b < a ? a : b;
}

// The smaller of a and b
// Менше з a і b
static inline s32 Vlc_Min(s32 a, s32 b) {
    return a < b ? a : b;
}

// x * 0.05 * unk18 of entry k, clamped from below to 0x300000 (48.0) and from above to unk18 itself
// x * 0.05 * unk18 запису k, обмежене знизу 0x300000 (48.0), а зверху — самим unk18
s32 Reach_MaxRight(s32 x, s32 k) {
    s32 m;
    s32 v;

    m = gRacerClasses[k].unk18;
    v = Fix_MulInl(x, 0xCCC);
    v = Fix_MulInl(v, m);
    v = Vlc_Max(v, 0x300000);
    return Vlc_Min(v, m);
}

// The other side limit for class k: the faster (x), the closer to 64.0, but never above unk1C itself
// Межа з іншого боку для класу k: що більша швидкість x, то ближче до 64.0, але не більше за саме unk1C
s32 Reach_MaxLeft(s32 x, s32 k) {
    s32 v = Fix_Mul64(Fix_Mul64(0x666, x), gRacerClasses[k].unk1C);
    s32 m = gRacerClasses[k].unk1C;

    v = m - v;
    if (v <= 0x400000) {
        v = 0x400000;
    }
    if (v < m) {
        m = v;
    }
    return m;
}

// The same for the distance to the point: unk20 down to 25.0
// Те саме для відстані до точки: від unk20 до 25.0
s32 Reach_MaxDist(s32 x, s32 k) {
    s32 v = Fix_Mul64(Fix_Mul64(0x8F5, x), gRacerClasses[k].unk20);
    s32 m = gRacerClasses[k].unk20;

    v = m - v;
    if (v <= 0x190000) {
        v = 0x190000;
    }
    if (v < m) {
        m = v;
    }
    return m;
}




extern TrafficObj gTraffic[];

// Action of racer o's link (follow; kind — p->unk0 >> 5, number — the lower 5 bits): kind 4 — for a gPoolObj254 object
// with a model of type 3..5 and flag 0x200 sets spec = 1.0; kind 3 — on object gTraffic adds its push to the speed
// along the direction of movement (at least 0x23C36); kind 0 — clears flag 0x2000000 of the other racer
// Дія зв'язку гонщика o (follow; вид — p->unk0 >> 5, номер — молодші 5 бітів): вид 4 — об'єкту gPoolObj254 з моделлю
// типу 3..5 і прапорцем 0x200 ставить spec = 1.0; вид 3 — на об'єкті gTraffic додає до швидкості його поштовх
// уздовж напрямку руху (не менше 0x23C36); вид 0 — знімає прапорець 0x2000000 в іншого гонщика
void Vlc_Follow(Racer* o) {
    FollowObj* p = o->follow;
    u32 v;
    TrafficObj* q;
    CrateObj* r;
    Racer* t;
    s32 s;

    if (p == NULL) {
        return;
    }
    v = p->unk0;
    switch ((s32)(v >> 5)) {
        case 4:
            r = &gPoolObj254.items[v & 0x1F];
            if ((u32)(((r->def->info & 0xF80) >> 7) - 3) < 3 && (r->flags & 0x200)) {
                r->angle = 0x10000;
            }
            break;
        case 3:
            if ((o->rideFlags & 0x60000) == 0x40000) {
                q = &gTraffic[v & 0x1F];
                o->fwdSpeed += Fix_Mul64(q->speed, Vec3_DotS(q->dir, o->rot[3]));
                s = o->fwdSpeed;
                s = s > 0x23C36 ? s : 0x23C36;
                o->fwdSpeed = s;
                o->speed = s;
                Vec3_ScaleS(s, o->rot[3], o->vel);
            }
            break;
        case 0:
            t = &gRacerTbl[v & 0x1F];
            t->input &= ~0x2000000;
            break;
    }
}

// Resets the physics of racer r: zeroes the speeds and counters, masks flags 0x230–0x238.
// 0x9D087 — g = 9.81 in 16.16, 0x9D — the same for 4.12: 0x2DC..0x2E4 — gravity in r's axes (column y of baseRot);
// 0x258 = unkC·g / unk10 of the model parameters; 0x29C — minus the roll (Fix_Atan2, ×0x6488 = 2π·4096 converts to
// radians), 0x28C = roll + steering 0x27C; wheel[3] — pitch via Fix_ArcSin (looks like arcsine)
// Скидає фізику гонщика r: обнуляє швидкості й лічильники, маскує прапорці 0x230–0x238.
// 0x9D087 — g = 9.81 у 16.16, 0x9D — те саме для 4.12: 0x2DC..0x2E4 — гравітація в осях r (стовпець y baseRot); 0x258 =
// unkC·g / unk10 параметрів моделі; 0x29C — мінус крен (Fix_Atan2, ×0x6488 = 2π·4096 переводить у радіани), 0x28C =
// крен + кермо 0x27C; wheel[3] — тангаж через Fix_ArcSin (схоже на арксинус)
void Racer_ResetPhysics(Racer* r) {
    BikeSpec* s = r->spec;

    if (r->follow != NULL) {
        Vlc_Follow(r);
    }
    r->unk30C = 0;
    r->unk308 = 0;
    r->unk304 = 0;
    r->rideHeight = 0;
    r->unk2FC = 0;
    r->slopeForce = 0;
    r->unk2F4 = 0;
    r->unk2F0 = 0;
    r->unk2EC = 0;
    r->movePeriod = 0;
    r->moveTime = 0;
    r->knockAccel = 0;
    r->u260.bike.unk2CC = 0;
    r->u260.bike.steerTime = 0;
    r->u260.bike.nitroTimer = 0;
    r->u260.bike.unk2B8 = 0;
    r->u260.bike.unk2BC = 0;
    r->u260.bike.slideStart = 0;
    r->u260.bike.slideAngle = 0;
    r->u260.bike.slideRate = 0;
    r->u260.bike.slideAccel = 0;
    r->u260.bike.unk2B4 = 0;
    r->u260.bike.leanRate = 0;
    r->u260.bike.leanTarget = 0;
    r->u260.bike.steerRatio = 0;
    r->u260.bike.steerTarget = 0;
    r->u260.bike.steerAngle = 0;
    r->input &= 0xF8000000;
    r->rideFlags &= 0xC0000000;
    r->u238.flags &= 0xF7B00000;
    r->u260.bike.steerRate = 0;
    r->u260.bike.pitch = 0;
    r->u260.bike.pitchAccel = 0;
    r->u260.bike.pitchRate = 0;
    r->yawAccel = 0;
    r->prevYawRate = 0;
    r->yawRate = 0;
    r->u260.bike.unk260 = 0;
    r->u25C.rpm = 0;
    r->rider = NULL;
    r->driveForce = 0;
    r->unk244 = 0;
    r->fwdSpeed = 0;
    r->accel = 0;
    r->maxBrake = FIX_DIV_SIGNED(Fix_Mul64(s->maxBrakeForce, 0x9D087), s->mass);
    r->maxDrive = s->maxTorque;
    r->gear = 0;
    r->markNode = NULL;
    r->unk3A4 = 0;
    r->u260.bike.unk2C4 = 0;
    r->wheel[5] = 0;
    r->wheel[4] = 0;
    r->wheel[3] = 0;
    r->wheel[2] = 0;
    r->wheel[1] = 0;
    r->wheel[0] = 0;
    r->unk33A = 0;
    r->wheel[3] = Fix_ArcSin(r->baseRot[2][1] << 4);
    r->gravSide = r->baseRot[0][1] * 0x9D;
    r->gravUp = r->baseRot[1][1] * 0x9D;
    r->gravFwd = r->baseRot[2][1] * 0x9D;
    r->u260.bike.slopeLean = -((Fix_Atan2(r->gravSide, r->gravUp) * 0x6488) >> 8);
    if (r->partner != NULL && r->listNext != 0) {
        r->partner->yawRate = 0;
    }
    r->u260.bike.lean = r->u260.bike.slopeLean + r->u260.bike.steerAngle;
}
