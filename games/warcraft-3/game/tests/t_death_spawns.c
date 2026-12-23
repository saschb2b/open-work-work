#ifdef BZ_TESTS
/*
 * t_death_spawns.c - the units that come as a Nerubian Warrior, a Broodmother or a Hydra dies (#3155).
 *
 * 1.29.2 (tools/parity/probes/death-spawns.j): DataA units of the type DataB stand beside the body in the call that kills
 * the carrier, on its side and turned as it was. Each raises a summon event, and none is a summoned unit or timed.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

/* A type of its own rows for each, as a map's: its own count and unit. */
static char const dsp_rows[] =
    "ID;PWXL;N;E\nB;X5;Y4;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\n"
    "C;Y2;X1;K\"Assp\"\nC;X2;K\"Assp\"\nC;X3;K1\nC;X4;K3\nC;X5;K\"hpea\"\n"
    "C;Y3;X1;K\"Aspy\"\nC;X2;K\"Aspd\"\nC;X3;K1\nC;X4;K2\nC;X5;K\"hpea\"\n"
    "C;Y4;X1;K\"Asod\"\nC;X2;K\"Asod\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"hpea\"\nE\n";

static void dsp_check(cstring_t ability, uint32_t count, cstring_t death) {
    char script[1600];
    reset_entities(); setup_test_world(); level.time = 1000;
    slkTestData_t *rows = parse_slk_string(dsp_rows), *old = G_SetSLKRows("AbilityData", rows);
    snprintf(script, sizeof(script),
        "globals\n  integer summons = 0\n  unit body\nendglobals\n"
        "function summoned takes nothing returns nothing\n"
        "  set summons = summons + 1\n"
        "  call BJassAssert(GetSummoningUnit() == body, \"the carrier summons\")\n"
        "  call BJassAssert(GetUnitTypeId(GetSummonedUnit()) == 'hpea', \"DataB\")\n"
        "  call BJassAssert(GetOwningPlayer(GetSummonedUnit()) == Player(1), \"its player\")\n"
        "  call BJassAssert(not IsUnitType(GetSummonedUnit(), UNIT_TYPE_SUMMONED), \"no summoned unit\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SUMMON, null)\n"
        "  call TriggerAddAction(t, function summoned)\n"
        "  set body = CreateUnit(Player(1), 'hfoo', 0, 0, 200)\n"
        "  call UnitAddAbility(body, '%s')\n"
        "  call BJassAssert(summons == 0, \"nothing while it lives\")\n"
        "  call %s\n"
        "  call BJassAssert(summons == %u, \"inside the call\")\n"
        "endfunction\n", ability, death, (unsigned)count);
    T_ASSERT(run_test_jass(script));
    T_ASSERT(!jass_rterror_pending(level.vm));
    uint32_t units = 0;
    edict_t const *spots[4] = { NULL };
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == FS_SLKKey("hpea")) {
        if (units < 4) spots[units] = unit;
        units++;
        T_FEQ(unit->facing, 200.0f * (float)M_PI / 180.0f, 0.01f);
        T_FEQ(unit->health.value, unit->health.max_value, 0.01f);
        T_NULL(unit_findstatus(unit, FS_SLKKey("BTLF")));
        /* Beside the body, not on it: the fixture's Footman takes a single cell. */
        T_ASSERT(Vector2_distance(&unit->s.origin2, &MAKE(vec2_t, 0.0f, 0.0f)) >= 16.0f);
        T_ASSERT(Vector2_distance(&unit->s.origin2, &MAKE(vec2_t, 0.0f, 0.0f)) < 200.0f);
    }
    T_EQ(units, count);
    if (units > 1) T_ASSERT(Vector2_distance(&spots[0]->s.origin2, &spots[1]->s.origin2) >= 16.0f);
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_death_spawns, a_carrier_s_death_brings_its_brood) {
    dsp_check("Assp", 3, "KillUnit(body)");
    dsp_check("Aspy", 2, "SetWidgetLife(body, 0)");
    dsp_check("Asod", 1, "KillUnit(body)");
}

/* Only a death: a carrier a script removes leaves none. */
TEST(wc3_death_spawns, a_removed_carrier_leaves_none) { dsp_check("Assp", 0, "RemoveUnit(body)"); }
#endif
