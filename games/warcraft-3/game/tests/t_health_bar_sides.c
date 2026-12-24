/* Whose unit a bar is over, for a player who colours the bars by side (Options, Interface, Health Bars; #2967):
 * the game's flags for that player and the renderer's rule (health_bar_colors.h) together name own, ally, neutral or
 * enemy, and a treaty made or broken during the game shows in the next snapshot. */
#ifdef BZ_TESTS
#include "t_utils.h"
#include "games/warcraft-3/common/health_bar_colors.h"

#define HBS_VIEWER 0 // the player who looks
#define HBS_OTHER 1 // the player whose treaty with the viewer changes

static wc3BarSide_t hbs_side(edict_t const *ent) {
    entityState_t state = ent->s;
    globals.CustomizeEntity(HBS_VIEWER, ent, &state);
    T_ASSERT(state.flags & EF_HOVER_HEALTH);
    return WC3_HealthBarSide(state.flags, state.player, HBS_VIEWER);
}

static void hbs_treaty(PLAYERALLIANCE type, bool made) {
    G_SetPlayerAlliance(&game.clients[HBS_VIEWER].ps, &game.clients[HBS_OTHER].ps, type, made);
    G_SetPlayerAlliance(&game.clients[HBS_OTHER].ps, &game.clients[HBS_VIEWER].ps, type, made);
}

static edict_t *hbs_unit(uint32_t owner) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = owner;
    return unit;
}

TEST(wc3_health_bar_sides, a_treaty_changes_the_side_in_the_next_snapshot) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, HBS_OTHER + 1) game.clients[i].ps.number = i;
    edict_t const *own = hbs_unit(HBS_VIEWER), *other = hbs_unit(HBS_OTHER);
    T_EQ(hbs_side(own), WC3_BAR_OWN);
    T_EQ(hbs_side(other), WC3_BAR_ENEMY);
    hbs_treaty(ALLIANCE_PASSIVE, true);
    T_EQ(hbs_side(other), WC3_BAR_ALLY);
    hbs_treaty(ALLIANCE_SHARED_CONTROL, true);
    T_EQ(hbs_side(other), WC3_BAR_ALLY);
    hbs_treaty(ALLIANCE_SHARED_CONTROL, false);
    hbs_treaty(ALLIANCE_PASSIVE, false);
    T_EQ(hbs_side(other), WC3_BAR_ENEMY);
}

TEST(wc3_health_bar_sides, creeps_critters_and_gates_are_neutral) {
    reset_entities();
    setup_test_world();
    game.clients[HBS_VIEWER].ps.number = HBS_VIEWER;
    T_EQ(hbs_side(hbs_unit(PLAYER_NEUTRAL_AGGRESSIVE)), WC3_BAR_NEUTRAL);
    T_EQ(hbs_side(hbs_unit(PLAYER_NEUTRAL_PASSIVE)), WC3_BAR_NEUTRAL);
    /* Its owner's number is the first player's, who looks here. */
    static DestructableData_t const row = { .file = "Gate.mdx", .displayName = "Gate", .selectable = true };
    destructable_t built = { 0 };
    edict_t gate = { .inuse = true, .class_id = MAKEFOURCC('D','T','g','1'), .svflags = SVF_STATIC_SCENERY,
        .targtype = TARG_DEBRIS, .data = { .DestructableData = &row }, .health = { .value = 500, .max_value = 500 } };
    G_AttachComponent(&gate, &built.component, COMPONENT_DESTRUCTABLE);
    T_EQ(gate.s.player, HBS_VIEWER);
    T_EQ(hbs_side(&gate), WC3_BAR_NEUTRAL);
}
#endif
