#ifdef BZ_TESTS

#include "t_utils.h"

void SP_monster_unit(edict_t *self);

TEST(wc3_necromancer_birth_autocast, computer_starts_off_unless_auto_is_authored) {
    static char const units[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
        "C;X1;Y2;K\"unec\"\nC;X2;K\"_\"\nC;X3;K\"Arai\"\nE\n";
    static char const abilities[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\n"
        "C;X1;Y2;K\"Arai\"\nC;X2;K\"Arai\"\nC;X3;K1\nE\n";
    uint32_t const raise_dead = MAKEFOURCC('A','r','a','i');
    uint32_t const necromancer = MAKEFOURCC('u','n','e','c');
    reset_entities();
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeComputer;
    ((mapInfo_t *)level.mapinfo)->players[0].used = true;
    slkTestData_t *unit_rows = parse_slk_string(units), *ability_rows = parse_slk_string(abilities);
    slkTestData_t *old_units = G_SetSLKRows("UnitAbilities", unit_rows);
    slkTestData_t *old_abilities = G_SetSLKRows("AbilityData", ability_rows);
    T_ASSERT(G_TestPushAbilityConfig("[Arai]\nOrder=raisedead\nOrderon=raisedeadon\nOrderoff=raisedeadoff\n"));

    edict_t *unit = alloc_test_unit(necromancer, 0.0f, 0.0f);
    unit->s.player = 0;
    SP_SpawnUnit(unit);
    SP_monster_unit(unit);
    unit->health.value = unit->health.max_value = 300.0f;
    T_ASSERT(G_UnitAbilityLevel(unit, raise_dead));
    T_ASSERT(!G_UnitAutocastIsOn(unit, raise_dead));
    T_EQ(G_GetIssuedOrderId(unit), 0u);
    T_ASSERT(G_IssueImmediateOrderById(unit, G_OrderId("raisedeadon")));
    T_ASSERT(G_UnitAutocastIsOn(unit, raise_dead));
    T_ASSERT(G_IssueImmediateOrderById(unit, G_OrderId("raisedeadoff")));
    T_ASSERT(!G_UnitAutocastIsOn(unit, raise_dead));

    UnitAbilities_t authored = *unit->data.UnitAbilities;
    authored.defaultActiveAbility = raise_dead;
    unit->data.UnitAbilities = &authored;
    G_ApplyDefaultAutocast(unit);
    T_ASSERT(G_UnitAutocastIsOn(unit, raise_dead));

    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old_abilities);
    G_SetSLKRows("UnitAbilities", old_units);
    free_slk_rows(ability_rows);
    free_slk_rows(unit_rows);
}

#endif
