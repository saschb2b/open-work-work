#ifdef BZ_TESTS
#include "t_utils.h"

static char const mws_rows[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Area1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"Cool1\"\n"
    "C;X1;Y2;K\"Ambt\"\nC;X2;K\"Ambt\"\nC;X3;K1\nC;X4;K\"air,ground,invu,vuln,friend,organic\"\nC;X5;K400\n"
    "C;X6;K99999\nC;X7;K2\nC;X8;K0.5\nC;X9;K10\nC;X10;K0\nE\n";

static edict_t *mws_unit(uint32_t id, float x, float hp) {
    edict_t *u = alloc_test_unit(id, x, 0);
    u->s.player = 0;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->collision = 31;
    u->health.value = u->health.max_value = hp;
    u->mana.value = u->mana.max_value = 0;
    gi.LinkEntity(u);
    return u;
}

/* #2181. Layout w3 of moon-well-target.j, sampled before the entity pass at each whole second. */
TEST(wc3_moon_well_sequence, rechargeon_serves_life_then_mana_on_separate_seconds) {
    UnitAbilities_t spells = { .abilList = "Ambt" };
    UnitWeapons_t weapons = { .castBackSwing = 0.51f }; /* emow's castbsw separates the two orders. */
    UnitBalance_t regen = { .manaRegen = 2.0f / 3.0f };
    UnitBalance_t life = { .healthRegen = 0.25f, .healthRegenType = "always" };
    reset_entities();
    setup_test_world();
    level.time = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(mws_rows), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Ambt]\nOrder=recharge\n"));
    edict_t *well = mws_unit(MAKEFOURCC('e','m','o','w'), 0, 600);
    edict_t *foot = mws_unit(MAKEFOURCC('h','f','o','o'), 409, 420);
    edict_t *bans = mws_unit(MAKEFOURCC('u','b','a','n'), -144, 285);
    foot->health.value = 380;
    foot->data.UnitBalance = &life;
    bans->mana.max_value = 200;
    bans->data.UnitBalance = &regen;
    well->mana.value = well->mana.max_value = 100;
    well->data.UnitAbilities = &spells;
    well->data.UnitWeapons = &weapons;
    well->stand = unit_stand;
    well->think = monster_think;
    unit_stand(well);
    for (level.time = FRAMETIME; level.time < 2000; level.time += FRAMETIME) {
        level.framenum++;
        if (level.time == 500) {
            T_EQ(well->mana.value, 100);
            T_ASSERT(G_IssueImmediateOrderById(well, G_StringOrderId("rechargeon")));
        }
        if (level.time == 1000) {
            T_EQ((int)well->mana.value, 80); /* The Footman has regenerated a fraction of a hit point. */
            T_EQ(foot->health.value, 420);
            T_EQ((int)bans->mana.value, 0);
        }
        G_RunTimers();
        G_RunEntities();
    }
    T_EQ(well->mana.value, 0);
    T_EQ((int)bans->mana.value, 41);
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
