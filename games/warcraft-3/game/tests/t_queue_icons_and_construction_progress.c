#ifdef BZ_TESTS
/* Regression tests for custom unit/upgrade queue & cargo icons (#2770) and
 * construction progress bar / regen / UnitSetConstructionProgress parity (#2785). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../skills/s_skills.h"
#include "../skills/s_hit_clock.h"
#include <string.h>

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);

static uint32_t qicp_cargo_images[8];
static uint32_t qicp_cargo_count;
static uint32_t qicp_shortcut_images[8];
static uint32_t qicp_shortcut_count;
static char qicp_registered_paths[32][256];
static uint32_t qicp_registered_count;

static int qicp_image_index(cstring_t path) {
    if (!path || !*path) return 0;
    FOR_LOOP(i, qicp_registered_count) {
        if (!strcmp(qicp_registered_paths[i], path)) return (int)(i + 1);
    }
    if (qicp_registered_count >= 32) return 0;
    strlcpy(qicp_registered_paths[qicp_registered_count], path, sizeof(qicp_registered_paths[0]));
    return (int)(++qicp_registered_count);
}

static void qicp_send(edict_t *player) { (void)player; }

static void qicp_capture_write(uint32_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_COMMANDBUTTON && frame->onclick) {
        if (!strncmp(frame->onclick, "cargounload ", 12) && qicp_cargo_count < 8)
            qicp_cargo_images[qicp_cargo_count++] = frame->tex.index;
        else if (!strncmp(frame->onclick, "herobutton ", 11) && qicp_shortcut_count < 8)
            qicp_shortcut_images[qicp_shortcut_count++] = frame->tex.index;
    }
}

static uint32_t qicp_find_registered(cstring_t path) {
    if (!path || !*path) return 0;
    FOR_LOOP(i, qicp_registered_count) {
        if (!strcmp(qicp_registered_paths[i], path)) return i + 1;
    }
    return 0;
}

TEST(wc3_queue_icons, custom_w3u_training_and_stock_uico_override_show_icons) {
    unitModification_t custom_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\gather.blp" },
    };
    unitModification_t stock_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\solid_white.blp" },
    };
    unitModification_t trig_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TRIGSTR_001" },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','T'),
          .numbeOfModifications = 1, .modifications = custom_icon },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','I') },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','W'),
          .numbeOfModifications = 1, .modifications = trig_icon },
    };
    unitData_t stock[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .numbeOfModifications = 1, .modifications = stock_icon },
    };
    mapTrigStr_t str1 = { .id = 1, .text = "TestUI\\Textures\\gather.blp" };
    mapInfo_t mapinfo = {
        .num_userCreatedUnits = 3, .userCreatedUnits = custom,
        .num_originalUnits = 1, .originalUnits = stock,
        .strings = &str1,
    };
    mapInfo_t const *saved = level.mapinfo;
    gameQueueItem_t queue[6];
    edict_t *barracks, *u1, *u2, *u3, *u4;

    reset_entities(); setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);

    barracks = SP_SpawnAtLocation(MAKEFOURCC('h','b','a','r'), 0, &(vec2_t){ 0, 0 });
    u1 = SP_SpawnAtLocation(MAKEFOURCC('h','0','0','T'), 0, &(vec2_t){ 0, 0 });
    u2 = SP_SpawnAtLocation(MAKEFOURCC('h','0','0','I'), 0, &(vec2_t){ 0, 0 });
    u3 = SP_SpawnAtLocation(MAKEFOURCC('h','f','o','o'), 0, &(vec2_t){ 0, 0 });
    u4 = SP_SpawnAtLocation(MAKEFOURCC('h','0','0','W'), 0, &(vec2_t){ 0, 0 });
    T_ASSERT(barracks && u1 && u2 && u3 && u4);
    G_SetUnitFlag(u1, UNIT_FLAG_TRAINING, true);
    G_SetUnitFlag(u2, UNIT_FLAG_TRAINING, true);
    G_SetUnitFlag(u3, UNIT_FLAG_TRAINING, true);
    G_SetUnitFlag(u4, UNIT_FLAG_TRAINING, true);
    barracks->build = u1;
    u1->build = u2;
    u2->build = u3;
    u3->build = u4;

    T_EQ(G_GetBuildQueue(barracks, queue, 6), 4);
    T_STREQ(queue[0].art, G_UIArtPath("TestUI\\Textures\\gather.blp"));
    T_ASSERT(queue[1].art[0] != '\0');
    T_STREQ(queue[2].art, G_UIArtPath("TestUI\\Textures\\solid_white.blp"));
    T_STREQ(queue[3].art, G_UIArtPath("TestUI\\Textures\\gather.blp"));

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

TEST(wc3_queue_icons, custom_w3u_construction_upgrade_revival_and_w3q_research_queues) {
    int32_t const max_lvl = 2;
    unitModification_t bld_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\gather.blp" },
    };
    unitModification_t upg_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\solid_white.blp" },
    };
    unitModification_t hero_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\gather.blp" },
    };
    unitModification_t res_mods[] = {
        { .modID = MAKEFOURCC('g','l','v','l'), .type = mod_int, .data = (void *)&max_lvl },
        { .modID = MAKEFOURCC('g','a','r','1'), .level = 1, .type = mod_string, .data = "TestUI\\Textures\\gather.blp" },
        { .modID = MAKEFOURCC('g','a','r','1'), .level = 2, .type = mod_string, .data = "TestUI\\Textures\\solid_white.blp" },
    };
    unitData_t custom_units[] = {
        { .originalUnitID = MAKEFOURCC('h','b','a','r'), .newUnitID = MAKEFOURCC('h','0','0','B'),
          .numbeOfModifications = 1, .modifications = bld_icon },
        { .originalUnitID = MAKEFOURCC('h','k','e','e'), .newUnitID = MAKEFOURCC('h','0','0','U'),
          .numbeOfModifications = 1, .modifications = upg_icon },
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','R'),
          .numbeOfModifications = 1, .modifications = hero_icon },
    };
    unitData_t custom_upgrades[] = {
        { .originalUnitID = MAKEFOURCC('R','h','m','e'), .newUnitID = MAKEFOURCC('R','0','0','Q'),
          .numbeOfModifications = 3, .modifications = res_mods },
    };
    mapInfo_t mapinfo = {
        .num_userCreatedUnits = 3, .userCreatedUnits = custom_units,
        .num_userCreatedUpgrades = 1, .userCreatedUpgrades = custom_upgrades,
    };
    mapInfo_t const *saved = level.mapinfo;
    gameQueueItem_t queue[4];
    edict_t *builder, *site, *altar, *hero, *res_ent;
    research_t *study;
    revival_t *rev;

    reset_entities(); setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    G_SetMapUpgradeOverrides(&mapinfo);

    /* Custom w3u building construction queue */
    builder = SP_SpawnAtLocation(MAKEFOURCC('h','p','e','a'), 0, &(vec2_t){ 0, 0 });
    site = SP_SpawnAtLocation(MAKEFOURCC('h','0','0','B'), 0, &(vec2_t){ 128, 0 });
    T_ASSERT(builder && site);
    T_ASSERT(G_StartHumanConstruction(builder, site));
    site->build = site;
    T_EQ(G_GetBuildQueue(site, queue, 4), 1);
    T_STREQ(queue[0].art, G_UIArtPath("TestUI\\Textures\\gather.blp"));

    /* Custom w3u in-place structure upgrade queue (also reports progress!) */
    {
        void (*old_write)(uint32_t, void const *) = gi.Write;
        void (*old_unicast)(edict_t *) = gi.unicast;
        gi.Write = qicp_capture_write;
        gi.unicast = qicp_send;
        G_CompleteConstruction(site);
        gi.Write = old_write;
        gi.unicast = old_unicast;
    }
    study = G_AddResearch(site);
    study->upgrade = MAKEFOURCC('h','0','0','U');
    study->duration = 20.0f;
    study->progress = 5.0f;
    T_EQ(G_GetBuildQueue(site, queue, 4), 1);
    T_STREQ(queue[0].art, G_UIArtPath("TestUI\\Textures\\solid_white.blp"));
    T_FEQ(queue[0].progress, 0.25f, 0.001f);
    G_FreeResearch(site);

    /* Custom w3q research queue (level 1 and level 2 gar1) */
    res_ent = G_Spawn();
    G_SetUnitFlag(res_ent, UNIT_FLAG_TRAINING, true);
    study = G_AddResearch(res_ent);
    study->upgrade = MAKEFOURCC('R','0','0','Q');
    study->level = 1;
    study->duration = 10.0f;
    study->progress = 2.5f;
    site->build = res_ent;
    T_EQ(G_GetBuildQueue(site, queue, 4), 1);
    T_STREQ(queue[0].art, G_UIArtPath("TestUI\\Textures\\gather.blp"));
    T_FEQ(queue[0].progress, 0.25f, 0.001f);
    study->level = 2;
    T_EQ(G_GetBuildQueue(site, queue, 4), 1);
    T_STREQ(queue[0].art, G_UIArtPath("TestUI\\Textures\\solid_white.blp"));
    site->build = NULL;

    /* Custom w3u Hero revival queue */
    altar = SP_SpawnAtLocation(MAKEFOURCC('h','a','l','t'), 0, &(vec2_t){ 256, 0 });
    hero = SP_SpawnAtLocation(MAKEFOURCC('H','0','0','R'), 0, &(vec2_t){ 256, 64 });
    T_ASSERT(altar && hero);
    rev = G_AddRevival(hero);
    rev->reviving = true;
    rev->producer = altar;
    rev->progress = 1.0f;
    altar->build = hero;
    T_EQ(G_GetBuildQueue(altar, queue, 4), 1);
    T_STREQ(queue[0].art, G_UIArtPath("TestUI\\Textures\\gather.blp"));

    G_SetMapUpgradeOverrides(NULL);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

TEST(wc3_queue_icons, custom_w3u_cargo_and_hero_shortcut_show_icons) {
    static UnitAbilities_t const cargo_skills = { .abilList = "Sch5,Slo3,Sdro" };
    unitModification_t custom_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\gather.blp" },
    };
    unitModification_t stock_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\solid_white.blp" },
    };
    unitModification_t trig_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TRIGSTR_002" },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','0','C'),
          .numbeOfModifications = 1, .modifications = custom_icon },
        { .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = MAKEFOURCC('H','0','0','S'),
          .numbeOfModifications = 1, .modifications = trig_icon },
    };
    unitData_t stock[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .numbeOfModifications = 1, .modifications = stock_icon },
    };
    mapTrigStr_t str2 = { .id = 2, .text = "TestUI\\Textures\\gather.blp" };
    mapInfo_t mapinfo = {
        .num_userCreatedUnits = 2, .userCreatedUnits = custom,
        .num_originalUnits = 1, .originalUnits = stock,
        .strings = &str2,
    };
    mapInfo_t const *saved = level.mapinfo;
    SimpleInfoPanel_t simple = hud.simple;
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    stbIniCache_t skin;
    slkTestData_t *rows, *old_abilities;
    void (*old_write)(uint32_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image_index)(cstring_t) = game_test_media.ImageIndex;
    edict_t *zep, *u1, *u2, *hero;
    cargo_t *hold;

    reset_entities(); setup_test_world();
    skin = game.config.map_skin;
    game.config.map_skin = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.map_skin, "[CustomSkin]\nCargoBackdrop=Slot.blp\n"));
    rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;Y2;X1;K\"Sch5\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K8\nE\n");
    old_abilities = G_SetSLKRows("AbilityData", rows);
    FOR_LOOP(i, sizeof(simple) / sizeof(*frames)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);

    zep = SP_SpawnAtLocation(MAKEFOURCC('n','z','e','p'), 0, &(vec2_t){ 0, 0 });
    u1 = SP_SpawnAtLocation(MAKEFOURCC('h','0','0','C'), 0, &(vec2_t){ 0, 0 });
    u2 = SP_SpawnAtLocation(MAKEFOURCC('h','f','o','o'), 0, &(vec2_t){ 0, 0 });
    hero = SP_SpawnAtLocation(MAKEFOURCC('H','0','0','S'), 0, &(vec2_t){ 128, 0 });
    T_ASSERT(zep && u1 && u2 && hero);
    zep->data.UnitAbilities = &cargo_skills;
    hold = G_AddCargo(zep);
    hold->units[0] = u1;
    hold->units[1] = u2;
    hold->count = 2;

    qicp_cargo_count = 0;
    qicp_shortcut_count = 0;
    qicp_registered_count = 0;
    gi.Write = qicp_capture_write;
    gi.unicast = qicp_send;
    game_test_media.ImageIndex = qicp_image_index;

    UI_SetCurrentClient(&game.clients[0]);
    UI_WriteStart(LAYER_INFOPANEL);
    UI_WriteSingleInfo(zep, &game.clients[0]);
    UI_SetCurrentClient(NULL);

    UI_WriteUnitShortcutLayer(&g_edicts[0]);

    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.ImageIndex = old_image_index;
    hud.simple = simple;
    Stb_IniCacheFree(&game.config.map_skin);
    game.config.map_skin = skin;
    free_slk_rows(G_SetSLKRows("AbilityData", old_abilities));
    free_slk_rows(old_abilities);

    T_EQ(qicp_cargo_count, 2);
    T_EQ(qicp_cargo_images[0], qicp_find_registered(G_UIArtPath("TestUI\\Textures\\gather.blp")));
    T_EQ(qicp_cargo_images[1], qicp_find_registered(G_UIArtPath("TestUI\\Textures\\solid_white.blp")));
    T_EQ(qicp_shortcut_count, 1);
    T_EQ(qicp_shortcut_images[0], qicp_find_registered(G_UIArtPath("TestUI\\Textures\\gather.blp")));

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

TEST(wc3_construction_progress, autonomous_construction_tracks_timer_not_health) {
    uint32_t const kinds[] = {
        CONSTRUCTION_ORC, CONSTRUCTION_UNDEAD, CONSTRUCTION_NIGHTELF, CONSTRUCTION_NAGA, CONSTRUCTION_TINY
    };
    void (*old_write)(uint32_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    reset_entities(); setup_test_world();
    gi.Write = qicp_capture_write;
    gi.unicast = qicp_send;

    FOR_LOOP(k, sizeof(kinds) / sizeof(kinds[0])) {
        edict_t *worker = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0, 0);
        edict_t *building = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 128, 0);
        UnitBalance_t bal = *building->data.UnitBalance;
        gameQueueItem_t queue[2];
        construction_t *site;

        bal.buildTime = 10;
        bal.maxHealth = 1000.0f;
        building->data.UnitBalance = &bal;
        building->health.max_value = building->health.value = 1000.0f;
        building->svflags |= SVF_MONSTER;
        building->runtime.flags |= UNIT_BALANCE_BUILDING;

        switch (kinds[k]) {
        case CONSTRUCTION_ORC: T_ASSERT(G_StartOrcConstruction(worker, building)); break;
        case CONSTRUCTION_UNDEAD: T_ASSERT(G_StartUndeadConstruction(worker, building)); break;
        case CONSTRUCTION_NIGHTELF: T_ASSERT(G_StartNightElfConstruction(worker, building)); break;
        case CONSTRUCTION_NAGA: T_ASSERT(G_StartNagaConstruction(worker, building)); break;
        default: T_ASSERT(G_StartTinyConstruction(worker, building, 10.0f)); break;
        }
        building->build = building;
        site = G_GetConstruction(building);
        T_ASSERT(site != NULL);

        /* At start: life is 10% (100/1000), but progress bar MUST be 0% (not 10%). */
        T_FEQ(building->health.value, 100.0f, 0.01f);
        T_EQ(G_GetBuildQueue(building, queue, 2), 1);
        T_FEQ(queue[0].progress, 0.0f, 0.001f);
        T_EQ(queue[0].starttime, G_Time());
        T_EQ(queue[0].endtime, G_Time() + 10000);

        /* Advance 2 seconds (20%) then heal to full 1000/1000 HP: bar MUST stay at 20%! */
        FOR_LOOP(f, 2000 / FRAMETIME) {
            level.time += FRAMETIME;
            G_RunConstructionFrame(building);
        }
        G_SetHealth(building, 1000.0f);
        T_ASSERT(G_GetConstruction(building) != NULL);
        T_EQ(G_GetBuildQueue(building, queue, 2), 1);
        T_FEQ(queue[0].progress, 0.20f, 0.01f);
        T_EQ(queue[0].endtime - queue[0].starttime, 10000u);

        /* Advance to 5 seconds (50%) then deal 400 damage: bar MUST stay at 50%! */
        FOR_LOOP(f, 3000 / FRAMETIME) {
            level.time += FRAMETIME;
            G_RunConstructionFrame(building);
        }
        G_SetHealth(building, 600.0f);
        G_ConstructionDamaged(building, 400.0f);
        T_EQ(G_GetBuildQueue(building, queue, 2), 1);
        T_FEQ(queue[0].progress, 0.50f, 0.01f);

        /* Advance remaining 5 seconds: completes cleanly and releases inside worker. */
        FOR_LOOP(f, 5000 / FRAMETIME) {
            level.time += FRAMETIME;
            G_RunConstructionFrame(building);
        }
        T_NULL(G_GetConstruction(building));
        T_ASSERT(!(worker->s.renderfx & RF_HIDDEN));
        T_ASSERT(!G_UnitHasFlag(worker, UNIT_FLAG_PAUSED));
        G_FreeEdict(building);
        G_FreeEdict(worker);
    }

    /* Retail 1.29.2 probe-construct2: 300 damage at t=5s on 1000 HP Burrow finishes at 700 HP (not 1000). */
    {
        edict_t *worker = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0, 0);
        edict_t *building = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 128, 0);
        UnitBalance_t bal = *building->data.UnitBalance;
        bal.buildTime = 10;
        bal.maxHealth = 1000.0f;
        building->data.UnitBalance = &bal;
        building->health.max_value = building->health.value = 1000.0f;
        building->svflags |= SVF_MONSTER;
        building->runtime.flags |= UNIT_BALANCE_BUILDING;
        T_ASSERT(G_StartOrcConstruction(worker, building));
        building->build = building;
        FOR_LOOP(f, 5000 / FRAMETIME) { level.time += FRAMETIME; G_RunConstructionFrame(building); }
        G_SetHealth(building, building->health.value - 300.0f);
        G_ConstructionDamaged(building, 300.0f);
        FOR_LOOP(f, 5000 / FRAMETIME) { level.time += FRAMETIME; G_RunConstructionFrame(building); }
        T_NULL(G_GetConstruction(building));
        T_FEQ(building->health.value, 700.0f, 1.0f);
    }
    gi.Write = old_write;
    gi.unicast = old_unicast;
    reset_entities(); setup_test_world();
}

TEST(wc3_construction_progress, construction_does_not_regenerate_health) {
    edict_t *worker, *building;
    UnitBalance_t bal;
    void (*old_write)(uint32_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    reset_entities(); setup_test_world();
    gi.Write = qicp_capture_write;
    gi.unicast = qicp_send;
    worker = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0, 0);
    building = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 128, 0);
    bal = *building->data.UnitBalance;
    bal.buildTime = 10;
    bal.maxHealth = 1000.0f;
    bal.healthRegen = 200.0f;
    bal.healthRegenType = "always";
    building->data.UnitBalance = &bal;
    building->health.max_value = building->health.value = 1000.0f;
    building->svflags |= SVF_MONSTER;
    building->runtime.flags |= UNIT_BALANCE_BUILDING;

    T_ASSERT(G_StartOrcConstruction(worker, building));
    /* Measured in 1.29.2: buildings with uhpr=200/uhrt=always gain 0 regen during construction. */
    T_FEQ(G_HealthRegenRate(building), 0.0f, 0.001f);
    G_CompleteConstruction(building);
    G_SetHealth(building, 500.0f);
    T_FEQ(G_HealthRegenRate(building), 200.0f, 0.001f);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    reset_entities(); setup_test_world();
}

TEST(wc3_construction_progress, set_construction_progress_updates_life_and_panel) {
    edict_t *worker, *building;
    UnitBalance_t bal;
    gameQueueItem_t queue[2];
    void (*old_write)(uint32_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    reset_entities(); setup_test_world();
    gi.Write = qicp_capture_write;
    gi.unicast = qicp_send;
    worker = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0, 0);
    building = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 128, 0);
    bal = *building->data.UnitBalance;
    bal.buildTime = 10;
    bal.maxHealth = 1000.0f;
    building->data.UnitBalance = &bal;
    building->health.max_value = building->health.value = 1000.0f;
    building->svflags |= SVF_MONSTER;
    building->runtime.flags |= UNIT_BALANCE_BUILDING;

    T_ASSERT(G_StartOrcConstruction(worker, building));
    building->build = building;
    game.clients[0].connected = true;
    G_SelectEntity(&game.clients[0], building);
    game.clients[0].infopanel.count = -1;

    /* Measured in 1.29.2: SP25 -> 350.0, SP50 (even after damage) -> 600.0, SP75 -> 850.0. */
    G_SetConstructionProgress(building, 0.25f);
    T_FEQ(building->health.value, 350.0f, 0.01f);
    T_EQ(game.clients[0].infopanel.count, 0);
    T_EQ(G_GetBuildQueue(building, queue, 2), 1);
    T_FEQ(queue[0].progress, 0.25f, 0.001f);

    G_SetHealth(building, 131.4f);
    game.clients[0].infopanel.count = -1;
    G_SetConstructionProgress(building, 0.50f);
    T_FEQ(building->health.value, 600.0f, 0.01f);
    T_EQ(game.clients[0].infopanel.count, 0);
    T_EQ(G_GetBuildQueue(building, queue, 2), 1);
    T_FEQ(queue[0].progress, 0.50f, 0.001f);

    G_SetConstructionProgress(building, 0.75f);
    T_FEQ(building->health.value, 850.0f, 0.01f);

    G_SetConstructionProgress(building, 1.0f);
    T_NULL(G_GetConstruction(building));
    T_FEQ(building->health.value, 1000.0f, 0.01f);
    T_ASSERT(!(worker->s.renderfx & RF_HIDDEN));
    gi.Write = old_write;
    gi.unicast = old_unicast;
    reset_entities(); setup_test_world();
}

TEST(wc3_construction_progress, paused_autonomous_construction_sets_paused_flag) {
    edict_t *worker, *building;
    UnitBalance_t bal;
    gameQueueItem_t queue[2];

    reset_entities(); setup_test_world();
    worker = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0, 0);
    building = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 128, 0);
    bal = *building->data.UnitBalance;
    bal.buildTime = 10;
    bal.maxHealth = 1000.0f;
    building->data.UnitBalance = &bal;
    building->health.max_value = building->health.value = 1000.0f;
    building->svflags |= SVF_MONSTER;
    building->runtime.flags |= UNIT_BALANCE_BUILDING;

    T_ASSERT(G_StartOrcConstruction(worker, building));
    building->build = building;
    game.clients[0].connected = true;
    G_SelectEntity(&game.clients[0], building);

    FOR_LOOP(f, 2000 / FRAMETIME) { level.time += FRAMETIME; G_RunConstructionFrame(building); }
    game.clients[0].infopanel.count = -1;
    G_PauseUnit(building, true);
    T_EQ(game.clients[0].infopanel.count, 0);
    T_EQ(G_GetBuildQueue(building, queue, 2), 1);
    T_ASSERT(queue[0].flags & UI_BUILDQUEUE_ITEM_PAUSED);
    T_FEQ(queue[0].progress, 0.20f, 0.01f);

    FOR_LOOP(f, 3000 / FRAMETIME) { level.time += FRAMETIME; G_RunConstructionFrame(building); }
    T_EQ(G_GetBuildQueue(building, queue, 2), 1);
    T_ASSERT(queue[0].flags & UI_BUILDQUEUE_ITEM_PAUSED);
    T_FEQ(queue[0].progress, 0.20f, 0.01f);

    game.clients[0].infopanel.count = -1;
    G_PauseUnit(building, false);
    T_EQ(game.clients[0].infopanel.count, 0);
    T_EQ(G_GetBuildQueue(building, queue, 2), 1);
    T_ASSERT(!(queue[0].flags & UI_BUILDQUEUE_ITEM_PAUSED));
    T_FEQ(queue[0].progress, 0.20f, 0.01f);
    reset_entities(); setup_test_world();
}

#endif
