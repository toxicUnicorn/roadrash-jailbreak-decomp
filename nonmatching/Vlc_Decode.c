// Vlc_Decode (vlc): structure, blocks and instruction order match, 64 of 112 differences are
// only register allocation (in the original q in v1, buf in a3, bits in t0, src in t1).
// Vlc_Decode (vlc): структура, блоки й порядок інструкцій збігаються, 64 з 112 розбіжностей —
// лише розподіл регістрів (в оригіналі q у v1, buf у a3, bits у t0, src у t1).
#define VLC_SKIP(n)                    \
    buf <<= (n);                       \
    bits += (n);                       \
    if (bits & 0x10) {                 \
        bits &= 0xF;                   \
        buf |= *src++ << bits;         \
    } else {                           \
        bits &= 0xF;                   \
    }

s32 Vlc_Decode(u16* src, u16* dst) {
    u32 buf;
    s32 bits;
    u16* start;
    u8* lenA;
    u8* lenB;
    u16* valA;
    u16* valB;
    u8* lp;
    u16* vp;
    u32 c;
    u32 q;
    u32 v;
    s32 n;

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
    VLC_SKIP(10);
    *dst++ = c | q;
ac:
    c = buf >> 19;
    if (c < 0x20) {
        VLC_SKIP(8);
        c = buf >> 23;
        lp = lenB + c;
        vp = valB + c;
    } else {
        lp = lenA + c;
        vp = valA + c;
    }
    v = *vp;
    n = *lp;
    VLC_SKIP(n);
    if (v != 0x7C1F) {
        *dst++ = v;
        if (v != 0xFE00) {
            goto ac;
        }
        c = buf >> 22;
        goto dc;
    }
    *dst++ = buf >> 16;
    buf = (buf << 16) | (*src++ << bits);
    goto ac;
end:
    n = (s32)dst - (s32)start - 4;
    if (n & 0x7F) {
        if ((s32)dst & 2) {
            *dst++ = 0xFE00;
            n += 2;
        }
        while (n & 0x7F) {
            *(u32*)dst = 0xFE00FE00;
            n += 4;
            dst += 2;
        }
    }
    return 0;
}
