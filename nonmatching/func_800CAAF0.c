extern u16 gAnimExtra[];
extern s32 gAnimSets[];

// State of r+0x229: animation, bits 8–15 and 16–23 for r+0x228
// Стан r+0x229: анімація, біти 8–15 і 16–23 для r+0x228
typedef struct {
    /* 0x0 */ u16 anim;
    /* 0x2 */ u16 b;
    /* 0x4 */ u8 c;
    /* 0x5 */ u8 pad5;
} RopeSt;

extern RopeSt gPassengerAnims[];
void Kind2_ReactToPlayer(u8* r);

// Animation set for event id: for id < 0xE0 — the low 4 bits of the gAnimDefs entry, otherwise the high 4 bits of
// gAnimExtra
// Набір анімацій для події id: для id < 0xE0 — молодші 4 біти запису gAnimDefs, інакше старші 4 біти gAnimExtra
static inline s32 Anim_SetOf(u32 id) {
    return id >= 0xE0 ? gAnimSets[gAnimExtra[id - 0xE0] >> 12] : gAnimSets[*(u32*)gAnimDefs[id] & 0xF];
}

// Animation number in the set for event id (12 bits)
// Номер анімації в наборі для події id (12 бітів)
static inline s32 Anim_NumOf(u32 id) {
    return id >= 0xE0 ? gAnimExtra[id - 0xE0] & 0xFFF : (*(u32*)gAnimDefs[id] >> 4) & 0xFFF;
}

void Kind2_StepState(u8* r) {
    RopeSt* sts = gPassengerAnims;
    RopeCfg* cfg = gPassengerCfgs;
    u32 st;
    u32 ph;
    u16 id;
    s32 arg;
    s32 f29;
    s32 done;
    s32 k;
    s32 t;

    st = r[0x229];
    ph = r[0x22A];
    id = sts[st].anim;
    arg = cfg[r[0x236]].arg;
    if (*(u32*)(r + 0x228) & 1) {
        ModelInst_SetAnimSet(*(ModelInst**)(r + 0x21C), Anim_SetOf(id));
        if (st == 0) {
            if (*(u32*)(r + 0x184) & 1) {
                id = 0xE7;
                r[0x235] |= 1;
            } else {
                r[0x235] &= ~1;
                id = cfg[r[0x236]].anim;
                *(s32*)(r + 0x1E0) = cfg[r[0x236]].speed;
            }
            ModelInst_SetAnimSet(*(ModelInst**)(r + 0x21C), Anim_SetOf(id));
            ModelEv_SetLoop(*(u8**)(r + 0x21C), Anim_NumOf(id), ph & 0xFF, arg, 0);
        } else {
            if (st == 2) {
                id = cfg[r[0x236]].animHit;
                HitSfx_PlayModel(*(s32*)(r + 0xB8), *(s32*)(r + 0xC0), (Unk1B44C*)r, 0);
            } else if (st == 1) {
                id = cfg[r[0x236]].animEnd;
            }
            ModelEv_SetFromTable(*(u8**)(r + 0x21C), Anim_NumOf(id), ph & 0xFF, arg, 0);
            r[0x235] |= 1;
        }
        *(u16*)(r + 0x220) = id;
        *(u32*)(r + 0x228) &= ~1;
        return;
    }
    f29 = (*(u32*)(r + 0x228) >> 29) & 1;
    if (f29) {
        done = 0;
        if (!(*(u32*)(r + 0x228) & 0x40000000)) {
            done = Model_StepAnim(r);
            if (done) {
                r[0x235] &= ~4;
                *(s32*)(r + 0x1E0) = cfg[r[0x236]].speed;
                k = 0;
                id = *(u16*)(r + 0x220);
                if (id == 0x33 || id == 0x2D || id == 0x3D || id == 0x3E || id == 0x44 || id == 0x39 || id == 0x35) {
                    k = 1;
                }
                sts[3].b = 5 - k;
                id = *(u16*)(r + 0x220);
                k = 0;
                if ((u16)(id - 0x3C) < 4 || id == 0x2C) {
                    k = 1;
                }
                sts[3].c = (k << 4) | (sts[3].c & ~0x10);
                *(u32*)(r + 0x228) &= ~0x20000000;
            }
        }
    } else {
        done = ModelEv_IsDone(*(u8**)(r + 0x21C));
    }
    if (done) {
        if (*(u16*)(r + 0x220) == 0x3F) {
            *(s32*)(r + 0x230) = 0;
            *(s16*)(r + 0x1B2) = 0;
            *(s16*)(r + 0x1C2) = -*(s16*)(r + 0x1C2);
            *(s16*)(r + 0x1C4) = -*(s16*)(r + 0x1C4);
            *(s16*)(r + 0x1C6) = -*(s16*)(r + 0x1C6);
            t = r[0x235] & 2;
            ((RopeObj*)r)->back = t == 0;
            *(s16*)(r + 0x1BC) = *(s16*)(r + 0x1C2);
            *(s16*)(r + 0x1BE) = *(s16*)(r + 0x1C4);
            *(s16*)(r + 0x1C0) = *(s16*)(r + 0x1C6);
            *(s16*)(r + 0x1B0) = *(s16*)(r + 0x1C0);
            *(s16*)(r + 0x1B4) = -*(s16*)(r + 0x1BC);
        }
        *(u32*)(r + 0x228) = (sts[st].b << 8) | (*(u32*)(r + 0x228) & 0xFFFF00FF) | 1;
        *(u32*)(r + 0x228) = (sts[st].c << 16) | (*(u32*)(r + 0x228) & 0xFF00FFFF);
    }
    if (!f29 && st - 4 >= 2) {
        Kind2_ReactToPlayer(r);
    }
    if (*(u32*)(r + 0x228) & 1) {
        Kind2_StepState(r);
    }
}
