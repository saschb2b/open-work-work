/* Retail 1.29.2 click and box selection: what a click, a Shift-click and a drag box over own, allied, enemy and
 * neutral units select. The rules and the exe addresses they come from are in selection-and-control.md. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../player/selection_prefs.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define SEL_ME 0 // player slot; the clicking player
#define SEL_ALLY 1 // player slot; an allied player
#define SEL_ENEMY 2 // player slot; an enemy player
#define SEL_MAX_ARGS 64 // tokens; the command parser's limit, "select" included

static gameClient_t *sel_setup(void) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 3) game.clients[i].ps.number = i;
    game.clients[SEL_ME].connected = true;
    g_edicts[0].client = &game.clients[SEL_ME];
    G_SetPlayerAlliance(&game.clients[SEL_ME].ps, &game.clients[SEL_ALLY].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[SEL_ALLY].ps, &game.clients[SEL_ME].ps, ALLIANCE_PASSIVE, true);
    return &game.clients[SEL_ME];
}

static edict_t *sel_unit(uint32_t owner, bool structure) {
    static float x;
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x += 48.0f, 0.0f);
    ent->svflags |= SVF_MONSTER;
    ent->s.player = owner;
    if (structure) ent->s.flags |= EF_BUILDING, ent->class_id = MAKEFOURCC('h','b','a','r');
    return ent;
}

/* Both directions, so each player commands the other's units; t_shared_control_direction.c covers a one-way grant. */
static void sel_share_control(uint32_t a, uint32_t b) {
    G_SetPlayerAlliance(&game.clients[a].ps, &game.clients[b].ps, ALLIANCE_SHARED_CONTROL, true);
    G_SetPlayerAlliance(&game.clients[b].ps, &game.clients[a].ps, ALLIANCE_SHARED_CONTROL, true);
}

/* Sends "select N N ... [extra]" the way the client's click and marquee do. */
static void sel_send(edict_t *const *units, uint32_t n, cstring_t extra) {
    static char numbers[SEL_MAX_ARGS][12];
    cstring_t argv[SEL_MAX_ARGS] = { "select" };
    uint32_t argc = 1;
    FOR_LOOP(i, n) {
        snprintf(numbers[i], sizeof(numbers[i]), "%u", units[i]->s.number);
        argv[argc++] = numbers[i];
    }
    if (extra) argv[argc++] = extra;
    globals.ClientCommand(&g_edicts[0], argc, argv);
}

static uint32_t sel_count(gameClient_t *client) {
    uint32_t n = 0;
    FOR_SELECTED_UNITS(client, ent) (void)ent, n++;
    return n;
}

TEST(wc3_selection_retail, box_over_mixed_owners_keeps_only_controlled_units) {
    gameClient_t *client = sel_setup();
    edict_t *enemy = sel_unit(SEL_ENEMY, false), *ally = sel_unit(SEL_ALLY, false), *mine = sel_unit(SEL_ME, false);
    edict_t *passive = sel_unit(PLAYER_NEUTRAL_PASSIVE, false);

    sel_send((edict_t *[]){ enemy, ally, passive, mine }, 4, NULL);
    T_ASSERT(G_IsEntitySelected(client, mine));
    T_ASSERT(!G_IsEntitySelected(client, enemy));
    T_ASSERT(!G_IsEntitySelected(client, ally));
    T_ASSERT(!G_IsEntitySelected(client, passive));
    T_EQ(sel_count(client), 1);
}

/* 0x5fa130 with no controllable candidate keeps the first one only: a box is an inspection click then. */
TEST(wc3_selection_retail, box_over_only_foreign_units_selects_the_first_one) {
    gameClient_t *client = sel_setup();
    edict_t *enemy = sel_unit(SEL_ENEMY, false), *enemy2 = sel_unit(SEL_ENEMY, false);
    edict_t *ally = sel_unit(SEL_ALLY, false);

    sel_send((edict_t *[]){ enemy, enemy2, ally }, 3, NULL);
    T_ASSERT(G_IsEntitySelected(client, enemy));
    T_EQ(sel_count(client), 1);

    sel_send((edict_t *[]){ ally, enemy, enemy2 }, 3, NULL);
    T_ASSERT(G_IsEntitySelected(client, ally));
    T_EQ(sel_count(client), 1);
}

TEST(wc3_selection_retail, box_over_neutral_passive_units_selects_one) {
    gameClient_t *client = sel_setup();
    edict_t *shop = sel_unit(PLAYER_NEUTRAL_PASSIVE, true), *critter = sel_unit(PLAYER_NEUTRAL_PASSIVE, false);
    edict_t *critter2 = sel_unit(PLAYER_NEUTRAL_PASSIVE, false);

    sel_send((edict_t *[]){ critter, critter2, shop }, 3, NULL);
    T_ASSERT(G_IsEntitySelected(client, critter));
    T_EQ(sel_count(client), 1);
}

TEST(wc3_selection_retail, box_over_structures_keeps_only_controlled_structures) {
    gameClient_t *client = sel_setup();
    edict_t *enemy = sel_unit(SEL_ENEMY, true), *mine = sel_unit(SEL_ME, true), *mine2 = sel_unit(SEL_ME, true);

    sel_send((edict_t *[]){ enemy, mine, mine2 }, 3, NULL);
    T_ASSERT(G_IsEntitySelected(client, mine));
    T_ASSERT(G_IsEntitySelected(client, mine2));
    T_ASSERT(!G_IsEntitySelected(client, enemy));
}

/* The candidate builder (0x601410) puts the player's own units before shared-control ones, so a full box keeps
 * every own unit and fills the rest from the ally. */
TEST(wc3_selection_retail, box_with_shared_control_takes_own_units_first) {
    gameClient_t *client = sel_setup();
    uint32_t const limit = G_SelectionLimit(client), own = limit - 2, shared = 6;
    edict_t *units[SEL_MAX_ARGS - 1];

    sel_share_control(SEL_ME, SEL_ALLY);
    FOR_LOOP(i, shared) units[i] = sel_unit(SEL_ALLY, false);
    FOR_LOOP(i, own) units[shared + i] = sel_unit(SEL_ME, false);
    sel_send(units, shared + own, NULL);
    T_EQ(sel_count(client), limit);
    FOR_LOOP(i, own) T_ASSERT(G_IsEntitySelected(client, units[shared + i]));
    T_ASSERT(G_IsEntitySelected(client, units[0]));
    T_ASSERT(G_IsEntitySelected(client, units[1]));
    T_ASSERT(!G_IsEntitySelected(client, units[2]));
}

TEST(wc3_selection_retail, click_on_foreign_unit_replaces_the_selection_to_inspect_it) {
    gameClient_t *client = sel_setup();
    edict_t *mine = sel_unit(SEL_ME, false), *enemy = sel_unit(SEL_ENEMY, false);

    sel_send(&mine, 1, NULL);
    sel_send(&enemy, 1, NULL);
    T_ASSERT(G_IsEntitySelected(client, enemy));
    T_ASSERT(!G_IsEntitySelected(client, mine));
}

/* 0x5fff10: Shift-click adds a controllable unit of the main unit's kind and takes a selected one out. */
TEST(wc3_selection_retail, shift_click_adds_own_unit_and_removes_a_selected_one) {
    gameClient_t *client = sel_setup();
    edict_t *first = sel_unit(SEL_ME, false), *second = sel_unit(SEL_ME, false);

    sel_send(&first, 1, NULL);
    sel_send(&second, 1, "queue");
    T_ASSERT(G_IsEntitySelected(client, first));
    T_ASSERT(G_IsEntitySelected(client, second));

    sel_send(&first, 1, "queue");
    T_ASSERT(!G_IsEntitySelected(client, first));
    T_ASSERT(G_IsEntitySelected(client, second));
}

TEST(wc3_selection_retail, shift_click_on_foreign_unit_replaces_instead_of_joining) {
    gameClient_t *client = sel_setup();
    edict_t *mine = sel_unit(SEL_ME, false), *enemy = sel_unit(SEL_ENEMY, false), *ally = sel_unit(SEL_ALLY, false);

    sel_send(&mine, 1, NULL);
    sel_send(&ally, 1, "queue");
    T_ASSERT(G_IsEntitySelected(client, ally));
    T_ASSERT(!G_IsEntitySelected(client, mine));

    sel_send(&mine, 1, NULL);
    sel_send(&enemy, 1, "queue");
    T_ASSERT(G_IsEntitySelected(client, enemy));
    T_EQ(sel_count(client), 1);

    /* An inspected foreign unit is never the base of a group either. */
    sel_send(&mine, 1, "queue");
    T_ASSERT(G_IsEntitySelected(client, mine));
    T_EQ(sel_count(client), 1);
}

TEST(wc3_selection_retail, shift_click_on_shared_control_unit_joins_the_group) {
    gameClient_t *client = sel_setup();
    edict_t *mine = sel_unit(SEL_ME, false), *ally = sel_unit(SEL_ALLY, false);

    sel_share_control(SEL_ME, SEL_ALLY);
    sel_send(&mine, 1, NULL);
    sel_send(&ally, 1, "queue");
    T_ASSERT(G_IsEntitySelected(client, mine));
    T_ASSERT(G_IsEntitySelected(client, ally));
}

TEST(wc3_selection_retail, shift_click_on_structure_does_not_join_units) {
    gameClient_t *client = sel_setup();
    edict_t *mine = sel_unit(SEL_ME, false), *barracks = sel_unit(SEL_ME, true);

    sel_send(&mine, 1, NULL);
    sel_send(&barracks, 1, "queue");
    T_ASSERT(G_IsEntitySelected(client, barracks));
    T_ASSERT(!G_IsEntitySelected(client, mine));
}

/* The client sends a Shift-drag's box with "queue"; the game adds what the box rule keeps. */
TEST(wc3_selection_retail, shift_box_adds_only_controlled_units) {
    gameClient_t *client = sel_setup();
    edict_t *first = sel_unit(SEL_ME, false), *second = sel_unit(SEL_ME, false), *enemy = sel_unit(SEL_ENEMY, false);

    sel_send(&first, 1, NULL);
    sel_send((edict_t *[]){ enemy, second }, 2, "queue");
    T_ASSERT(G_IsEntitySelected(client, first));
    T_ASSERT(G_IsEntitySelected(client, second));
    T_ASSERT(!G_IsEntitySelected(client, enemy));
}

TEST(wc3_selection_retail, shift_box_over_only_foreign_units_replaces_with_one) {
    gameClient_t *client = sel_setup();
    edict_t *mine = sel_unit(SEL_ME, false), *enemy = sel_unit(SEL_ENEMY, false), *enemy2 = sel_unit(SEL_ENEMY, false);

    sel_send(&mine, 1, NULL);
    sel_send((edict_t *[]){ enemy, enemy2 }, 2, "queue");
    T_ASSERT(G_IsEntitySelected(client, enemy));
    T_EQ(sel_count(client), 1);
}

#endif
