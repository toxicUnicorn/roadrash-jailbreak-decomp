// 47 differences: register allocation (original: o — s3, dir — s2, a — s4; here o — s2, a — s3, dir — s4) and a later
// computation of dir; fl = 0 in the original sits in the delay slot of the first bne.
// Attack of r on opponent o: distance d (along the track with equal 0x168/0x150, or Plane_SignedDist), angle a; for a
// model of class 3 — func_800C09B0 (fl 0x20), otherwise with |a| < 0xFFFF and d within reach — Racer_BeginAttack (fl 0x30);
// then Racer_AttackReaches and Racer_LandHit; without an attack a model in state 1 goes to event 0x10
// 47 розбіжностей: розподіл регістрів (оригінал: o — s3, dir — s2, a — s4; тут o — s2, a — s3, dir — s4) і пізніше
// обчислення dir; fl = 0 в оригіналі стоїть у слоті затримки першого bne.
// Атака r на суперника o: відстань d (уздовж траси за однакових 0x168/0x150 чи Plane_SignedDist), кут a; для моделі
// класу 3 — func_800C09B0 (fl 0x20), інакше за |a| < 0xFFFF і d у межах досяжності — Racer_BeginAttack (fl 0x30); далі
// Racer_AttackReaches і Racer_LandHit; без атаки модель у стані 1 переходить у подію 0x10

void Racer_Attack(u8* r, u8* o) {
    u32 fl = 0;
    s32 d;
    s32 a;
    s32 dir;
    u8* m;

    if (*(u32*)(o + 0x168) == *(u32*)(r + 0x168) &&
        (!(*(u32*)(o + 0x168) >> 16) || *(s32*)(o + 0x150) == *(s32*)(r + 0x150))) {
        d = *(s32*)(o + 0x158) - *(s32*)(r + 0x158);
        d = ApplySign(*(s32*)(r + 0x16C), d);
    } else {
        d = Plane_SignedDist(o + 0xB8, r + 0x1B0, r + 0xB8);
    }
    a = Plane_SignedDist(r + 0x1F8, o + 0x210, o + 0x1F8);
    dir = (d > 0) << 8;
    d = ABS(d);
    if (gAnimDefs[*(u16*)(*(u8**)(r + 0x354) + 0x220)][1] == 3) {
        (*(u8**)(r + 0x43C))[0x3C] = 0x47;
        if (func_800C09B0(r)) {
            fl = 0x20;
        }
    } else if (ABS(a) <= 0xFFFE && d < *(s32*)(*(u8**)(r + 0x43C) + 8) + *(s32*)(r + 0x130)) {
        (*(u8**)(r + 0x43C))[0x3C] = 0x47;
        Racer_BeginAttack(r, (s32)o, dir);
        fl = 0x30;
    }
    if (fl != 0) {
        if (Racer_AttackReaches(r, o, d, a, &fl)) {
            Racer_LandHit(r, o, dir, fl);
        }
    } else {
        m = *(u8**)(r + 0x354);
        if (*(u32*)(m + 0x25C) == 1 && gAnimDefs[*(u16*)(m + 0x220)][1] != 3 &&
            (*(u16*)(m + 0x220) != 0x10 || ModelEv_IsDone(*(u8**)(m + 0x21C)))) {
            Racer_PlayAnim(0x10, *(Racer**)(r + 0x354), dir | 2);
        }
    }
}
