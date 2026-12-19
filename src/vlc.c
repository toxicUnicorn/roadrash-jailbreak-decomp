#include "common.h"
#include "game.h"
#include "main.h"
#include "cddir.h"
#include "vlc.h"

void* P32 gVlcTblA;
void* P32 gVlcTblB;
s32 gVlcReady;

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

extern VlcCode D_800528A0[96];
extern VlcCode D_80052A20[128];
extern u16 D_80052C20[]; // default values for the codes / типові значення для кодів
u8* P32 D_8005ADAC;
u8* P32 D_8005ADB0;

// Builds direct decoding tables: a — by 13 bits (length + u16 value from a + 0x2000), b — by 9 bits (b + 0x200); vals —
// code values (NULL — defaults). -1 if there are no tables
// Будує таблиці прямого декодування: a — за 13 бітами (довжина + значення u16 з a + 0x2000), b — за 9 бітами (b +
// 0x200); vals — значення кодів (NULL — типові). -1, якщо таблиць немає
s32 Vlc_BuildTables(u8* a, u8* b, u16* vals) {
    s32 r = -1;
    s32 i;
    u16* tv;

    D_8005ADAC = a;
    D_8005ADB0 = b;
    if (a != NULL && b != NULL) {
        tv = (u16*)(a + 0x2000);
        if (vals == NULL) {
            vals = D_80052C20;
        }
        for (i = 0; i < 96; i++) {
            s32 j;
            s32 n;
            s32 k;
            u16 v;
            u32 base;
            u8 len;

            v = *vals++;
            len = D_800528A0[i].len;
            n = 1 << (13 - len);
            // == D_800528A0[i].code (VlcCode is 4 bytes, code at offset 2)
            // == D_800528A0[i].code (VlcCode — 4 байти, code на зміщенні 2)
            k = i * 2 + 1;
            base = ((u16*)D_800528A0)[k] >> 3;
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
            len = D_80052A20[i].len;
            n = 1 << (9 - len);
            // == D_80052A20[i].code (VlcCode is 4 bytes, code at offset 2)
            // == D_80052A20[i].code (VlcCode — 4 байти, code на зміщенні 2)
            k = i * 2 + 1;
            base = ((u16*)D_80052A20)[k] >> 7;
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
    lenA = D_8005ADAC;
    lenB = D_8005ADB0;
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
} Unk2EE4;

extern Unk2EE4 D_80052EE4[];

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
s32 func_800205C0(s32 x, s32 k) {
    s32 m;
    s32 v;

    m = D_80052EE4[k].unk18;
    v = Fix_MulInl(x, 0xCCC);
    v = Fix_MulInl(v, m);
    v = Vlc_Max(v, 0x300000);
    return Vlc_Min(v, m);
}

s32 func_8002064C(s32 x, s32 k) {
    s32 v = Fix_Mul64(Fix_Mul64(0x666, x), D_80052EE4[k].unk1C);
    s32 m = D_80052EE4[k].unk1C;

    v = m - v;
    if (v <= 0x400000) {
        v = 0x400000;
    }
    if (v < m) {
        m = v;
    }
    return m;
}

s32 func_800206DC(s32 x, s32 k) {
    s32 v = Fix_Mul64(Fix_Mul64(0x8F5, x), D_80052EE4[k].unk20);
    s32 m = D_80052EE4[k].unk20;

    v = m - v;
    if (v <= 0x190000) {
        v = 0x190000;
    }
    if (v < m) {
        m = v;
    }
    return m;
}




extern Obj200 D_800CF660[];

// Action of racer o's link (unk340; kind — p->unk0 >> 5, number — the lower 5 bits): kind 4 — for a gPoolObj254 object
// with a model of type 3..5 and flag 0x200 sets unk22C = 1.0; kind 3 — on object D_800CF660 adds its push to the speed
// along the direction of movement (at least 0x23C36); kind 0 — clears flag 0x2000000 of the other racer
// Дія зв'язку гонщика o (unk340; вид — p->unk0 >> 5, номер — молодші 5 бітів): вид 4 — об'єкту gPoolObj254 з моделлю
// типу 3..5 і прапорцем 0x200 ставить unk22C = 1.0; вид 3 — на об'єкті D_800CF660 додає до швидкості його поштовх
// уздовж напрямку руху (не менше 0x23C36); вид 0 — знімає прапорець 0x2000000 в іншого гонщика
void Vlc_Follow(Racer* o) {
    Unk340* p = o->unk340;
    u32 v;
    Obj200* q;
    Obj254* r;
    Racer* t;
    s32 s;

    if (p == NULL) {
        return;
    }
    v = p->unk0;
    switch ((s32)(v >> 5)) {
        case 4:
            r = &gPoolObj254.items[v & 0x1F];
            if ((u32)(((r->def->unkE & 0xF80) >> 7) - 3) < 3 && (r->unk250 & 0x200)) {
                r->unk22C = 0x10000;
            }
            break;
        case 3:
            if ((o->unk234 & 0x60000) == 0x40000) {
                q = &D_800CF660[v & 0x1F];
                o->unk240 += Fix_Mul64(q->speed, Vec3_DotS(q->dir, o->rot[3]));
                s = o->unk240;
                s = s > 0x23C36 ? s : 0x23C36;
                o->unk240 = s;
                o->speed = s;
                Vec3_ScaleS(s, o->rot[3], o->vel);
            }
            break;
        case 0:
            t = &gRacerTbl[v & 0x1F];
            t->unk230 &= ~0x2000000;
            break;
    }
}

// Resets the physics of racer r: zeroes the speeds and counters, masks flags 0x230–0x238.
// 0x9D087 — g = 9.81 in 16.16, 0x9D — the same for 4.12: 0x2DC..0x2E4 — gravity in r's axes (column y of unk204); 0x258
// = unkC·g / unk10 of the model parameters; 0x29C — minus the roll (Fix_Atan2, ×0x6488 = 2π·4096 converts to radians),
// 0x28C = roll + steering 0x27C; unk344[3] — pitch via Fix_ArcSin (looks like arcsine)
// Скидає фізику гонщика r: обнуляє швидкості й лічильники, маскує прапорці 0x230–0x238.
// 0x9D087 — g = 9.81 у 16.16, 0x9D — те саме для 4.12: 0x2DC..0x2E4 — гравітація в осях r (стовпець y unk204); 0x258 =
// unkC·g / unk10 параметрів моделі; 0x29C — мінус крен (Fix_Atan2, ×0x6488 = 2π·4096 переводить у радіани), 0x28C =
// крен + кермо 0x27C; unk344[3] — тангаж через Fix_ArcSin (схоже на арксинус)
void Racer_ResetPhysics(Racer* r) {
    Unk1C0* s = r->unk22C;

    if (r->unk340 != NULL) {
        Vlc_Follow(r);
    }
    r->unk30C = 0;
    r->unk308 = 0;
    r->unk304 = 0;
    r->unk300 = 0;
    r->unk2FC = 0;
    r->unk2F8 = 0;
    r->unk2F4 = 0;
    r->unk2F0 = 0;
    r->unk2EC = 0;
    r->unk2D8 = 0;
    r->unk2D4 = 0;
    r->unk2D0 = 0;
    r->u260.bike.unk2CC = 0;
    r->u260.bike.unk2C8 = 0;
    r->u260.bike.nitroTimer = 0;
    r->u260.bike.unk2B8 = 0;
    r->u260.bike.unk2BC = 0;
    r->u260.bike.unk2B0 = 0;
    r->u260.bike.unk2A4 = 0;
    r->u260.bike.unk2A8 = 0;
    r->u260.bike.unk2AC = 0;
    r->u260.bike.unk2B4 = 0;
    r->u260.bike.unk290 = 0;
    r->u260.bike.unk294 = 0;
    r->u260.bike.unk2A0 = 0;
    r->u260.bike.unk284 = 0;
    r->u260.bike.unk27C = 0;
    r->unk230 &= 0xF8000000;
    r->unk234 &= 0xC0000000;
    r->u238.flags &= 0xF7B00000;
    r->u260.bike.unk280 = 0;
    r->u260.bike.unk268 = 0;
    r->u260.bike.unk26C = 0;
    r->u260.bike.unk270 = 0;
    r->unk248 = 0;
    r->unk2E8 = 0;
    r->unk1E8 = 0;
    r->u260.bike.unk260 = 0;
    r->u25C.rpm = 0;
    r->rider = NULL;
    r->unk24C = 0;
    r->unk244 = 0;
    r->unk240 = 0;
    r->unk1E4 = 0;
    r->unk258 = FIX_DIV_SIGNED(Fix_Mul64(s->unkC, 0x9D087), s->unk10);
    r->unk250 = s->unkBC;
    r->unk351 = 0;
    r->markNode = NULL;
    r->unk3A4 = 0;
    r->u260.bike.unk2C4 = 0;
    r->unk344[5] = 0;
    r->unk344[4] = 0;
    r->unk344[3] = 0;
    r->unk344[2] = 0;
    r->unk344[1] = 0;
    r->unk344[0] = 0;
    r->unk33A = 0;
    r->unk344[3] = Fix_ArcSin(r->unk204[2][1] << 4);
    r->unk2DC = r->unk204[0][1] * 0x9D;
    r->unk2E0 = r->unk204[1][1] * 0x9D;
    r->unk2E4 = r->unk204[2][1] * 0x9D;
    r->u260.bike.unk29C = -((Fix_Atan2(r->unk2DC, r->unk2E0) * 0x6488) >> 8);
    if (r->unk358 != NULL && r->listNext != 0) {
        r->unk358->unk1E8 = 0;
    }
    r->u260.bike.unk28C = r->u260.bike.unk29C + r->u260.bike.unk27C;
}
