/* The hover relation each recipient gets for the same unit: the game publishes it per viewer (EF_HOSTILE,
 * EF_NEUTRAL or neither) and the client colours the cursor and the rings from those flags alone. 1.29.2 draws a unit
 * the viewer controls (its own, a shared-control ally's) green, a passive ally's and a neutral one's yellow, an
 * enemy's red. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define HOVER_OWNER 1 // player slot owning the hovered unit
#define HOVER_SHARED 2 // player slot the owner shares control with
#define HOVER_ALLY 3 // player slot allied with the owner, no shared control
#define HOVER_ENEMY 4 // player slot at war with the owner

static uint32_t hover_flags(uint32_t viewer, edict_t const *ent) {
    entityState_t state = ent->s;
    globals.CustomizeEntity(viewer, ent, &state);
    return state.flags & (EF_HOSTILE | EF_NEUTRAL | EF_HOVER_HEALTH);
}

static void hover_ally(uint32_t a, uint32_t b, PLAYERALLIANCE type) {
    G_SetPlayerAlliance(&game.clients[a].ps, &game.clients[b].ps, type, true);
    G_SetPlayerAlliance(&game.clients[b].ps, &game.clients[a].ps, type, true);
}

TEST(wc3_hover_relation, each_viewer_gets_its_own_relation_for_one_unit) {
    edict_t *unit, *critter;

    reset_entities();
    setup_test_world();
    FOR_LOOP(i, HOVER_ENEMY + 1) game.clients[i].ps.number = i;
    hover_ally(HOVER_OWNER, HOVER_SHARED, ALLIANCE_PASSIVE);
    hover_ally(HOVER_OWNER, HOVER_SHARED, ALLIANCE_SHARED_CONTROL);
    hover_ally(HOVER_OWNER, HOVER_ALLY, ALLIANCE_PASSIVE);
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = HOVER_OWNER;
    critter = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    critter->svflags |= SVF_MONSTER;
    critter->s.player = PLAYER_NEUTRAL_PASSIVE;

    T_EQ(hover_flags(HOVER_OWNER, unit), EF_HOVER_HEALTH);
    T_EQ(hover_flags(HOVER_SHARED, unit), EF_HOVER_HEALTH);
    T_EQ(hover_flags(HOVER_ALLY, unit), EF_HOVER_HEALTH | EF_NEUTRAL);
    T_EQ(hover_flags(HOVER_ENEMY, unit), EF_HOVER_HEALTH | EF_HOSTILE);
    FOR_LOOP(i, HOVER_ENEMY + 1) T_EQ(hover_flags(i, critter), EF_HOVER_HEALTH | EF_NEUTRAL);
}

#endif
