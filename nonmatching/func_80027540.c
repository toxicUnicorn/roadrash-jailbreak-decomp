// TrackObj_AddNitroNode (trackobj, 2026-10-29, from Ghidra): 6 structural, 52 instructions (2026-10-30, ordperm: unk64 before
// unk6D; was 16/57) — the order of stores to the node (original: the loop counter and unk3D right after the bitfields)
// and a separate index and value in the unk68 loop. Found: kind before flags, row gNodeAxes in local m, b is s32,
// bones[n-1].part is a pointer to BoneData
// For a player on screen (at most two at once, bits 30–31 of flags) adds a node of kind 4 with parameters a, b and
// values from the table of the model's last bone
// TrackObj_AddNitroNode (trackobj, 2026-10-29, з Ghidra): 6 структурних, 52 інструкції (2026-10-30, ordperm: unk64 перед unk6D;
// було 16/57) — порядок записів у вузол (оригінал: лічильник циклу й unk3D одразу після бітових полів) і окремі індекс
// і значення в циклі unk68. Знайдено: kind перед flags, рядок gNodeAxes у локальній m, b — s32, bones[n-1].part —
// вказівник на BoneData
// Для гравця на екрані (не більше двох одночасно, біти 30–31 flags) додає вузол виду 4
// з параметрами a, b і значеннями з таблиці останньої кістки моделі
void TrackObj_AddNitroNode(TrackObj* o, s32 a, s32 b) {
    s32 i;
    ObjNode* e;
    s32 j;
    s32 k;
    Unk37D8* p;
    Ent14s* t;
    s8* m;

    if (o->unkAC >= gGameState->numPlayers || o->unk8 > 0 || (s32)(o->flags >> 30) >= 2) {
        return;
    }
    i = TrackObj_FindFree();
    if (i == -1) {
        return;
    }
    o->flags = (o->flags & 0x3FFFFFFF) | (((o->flags >> 30) + 1) << 30);
    e = &gTrackObjNodes[i];
    e->kind = 4;
    e->flags = 0;
    e->unk14 = a;
    e->unk10 = 1;
    e->frame = gGameState->frame;
    e->unk3D = 0;
    e->unk34 = 900;
    e->unk3E = 30;
    e->unk60 = 9;
    e->unk24 = 0;
    e->unk2C = 0;
    e->unk28 = 0;
    e->unk6C = b;
    e->unk64 = gGameState->frame;
    e->unk6D = 4;
    j = 0;
    for (k = 1; k < 5; k++) {
        e->unk68[j] = k;
        j++;
    }
    p = &gNodePoints[o->unkB4].ent[e->unk14];
    m = gNodeAxes[p->unk1];
    t = &((BoneData*)o->bones[o->def->numBones - 1].part)->tbl->ent[p->unk0];
    e->unk4C = t->v[m[2]];
    e->unk4E = t->v[m[3]];
    TrackObj_ListAppend(o, i);
}
