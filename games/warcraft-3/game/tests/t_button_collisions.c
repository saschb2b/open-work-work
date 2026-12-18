#ifdef BZ_TESTS
/* Command buttons that name one Buttonpos cell, as 1.29.2 lays them out (#723). Measured 2026-12-13 on an Altar of
 * Kings whose Trains list names Paladin copies that all share one cell, with Set Rally Point at 3,1: the first keeps
 * its cell, each later one takes the first free cell after it, row by row to the card's end, then the nearest free
 * cell before it; with twelve copies the twelfth is not shown. A Peasant's CustomKeys.txt measurement moved Gather
 * onto Build's cell and Gather took the cell to its right. We spread only producers' buttons, from the card's first
 * free cell, and left an ordinary unit's colliding buttons on top of each other. See
 * docs/games/warcraft-3/command-card-layout.md. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

#define BC_RALLY_CELL 7 // cell; Set Rally Point's 3,1 on the Altar, placed before the Trains list
#define BC_TRAINED 13   // buttons; Rally and twelve trained copies, one more than the card has cells

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);

/* Rally at 3,1, then count copies at one cell: the card as G_GetCommandButtons hands it to the resolver. */
static uint8_t BC_Card(gameCommandButton_t *buttons, uint8_t count, uint8_t cell) {
    buttons[0] = (gameCommandButton_t){ .x = BC_RALLY_CELL % 4, .y = BC_RALLY_CELL / 4 };
    strcpy(buttons[0].command, "rally");
    FOR_LOOP(i, count) {
        buttons[1 + i] = (gameCommandButton_t){ .x = cell % 4, .y = cell / 4 };
        snprintf(buttons[1 + i].command, sizeof(buttons[1 + i].command), "H%03u", (unsigned)i);
    }
    return G_ResolveCommandButtonCollisions(buttons, (uint8_t)(count + 1), 0);
}

static void BC_AssertCells(gameCommandButton_t const *buttons, uint8_t const *cells, uint8_t count) {
    FOR_LOOP(i, count) {
        T_EQ(buttons[i].y * 4 + buttons[i].x, cells[i]);
    }
}

TEST(wc3_button_collisions, copies_on_one_cell_fill_forward_then_back_toward_the_top) {
    /* 1.29.2's Altar: Rally 3,1; H000 1,1; H001 2,1; H002-H005 the bottom row; H006 0,1; H007 3,0; H008 2,0. */
    uint8_t const cells[] = { 7, 5, 6, 8, 9, 10, 11, 4, 3, 2 };
    gameCommandButton_t buttons[BC_TRAINED];
    T_EQ(BC_Card(buttons, 9, 5), 10);
    BC_AssertCells(buttons, cells, 10);
}

TEST(wc3_button_collisions, copies_on_the_bottom_row_go_right_then_left_then_up) {
    /* Hpal's own Buttonpos, 2,2: H000 2,2; H001 3,2; H002 1,2; H003 0,2; H004 2,1 (Rally keeps 3,1). */
    uint8_t const cells[] = { 7, 10, 11, 9, 8, 6 };
    gameCommandButton_t buttons[BC_TRAINED];
    T_EQ(BC_Card(buttons, 5, 10), 6);
    BC_AssertCells(buttons, cells, 6);
}

TEST(wc3_button_collisions, a_button_with_no_free_cell_is_not_shown) {
    /* Twelve copies and Rally: eleven copies fill the card, H009 at 1,0 and H00A at 0,0, and the twelfth is gone. */
    uint8_t const cells[] = { 7, 5, 6, 8, 9, 10, 11, 4, 3, 2, 1, 0 };
    gameCommandButton_t buttons[BC_TRAINED];
    T_EQ(BC_Card(buttons, 12, 5), 12);
    BC_AssertCells(buttons, cells, 12);
    FOR_LOOP(i, 12) T_ASSERT(strcmp(buttons[i].command, "H011"));
}

TEST(wc3_button_collisions, ordinary_unit_moves_a_colliding_ability_to_the_next_free_cell) {
    /* The map puts Repair on Gather's cell; the Peasant is no producer. */
    unitModification_t mods[] = {
        { MAKEFOURCC('a','b','p','x'), mod_int, 0, 0, &(int32_t){ 0 } },
        { MAKEFOURCC('a','b','p','y'), mod_int, 0, 0, &(int32_t){ 1 } },
    };
    unitData_t repair = { MAKEFOURCC('A','r','e','p'), 0, 2, mods };
    mapInfo_t info = { .num_originalAbilities = 1, .originalAbilities = &repair };
    gameCommandButton_t buttons[COMMAND_CARD_CELLS];
    gameCommandButton_t const *gather = NULL, *rep = NULL;
    edict_t *peasant = NULL;
    uint8_t count;

    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call CreateUnit(Player(0), 'hpea', 0.0, 0.0, 270.0)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) peasant = ent;
    T_ASSERT(peasant != NULL);
    G_SetMapAbilityOverrides(&info);
    count = peasant ? G_GetCommandButtons(peasant, buttons, COMMAND_CARD_CELLS) : 0;
    FOR_LOOP(i, count) {
        gather = !strcmp(buttons[i].command, "Ahar") ? &buttons[i] : gather;
        rep = !strcmp(buttons[i].command, "Arep") ? &buttons[i] : rep;
        FOR_LOOP(j, i) T_ASSERT(buttons[i].x != buttons[j].x || buttons[i].y != buttons[j].y);
    }
    T_ASSERT(gather && rep);
    if (gather && rep) {
        T_EQ(gather->x, 0); T_EQ(gather->y, 1);
        T_EQ(rep->x, 1); T_EQ(rep->y, 1);
    }
    G_SetMapAbilityOverrides(NULL);
    reset_entities(); setup_test_world();
}

TEST(wc3_button_collisions, trains_list_places_omitted_and_clashing_units_in_one_pass) {
    /* Retail 1.29.2 (measured on custom Barracks): omitted Buttonpos defaults to 0,0 and clashing Trains
     * entries resolve in one pass in list order (nrat 0, nmrl 1, nhar 2; Hpal 10, Otch 11, Nalc 9). */
    gameCommandButton_t buttons[COMMAND_CARD_CELLS] = {
        { .command = "rally", .x = 3, .y = 1 },
        { .command = "nrat", .x = 0, .y = 0 },
        { .command = "nmrl", .x = 0, .y = 0 },
        { .command = "nhar", .x = 1, .y = 0 },
        { .command = "Hpal", .x = 2, .y = 2 },
        { .command = "Otch", .x = 2, .y = 2 },
        { .command = "Nalc", .x = 3, .y = 2 },
    };
    uint8_t const cells[] = { 7, 0, 1, 2, 10, 11, 9 };
    T_EQ(G_ResolveCommandButtonCollisions(buttons, 7, 0), 7);
    BC_AssertCells(buttons, cells, 7);
}

#endif
