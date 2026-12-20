// Racer_GrabWeapon (G): 179 differing instructions of 278, 12 blocks — control flow, calls and the frame match. The
// differences are the swap of s4/s5 (fl and code) and scheduling: the original reads *st and places li 0x61 earlier,
// and srl for k later; after the if on unk2E < 8 it reads r->unk43C again, while GCC takes the value from a register
// (if/else instead of a single if only makes it worse).
// Racer_GrabWeapon (G): 179 розбіжних інструкцій із 278, 12 блоків — потік керування, виклики й кадр збігаються.
// Розбіжності — обмін s4/s5 (fl і code) і планування: оригінал читає *st і ставить li 0x61 раніше, а srl для k —
// пізніше; після if за unk2E < 8 він знову читає r->unk43C, а GCC бере значення з регістра (if/else замість одного if
// лише погіршує результат).

// Interaction of racer r with opponent o (at least one is a player or has bit 0x20 in the model's 0x23C): when o's
// model has kind 3, o's profile has bit 0x80 in 0x3C and Model_CanBeGrabbed allows it, compares o's animation time (t) with
// the frame length n. Late (3n < 4t) — bit 0x40 in *st and sound 0x58. In time (n < 2t) — bit 0x80: r takes slot number
// 0x2E from o (bits 0x2C), o gets 9, mutual 0x46/0x47, Stats_Inc for both, sound 0x60/0x61, 0x3C = 0x8E/0x20, animation
// 0x10 of o's model, ModelSlot_Alloc for r's model. If o's model had bit 0x80 — moves counter 0x2F (nibbles 0x30) from
// o to r and takes the model slot (ObjNode_Add). At the end — event code of r's model (Model_OnEvent) and
// AnimSeq_FillTail
// Взаємодія гонщика r із суперником o (хоча б один — гравець або з бітом 0x20 у 0x23C моделі): коли модель o має вид 3,
// профіль o — біт 0x80 у 0x3C і Model_CanBeGrabbed дозволяє, порівнює час анімації o (t) з довжиною кадру n. Пізно (3n < 4t)
// — біт 0x40 у *st і звук 0x58. Вчасно (n < 2t) — біт 0x80: r бере номер слота 0x2E від o (біти 0x2C), o отримує 9,
// взаємні 0x46/0x47, Stats_Inc для обох, звук 0x60/0x61, 0x3C = 0x8E/0x20, анімація 0x10 моделі o, ModelSlot_Alloc для
// моделі r. Якщо модель o мала біт 0x80 — переносить лічильник 0x2F (півбайти 0x30) з o до r і займає слот моделі
// (ObjNode_Add). Наприкінці — подія code моделі r (Model_OnEvent) і AnimSeq_FillTail
s32 Model_CanBeGrabbed(u8* r, u8 k);
void AnimSeq_FillTail(u8* r);

void Racer_GrabWeapon(Racer* r, Racer* o, u32 fl, u32* st) {
    u8* m = (u8*)r->model;
    s32 hit = 0;

    if (r->unkAC < gGameState->numPlayers || o->unkAC < gGameState->numPlayers || (m[0x23C] & 0x20)
        || (o->model->unk23C & 0x20)) {
        hit = 1;
    }
    if (hit && gAnimDefs[o->model->anim][1] == 3 && (o->unk43C->unk3C & 0x80) && Model_CanBeGrabbed(m, o->unk43C->unk2E)) {
        u8* a = *(u8**)((u8*)o->model + 0x21C);
        u8* b = *(u8**)(a + 0x28);
        u8* f = *(u8**)(a + 4) + *(s32*)(a + 0xC) * 12;
        s16 n = *(u16*)((*(u8***)(b + 4))[*f] + 0x10) - 1;
        s32 t = *(s32*)(a + 0x10);

        if (n * 3 < t * 4) {
            *st |= 0x40;
        }
        if (!(*st & 0x40)) {
            if (n < t * 2) {
                u8* om;
                u32 k;
                u16 code;
                s8 i;

                *st |= 0x80;
                r->unk43C->unk2E = o->unk43C->unk2E;
                r->unk43C->unk2C |= 1 << o->unk43C->unk2E;
                o->unk43C->unk2C &= ~(1 << o->unk43C->unk2E);
                o->unk43C->unk2E = 9;
                o->unk43C->unk46 = r->unkAC;
                r->unk43C->unk47 = o->unkAC;
                Stats_Inc(r, 0, 0);
                Stats_Inc(o, 0, 1);
                om = (u8*)o->model;
                k = om[0x23C] >> 7;
                i = (om + om[0x23A])[0x23E];
                code = ((Rec12*)*(u8**)(gAnimGrps + om[0x239] * 12 + 8))[i].anim;
                Sfx_PlayWorld(r->x, r->z, (r->unk43C->unk1 & 0xF) ? 0x61 : 0x60, 0);
                r->unk43C->unk3C = 0x8E;
                o->unk43C->unk3C = 0x20;
                Racer_PlayAnim(0x10, o->model, ((fl & ~0xF) ^ 0x100) | 0x10);
                ModelSlot_Alloc(m, fl & 0x100);
                if (k) {
                    o->model->unk23C &= 0x7F;
                    k = o->unk43C->unk2F;
                    if (r->unk43C->unk2E < 8) {
                        k = (((u32)r->unk43C->unk30 >> (r->unk43C->unk2E * 4)) & 0xF) + o->unk43C->unk2F;
                    }
                    r->unk43C->unk30 &= ~(0xF << (r->unk43C->unk2E * 4));
                    r->unk43C->unk30 |= (k & 0xF) << (r->unk43C->unk2E * 4);
                    r->unk43C->unk2F = k;
                    o->unk43C->unk30 &= ~(0xF << (r->unk43C->unk2E * 4));
                    ObjNode_Add(gWeaponModels + (s8)m[0x23B] * 0xAC, 0, 0x5DC, 6, 0);
                    m[0x23C] |= 0x80;
                }
                o->unk43C->unk2F = 0;
                Model_OnEvent(code, (Racer*)m, (fl & 0xFF00) >> 8, (fl >> 16) & 0xFF);
                AnimSeq_FillTail(m);
            }
        } else {
            Sfx_PlayWorld(r->x, r->z, 0x58, 0);
        }
    }
}
