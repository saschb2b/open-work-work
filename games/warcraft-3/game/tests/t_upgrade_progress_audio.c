#ifdef BZ_TESTS
#include "t_utils.h"

enum {
    UPA_HALL = MAKEFOURCC('h','t','o','w'),
    UPA_KEEP = MAKEFOURCC('h','k','e','e'),
    UPA_SMITH = MAKEFOURCC('h','b','l','a'),
    UPA_BARRACKS = MAKEFOURCC('h','b','a','r'),
    UPA_FOOTMAN = MAKEFOURCC('h','f','o','o'),
    UPA_MELEE = MAKEFOURCC('R','h','m','e'),
    UPA_HUMAN_CUE = 41,
    UPA_ORC_CUE,
    UPA_RESEARCH_CUE,
};

static cstring_t const upa_tables[] = { "UnitBalance", "UnitUI", "UISounds", "UpgradeData" };
static cstring_t const upa_sheets[] = {
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\n"
    "C;X4;K\"realHP\"\nC;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;Y2;X1;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\n"
    "C;Y3;X1;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K2000\nC;X5;K140\nC;X6;K1\n"
    "C;Y4;X1;K\"hfoo\"\nC;X2;K135\nC;X4;K420\nC;X5;K20\nE\n",
    "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;Y2;X1;K\"htow\"\nC;X2;K1\nC;X3;K\"TestUI\\Models\\ui_panel.mdx\"\n"
    "C;Y3;X1;K\"hkee\"\nC;X2;K1\nC;X3;K\"TestUI\\Models\\ui_panel.mdx\"\n"
    "C;Y4;X1;K\"hfoo\"\nC;X3;K\"TestUI\\Models\\ui_panel.mdx\"\nE\n",
    "C;Y1;X1;K\"SoundLabel\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"TestHumanUpgrade\"\nC;X2;K\"human-upgrade.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\n"
    "C;Y3;X1;K\"TestOrcUpgrade\"\nC;X2;K\"orc-upgrade.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\n"
    "C;Y4;X1;K\"TestResearch\"\nC;X2;K\"research.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\nE\n",
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"class\"\nC;X3;K\"maxlevel\"\n"
    "C;X4;K\"goldbase\"\nC;X5;K\"lumberbase\"\nC;X6;K\"timebase\"\n"
    "C;Y2;X1;K\"Rhme\"\nC;X2;K\"melee\"\nC;X3;K3\nC;X4;K100\nC;X5;K50\nC;X6;K60\nE\n",
};

static char const upa_script[] =
    "function Begin takes unit hall returns boolean\n"
    "    return IssueImmediateOrderById(hall, 'hkee')\n"
    "endfunction\n"
    "function IsOrderClear takes unit hall returns boolean\n"
    "    return GetUnitCurrentOrder(hall) == 0\n"
    "endfunction\n"
    "function Progress takes unit hall, integer percent returns nothing\n"
    "    call UnitSetUpgradeProgress(hall, percent)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static unsigned upa_sounds[2][3];
static unsigned upa_broadcasts;

typedef struct {
    slkTestData_t *rows[4], *previous[4];
    stbIniCache_t theme;
    gameTestMedia_t media;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
} upgradeAudioFixture_t;

static int upa_sound_index(cstring_t path, cstring_t alias) {
    if (!strcmp(alias, "TestHumanUpgrade#0")) return UPA_HUMAN_CUE;
    if (!strcmp(alias, "TestOrcUpgrade#0")) return UPA_ORC_CUE;
    if (!strcmp(alias, "TestResearch#0")) return UPA_RESEARCH_CUE;
    return 0;
}

static void upa_emit(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                     float offset, soundPolicy_t const *policy) {
    if (index < UPA_HUMAN_CUE || index > UPA_RESEARCH_CUE) return;
    if (!(channel & CHAN_OWNER) || !(channel & CHAN_RELIABLE) || !ent) {
        upa_broadcasts++;
        return;
    }
    uint32_t const owner = ent->client ? ent->client->ps.number : ent->s.player;
    if (owner < 2) upa_sounds[owner][index - UPA_HUMAN_CUE]++;
}

static void upa_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void upa_unicast(edict_t *ent) { (void)ent; }

static upgradeAudioFixture_t upa_setup(void) {
    upgradeAudioFixture_t fixture = {
        .theme = game.config.theme, .media = game_test_media, .write = gi.Write, .unicast = gi.unicast,
    };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 4) {
        fixture.rows[i] = parse_slk_string(upa_sheets[i]);
        fixture.previous[i] = G_SetSLKRows(upa_tables[i], fixture.rows[i]);
    }
    game.config.theme = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.theme,
        "[Human]\nUpgradeComplete=TestHumanUpgrade\nResearchComplete=TestResearch\n"
        "[Orc]\nUpgradeComplete=TestOrcUpgrade\n"));
    g_edicts[0].client->ps.race = kPlayerRaceHuman;
    g_edicts[1].client->ps.race = kPlayerRaceOrc;
    FOR_LOOP(i, 2) {
        g_edicts[i].client->connected = true;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    }
    game_test_media.SoundIndexAlias = upa_sound_index;
    game_test_media.SoundPolicy = upa_emit;
    gi.Write = upa_write;
    gi.unicast = upa_unicast;
    memset(upa_sounds, 0, sizeof(upa_sounds));
    upa_broadcasts = 0;
    return fixture;
}

static void upa_restore(upgradeAudioFixture_t fixture) {
    reset_entities();
    FOR_LOOP(i, 4) {
        G_SetSLKRows(upa_tables[i], fixture.previous[i]);
        free_slk_rows(fixture.rows[i]);
    }
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = fixture.theme;
    game_test_media = fixture.media;
    gi.Write = fixture.write;
    gi.unicast = fixture.unicast;
}

static edict_t *upa_building(uint32_t type, uint32_t owner, float x) {
    edict_t *building = alloc_test_unit(type, x, 0);
    building->s.player = owner;
    building->s.flags |= EF_BUILDING;
    building->runtime.flags |= UNIT_BALANCE_BUILDING;
    building->targtype = TARG_STRUCTURE;
    building->stand = unit_stand;
    return building;
}

static void upa_progress(edict_t *building, int32_t percent) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "Progress"));
    jass_pushlighthandle(level.vm, building, "unit");
    jass_pushinteger(level.vm, percent);
    jass_call(level.vm, 2);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void upa_call_unit(cstring_t name, edict_t *building) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, name));
    jass_pushlighthandle(level.vm, building, "unit");
    jass_call(level.vm, 1);
}

TEST(wc3_upgrade_progress_audio, scripted_keep_completion_and_owner_cue) {
    static UnitProfile_t const profile = { .upgrade = "hkee" };
    upgradeAudioFixture_t fixture = upa_setup();
    edict_t *hall = upa_building(UPA_HALL, 0, 0);
    hall->data.UnitProfile = &profile;
    T_ASSERT(run_test_jass(upa_script));
    upa_call_unit("Begin", hall);
    T_ASSERT(jass_popboolean(level.vm));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 4680);
    upa_call_unit("IsOrderClear", hall);
    T_ASSERT(jass_popboolean(level.vm));
    T_EQ(G_GetIssuedOrderId(hall), UPA_KEEP);
    T_EQ(G_GetCurrentOrderId(hall), 0u); /* it ends once its triggers have run (order-event-purse.j) */
    upa_progress(hall, 100);
    T_EQ(hall->class_id, UPA_KEEP);
    upa_progress(hall, 100);
    T_EQ(hall->class_id, UPA_KEEP);
    G_RunEntities();
    G_RunEntities();
    T_EQ(upa_sounds[0][0], 1u);
    T_EQ(upa_sounds[1][0], 0u);
    T_EQ(upa_broadcasts, 0u);
    upa_restore(fixture);
}

TEST(wc3_upgrade_progress_audio, research_and_training_hide_the_current_order_but_keep_their_timers) {
    static UnitProfile_t const smith_profile = { .researches = "Rhme" };
    static UnitProfile_t const barracks_profile = { .trains = "hfoo" };
    upgradeAudioFixture_t fixture = upa_setup();
    edict_t *smith = upa_building(UPA_SMITH, 0, 0);
    edict_t *barracks = upa_building(UPA_BARRACKS, 0, 400);
    smith->data.UnitProfile = &smith_profile;
    barracks->data.UnitProfile = &barracks_profile;
    T_ASSERT(run_test_jass(upa_script));
    T_ASSERT(G_IssueImmediateOrderById(smith, UPA_MELEE));
    T_ASSERT(G_IssueImmediateOrderById(barracks, UPA_FOOTMAN));
    T_EQ(G_GetIssuedOrderId(smith), UPA_MELEE);
    T_EQ(G_GetIssuedOrderId(barracks), UPA_FOOTMAN);
    T_EQ(G_ScriptCurrentOrderId(smith), 0u);
    T_EQ(G_ScriptCurrentOrderId(barracks), 0u);
    edict_t *research = smith->build;
    edict_t *trainee = barracks->build;
    upa_progress(smith, 100);
    upa_progress(barracks, 100);
    T_ASSERT(smith->build == research);
    T_ASSERT(barracks->build == trainee);
    if (research && G_GetResearch(research)) T_FEQ(G_GetResearch(research)->progress, 0.0f, .001f);
    T_EQ(upa_sounds[0][2], 0u);
    upa_restore(fixture);
}

TEST(wc3_upgrade_progress_audio, progress_bounds_pause_and_cancel_use_the_normal_upgrade_lifecycle) {
    static UnitProfile_t const profile = { .upgrade = "hkee" };
    upgradeAudioFixture_t fixture = upa_setup();
    edict_t *near_finish = upa_building(UPA_HALL, 0, 0);
    edict_t *canceled = upa_building(UPA_HALL, 0, 400);
    edict_t *paused = upa_building(UPA_HALL, 0, 800);
    edict_t *negative = upa_building(UPA_HALL, 0, 1200);
    edict_t *halls[] = { near_finish, canceled, paused, negative };
    T_ASSERT(run_test_jass(upa_script));
    FOR_LOOP(i, 4) {
        halls[i]->data.UnitProfile = &profile;
        T_ASSERT(G_StartBuildingUpgrade(halls[i], UPA_KEEP));
    }

    upa_progress(near_finish, 99);
    T_EQ(near_finish->class_id, UPA_HALL);
    FOR_LOOP(i, 13) {
        level.time += FRAMETIME;
        G_RunBuildingUpgradeFrame(near_finish);
    }
    T_EQ(near_finish->class_id, UPA_HALL);
    level.time += FRAMETIME;
    G_RunBuildingUpgradeFrame(near_finish);
    T_EQ(near_finish->class_id, UPA_KEEP);

    upa_progress(canceled, 99);
    upa_progress(canceled, 0);
    T_FEQ(G_GetResearch(canceled)->progress, 0.0f, .001f);
    T_ASSERT(G_CancelBuildingUpgrade(canceled));
    upa_progress(canceled, 100);
    T_EQ(canceled->class_id, UPA_HALL);
    T_ASSERT(!canceled->sound || !canceled->sound->owner_pending);

    G_PauseUnit(paused, true);
    upa_progress(paused, 101);
    T_EQ(paused->class_id, UPA_HALL);
    G_PauseUnit(paused, false);
    T_EQ(paused->class_id, UPA_HALL);
    level.time += FRAMETIME;
    G_RunBuildingUpgradeFrame(paused);
    T_EQ(paused->class_id, UPA_KEEP);

    upa_progress(negative, -5);
    T_EQ(negative->class_id, UPA_KEEP);
    upa_restore(fixture);
}

TEST(wc3_upgrade_progress_audio, natural_completion_uses_the_other_owners_skin_and_research_keeps_its_cue) {
    static UnitProfile_t const hall_profile = { .upgrade = "hkee" };
    static UnitProfile_t const smith_profile = { .researches = "Rhme" };
    upgradeAudioFixture_t fixture = upa_setup();
    edict_t *hall = upa_building(UPA_HALL, 1, 0);
    edict_t *smith = upa_building(UPA_SMITH, 0, 400);
    hall->data.UnitProfile = &hall_profile;
    smith->data.UnitProfile = &smith_profile;
    T_ASSERT(G_StartBuildingUpgrade(hall, UPA_KEEP));
    T_ASSERT(G_QueueResearch(smith, UPA_MELEE));
    G_GetResearch(hall)->progress = 140.0f - FRAMETIME / 1000.0f;
    G_GetResearch(smith->build)->progress = 60.0f - FRAMETIME / 1000.0f;
    level.time += FRAMETIME;
    G_RunBuildingUpgradeFrame(hall);
    T_NOT_NULL(smith->currentmove);
    if (smith->currentmove && smith->currentmove->think) smith->currentmove->think(smith);
    G_RunEntities();
    G_RunEntities();
    T_EQ(hall->class_id, UPA_KEEP);
    T_EQ(upa_sounds[0][1], 0u);
    T_EQ(upa_sounds[1][1], 1u);
    T_EQ(upa_sounds[0][2], 1u);
    T_EQ(upa_sounds[1][2], 0u);
    T_EQ(upa_broadcasts, 0u);
    upa_restore(fixture);
}
#endif
