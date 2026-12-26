/* units/last_seen.h - the buildings a player remembers in the fog, each as the player last saw it (#3249,
 * docs/games/warcraft-3/last-seen-buildings.md). */
#ifndef UNITS_LAST_SEEN_H
#define UNITS_LAST_SEEN_H

#include "server/game.h"
#include "core/component.h"

#define LAST_SEEN_LOOKS 8 // looks kept of one building; players who lose sight of it in one frame share a look

/* What a building was in the frame in which these players lost sight of it. */
typedef struct {
    uint32_t players;    /* bits; 0: this place is free */
    uint32_t remains;    /* they saw what lay there of the dead building; that goes when the remains go */
    uint32_t tinted;     /* whether it had a vertex colour: */
    color32_t tint;
    entityState_t state; /* in its owner's own colour, and neither friend nor foe: both are up to who looks at it */
} lastLook_t;

/* On a building, or on the picture it left behind where these players last saw it. visibility_t.recalled has the
 * players of all the looks. */
typedef struct {
    component_t component;
    lastLook_t looks[LAST_SEEN_LOOKS];
} lastSeen_t;

void G_RememberBuildings(uint32_t viewers); /* before the fog of a frame: who sees each building */
void G_UpdateLastSeen(void);                /* after it: what each player who has a screen remembers */
void G_LeaveLastSeen(edict_t *building);    /* it is gone from where it was seen: a picture of it stays there */
void G_CarryLastSeen(edict_t *building);    /* a script put it elsewhere: what the players remember goes along */
void G_RestoreLastSeen(void);               /* after a load */
/* Whether player is shown ent as it was; false for everything the player sees as it is, or not at all. */
bool G_IsRecalled(uint32_t player, edict_t const *ent);
lastLook_t const *G_LastLook(uint32_t player, edict_t const *ent); /* NULL unless it is recalled */
bool G_ShowsLastLook(uint32_t player, edict_t const *ent); /* and whether the ground there lets the player see it */
bool G_IsLeftPicture(edict_t const *ent);
bool G_KnowsBuilding(uint32_t player, edict_t const *ent); /* the building itself, not only its marker on the minimap */
bool G_RecallEntity(uint32_t player, edict_t const *ent, entityState_t *state); /* game_export.RecallEntity */

#endif
