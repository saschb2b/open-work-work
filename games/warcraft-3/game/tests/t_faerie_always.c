#ifdef BZ_TESTS
#include "t_utils.h"

/* Afa2's Fae2 (Always Autocast) distinguishes it from the ground form's Afae. */
static char const faerie_always_data[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataB1\"\n"
    "C;X1;Y2;K\"Afa2\"\nC;X2;K\"Afae\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\n"
    "C;X5;K45\nC;X6;K1\nC;X7;K700\nC;X8;K90\nC;X9;K60\nC;X10;K\"Bfae\"\nC;X11;K1\n"
    "C;X1;Y3;K\"Afae\"\nC;X2;K\"Afae\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\n"
    "C;X5;K45\nC;X6;K1\nC;X7;K700\nC;X8;K90\nC;X9;K60\nC;X10;K\"Bfae\"\nE\n";

static cstring_t faerie_always_tft(cstring_t key, cstring_t def) {
    return !strcmp(key, "fs_expansion") ? "1" : def;
}

/* The script orders an idle Footman targeted half a second after Enchanted Crows finishes (#2244). */
static void faerie_always_case(bool crow, bool enabled) {
    cstring_t (*saved)(cstring_t, cstring_t) = gi.CvarString;
    UnitAbilities_t abilities = { .abilList = crow ? "Afa2" : "Afae", .defaultActiveAbility = FS_SLKKey("Afae") };
    UnitBalance_t balance = { .upgrades = "Reec", .healthRegenType = "none" };
    reset_entities();
    setup_test_world();
    gi.CvarString = faerie_always_tft;
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    game.clients[0].ps.number = 0;
    uint32_t const tech = FS_SLKKey("Reec"), code = FS_SLKKey(abilities.abilList);
    G_SetPlayerTechMaxAllowed(&game.clients[0], tech, 1);
    slkTestData_t *rows = parse_slk_string(faerie_always_data), *old = G_SetSLKRows("AbilityData", rows);
    slkTestData_t *up = parse_slk_string(
        "ID;PWXL;N;E\nB;X3;Y2;D0\nC;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"used\"\n"
        "C;X1;Y2;K\"Reec\"\nC;X2;K1\nC;X3;K1\nE\n");
    slkTestData_t *prev = G_SetSLKRows("UpgradeData", up);
    T_ASSERT(G_TestPushAbilityConfig("[Afa2]\nOrder=faeriefire\n[Afae]\nOrder=faeriefire\n"));
    edict_t *unit = alloc_test_unit(FS_SLKKey(crow ? "edtm" : "edot"), 0, 0);
    edict_t *foot = alloc_test_unit(FS_SLKKey("hfoo"), 300, 0);
    foot->s.player = 1;
    foot->svflags |= SVF_MONSTER;
    foot->targtype = TARG_GROUND;
    foot->health.value = foot->health.max_value = 500;
    unit->s.player = 0;
    unit->spawn_time = G_Time();
    unit->svflags |= SVF_MONSTER;
    unit->targtype = crow ? TARG_AIR : TARG_GROUND;
    unit->data.UnitAbilities = &abilities;
    unit->data.UnitBalance = &balance;
    unit->health.value = unit->health.max_value = 500;
    unit->mana.value = unit->mana.max_value = 200;
    unit->stand = unit_stand;
    unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->stand(unit);
    T_ASSERT(G_SetUnitAutocast(unit, code, enabled));
    FOR_LOOP(i, 20) {
        if (i == 15) {
            T_FEQ(unit->mana.value, 200, 0.001f);
            G_SetPlayerTechResearched(&game.clients[0], tech, 1);
            if (!enabled) T_ASSERT(G_SetUnitAutocast(unit, code, false)); /* the research switches it on (#3296) */
        }
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    bool const cast = crow && enabled;
    T_ASSERT(G_UnitAbilityResearchAvailable(unit, code));
    T_FEQ(unit->mana.value, cast ? 155 : 200, 0.001f);
    T_EQ(G_UnitStatusLevel(foot, FS_SLKKey("Bfae")), cast ? 1 : 0);
    T_EQ(unit_issuetargetorder(unit, "faeriefire", foot), !cast);
    G_TestPopAbilityConfig();
    G_SetSLKRows("UpgradeData", prev);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(up);
    free_slk_rows(rows);
    gi.CvarString = saved;
}

TEST(wc3_faerie_always, crow_casts_before_script) { faerie_always_case(true, true); }
TEST(wc3_faerie_always, crow_off_accepts_script) { faerie_always_case(true, false); }
TEST(wc3_faerie_always, ground_waits_for_combat) { faerie_always_case(false, true); }
#endif
