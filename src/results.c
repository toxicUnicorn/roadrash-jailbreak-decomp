#include "common.h"
#include "game.h"
#include "cddir.h"

// Standings table gRaceResults: recording a finisher and assigning places to the racers who did not finish
// Таблиця місць gRaceResults: запис результату гонщика й розподіл місць між тими, хто не фінішував

void Results_Record(s32 i, s32 x) {
    Racer* e = &gRacerTbl[i];
    Ent16* d;

    if (e->unk43C->place >= 1 && e->unk43C->place <= 18) {
        d = &gRaceResults[e->unk43C->place];
        d->id = e->unkAC;
        d->slot = e->unk43C->place;
        d->unk8 = x;
        d->unkC = e->unk43C->unk28;
    }
}

// Assigns racers who did not finish to free places by distance, with a time estimate
// from speed, and transfers places and times from the results table to the racers
// Note: one pointer e to the results entry in both loops and the same r for the racer in the first and
// third loops — otherwise loop.c reduces gRaceResults[place] to a pointer, and registers a0/a1 swap.
// Розставляє гонщиків, які не фінішували, на вільні місця за відстанню, з оцінкою часу
// за швидкістю, і переносить місця й час із таблиці результатів у гонщиків
// Примітка: один вказівник e на запис результатів в обох циклах і той самий r для гонщика в першому й
// третьому циклі — інакше loop.c зводить gRaceResults[place] до вказівника, а регістри a0/a1 міняються.
void Results_FillUnfinished(void) {
    s32 place;
    s32 i;
    s32 t = gGameState->frame;
    Racer* r;
    s32 v;
    s32 d;
    Ent16* e;

    for (place = 1; place < 19; place++) {
        e = &gRaceResults[place];
        if (e->id == -1) {
            break;
        }
        t = e->unkC;
    }
    for (i = place; i < 19; i++) {
        r = Race_FindLastRacer();
        if (r == NULL) {
            break;
        }
        r->unk43C->place = place;
        d = ((r->unk22C->unkE0 >> 8) * 58982) >> 16;
        v = (r->unk144 >> 4) * 300 / d;
        if (v < 0) {
            r->unk43C->unk28 = t;
        } else {
            r->unk43C->unk28 = t + v;
        }
        place++;
        Results_Record(r->unkAC, 0);
    }
    for (i = 0; i < 18; i++) {
        e = &D_800D5DA8[i];
        if (e->id == -1) {
            continue;
        }
        r = &gRacerTbl[(u16)e->id];
        // PORT: the address of an array element is never NULL, but the original has this check (without it the match
        // breaks)
        // PORT: адреса елемента масиву не буває NULL, але оригінал цю перевірку має (без неї збіг ламається)
        if (r == NULL) {
            continue;
        }
        r->unk43C->place = e->slot;
        r->unk43C->unk28 = e->unkC;
    }
}

// The racer who has not yet finished with the smallest distance along the track (NULL — none)
// Гонщик, який іще не фінішував, з найменшою відстанню вздовж траси (NULL — немає)
Racer* Race_FindLastRacer(void) {
    RacerList* list = gRacerList;
    Racer* best = NULL;
    s32 i = *list->lastIndex;
    Racer* r = list->first;
    s32 bestDist = 0;

    for (; i >= 0; i--, r = (Racer*)((u8*)r + list->stride)) {
        if (r->unkAC >= gGameState->numPlayers && (r->unk43C->unk1 & 0xF) == 2) {
            continue;
        }
        if (r->unk43C->place >= 0xF8) {
            continue;
        }
        if (Results_HasRacer((Obj1F0*)r)) {
            continue;
        }
#ifdef PC_PORT
        if (best == NULL || r->unk144 < bestDist) { // a distance of 0 is a racer on the line / відстань 0 — гонщик на лінії
#else
        if (bestDist == 0 || r->unk144 < bestDist) {
#endif
            bestDist = r->unk144;
            best = r;
        }
    }
    return best;
}

s32 Results_HasRacer(Obj1F0* o) {
    s32 i;

    if (o != NULL) {
        for (i = 0; i < 18; i++) {
            if (D_800D5DA8[i].id == o->unkAC) {
                return 1;
            }
        }
    }
    return 0;
}

