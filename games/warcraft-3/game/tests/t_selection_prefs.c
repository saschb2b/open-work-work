#ifdef BZ_TESTS
/* What a player chose for selecting units (player/selection_prefs.c): how many one selection holds, 12 or 24 up to what
 * the host allows (docs/games/warcraft-3/selection-limit.md), and whether a drag box over an army leaves its workers out
 * (docs/games/warcraft-3/selection-rules.md). Both go beyond 1.29.2, whose selection is 12 and whose box takes workers. */
#include "t_utils.h"
#include "../player/selection_prefs.h"

#define SLP_ARGS 64 // tokens; the command parser's limit, "select" included
#define SLP_GUEST 1 // player slot; the second player at the table, player 0 is the first

static cstring_t slp_host = "24"; /* wc3_selection_limit, the host's */
static cstring_t slp_cvar(cstring_t name, cstring_t fallback) {
    return strcmp(name, "wc3_selection_limit") ? fallback : slp_host;
}

typedef struct { cstring_t (*cvar)(cstring_t, cstring_t); } slpWorld_t;

/* A choice on the Options' Interface page, as the client tells the game of it. */
static void slp_choose(uint32_t player, cstring_t cvar, cstring_t value) {
    G_ClientCommand(g_edicts + player, 3, (cstring_t[]){ "userinfo", cvar, value });
}

static slpWorld_t slp_begin(cstring_t host) {
    slpWorld_t const world = { gi.CvarString };
    reset_entities(), setup_test_world();
    slp_host = host, gi.CvarString = slp_cvar;
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, game.clients[i].connected = true, g_edicts[i].client = &game.clients[i];
    return world;
}

/* Back to what a new player has. */
static void slp_end(slpWorld_t world) {
    FOR_LOOP(i, 2) slp_choose(i, "cl_selection_limit", "24"), slp_choose(i, "cl_box_army", "0");
    game.clients[SLP_GUEST].connected = false;
    gi.CvarString = world.cvar;
}

/* A unit of that UnitBalance "type", as the retail rows write it. */
static edict_t *slp_unit(uint32_t player, cstring_t type) {
    static UnitBalance_t const rows[] = { { .type = "_" }, { .type = "Peon" }, { .type = "undead" }, { .type = "Peon,undead" } };
    static float x;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x += 48.0f, 0.0f);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = player;
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) if (!strcmp(rows[i].type, type)) unit->data.UnitBalance = &rows[i];
    return unit;
}

typedef struct {
    edict_t *const *units;
    uint32_t n;
    cstring_t tail[3]; /* "box", "queue", "all": what the client's drag box adds; none for a control group's key */
} slpSelect_t;

static uint32_t slp_select(uint32_t player, slpSelect_t what) {
    static char numbers[SLP_ARGS][12];
    cstring_t argv[SLP_ARGS] = { "select" };
    uint32_t argc = 1, n = 0;
    FOR_LOOP(i, what.n) snprintf(numbers[i], sizeof(numbers[i]), "%u", what.units[i]->s.number), argv[argc++] = numbers[i];
    FOR_LOOP(i, 3) if (what.tail[i]) argv[argc++] = what.tail[i];
    G_ClientCommand(g_edicts + player, argc, argv);
    FOR_SELECTED_UNITS(&game.clients[player], ent) (void)ent, n++;
    return n;
}

static bool slp_has(uint32_t player, edict_t *unit) { return G_IsEntitySelected(&game.clients[player], unit); }

/* Two players at one table choose for themselves. Before, only the host's value counted, for everybody. */
TEST(wc3_selection_prefs, each_player_chooses_how_many_one_selection_holds) {
    slpWorld_t const world = slp_begin("24");
    edict_t *units[2][30];

    FOR_LOOP(p, 2) FOR_LOOP(i, 30) units[p][i] = slp_unit(p, "_");
    T_EQ(slp_select(0, (slpSelect_t){ units[0], 30, { "box" } }), 24);
    slp_choose(0, "cl_selection_limit", "12");
    T_EQ(slp_select(0, (slpSelect_t){ units[0], 30, { "box" } }), 12);
    T_EQ(slp_select(SLP_GUEST, (slpSelect_t){ units[1], 30, { "box" } }), 24);
    slp_end(world);
}

/* The host's limit is the most anybody gets, whatever a player's own box says. */
TEST(wc3_selection_prefs, no_player_gets_more_than_the_host_allows) {
    slpWorld_t const world = slp_begin("12");
    edict_t *units[2][30];

    slp_choose(SLP_GUEST, "cl_selection_limit", "24");
    FOR_LOOP(p, 2) FOR_LOOP(i, 30) units[p][i] = slp_unit(p, "_");
    FOR_LOOP(p, 2) T_EQ(slp_select(p, (slpSelect_t){ units[p], 30, { "box" } }), 12);
    slp_end(world);
}

/* A player who lowers it in a game keeps the first twelve of the units selected; the control group keeps all of them,
 * so its key brings back twelve now and all of them once the box is ticked again. */
TEST(wc3_selection_prefs, a_lower_choice_trims_the_selection_and_no_group) {
    slpWorld_t const world = slp_begin("24");
    slpSelect_t group = { .n = 24 };
    edict_t *units[24];

    FOR_LOOP(i, 24) units[i] = slp_unit(0, "_");
    group.units = units;
    T_EQ(slp_select(0, group), 24);
    slp_choose(0, "cl_selection_limit", "12");
    G_UpdateClientSelections();
    FOR_LOOP(i, 24) T_EQ(slp_has(0, units[i]), i < 12);
    T_EQ(slp_select(0, group), 12);
    slp_choose(0, "cl_selection_limit", "24");
    T_EQ(slp_select(0, group), 24);
    slp_end(world);
}

/* The client's cvar takes any number, which only a console can set: no more than twelve is the classic selection. */
TEST(wc3_selection_prefs, any_other_number_is_one_of_the_two) {
    static struct { cstring_t value; uint32_t limit; } const said[] = { { "1", 12 }, { "0", 12 }, { "13", 24 }, { "64", 24 } };
    slpWorld_t const world = slp_begin("24");

    FOR_LOOP(i, sizeof(said) / sizeof(*said)) {
        slp_choose(0, "cl_selection_limit", said[i].value);
        T_EQ(G_SelectionLimit(&game.clients[0]), said[i].limit);
    }
    T_EQ(G_SelectionLimit(NULL), 24);
    slp_end(world);
}

/* A box over a fight beside a gold mine selects the army alone, for the player who asked for it and nobody else. A
 * Ghoul fights ("undead"), an Acolyte works ("Peon,undead"). */
TEST(wc3_selection_prefs, a_box_over_an_army_leaves_its_workers_out) {
    slpWorld_t const world = slp_begin("24");
    edict_t *units[2][5];

    FOR_LOOP(p, 2) {
        units[p][0] = slp_unit(p, "Peon"), units[p][1] = slp_unit(p, "_"), units[p][2] = slp_unit(p, "Peon,undead");
        units[p][3] = slp_unit(p, "undead"), units[p][4] = slp_unit(p, "Peon");
    }
    T_EQ(slp_select(0, (slpSelect_t){ units[0], 5, { "box" } }), 5);
    slp_choose(0, "cl_box_army", "1");
    T_EQ(slp_select(0, (slpSelect_t){ units[0], 5, { "box" } }), 2);
    T_ASSERT(slp_has(0, units[0][1]) && slp_has(0, units[0][3]));
    T_EQ(slp_select(SLP_GUEST, (slpSelect_t){ units[1], 5, { "box" } }), 5);
    slp_choose(0, "cl_box_army", "0");
    T_EQ(slp_select(0, (slpSelect_t){ units[0], 5, { "box" } }), 5);
    slp_end(world);
}

/* A box of workers alone selects them; Ctrl held as the box ends takes everybody; a control group's key brings back
 * the workers in it. */
TEST(wc3_selection_prefs, workers_are_still_selected_when_they_are_meant) {
    slpWorld_t const world = slp_begin("24");
    edict_t *units[] = { slp_unit(0, "Peon"), slp_unit(0, "Peon"), slp_unit(0, "_") };

    slp_choose(0, "cl_box_army", "1");
    T_EQ(slp_select(0, (slpSelect_t){ units, 2, { "box" } }), 2);
    T_EQ(slp_select(0, (slpSelect_t){ units, 3, { "box", NULL, "all" } }), 3);
    T_EQ(slp_select(0, (slpSelect_t){ units, 3, { "box" } }), 1);
    T_EQ(slp_select(0, (slpSelect_t){ units, 3 }), 3);
    /* A drag over one unit is a click on it, with or without Ctrl. */
    T_EQ(slp_select(0, (slpSelect_t){ units, 1, { "box" } }), 1);
    T_ASSERT(slp_has(0, units[0]));
    slp_end(world);
}

/* Shift adds the box's fighters and leaves who is selected already, workers too. */
TEST(wc3_selection_prefs, shift_keeps_the_workers_already_selected) {
    slpWorld_t const world = slp_begin("24");
    edict_t *mine = slp_unit(0, "Peon"), *box[] = { slp_unit(0, "Peon"), slp_unit(0, "_"), slp_unit(0, "_") };

    slp_choose(0, "cl_box_army", "1");
    T_EQ(slp_select(0, (slpSelect_t){ &mine, 1 }), 1);
    T_EQ(slp_select(0, (slpSelect_t){ box, 3, { "box", "queue" } }), 3);
    T_ASSERT(slp_has(0, mine) && !slp_has(0, box[0]) && slp_has(0, box[1]) && slp_has(0, box[2]));
    T_EQ(slp_select(0, (slpSelect_t){ box, 3, { "box", "queue", "all" } }), 4);
    slp_end(world);
}

/* Workers are left out before the limit counts, so they take no fighter's place. */
TEST(wc3_selection_prefs, workers_take_no_place_in_a_full_box) {
    slpWorld_t const world = slp_begin("12");
    edict_t *units[24];

    slp_choose(0, "cl_box_army", "1");
    FOR_LOOP(i, 24) units[i] = slp_unit(0, i < 12 ? "Peon" : "_");
    T_EQ(slp_select(0, (slpSelect_t){ units, 24, { "box" } }), 12);
    FOR_LOOP(i, 24) T_EQ(slp_has(0, units[i]), i >= 12);
    slp_end(world);
}
#endif
