#ifdef BZ_TESTS
#include "t_utils.h"

/* A single hit with one tree, as in giant-tree-range.j (#2345). */
static void club_range_hit(float range, bool disarm, bool fog, bool grab) {
    static UnitAbilities_t const skills = { .abilList = "Agra" };
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Rng1\"\n"
        "C;Y2;X1;K\"Agra\"\nC;Y2;X2;K\"Agra\"\nC;Y2;X3;K1\nC;Y2;X4;K32\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *giant = make_combat_unit(FS_SLKKey("emtg"), 1000, 0, 0);
    edict_t *foe = make_combat_unit(FS_SLKKey("hfoo"), 500, 130, 0);
    foe->unit_state->defense_type = 2; /* a Footman's heavy armor, which a tree is good against */
    edict_t *tree = alloc_test_unit(FS_SLKKey("LTlt"), -range, 0);
    G_AddDestructable(tree);
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    gi.LinkEntity(tree);
    giant->data.UnitAbilities = &skills;
    giant->data.UnitWeapons = &weapons;
    giant->unit_state->attack2.type = ATK_SIEGE;
    giant->unitinfo.MoveSpeed = 270;
    giant->collision = 48;
    giant->runtime.acquisition_range = 500;
    giant->s.player = 0;
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    gameClient_t *client = &game.clients[0];
    int const controller = client->jass.controller;
    client->jass.controller = 1;
    if (disarm) T_ASSERT(G_ActorRemoveSkill(giant, BZ_AATK));
    if (fog) {
        giant->runtime.sight_radius.day = giant->runtime.sight_radius.night = 100;
        G_FowInit();
        G_FowConnectPlayer(0);
        G_FowUpdate();
        T_ASSERT(!G_FowPointIsVisible(0, &tree->s.origin2));
    }
    T_Damage(giant, foe, 10);
    T_EQ(G_GetCurrentOrderId(giant) == G_OrderId("grabtree"), grab);
    T_EQ(G_GetIssuedOrderTarget(giant) == tree, grab);
    if (fog) G_FowShutdown();
    client->jass.controller = controller;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ai_war_club, distant_tree_with_and_without_attack) {
    club_range_hit(800, false, false, true);
    club_range_hit(800, true, false, true);
    club_range_hit(801, false, false, false);
    club_range_hit(801, true, false, false);
    club_range_hit(400, false, true, false);
}
#endif
