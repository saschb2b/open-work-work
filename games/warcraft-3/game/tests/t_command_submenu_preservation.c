/*
 * t_command_submenu_preservation.c - Issue #2789: background spawns, training, upgrades, research,
 * scripted orders/item uses, item stat updates, and no-op selection natives must never close an
 * open Build submenu, Hero Skills learn submenu, or active targeting/placement mode.
 */
#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/command_card_refresh.h"
#include "../hud/hud_local.h"
#include "../units/building_upgrade.h"
#include "../units/upgrade_progress.h"

void build_menu_selectlocation(edict_t *ent, uint32_t building_id);
void S_SelectHeroSkill(edict_t *clent, uint32_t code);
void G_UpdateClientSelections(void);
void G_UpdateClientCommandCards(void);
void G_UpdateClientInfoPanels(void);

static uint32_t const csp_peasant = MAKEFOURCC('h', 'p', 'e', 'a');
static uint32_t const csp_footman = MAKEFOURCC('h', 'f', 'o', 'o');
static uint32_t const csp_farm = MAKEFOURCC('h', 'h', 'o', 'u');
static uint32_t const csp_barracks = MAKEFOURCC('h', 'b', 'a', 'r');
static uint32_t const csp_townhall = MAKEFOURCC('h', 't', 'o', 'w');
static uint32_t const csp_keep = MAKEFOURCC('h', 'k', 'e', 'e');
static uint32_t const csp_paladin = MAKEFOURCC('H', 'p', 'a', 'l');
static uint32_t const csp_upgrade_def = MAKEFOURCC('R', 'h', 'd', 'e');
static uint32_t const csp_item_claws = MAKEFOURCC('I', 'c', 's', 'p');
static uint32_t const csp_item_flare = MAKEFOURCC('I', 'f', 's', 'p');
static uint32_t const csp_item_potion = MAKEFOURCC('I', 'p', 's', 'p');

static char const csp_balance_slk[] =
    "C;Y1;X1;K\"unitBalanceID\"\n"
    "C;Y1;X2;K\"goldcost\"\nC;Y1;X3;K\"lumbercost\"\n"
    "C;Y1;X4;K\"realHP\"\nC;Y1;X5;K\"bldtm\"\n"
    "C;Y1;X6;K\"fused\"\nC;Y1;X7;K\"fmade\"\n"
    "C;Y1;X8;K\"isbldg\"\nC;Y1;X9;K\"type\"\n"
    "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K80\nC;Y2;X3;K20\nC;Y2;X4;K500\nC;Y2;X5;K1\nC;Y2;X6;K0\nC;Y2;X7;K6\nC;Y2;X8;K1\nC;Y2;X9;K\"_\"\n"
    "C;Y3;X1;K\"hbar\"\nC;Y3;X2;K160\nC;Y3;X3;K60\nC;Y3;X4;K1500\nC;Y3;X5;K1\nC;Y3;X6;K0\nC;Y3;X7;K0\nC;Y3;X8;K1\nC;Y3;X9;K\"_\"\n"
    "C;Y4;X1;K\"htow\"\nC;Y4;X2;K385\nC;Y4;X3;K205\nC;Y4;X4;K1500\nC;Y4;X5;K1\nC;Y4;X6;K0\nC;Y4;X7;K12\nC;Y4;X8;K1\nC;Y4;X9;K\"townhall\"\n"
    "C;Y5;X1;K\"hkee\"\nC;Y5;X2;K320\nC;Y5;X3;K210\nC;Y5;X4;K2000\nC;Y5;X5;K1\nC;Y5;X6;K0\nC;Y5;X7;K12\nC;Y5;X8;K1\nC;Y5;X9;K\"townhall\"\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K135\nC;Y6;X3;K0\nC;Y6;X4;K420\nC;Y6;X5;K1\nC;Y6;X6;K2\nC;Y6;X7;K0\nC;Y6;X8;K0\nC;Y6;X9;K\"_\"\n"
    "C;Y7;X1;K\"hpea\"\nC;Y7;X2;K75\nC;Y7;X3;K0\nC;Y7;X4;K220\nC;Y7;X5;K1\nC;Y7;X6;K1\nC;Y7;X7;K0\nC;Y7;X8;K0\nC;Y7;X9;K\"peon\"\n"
    "C;Y8;X1;K\"Hpal\"\nC;Y8;X2;K425\nC;Y8;X3;K100\nC;Y8;X4;K650\nC;Y8;X5;K1\nC;Y8;X6;K5\nC;Y8;X7;K0\nC;Y8;X8;K0\nC;Y8;X9;K\"_\"\nE\n";

static char const csp_ability_slk[] =
    "ID;PWXL;N;EBB;Y6;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"DataD1\"\nC;Y1;X9;K\"DataE1\"\nC;Y1;X10;K\"Dur1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X6;K6\nC;Y2;X7;K1\nC;Y2;X8;K1\nC;Y2;X9;K1\n"
    "C;Y3;X1;K\"AIat\"\nC;Y3;X2;K\"AIat\"\nC;Y3;X3;K1\nC;Y3;X4;K\"_\"\nC;Y3;X6;K6\n"
    "C;Y4;X1;K\"AIfa\"\nC;Y4;X2;K\"AIfa\"\nC;Y4;X3;K1\nC;Y4;X5;K100\nC;Y4;X10;K20\n"
    "C;Y5;X1;K\"AIh1\"\nC;Y5;X2;K\"AIhe\"\nC;Y5;X3;K1\nC;Y5;X4;K\"_\"\nC;Y5;X6;K180\n"
    "C;Y6;X1;K\"AHhb\"\nC;Y6;X2;K\"AHhb\"\nC;Y6;X3;K3\nC;Y6;X4;K\"_\"\nE\n";

static char const csp_item_slk[] =
    "ID;PWXL;N;EBB;Y4;X6\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\nC;Y1;X5;K\"usable\"\nC;Y1;X6;K\"perishable\"\n"
    "C;Y2;X1;K\"Icsp\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIat\"\nC;Y2;X4;K0\nC;Y2;X5;K0\nC;Y2;X6;K0\n"
    "C;Y3;X1;K\"Ifsp\"\nC;Y3;X2;K\"item.mdl\"\nC;Y3;X3;K\"AIfa\"\nC;Y3;X4;K3\nC;Y3;X5;K1\nC;Y3;X6;K1\n"
    "C;Y4;X1;K\"Ipsp\"\nC;Y4;X2;K\"item.mdl\"\nC;Y4;X3;K\"AIh1\"\nC;Y4;X4;K1\nC;Y4;X5;K1\nC;Y4;X6;K1\nE\n";

static char const csp_upgrade_slk[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"goldbase\"\nC;Y1;X4;K\"lumberbase\"\nC;Y1;X5;K\"timebase\"\n"
    "C;Y2;X1;K\"Rhde\"\nC;Y2;X2;K1\nC;Y2;X3;K150\nC;Y2;X4;K100\nC;Y2;X5;K1\nE\n";

static cstring_t const csp_ini =
    "[CmdCancel]\nArt=Cancel.blp\nButtonpos=3,2\n"
    "[hhou]\nArt=Farm.blp\nButtonpos=0,0\n"
    "[hbar]\nArt=Barracks.blp\nButtonpos=1,0\n";

typedef struct {
    edict_t *player;
    slkTestData_t *bal_rows, *old_bal;
    slkTestData_t *abil_rows, *old_abil;
    slkTestData_t *item_rows, *old_item;
    slkTestData_t *upg_rows, *old_upg;
    UnitProfile_t *peasant_profile;
    cstring_t old_peasant_builds;
    void (*old_write)(pfWriteType_t, void const *);
    void (*old_unicast)(edict_t *);
    bool pushed_cfg;
} cspFixture_t;

static struct {
    int stage;
    uint32_t commandbar_writes;
    uint32_t cursor_writes;
    uint32_t splat_writes;
    bool saw_cancel;
    bool saw_farm;
} csp_net;

static void csp_capture_write(pfWriteType_t type, void const *value) {
    if (type == PF_BYTE && csp_net.stage == 0) {
        int32_t const svc = *(int32_t const *)value;
        if (svc == svc_layout) csp_net.stage = 1;
        else if (svc == svc_cursor) csp_net.cursor_writes++;
        else if (svc == svc_cursor_splat) csp_net.splat_writes++;
        return;
    }
    if (type == PF_BYTE && csp_net.stage == 1) {
        int32_t const layer = *(int32_t const *)value;
        csp_net.stage = layer == LAYER_COMMANDBAR ? 2 : 3;
        if (layer == LAYER_COMMANDBAR) csp_net.commandbar_writes++;
        return;
    }
    if (type == PF_UIFRAME && csp_net.stage == 2 && value) {
        uiFrame_t const *frame = value;
        if (frame->flags.type == FT_COMMANDBUTTON && frame->onclick) {
            if (strstr(frame->onclick, STR_CmdCancel)) csp_net.saw_cancel = true;
            if (strstr(frame->onclick, "hhou")) csp_net.saw_farm = true;
        }
    }
}

static void csp_capture_unicast(edict_t *ent) {
    (void)ent;
    csp_net.stage = 0;
}

static cspFixture_t csp_begin(void) {
    cspFixture_t fx = { 0 };
    reset_entities();
    setup_test_world();
    memset(&csp_net, 0, sizeof(csp_net));
    fx.old_write = gi.Write;
    fx.old_unicast = gi.unicast;
    gi.Write = csp_capture_write;
    gi.unicast = csp_capture_unicast;
    fx.bal_rows = parse_slk_string(csp_balance_slk);
    fx.old_bal = G_SetSLKRows("UnitBalance", fx.bal_rows);
    fx.abil_rows = parse_slk_string(csp_ability_slk);
    fx.old_abil = G_SetSLKRows("AbilityData", fx.abil_rows);
    fx.item_rows = parse_slk_string(csp_item_slk);
    fx.old_item = G_SetSLKRows("ItemData", fx.item_rows);
    fx.upg_rows = parse_slk_string(csp_upgrade_slk);
    fx.old_upg = G_SetSLKRows("UpgradeData", fx.upg_rows);
    fx.pushed_cfg = G_TestPushAbilityConfig(csp_ini);
    fx.peasant_profile = (UnitProfile_t *)G_UnitProfile(csp_peasant);
    if (fx.peasant_profile) {
        fx.old_peasant_builds = fx.peasant_profile->builds;
        fx.peasant_profile->builds = "hhou,hbar";
    }
    fx.player = &g_edicts[0];
    fx.player->inuse = fx.player->client->connected = true;
    fx.player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    fx.player->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    fx.player->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return fx;
}

static void csp_end(cspFixture_t *fx) {
    gi.Write = fx->old_write;
    gi.unicast = fx->old_unicast;
    if (fx->peasant_profile) fx->peasant_profile->builds = fx->old_peasant_builds;
    if (fx->pushed_cfg) G_TestPopAbilityConfig();
    G_SetSLKRows("UpgradeData", fx->old_upg);
    free_slk_rows(fx->upg_rows);
    G_SetSLKRows("ItemData", fx->old_item);
    free_slk_rows(fx->item_rows);
    G_SetSLKRows("AbilityData", fx->old_abil);
    free_slk_rows(fx->abil_rows);
    G_SetSLKRows("UnitBalance", fx->old_bal);
    free_slk_rows(fx->bal_rows);
}

static edict_t *csp_spawn_builder(UnitData_t *data_storage, UnitProfile_t *profile_storage,
                                  UnitAbilities_t *abil_storage, float x, float y) {
    edict_t *worker = alloc_test_unit(csp_peasant, x, y);
    *data_storage = *worker->data.UnitData;
    data_storage->race = STR_HUMAN;
    worker->data.UnitData = data_storage;
    memset(profile_storage, 0, sizeof(*profile_storage));
    profile_storage->builds = "hhou,hbar";
    worker->data.UnitProfile = profile_storage;
    memset(abil_storage, 0, sizeof(*abil_storage));
    abil_storage->abilList = "AHbu,AInv";
    worker->data.UnitAbilities = abil_storage;
    worker->s.player = 0;
    worker->svflags |= SVF_MONSTER;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->think = monster_think;
    worker->collision = 16.0f;
    worker->unitinfo.MoveSpeed = 220.0f;
    gi.LinkEntity(worker);
    return worker;
}

static edict_t *csp_spawn_hero(UnitAbilities_t *abil_storage, float x, float y) {
    edict_t *hero = alloc_test_unit(csp_paladin, x, y);
    memset(abil_storage, 0, sizeof(*abil_storage));
    abil_storage->abilList = "AInv";
    abil_storage->heroAbilList = "AHhb";
    hero->data.UnitAbilities = abil_storage;
    hero->s.player = 0;
    hero->svflags |= SVF_MONSTER;
    hero->movetype = MOVETYPE_STEP;
    hero->stand = unit_stand;
    hero->think = monster_think;
    hero->collision = 32.0f;
    hero->unitinfo.MoveSpeed = 270.0f;
    hero->unit_state->hero.level = 1;
    hero->unit_state->hero.skillpoints = 2;
    gi.LinkEntity(hero);
    return hero;
}

static void csp_step_frame(void) {
    level.time += FRAMETIME;
    G_RunEntities();
    G_UpdateClientCommandCards();
    G_UpdateClientInfoPanels();
    G_RunDeferredFrees();
    G_UpdateClientSelections();
}

/* Reproducer (#2789): JASS SelectUnit(waveUnit, false) on an unselected unit or
 * SelectUnit(builder, true) on an already-selected builder must not set selection_dirty
 * or close an open Build submenu, Hero Skills submenu, or Build placement mode. */
TEST(wc3_command_submenu, noop_jass_select_unit_preserves_open_submenus_and_placement) {
    UnitData_t wd;
    UnitProfile_t wp;
    UnitAbilities_t wa, ha;
    cspFixture_t fx = csp_begin();
    edict_t *player = fx.player;
    player_t *saved_cp = currentplayer;
    edict_t *peasant = csp_spawn_builder(&wd, &wp, &wa, 0.0f, 0.0f);
    edict_t *hero = csp_spawn_hero(&ha, -192.0f, 0.0f);

    G_SelectEntity(player->client, peasant);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdBuild });
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);
    T_NULL(player->client->menu.on_location_selected);

    /* Periodic wave spawn creates a unit and deselects it for Player(0) and globally. */
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit csp_wave = null\n"
        "endglobals\n"
        "function csp_spawn_wave takes nothing returns nothing\n"
        "  set csp_wave = CreateUnit(Player(0), 'hfoo', 256.0, 256.0, 0.0)\n"
        "  call SelectUnit(csp_wave, false)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    currentplayer = &game.clients[0].ps;
    jass_callbyname(level.vm, "csp_spawn_wave", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(!player->client->selection_dirty);
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);

    /* Global SelectUnit(wave, false) (currentplayer == NULL) also must not disturb Player 0. */
    currentplayer = NULL;
    jass_callbyname(level.vm, "csp_spawn_wave", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(!player->client->selection_dirty);
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);

    /* ClearSelection() for another player (Player 1) must not disturb Player 0's open placement mode. */
    build_menu_selectlocation(player, csp_farm);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    currentplayer = &game.clients[1].ps;
    T_ASSERT(run_test_jass(
        "function csp_clear_p1 takes nothing returns nothing\n"
        "  call ClearSelection()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    jass_callbyname(level.vm, "csp_clear_p1", false);
    T_ASSERT(!player->client->selection_dirty);
    csp_step_frame();
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);

    /* Same check for Hero Skills learn submenu. */
    G_DeselectEntity(player->client, peasant);
    G_SelectEntity(player->client, hero);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdSelectSkill });
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);

    currentplayer = &game.clients[0].ps;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit csp_other = null\n"
        "endglobals\n"
        "function csp_noop_deselect takes nothing returns nothing\n"
        "  set csp_other = CreateUnit(Player(0), 'hfoo', 320.0, 256.0, 0.0)\n"
        "  call SelectUnit(csp_other, false)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"));
    jass_callbyname(level.vm, "csp_noop_deselect", false);
    T_ASSERT(!player->client->selection_dirty);
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);

    currentplayer = saved_cp;
    csp_end(&fx);
}

/* Reproducer (#2789): gaining or losing a passive-stat item on a selected unit must invalidate
 * its info panel and command card without setting selection_dirty or closing an open submenu. */
TEST(wc3_command_submenu, item_stat_change_preserves_submenus_and_refreshes_infopanel) {
    UnitAbilities_t ha;
    cspFixture_t fx = csp_begin();
    edict_t *player = fx.player;
    edict_t *hero = csp_spawn_hero(&ha, 0.0f, 0.0f);
    edict_t *claws = SP_SpawnAtLocation(csp_item_claws, PLAYER_NEUTRAL_PASSIVE, &hero->s.origin2);
    T_NOT_NULL(claws);
    if (!claws) { csp_end(&fx); return; }

    G_SelectEntity(player->client, hero);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdSelectSkill });
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);

    player->client->infopanel.entity = hero->s.number;
    player->client->infopanel.count = 1;
    player->client->selection_dirty = false;
    player->client->commands_dirty = false;

    T_ASSERT(G_PickupItem(hero, claws));
    T_ASSERT(!player->client->selection_dirty);
    T_EQ(player->client->infopanel.entity, UINT32_MAX);
    T_ASSERT(player->client->commands_dirty);

    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);

    player->client->infopanel.entity = hero->s.number;
    player->client->selection_dirty = false;
    G_RemoveItem(claws);
    T_ASSERT(!player->client->selection_dirty);
    T_EQ(player->client->infopanel.entity, UINT32_MAX);

    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);
    csp_end(&fx);
}

/* Reproducer (#2789): scripted UnitUseItemPoint on another owned unit must not emit spurious
 * LAYER_COMMANDBAR / svc_cursor / svc_cursor_splat packets that wipe the player's active
 * build placement cursor or open Build submenu. */
TEST(wc3_command_submenu, scripted_unit_use_item_preserves_placement_cursor_and_build_menu) {
    UnitData_t wd;
    UnitProfile_t wp;
    UnitAbilities_t wa, ha;
    cspFixture_t fx = csp_begin();
    edict_t *player = fx.player;
    edict_t *peasant = csp_spawn_builder(&wd, &wp, &wa, 0.0f, 0.0f);
    edict_t *hero = csp_spawn_hero(&ha, 256.0f, 0.0f);
    edict_t *flare = SP_SpawnAtLocation(csp_item_flare, PLAYER_NEUTRAL_PASSIVE, &hero->s.origin2);
    T_NOT_NULL(flare);
    if (!flare) { csp_end(&fx); return; }
    T_ASSERT(G_PickupItem(hero, flare));

    G_SelectEntity(player->client, peasant);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdBuild });
    build_menu_selectlocation(player, csp_farm);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_EQ(player->client->menu.build_project, csp_farm);

    memset(&csp_net, 0, sizeof(csp_net));
    G_OrderUseItem(hero, flare, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 320.0f, 64.0f }));

    T_EQ(csp_net.cursor_writes, 0u);
    T_EQ(csp_net.splat_writes, 0u);
    T_EQ(csp_net.commandbar_writes, 0u);
    T_ASSERT(player->client->menu.on_location_selected == build_menu_send_builder);
    T_EQ(player->client->menu.build_project, csp_farm);
    csp_end(&fx);
}

/* Reproducer (#2789): clicking an instant inventory item or issuing a Smart entity order
 * while Build or Hero Skills submenu is open must preserve the open submenu instead of
 * tearing down client->menu via Get_Commands_f. */
TEST(wc3_command_submenu, inventory_click_and_smart_entity_order_preserve_open_submenus) {
    UnitData_t wd;
    UnitProfile_t wp;
    UnitAbilities_t wa, ha;
    cspFixture_t fx = csp_begin();
    edict_t *player = fx.player;
    edict_t *peasant = csp_spawn_builder(&wd, &wp, &wa, 0.0f, 0.0f);
    edict_t *hero = csp_spawn_hero(&ha, -192.0f, 0.0f);
    edict_t *potion = SP_SpawnAtLocation(csp_item_potion, PLAYER_NEUTRAL_PASSIVE, &hero->s.origin2);
    char target_arg[16];
    T_NOT_NULL(potion);
    if (!potion) { csp_end(&fx); return; }

    hero->health.value = 100.0f;
    T_ASSERT(G_PickupItem(hero, potion));
    G_SelectEntity(player->client, hero);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdSelectSkill });
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);
    G_ClientCommand(player, 2, (cstring_t[]){ "inventory", "0" });
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);

    G_DeselectEntity(player->client, hero);
    G_SelectEntity(player->client, peasant);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdBuild });
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);
    snprintf(target_arg, sizeof(target_arg), "%u", (unsigned)hero->s.number);
    G_ClientCommand(player, 2, (cstring_t[]){ "smart", target_arg });
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);
    csp_end(&fx);
}

/* End-to-end (#2789): open Build submenu and Hero Skills learn submenu survive background
 * training start/finish, building upgrade start/finish, research start, CreateUnit,
 * SetPlayerState resource ticks, and in-place Build menu refresh without closing. */
TEST(wc3_command_submenu, background_production_upgrades_research_and_spawns_preserve_submenus) {
    UnitData_t wd;
    UnitProfile_t wp, bprof, tprof;
    UnitAbilities_t wa, ha;
    cspFixture_t fx = csp_begin();
    edict_t *player = fx.player;
    edict_t *peasant = csp_spawn_builder(&wd, &wp, &wa, -320.0f, 0.0f);
    edict_t *hero = csp_spawn_hero(&ha, -320.0f, -192.0f);
    edict_t *barracks = alloc_test_unit(csp_barracks, 320.0f, 0.0f);
    edict_t *hall = alloc_test_unit(csp_townhall, 320.0f, -256.0f);

    bprof = *barracks->data.UnitProfile;
    bprof.trains = "hfoo";
    bprof.researches = "Rhde";
    barracks->data.UnitProfile = &bprof;
    barracks->s.player = 0;
    barracks->svflags |= SVF_MONSTER;
    barracks->s.flags |= EF_BUILDING;
    barracks->stand = unit_stand;
    barracks->think = monster_think;
    gi.LinkEntity(barracks);

    tprof = *hall->data.UnitProfile;
    tprof.upgrade = "hkee";
    hall->data.UnitProfile = &tprof;
    hall->s.player = 0;
    hall->svflags |= SVF_MONSTER;
    hall->s.flags |= EF_BUILDING;
    hall->stand = unit_stand;
    hall->think = monster_think;
    gi.LinkEntity(hall);

    G_SelectEntity(player->client, peasant);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdBuild });
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);
    T_NULL(player->client->menu.on_location_selected);

    /* 1. Background Barracks trains Footman and finishes training. */
    T_ASSERT(SP_TrainUnit(barracks, csp_footman));
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);
    FOR_LOOP(i, 20) csp_step_frame();
    T_NULL(barracks->build);
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);

    /* 2. Background Town Hall starts and finishes building upgrade. */
    T_ASSERT(G_StartBuildingUpgrade(hall, csp_keep));
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_ASSERT(G_CompleteBuildingUpgrade(hall));
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);

    /* 3. Background Barracks starts research. */
    T_ASSERT(G_QueueResearch(barracks, csp_upgrade_def));
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);

    /* 4. Background JASS CreateUnit + SetPlayerState resource tick refreshes Build menu in place. */
    memset(&csp_net, 0, sizeof(csp_net));
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call CreateUnit(Player(0), 'hfoo', 512.0, 256.0, 0.0)\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 4200)\n"
        "endfunction\n"));
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);
    T_ASSERT(csp_net.commandbar_writes >= 1u);
    T_ASSERT(csp_net.saw_farm);
    T_ASSERT(csp_net.saw_cancel);

    /* 5. Scripted cast on another owned unit (Divine Shield / immediate order) preserves Build menu. */
    hero->mana.value = hero->mana.max_value = 300.0f;
    unit_learnability(hero, MAKEFOURCC('A', 'H', 'd', 's'));
    G_IssueImmediateOrderById(hero, G_OrderId("divineshield"));
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_NOT_NULL(player->client->menu.refresh);

    /* 6. Repeat with Hero Skills learn submenu open. */
    G_DeselectEntity(player->client, peasant);
    G_SelectEntity(player->client, hero);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdSelectSkill });
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);

    T_ASSERT(SP_TrainUnit(barracks, csp_footman));
    FOR_LOOP(i, 20) csp_step_frame();
    G_RefreshBuildingUpgradeUI(0);
    csp_step_frame();
    T_ASSERT(player->client->menu.cmdbutton == S_SelectHeroSkill);
    T_NOT_NULL(player->client->menu.refresh);
    csp_end(&fx);
}

/* G_RefreshCommandCardPreservingMode also preserves cmdbutton-only submenus and invalidates
 * shared-control viewers even when the owner's card itself is idle. */
TEST(wc3_command_submenu, preserving_refresh_guards_cmdbutton_and_notifies_shared_control) {
    UnitData_t wd;
    UnitProfile_t wp;
    UnitAbilities_t wa;
    cspFixture_t fx = csp_begin();
    edict_t *player = fx.player;
    gameClient_t *viewer = &game.clients[1];
    edict_t *peasant = csp_spawn_builder(&wd, &wp, &wa, 0.0f, 0.0f);

    G_SetClientConnected(&g_edicts[1], true);
    G_SetPlayerAlliance(&viewer->ps, &player->client->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&player->client->ps, &viewer->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&player->client->ps, &viewer->ps, ALLIANCE_SHARED_ADVANCED_CONTROL, true);
    G_SelectEntity(viewer, peasant);
    viewer->commands_dirty = false;

    /* Owner idle -> immediate rebuild clears owner dirty bit, while shared-control viewer is marked dirty. */
    G_RefreshCommandCardPreservingMode(player);
    T_ASSERT(!player->client->commands_dirty);
    T_ASSERT(viewer->commands_dirty);

    /* Owner with cmdbutton set (even without refresh) -> defers via commands_dirty without clearing cmdbutton. */
    player->client->menu.cmdbutton = build_menu_selectlocation;
    player->client->menu.refresh = NULL;
    player->client->commands_dirty = false;
    G_RefreshCommandCardPreservingMode(player);
    T_ASSERT(player->client->menu.cmdbutton == build_menu_selectlocation);
    T_ASSERT(player->client->commands_dirty);
    player->client->menu.cmdbutton = NULL;
    csp_end(&fx);
}
#endif
