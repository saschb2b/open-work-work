#ifdef BZ_TESTS

#include "t_utils.h"

/* #1890, morph-mana-fractions.j. One and two ranks give the same 3:2 and 2:1
 * ratios as the Walker probe. Use a smaller pool so a fixed step cannot pass. */
#define MML_UPGRADE MAKEFOURCC('R','e','d','c')
#define MML_DRUID MAKEFOURCC('e','d','o','c')
#define MML_BEAR MAKEFOURCC('e','d','c','m')

static char const mml_ui[] =
    "ID;PWXL;N;E\nB;X2;Y5;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"edoc\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;X1;Y3;K\"edcm\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;X1;Y4;K\"ospw\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;X1;Y5;K\"ospm\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const mml_balance[] =
    "ID;PWXL;N;E\nB;X5;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"realHP\"\nC;X3;K\"realM\"\nC;X4;K\"upgrades\"\nC;X5;K\"regenMana\"\n"
    "C;X1;Y2;K\"edoc\"\nC;X2;K430\nC;X3;K200\nC;X4;K\"Redc\"\nC;X5;K1.3\n"
    "C;X1;Y3;K\"edcm\"\nC;X2;K960\nC;X3;K200\nC;X4;K\"Redc\"\nC;X5;K0.9\nE\n";
static char const mml_upgrade[] =
    "ID;PWXL;N;E\nB;X5;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"effect1\"\nC;X4;K\"base1\"\nC;X5;K\"mod1\"\n"
    "C;X1;Y2;K\"Redc\"\nC;X2;K2\nC;X3;K\"rmnx\"\nC;X4;K100\nC;X5;K100\nE\n";
static char const mml_spell[] =
    "ID;PWXL;N;E\nB;X6;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"DataA1\"\nC;X6;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K1.45\nC;X5;K\"edoc\"\nC;X6;K\"edcm\"\n"
    "C;X1;Y3;K\"Aetf\"\nC;X2;K\"Aetf\"\nC;X3;K1\nC;X4;K0.7\nC;X5;K\"ospw\"\nC;X6;K\"ospm\"\n"
    "C;X1;Y4;K\"Acpf\"\nC;X2;K\"Acpf\"\nC;X3;K1\nC;X4;K0.7\nC;X5;K\"ospm\"\nC;X6;K\"ospw\"\nE\n";
static char const *const mml_names[] = { "UnitUI", "UnitBalance", "UpgradeData", "AbilityData" };
static char const *const mml_data[] = { mml_ui, mml_balance, mml_upgrade, mml_spell };

typedef struct {
    slkTestData_t *rows[4], *old[4];
    playerTechState_t tech[MAX_PLAYER_TECH_STATE];
} mmlFixture_t;

static edict_t *mml_begin(mmlFixture_t *fix, int rank) {
    gameClient_t *owner = &game.clients[0];
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 4) {
        fix->rows[i] = parse_slk_string(mml_data[i]);
        fix->old[i] = G_SetSLKRows(mml_names[i], fix->rows[i]);
    }
    memcpy(fix->tech, owner->tech, sizeof(fix->tech));
    memset(owner->tech, 0, sizeof(owner->tech));
    owner->ps.number = 0;
    G_SetPlayerTechMaxAllowed(owner, MML_UPGRADE, 2);
    G_SetPlayerTechResearched(owner, MML_UPGRADE, rank);
    edict_t *unit = alloc_test_unit(MML_DRUID, 0, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = 0;
    SP_SpawnUnit(unit);
    return unit;
}

static void mml_end(mmlFixture_t *fix) {
    reset_entities();
    memcpy(game.clients[0].tech, fix->tech, sizeof(fix->tech));
    FOR_LOOP(i, 4) {
        G_SetSLKRows(mml_names[i], fix->old[i]);
        free_slk_rows(fix->rows[i]);
    }
}

static void mml_turn(edict_t *unit, float before, float after) {
    float const max = unit->mana.max_value;
    unit->mana.value = before;
    T_ASSERT(G_TransformUnitType(unit, unit->class_id == MML_DRUID ? MML_BEAR : MML_DRUID));
    T_FEQ(unit->mana.max_value, max, 0.001f);
    T_FEQ(unit->mana.value, after, 0.001f);
}

TEST(wc3_morph_mana_landing, master_training_rounds_through_the_untrained_pool_both_ways) {
    mmlFixture_t fix;
    edict_t *unit = mml_begin(&fix, 2);
    T_FEQ(unit->mana.max_value, 400, 0.001f);
    mml_turn(unit, 48.93f, 48);
    mml_turn(unit, 49.18f, 50);
    mml_turn(unit, 0.74f, 0);
    mml_turn(unit, 1.51f, 2);
    mml_turn(unit, 399.8f, 400);
    mml_turn(unit, 401.25f, 401.25f); /* Siphon overcharge is still proportional. */
    mml_end(&fix);
}

TEST(wc3_morph_mana_landing, adept_training_rounds_each_change_of_maximum) {
    mmlFixture_t fix;
    edict_t *unit = mml_begin(&fix, 1);
    T_FEQ(unit->mana.max_value, 300, 0.001f);
    mml_turn(unit, 48.64f, 48);
    mml_turn(unit, 48.89f, 50);
    mml_turn(unit, 50.39f, 51);
    mml_turn(unit, 51.89f, 53);
    mml_end(&fix);
}

TEST(wc3_morph_mana_landing, no_training_preserves_fractional_mana) {
    mmlFixture_t fix;
    edict_t *unit = mml_begin(&fix, 0);
    mml_turn(unit, 48.64f, 48.64f);
    mml_turn(unit, 49.18f, 49.18f);
    mml_end(&fix);
}

static char const mml_events[] =
    "globals\n"
    "    integer effects = 0\n"
    "endglobals\n"
    "function effect takes nothing returns nothing\n"
    "    set effects = effects + 1\n"
    "endfunction\n"
    "function checkCount takes nothing returns nothing\n"
    "    call BJassAssert(effects == 1, \"Walker effects \" + I2S(effects))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "    local trigger t = CreateTrigger()\n"
    "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)\n"
    "    call TriggerAddAction(t, function effect)\n"
    "endfunction\n";

static void mml_walker(uint32_t from, uint32_t to, cstring_t order) {
    static UnitAbilities_t const abilities = { .abilList = "Acpf" };
    mmlFixture_t fix;
    edict_t *unit = mml_begin(&fix, 2);
    unit->class_id = unit->s.class_id = from;
    unit->data.UnitAbilities = &abilities;
    T_ASSERT(G_TestPushAbilityConfig("[Aetf]\nOrder=uncorporealform\n[Acpf]\nOrder=corporealform\n"));
    T_ASSERT(run_test_jass_reforged(mml_events));
    level.time = 200;
    T_ASSERT(unit_issueimmediateorder(unit, order));
    G_RunEventsNow();
    jass_callbyname(level.vm, "checkCount", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    while (level.time < 900) {
        G_RunEntities();
        T_EQ(unit->class_id, from);
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
    }
    T_EQ(unit->class_id, to);
    G_TestPopAbilityConfig();
    mml_end(&fix);
}

/* Give each direction its own VM and trigger registrations. */
TEST(wc3_morph_mana_landing, ethereal_form_publishes_one_effect_then_holds) {
    mml_walker(FS_SLKKey("ospw"), FS_SLKKey("ospm"), "uncorporealform");
}

TEST(wc3_morph_mana_landing, corporeal_form_publishes_one_effect_then_holds) {
    mml_walker(FS_SLKKey("ospm"), FS_SLKKey("ospw"), "corporealform");
}

TEST(wc3_morph_mana_landing, only_time_before_the_turn_counts_toward_rounding) {
    static UnitAbilities_t const abilities = { .abilList = "Abrf" };
    mmlFixture_t fix;
    edict_t *unit = mml_begin(&fix, 2);
    T_ASSERT(G_TestPushAbilityConfig("[Abrf]\nOrder=bearform\nUnorder=unbearform\n"));
    unit->data.UnitAbilities = &abilities;
    unit->mana.value = 100;
    level.time = 1000;
    T_ASSERT(unit_issueimmediateorder(unit, "bearform"));
    while (level.time < 2400) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        if (level.time == 2400) unit->mana.value = 48.9f;
        G_RunEntities();
    }
    T_EQ(unit->class_id, MML_DRUID);
    level.time += FRAMETIME;
    level.framenum++;
    G_RunTimers();
    T_EQ(unit->class_id, MML_BEAR);
    /* At 2450 ms, 48.9 + 1.3 * 0.05 rounds down. A full frame would round up. */
    T_FEQ(unit->mana.value, 48.0f + 0.9f * 0.05f, 0.001f);
    G_RunEntities();
    T_FEQ(unit->mana.value, 48.0f + 0.9f * 0.15f, 0.001f);
    G_TestPopAbilityConfig();
    mml_end(&fix);
}

#endif
