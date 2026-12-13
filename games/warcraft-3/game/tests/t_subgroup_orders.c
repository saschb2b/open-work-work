/* t_subgroup_orders.c — with Subgroup order modifier key on, Ctrl narrows an order to the Tab subgroup: the client adds
 * the word "subgroup" and the game gives the order to the focused unit's type only (1.29.2, issue #562,
 * docs/games/warcraft-3/selection-rules.md#subgroup-orders). */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void unit_stand(edict_t *self);
void unit_die(edict_t *self, edict_t *attacker);

/* A unit of player 0 that walks and stops, as t_order_lifecycle.c's review units. */
static edict_t *sg_unit(uint32_t class_id, float x) {
    edict_t *ent = alloc_test_unit(class_id, x, 0.0f);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ent->s.player = 0;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->unitinfo.MoveSpeed = 300;
    ent->targtype = TARG_GROUND;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static void sg_noop_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void sg_noop_unicast(edict_t *ent) { (void)ent; }

/* Two Footmen and a Peasant selected, a Footman focused: the Footmen are the Tab subgroup. */
static edict_t *sg_setup(edict_t *units[3]) {
    edict_t *clent = &g_edicts[0];
    setup_test_world();
    clent->inuse = true;
    clent->client->connected = true;
    clent->client->ps.number = 0;
    units[0] = sg_unit(MAKEFOURCC('h','f','o','o'), 0.0f);
    units[1] = sg_unit(MAKEFOURCC('h','f','o','o'), 64.0f);
    units[2] = sg_unit(MAKEFOURCC('h','p','e','a'), 128.0f);
    FOR_LOOP(i, 3) G_SelectEntity(clent->client, units[i]);
    T_ASSERT(G_FocusSelectedUnit(clent->client, units[0]));
    return clent;
}

/* Dispatches one client command line, as the server hands it to the game. */
static void sg_command(edict_t *clent, cstring_t text) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    char buffer[128], *tok;
    cstring_t argv[8];
    uint32_t argc = 0;
    strlcpy(buffer, text, sizeof(buffer));
    for (tok = strtok(buffer, " "); tok && argc < 8; tok = strtok(NULL, " ")) argv[argc++] = tok;
    gi.Write = sg_noop_write, gi.unicast = sg_noop_unicast;
    G_ClientCommand(clent, argc, argv);
    gi.Write = old_write, gi.unicast = old_unicast;
}

/* Whether a unit walks toward a goal: a move order took it. */
static bool sg_moving(edict_t const *ent) { return ent->goalentity != NULL; }

TEST(wc3_subgroup_orders, right_click_with_the_word_moves_only_the_focused_type) {
    edict_t *units[3], *clent = sg_setup(units);

    sg_command(clent, "smartpoint 0 900 subgroup");
    T_ASSERT(sg_moving(units[0]));
    T_ASSERT(sg_moving(units[1]));
    T_ASSERT(!sg_moving(units[2]));
    /* The word only narrows that order: the selection keeps all three. */
    FOR_LOOP(i, 3) T_ASSERT(G_IsEntitySelected(clent->client, units[i]));
}

TEST(wc3_subgroup_orders, right_click_without_the_word_moves_the_whole_selection) {
    edict_t *units[3], *clent = sg_setup(units);

    sg_command(clent, "smartpoint 0 900");
    FOR_LOOP(i, 3) T_ASSERT(sg_moving(units[i]));
}

TEST(wc3_subgroup_orders, queue_keeps_its_meaning_beside_the_word) {
    edict_t *units[3], *clent = sg_setup(units);

    sg_command(clent, "smartpoint 0 900");
    sg_command(clent, "smartpoint 0 -900 queue subgroup");
    /* The Footmen queue the second leg behind their move; the Peasant's own order stays alone. */
    T_EQ(G_UnitQueuedOrderCount(units[0]), 1u);
    T_EQ(G_UnitQueuedOrderCount(units[1]), 1u);
    T_EQ(G_UnitQueuedOrderCount(units[2]), 0u);
}

TEST(wc3_subgroup_orders, stop_button_with_the_word_stops_only_the_focused_type) {
    edict_t *units[3], *clent = sg_setup(units);

    uint32_t const stop = G_OrderId("stop");

    sg_command(clent, "smartpoint 0 900");
    sg_command(clent, "button CmdStop subgroup");
    T_EQ(G_GetIssuedOrderId(units[0]), stop);
    T_EQ(G_GetIssuedOrderId(units[1]), stop);
    T_ASSERT(G_GetIssuedOrderId(units[2]) != stop);
}

TEST(wc3_subgroup_orders, target_click_with_the_word_sends_only_the_focused_type) {
    edict_t *units[3], *clent = sg_setup(units);

    sg_command(clent, "button CmdMove");
    sg_command(clent, "point 0 900 subgroup");
    T_ASSERT(sg_moving(units[0]));
    T_ASSERT(sg_moving(units[1]));
    T_ASSERT(!sg_moving(units[2]));
    /* The narrowing ends with the command: the next order reaches everyone. */
    sg_command(clent, "smartpoint 0 -900");
    T_ASSERT(sg_moving(units[2]));
}
#endif
