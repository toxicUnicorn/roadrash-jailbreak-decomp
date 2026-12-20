// Racer_TryAnim (ovl_g, starting animation id for racer r with flags *c): 44/366 (alt declared before ok). Found:
// everything after the ok check is in `if (ok) { … return 1; } return 0;` (otherwise the shared `return 0` ends up in
// the middle), id is reassigned to alt (a separate variable use is worse), the gAnimDefs entries as word pairs {w,
// mask}, if/else if on loop (not switch). Remaining: the register save order in the prologue (ok in s3, me in s0), in
// choosing p/b for Obj_DetachPart the order of `move a1,s0` / `li a2,1`, in appending to mdl.path (0x262) the original
// takes 1 from register t (addu/sllv ..., s2), andi id after lui/addiu of the gAnimDefs base.
// Racer_TryAnim (ovl_g, запуск анімації id для гонщика r з прапорцями *c): 44/366 (alt оголошено перед ok). Знайдено:
// усе після перевірки ok — у `if (ok) { … return 1; } return 0;` (інакше спільний `return 0` іде посередині), id
// перепризначається на alt (окрема змінна use гірша), записи gAnimDefs — як пари слів {w, mask}, if/else if за loop
// (не switch). Лишилось: порядок збереження регістрів у пролозі (ok у s3, me у s0), у виборі p/b для Obj_DetachPart
// порядок `move a1,s0` / `li a2,1`, у дописуванні в mdl.path (0x262) оригінал бере 1 з регістра t (addu/sllv ..., s2),
// andi id після lui/addiu бази gAnimDefs.
typedef struct { u32 w; u32 mask; } AnimDef8;
extern u8* gBikeSndIds;

// Animation word of id: bits 0–3 — set (gAnimSets), 4–15 — event number
// Слово анімації id: біти 0–3 — набір (gAnimSets), 4–15 — номер події
#define ANIM_W(id) (((AnimDef8*)gAnimDefs)[id].w)
// Mask of compatible types (word from gAnimDefs[id][2])
// Маска сумісних типів (слово з gAnimDefs[id][2])
#define ANIM_MASK(id) (((AnimDef8*)gAnimDefs)[id].mask)

s32 Racer_TryAnim(u16 id, Racer* r, s32* c) {
    u16 alt = 0xE0;
    s32 ok = 0;
    u32 k = *c;
    Racer* me = NULL;
    u32 mode = k & 6;
    u32 hi = k >> 8;
    u32 loop = k & 1;
    u32 arg = (k >> 16) & 0xFF;
    u16 cur = r->anim;
    u8* inst = (u8*)r->inst;
    u32 sel = k & 0x18;
    u8* p;
    s32 b;
    s32 t;

    if ((r->unkAC >> 5) == 1) {
        me = r;
    }
    if (r->unk140 == 0) {
        return 0;
    }
    if (id == 0xB || id == 0x4D || id == 0xD || id == 0x4E || id == 4) {
        k &= ~1;
        hi |= 0x40;
    }
    if (gAnimDefs[cur][1] == 2 && mode == 4) {
        mode = 2;
    }
    if (cur == id && (cur == 0xB || cur == 0x4D || cur == 0xD || cur == 0x4E || cur == 4)) {
        return 0;
    }
    if (me == NULL || sel == 0x10 || cur == 0xE0 || (sel == 8 && (ANIM_MASK(cur) & (1 << gAnimDefs[id][1])))) {
        ok = 1;
    } else if (sel == 0
               && ((ANIM_MASK(cur) & (1 << gAnimDefs[id][1]))
                   || (!(k & 0x20) && (alt = Anim_FindPath(me, id)) != 0xE0))) {
        ok = 1;
    }
    if (ok) {
        if (alt != 0xE0) {
            id = alt;
        } else if (me != NULL && !(k & 0x20) && me->u260.mdl.unk260 != 0) {
            me->u260.mdl.unk260 = 0;
        }
        if (cur == 0 && id != 4) {
            return 0;
        }
        *(u32*)(inst + 0x24) = ((k & 0x40) << 7) | (*(u32*)(inst + 0x24) & ~0x80);
        if ((ANIM_W(cur) & 0xF) != (ANIM_W(id) & 0xF)) {
            ModelInst_SetAnimSet((ModelInst*)inst, gAnimSets[ANIM_W(id) & 0xF]);
            if (gAnimDefs[cur][1] == 5 && gAnimDefs[id][1] == 6) {
                if (me->unk23C & 0x20) {
                    p = (u8*)me->rider->unk358;
                    b = 1;
                } else {
                    p = (u8*)me->rider;
                    b = 0;
                }
                Obj_DetachPart(p, (u8*)me, b);
                *((u8*)me + 0x48) = 3;
            }
        }
        r->unk228 &= ~0x10000000;
        if (mode != 0) {
            t = 1;
            if (mode == 2) {
                r->unk228 |= 0x10000000;
                t = 0;
            } else if (ModelEv_CanReplace(inst) == 0) {
                if (alt != 0xE0) {
                    me->u260.mdl.path[me->u260.mdl.unk260++] = id;
                }
                return 0;
            }
            func_8005C140(inst, (ANIM_W(id) >> 4) & 0xFFF, t, hi & 0xFF, loop == 0, (k >> 7) & 1, arg,
                          gBikeSndIds != NULL ? ((s32*)gBikeSndIds)[id] : 0);
        } else {
            if (loop == 1) {
                ModelEv_SetLoop(inst, (ANIM_W(id) >> 4) & 0xFFF, hi & 0xFF, arg,
                              gBikeSndIds != NULL ? ((s32*)gBikeSndIds)[id] : 0);
            } else if (loop == 0) {
                if (k & 0x8000) {
                    ModelEv_Set(inst, (ANIM_W(id) >> 4) & 0xFFF, hi & 0xFF, 6, 0xB, arg,
                                gBikeSndIds != NULL ? ((s32*)gBikeSndIds)[id] : 0);
                } else {
                    ModelEv_SetFromTable(inst, (ANIM_W(id) >> 4) & 0xFFF, hi & 0xFF, arg,
                                  gBikeSndIds != NULL ? ((s32*)gBikeSndIds)[id] : 0);
                }
            }
        }
        *c = k;
        if (alt != 0xE0) {
            *c = k | 0x20;
        }
        return 1;
    }
    return 0;
}

#undef ANIM_W
#undef ANIM_MASK
