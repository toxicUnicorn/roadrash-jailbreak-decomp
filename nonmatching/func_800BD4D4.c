// Draft (solo, 2026-10-29): 163 structural of 1217. The shape of the branches and flags (a u32 word with AV_* masks) as
// in the original; the search lim and dist are one variable (both in s7 in the original), temporaries are block-scoped,
// the sign by 0x16C — ApplySign.
// Register allocation remains: in the original best, w, spd, h, res are on the stack, grp in s3, rr in fp, all of s0–s8
// are used.
// Чернетка (соло, 2026-10-29): 163 структурні з 1217. Форма гілок і прапорців (слово u32 з масками AV_*) як в
// оригіналі; lim пошуку і dist — одна змінна (в оригіналі обидві в s7), тимчасові — блокові, знак за 0x16C — ApplySign.
// Лишився розподіл регістрів: в оригіналі best, w, spd, h, res на стеку, grp у s3, rr у fp, використано всі s0–s8.
void Grid_QueryRadius(u16* out, s32* max, s32* pos, s32 r, u32 mask, u16 self);
// b if c (0 or 1), otherwise a — branchless (a is computed twice)
// b, якщо c (0 чи 1), інакше a — без розгалужень (a обчислюється двічі)
#define SEL01(c, a, b) ((a) + (-(c) & ((b) - (a))))

#define AV_FLIP 0x1
#define AV_SAME 0x2
#define AV_EXTRA 0x4
#define AV_NEG 0x8
#define AV_CORD 0x10
#define AV_SKIP 0x20
#define AV_DBL 0x40
s32 Racer_TimeToReach(u16 id, u8* r);
extern s32 gBotAvoidDist[];

typedef struct {
    u16 type;
    u16 id;
} HitMsg;

s32 Bot_AvoidAhead(u8* r) {
    u16 ids[16];
    s32 dir[2];
    s32 mv[3];
    s32 p[4];
    u32 f = 0;
    s32 n;
    s32 k;
    u16 best;
    s32 spd;
    s32 w;
    HitHist* h;
    s32 res;
    u16 grp;
    s32 i;
    s32 dist;
    s32 a;
    s32 b;
    s32 aa;
    s32 ab;
    s32 s;
    s32 off;
    u8* rr;
    u8* o;

    rr = NULL;
    res = 0;
    if (r == NULL) {
        return 0;
    }
    if (*(s32*)(r + 0x1E0) < 0x83) {
        u8* e = r + ((s8)r[0x3B2] - 1) * 8;
        if (*(u16*)(e + 0x3BC) != 3) {
            return 0;
        }
        goto pop;
    }
    dist = Fix_MulInl(*(s32*)(r + 0x1E0) + 0x141DDD, 0x20000);
    n = 16;
    best = 0xE0;
    Grid_QueryRadius(ids, &n, r + 0xB8, dist, 0x49, *(u16*)(r + 0xAC));
    grp = 7;
    if (n != 0) {
        r[0x3A0] &= ~1;
        if (!(*(u32*)(r + 0x184) & 1)) {
            s32 d = Vec3_DotS((s16*)(r + 0x210), (s16*)(*(u8**)(r + 0x154) + 0xE));
            spd = ABS(d);
            if (spd > 0xD1EB) {
                r[0x3A0] |= 1;
            }
        }
    }
    for (i = 0; i < n; i++) {
        s32 d = Racer_TimeToReach(ids[i], r);

        if (d < dist) {
            grp = ids[i] >> 5;
            best = ids[i];
            dist = d;
        }
    }
    h = (HitHist*)&r[(s8)r[0x3B2] * 8 + 0x3BC] - 1;
    if (best == 0xE0) {
        if (h == NULL || h->type != 3) {
            return 0;
        }
        if ((r[0x3A0] & 1) && (h->id >> 5) == 3) {
            u8* q = gTraffic[h->id & 0x1F];
            f |= (*(s16*)(q + 0x140) != 0 && *(s32*)(q + 0x144) - (*(s32*)(q + 0x134) >> 4) < *(s32*)(r + 0x144)) << 5;
        }
        if (!(f & AV_SKIP)) {
            goto pop;
        }
        best = h->id;
        grp = best >> 5;
    } else if (h != NULL && h->id == best && h->type > 4) {
        return 0;
    }
    if (grp == 0) {
        s32 d;

        rr = (u8*)&gRacerTbl[best & 0x1F];
        o = rr + 0xAC;
        d = Vec3_DotS((s16*)(rr + 0x210), (s16*)(r + 0x210));
        if (ABS(d) < 0x4000) {
            goto flat;
        }
        if (d < 0) {
            spd = *(s32*)(r + 0x1E0) + *(s32*)(rr + 0x1E0);
        } else {
            spd = *(s32*)(r + 0x1E0) - *(s32*)(rr + 0x1E0);
        }
    } else {
        if (grp == 3) {
            u8* q = gTraffic[best & 0x1F];
            s32 d;

            o = q + 0xAC;
            d = Vec3_DotS((s16*)(q + 0x1BC), (s16*)(r + 0x210));
            if (ABS(d) > 0x3FFF) {
                if (d < 0) {
                    spd = *(s32*)(r + 0x1E0) + *(s32*)(q + 0x1E0);
                } else {
                    spd = *(s32*)(r + 0x1E0) - *(s32*)(q + 0x1E0);
                }
                if (*(u32*)(r + 0x168) == *(u32*)(q + 0x168) && (*(u32*)(r + 0x168) >> 16) == 0) {
                    f |= AV_SAME;
                    if (q[0x1FE] & 2) {
                        f |= AV_DBL;
                    }
                }
                goto have;
            }
        } else {
            if (grp != 6) {
                return 0;
            }
            o = (u8*)gPoolObj118.items + (best & 0x1F) * 0x118;
            if (*(s32*)(o + 8) == 1) {
                f |= AV_CORD;
            }
        }
    flat:
        spd = *(s32*)(r + 0x1E0);
    }
have:
    if ((r[0x3A0] & 1) && *(s32*)(r + 0x168) == *(s32*)(o + 0xBC)) {
        dist = (*(s32*)(r + 0x144) - *(s32*)(o + 0x98)) * 16;
        dist -= *(s32*)(r + 0x134) + *(s32*)(o + 0x88);
    } else {
        dist = Plane_SignedDist(o + 0xC, r + 0x210, r + 0x1F8) - *(s32*)(r + 0x134);
        if (!(f & AV_SAME)) {
            dist -= Fix_Mul64(0xB4FD, *(s32*)(o + 0x84) + *(s32*)(o + 0x88));
        }
    }
    if (dist < *(s32*)(r + 0x134) || Fix_MulInl(spd, 0x20000) < dist) {
        if (h->type == 3) {
            if (h->id != best) {
                goto pop;
            }
            f |= ((r[0x3A0] & 1) && grp == 3) << 5;
            if (!(f & AV_SKIP)) {
            pop:
                HitHist_Pop(r);
                return 0;
            }
        } else if (!(f & AV_SKIP)) {
            return 0;
        }
    }
    if (grp == 0 && spd < 0x140000) {
        HitHist* hp;
        HitMsg msg;
        s32 ok;

        if (h->type > 4) {
            s32 t;

            if (*(u32*)(rr + 0x168) == *(u32*)(r + 0x168)
                && ((*(u32*)(rr + 0x168) >> 16) == 0 || *(s32*)(rr + 0x150) == *(s32*)(r + 0x150))) {
                t = *(s32*)(rr + 0x158) - *(s32*)(r + 0x158);
                t = ApplySign(*(s32*)(r + 0x16C), t);
            } else {
                t = Plane_SignedDist(rr + 0xB8, r + 0x1B0, r + 0xB8);
            }
            if (*(u8**)(rr + 0x358) != NULL && t < 0) {
                t += *(s32*)(rr + 0x130) + *(s32*)(*(u8**)(rr + 0x358) + 0x130);
            }
            if (ABS(t) > 0x18000) {
                return 0;
            }
            if (dist > 0xA0000) {
                return 0;
            }
        }
        hp = (HitHist*)&rr[(s8)rr[0x3B2] * 8 + 0x3BC] - 1;
        if ((((u8*)*(u8**)(rr + 0x43C))[1] & 0xF) != (((u8*)*(u8**)(r + 0x43C))[1] & 0xF)) {
            msg.type = 7;
        } else if (hp->type == 10 && msg.id != *(u16*)(r + 0xAC)) {
            msg.type = 0xC;
        } else if (hp->id == *(u16*)(r + 0xAC)) {
            msg.type = 7;
        } else if (*(s32*)(r + 0x134) << 2 < dist) {
            msg.type = 5;
        } else {
            msg.type = 7;
        }
        if (msg.type == 7) {
            ok = Racer_CanCatch((Racer*)r, (Racer*)rr, dist);
        } else if (msg.type == 5) {
            ok = Racer_CanAttack(r, rr, dist);
        } else {
            goto send;
        }
        if (ok == 0) {
            return 0;
        }
    send:
        if (h->type == 3) {
            HitHist_Pop(r);
        }
        msg.id = best;
        HitHist_Push((s16*)&msg, 2, (Racer*)r);
        if (msg.type == 7 && (u32)(hp->type - 6) < 2 && Racer_CanAttack(r, rr, dist) != 0) {
            msg.type = 5;
            HitHist_Push((s16*)&msg, 2, (Racer*)r);
        }
        return 0;
    }
    if (h != NULL && h->type == 3) {
        s32 v = h->unk6;
        s32 t;

        h->id = best;
        if (!(v & 0x8000)) {
            t = gGameState->frame * 0x884;
            if (t - (v & 0x3FFF) * 0x10000 > 0x78000) {
                h->unk6 = v | 0x8000 | (((t + 0x8000) >> 16) & 0x3FFF);
            }
        }
    } else {
        HitMsg msg;

        msg.type = 3;
        msg.id = best;
        HitHist_Push((s16*)&msg, 2, (Racer*)r);
        res = 1;
        h = (HitHist*)(r + (s8)r[0x3B2] * 8 + 0x3B4);
    }
    if (f & AV_SAME) {
        s32 t = *(s32*)(o + 0xAC) - *(s32*)(r + 0x158);

        t = ApplySign(*(s32*)(r + 0x16C), t);
        w = *(s32*)(o + 0x84);
        a = t - w;
        b = t + w;
    } else {
        dir[0] = *(s32*)(r + 0x128);
        dir[1] = -*(s32*)(r + 0x12C);
        off = 0;
        if (f & AV_CORD) {
            if (*(s32*)(r + 0xBC) - *(s32*)(r + 0x138) < *(s32*)(o + 0x58)) {
                w = *(s32*)(o + 0x84);
            } else {
                w = *(s32*)(o + 0x54);
            }
        } else {
            w = *(s32*)(o + 0x84);
            if ((*(u16*)o >> 5) == 0 && *(u8**)(rr + 0x358) != NULL) {
                off = *(s32*)(*(u8**)(rr + 0x358) + 0x130) << 1;
            }
        }
        if (Fix_Mul64(*(s32*)(r + 0x128), *(s32*)(o + 0x7C)) + Fix_Mul64(*(s32*)(r + 0x12C), *(s32*)(o + 0x80)) < 0) {
            p[0] = *(s32*)(o + 0x30) + Fix_Mul64(off, *(s32*)(o + 0x7C));
            p[1] = *(s32*)(o + 0x38) - Fix_Mul64(off, *(s32*)(o + 0x80));
            p[2] = *(s32*)(o + 0x30) - Fix_Mul64(w * 2, *(s32*)(o + 0x7C));
            p[3] = *(s32*)(o + 0x38) + Fix_Mul64(w * 2, *(s32*)(o + 0x80));
        } else {
            p[0] = *(s32*)(o + 0x18);
            p[1] = *(s32*)(o + 0x20);
            off += w * 2;
            p[2] = *(s32*)(o + 0x18) + Fix_Mul64(off, *(s32*)(o + 0x7C));
            p[3] = *(s32*)(o + 0x20) - Fix_Mul64(off, *(s32*)(o + 0x80));
        }
        a = Fix_Mul64(dir[0], p[0] - *(s32*)(r + 0xB8)) + Fix_Mul64(dir[1], p[1] - *(s32*)(r + 0xC0));
        b = Fix_Mul64(dir[0], p[2] - *(s32*)(r + 0xB8)) + Fix_Mul64(dir[1], p[3] - *(s32*)(r + 0xC0));
    }
    s = Fix_Mul64(Trig_SinRadInl(*(s32*)(r + 0x28C)), *(s32*)(r + 0x138));
    s = ABS(s);
    if (*(s32*)(r + 0x28C) < -0x477) {
        b += s;
    } else if (*(s32*)(r + 0x28C) > 0x477) {
        a -= s;
    }
    aa = ABS(a);
    ab = ABS(b);
    if (aa < ab) {
        if ((a >= 0) != (b < 0) && *(s32*)(r + 0x130) * 3 < aa) {
            f |= AV_SKIP;
            if (!(f & AV_SAME)) {
                return res;
            }
        }
        f |= AV_FLIP;
    } else if ((a >= 0) != (b < 0) && *(s32*)(r + 0x130) * 3 < ab) {
        f |= AV_SKIP;
        if (!(f & AV_SAME)) {
            return res;
        }
    }
    if (!(h->unk6 & 0x8000)) {
        f = (f & ~AV_FLIP) | ((r[0x3A0] >> 2) & 1);
    }
    if (f & AV_SAME) {
        s32 lim = s + w + *(s32*)(r + 0x130);
        s32 t;
        u8* q;

        if ((*(s32*)(r + 0x28C) < -0x477 && !(f & AV_FLIP)) || (*(s32*)(r + 0x28C) > 0x477 && (f & AV_FLIP))) {
            f |= AV_EXTRA;
            lim += s;
        }
        t = *(s32*)(r + 0x158) - *(s32*)(o + 0xAC);
        if (lim < ABS(t)) {
            f |= AV_SKIP;
        }
        if (*(s32*)(o + 0xAC) < 0) {
            f |= AV_NEG;
        }
        q = (f & AV_NEG) ? r + 0x190 : r + 0x19C;
        k = 0;
        if (*(s16*)(q + 8) > 1) {
            s32 v = *(s32*)(r + 0x1A8);

            t = ABS(*(s32*)(o + 0xAC));
            t = FIX_DIV_SIGNED(t, v);
            v = v * (t >> 16);
            if (f & AV_NEG) {
                k -= v;
            } else {
                k += v;
            }
        }
        if ((*(s32*)(o + 0xAC) >= 0) != (!(f & AV_FLIP) ^ (*(s32*)(r + 0x16C) > 0))) {
            if (f & AV_NEG) {
                k -= *(s32*)(r + 0x1A8);
            } else {
                k += *(s32*)(r + 0x1A8);
            }
        }
        if (f & AV_EXTRA) {
            k += SEL01((*(s32*)(r + 0x28C) >= 0) ^ (*(s32*)(r + 0x16C) > 0), -s, s) * 2;
        }
        k -= *(s16*)(r + 0x36E) * 0x20;
        if (((*(s16*)(*(u8**)(r + 0x154) + 2) * *(s16*)(r + 0x368) * 16) >> 16)
                + ((*(s16*)(*(u8**)(r + 0x154) + 6) * *(s16*)(r + 0x36C) * 16) >> 16)
            < 0) {
            k = -k;
        }
        Racer_StartMove(r, NULL, (s16*)(r + 0x368), &k, 0);
        *(s16*)(r + 0x3B0) = 1;
    } else {
        s32 m;
        s32 v;

        k = Plane_SignedDist(r + 0x370, r + 0x204, r + 0x1F8);
        m = Plane_SignedDist(r + 0x370, r + 0x210, r + 0x1F8);
        if ((k < 1) != (f & AV_FLIP)) {
            s32 t = ABS(k);

            t = FIX_DIV_SIGNED(t, m);
            if (FIX_DIV_SIGNED((f & AV_FLIP) ? ab : aa, dist) < t << 1) {
                f ^= AV_FLIP;
            }
        }
        if (dist < 0x30000) {
            v = Fix_Mul64(dist / 4, *(s32*)(r + 0x130));
        } else {
            v = *(s32*)(r + 0x130) << 1;
        }
        if (!(f & AV_FLIP)) {
            v += ab;
        } else {
            v = -aa - v;
        }
        k = FIX_DIV_SIGNED(Fix_Mul64(v, m), dist);
        mv[0] = Fix_Mul64(m, *(s32*)(r + 0x12C)) + Fix_Mul64(k, dir[0]) + *(s32*)(r + 0xB8);
        mv[2] = Fix_Mul64(m, *(s32*)(r + 0x128)) + Fix_Mul64(k, dir[1]) + *(s32*)(r + 0xC0);
        mv[1] = *(s32*)(r + 0x374);
        Racer_StartMove(r, mv, NULL, NULL, 0);
    }
    r[0x3A0] = (r[0x3A0] & ~4) | ((f & AV_FLIP) << 2);
    {
        s32 lim = gBotAvoidDist[gGameState->difficulty];

        if (f & AV_DBL) {
            lim <<= 1;
        }
        if ((f & AV_SKIP) || dist >= lim || dist <= 0x30000) {
            return res;
        }
        if ((*(u16*)o >> 5) == 3 && *(s32*)(o + 0x8C) < 0x19999 && spd > 0xE0000
            && dist < lim - (3 - gGameState->difficulty) * 0x78000) {
        *(u32*)(r + 0x230) |= 0x800;
        if ((u32)(h->unk4 - 1) >= 300) {
            h->unk4 = 1;
            *(u32*)(r + 0x230) |= 0x1000;
        } else {
            h->unk4 += gGameState->dt;
        }
        return res;
    }
        k = FIX_DIV_SIGNED(dist - 0x30000, lim - 0x30000);
    }
    *(s32*)(r + 0x39C) = Fix_Mul64(*(s32*)(r + 0x39C), k);
    *(s32*)(r + 0x394) = 0;
    *(s32*)(r + 0x398) = 0;
    *(u32*)(r + 0x234) &= ~0x80000;
    return res;
}
#undef SEL01
