#ifdef BZ_TESTS

#include "t_ai_cast_forms.h"

/* A unit's list may name an ability without a registry row: The Frozen Throne's Archer carries Elune's Grace (Aegr),
 * whose effect is read from its data alone. ai_cast_short (#580) read that row's procedure without asking whether there
 * was one, so the first fight turn of a computer player's or a creep's Archer crashed the game. The turn has to pass
 * over the ability and go on to the next one. */
static char const acu_data[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X1;Y2;K\"Aegr\"\nC;X2;K\"Aegr\"\nC;X3;K\"_\"\n"
    "C;X1;Y3;K\"ACen\"\nC;X2;K\"Aens\"\nC;X3;K\"ground,enemy\"\nC;X4;K75\nC;X5;K8\nC;X6;K800\nE\n";

/* A fighting creep with `skills` and `mana`, through the turns its attack gives it and a blow of its enemy, who is weak
 * enough for a net. Returns its mana afterwards. */
static float acu_fight(UnitAbilities_t const *skills, float mana) {
    slkTestData_t *rows = parse_slk_string(acu_data), *old;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[ACF_CREEP].playerType = kPlayerTypeNeutral;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACen]\nOrder=ensnare\n"));
    T_ASSERT(!S_AbilityItem(FS_SLKKey("Aegr")).ability); /* a row of its own would need another rowless ability here */
    edict_t *archer = acf_actor("earc", skills, 0), *foe = acf_actor("hfoo", NULL, 300);
    archer->mana.value = mana;
    foe->health.value = 150;
    order_attack(archer, foe);
    acf_run(10);
    T_Damage(archer, foe, 1);
    float const left = archer->mana.value;
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    return left;
}

TEST(wc3_ai_cast_unregistered, fight_turn_passes_over_an_ability_without_a_registry_row) {
    static UnitAbilities_t const grace = { .abilList = "Aegr" };
    T_EQ((int)acu_fight(&grace, 600), 600);
}

TEST(wc3_ai_cast_unregistered, the_next_spell_still_gets_its_turn) {
    static UnitAbilities_t const both = { .abilList = "Aegr,ACen" };
    T_EQ((int)acu_fight(&both, 600), 525);
    T_EQ((int)acu_fight(&both, 10), 10); /* too little mana: the second spell is the one ai_cast_short is for */
}

#endif
