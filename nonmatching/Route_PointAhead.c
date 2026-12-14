// Draft of Route_PointAhead (trkload, 603 instructions): control flow, calls and the layout of locals in the stack
// frame match (45 difference blocks, 476 lines). Remaining: the original keeps parameter o in a separate stack slot
// 0xFC (ours in the home slot 0x130) and also spills at2 to the stack, so the frame is 0x138 versus our 0x130, and the
// s-registers are allocated differently (in the original n0 in fp, k0 in s7, pos in s6); in the branch `(d ^ d0) >= 0`
// the original reads unk26 as lbu + sll 24 + sra 11 before the branch.
// FIX_DIV_SIGNED(0, len) inside `if (len > 0)` is needed so that the second len > 0 check remains (the original checks
// it again after len = 0).
// Чернетка Route_PointAhead (trkload, 603 інструкції): потік керування, виклики й розміщення локальних змінних у кадрі
// стека збігаються (45 блоків розбіжностей, 476 рядків). Лишилося: оригінал зберігає параметр o в окремому слоті стека
// 0xFC (у нас — у домашньому слоті 0x130) і виносить на стек ще й at2, тож кадр 0x138 проти нашого 0x130, а s-регістри
// розподілено інакше (в оригіналі n0 у fp, k0 у s7, pos у s6); у гілці `(d ^ d0) >= 0` оригінал читає unk26 як lbu +
// sll 24 + sra 11 ще до розгалуження.
// FIX_DIV_SIGNED(0, len) усередині `if (len > 0)` потрібен, щоб друга перевірка len > 0 лишилася (оригінал перевіряє її
// повторно після len = 0).

// Point on the route at distance dist from position at (offset ofs in the node, direction dir), smoothed by a quadratic
// B-spline through the midpoints of neighbouring nodes (shifted sideways by the node's unk26/unk27). Near the end of
// the route (Route_IsEndInDir) — just a point on the node's axis. Result in out; the final position is copied to res
// (if not NULL). Node at is restored at the end
// Точка на маршруті на відстані dist від положення at (відступ ofs у вузлі, напрям dir), згладжена квадратичним
// B-сплайном за серединами сусідніх вузлів (зсунутими вбік на unk26/unk27 вузла).
// Біля кінця маршруту (Route_IsEndInDir) — просто точка на осі вузла. Результат у out; кінцеве положення копіює в res
// (якщо не NULL). Вузол at наприкінці відновлює
void Route_PointAhead(void* o, s32 dist, s32 ofs, s32 dir, RouteAt* at, s32* out, RouteAt* res) {
    s32 p0[3];
    s32 p1[3];
    s32 p2[3];
    RouteAt tmp;
    RouteAt tmp2;
    RouteNext nx;
    s32 x[4];
    s32 d;
    RouteNode* saved;
    RouteAt* at2;
    s32 d0;
    RouteNode* n0;
    RouteNode* n;
    s32 pos;
    s32 len;
    s32 k0;
    s32 k1;
    s32 k2;
    s32 t;
    s32 flag;
    s32 a;
    s32 b;
    s32 c;
    s32 idx;
    RouteAt* cur;
    s32 (*cb)(RacerSub*, RouteAt*, RouteNext*, s32*, s32);

    saved = at->node;
    if (dir > 0) {
        d = 1;
        pos = saved->len - ofs;
    } else {
        d = -1;
        pos = ofs;
    }
    cur = at;
    while (pos < dist) {
        if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
            cur->node += d;
        } else {
            x[0] = d;
            if (cur == at) {
                cur = &tmp;
                Mem_Copy32(cur, at, sizeof(tmp));
            }
            if (Route_IsEndInDir(cur, d) != 0) {
                Vec3_AddScaledS(cur->node->org, cur->node->r1, d > 0 ? dist - pos : pos - dist, out);
                if (res != NULL) {
                    Mem_Copy32(res, cur, sizeof(tmp));
                }
                return;
            }
            cb = d > 0 ? Route_StepFwd : Route_StepBack;
            Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
        }
        pos += cur->node->len;
    }
    if (res != NULL) {
        Mem_Copy32(res, cur, sizeof(tmp));
    }
    at2 = cur;
    d0 = d;
    n0 = cur->node;
    len = n0->len;
    if (d0 > 0) {
        pos = len - (pos - dist);
        k0 = n0->unk26 << 13;
    } else {
        pos = pos - dist;
        k0 = n0->unk27 << 13;
    }
    d = 1;
    if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
        cur->node += 1;
    } else {
        x[0] = d;
        cur = &tmp2;
        Mem_Copy32(cur, at2, sizeof(tmp2));
        cb = d > 0 ? Route_StepFwd : Route_StepBack;
        Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
    }
    n = cur->node;
    if (d > 0) {
        if (d0 > 0) {
            k1 = n->unk26 << 13;
        } else {
            k1 = n->unk27 << 13;
        }
    } else {
        if (d0 > 0) {
            k1 = n->unk27 << 13;
        } else {
            k1 = n->unk26 << 13;
        }
        len += n->len;
    }
    if (pos < len >> 1) {
        Vec3_AddScaledS(n->org, n->r0, k1, p2);
        Vec3_AddScaledS(n0->org, n0->r0, k0, p1);
        if (pos < 0) {
            flag = 1;
            if (len > 0) {
                t = FIX_DIV_SIGNED(0, len);
                Vec3_Combine(p1, p2, p2, 0x10000 - t, t);
                len = 0;
            }
            pos = 0x8000 + FIX_DIV_SIGNED(pos, len);
            cur = at2;
            cur->node = n0;
            d = -1;
            if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
                cur->node -= 1;
            } else {
                x[0] = d;
                cur = &tmp2;
                Mem_Copy32(cur, at2, sizeof(tmp2));
                cb = d > 0 ? Route_StepFwd : Route_StepBack;
                Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
            }
            if (d < 0) {
                n = cur->node;
                if (d0 > 0) {
                    k2 = n->unk26 << 13;
                } else {
                    k2 = n->unk27 << 13;
                }
            } else {
                if (cur->seg->count >= 2) {
                    cur->node += 1;
                } else {
                    cb = d > 0 ? Route_StepFwd : Route_StepBack;
                    cb(RACER_SUB(o), cur, &nx, x, 3);
                }
                n = cur->node;
                if ((d ^ d0) >= 0) {
                    k2 = n->unk27 << 13;
                } else {
                    k2 = n->unk26 << 13;
                }
            }
            Vec3_AddScaledS(n->org, n->r0, k2, p0);
        } else {
            flag = 0;
            pos = FIX_DIV_SIGNED(pos, len);
            Vec3_Combine(p1, p2, out, 0x10000 - pos, pos);
        }
    } else {
        Vec3_AddScaledS(n0->org, n0->r0, k0, p0);
        Vec3_AddScaledS(n->org, n->r0, k1, p1);
        pos = len - pos;
        if (pos < 0) {
            flag = 1;
            if (len > 0) {
                t = FIX_DIV_SIGNED(0, len);
                Vec3_Combine(p1, p0, p0, 0x10000 - t, t);
                len = 0;
            }
            pos = 0x8000 - FIX_DIV_SIGNED(pos, len);
            at2 = cur;
            c = d;
            if (cur->node->idx != 0 && cur->node->idx != cur->seg->count - 1) {
                cur->node += c;
            } else {
                x[0] = d;
                cur = &tmp2;
                Mem_Copy32(cur, at2, sizeof(tmp2));
                cb = d > 0 ? Route_StepFwd : Route_StepBack;
                Route_ChooseBranch(RACER_SUB(o), &nx, x, cb(RACER_SUB(o), cur, &nx, x, 3), cur, &d);
            }
            idx = 0;
            if (c < 0) {
                idx = d > 0;
            }
            n = cur->node + idx;
            Vec3_AddScaledS(n->org, n->r0, n->unk26 << 13, p2);
        } else {
            flag = 0;
            pos = FIX_DIV_SIGNED(pos, len);
            Vec3_Combine(p1, p0, out, 0x10000 - pos, pos);
        }
    }
    if (flag) {
        c = Fix_Mul64(pos, pos);
        b = c >> 1;
        a = b + (0x8000 - pos);
        c = pos + 0x8000 - c;
        out[0] = Fix_Mul64(a, p0[0]) + Fix_Mul64(c, p1[0]) + Fix_Mul64(b, p2[0]);
        out[1] = Fix_Mul64(a, p0[1]) + Fix_Mul64(c, p1[1]) + Fix_Mul64(b, p2[1]);
        out[2] = Fix_Mul64(a, p0[2]) + Fix_Mul64(c, p1[2]) + Fix_Mul64(b, p2[2]);
    }
    at->node = saved;
}
