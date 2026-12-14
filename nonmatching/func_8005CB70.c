// func_8005CB70 (G): a first sketch, 263 structural differences (frame 0x70 versus 0x60). The original has many spills
// (masks, dx/dy, id on the stack, parameter e re-read from sp+0x74) — looks like a shared inline function for the two
// halves (the clip pose p+0x2C with flags e[1] and clip (u8)e[2].c with e[2]); channels are read from p+0x34 (root) and
// p+0x7C (bones, 0x60 each).
// func_8005CB70 (G): перший начерк, 263 структурні розбіжності (кадр 0x70 проти 0x60). В оригіналі багато спілів
// (маски, dx/dy, id на стеку, параметр e перечитується з sp+0x74) — схоже на спільну inline-функцію для двох половин
// (поза кліпу p+0x2C з прапорцями e[1] і кліпу (u8)e[2].c з e[2]); канали читаються від p+0x34 (корінь) і p+0x7C
// (кістки, по 0x60).
void func_8005CB70(u8* p, Ev12* e, PoseOut* out) {
    u32 ma;
    u32 mb;
    u8* o;
    u8* c;
    u8* s;
    u32 kind;
    u32 i;
    u32 j;
    u32 t;
    u8 fl;
    u8 id;
    s16 dx;
    s16 dy;
    s16 v[4];
    AnimChan* ch;
    AnimChan* b;

    ma = 0;
    mb = 0;
    out->unk4 = 10;
    o = *(u8**)p;
    kind = 0;
    dx = 0;
    dy = 0;
    id = e[2].c;
    if (((*(u32*)(o + 0x24) >> 18) & 1) == 1 && *(s32*)(o + 0x34) != 0) {
        dx = 0x47C;
        dy = 10;
        if (*(s32*)(o + 0x4C) < 0x10000) {
            dy = 0x8C;
        }
    } else if ((((ModelDef*)*(u8**)*(u8**)p)->unkE & 0x78) == 8 && (s = *(u8**)(*(u8**)p + 0x34)) != NULL) {
        kind = ((*(ModelDef**)s)->unkE & 0xF80) >> 7;
    }
    ch = (AnimChan*)(p + 0x34);
    v[0] = ch[0].val;
    c = *(u8**)(p + 0x2C);
    fl = e[1].flags;
    v[1] = ch[1].val;
    v[2] = ch[2].val;
    if (kind == 1) {
        v[0] += D_800CC1C4.off[0];
        v[1] += D_800CC1C4.off[1];
        v[2] += D_800CC1C4.off[2];
    }
    out->rootA[0] = (fl & 1) ? dx - v[0] : v[0];
    out->rootA[1] = v[1] + dy;
    out->rootA[2] = v[2];
    for (i = 0; i < c[0xF]; i++) {
        j = i;
        if (fl & 1) {
            j = D_800CC1B0[i];
        }
        ma |= 1 << j;
        t = ((*(ModelDef**)*(u8**)p)->unkE & 0x78) >> 3;
        b = &ch[3 + i * 4];
        v[0] = b[0].val;
        v[1] = b[1].val;
        v[2] = b[2].val;
        v[3] = b[3].val;
        if (t == 1 || t == 4) {
            if (kind == 1 && ((D_800CC1C4.mask >> j) & 1)) {
                Quat_Mul(D_800CC1CE[j], v, v);
            }
            if (!(fl & 1)) {
                out->q[j].a[0] = v[0];
                out->q[j].a[1] = v[1];
                out->q[j].a[2] = v[2];
                out->q[j].a[3] = v[3];
            } else if (j != 0) {
                out->q[j].a[0] = -v[0];
                out->q[j].a[1] = -v[1];
                out->q[j].a[2] = v[2];
                out->q[j].a[3] = v[3];
            } else {
                out->q[0].a[0] = -v[2];
                out->q[0].a[1] = -v[3];
                out->q[0].a[2] = -v[0];
                out->q[0].a[3] = -v[1];
            }
        } else if (t == 5) {
            if (fl & 1) {
                out->q[j].a[0] = -v[0];
                out->q[j].a[1] = -v[1];
                out->q[j].a[2] = v[2];
                out->q[j].a[3] = v[3];
            } else {
                out->q[j].a[0] = v[0];
                out->q[j].a[1] = v[1];
                out->q[j].a[2] = v[2];
                out->q[j].a[3] = v[3];
            }
        } else if (fl & 1) {
            out->q[j].a[0] = v[0];
            out->q[j].a[1] = -v[1];
            out->q[j].a[2] = -v[2];
            out->q[j].a[3] = v[3];
        } else {
            out->q[j].a[0] = v[0];
            out->q[j].a[1] = v[1];
            out->q[j].a[2] = v[2];
            out->q[j].a[3] = v[3];
        }
    }
    c = func_8005C39C(p, id);
    v[0] = ch[0].val;
    fl = e[2].flags;
    v[1] = ch[1].val;
    v[2] = ch[2].val;
    if (kind == 1) {
        v[0] += D_800CC1C4.off[0];
        v[1] += D_800CC1C4.off[1];
        v[2] += D_800CC1C4.off[2];
    }
    if (fl & 1) {
        v[0] = dx - v[0];
    }
    out->rootB[0] = v[0];
    out->rootB[1] = v[1] + dy;
    out->rootB[2] = v[2];
    out->n = 0x14;
    for (i = 0; i < c[0xF]; i++) {
        j = i;
        if (fl & 1) {
            j = D_800CC1B0[i];
        }
        mb |= 1 << j;
        t = ((*(ModelDef**)*(u8**)p)->unkE & 0x78) >> 3;
        b = &ch[3 + i * 4];
        v[0] = b[0].val;
        v[1] = b[1].val;
        v[2] = b[2].val;
        v[3] = b[3].val;
        if (t == 1 || t == 4) {
            if (kind == 1 && ((D_800CC1C4.mask >> j) & 1)) {
                Quat_Mul(D_800CC1CE[j], v, v);
            }
            if (!(fl & 1)) {
                out->q[j].b[0] = v[0];
                out->q[j].b[1] = v[1];
                out->q[j].b[2] = v[2];
                out->q[j].b[3] = v[3];
            } else if (j != 0) {
                out->q[j].b[0] = -v[0];
                out->q[j].b[1] = -v[1];
                out->q[j].b[2] = v[2];
                out->q[j].b[3] = v[3];
            } else {
                out->q[0].b[0] = -v[2];
                out->q[0].b[1] = -v[3];
                out->q[0].b[2] = -v[0];
                out->q[0].b[3] = -v[1];
            }
        } else if (t == 5) {
            if (fl & 1) {
                out->q[j].b[0] = -v[0];
                out->q[j].b[1] = -v[1];
                out->q[j].b[2] = v[2];
                out->q[j].b[3] = v[3];
            } else {
                out->q[j].b[0] = v[0];
                out->q[j].b[1] = v[1];
                out->q[j].b[2] = v[2];
                out->q[j].b[3] = v[3];
            }
        } else if (fl & 1) {
            out->q[j].b[0] = v[0];
            out->q[j].b[1] = -v[1];
            out->q[j].b[2] = -v[2];
            out->q[j].b[3] = v[3];
        } else {
            out->q[j].b[0] = v[0];
            out->q[j].b[1] = v[1];
            out->q[j].b[2] = v[2];
            out->q[j].b[3] = v[3];
        }
    }
    out->mask = ma & mb & *(u32*)(p + 0x6E0);
}
