#ifdef BZ_TESTS
/*
 * GetResourceAmount of a Haunted Gold Mine (ugol) or an Entangled Gold Mine (egol) (#1679). The gold lives on the
 * Gold Mine hidden under the overlay; 1.29.2's native reads it there (12500 at the start, 11950 after 90 s of
 * mining, econ-harvest.j). Ours read the overlay's own resources, always 0. SetResourceAmount already wrote the
 * mine underneath; AddResourceAmount added to the overlay, where nothing reads it.
 */
#include "t_utils.h"

static char const ora_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\nC;X6;K0\n"
    "C;X1;Y3;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K5\nC;X6;K200\n"
    "C;X1;Y4;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K10\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X1;Y5;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K5\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "E\n";

/* The JASS of the probe on the one unit `player` owns, the overlay: read, set, add and read again. */
static char const ora_script[] =
    "function main takes nothing returns nothing\n"
    "  local group g = CreateGroup()\n"
    "  local unit u\n"
    "  call GroupEnumUnitsOfPlayer(g, Player(%d), null)\n"
    "  set u = FirstOfGroup(g)\n"
    "  call BJassAssert(u != null, \"the overlay\")\n"
    "  call BJassAssert(GetResourceAmount(u) == 12500, \"reads the mine underneath\")\n"
    "  call SetResourceAmount(u, 11950)\n"
    "  call BJassAssert(GetResourceAmount(u) == 11950, \"reads what Set wrote\")\n"
    "  call AddResourceAmount(u, 50)\n"
    "  call BJassAssert(GetResourceAmount(u) == 12000, \"reads what Add added\")\n"
    "endfunction\n";

/* Binds an overlay of `class_id` with `abilities` for `player` to a fresh 12500-gold Gold Mine; returns the mine. */
static edict_t *ora_bind(uint32_t class_id, cstring_t abilities, uint32_t player) {
    static UnitAbilities_t const ab_gld = { .abilList = "Agld" };
    static UnitAbilities_t ab_overlay;
    edict_t *parent, *overlay;

    reset_entities(); setup_test_world(); level.time = 0;
    parent = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
    parent->data.UnitAbilities = &ab_gld, parent->resources = 12500, parent->s.player = PLAYER_NEUTRAL_PASSIVE;
    parent->health.value = parent->health.max_value = 9600.0f;
    overlay = alloc_test_unit(class_id, 0, 0);
    ab_overlay.abilList = abilities;
    overlay->data.UnitAbilities = &ab_overlay, overlay->s.player = player, overlay->svflags |= SVF_MONSTER; /* a unit */
    overlay->health.value = overlay->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(overlay, parent));
    return parent;
}

static void ora_probe(uint32_t class_id, cstring_t abilities, uint32_t player) {
    slkTestData_t *rows = parse_slk_string(ora_slk), *old = G_SetSLKRows("AbilityData", rows);
    char script[sizeof(ora_script) + 8];
    edict_t *parent = ora_bind(class_id, abilities, player);

    snprintf(script, sizeof(script), ora_script, (int)player);
    T_ASSERT(run_test_jass(script));
    T_EQ(parent->resources, 12000); /* Set and Add reached the mine the workers mine */
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_overlay_resource_amount, a_haunted_mine_reads_the_gold_mine_under_it) {
    ora_probe(MAKEFOURCC('u','g','o','l'), "Abgm", 2);
}

TEST(wc3_overlay_resource_amount, an_entangled_mine_reads_the_gold_mine_under_it) {
    ora_probe(MAKEFOURCC('e','g','o','l'), "Aegm,Aenc", 3);
}

/* A plain Gold Mine reads and writes its own gold, as before. */
TEST(wc3_overlay_resource_amount, a_plain_gold_mine_reads_its_own_gold) {
    slkTestData_t *rows = parse_slk_string(ora_slk), *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const ab_gld = { .abilList = "Agld" };
    edict_t *mine;

    reset_entities(); setup_test_world(); level.time = 0;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
    mine->data.UnitAbilities = &ab_gld, mine->resources = 12500, mine->s.player = 4, mine->svflags |= SVF_MONSTER;
    mine->health.value = mine->health.max_value = 9600.0f;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  local group g = CreateGroup()\n"
                           "  local unit u\n"
                           "  call GroupEnumUnitsOfPlayer(g, Player(4), null)\n"
                           "  set u = FirstOfGroup(g)\n"
                           "  call BJassAssert(GetResourceAmount(u) == 12500, \"its own gold\")\n"
                           "  call AddResourceAmount(u, -500)\n"
                           "  call BJassAssert(GetResourceAmount(u) == 12000, \"its own gold after Add\")\n"
                           "endfunction\n"));
    T_EQ(mine->resources, 12000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
