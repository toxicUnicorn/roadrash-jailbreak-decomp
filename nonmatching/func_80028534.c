void Quad_RotatedVerts(s16* out, s16* c, s32 ang, s32 size);
// Model_DrawMidSprite (trackobj): 35 instructions — the original computes |dy| with a branch (bgez + move in the slot)
// and places the reads of a->x, b->x before the branch; with ABS (xor) the rest matches, the gGeomScreen load position
// remains
// A branching ABS (`(x) < 0 ? -(x) : (x)`, GCC folds it into ABS_EXPR) gives move+negu, but the dx differences are
// computed before the first branch, and in the original after it; the differences increase
// A sprite (texture 5, colour 0x60) midway between two model vertices on screen; size — twice the larger of the
// coordinate differences, with perspective by depth
// Model_DrawMidSprite (trackobj): 35 інструкцій — оригінал рахує |dy| із розгалуженням (bgez + move у слоті), а читання
// a->x, b->x ставить ще до розгалуження; з ABS (xor) решта збігається, лишається місце завантаження gGeomScreen
// Розгалужене ABS (`(x) < 0 ? -(x) : (x)`, GCC згортає в ABS_EXPR) дає move+negu, але різниці dx обчислюються до
// першого розгалуження, а в оригіналі — після нього; розбіжностей стає більше
// Спрайт (текстура 5, колір 0x60) посередині між двома вершинами моделі на екрані; розмір — подвоєна більша з різниць
// координат, з перспективою за глибиною
void Model_DrawMidSprite(TrackObj* o) {
    Unk37D8Row* r = &gNodePoints[o->unkB4];
    Ent14s* s = &((BoneData*)o->bones[o->def->numBones - 1].part)->tbl->ent[r->hdr.unk0];
    s8* q = gNodeAxes[r->hdr.unk1];
    s32 lim = gGeomScreen;
    s32 z = *(s32*)(gVertCam + s->v[0] * 16 + 8);
    Point16* pts = gVertSxy;
    Point16* a;
    Point16* b;
    SVec16 v[4];
    s16 c[3];
    TexRect* t;
    s32 d;
    s32 dx;
    s32 dy;
    s32 size;

    z >>= o->def->unkE >> 12;
    if (z > 0) {
        a = &pts[s->v[q[2]]];
        b = &pts[s->v[q[3]]];
        c[0] = (a->x + b->x) / 2;
        c[1] = (a->y + b->y) / 2;
        dy = a->y - b->y;
        dx = a->x - b->x;
        size = (ABS(dy) < ABS(dx) ? ABS(dx) : ABS(dy)) << 1;
        if (lim >> 2 < z) {
            size = (size << 12) / z;
            size = Fix12_MulInl(size, lim << 12) >> 12;
        }
        c[2] = 0;
        Quad_RotatedVerts((s16*)v, c, ((c[0] + c[1]) << 19) >> 16, size);
        t = &gTexRects[5];
        Prim_AddFT4(v[0].x, v[0].y, v[1].x, v[1].y, v[3].x, v[3].y, v[2].x, v[2].y,
                    t->u, t->v, t->u + t->w - 1, t->v, t->u + t->w - 1, t->v + t->h - 1, t->u, t->v + t->h - 1,
                    t->tpage, t->clut[0], 1, 0x60, 3, z);
    }
}
