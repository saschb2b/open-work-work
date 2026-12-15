#ifdef BZ_TESTS
/*
 * IssueTargetOrder(wisp, "harvest", tree) (#1675). 1.29.2 accepts it: the Wisp walks to the tree, gathers 5 lumber
 * every 8 s and its current order reads harvest (econ-trip.j, Lost Temple's Night Elf start). Ours refused it, as
 * the harvest order knew only Harvest's (Ahar, Ahrl) trees; "smart" on the same tree worked through the Wisp's own
 * ability. Scripts and the computer player's helpers that order Wisps with "harvest" got idle Wisps.
 */
#include "t_utils.h"

/* Awha as 1.29.2 authors it for the Wisp's lumber: range 900, 5 lumber every 8 s. */
static char const who_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Dur1\"\n"
    "C;Y2;X1;K\"Awha\"\nC;Y2;X2;K\"Awha\"\nC;Y2;X3;K900\nC;Y2;X4;K5\nC;Y2;X5;K8\n"
    "E\n";

static edict_t *who_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    return tree;
}

static edict_t *who_worker(uint32_t class_id, UnitAbilities_t const *abilities) {
    edict_t *w = alloc_test_unit(class_id, 0, 0);
    w->data.UnitAbilities = abilities, w->s.player = 0, w->stand = unit_stand, w->collision = 16.0f;
    w->health.value = w->health.max_value = 120, w->unitinfo.MoveSpeed = 270.0f, w->movetype = MOVETYPE_STEP;
    unit_stand(w);
    return w;
}

#include "t_wisp_tree_income.inc"
#include "t_wisp_tree_lane.inc"

TEST(wc3_wisp_harvest_order, a_wisp_takes_the_harvest_order_on_a_tree) {
    static UnitAbilities_t const ab_wisp = { .abilList = "Awha" };
    edict_t *tree, *wisp;
    slkTestData_t *rows = parse_slk_string(who_slk), *old = G_SetSLKRows("AbilityData", rows);

    reset_entities(); setup_test_world(); level.time = 0;
    tree = who_tree(400, 0);
    wisp = who_worker(MAKEFOURCC('e','w','s','p'), &ab_wisp);
    T_ASSERT(unit_issuetargetorder(wisp, "harvest", tree));
    T_EQ(wisp->goalentity, tree);
    T_NOT_NULL(wisp->currentmove);
    if (wisp->currentmove) T_ASSERT(wisp->currentmove->proc == CAbilityWispHarvest); /* walks to it */
    T_EQ(G_GetIssuedOrderId(wisp), G_OrderId("harvest"));
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    reset_entities();
}

/* A dead tree is refused, as "smart" refuses it. */
TEST(wc3_wisp_harvest_order, a_wisp_refuses_a_dead_tree) {
    static UnitAbilities_t const ab_wisp = { .abilList = "Awha" };
    edict_t *tree, *wisp;
    slkTestData_t *rows = parse_slk_string(who_slk), *old = G_SetSLKRows("AbilityData", rows);

    reset_entities(); setup_test_world(); level.time = 0;
    tree = who_tree(400, 0);
    tree->health.value = 0; /* M_IsDead */
    wisp = who_worker(MAKEFOURCC('e','w','s','p'), &ab_wisp);
    T_ASSERT(!unit_issuetargetorder(wisp, "harvest", tree));
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    reset_entities();
}

/* A Peasant's harvest order on a tree still starts Harvest's own chopping. */
TEST(wc3_wisp_harvest_order, a_peasant_still_chops) {
    static UnitAbilities_t const ab_peasant = { .abilList = "Ahar" };
    edict_t *tree, *peasant;

    reset_entities(); setup_test_world(); level.time = 0;
    tree = who_tree(400, 0);
    peasant = who_worker(MAKEFOURCC('h','p','e','a'), &ab_peasant);
    T_ASSERT(unit_issuetargetorder(peasant, "harvest", tree));
    T_EQ(peasant->goalentity, tree);
    if (peasant->currentmove) T_ASSERT(peasant->currentmove->proc != CAbilityWispHarvest);
    reset_entities();
}
#endif
