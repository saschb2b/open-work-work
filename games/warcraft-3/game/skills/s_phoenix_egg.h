#ifndef S_PHOENIX_EGG_H
#define S_PHOENIX_EGG_H

#include "common/shared.h"
#include "core/component.h"

/* The steps of a Phoenix's turn into its egg and back (Aphx, s_phoenix_egg.c), in their order. */
typedef enum {
    PHOENIX_FELL,    /* its life is gone, but it is stunned: it turns when the stun is over */
    PHOENIX_TURNS,   /* it burns up and comes down, still its own type, with no life and not dead */
    PHOENIX_EGG,     /* it lies as the egg type */
    PHOENIX_HATCHES, /* the egg of a type that walks, until that type is back */
    PHOENIX_RISES,   /* a flying type is back and holds its order until its clip is over */
    PHOENIX_LAST     /* a recast replaced it: whatever kills it now does */
} phoenixStage_t;

/* The step a unit is in. A unit without a record is in none, as is every egg whose ability a script took. */
typedef struct {
    component_t component;
    uint32_t ability, level; /* the row the steps read: the ability of its present type while that has one */
    uint32_t form;           /* the type the egg becomes: the one it was, or DataA for an egg a script made */
    uint32_t stage;          /* phoenixStage_t */
    uint32_t at;             /* game milliseconds; when the step is over */
} phoenix_t;

struct edict_s;
bool S_PhoenixTurns(struct edict_s *unit); // unit_die asks first: true when the unit turns into its egg instead of dying
bool S_PhoenixHolds(struct edict_s const *unit); // it is in one of the clips, whose order ends with it
bool G_UnitDied(struct edict_s const *unit); // dead for a script and a player: no life left, and not on its way to an egg
bool S_PhoenixDeadline(struct edict_s *unit, uint64_t *remaining); // the hit clock's (s_hit_clock.c)
void S_PhoenixStep(struct edict_s *unit); // the step whose time has come

#endif
