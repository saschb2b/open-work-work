#ifdef BZ_TESTS

#include "t_utils.h"

/* Model an altar's stock three tiers with fixture heroes and halls available in both data editions. */
static char const altar_history_profiles[] =
    "C;Y1;X1;K\"id\"\n"
    "C;Y1;X2;K\"Requirescount\"\n"
    "C;Y1;X3;K\"Requires1\"\n"
    "C;Y1;X4;K\"Requires2\"\n"
    "C;Y1;X5;K\"Trains\"\n"
    "C;Y1;X6;K\"Upgrade\"\n"
    "C;Y2;X1;K\"Hpal\"\n"
    "C;Y2;X2;K\"3\"\n"
    "C;Y2;X3;K\"hkee\"\n"
    "C;Y2;X4;K\"hcas\"\n"
    "C;Y3;X1;K\"hbar\"\n"
    "C;Y3;X5;K\"Hpal,hfoo\"\n"
    "C;Y4;X1;K\"hkee\"\n"
    "C;Y4;X6;K\"hcas\"\n"
    "E\n";

static char const altar_history_script[] =
    "globals\n"
    "  unit living = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function remove_hero takes nothing returns nothing\n"
    "  local unit u = CreateUnit(Player(0), 'Hblm', 256.0, 0.0, 0.0)\n"
    "  call RemoveUnit(u)\n"
    "  call RemoveUnit(u)\n"
    "endfunction\n"
    "function create_living takes nothing returns nothing\n"
    "  set living = CreateUnit(Player(0), 'Hblm', 256.0, 0.0, 0.0)\n"
    "endfunction\n"
    "function remove_living takes nothing returns nothing\n"
    "  call RemoveUnit(living)\n"
    "endfunction\n"
    "function remove_worker takes nothing returns nothing\n"
    "  call RemoveUnit(CreateUnit(Player(0), 'hpea', 256.0, 0.0, 0.0))\n"
    "endfunction\n";

static uint32_t const altar_history_hero = MAKEFOURCC('H','p','a','l');

static void altar_history_expect(edict_t *altar, buildCommandState_t state, cstring_t reason, cstring_t tooltip) {
    char text[128];
    requirementNote_t const note = { .out = text, .size = sizeof(text), .list = true };
    gameClient_t *owner = &game.clients[altar->s.player];

    T_EQ(G_GetTrainCommandState(owner, altar, altar_history_hero, text, sizeof(text)), state);
    T_STREQ(text, reason);
    T_EQ(G_UnmetRequirements(owner, altar_history_hero, 0, &note), *tooltip != '\0');
    T_STREQ(text, tooltip);
}

TEST(wc3_altar_hero_history, removal_preserves_training_tier_through_save_load) {
    static char const names[] = "[hkee]\nName=Keep\n[hcas]\nName=Castle\n";
    cstring_t path = Test_TempPath("wc3-altar-hero-history.sav");
    gameClient_t *owner = &game.clients[0];
    edict_t *altar, *other_altar;
    uint32_t altar_number;
    slkTestData_t *profiles = parse_slk_string(altar_history_profiles);
    slkTestData_t *old_profiles = G_SetProfileRows(profiles);

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(altar_history_script));
    T_ASSERT(G_TestPushAbilityConfig(names));
    level.started = level.scriptsStarted = true;
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 30;
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 30;
    altar = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    altar_number = altar->s.number;
    other_altar = alloc_test_unit(MAKEFOURCC('h','b','a','r'), -256, 0);
    other_altar->s.player = 1;

    jass_callbyname(level.vm, "remove_worker", false);
    G_DeferFreeEdict(alloc_test_unit(MAKEFOURCC('H','b','l','m'), -384, 0));
    G_RunFrame();
    altar_history_expect(altar, BUILD_COMMAND_AVAILABLE, "", "");

    jass_callbyname(level.vm, "remove_hero", false);
    G_RunFrame();
    T_EQ(G_GetPlayerTechCountValue(owner, MAKEFOURCC('H','b','l','m')), 0);
    altar_history_expect(altar, BUILD_COMMAND_DISABLED, "Requires Keep", "|n - Keep");
    altar_history_expect(other_altar, BUILD_COMMAND_AVAILABLE, "", "");
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 0;
    owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    T_EQ(G_GetTrainCommandState(owner, altar, MAKEFOURCC('h','f','o','o'), NULL, 0), BUILD_COMMAND_UNAFFORDABLE);
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 30;

    T_ASSERT(WriteGame(path));
    owner->jass = (playerScript_t){ .handicap = 1.0f, .handicap_xp = 1.0f };
    T_ASSERT(ReadGame(path));
    remove(path);
    altar = &g_edicts[altar_number];
    altar_history_expect(altar, BUILD_COMMAND_DISABLED, "Requires Keep", "|n - Keep");

    alloc_test_unit(MAKEFOURCC('h','k','e','e'), -128, 0);
    altar_history_expect(altar, BUILD_COMMAND_AVAILABLE, "", "");
    jass_callbyname(level.vm, "create_living", false);
    G_RunFrame();
    altar_history_expect(altar, BUILD_COMMAND_DISABLED, "Requires Castle", "|n - Castle");
    jass_callbyname(level.vm, "remove_living", false);
    jass_callbyname(level.vm, "remove_hero", false);
    jass_callbyname(level.vm, "remove_hero", false);
    G_RunFrame();
    altar_history_expect(altar, BUILD_COMMAND_DISABLED, "Requires Castle", "|n - Castle");

    alloc_test_unit(MAKEFOURCC('h','c','a','s'), -384, 0);
    /* A full removal history still leaves room for a living hero. */
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('H','E','R','O'), 1);
    altar_history_expect(altar, BUILD_COMMAND_AVAILABLE, "", "");
    jass_callbyname(level.vm, "create_living", false);
    G_RunFrame();
    altar_history_expect(altar, BUILD_COMMAND_DISABLED, "Maximum of 1 Heroes reached.", "");

    G_TestPopAbilityConfig();
    G_SetProfileRows(old_profiles);
    free_slk_rows(profiles);
}

#endif
