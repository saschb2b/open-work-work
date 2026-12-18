#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "t_utils.h"
#include "t_training_io.h"

#define CB_ID(a, b, c, d) MAKEFOURCC(a, b, c, d)
void build_build(edict_t *ent);
void build_menu_selectlocation(edict_t *ent, uint32_t building_id);

/* Retail 1.29.2 measurements (issue #2786; builder-mech.w3x, builder-cards.w3x, builder-edge.w3x):
 * 1. Any builder with non-empty Builds (ubui) — including creeps, other, commoner, demon, naga, critters —
 *    gets one CmdBuild button and owns all six build rawcodes (AHbu/AObu/AUbu/AEbu/AGbu/ANbu) at level 1.
 * 2. Explicit A?bu entries (or custom w3a copies) in uabi never add a second Build button, never override the
 *    race-selected Build button's icon/position, and never create a Build button when ubui is empty.
 * 3. When SetPlayerTechMaxAllowed caps every ubui entry to 0, CmdBuild stays visible on the main command card
 *    and opens an empty build submenu.
 * 4. UnitRemoveAbility with any of the six A?bu codes removes the innate build ability (all six drop to 0,
 *    CmdBuild hides, IssueBuildOrderById fails), and UnitAddAbility cannot re-add it.
 * 5. UnitData.race alone picks the construction style (never uabi AGbu/AHbu/etc.): non-melee races
 *    (creeps/other/commoner/demon/naga/critters) construct worker-inside autonomously without consuming the
 *    worker even on Ancients, and release the worker with 75% refund on cancel. */

static char const cb_balance_slk[] =
    "ID;PWXL;N;E\nB;X13;Y7;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"spd\"\nC;X4;K\"isbldg\"\nC;X5;K\"collision\"\n"
    "C;X6;K\"type\"\nC;X7;K\"preventPlace\"\nC;X8;K\"requirePlace\"\nC;X9;K\"tilesets\"\nC;X10;K\"nbrandom\"\n"
    "C;X11;K\"bldtm\"\nC;X12;K\"goldcost\"\nC;X13;K\"lumbercost\"\n"
    "C;X1;Y2;K\"ngsp\"\nC;X2;K100\nC;X3;K270\nC;X4;K0\nC;X5;K16\nC;X6;K\"\"\n"
    "C;X7;K\"\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K20\nC;X12;K250\nC;X13;K50\n"
    "C;X1;Y3;K\"hhou\"\nC;X2;K500\nC;X3;K0\nC;X4;K1\nC;X5;K72\nC;X6;K\"Mechanical\"\n"
    "C;X7;K\"unbuildable\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K2\nC;X12;K100\nC;X13;K0\n"
    "C;X1;Y4;K\"ugrv\"\nC;X2;K500\nC;X3;K0\nC;X4;K1\nC;X5;K72\nC;X6;K\"undead,Mechanical\"\n"
    "C;X7;K\"unbuildable\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K2\nC;X12;K100\nC;X13;K0\n"
    "C;X1;Y5;K\"etol\"\nC;X2;K1300\nC;X3;K0\nC;X4;K1\nC;X5;K72\nC;X6;K\"Ancient,Mechanical\"\n"
    "C;X7;K\"unbuildable\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K2\nC;X12;K100\nC;X13;K0\n"
    "C;X1;Y6;K\"hfoo\"\nC;X2;K420\nC;X3;K270\nC;X4;K0\nC;X5;K31\nC;X6;K\"\"\n"
    "C;X7;K\"\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K20\nC;X12;K135\nC;X13;K0\n"
    "C;X1;Y7;K\"hpea\"\nC;X2;K220\nC;X3;K190\nC;X4;K0\nC;X5;K16\nC;X6;K\"Peon\"\n"
    "C;X7;K\"\"\nC;X8;K\"\"\nC;X9;K\"*\"\nC;X10;K0\nC;X11;K15\nC;X12;K75\nC;X13;K0\nE\n";

static char const cb_data_slk[] =
    "ID;PWXL;N;E\nB;X7;Y7;D0\n"
    "C;X1;Y1;K\"unitID\"\nC;X2;K\"movetp\"\nC;X3;K\"turnRate\"\nC;X4;K\"pathTex\"\nC;X5;K\"race\"\nC;X6;K\"targType\"\nC;X7;K\"propWin\"\n"
    "C;X1;Y2;K\"ngsp\"\nC;X2;K\"foot\"\nC;X3;K0.5\nC;X4;K\"_\"\nC;X5;K\"creeps\"\nC;X6;K\"ground\"\nC;X7;K60\n"
    "C;X1;Y3;K\"hhou\"\nC;X2;K\"_\"\nC;X3;K0\nC;X4;K\"_\"\nC;X5;K\"human\"\nC;X6;K\"structure\"\nC;X7;K60\n"
    "C;X1;Y4;K\"ugrv\"\nC;X2;K\"_\"\nC;X3;K0\nC;X4;K\"_\"\nC;X5;K\"undead\"\nC;X6;K\"structure\"\nC;X7;K60\n"
    "C;X1;Y5;K\"etol\"\nC;X2;K\"_\"\nC;X3;K0\nC;X4;K\"_\"\nC;X5;K\"nightelf\"\nC;X6;K\"structure\"\nC;X7;K60\n"
    "C;X1;Y6;K\"hfoo\"\nC;X2;K\"foot\"\nC;X3;K0.6\nC;X4;K\"_\"\nC;X5;K\"human\"\nC;X6;K\"ground\"\nC;X7;K60\n"
    "C;X1;Y7;K\"hpea\"\nC;X2;K\"foot\"\nC;X3;K0.6\nC;X4;K\"_\"\nC;X5;K\"human\"\nC;X6;K\"ground\"\nC;X7;K60\nE\n";

static char const cb_ui_slk[] =
    "ID;PWXL;N;E\nB;X2;Y7;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"ngsp\"\nC;X2;K\"units\\\\creeps\\\\GoblinSapper\\\\GoblinSapper\"\n"
    "C;X1;Y3;K\"hhou\"\nC;X2;K\"buildings\\\\human\\\\Farm\\\\Farm\"\n"
    "C;X1;Y4;K\"ugrv\"\nC;X2;K\"buildings\\\\undead\\\\Graveyard\\\\Graveyard\"\n"
    "C;X1;Y5;K\"etol\"\nC;X2;K\"buildings\\\\nightelf\\\\TreeOfLife\\\\TreeOfLife\"\n"
    "C;X1;Y6;K\"hfoo\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
    "C;X1;Y7;K\"hpea\"\nC;X2;K\"units\\\\human\\\\Peasant\\\\Peasant\"\nE\n";

static char const cb_profile_slk[] =
    "ID;PWXL;N;E\nB;X5;Y7;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Art\"\nC;X3;K\"Tip\"\nC;X4;K\"Buttonpos\"\nC;X5;K\"Builds\"\n"
    "C;X1;Y2;K\"ngsp\"\nC;X2;K\"TestUI\\\\Textures\\\\solid_white.blp\"\nC;X3;K\"Juizer\"\nC;X4;K\"0,0\"\nC;X5;K\"\"\n"
    "C;X1;Y3;K\"hhou\"\nC;X2;K\"TestUI\\\\Textures\\\\solid_white.blp\"\nC;X3;K\"Build Farm\"\nC;X4;K\"0,0\"\nC;X5;K\"\"\n"
    "C;X1;Y4;K\"ugrv\"\nC;X2;K\"TestUI\\\\Textures\\\\solid_white.blp\"\nC;X3;K\"Build Brick\"\nC;X4;K\"1,0\"\nC;X5;K\"\"\n"
    "C;X1;Y5;K\"etol\"\nC;X2;K\"TestUI\\\\Textures\\\\solid_white.blp\"\nC;X3;K\"Build Tree\"\nC;X4;K\"2,0\"\nC;X5;K\"\"\n"
    "C;X1;Y6;K\"hfoo\"\nC;X2;K\"TestUI\\\\Textures\\\\solid_white.blp\"\nC;X3;K\"Footman\"\nC;X4;K\"0,0\"\nC;X5;K\"\"\n"
    "C;X1;Y7;K\"hpea\"\nC;X2;K\"TestUI\\\\Textures\\\\solid_white.blp\"\nC;X3;K\"Peasant\"\nC;X4;K\"0,0\"\nC;X5;K\"hhou\"\nE\n";

static char const cb_abil_slk[] =
    "ID;PWXL;N;E\nB;X2;Y9;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\n"
    "C;X1;Y2;K\"AHbu\"\nC;X2;K\"AHbu\"\n"
    "C;X1;Y3;K\"AObu\"\nC;X2;K\"AObu\"\n"
    "C;X1;Y4;K\"AUbu\"\nC;X2;K\"AUbu\"\n"
    "C;X1;Y5;K\"AEbu\"\nC;X2;K\"AEbu\"\n"
    "C;X1;Y6;K\"AGbu\"\nC;X2;K\"AGbu\"\n"
    "C;X1;Y7;K\"ANbu\"\nC;X2;K\"ANbu\"\n"
    "C;X1;Y8;K\"A0NB\"\nC;X2;K\"ANbu\"\n"
    "C;X1;Y9;K\"Ahrp\"\nC;X2;K\"Arep\"\nE\n";

static char const cb_abil_cfg[] =
    "[ANbu]\nArt=TestUI\\Textures\\gather.blp\nButtonpos=0,2\nTip=Build (Neutral)\n"
    "[AHbu]\nArt=TestUI\\Textures\\gather.blp\nButtonpos=0,2\nTip=Build (Human)\n"
    "[AObu]\nArt=TestUI\\Textures\\gather.blp\nButtonpos=0,2\nTip=Build (Orc)\n"
    "[AGbu]\nArt=TestUI\\Textures\\gather.blp\nButtonpos=0,2\nTip=Build (Naga)\n"
    "[A0NB]\nArt=TestUI\\Textures\\gather.blp\nButtonpos=2,2\nTip=Custom Build\n"
    "[ACcl]\nArt=TestUI\\Textures\\solid_white.blp\nButtonpos=0,2\nTip=Chain Lightning\n"
    "[Asds]\nArt=TestUI\\Textures\\solid_white.blp\nButtonpos=1,2\nTip=Kaboom!\n";

typedef struct {
    slkTestData_t *bal, *dat, *ui, *prof, *abil;
    struct game_import saved_gi;
} cbFixture_t;

static cbFixture_t cb_setup(void) {
    setup_test_world();
    cbFixture_t f = {
        .bal = G_SetSLKRows("UnitBalance", parse_slk_string(cb_balance_slk)),
        .dat = G_SetSLKRows("UnitData", parse_slk_string(cb_data_slk)),
        .ui = G_SetSLKRows("UnitUI", parse_slk_string(cb_ui_slk)),
        .prof = G_SetProfileRows(parse_slk_string(cb_profile_slk)),
        .abil = G_SetSLKRows("AbilityData", parse_slk_string(cb_abil_slk)),
        .saved_gi = training_mute_hud(),
    };
    T_ASSERT(G_TestPushAbilityConfig(cb_abil_cfg));
    game.clients[0].connected = false;
    game.clients[0].ps.number = 0;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return f;
}

static void cb_teardown(cbFixture_t *f) {
    gi = f->saved_gi;
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    free_slk_rows(G_SetSLKRows("AbilityData", f->abil));
    free_slk_rows(G_SetProfileRows(f->prof));
    free_slk_rows(G_SetSLKRows("UnitUI", f->ui));
    free_slk_rows(G_SetSLKRows("UnitData", f->dat));
    free_slk_rows(G_SetSLKRows("UnitBalance", f->bal));
}

static uint32_t cb_count_build_buttons(gameCommandButton_t const *buttons, uint8_t count,
                                       gameCommandButton_t const **cmd_build_out) {
    uint32_t total = 0;
    if (cmd_build_out) *cmd_build_out = NULL;
    FOR_LOOP(i, count) {
        ability_t const *a = FindAbilityForCommand(buttons[i].command);
        if (!strcmp(buttons[i].command, STR_CmdBuild)) {
            if (cmd_build_out) *cmd_build_out = &buttons[i];
            total++;
        } else if (a && a->proc == CAbilityBuild) {
            total++;
        }
    }
    return total;
}

static void cb_step(uint32_t ticks) {
    FOR_LOOP(i, ticks) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Retail 1.29.2 (#2786): explicit A?bu abilities (and custom w3a copies) in uabi never add a second Build button,
 * never replace CmdBuild's art/position, and never show a Build button when ubui is empty. */
TEST(wc3_custom_builder, explicit_build_abilities_never_duplicate_or_show_without_ubui) {
    cbFixture_t f = cb_setup();
    static unitModification_t u_anbu_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "creeps" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
        { .modID = CB_ID('u','a','b','i'), .type = mod_string, .data = "ACcl,Asds,ANbu" },
    };
    static unitModification_t u_custom_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "creeps" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
        { .modID = CB_ID('u','a','b','i'), .type = mod_string, .data = "ACcl,Asds,A0NB" },
    };
    static unitModification_t u_empty_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "creeps" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "" },
        { .modID = CB_ID('u','a','b','i'), .type = mod_string, .data = "ACcl,Asds,ANbu" },
    };
    static unitModification_t u_human_o_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "human" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
        { .modID = CB_ID('u','a','b','i'), .type = mod_string, .data = "AObu" },
    };
    static unitData_t units[] = {
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','1'),
          .numbeOfModifications = 3, .modifications = u_anbu_mods },
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','2'),
          .numbeOfModifications = 3, .modifications = u_custom_mods },
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','3'),
          .numbeOfModifications = 3, .modifications = u_empty_mods },
        { .originalUnitID = CB_ID('h','f','o','o'), .newUnitID = CB_ID('h','0','0','1'),
          .numbeOfModifications = 3, .modifications = u_human_o_mods },
    };
    static mapInfo_t map = { .num_userCreatedUnits = 4, .userCreatedUnits = units };
    gameCommandButton_t buttons[12];
    gameCommandButton_t const *cmd_build = NULL;

    G_SetMapUnitOverrides(&map);

    uint32_t const with_ubui[] = { CB_ID('n','0','0','1'), CB_ID('n','0','0','2'), CB_ID('h','0','0','1') };
    FOR_LOOP(i, 3) {
        edict_t *u = SP_SpawnAtLocation(with_ubui[i], 0, &(vec2_t){ (float)i * 128.0f, 0.0f });
        T_NOT_NULL(u);
        u->stand(u);
        uint8_t const n = G_GetCommandButtons(u, buttons, 12);
        T_EQ(cb_count_build_buttons(buttons, n, &cmd_build), 1u);
        T_NOT_NULL(cmd_build);
        if (cmd_build) T_STREQ(cmd_build->command, STR_CmdBuild);
    }

    edict_t *empty = SP_SpawnAtLocation(CB_ID('n','0','0','3'), 0, &(vec2_t){ 512.0f, 0.0f });
    T_NOT_NULL(empty);
    empty->stand(empty);
    T_ASSERT(!G_UnitHasBuildMenu(empty));
    T_EQ(cb_count_build_buttons(buttons, G_GetCommandButtons(empty, buttons, 12), &cmd_build), 0u);
    T_EQ(G_UnitAbilityLevel(empty, CB_ID('A','N','b','u')), 0u);
    T_EQ(G_UnitAbilityLevel(empty, CB_ID('A','H','b','u')), 0u);

    cb_teardown(&f);
}

/* Retail 1.29.2 (#2786, builder-cards.w3x panel 10): capping every ubui target with SetPlayerTechMaxAllowed(..., 0)
 * leaves CmdBuild visible on the main card and opens an empty build submenu. */
TEST(wc3_custom_builder, build_button_stays_visible_when_all_targets_tech_maxed) {
    cbFixture_t f = cb_setup();
    static unitModification_t u_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "creeps" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
    };
    static unitData_t units[] = {
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','0'),
          .numbeOfModifications = 2, .modifications = u_mods },
    };
    static mapInfo_t map = { .num_userCreatedUnits = 1, .userCreatedUnits = units };
    gameCommandButton_t buttons[12], menu[12];
    gameCommandButton_t const *cmd_build = NULL;

    G_SetMapUnitOverrides(&map);
    edict_t *builder = SP_SpawnAtLocation(CB_ID('n','0','0','0'), 0, &(vec2_t){ 0.0f, 0.0f });
    T_NOT_NULL(builder);
    builder->stand(builder);
    G_SetPlayerTechMaxAllowed(&game.clients[0], CB_ID('h','h','o','u'), 0);

    T_EQ(G_GetBuildCommandState(&game.clients[0], builder, CB_ID('h','h','o','u'), NULL, 0), BUILD_COMMAND_HIDDEN);
    T_ASSERT(G_UnitHasBuildMenu(builder));
    T_EQ(cb_count_build_buttons(buttons, G_GetCommandButtons(builder, buttons, 12), &cmd_build), 1u);
    T_NOT_NULL(cmd_build);
    T_EQ(G_BuildMenuButtons(&game.clients[0], builder, menu, 12), 0u);

    cb_teardown(&f);
}

/* Retail 1.29.2 (#2786, builder-mech.w3x & builder-edge.w3x): any builder with non-empty ubui holds all six build
 * codes at level 1; removing any one removes all six, hides CmdBuild, refuses build orders, and cannot be re-added. */
TEST(wc3_custom_builder, innate_build_ability_levels_and_remove_ability) {
    cbFixture_t f = cb_setup();
    static uint32_t const build_codes[6] = {
        CB_ID('A','H','b','u'), CB_ID('A','O','b','u'), CB_ID('A','U','b','u'),
        CB_ID('A','E','b','u'), CB_ID('A','G','b','u'), CB_ID('A','N','b','u'),
    };
    static unitModification_t u_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "creeps" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
    };
    static unitData_t units[] = {
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','0'),
          .numbeOfModifications = 2, .modifications = u_mods },
    };
    static mapInfo_t map = { .num_userCreatedUnits = 1, .userCreatedUnits = units };
    gameCommandButton_t buttons[12];
    gameCommandButton_t const *cmd_build = NULL;

    G_SetMapUnitOverrides(&map);
    edict_t *a = SP_SpawnAtLocation(CB_ID('n','0','0','0'), 0, &(vec2_t){ 0.0f, 0.0f });
    edict_t *b = SP_SpawnAtLocation(CB_ID('n','0','0','0'), 0, &(vec2_t){ 256.0f, 0.0f });
    T_NOT_NULL(a);
    T_NOT_NULL(b);
    a->stand(a);
    b->stand(b);

    FOR_LOOP(i, 6) T_EQ(G_UnitAbilityLevel(a, build_codes[i]), 1u);

    T_ASSERT(G_ActorRemoveSkill(a, CB_ID('A','N','b','u')));
    T_ASSERT(!G_ActorRemoveSkill(a, CB_ID('A','N','b','u')));
    FOR_LOOP(i, 6) T_EQ(G_UnitAbilityLevel(a, build_codes[i]), 0u);
    T_ASSERT(!G_UnitHasBuildMenu(a));
    T_EQ(cb_count_build_buttons(buttons, G_GetCommandButtons(a, buttons, 12), &cmd_build), 0u);
    T_ASSERT(!G_WorkerCanBuild(a, CB_ID('h','h','o','u')));
    T_ASSERT(!G_IssueBuildOrder(a, CB_ID('h','h','o','u'), &(vec2_t){ 0.0f, 192.0f }));
    T_ASSERT(!G_ActorAddSkill(a, CB_ID('A','N','b','u')));
    T_EQ(G_UnitAbilityLevel(a, CB_ID('A','N','b','u')), 0u);

    /* Removing AHbu on a creeps builder removes the same shared innate build ability. */
    T_ASSERT(G_ActorRemoveSkill(b, CB_ID('A','H','b','u')));
    FOR_LOOP(i, 6) T_EQ(G_UnitAbilityLevel(b, build_codes[i]), 0u);
    T_ASSERT(!G_UnitHasBuildMenu(b));

    cb_teardown(&f);
}

/* Retail 1.29.2 (#2786, builder-mech.w3x & builder-edge.w3x): non-melee races (creeps/other/commoner/demon/naga/
 * critters) construct worker-inside autonomously (10% start HP, never consuming worker even on Ancients, releasing
 * worker with 75% refund on cancel), and race alone picks the style even with AGbu on a Human builder. */
TEST(wc3_custom_builder, non_melee_races_construct_worker_inside_and_race_wins_over_uabi) {
    cbFixture_t f = cb_setup();
    static uint32_t zero_flag = 0;
    static unitModification_t u_ubdg0_mods[] = {
        { .modID = CB_ID('u','b','d','g'), .type = mod_int, .data = &zero_flag },
    };
    static unitModification_t u_creeps_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "creeps" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou,u000,etol" },
        { .modID = CB_ID('u','a','b','i'), .type = mod_string, .data = "ACcl,Asds,AHbu,Ahrp" },
    };
    static unitModification_t u_other_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "other" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
    };
    static unitModification_t u_demon_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "demon" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
    };
    static unitModification_t u_human_agbu_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "human" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou" },
        { .modID = CB_ID('u','a','b','i'), .type = mod_string, .data = "AGbu" },
    };
    static unitData_t units[] = {
        { .originalUnitID = CB_ID('u','g','r','v'), .newUnitID = CB_ID('u','0','0','0'),
          .numbeOfModifications = 1, .modifications = u_ubdg0_mods },
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','0'),
          .numbeOfModifications = 3, .modifications = u_creeps_mods },
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','1'),
          .numbeOfModifications = 2, .modifications = u_other_mods },
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','2'),
          .numbeOfModifications = 2, .modifications = u_demon_mods },
        { .originalUnitID = CB_ID('h','f','o','o'), .newUnitID = CB_ID('h','0','0','1'),
          .numbeOfModifications = 3, .modifications = u_human_agbu_mods },
    };
    static mapInfo_t map = { .num_userCreatedUnits = 5, .userCreatedUnits = units };

    G_SetMapUnitOverrides(&map);

    /* 1. Creeps builder with AHbu+Ahrp building an Ancient (etol): Neutral/Naga worker-inside, NOT consumed. */
    edict_t *creep = SP_SpawnAtLocation(CB_ID('n','0','0','0'), 0, &(vec2_t){ -512.0f, 0.0f });
    T_NOT_NULL(creep);
    T_ASSERT(G_IssueBuildOrder(creep, CB_ID('e','t','o','l'), &(vec2_t){ -512.0f, 192.0f }));
    creep->s.origin2 = creep->goalentity->s.origin2;
    build_build(creep);
    edict_t *tree = NULL;
    FILTER_EDICTS(e, e->inuse && e->class_id == CB_ID('e','t','o','l')) tree = e;
    T_NOT_NULL(tree);
    T_NOT_NULL(G_GetConstruction(tree));
    if (tree && G_GetConstruction(tree)) {
        T_EQ(G_GetConstruction(tree)->type, CONSTRUCTION_NAGA);
        T_ASSERT(G_GetConstruction(tree)->worker_inside);
        T_ASSERT(!G_GetConstruction(tree)->consumes_worker);
        T_ASSERT((creep->s.renderfx & RF_HIDDEN) != 0);
        T_FEQ(tree->health.value, tree->health.max_value * 0.1f, 0.5f);
        cb_step(30);
        T_NULL(G_GetConstruction(tree));
        T_ASSERT(creep->inuse && !M_IsDead(creep));
        T_ASSERT((creep->s.renderfx & RF_HIDDEN) == 0);
    }

    /* 2. Creeps builder constructing a ubdg=0 target, then cancelled: worker restored, 75% gold refunded. */
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    edict_t *canceler = SP_SpawnAtLocation(CB_ID('n','0','0','0'), 0, &(vec2_t){ 0.0f, 0.0f });
    T_ASSERT(G_IssueBuildOrder(canceler, CB_ID('u','0','0','0'), &(vec2_t){ 0.0f, 192.0f }));
    canceler->s.origin2 = canceler->goalentity->s.origin2;
    build_build(canceler);
    edict_t *site = NULL;
    FILTER_EDICTS(e, e->inuse && e->class_id == CB_ID('u','0','0','0')) site = e;
    T_NOT_NULL(site);
    T_NOT_NULL(G_GetConstruction(site));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 900u);
    T_ASSERT((canceler->s.renderfx & RF_HIDDEN) != 0);
    T_ASSERT(G_CancelStructureConstruction(site));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 975u);
    T_ASSERT(canceler->inuse && (canceler->s.renderfx & RF_HIDDEN) == 0);

    /* 3. Other and demon races also start worker-inside construction. */
    uint32_t const extra_races[] = { CB_ID('n','0','0','1'), CB_ID('n','0','0','2') };
    FOR_LOOP(i, 2) {
        float const x = 512.0f + (float)i * 384.0f;
        edict_t *w = SP_SpawnAtLocation(extra_races[i], 0, &(vec2_t){ x, 0.0f });
        T_ASSERT(G_IssueBuildOrder(w, CB_ID('h','h','o','u'), &(vec2_t){ x, 192.0f }));
        w->s.origin2 = w->goalentity->s.origin2;
        build_build(w);
        edict_t *b = w->build;
        T_NOT_NULL(b);
        T_NOT_NULL(b ? G_GetConstruction(b) : NULL);
        if (b && G_GetConstruction(b)) {
            T_EQ(G_GetConstruction(b)->type, CONSTRUCTION_NAGA);
            T_ASSERT(G_GetConstruction(b)->worker_inside);
        }
    }

    /* 4. Human-race builder with uabi="AGbu" still uses Human construction (race wins over uabi). */
    edict_t *hum = SP_SpawnAtLocation(CB_ID('h','0','0','1'), 0, &(vec2_t){ -1024.0f, 0.0f });
    T_ASSERT(G_IssueBuildOrder(hum, CB_ID('h','h','o','u'), &(vec2_t){ -1024.0f, 192.0f }));
    hum->s.origin2 = hum->goalentity->s.origin2;
    build_build(hum);
    edict_t *hsite = NULL;
    FILTER_EDICTS(e, e->inuse && e->class_id == CB_ID('h','h','o','u') && e->s.origin2.x < -800.0f) hsite = e;
    T_NOT_NULL(hsite);
    T_NOT_NULL(hsite ? G_GetConstruction(hsite) : NULL);
    if (hsite && G_GetConstruction(hsite)) {
        T_EQ(G_GetConstruction(hsite)->type, CONSTRUCTION_HUMAN);
        T_ASSERT(!G_GetConstruction(hsite)->worker_inside);
        T_ASSERT((hum->s.renderfx & RF_HIDDEN) == 0);
    }

    cb_teardown(&f);
}

/* End-to-end flow for #2786 (Lego Wars Juizer): training a custom creeps/non-melee builder from a structure
 * produces a unit whose command card shows one CmdBuild button and whose build submenu lists both custom buildings
 * and ubdg=0 buildable units, and clicking CmdBuild enters build_menu_selectlocation. */
TEST(wc3_custom_builder, trained_non_melee_builder_shows_build_button_and_opens_submenu) {
    cbFixture_t f = cb_setup();
    static uint32_t zero_flag = 0, train_time = 1;
    static unitModification_t kit_mods[] = {
        { .modID = CB_ID('u','t','r','a'), .type = mod_string, .data = "n000" },
    };
    static unitModification_t brick_mods[] = {
        { .modID = CB_ID('u','b','d','g'), .type = mod_int, .data = &zero_flag },
    };
    static unitModification_t juizer_mods[] = {
        { .modID = CB_ID('u','r','a','c'), .type = mod_string, .data = "creeps" },
        { .modID = CB_ID('u','b','u','i'), .type = mod_string, .data = "hhou,u000" },
        { .modID = CB_ID('u','a','b','i'), .type = mod_string, .data = "ACcl,Asds" },
        { .modID = CB_ID('u','b','l','d'), .type = mod_int, .data = &train_time },
    };
    static unitData_t units[] = {
        { .originalUnitID = CB_ID('h','h','o','u'), .newUnitID = CB_ID('h','0','0','9'),
          .numbeOfModifications = 1, .modifications = kit_mods },
        { .originalUnitID = CB_ID('u','g','r','v'), .newUnitID = CB_ID('u','0','0','0'),
          .numbeOfModifications = 1, .modifications = brick_mods },
        { .originalUnitID = CB_ID('n','g','s','p'), .newUnitID = CB_ID('n','0','0','0'),
          .numbeOfModifications = 4, .modifications = juizer_mods },
    };
    static mapInfo_t map = { .num_userCreatedUnits = 3, .userCreatedUnits = units };
    gameCommandButton_t buttons[12], menu[12];
    gameCommandButton_t const *cmd_build = NULL;
    edict_t *player = G_GetPlayerEntityByNumber(0);

    G_SetMapUnitOverrides(&map);
    edict_t *kit = SP_SpawnAtLocation(CB_ID('h','0','0','9'), 0, &(vec2_t){ 0.0f, 0.0f });
    T_NOT_NULL(kit);
    T_ASSERT(SP_TrainUnit(kit, CB_ID('n','0','0','0')));
    cb_step(20);

    edict_t *juizer = NULL;
    FILTER_EDICTS(e, e->inuse && e->class_id == CB_ID('n','0','0','0') && !G_UnitHasFlag(e, UNIT_FLAG_TRAINING))
        juizer = e;
    T_NOT_NULL(juizer);
    if (juizer) {
        T_ASSERT(G_UnitHasBuildMenu(juizer));
        uint8_t const n = G_GetCommandButtons(juizer, buttons, 12);
        T_EQ(cb_count_build_buttons(buttons, n, &cmd_build), 1u);
        T_NOT_NULL(cmd_build);
        if (cmd_build) {
            T_STREQ(cmd_build->command, STR_CmdBuild);
            T_ASSERT(cmd_build->art[0] != '\0');
        }
        uint8_t const m = G_BuildMenuButtons(&game.clients[0], juizer, menu, 12);
        T_EQ(m, 2u);
        if (m == 2) {
            bool has_house = false, has_brick = false;
            FOR_LOOP(i, m) {
                has_house |= !strcmp(menu[i].command, "hhou");
                has_brick |= !strcmp(menu[i].command, "u000");
            }
            T_ASSERT(has_house);
            T_ASSERT(has_brick);
        }
        G_SelectEntity(player->client, juizer);
        G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdBuild });
        T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    }

    cb_teardown(&f);
}
#endif
