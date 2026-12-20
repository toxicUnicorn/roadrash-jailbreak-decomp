// Camera_Step (G): 876 structural differences (2026-10-29, a sketch from Ghidra). The call sequence already matches
// (also in lowering to the ground: division via inline SDivInl gives 2 Fix_Div calls, as in the original), the branch
// order is aligned. The rest is registers, the frame (200 instead of 208 bytes: the original has more saved
// temporaries) and tail merging.
// The prototype in main.h is (void*, s32), so r = p. State 0xD in Ghidra has no "dead" PATH_INIT branch (flag 4 was
// just set), but it is in the code, so a shared macro here.
// Camera_Step (G): 876 структурних розбіжностей (2026-10-29, нарис з Ghidra). Послідовність викликів уже збігається (і
// в опусканні на землю: ділення через inline SDivInl дає 2 виклики Fix_Div, як в оригіналі), порядок гілок вирівняно.
// Решта — регістри, кадр (200 замість 208 байтів: в оригіналі більше збережених тимчасових) і злиття хвостів.
// Прототип у main.h — (void*, s32), тому r = p. Стан 0xD у Ghidra без «мертвої» гілки PATH_INIT (прапорець 4 щойно
// ввімкнено), але в коді вона є, тож тут спільний макрос.
extern s32 gRollingStart;
extern u8* gFinishCamObj;
extern s32 gFreeCamObj[];
void Spline_Solve(s32* d, s32* y, s32* m, s32 n);
void Camera_SetView(u8* r, u32 k);
void Camera_FinishEvent(u8* p);

#define R32(o) (*(s32*)(r + (o)))
#define RU32(o) (*(u32*)(r + (o)))
#define RS16(o) (*(s16*)(r + (o)))
#define KEY (((PathRec*)r)->key)
#define NSEG (*(s32*)&gPathKeys)
// Track segment i (0x1A bytes from gPathKeys + 4): +0 bound (u16), +2 number of scripts, +3 scripts of 2 bytes each,
// +4 key kind (2 — a point from gPathKeys.pts), +5/+6 its type and number
// Відрізок траси i (0x1A байтів від gPathKeys + 4): +0 межа (u16), +2 кількість скриптів, +3 скрипти по 2 байти, +4
// вид ключа (2 — точка з gPathKeys.pts), +5/+6 його тип і номер
#define SEG(i) ((u8*)&gPathKeys + 4 + (i) * 0x1A)
#define SEG_DIST(i) (*(u16*)SEG(i))
#define DOT3(d, m) (Fix_MulInl((d)[0], *(s16*)(r + (m)) << 4) + Fix_MulInl((d)[1], *(s16*)(r + (m) + 2) << 4) + Fix_MulInl((d)[2], *(s16*)(r + (m) + 4) << 4))

// Approximate distance in the XZ plane (integer units) from the key point of segment s to object o
// Наближена відстань у площині XZ (цілі одиниці) від точки-ключа відрізка s до об'єкта o
static inline s32 Seg_KeyDist(u8* s, u8* o) {
    s32 t = (s8)s[5];
    s32 k = (s8)s[6];
    s16* p;
    s32 dx;
    s32 dz;
    s32 lo;

    p = gPathKeys.pts[t < 2 ? gPathKeys.base[t] + k * 2 : gPathKeys.base[t] + k];
    dx = (p[0] << 16) - *(s32*)(o + 0xB8);
    dz = (p[2] << 16) - *(s32*)(o + 0xC0);
    dx = ABS(dx >> 16);
    dz = ABS(dz >> 16);
    lo = dz;
    if (dx < dz) {
        lo = dx;
        dx = dz;
    }
    lo += lo >> 1;
    return dx - (dx >> 5) - (dx >> 7) + (lo >> 2) + (lo >> 6);
}

// Key spline step: time r+0x2BC from the start of segment r+0x314, segment r+0x31C of length hold[j];
// r+0x270 (point) and r+0x294 (direction) — Hermite interpolation between keys j and j + 1
// Крок сплайна ключів: час r+0x2BC від початку відрізка r+0x314, відрізок r+0x31C завдовжки hold[j];
// r+0x270 (точка) і r+0x294 (напрям) — ермітова інтерполяція між ключами j і j + 1
#define SPLINE_STEP()                                                                                       \
    {                                                                                                       \
        s32 h_[4];                                                                                          \
                                                                                                            \
        j = R32(0x31C);                                                                                     \
        len = ((PathRec*)r)->hold[j];                                                                       \
        t = R32(0x2BC) - R32(0x314);                                                                        \
        if (len <= R32(0x2BC) - R32(0x314)) {                                                               \
            R32(0x31C) = j + 1;                                                                             \
            if (j + 1 < R32(0x320) - 1) {                                                                   \
                j = R32(0x31C);                                                                             \
                t = R32(0x2BC) - (R32(0x314) + len);                                                        \
                R32(0x314) += len;                                                                          \
                len = ((PathRec*)r)->hold[j];                                                               \
            } else {                                                                                        \
                R32(0x31C) = R32(0x320) - 2;                                                                \
                t = len;                                                                                    \
                if (R32(0x318) < R32(0x2BC)) {                                                              \
                    RU32(0x228) |= 0x20;                                                                    \
                }                                                                                           \
            }                                                                                               \
        }                                                                                                   \
        Spline_Basis(FIX_DIV_SIGNED(t, len), &h_[0], &h_[1], &h_[2], &h_[3]);                                   \
        for (k = 0; k < 3; k++) {                                                                           \
            ((s32*)(r + 0x270))[k] = Fix_Mul64(KEY[0][k][j], h_[0]) + Fix_Mul64(KEY[0][k][j + 1], h_[1]) +   \
                                     Fix_Mul64(len, Fix_Mul64(KEY[1][k][j], h_[2]) + Fix_Mul64(KEY[1][k][j + 1], h_[3])); \
            ((s32*)(r + 0x294))[k] = Fix_Mul64(KEY[0][k + 3][j], h_[0]) + Fix_Mul64(KEY[0][k + 3][j + 1], h_[1]) + \
                                     Fix_Mul64(len, Fix_Mul64(KEY[1][k + 3][j], h_[2]) + Fix_Mul64(KEY[1][k + 3][j + 1], h_[3])); \
        }                                                                                                   \
    }

// The path's first key as the current point and direction r+0x270/r+0x294
// Перший ключ шляху як поточні точка й напрям r+0x270/r+0x294
#define KEY_FIRST()                    \
    {                                  \
        R32(0x270) = KEY[0][0][0];     \
        R32(0x274) = KEY[0][1][0];     \
        R32(0x278) = KEY[0][2][0];     \
        R32(0x294) = KEY[0][3][0];     \
        R32(0x298) = KEY[0][4][0];     \
        R32(0x29C) = KEY[0][5][0];     \
    }

// Targets r+0x27C/r+0x2A0 as the current r+0x270/r+0x294
// Цілі r+0x27C/r+0x2A0 як поточні r+0x270/r+0x294
#define TARGET_NOW()                   \
    {                                  \
        R32(0x270) = R32(0x27C);       \
        R32(0x274) = R32(0x280);       \
        R32(0x278) = R32(0x284);       \
        R32(0x294) = R32(0x2A0);       \
        R32(0x298) = R32(0x2A4);       \
        R32(0x29C) = R32(0x2A8);       \
    }

// Path initialization: without flag 4 the current point and direction become the first key, with flag 4 the first key
// becomes the current point and direction; then solves the key splines (Spline_Solve)
// Ініціалізація шляху: без прапорця 4 поточні точка й напрям стають першим ключем, з прапорцем 4 — навпаки, перший
// ключ стає поточними точкою й напрямом; далі розв'язує сплайни ключів (Spline_Solve)
#define PATH_INIT()                                                                        \
    {                                                                                      \
        if (!(RU32(0x224) & 4)) {                                                          \
            if (!(RU32(0x224) & 0x40)) {                                                   \
                Racer_ToLocal(r, (s32*)(r + 0x23C), (s32*)(r + 0xB8), (s32*)(r + 0x270));  \
                Racer_ToLocal(r, (s32*)(r + 0x23C), (s32*)(r + 0x22C), (s32*)(r + 0x294)); \
                Vec3_ToPolarXZ((s32*)(r + 0x270));                                         \
            }                                                                              \
            f = RU32(0x224) | 0x3018;                                                      \
            KEY[0][0][0] = R32(0x270);                                                     \
            KEY[0][1][0] = R32(0x274);                                                     \
            KEY[0][2][0] = R32(0x278);                                                     \
            KEY[0][3][0] = R32(0x294);                                                     \
            KEY[0][4][0] = R32(0x298);                                                     \
            KEY[0][5][0] = R32(0x29C);                                                     \
        } else {                                                                           \
            KEY_FIRST();                                                                   \
            f = RU32(0x224) & ~0x1018;                                                     \
        }                                                                                  \
        RU32(0x224) = f;                                                                   \
        RU32(0x224) = (RU32(0x224) & ~0x20) | 0x40;                                        \
        if (R32(0x320) > 2) {                                                              \
            for (i = 0; i < 6; i++) {                                                      \
                Spline_Solve(((PathRec*)r)->hold, KEY[0][i], KEY[1][i], R32(0x320) - 1);  \
            }                                                                              \
        }                                                                                  \
        R32(0x31C) = 0;                                                                    \
        R32(0x314) = 0;                                                                    \
        RU32(0x228) &= ~0x20;                                                              \
    }

// Camera of player r over dt: choice of track segment and path script (r+0x304 — path active, r+0x308 — segment), a
// spring behind racer r+0x238 (states 0..3, 7..0xC) or path keys (0xC — angles around object r+0x2F0, 0xD/0xE —
// relative to the racer); position r+0xB8, look-at point r+0x22C; with flag 0x80000 — lowering to the ground
// Камера гравця r за dt: вибір відрізка траси й скрипту шляху (r+0x304 — шлях активний, r+0x308 — відрізок), пружина за
// гонщиком r+0x238 (стани 0..3, 7..0xC) чи ключі шляху (0xC — кути навколо об'єкта r+0x2F0, 0xD/0xE — відносно
// гонщика); позиція r+0xB8, точка погляду r+0x22C; з прапорцем 0x80000 — опускання на землю

void Camera_Step(void* p, s32 dt) {
    u8* r = p;
    u32 upd;
    s32 near;
    s32 found;
    s32 seg;
    s32 st;
    u8* tgt;
    s32 d;
    s32 chg;
    u32 f;
    u8* s;
    u8* c;
    s32 k;
    s32 n;
    s32 i;
    s32 j;
    s32 a;
    s32 t;
    s32 len;
    s32 side;
    s32 h[4];
    s32 v[3];
    s32 w[6];
    s32 o[3];
    s32 e;
    s32 last;
    s32* kp;
    s32 y1;
    s32 t1;
    s32 z1;
    s32 t2;
    s32 res;
    u8* q;
    u8* sg;

    upd = 1;
    if (R32(0x304) != 0) {
        found = 0;
        seg = R32(0x308);
        sg = SEG(seg);
        st = R32(0x21C);
        tgt = *(u8**)(r + 0x238);
        d = *(s16*)(tgt + 0x172);
        near = (u32)(st - 7) < 4;
        if (!near) {
            upd = 0;
            if ((u32)(st - 0xD) < 2) {
                v[0] = *(s32*)(tgt + 0xB8) - R32(0xB8);
                v[1] = *(s32*)(tgt + 0xBC) - R32(0xBC);
                v[2] = *(s32*)(tgt + 0xC0) - R32(0xC0);
                upd = DOT3(v, 0x258) > 0x3C0000;
            } else if (st == 0xC) {
                if (gGameState->raceMode == 0x2C) {
                    if (R32(0x318) < 1 || R32(0x318) < R32(0x2BC)) {
                        if (seg == 5) {
                            chg = (RU32(0x228) >> 4) & 1;
                        } else if (seg < 6) {
                            chg = 0;
                            if (seg == 4) {
                                chg = *(s32*)((u8*)gPlayer1Racer + 0x1E0) == 0;
                            }
                        } else if (seg == 6) {
                            chg = ((*(u32*)((u8*)gPlayer1Racer + 0x230) >> 27) ^ 1) & 1;
                        } else {
                            chg = 0;
                        }
                    } else {
                        chg = 0;
                    }
                } else {
                    chg = 0;
                    if (R32(0x318) != 0) {
                        chg = R32(0x318) < R32(0x2BC);
                    }
                }
                if ((*(s16**)(r + 0x2F4) != NULL && **(s16**)(r + 0x2F4) == 0) || chg) {
                    k = 1;
                    if (gGameState->raceMode == 0x2C) {
                        k = 0;
                        if (R32(0x308) == 4) {
                            q = *(u8**)(*(u8**)((u8*)gPlayer1Racer + 0x358) + 0x354);
                            *(s32**)(r + 0x2F0) = gFreeCamObj;
                            *(s16**)(r + 0x2F4) = NULL;
                            *(u8**)(r + 0x238) = q;
                        } else if (R32(0x308) == 5) {
                            *(Racer**)(r + 0x238) = gPlayer1Racer;
                            *(u8**)(r + 0x2F0) = gFinishCamObj + 0xB8;
                            *(u8**)(r + 0x2F4) = gFinishCamObj + 0x140;
                        } else {
                            k = 1;
                            RU32(0x224) |= 4;
                            RU32(0x228) &= ~2;
                        }
                    }
                    if (k) {
                        Camera_SetView(r, R32(0x220));
                        Camera_ResetMotion(r);
                        RU32(0x228) &= ~0x10;
                    } else {
                        upd = 1;
                        RU32(0x228) |= 2;
                    }
                }
            } else if (RU32(0x228) & 7) {
                if (gGameState->raceMode != 0x2C || gGameState->unk39 < 4) {
                    upd = (RU32(0x228) >> 5) & 1;
                }
            } else {
                if (*(u16*)sg < d) {
                    upd = seg < NSEG - 1;
                } else {
                    upd = 0;
                    if (seg > 0) {
                        upd = d < SEG_DIST(seg - 1);
                    }
                }
                if (!upd) {
                    if ((s8)sg[4] == 2) {
                        found = 1;
                        upd = (Seg_KeyDist(sg, tgt) << 16) <= 0x3BFFFF;
                    }
                }
            }
        }
        if (upd || (RU32(0x228) & 0x10)) {
            f = RU32(0x228);
            if (f & 1) {
                R32(0x304) = 0;
                R32(0x21C) = R32(0x220);
                RU32(0x228) = f & ~1;
                RU32(0x224) |= 0x102;
            } else if (f & 0xC) {
                RU32(0x228) = (f & ~4) | 8;
                R32(0x21C) = 6;
            } else {
                RU32(0x228) = f & ~0x10;
                if (f & 2) {
                    R32(0x308)++;
                    if (gGameState->raceMode & 1) {
                        RU32(0x228) = (RU32(0x228) & ~2) | 1;
                        Sfx_Pause(0);
                        *(u8**)(r + 0x2F0) = *(u8**)(r + 0x238) + 0x1F8;
                        *(u8**)(r + 0x2F4) = *(u8**)(r + 0x238) + 0x140;
                        if (r == (u8*)gPlayers) {
                            *(Racer**)(r + 0x238) = gPlayer1Racer;
                        } else {
                            *(Racer**)(r + 0x238) = gPlayer2Racer;
                        }
                    }
                } else {
                    if (near) {
                        if (!(gGameState->raceMode & 1) || R32(0x21C) != 7) {
                            R32(0x308) = R32(0x21C) - 7;
                            f = RU32(0x228) | 4;
                            if (R32(0x21C) == 7) {
                                f = RU32(0x228) | 1;
                            }
                        } else {
                            R32(0x308) = gRollingStart == 1 ? 6 : 4;
                            f = RU32(0x228) | 2;
                        }
                        RU32(0x228) = f;
                    } else if (SEG_DIST(R32(0x308)) < d) {
                        do {
                            chg = R32(0x308) < NSEG - 1;
                            R32(0x308) += chg;
                        } while (chg && SEG_DIST(R32(0x308)) < d);
                    } else if (R32(0x308) > 0) {
                        while (d < SEG_DIST(R32(0x308) - 1)) {
                            if (--R32(0x308) < 1) {
                                break;
                            }
                        }
                    }
                }
                sg = SEG(R32(0x308));
                if (RU32(0x228) & 7) {
                    R32(0x318) = *(u16*)sg << 16;
                } else {
                    R32(0x318) = 0;
                }
                s = sg + 3;
                k = 0;
                if (sg[2] > 1) {
                    if ((s8)sg[4] == 2) {
                        found = 1;
                        if ((s8)sg[4] == 2 && (Seg_KeyDist(sg, tgt) << 16) < 0x3C0000) {
                            goto load;
                        }
                    }
                    n = sg[2];
                    if (n - found == 1) {
                        k = 1;
                    } else {
                        do {
                            k = found + ((s32)((n - found + 1) * (GetRCnt(0xF2000002) & 0xFF)) >> 8);
                        } while (k == R32(0x310));
                    }
                    i = 0;
                    if (k > 0) {
                        c = sg + 5;
                        do {
                            s = c;
                            if (*s == 7) {
                                i++;
                            }
                            c = s + 2;
                        } while (i < k);
                    }
                }
            load:
                PathRec_LoadScript((PathRec*)r, (s8*)s);
                R32(0x30C) = (s - (sg + 3)) >> 1;
                R32(0x310) = k;
                R32(0x2BC) = 0;
            }
        }
        RU32(0x224) &= ~0x600000;
    }
    t = R32(0x2BC);
    if (t < 0x27100000) {
        t += dt;
    }
    st = R32(0x21C);
    R32(0x2BC) = t;
    if ((u32)st < 4 || (u32)(st - 7) < 6) {
        if (R32(0x304) != 0) {
            if (st == 0xC) {
                // Angles around object r+0x2F0 by path keys
                // Кути навколо об'єкта r+0x2F0 за ключами шляху
                if (RU32(0x224) & 2) {
                    if (!(RU32(0x224) & 4)) {
                        Racer_ToLocal(r, (s32*)(r + 0x23C), (s32*)(r + 0x22C), (s32*)(r + 0x294));
                        if (!(RU32(0x224) & 0x40)) {
                            Racer_ToLocal(r, (s32*)(r + 0x23C), (s32*)(r + 0xB8), (s32*)(r + 0x270));
                            Vec3_ToPolarXZ((s32*)(r + 0x270));
                        }
                        f = RU32(0x224) | 0x3018;
                    } else {
                        KEY_FIRST();
                        f = RU32(0x224) & ~0x1018;
                    }
                    RU32(0x224) = f;
                    RU32(0x224) = (RU32(0x224) & ~0x20) | 0x40;
                    if (R32(0x320) > 2) {
                        for (i = 0; i < R32(0x320) - 1; i++) {
                            w[i] = KEY[0][0][i + 1] - KEY[0][0][i];
                        }
                        Spline_Solve(w, KEY[0][1], KEY[1][1], R32(0x320) - 1);
                        Spline_Solve(w, KEY[0][2], KEY[1][2], R32(0x320) - 1);
                    }
                    RU32(0x228) &= ~0x20;
                }
                func_80087420(r, dt);
                if (*(s32**)(r + 0x2F0) == NULL) {
                    a = 0;
                } else {
                    kp = *(s32**)(r + 0x2F0);
                    w[0] = kp[0] - R32(0x23C);
                    w[1] = kp[1] - R32(0x240);
                    w[2] = kp[2] - R32(0x244);
                    a = Fix_Atan2(DOT3(v, 0x24C), DOT3(v, 0x258));
                    a = (a * 0x6488) >> 8;
                }
                side = (RU32(0x224) >> 3) & 1;
                *(s32*)(r + (-side & 0xC) + 0x270) = a;
                if (RU32(0x224) & 2) {
                    R32(0x2F8) = a;
                }
                kp = KEY[0][0];
                if (R32(0x320) >= 2) {
                    j = R32(0x31C);
                    last = R32(0x320) - 1;
                    if (a < kp[0]) {
                        a += 0x6487E;
                        j = last;
                    } else {
                        e = kp[j];
                        if (j == last) {
                            j = 0;
                            e = kp[0];
                        }
                        if (a < e) {
                            for (j--; j >= 0; j--) {
                                if (kp[j] <= a) {
                                    break;
                                }
                            }
                        } else {
                            for (j++; j < last; j++) {
                                if (a < kp[j]) {
                                    break;
                                }
                            }
                            j--;
                        }
                    }
                    R32(0x31C) = j;
                    e = kp[j];
                    a -= e;
                    if (j < last) {
                        y1 = KEY[0][1][j + 1];
                        t1 = KEY[1][1][j + 1];
                        z1 = KEY[0][2][j + 1];
                        t2 = KEY[1][2][j + 1];
                        len = kp[j + 1] - e;
                    } else {
                        y1 = KEY[0][1][0];
                        t1 = KEY[1][1][0];
                        z1 = KEY[0][2][0];
                        t2 = KEY[1][2][0];
                        len = kp[0] - (e - 0x6487E);
                    }
                    Spline_Basis(FIX_DIV_SIGNED(a, len), &h[0], &h[1], &h[2], &h[3]);
                    *(s32*)(r + (-side & 0xC) + 0x274) = Fix_Mul64(KEY[0][1][j], h[0]) + Fix_Mul64(y1, h[1]) +
                                                         Fix_Mul64(len, Fix_Mul64(KEY[1][1][j], h[2]) + Fix_Mul64(t1, h[3]));
                    *(s32*)(r + (-side & 0xC) + 0x278) = Fix_Mul64(KEY[0][2][j], h[0]) + Fix_Mul64(z1, h[1]) +
                                                         Fix_Mul64(len, Fix_Mul64(KEY[1][2][j], h[2]) + Fix_Mul64(t2, h[3]));
                    if (side) {
                        R32(0x2A4) = 0;
                        R32(0x2A0) = 0;
                        goto dist;
                    }
                    R32(0x294) = KEY[0][3][0];
                    R32(0x298) = KEY[0][4][0];
                    R32(0x29C) = KEY[0][5][0];
                } else {
                    if (side == 0) {
                        goto polar;
                    }
                    R32(0x2A4) = 0;
                    R32(0x2A0) = 0;
                    R32(0x280) = KEY[0][1][0];
                    R32(0x284) = KEY[0][2][0];
                dist:
                    R32(0x2A8) = Vec_ApproxLen(w[0] >> 16, w[1] >> 16, w[2] >> 16) << 16;
                }
                if (side) {
                    Cam_BlendToTarget(r, dt);
                    if (!(RU32(0x224) & 8)) {
                        R32(0x294) = KEY[0][3][0];
                        R32(0x298) = KEY[0][4][0];
                        R32(0x29C) = KEY[0][5][0];
                    }
                }
            } else {
                // Position by path keys
                // Позиція за ключами шляху
                if (RU32(0x224) & 2) {
                    PATH_INIT();
                }
                if (R32(0x320) > 1) {
                    SPLINE_STEP();
                }
                func_80087420(r, dt);
            }
        polar:
            if (R32(0x270) == 0) {
                o[0] = 0;
                o[2] = R32(0x278);
            } else {
                a = ((u32)(R32(0x270) * 0xA3) >> 14) & 0xFFF;
                o[0] = Fix_Mul64(R32(0x278), Trig_SinCosInl(a, 0));
                o[2] = Fix_Mul64(R32(0x278), Trig_SinCosInl(a, 1));
            }
        } else {
            // Spring behind racer tgt
            // Пружина за гонщиком tgt
            tgt = *(u8**)(r + 0x238);
            q = *(u8**)(tgt + 0x354);
            if ((RU32(0x224) & 0x48000) && *(u32*)(q + 0x25C) > 2 && !(*(u32*)(q + 0x228) & 0x80000) &&
                Vec_ApproxLen((*(s32*)(q + 0xB8) - R32(0xB8)) >> 16, (*(s32*)(q + 0xBC) - R32(0xBC)) >> 16,
                              (*(s32*)(q + 0xC0) - R32(0xC0)) >> 16) > 0x3C) {
                if (!(RU32(0x224) & 0x40000)) {
                    k = 1;
                } else {
                    v[0] = *(s32*)(q + 0xB8) - R32(0xB8);
                    v[1] = *(s32*)(q + 0xBC) - R32(0xBC);
                    v[2] = *(s32*)(q + 0xC0) - R32(0xC0);
                    k = DOT3(v, 0x1BC) > 0;
                }
                if (k) {
                    Camera_FinishEvent(r);
                }
            }
            st = R32(0x21C);
            R32(0x2A0) = 0;
            R32(0x27C) = 0;
            side = RU32(0x224) & 1;
            if ((RU32(0x224) & 0x800000) && (*(u32*)(tgt + 0x184) & 1) && *(s32*)(tgt + 0x1E0) >= 0x23C37) {
                n = ((GetRCnt(0xF2000002) & 0xFF) * 0x1010101) >> 24;
                a = *(s32*)(tgt + 0x1E0);
                if (a < 1) {
                    a = -Fix_Div(-a, 0x3C0000);
                } else {
                    a = Fix_Div(a, 0x3C0000);
                }
                e = (&gCamSprings[st].unkC)[side];
                a = ABS(Fix_Mul64(n, Fix_Mul64(a, *(s32*)((u8*)&gCamSprings[R32(0x21C)] + 0x34))));
                R32(0x2A4) = a;
                R32(0x280) = e + a;
            } else {
                Racer_SpringStep(r, dt, (*(u32*)(tgt + 0x234) & 0x800) ? R32(0x2E4) : R32(0x2DC));
                a = (&gCamSprings[st].unkC)[side];
                R32(0x2A4) = 0;
                R32(0x280) = a - R32(0x2DC);
            }
            if (!(RU32(0x224) & 1)) {
                if (*(s32*)(tgt + 0x1E4) < 1) {
                    a = *(s32*)((u8*)&gCamSprings[R32(0x21C)] + 0x28);
                    e = *(s32*)((u8*)&gCamSprings[R32(0x21C)] + 0x24);
                } else {
                    a = *(s32*)((u8*)&gCamSprings[R32(0x21C)] + 0x20);
                    e = *(s32*)((u8*)&gCamSprings[R32(0x21C)] + 0x1C);
                }
                R32(0x2C8) = -Fix_Mul64(R32(0x2D4) - *(s32*)(tgt + 0x1E0), e) - Fix_Mul64(a, R32(0x2E0));
                if (R32(0x2E0) > 0) {
                    R32(0x2C8) -= Fix_Mul64(R32(0x2E0), a << 1);
                }
                R32(0x2D4) += Fix_Mul64(R32(0x2C8), dt);
                a = R32(0x2E0) + Fix_Mul64(R32(0x2D4) - *(s32*)(tgt + 0x1E0), dt);
                a = CLAMP_LOHI(a, -0x640000, 0xCCCC);
                R32(0x2E0) = a;
                a += (&gCamSprings[st].unk4)[side];
            } else {
                a = (&gCamSprings[st].unk4)[side];
            }
            R32(0x284) = a;
            f = RU32(0x224);
            R32(0x2A8) = (&gCamSprings[st].unk14)[side];
            if (f & 2) {
                if (!(f & 4)) {
                    if (RU32(0x228) & 0x80) {
                        a = R32(0x270);
                        f = RU32(0x228) & ~0x300;
                        RU32(0x228) = f;
                        if (ABS(a) < 0x1921F) {
                            f |= a < 1 ? 0x100 : 0x200;
                        } else {
                            f |= a <= R32(0x2F8) ? 0x200 : 0x100;
                        }
                        RU32(0x228) = f;
                        kp = *(s32**)(r + 0x2F0);
                        v[0] = kp[0] - R32(0x23C);
                        v[1] = kp[1] - R32(0x240);
                        v[2] = kp[2] - R32(0x244);
                        R32(0x294) = 0;
                        R32(0x29C) = Vec_ApproxLen(v[0] >> 16, v[1] >> 16, v[2] >> 16) << 16;
                    } else {
                        if (!(f & 0x40)) {
                            Racer_ToLocal(r, (s32*)(r + 0x23C), (s32*)(r + 0xB8), (s32*)(r + 0x270));
                            Racer_ToLocal(r, (s32*)(r + 0x23C), (s32*)(r + 0x22C), (s32*)(r + 0x294));
                            Vec3_ToPolarXZ((s32*)(r + 0x270));
                            RU32(0x224) = (RU32(0x224) & ~0x20) | 0x40;
                        }
                    }
                    f = RU32(0x224) | 0x3018;
                } else {
                    TARGET_NOW();
                    f = (RU32(0x224) & ~0x1058) | 0x20;
                }
                RU32(0x224) = f;
                RU32(0x224) &= ~0x1000000;
            }
            if (!(RU32(0x224) & 8)) {
                TARGET_NOW();
            } else {
                if (RU32(0x224) & 0x40) {
                    R32(0x27C) = 0;
                }
                Cam_BlendToTarget(r, dt);
            }
            if (!(RU32(0x224) & 0x20)) {
                if (R32(0x270) == 0) {
                    o[0] = 0;
                    o[2] = R32(0x278);
                } else {
                    a = ((u32)(R32(0x270) * 0xA3) >> 14) & 0xFFF;
                    o[0] = Fix_Mul64(R32(0x278), Trig_SinCosInl(a, 0));
                    o[2] = Fix_Mul64(R32(0x278), Trig_SinCosInl(a, 1));
                }
                if (!(RU32(0x224) & 8)) {
                    RU32(0x224) = (RU32(0x224) & ~0x40) | 0x20;
                }
            } else {
                o[0] = R32(0x270);
                o[2] = R32(0x278);
            }
            func_80087420(r, dt);
        }
        if ((RU32(0x224) & 0x40004) != 0x40000) {
            if (RU32(0x224) & 0x1000000) {
                o[0] = -o[0];
            }
            Vec3S_Combine(r + 0x258, r + 0x24C, r + 0xB8, o[2], o[0]);
            Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(r + 0x252), R32(0x274), o);
            R32(0xB8) = R32(0x23C) + o[0];
            R32(0xBC) = R32(0x240) + o[1];
            R32(0xC0) = R32(0x244) + o[2];
        }
        if (!(RU32(0x224) & 8) || (!(RU32(0x228) & 0x80) && R32(0x21C) != 0xC)) {
            o[0] = R32(0x294);
            o[2] = R32(0x29C);
        } else if (R32(0x270) == 0) {
            o[0] = 0;
            o[2] = R32(0x29C);
        } else {
            a = ((u32)(R32(0x270) * 0xA3) >> 14) & 0xFFF;
            o[0] = Fix_Mul64(R32(0x29C), Trig_SinCosInl(a, 0));
            o[2] = Fix_Mul64(R32(0x29C), Trig_SinCosInl(a, 1));
        }
        if (RU32(0x224) & 0x1000000) {
            o[0] = -o[0];
        }
        Vec3S_Combine(r + 0x258, r + 0x24C, r + 0x22C, o[2], o[0]);
        if (R32(0x298) != 0) {
            Vec3_AddScaledS((s32*)(r + 0x22C), (s16*)(r + 0x252), R32(0x298), (s32*)(r + 0x22C));
        }
        if (R32(0x21C) == 0xC && !(RU32(0x224) & 8)) {
            kp = *(s32**)(r + 0x2F0);
            R32(0x22C) += kp[0];
            R32(0x230) += kp[1];
            R32(0x234) += kp[2];
            goto end;
        }
    } else {
        if ((u32)(st - 0xD) > 1) {
            goto end;
        }
        // States 0xD/0xE: keys relative to racer tgt
        // Стани 0xD/0xE: ключі відносно гонщика tgt
        tgt = *(u8**)(r + 0x238);
        if (RU32(0x224) & 2) {
            if (st == 0xD) {
                RU32(0x224) |= 4;
                PATH_INIT();
            } else {
                a = ((u32)(KEY[0][0][0] * 0xA3) >> 14) & 0xFFF;
                Vec3S_Combine(tgt + 0x1C2, tgt + 0x32E, r + 0xB8, Fix_Mul64(KEY[0][2][0], Trig_SinCosInl(a, 1)),
                              Fix_Mul64(KEY[0][2][0], Trig_SinCosInl(a, 0)));
                Vec3_AddScaledS((s32*)(r + 0xB8), (s16*)(tgt + 0x20A), KEY[0][1][0], (s32*)(r + 0xB8));
                R32(0xB8) += R32(0x23C);
                R32(0xBC) += R32(0x240);
                R32(0xC0) += R32(0x244);
                for (i = 0; i < 3; i++) {
                    ((s32*)(r + 0x294))[i] = KEY[0][i + 3][0];
                }
            }
            RS16(0x258) = *(s16*)(*(u8**)(tgt + 0x154) + 0xE);
            RS16(0x25A) = *(s16*)(*(u8**)(tgt + 0x154) + 0x10);
            RS16(0x25C) = *(s16*)(*(u8**)(tgt + 0x154) + 0x12);
            if (*(s32*)(tgt + 0x16C) < 0) {
                RS16(0x258) = -RS16(0x258);
                RS16(0x25C) = -RS16(0x25C);
                RS16(0x25A) = -RS16(0x25A);
            }
            RU32(0x224) &= ~0x60;
        }
        func_80087420(r, dt);
        if (R32(0x21C) == 0xD) {
            if (R32(0x320) > 1) {
                SPLINE_STEP();
            }
            R32(0xB8) = KEY[0][0][R32(0x320)] + R32(0x270);
            R32(0xBC) = KEY[0][1][R32(0x320)] + R32(0x274);
            R32(0xC0) = KEY[0][2][R32(0x320)] + R32(0x278);
        }
        Vec3S_Combine(r + 0x258, r + 0x24C, r + 0x22C, R32(0x29C), R32(0x294));
        Vec3_AddScaledS((s32*)(r + 0x22C), (s16*)(r + 0x252), R32(0x298), (s32*)(r + 0x22C));
    }
    R32(0x22C) += R32(0x23C);
    R32(0x230) += R32(0x240);
    R32(0x234) += R32(0x244);
end:
    RU32(0x224) &= ~6;
    if (R32(0x21C) != 6) {
        Cam_UpdateAim(r);
    }
    Obj_StepRouteFork((Unk36614*)r, 1);
    Camera_UpdateShade(r);
    if (RU32(0x224) & 0x80000) {
        // Lowering the camera to the ground (up to 10 attempts)
        // Опускання камери на землю (до 10 спроб)
        a = 0x20000;
        if (!((RU32(0x24) >> 8) & 1)) {
            a = (Rand_Next() & 0x1FFFF) + 0x20000;
        }
        f = 0;
        if ((RU32(0x24) >> 8) & 1) {
            f = RU32(0x184) & 1;
        }
        i = 0;
        if (R32(0x158) < 1) {
            t = R32(0x190);
        } else {
            t = R32(0x19C);
        }
        do {
            if (f) {
                q = *(u8**)(r + 0x154);
                R32(0xB8) = *(s32*)(q + 0x14) + Fix_Mul64(*(s16*)(q + 0xE) << 4, R32(0x15C));
                R32(0x158) = t;
                R32(0xC0) = *(s32*)(q + 0x1C) + Fix_Mul64(*(s16*)(q + 0x12) << 4, R32(0x15C));
                R32(0xB8) += Fix_Mul64(*(s16*)(q + 2) << 4, t);
                R32(0xC0) += Fix_Mul64(*(s16*)(q + 6) << 4, R32(0x158));
            }
            q = *(u8**)(r + 0x154);
            v[0] = R32(0xB8) - *(s32*)(q + 0x14);
            v[1] = -*(s32*)(q + 0x18);
            v[2] = R32(0xC0) - *(s32*)(q + 0x1C);
            k = *(s16*)(q + 0xA) << 4;
            if (k > -0x1999) {
                k = -0x1999;
            }
            n = Fix_MulInl(v[0], *(s16*)(q + 8) << 4) + Fix_MulInl(v[1], *(s16*)(q + 0xA) << 4) +
                Fix_MulInl(v[2], *(s16*)(q + 0xC) << 4);
            R32(0xBC) = SDivInl(n, -k) - a;
            Obj_StepRouteFork((Unk36614*)r, 1);
            Camera_UpdateShade(r);
            if (!(RU32(0x184) & 1)) {
                res = 0;
                if (R32(0x174) == 0) {
                    r[0x216] = 1;
                } else {
                    r[0x216] = r[0x18A];
                }
                R32(0x218) = 0;
            } else {
                res = func_800A7BF8(r, 0, v, (s16*)o, R32(0x218));
                R32(0x218) = res;
            }
            if (res < 0 && R32(0x1E0) == 0) {
                R32(0x1E0) = 0x1C9C4;
                Vec3_ScaleS(0x1C9C4, (s16*)(r + 0x1C2), (s32*)(r + 0x1C8));
            }
            t += t > 0 ? -0x10000 : 0x10000;
            f = 1;
            i++;
        } while (res < 0 && i < 10);
        Cam_UpdateAim(r);
        RU32(0x224) &= ~0x80000;
    }
    RU32(0x224) &= ~0x4000;
}
#undef R32
#undef RU32
#undef RS16
#undef KEY
#undef NSEG
#undef SEG
#undef SEG_DIST
#undef DOT3
#undef SPLINE_STEP
#undef KEY_FIRST
#undef TARGET_NOW
#undef PATH_INIT
