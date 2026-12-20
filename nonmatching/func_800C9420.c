// Draft (solo, 2026-10-29): 127 structural of 661 (the first version — 369). Found: the entry kind is a switch (bodies
// in order 0, 1, 3, 4); the side for kind 1 is from the player's lap with mask mk; in kind 3 the k != 0 branch first;
// the description kind 1/3 is the mask `(-(i & 1) & ~1) + 3`. Remaining: the differences are mostly in scheduling and
// s-register numbering.
// Чернетка (соло, 2026-10-29): 127 структурних з 661 (перша версія — 369). Знайдено: вид запису — switch (тіла в
// порядку 0, 1, 3, 4); сторона для виду 1 — від кола гравця з маскою mk; у виді 3 гілка k != 0 перша; вид опису 1/3 —
// маска `(-(i & 1) & ~1) + 3`. Лишилося: розбіжності переважно в плануванні й нумерації s-регістрів.
// Start grid placement entry (12 bytes)
// Запис розстановки на старті (12 байтів)
typedef struct {
    /* 0x0 */ s32 x; // lateral offset from the route axis / бічний зсув від осі маршруту
    /* 0x4 */ s32 pos; // offset along the route from the start point / зсув уздовж маршруту від точки старту
    /* 0x8 */ s32 info; // bits 0–11 — signed angle in degrees, 12–15 — kind, 16–31 — parameter / біти 0–11 — кут у градусах зі знаком, 12–15 — вид, 16–31 — параметр
} StartRec;

extern StartRec* gStartObjs[];
extern s32 gNumStartObjs[];
extern u16 gNumPassengers;
extern u8* gStartVehicle;
extern u8* gFinishCamObj;
void Vec3S_MulMat(s16* v, s16* m, s16* out);
void Obj_DetachPart(u8* r, u8* e, s32 c);
s32 ModelSlot_Alloc(u8* r, s32 flag);
void func_8009432C(Racer* p);
u8* Obj4_Spawn(u8* a, s32 b);


void func_800C9420(s32 k) {
    u8 desc[0x40];
    RoutePos pos;
    RouteAt at;
    SpawnDesc sd;
    s16 mat[3][3];
    s32 cnt[2];
    s32 i;
    s32 n;
    s32 fl;
    s32 off;
    s32 info;
    s32 ang;
    s32 kind;
    s32 id;
    s32* p;
    s32 t;
    s32 want;
    s32 ev;
    s32 side;
    s32 mk;
    u8* o;
    u8* b;
    u8* nd;
    void* l;

    n = 0;
    fl = 1;
    i = 0;
    gStartVehicle = NULL;
    cnt[0] = gNumPassengers;
    cnt[1] = gNumPassengers;
    if (gNumStartObjs[k] > 0) {
        off = 0;
        do {
            info = gStartObjs[k][i].info;
            ang = -((info << 20) >> 8) / 360;
            kind = (info >> 12) & 0xF;
            id = id;
            if (*(s32*)((u8*)gPlayer1Racer + 0x16C) < 0) {
                gStartObjs[k][i].pos = -gStartObjs[k][i].pos;
                gStartObjs[k][i].x = -gStartObjs[k][i].x;
                ang = (ang + 0x800) % 0x1000;
            }
            switch (kind) {
                case 0:
                    t = 2;
                    want = (gPlayer1Racer->unk43C->unk1 & 0xF) == 0;
                    while (n < gNumRacers && t != want) {
                        off += 0x448;
                        n++;
                        t = gRacerTbl[n].unk43C->unk1 & 0xF;
                    }
                    o = (u8*)gRacerTbl + off;
                    if (gFinishCamObj == NULL) {
                        gFinishCamObj = o;
                    }
                    if (k == 0) {
                        *(s32*)(*(u8**)(o + 0x22C) + 0xE0) = 0x141DDD;
                    }
                    *(u32*)(o + 0x168) = gCheckpoints[1].key;
                    *(s32*)(o + 0x170) = (gCheckpoints[1].pos << 16) + gStartObjs[k][i].pos;
                    *(s32*)(o + 0x16C) = *(s32*)((u8*)gPlayer1Racer + 0x16C);
                    *(s32*)(o + 0x124) = ang;
                    *(s16*)(o + 0x140) = 1;
                    *(s32*)(o + 0x158) = gStartObjs[k][i].x;
                    func_8009432C((Racer*)o);
                    if (k != 0) {
                        *(u16*)(o + 0x3C6) = 0xE0;
                        o[0x3B2] = 2;
                        *(u16*)(o + 0x3C4) = 0;
                        *(u32*)(*(u8**)(o + 0x354) + 0x25C) = 4;
                    }
                    break;
                case 1:
                    side = gPlayer1Racer->unk43C->unk1 & 0xF;
                    mk = 0;
                    if (id > 0x10) {
                        mk = -1;
                    }
                    if (side == 0) {
                        side = mk & 1;
                    } else {
                        side = ~mk & side;
                    }
                    p = &cnt[1];
                    if (id > 0x10) {
                        p = &cnt[0];
                    }
                    t = 2;
                    while (*p > 0 && t != side) {
                        (*p)--;
                        t = gRacerTbl[*p].unk43C->unk1 & 0xF;
                    }
                    o = (u8*)&gRacerTbl[*p];
                    b = *(u8**)(o + 0x354);
                    if (*(u8**)(o + 0x358) != NULL) {
                        *(u8*)(*(u8**)(*(u8**)((u8*)gPlayer1Racer + 0x358) + 0x354) + 0x23C) |= 0x60;
                        *(u8*)(*(u8**)((u8*)gPlayer1Racer + 0x354) + 0x23C) |= 0x10;
                    }
                    if (*(s8*)(b + 0x48) == 1) {
                        Obj_DetachPart(o, b, *(u8**)(o + 0x358) != NULL);
                    }
                    *(s8*)(b + 0x48) = 3;
                    pos.key = gCheckpoints[1].key;
                    *(u32*)(b + 0x168) = pos.key;
                    pos.pos = (gCheckpoints[1].pos << 16) + gStartObjs[k][i].pos;
                    *(s32*)(b + 0x170) = pos.pos;
                    pos.dir = *(s32*)((u8*)gPlayer1Racer + 0x16C);
                    *(s32*)(b + 0x16C) = pos.dir;
                    *(s32*)(b + 0x158) = gStartObjs[k][i].x;
                    l = RouteList_ForPos(0, (s32*)&pos);
                    if (l != NULL && RouteAt_Set(l, &pos, &at)) {
                        Mem_Copy32(b + 0x148, &at, 0x20);
                        nd = (u8*)at.node;
                        Vec3_AddScaledS((s32*)(nd + 0x14), (s16*)(nd + 0xE), at.unk14, (s32*)(b + 0xB8));
                        Vec3_AddScaledS((s32*)(b + 0xB8), (s16*)(nd + 2), gStartObjs[k][i].x, (s32*)(b + 0xB8));
                        *(s32*)(b + 0x1FC) = 0;
                        *(s16*)(b + 0x1B6) = *(s16*)(nd + 8);
                        *(s16*)(b + 0x1B8) = *(s16*)(nd + 0xA);
                        *(s16*)(b + 0x1BA) = *(s16*)(nd + 0xC);
                        *(s16*)(b + 0x1B6) = -*(s16*)(b + 0x1B6);
                        *(s16*)(b + 0x1B8) = -*(s16*)(b + 0x1B8);
                        *(s16*)(b + 0x1BA) = -*(s16*)(b + 0x1BA);
                        *(s16*)(b + 0x1BC) = *(s16*)(nd + 0xE);
                        *(s16*)(b + 0x1BE) = *(s16*)(nd + 0x10);
                        *(s16*)(b + 0x1C0) = *(s16*)(nd + 0x12);
                        *(s16*)(b + 0x1B0) = *(s16*)(nd + 2);
                        *(s16*)(b + 0x1B2) = *(s16*)(nd + 4);
                        *(s16*)(b + 0x1B4) = *(s16*)(nd + 6);
                        Mat3_RotAxisS((s16*)(nd + 8), ang, (s16*)mat);
                        Mat3_MulS((s16*)(b + 0x1B0), (s16*)mat, (s16*)(b + 0x1B0));
                        *(s16*)(b + 0x1C2) = *(s16*)(b + 0x1BC);
                        *(s16*)(b + 0x1C4) = *(s16*)(b + 0x1BE);
                        *(s16*)(b + 0x1C6) = *(s16*)(b + 0x1C0);
                        Mat3_CopyS(9, (u16*)(b + 0x1B0), (u16*)(b + 0x204));
                        Obj_UpdateBox((Racer*)b);
                        *(s32*)(b + 0x124) = Fix_Atan2(*(s16*)(b + 0x1BC), *(s16*)(b + 0x1C0));
                        *(s32*)(b + 0x128) = Trig_SinCosInl(*(s32*)(b + 0x124), 1);
                        *(s32*)(b + 0x12C) = Trig_SinCosInl(*(s32*)(b + 0x124), 0);
                        *(s16*)(b + 0x140) = 1;
                        Obj_StepRoute((Unk36614*)b);
                        if (side != (gPlayer1Racer->unk43C->unk1 & 0xF)) {
                            (*(Racer**)(b + 0x254))->unk43C->unk2E = 2;
                            ev = 0x40;
                            (*(Racer**)(b + 0x254))->unk43C->unk2F = 0;
                            ModelSlot_Alloc(b, 0);
                        } else {
                            ev = 0x42;
                            if ((*(u16*)(b + 0xAC) >> 1) & 1) {
                                ev = 0x41;
                                if (!(b[0x23C] & 0x40)) {
                                    (*(Racer**)(b + 0x254))->unk43C->unk2E = 5;
                                    (*(Racer**)(b + 0x254))->unk43C->unk2F = 0;
                                    ModelSlot_Alloc(b, 0);
                                }
                            }
                            ModelVar_Select(b, 0x97);
                            ((Racer*)b)->unk12 = 0x29;
                        }
                        *(u16*)(o + 0x3C6) = 0xE0;
                        *(u16*)(o + 0x3C4) = 0;
                        o[0x3B2] = 2;
                        fl |= 0x800 | (((((u32)GetRCnt(0xF2000002) & 0xFF) * 3 >> 7) + 5) << 16);
                        Racer_PlayAnim(ev, (Racer*)b, fl);
                    }
                    break;
                case 3:
                    sd.seg = gCheckpoints[1].key;
                    sd.pos = (gCheckpoints[1].pos << 16) + gStartObjs[k][i].pos;
                    sd.dir = *(s32*)((u8*)gPlayer1Racer + 0x16C);
                    sd.kind = (-(i & 1) & ~1) + 3; // odd — 1, even — 3 (a mask, as in CLAMP_LOHI) / непарні — 1, парні — 3 (маска, як у CLAMP_LOHI)
                    sd.id = id;
                    b = (u8*)Traffic_Spawn(&sd, gPlayer1Racer);
                    if (b != NULL) {
                        if (k != 0) {
                            *(s32*)(b + 0x1E4) = 0;
                            *(s32*)(b + 0x1E0) = 0;
                            Vec3_AddScaledS((s32*)(*(u8**)(b + 0x154) + 0x14), (s16*)(*(u8**)(b + 0x154) + 0xE),
                                            *(s32*)(b + 0x15C), (s32*)(b + 0xB8));
                            Vec3_AddScaledS((s32*)(b + 0xB8), (s16*)(*(u8**)(b + 0x154) + 2), gStartObjs[k][i].x,
                                            (s32*)(b + 0xB8));
                            Mat3_RotAxisS((s16*)(*(u8**)(b + 0x154) + 8), ang, (s16*)mat);
                            Mat3_MulS((s16*)(b + 0x1B0), (s16*)mat, (s16*)(b + 0x1B0));
                            *(s16*)(b + 0x1C2) = *(s16*)(b + 0x1BC);
                            *(s16*)(b + 0x1C4) = *(s16*)(b + 0x1BE);
                            *(s16*)(b + 0x1C6) = *(s16*)(b + 0x1C0);
                            Obj_UpdateBox((Racer*)b);
                            *(s32*)(b + 0x124) = Fix_Atan2(*(s16*)(b + 0x1BC), *(s16*)(b + 0x1C0));
                            *(s32*)(b + 0x128) = Trig_SinCosInl(*(s32*)(b + 0x124), 1);
                            *(s32*)(b + 0x12C) = Trig_SinCosInl(*(s32*)(b + 0x124), 0);
                        } else {
                            *(s32*)(b + 0x1E4) = 0x26666;
                            *(s32*)(b + 0x1E0) = 0;
                            if (gStartVehicle == NULL) {
                                gStartVehicle = b;
                            }
                        }
                    }
                    break;
                case 4:
                    Mem_Set32(desc, 0, 0x40);
                    *(u32*)(desc + 8) = gCheckpoints[1].key;
                    *(s32*)(desc + 0x24) = (gCheckpoints[1].pos << 16) + gStartObjs[k][i].pos;
                    *(s16*)(desc + 0x3C) = *(s32*)((u8*)gPlayer1Racer + 0x16C);
                    pos.dir = *(s16*)(desc + 0x3C);
                    *(u16*)(desc + 2) = id;
                    *(u16*)(desc + 0x3E) = id;
                    pos.key = *(u32*)(desc + 8);
                    pos.pos = *(s32*)(desc + 0x24);
                    l = RouteList_ForPos(0, (s32*)&pos);
                    if (l != NULL && RouteAt_Set(l, &pos, &at)) {
                        nd = (u8*)at.node;
                        Vec3_AddScaledS((s32*)(nd + 0x14), (s16*)(nd + 0xE), at.unk14, (s32*)(desc + 0x14));
                        Vec3_AddScaledS((s32*)(desc + 0x14), (s16*)(nd + 2), gStartObjs[k][i].x, (s32*)(desc + 0x14));
                        *(s16*)(desc + 0xC) = 3;
                        Mat3_RotAxisS((s16*)(nd + 8), ang, (s16*)mat);
                        Vec3S_MulMat((s16*)(nd + 0xE), (s16*)mat, (s16*)(desc + 0xE));
                        Obj4_Spawn(desc, (s32)gPlayer1Racer);
                    }
                    break;
            }
            i++;
        } while (i < gNumStartObjs[k]);
    }
}
