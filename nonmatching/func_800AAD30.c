// Draft (solo, 2026-10-29): 24 structural of 668 (was 31) (the first version per Ghidra — 174). The returned racer is
// the same variable p as the current one in the pair loop (p = NULL after ba/bb); steps — `ns = … * 3 / 4; ns =
// CLAMP_LOHI(ns, 1, 4);`; the dep bound is the mask `(w * 20) & -bike`; MAX in the form `(b) < (a) ? (a) : (b)`
// (nested); the outer loop is while (go), the inner one do/while (go && ++i < cnt); signed division is inline; the dot
// >= -0xCCB branch first; the rel/d choice is if/else; Vec3_ScaleS in each face 0/2 branch; the side and face stores go
// through a pair of pointers sa/fa; negating sv in order 0, 1, 2. Remaining: scheduling, t (0x134) does not take the
// rel register as in the original; the layout of the signed division d/t (FIX_DIV_SIGNED and inline branch orders give
// 25–29).
// Чернетка (соло, 2026-10-29): 24 структурні з 668 (було 31) (перша версія за Ghidra — 174). Повернений гонщик — та
// сама змінна p, що й поточний у циклі пар (p = NULL після ba/bb); кроки — `ns = … * 3 / 4; ns = CLAMP_LOHI(ns, 1,
// 4);`; межа dep — маска `(w * 20) & -bike`; MAX у формі `(b) < (a) ? (a) : (b)` (вкладений); зовнішній цикл — while
// (go), внутрішній — do/while (go && ++i < cnt); знакове ділення — inline; гілка dot >= -0xCCB перша; вибір rel/d —
// if/else; Vec3_ScaleS у кожній гілці face 0/2; запис сторони й грані — через пару вказівників sa/fa; зміна знака sv у
// порядку 0, 1, 2. Лишилося: планування, t (0x134) не бере регістр rel, як в оригіналі; розкладка знакового ділення d/t
// (FIX_DIV_SIGNED і порядки гілок inline дають 25–29).
s32 Box_FindEnteredPoint(u8* pts, s16* v, s32 sg, u8* orgs, u8* dirs, s32 mask, s32* face, s32* dist);
s32 func_800B74F0(u8* r, s16* dir, s32 k, u8* a, u8* b, s32 mask, s32* face, s32* dist);
u8* Coll_BikeBike(u8* r, u8* q, s32 fl, s32 ang, s32 lat, s32 lon, s32* a, s32* b, s32* v);
s32 Racer_ClassifyApproach(u8* r, u8* o, s32* fl, s32* ang, s32* lat, s32* lon);

#define MAX_OF(a, b) ((b) < (a) ? (a) : (b))

// The same as Fix_SDivInl (cddir.h), but the first branch is inverted (b <= 0): this is how the original lays out the
// blocks in the functions below
// Те саме, що Fix_SDivInl (cddir.h), але перша гілка обернена (b <= 0): так у функціях нижче розкладено блоки в
// оригіналі
static inline s32 Fix_SDivInl3(s32 a, s32 b) {
    if (a > 0) {
        if (b <= 0) {
            return -Fix_Div(a, -b);
        }
        return Fix_Div(a, b);
    }
    if (b > 0) {
        return -Fix_Div(-a, b);
    }
    return Fix_Div(-a, -b);
}

u8* Coll_SweepRacers(u8* r, u8* q, s32* a, s32* b, s32* v, s32* c) {
    s32 sv[3];
    s16 nrm[4];
    u8* obj[4];
    s32 face;
    s32 dep;
    s32 fl;
    s32 ang;
    s32 lat;
    s32 lon;
    u32 bside;
    s32 bface;
    s32 da;
    s32 db;
    s32 bdep;
    s32 ra;
    s32 rb;
    s32 step;
    u8* ba;
    u8* bb;
    s32 it;
    s32 ns;
    s32 cnt;
    s32 go;
    s32* sa;
    s32* fa;
    s32 two;
    s32 i;
    u8* p;
    u8* o;
    s32 rel;
    s32 d;
    s32 kind;
    s32 mode;
    s32 bike;
    s32 w;
    s32 x;
    s32 y;
    s32 t;
    s32 dot;
    u32 side;

    *b = 0;
    *a = 0;
    t = *(s32*)(r + 0xBC) - *(s32*)(q + 0xBC);
    go = 1;
    if (ABS(t) > 0x140000) {
        return NULL;
    }
    bside = 8;
    bface = 6;
    bb = NULL;
    ba = NULL;
    p = NULL;
    obj[0] = r;
    obj[1] = q;
    obj[3] = q;
    obj[2] = *(u8**)(r + 0x358);
    two = 0;
    if (*(u8**)(r + 0x358) != NULL) {
        two = *(s32*)(r + 0x440) != 0;
    }
    cnt = 2 << two;
    ra = *(s32*)(r + 0x1E0) - Fix_Mul64(Vec3_DotS((s16*)(r + 0x1C2), (s16*)(q + 0x1C2)), *(s32*)(q + 0x1E0));
    x = MAX_OF(MAX_OF(*(s32*)(r + 0x1E0), *(s32*)(q + 0x1E0)), ra);
    ns = (Fix_Mul64(gCollDt, x) + 0x8000 >> 16) * 3 / 4;
    ns = CLAMP_LOHI(ns, 1, 4);
    step = gCollDt;
    if (ns > 1) {
        step = gCollDt / ns;
        Vec3_ScaleS(Fix_Mul64(*(s32*)(r + 0x1E0), step - gCollDt), (s16*)(r + 0x1C2), v);
        Obj_Translate(r, (u8*)v, 0);
        Vec3_ScaleS(Fix_Mul64(*(s32*)(q + 0x1E0), step - gCollDt), (s16*)(q + 0x1C2), v);
        Obj_Translate(q, (u8*)v, 0);
    }
    da = Fix_Mul64(step, ra);
    it = 0;
    rb = *(s32*)(q + 0x1E0) - Fix_Mul64(Vec3_DotS((s16*)(q + 0x1C2), (s16*)(r + 0x1C2)), *(s32*)(r + 0x1E0));
    db = Fix_Mul64(step, rb);
    while (go) {
        i = 0;
        do {
            p = obj[i];
            o = obj[(i + 3) & 3];
            if (i & 1) {
                d = db;
                rel = rb;
            } else {
                d = da;
                rel = ra;
            }
            kind = *(u16*)(o + 0xAC) >> 5;
            mode = 0;
            if (kind == 3) {
                mode = 0x10;
                if ((*(u16*)(p + 0xAC) >> 5) == 0 && !(*(u32*)(p + 0x238) & 0x600)) {
                    mode = 0x30;
                }
            }
            bike = 0;
            if (kind == 0 || kind == 3) {
                bike = 1;
            }
            w = *(s32*)(o + 0x134);
            if (*(s32*)(o + 0x130) < w) {
                w = *(s32*)(o + 0x130);
            }
            dep = (w * 20) & -bike;
            if (ABS(rel) < dep) {
                x = Fix_Mul64(*(s32*)(p + 0x12C), *(s32*)(o + 0x1D4) - *(s32*)(p + 0x1D4));
                y = Fix_Mul64(*(s32*)(p + 0x128), *(s32*)(o + 0x1DC) - *(s32*)(p + 0x1DC));
                rel = x + y;
                side = Box_FindEnteredPoint(p + 0xC4, p + 0x1C2, rel, o + 0xC4, o + 0x1B0, mode, &face, &dep);
            } else {
                rel = d;
                side = func_800B74F0(p + 0xC4, p + 0x1C2, rel, o + 0xC4, o + 0x1B0, mode, &face, &dep);
            }
            if (side < 8) {
                go = 0;
                Box_FaceNormal(o + 0xC4, o + 0x1B0, face, nrm, NULL);
                dot = Vec3_DotS(nrm, (s16*)(p + 0x1C2));
                if (rel < 0) {
                    dot = -dot;
                }
                t = *(s32*)(p + 0x134);
                if (d <= t) {
                    t = Fix_SDivInl3(d, t);
                }
                if (dot >= -0xCCB) {
                    dep += t;
                    Vec3S_Combine(p + 0x1C2, (u8*)nrm, (u8*)v, -dep, 0x2000);
                } else {
                    dep += 0x2000 + t;
                    Vec3_ScaleS(dep, nrm, v);
                }
                kind = *(u16*)(q + 0xAC) >> 5;
                if ((kind == 0 || kind == 3)
                    && (((side & 2) && face == 3) || (side < 8 && !(side & 2) && face == 1))) {
                    if (Vec3_DotS((s16*)(r + 0x1C2), (s16*)(q + 0x1C2)) > 0) {
                        dep = Plane_SignedDist(p + 0x1D4, o + 0x1B0, o + 0x1D4);
                        if (dep < 0) {
                            face = 0;
                            side = (side & 2) ? 2 : 1;
                            Vec3_ScaleS(-*(s32*)(p + 0x130) - *(s32*)(o + 0x130), (s16*)(o + 0x1B0), v);
                        } else {
                            face = 2;
                            side = (side & 2) ? 3 : 0;
                            Vec3_ScaleS(*(s32*)(o + 0x130) + *(s32*)(p + 0x130), (s16*)(o + 0x1B0), v);
                        }
                        dep = *(s32*)(o + 0x130) + *(s32*)(p + 0x130);
                    }
                }
                if (i + 2 < cnt && ((o == r && face == 2) || (p == r && (side & 1) != ((side & 2) >> 1)))) {
                    bside = side;
                    ba = p;
                    bface = face;
                    sv[0] = v[0];
                    bb = o;
                    sv[1] = v[1];
                    i = 1;
                    sv[2] = v[2];
                    go = 1;
                    bdep = dep;
                } else if (bside < 8) {
                    if (o == bb && bface == face) {
                        if (dep < bdep) {
                            v[0] = sv[0];
                            v[1] = sv[1];
                            v[2] = sv[2];
                        }
                    } else {
                        if (o != bb) {
                            sv[0] = -sv[0];
                            sv[1] = -sv[1];
                            sv[2] = -sv[2];
                        }
                        v[0] += sv[0];
                        v[1] += sv[1];
                        v[2] += sv[2];
                    }
                }
            }
        } while (go && ++i < cnt);
        if (bside < 8) {
            go = 0;
        }
        if (!go) {
            break;
        }
        p = NULL;
        if (it < ns - 1) {
            Vec3_ScaleS(Fix_Mul64(*(s32*)(r + 0x1E0), step), (s16*)(r + 0x1C2), v);
            Obj_Translate(r, (u8*)v, 0);
            Vec3_ScaleS(Fix_Mul64(*(s32*)(q + 0x1E0), step), (s16*)(q + 0x1C2), v);
            Obj_Translate(q, (u8*)v, 0);
            it++;
            if ((*(u16*)(q + 0xAC) >> 5) == 0 && bside == 8) {
                if (Racer_ClassifyApproach(r, q, &fl, &ang, &lat, &lon) > 0xE) {
                    p = Coll_BikeBike(r, q, fl, ang, lat, lon, a, b, v);
                }
                go = 1;
                if (p != NULL) {
                    goto out;
                }
            }
        } else {
            go = 0;
        }
    }
    if (bside < 8 && side == 8) {
        face = bface;
        v[0] = sv[0];
        v[1] = sv[1];
        v[2] = sv[2];
        p = ba;
        side = bside;
    }
    if (side < 8) {
        if (p == q) {
            sa = b;
            fa = a;
        } else {
            sa = a;
            fa = b;
        }
        *sa = side | 0x100;
        *fa = face | 0x200;
    out:
        if (c != NULL) {
            if (it < ns - 1) {
                *c = gCollDt - (it + 1) * step;
            } else {
                *c = 0;
            }
        }
    }
    return p;
}
