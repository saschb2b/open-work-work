#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_local.h"
#include "../g_minimap_markers.h"
#include "../skills/s_skills.h"

void G_RunEntities(void);
bool run_test_jass(cstring_t script);
bool check_jass(cstring_t func);

#define BPI_TOWER MAKEFOURCC('h','g','t','w')
#define BPI_PEASANT MAKEFOURCC('h','p','e','a')
#define BPI_FOOTMAN MAKEFOURCC('h','f','o','o')

static char const bpi_balance_slk[] =
    "ID;PWXL;N;E\nB;X8;Y4;D0\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"isbldg\"\nC;Y1;X3;K\"HP\"\nC;Y1;X4;K\"bldtm\"\n"
    "C;Y1;X5;K\"sight\"\nC;Y1;X6;K\"nsight\"\nC;Y1;X7;K\"goldcost\"\nC;Y1;X8;K\"upgrades\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K1\nC;Y2;X3;K500\nC;Y2;X4;K50\nC;Y2;X5;K900\nC;Y2;X6;K800\nC;Y2;X7;K100\nC;Y2;X8;K\"Rhac\"\n"
    "C;Y3;X1;K\"hpea\"\nC;Y3;X2;K0\nC;Y3;X3;K220\nC;Y3;X4;K15\nC;Y3;X5;K800\nC;Y3;X6;K600\nC;Y3;X7;K75\n"
    "C;Y4;X1;K\"hfoo\"\nC;Y4;X2;K0\nC;Y4;X3;K420\nC;Y4;X4;K20\nC;Y4;X5;K800\nC;Y4;X6;K600\nC;Y4;X7;K135\nE\n";

static char const bpi_ui_slk[] =
    "ID;PWXL;N;E\nB;X6;Y4;D0\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"modelScale\"\nC;Y1;X4;K\"scale\"\nC;Y1;X5;K\"isbldg\"\nC;Y1;X6;K\"occH\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nC;Y2;X3;K1.0\nC;Y2;X4;K1.5\nC;Y2;X5;K1\nC;Y2;X6;K100\n"
    "C;Y3;X1;K\"hpea\"\nC;Y3;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nC;Y3;X3;K1.0\nC;Y3;X4;K1.0\nC;Y3;X5;K0\nC;Y3;X6;K0\n"
    "C;Y4;X1;K\"hfoo\"\nC;Y4;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nC;Y4;X3;K1.0\nC;Y4;X4;K1.0\nC;Y4;X5;K0\nC;Y4;X6;K0\nE\n";

static char const bpi_data_slk[] =
    "ID;PWXL;N;E\nB;X3;Y4;D0\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K\"structure\"\nC;Y2;X3;K\"none\"\n"
    "C;Y3;X1;K\"hpea\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
    "C;Y4;X1;K\"hfoo\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\nE\n";

static char const bpi_weapons_slk[] =
    "ID;PWXL;N;E\nB;X12;Y4;D0\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"acquire\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"rangeN1\"\nC;Y1;X7;K\"targs1\"\nC;Y1;X8;K\"dmgplus1\"\n"
    "C;Y1;X9;K\"dice1\"\nC;Y1;X10;K\"sides1\"\nC;Y1;X11;K\"cool1\"\nC;Y1;X12;K\"dmgpt1\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K1\nC;Y2;X3;K800\nC;Y2;X4;K\"pierce\"\nC;Y2;X5;K\"instant\"\n"
    "C;Y2;X6;K700\nC;Y2;X7;K\"ground\"\nC;Y2;X8;K25\nC;Y2;X9;K1\nC;Y2;X10;K1\nC;Y2;X11;K0.5\nC;Y2;X12;K0.1\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K500\nC;Y3;X4;K\"normal\"\nC;Y3;X5;K\"normal\"\n"
    "C;Y3;X6;K100\nC;Y3;X7;K\"ground,structure\"\nC;Y3;X8;K12\nC;Y3;X9;K1\nC;Y3;X10;K1\nC;Y3;X11;K1.0\nC;Y3;X12;K0.2\n"
    "C;Y4;X1;K\"hpea\"\nC;Y4;X2;K0\nE\n";

static char const bpi_unit_abil_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;Y1;X1;K\"unitAbilID\"\nC;Y1;X2;K\"abilList\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K\"AHad,Apxf\"\nE\n";

static char const bpi_abil_data_slk[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"Cool1\"\nC;Y1;X8;K\"Area1\"\n"
    "C;Y1;X9;K\"targs1\"\nC;Y1;X10;K\"BuffID1\"\nC;Y1;X11;K\"Rng1\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K1\nC;Y2;X4;K5\nC;Y2;X5;K0\n"
    "C;Y2;X6;K0\nC;Y2;X7;K0\nC;Y2;X8;K900\nC;Y2;X9;K\"ground,friend,vuln,invu\"\nC;Y2;X10;K\"BHad\"\nC;Y2;X11;K0\n"
    "C;Y3;X1;K\"Apxf\"\nC;Y3;X2;K\"Apxf\"\nC;Y3;X3;K1\nC;Y3;X4;K15\nC;Y3;X5;K5\n"
    "C;Y3;X6;K2\nC;Y3;X7;K0.5\nC;Y3;X8;K800\nC;Y3;X9;K\"ground,enemy\"\nC;Y3;X10;K\"Bpxf\"\nC;Y3;X11;K800\nE\n";

typedef struct {
    slkTestData_t *bal, *old_bal;
    slkTestData_t *ui, *old_ui;
    slkTestData_t *data, *old_data;
    slkTestData_t *weap, *old_weap;
    slkTestData_t *uabil, *old_uabil;
    slkTestData_t *abil, *old_abil;
} bpiFixture_t;

static void bpi_begin(bpiFixture_t *fix) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    level.framenum = 1;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    fix->bal = parse_slk_string(bpi_balance_slk); fix->old_bal = G_SetSLKRows("UnitBalance", fix->bal);
    fix->ui = parse_slk_string(bpi_ui_slk); fix->old_ui = G_SetSLKRows("UnitUI", fix->ui);
    fix->data = parse_slk_string(bpi_data_slk); fix->old_data = G_SetSLKRows("UnitData", fix->data);
    fix->weap = parse_slk_string(bpi_weapons_slk); fix->old_weap = G_SetSLKRows("UnitWeapons", fix->weap);
    fix->uabil = parse_slk_string(bpi_unit_abil_slk); fix->old_uabil = G_SetSLKRows("UnitAbilities", fix->uabil);
    fix->abil = parse_slk_string(bpi_abil_data_slk); fix->old_abil = G_SetSLKRows("AbilityData", fix->abil);
}

static void bpi_end(bpiFixture_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old_abil); free_slk_rows(fix->abil);
    G_SetSLKRows("UnitAbilities", fix->old_uabil); free_slk_rows(fix->uabil);
    G_SetSLKRows("UnitWeapons", fix->old_weap); free_slk_rows(fix->weap);
    G_SetSLKRows("UnitData", fix->old_data); free_slk_rows(fix->data);
    G_SetSLKRows("UnitUI", fix->old_ui); free_slk_rows(fix->ui);
    G_SetSLKRows("UnitBalance", fix->old_bal); free_slk_rows(fix->bal);
}

static edict_t *bpi_unit(uint32_t class_id, uint32_t player, float x, float y) {
    vec2_t const loc = { x, y };
    edict_t *u = SP_SpawnAtLocation(class_id, player, &loc);
    if (u && u->stand) u->stand(u);
    return u;
}

static void bpi_step(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* Issue #2767: a Construction Site Indicator (G_CreateBuildPreview) used to call SP_CallSpawn,
 * making the planned tower a live SVF_MONSTER that acquired and attacked passing enemies, emitted
 * auras, ran passive abilities, and could be targeted before construction even began. */
TEST(wc3_build_preview_inert, planned_tower_preview_never_acquires_attacks_or_emits_auras) {
    bpiFixture_t fix;
    vec2_t const site = { 256.0f, 0.0f };
    edict_t *builder, *ally, *enemy, *preview;

    bpi_begin(&fix);
    builder = bpi_unit(BPI_PEASANT, 0, -900.0f, 0.0f);
    ally = bpi_unit(BPI_FOOTMAN, 0, 256.0f, 600.0f);
    enemy = bpi_unit(BPI_FOOTMAN, 1, 256.0f, -192.0f);
    T_NOT_NULL(builder); T_NOT_NULL(ally); T_NOT_NULL(enemy);
    if (!builder || !ally || !enemy) { bpi_end(&fix); return; }

    preview = G_CreateBuildPreview(builder, BPI_TOWER, &site);
    T_NOT_NULL(preview);
    if (!preview) { bpi_end(&fix); return; }

    /* Visual presentation for the owner stays intact while all gameplay/actor state is absent. */
    T_EQ(preview->svflags, (uint32_t)SVF_OWNER_ONLY);
    T_ASSERT(!(preview->svflags & SVF_MONSTER));
    T_ASSERT(preview->s.flags & EF_NOT_SELECTABLE);
    T_ASSERT(!(preview->s.flags & (EF_UNIT | EF_BUILDING | EF_FOW_REVEALER | EF_FOW_BLOCKER)));
    T_ASSERT(preview->s.renderfx & RF_NO_UBERSPLAT);
    T_ASSERT(preview->s.model != 0);
    T_ASSERT(G_SnapshotCanSeeEntity(0, preview));
    T_EQ(G_GetUnitTeamColor(preview), G_PlayerTeamColor(0));
    T_ASSERT(G_UnitHasFlag(preview, UNIT_FLAG_VERTEX_COLOR_SET));
    T_EQ(preview->vertex_color.a, 128);
    T_NULL(preview->think);
    T_NULL(preview->currentmove);
    T_NULL(preview->unit_state);
    T_NULL(preview->orders);
    T_NULL(preview->pathtex);
    T_ASSERT(!S_AuraUnitActive(preview));
    T_ASSERT(!S_SpellIsAliveTarget(preview));
    T_ASSERT(!S_AttackCanTarget(enemy, preview));

    /* Drive enough frames for acquisition intervals, Phoenix Fire, and aura updates. */
    bpi_step(30);

    T_FEQ(enemy->health.value, enemy->health.max_value, 0.001f);
    T_NULL(preview->goalentity);
    T_NULL(preview->currentmove);
    T_NULL(enemy->goalentity);
    T_FEQ(S_DevotionArmorBonus(ally), 0.0f, 0.001f);

    G_FreeEdict(preview);
    bpi_end(&fix);
}

TEST(wc3_build_preview_inert, planned_tower_preview_is_excluded_from_groups_tech_and_range_events) {
    bpiFixture_t fix;
    vec2_t const site = { 256.0f, 0.0f };
    edict_t *builder, *preview;

    bpi_begin(&fix);
    builder = bpi_unit(BPI_PEASANT, 0, -512.0f, 0.0f);
    T_NOT_NULL(builder);
    if (!builder) { bpi_end(&fix); return; }

    preview = G_CreateBuildPreview(builder, BPI_TOWER, &site);
    T_NOT_NULL(preview);
    if (!preview) { bpi_end(&fix); return; }

    T_EQ(G_GetPlayerTechCountValue(&game.clients[0], BPI_TOWER), 0);
    T_EQ(G_PlayerRequirementCount(&game.clients[0], BPI_TOWER), 0);

    /* Finishing an upgrade that affects hgtw must ignore the non-unit preview without crashing. */
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','h','a','c'), 1);

    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer g_p_cnt = 0\n"
        "  integer g_r_cnt = 0\n"
        "  integer g_n_cnt = 0\n"
        "  integer g_structs = 0\n"
        "  integer g_units = 0\n"
        "  integer g_enter_hits = 0\n"
        "  integer g_range_hits = 0\n"
        "  unit g_walker = null\n"
        "endglobals\n"
        "function count_p takes nothing returns nothing\n"
        "  set g_p_cnt = g_p_cnt + 1\n"
        "endfunction\n"
        "function count_r takes nothing returns nothing\n"
        "  set g_r_cnt = g_r_cnt + 1\n"
        "endfunction\n"
        "function count_n takes nothing returns nothing\n"
        "  set g_n_cnt = g_n_cnt + 1\n"
        "endfunction\n"
        "function on_enter takes nothing returns nothing\n"
        "  set g_enter_hits = g_enter_hits + 1\n"
        "endfunction\n"
        "function on_in_range takes nothing returns nothing\n"
        "  set g_range_hits = g_range_hits + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local rect r = Rect(-1024., -1024., 1024., 1024.)\n"
        "  local rect site_rect = Rect(128., -128., 384., 128.)\n"
        "  local region site_reg = CreateRegion()\n"
        "  local trigger te = CreateTrigger()\n"
        "  local trigger t = CreateTrigger()\n"
        "  call RegionAddRect(site_reg, site_rect)\n"
        "  call TriggerRegisterEnterRegion(te, site_reg, null)\n"
        "  call TriggerAddAction(te, function on_enter)\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
        "  call ForGroup(g, function count_p)\n"
        "  call GroupClear(g)\n"
        "  call GroupEnumUnitsInRect(g, r, null)\n"
        "  call ForGroup(g, function count_r)\n"
        "  call GroupClear(g)\n"
        "  call GroupEnumUnitsInRange(g, 256., 0., 256., null)\n"
        "  call ForGroup(g, function count_n)\n"
        "  set g_structs = GetPlayerStructureCount(Player(0), true)\n"
        "  set g_units = GetPlayerUnitCount(Player(0), true)\n"
        "  set g_walker = CreateUnit(Player(1), 'hfoo', 0., 0., 0.)\n"
        "  call TriggerRegisterUnitInRange(t, g_walker, 160., null)\n"
        "  call TriggerAddAction(t, function on_in_range)\n"
        "  call SetUnitPosition(g_walker, 256., 0.)\n"
        "  call RemoveRect(r)\n"
        "  call RemoveRect(site_rect)\n"
        "  call DestroyGroup(g)\n"
        "endfunction\n"
        "function CheckCounts takes nothing returns nothing\n"
        "  call BJassAssert(g_p_cnt == 1, \"GroupEnumUnitsOfPlayer counted preview\")\n"
        "  call BJassAssert(g_r_cnt == 1, \"GroupEnumUnitsInRect counted preview\")\n"
        "  call BJassAssert(g_n_cnt == 0, \"GroupEnumUnitsInRange counted preview\")\n"
        "  call BJassAssert(g_structs == 0, \"GetPlayerStructureCount counted preview\")\n"
        "  call BJassAssert(g_units == 1, \"GetPlayerUnitCount counted preview\")\n"
        "endfunction\n"
        "function CheckNoEvents takes nothing returns nothing\n"
        "  call BJassAssert(g_range_hits == 0, \"TriggerRegisterUnitInRange fired for preview\")\n"
        "  call BJassAssert(g_enter_hits == 1, \"TriggerRegisterEnterRegion fired for preview\")\n"
        "endfunction\n"));
    /* Placing a second preview inside site_reg while the enter trigger is live must not fire it. */
    {
        edict_t *second = G_CreateBuildPreview(builder, BPI_TOWER, &site);
        T_NOT_NULL(second);
        bpi_step(3);
        G_RunEvents();
        if (second) G_FreeEdict(second);
    }
    T_ASSERT(check_jass("CheckCounts"));
    T_ASSERT(check_jass("CheckNoEvents"));

    G_FreeEdict(preview);
    bpi_end(&fix);
}

TEST(wc3_build_preview_inert, under_construction_tower_never_acquires_retaliates_attacks_or_emits_auras) {
    bpiFixture_t fix;
    vec2_t const site = { 256.0f, 0.0f };
    edict_t *builder, *ally, *enemy, *tower;

    bpi_begin(&fix);
    builder = bpi_unit(BPI_PEASANT, 0, 128.0f, 0.0f);
    ally = bpi_unit(BPI_FOOTMAN, 0, 256.0f, 600.0f);
    enemy = bpi_unit(BPI_FOOTMAN, 1, 256.0f, -192.0f);
    tower = SP_SpawnAtLocation(BPI_TOWER, 0, &site);
    T_NOT_NULL(builder); T_NOT_NULL(ally); T_NOT_NULL(enemy); T_NOT_NULL(tower);
    if (!builder || !ally || !enemy || !tower) { bpi_end(&fix); return; }

    T_ASSERT(G_StartHumanConstruction(builder, tower));
    T_NOT_NULL(G_GetConstruction(tower));

    /* Auto-acquire, Phoenix Fire, and auras stay silent while under construction. */
    bpi_step(30);
    T_FEQ(enemy->health.value, enemy->health.max_value, 0.001f);
    T_NULL(tower->goalentity);
    T_FEQ(S_DevotionArmorBonus(ally), 0.0f, 0.001f);

    /* Being attacked while under construction must never trigger tower retaliation. */
    T_Damage(tower, enemy, 5.0f);
    bpi_step(15);
    T_FEQ(enemy->health.value, enemy->health.max_value, 0.001f);
    T_NULL(tower->goalentity);

    /* Explicit attack orders and direct ai_stand scans must stay inert while under construction. */
    order_attack(tower, enemy);
    unit_stand(tower);
    bpi_step(15);
    T_FEQ(enemy->health.value, enemy->health.max_value, 0.001f);
    T_NULL(tower->goalentity);

    /* Once construction completes, the same tower acquires, fires, and provides its aura. */
    G_CompleteConstruction(tower);
    bpi_step(30);
    T_ASSERT(enemy->health.value < enemy->health.max_value);
    T_FEQ(S_DevotionArmorBonus(ally), 5.0f, 0.001f);

    bpi_end(&fix);
}
#endif
