#ifdef BZ_TESTS
#include "t_utils.h"

/* A computer slot without an AI script. The hit itself issues the tree order (#2345), unless who strikes wears light
 * armor or a Hero's, against which a tree does little (0xcb56b0). */
TEST(wc3_ai_war_club, computer_grabs_a_live_tree_on_a_hit) {
    static UnitAbilities_t const skills = { .abilList = "Agra" };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Rng1\"\n"
        "C;Y2;X1;K\"Agra\"\nC;Y2;X2;K\"Agra\"\nC;Y2;X3;K1\nC;Y2;X4;K32\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *giant = make_combat_unit(FS_SLKKey("emtg"), 1000, 0, 0);
    edict_t *foe = make_combat_unit(FS_SLKKey("hfoo"), 500, 130, 0);
    edict_t *tree = alloc_test_unit(FS_SLKKey("LTlt"), -300, 0);
    G_AddDestructable(tree);
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    gi.LinkEntity(tree);
    giant->data.UnitAbilities = &skills;
    giant->unit_state->attack2.type = ATK_SIEGE;
    giant->unitinfo.MoveSpeed = 270;
    giant->runtime.acquisition_range = 100;
    giant->s.player = 0;
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    gameClient_t *client = &game.clients[0];
    int const controller = client->jass.controller;
    uint32_t const refused[] = { 2, 0, 5 }; /* defense_type: heavy, but the giant is a person's; light; a Hero's */
    FOR_LOOP(i, sizeof(refused) / sizeof(*refused)) {
        client->jass.controller = i > 0;
        foe->unit_state->defense_type = refused[i];
        T_Damage(giant, foe, 10);
        T_ASSERT(G_GetCurrentOrderId(giant) != G_OrderId("grabtree"));
        unit_stand(giant);
    }
    foe->unit_state->defense_type = 2;
    T_Damage(giant, foe, 10);
    T_EQ(G_GetCurrentOrderId(giant), G_OrderId("grabtree"));
    T_ASSERT(G_GetIssuedOrderTarget(giant) == tree);
    client->jass.controller = controller;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
