#include "common.h"
#include "game.h"
#include "cddir.h"

// Standings table gRaceResults: recording a finisher and assigning places to the racers who did not finish
// Таблиця місць gRaceResults: запис результату гонщика й розподіл місць між тими, хто не фінішував

// Writes racer i, if their place is 1–18, into the results table
// Записує гонщика i, якщо його місце 1–18, у таблицю результатів
void Results_Record(s32 i, s32 x) {
    Racer* e = &gRacerTbl[i];
    RaceResult* d;

    if (e->slot->place >= 1 && e->slot->place <= 18) {
        d = &gRaceResults[e->slot->place];
        d->id = e->id;
        d->slot = e->slot->place;
        d->score = x;
        d->time = e->slot->finishTime;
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
    RaceResult* e;

    for (place = 1; place < 19; place++) {
        e = &gRaceResults[place];
        if (e->id == -1) {
            break;
        }
        t = e->time;
    }
    for (i = place; i < 19; i++) {
        r = Race_FindLastRacer();
        if (r == NULL) {
            break;
        }
        r->slot->place = place;
        d = ((r->spec->topSpeed >> 8) * 58982) >> 16;
        v = (r->trackDist >> 4) * 300 / d;
        if (v < 0) {
            r->slot->finishTime = t;
        } else {
            r->slot->finishTime = t + v;
        }
        place++;
        Results_Record(r->id, 0);
    }
    for (i = 0; i < 18; i++) {
        e = &gRaceResultsFrom1[i];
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
        r->slot->place = e->slot;
        r->slot->finishTime = e->time;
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
        if (r->id >= gGameState->numPlayers && (r->slot->classRank & 0xF) == 2) {
            continue;
        }
        if (r->slot->place >= 0xF8) {
            continue;
        }
        if (Results_HasRacer((RouteObj*)r)) {
            continue;
        }
#ifdef PC_PORT
        if (best == NULL || r->trackDist < bestDist) { // a distance of 0 is a racer on the line / відстань 0 — гонщик на лінії
#else
        if (bestDist == 0 || r->trackDist < bestDist) {
#endif
            bestDist = r->trackDist;
            best = r;
        }
    }
    return best;
}

// Whether o is already among those who finished
// Чи є o вже серед тих, хто фінішував
s32 Results_HasRacer(RouteObj* o) {
    s32 i;

    if (o != NULL) {
        for (i = 0; i < 18; i++) {
            if (gRaceResultsFrom1[i].id == o->id) {
                return 1;
            }
        }
    }
    return 0;
}

