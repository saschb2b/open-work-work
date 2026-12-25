/* The label over the thing under the cursor, as each viewer reads it (#3011). Measured in 1.29.2 with
 * tools/parity/probes/input-hover-label.j: another player's unit carries its owner's name in the relation's colour and
 * never its type, your own unit no label, and the unit's own name is for Heroes, mines, Neutral Hostile and the
 * neutral buildings with a minimap icon. Ours named every unit by its type in white. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../core/g_strings.h"
#include "../hud/hover_label.h"
#include "../hud/hud_local.h"
#include "../player/player_name.h"
#include "../script/jass_item_text.h"

#define HOL_OWNER 1 // player slot owning the units under the cursor
#define HOL_SHARED 2 // player slot the owner shares control with
#define HOL_ALLY 3 // player slot allied with the owner, no shared control
#define HOL_ENEMY 4 // player slot at war with the owner
#define HOL_FOOTMAN MAKEFOURCC('h','f','o','o')
#define HOL_PALADIN MAKEFOURCC('H','p','a','l')
#define HOL_FARM MAKEFOURCC('h','h','o','u')
#define HOL_CLAWS MAKEFOURCC('r','a','t','c')
#define HOL_GREEN "|cff00ff00" // [SelectionCircle] ColorFriend, the fixture's stock value
#define HOL_YELLOW "|cffffff00" // [SelectionCircle] ColorNeutral
#define HOL_RED "|cffff0000" // [SelectionCircle] ColorEnemy
#define HOL_LONG "The Kingdom of Stormwind and all its Allies" // 43 bytes: longer than one 32-byte slot of the name pool
#define HOL_UMLAUT "K\xC3\xB6nigreich der Gr\xC3\xB6\xC3\x9F" "en \xC3\x9C" "berlegenheit" // UTF-8 past one slot

static UnitUI_t const hol_icon = { .neutralBuildingMinimapIcon = true };
static UnitUI_t const hol_plain = { .neutralBuildingMinimapIcon = false };

static void hol_world(void) {
    static cstring_t const names[] = { "Alpha", "Bravo", "Charlie", "Delta", "Echo" };
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, MAX_PLAYERS) game.clients[i].ps.number = i, game.clients[i].jass.name[0] = '\0';
    FOR_LOOP(i, sizeof(names) / sizeof(names[0])) strlcpy(game.clients[i].jass.name, names[i], sizeof(game.clients[i].jass.name));
    FOR_LOOP(i, 2) {
        uint32_t const other = i ? HOL_ALLY : HOL_SHARED;
        G_SetPlayerAlliance(&game.clients[HOL_OWNER].ps, &game.clients[other].ps, ALLIANCE_PASSIVE, true);
        G_SetPlayerAlliance(&game.clients[other].ps, &game.clients[HOL_OWNER].ps, ALLIANCE_PASSIVE, true);
    }
    G_SetPlayerAlliance(&game.clients[HOL_OWNER].ps, &game.clients[HOL_SHARED].ps, ALLIANCE_SHARED_CONTROL, true);
}

static edict_t *hol_unit(uint32_t class_id, uint32_t player) {
    edict_t *ent = alloc_test_unit(class_id, 0, 0);
    ent->svflags |= SVF_MONSTER;
    ent->s.flags |= EF_UNIT;
    ent->s.model = 1;
    ent->s.player = player;
    ent->health.max_value = ent->health.value = 100.0f;
    return ent;
}

static edict_t *hol_building(uint32_t class_id, uint32_t player, UnitUI_t const *ui) {
    edict_t *ent = hol_unit(class_id, player);
    ent->s.flags |= EF_BUILDING;
    ent->data.UnitUI = ui;
    return ent;
}

/* A text of the pool behind the labels: slots of 32 bytes, a longer text in consecutive slots of one configstring. */
static cstring_t hol_pool_text(uint16_t packed) {
    static char pool[MAX_PATHLEN];
    if (!packed) return "";
    cstring_t const cs = gi.GetConfigstring(CS_GENERAL + (packed - 1u) / ENT_NAMES_PER_CS);
    strlcpy(pool, cs ? cs : "", sizeof(pool));
    entity_name_pool_decode(pool);
    return pool + (packed - 1u) % ENT_NAMES_PER_CS * ENT_NAME_SLOT_SIZE;
}

/* The label as the viewer's client shows it: the owner's line beside a Hero's level, the name, then the "Level" or
 * "Gold:" line the client adds from hover_value. "" is no label. */
static cstring_t hol_label(uint32_t viewer, edict_t const *ent) {
    static char out[2][MAX_PATHLEN * 2];
    static uint32_t turn;
    string_t const text = out[turn++ % 2];
    entityState_t state = ent->s;
    globals.CustomizeEntity(viewer, ent, &state);
    uint32_t const value = state.hover_value;
    bool const labelled = value & ENT_HOVER_LABELED_VALUE;
    if (!state.name) return value ? "a value without a name" : "";
    *text = '\0';
    if (labelled && ENT_HOVER_LINE(value)) snprintf(text, sizeof(out[0]), "%s\n", hol_pool_text((uint16_t)ENT_HOVER_LINE(value)));
    strlcat(text, hol_pool_text(state.name), sizeof(out[0]));
    if (labelled) snprintf(text + strlen(text), sizeof(out[0]) - strlen(text), "\nLevel %u", (unsigned)(value & ENT_HOVER_NUMBER_MASK));
    else if (value) snprintf(text + strlen(text), sizeof(out[0]) - strlen(text), "\nGold: %u", (unsigned)(value - 1));
    return text;
}

static uint32_t hol_flags(uint32_t viewer, edict_t const *ent) {
    entityState_t state = ent->s;
    globals.CustomizeEntity(viewer, ent, &state);
    return state.flags;
}

static bool hol_bar(uint32_t viewer, edict_t const *ent) { return hol_flags(viewer, ent) & EF_HOVER_HEALTH; }

TEST(wc3_hover_label, each_viewer_reads_the_owner_and_not_the_type) {
    hol_world();
    edict_t const *foot = hol_unit(HOL_FOOTMAN, HOL_OWNER);
    edict_t const *farm = hol_building(HOL_FARM, HOL_OWNER, &hol_plain);
    edict_t const *shop = hol_building(HOL_FARM, HOL_OWNER, &hol_icon);
    edict_t const *const units[] = { foot, farm, shop };
    FOR_LOOP(i, sizeof(units) / sizeof(units[0])) {
        T_STREQ(hol_label(HOL_OWNER, units[i]), "");
        T_STREQ(hol_label(HOL_SHARED, units[i]), HOL_GREEN "Bravo|r");
        T_STREQ(hol_label(HOL_ALLY, units[i]), HOL_YELLOW "Bravo|r");
        T_STREQ(hol_label(HOL_ENEMY, units[i]), HOL_RED "Bravo|r");
        T_ASSERT(hol_bar(HOL_OWNER, units[i]));
    }
}

/* A Hero keeps its proper name and level under the owner's name; its own player reads only those two. */
TEST(wc3_hover_label, a_hero_is_named_under_its_owner) {
    hol_world();
    edict_t *hero = hol_unit(HOL_PALADIN, HOL_OWNER);
    hero->unit_state->proper_name = G_InternAnimationName("Aurrius");
    hero->unit_state->hero.level = 3;
    T_STREQ(hol_label(HOL_OWNER, hero), "Aurrius\nLevel 3");
    T_STREQ(hol_label(HOL_SHARED, hero), HOL_GREEN "Bravo|r\nAurrius\nLevel 3");
    T_STREQ(hol_label(HOL_ALLY, hero), HOL_YELLOW "Bravo|r\nAurrius\nLevel 3");
    T_STREQ(hol_label(HOL_ENEMY, hero), HOL_RED "Bravo|r\nAurrius\nLevel 3");
    hero->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    T_STREQ(hol_label(HOL_ENEMY, hero), "Aurrius\nLevel 3");
    hero->s.player = PLAYER_NEUTRAL_PASSIVE;
    T_STREQ(hol_label(HOL_ENEMY, hero), "Aurrius\nLevel 3");
}

/* A mine shows its name and gold to everybody, another player's under the owner's name. */
TEST(wc3_hover_label, a_mine_shows_its_gold_to_everybody) {
    char want[128];
    hol_world();
    edict_t *mine = hol_building(HOL_FARM, HOL_OWNER, &hol_plain);
    cstring_t const name = G_UnitDisplayName(mine);
    mine->s.flags |= EF_RESOURCE_SOURCE;
    mine->resources = 12500;
    G_SetUnitFlag(mine, UNIT_FLAG_INVULNERABLE, true);
    snprintf(want, sizeof(want), "%s\nGold: 12500", name);
    T_STREQ(hol_label(HOL_OWNER, mine), want);
    snprintf(want, sizeof(want), HOL_RED "Bravo|r\n%s\nGold: 12500", name);
    T_STREQ(hol_label(HOL_ENEMY, mine), want);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->resources = 0;
    snprintf(want, sizeof(want), "%s\nGold: 0", name);
    T_STREQ(hol_label(HOL_ENEMY, mine), want);
}

/* A Haunted or Entangled Gold Mine on no mine, as CreateUnit places it, says "Gold: 0" rather than nothing. */
TEST(wc3_hover_label, a_mine_building_without_a_mine_has_no_gold) {
    static UnitAbilities_t const haunted = { .abilList = "Abgm" }, entangled = { .abilList = "Aegm,Aenc" };
    char want[128];
    hol_world();
    edict_t *mine = hol_building(HOL_FARM, HOL_OWNER, &hol_plain);
    FOR_LOOP(i, 2) {
        mine->data.UnitAbilities = i ? &entangled : &haunted;
        snprintf(want, sizeof(want), "%s\nGold: 0", G_UnitDisplayName(mine));
        T_STREQ(hol_label(HOL_OWNER, mine), want);
        snprintf(want, sizeof(want), HOL_YELLOW "Bravo|r\n%s\nGold: 0", G_UnitDisplayName(mine));
        T_STREQ(hol_label(HOL_ALLY, mine), want);
    }
}

/* 1.29.2's pointer is yellow over every mine, whoever owns it (#3091). The client knows a mine by the flag a Gold Mine's
 * type has; a Haunted or Entangled one went without and took its owner's colour. */
TEST(wc3_hover_label, every_mine_is_marked_for_the_pointer) {
    static UnitAbilities_t const haunted = { .abilList = "Abgm" }, entangled = { .abilList = "Aegm,Aenc" };
    static uint32_t const owners[] = { HOL_OWNER, PLAYER_NEUTRAL_AGGRESSIVE, PLAYER_NEUTRAL_PASSIVE };
    hol_world();
    FOR_LOOP(i, sizeof(owners) / sizeof(owners[0])) {
        edict_t *building = hol_building(HOL_FARM, owners[i], &hol_plain);
        T_ASSERT(!(hol_flags(HOL_OWNER, building) & EF_RESOURCE_SOURCE));
        building->data.UnitAbilities = &haunted;
        T_ASSERT(hol_flags(HOL_OWNER, building) & EF_RESOURCE_SOURCE);
        building->data.UnitAbilities = &entangled;
        T_ASSERT(hol_flags(HOL_ENEMY, building) & EF_RESOURCE_SOURCE);
    }
}

/* An item on the ground carries the profile's Name in the install's language; it showed ItemData.slk's English comment
 * ("potion of healing"). A script's BlzSetItemName counts, as in the inventory. */
TEST(wc3_hover_label, an_item_shows_its_localized_name) {
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X2;Y2;D0\n"
        "C;X1;Y1;K\"itemID\"\nC;X2;K\"comment\"\n"
        "C;X1;Y2;K\"ratc\"\nC;X2;K\"English test claws\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("ItemData", rows);
    edict_t item = { .inuse = true, .class_id = HOL_CLAWS, .targtype = TARG_ITEM, .s = { .model = 1 } };
    item_t rec = { .in_world = true };
    hol_world();
    G_AttachComponent(&item, &rec.component, COMPONENT_ITEM);
    T_STREQ(hol_label(HOL_OWNER, &item), "English test claws");
    T_ASSERT(G_TestPushAbilityConfig("[ratc]\nName=Klauen der Gr\xC3\xB6\xC3\x9F" "e +12\n"));
    T_STREQ(hol_label(HOL_OWNER, &item), "Klauen der Gr\xC3\xB6\xC3\x9F" "e +12");
    G_SetItemTextOverride(HOL_CLAWS, ITEM_TEXT_NAME, "Uthers Klauen");
    T_STREQ(hol_label(HOL_OWNER, &item), "Uthers Klauen");
    G_ClearItemTextOverrides();
    G_TestPopAbilityConfig();
    G_SetSLKRows("ItemData", old);
    free_slk_rows(rows);
}

/* Creeps have no owner worth naming: their own name in white and the level, towers included, unless it is 0 (a ward, a
 * farm). A hostile mine keeps its gold to itself. */
TEST(wc3_hover_label, neutral_hostile_shows_name_and_level) {
    static UnitBalance_t balance;
    char want[128];
    hol_world();
    strlcpy(game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.name, "The Creeps", sizeof(game.clients[0].jass.name));
    edict_t *creep = hol_unit(HOL_FOOTMAN, PLAYER_NEUTRAL_AGGRESSIVE);
    balance = *creep->data.UnitBalance;
    balance.level = 3;
    creep->data.UnitBalance = &balance;
    snprintf(want, sizeof(want), "%s\nLevel 3", G_UnitDisplayName(creep));
    T_STREQ(hol_label(HOL_OWNER, creep), want);
    edict_t *farm = hol_building(HOL_FARM, PLAYER_NEUTRAL_AGGRESSIVE, &hol_plain);
    farm->data.UnitBalance = &balance;
    snprintf(want, sizeof(want), "%s\nLevel 3", G_UnitDisplayName(farm));
    T_STREQ(hol_label(HOL_OWNER, farm), want);
    balance.level = 0;
    T_STREQ(hol_label(HOL_OWNER, creep), G_UnitDisplayName(creep));
    T_STREQ(hol_label(HOL_OWNER, farm), G_UnitDisplayName(farm));
    farm->s.flags |= EF_RESOURCE_SOURCE;
    farm->resources = 12500;
    T_STREQ(hol_label(HOL_OWNER, farm), G_UnitDisplayName(farm));
}

/* Critters, villagers and town buildings stay unnamed, also when a script names their player; Neutral Passive's shops,
 * fountains and other buildings with UnitUI.slk's nbmmIcon show what they are, a neutral victim's do not. */
TEST(wc3_hover_label, neutral_passive_names_only_its_special_buildings) {
    static uint32_t const players[] = { PLAYER_NEUTRAL_PASSIVE, PLAYER_NEUTRAL_VICTIM, PLAYER_NEUTRAL_EXTRA };
    hol_world();
    FOR_LOOP(i, sizeof(players) / sizeof(players[0])) {
        strlcpy(game.clients[players[i]].jass.name, "The Village", sizeof(game.clients[0].jass.name));
        T_STREQ(hol_label(HOL_OWNER, hol_unit(HOL_FOOTMAN, players[i])), "");
        T_STREQ(hol_label(HOL_OWNER, hol_building(HOL_FARM, players[i], &hol_plain)), "");
        edict_t const *shop = hol_building(HOL_FARM, players[i], &hol_icon);
        T_STREQ(hol_label(HOL_OWNER, shop), i ? "" : G_UnitDisplayName(shop));
    }
}

/* GetPlayerName says "Player 3" of a slot nobody plays, the label says nothing until a script names it. */
TEST(wc3_hover_label, an_empty_slot_has_no_name_until_a_script_gives_one) {
    mapPlayer_t slot = { .used = false };
    gameClient_t *client = game.clients + HOL_ENEMY;
    mapPlayer_t const *const saved = client->mapplayer;
    hol_world();
    edict_t const *foot = hol_unit(HOL_FOOTMAN, HOL_ENEMY);
    edict_t *hero = hol_unit(HOL_PALADIN, HOL_ENEMY);
    hero->unit_state->proper_name = G_InternAnimationName("Aurrius");
    client->mapplayer = &slot;
    G_PlayerSlotName(client, &slot, "Tony");
    T_ASSERT(*client->jass.name && strcmp(client->jass.name, "Tony"));
    T_STREQ(hol_label(HOL_OWNER, foot), "");
    T_STREQ(hol_label(HOL_OWNER, hero), "Aurrius\nLevel 1");
    strlcpy(client->jass.name, "Echo", sizeof(client->jass.name));
    T_STREQ(hol_label(HOL_OWNER, foot), HOL_RED "Echo|r");
    /* The map's own player, called by the same words: somebody plays it, so the name counts. */
    slot.used = true, slot.playerType = kPlayerTypeHuman;
    G_PlayerSlotName(client, NULL, NULL);
    T_ASSERT(strstr(hol_label(HOL_OWNER, foot), client->jass.name) != NULL);
    client->jass.name[0] = '\0';
    T_STREQ(hol_label(HOL_OWNER, foot), "");
    client->mapplayer = saved;
}

/* A rename, a changed alliance and a taken unit show in the next snapshot; a colour inside the name ends in the
 * relation's colour again, where a bare |r would turn the rest white. */
TEST(wc3_hover_label, the_label_follows_names_and_alliances) {
    hol_world();
    edict_t *foot = hol_unit(HOL_FOOTMAN, HOL_OWNER);
    T_STREQ(hol_label(HOL_ENEMY, foot), HOL_RED "Bravo|r");
    strlcpy(game.clients[HOL_OWNER].jass.name, "|cff00ffffCy|ran |Rname", sizeof(game.clients[0].jass.name));
    T_STREQ(hol_label(HOL_ENEMY, foot), HOL_RED "|cff00ffffCy" HOL_RED "an " HOL_RED "name|r");
    T_STREQ(hol_label(HOL_ALLY, foot), HOL_YELLOW "|cff00ffffCy" HOL_YELLOW "an " HOL_YELLOW "name|r");
    strlcpy(game.clients[HOL_OWNER].jass.name, "Bravo", sizeof(game.clients[0].jass.name));
    G_SetPlayerAlliance(&game.clients[HOL_ENEMY].ps, &game.clients[HOL_OWNER].ps, ALLIANCE_PASSIVE, true);
    T_STREQ(hol_label(HOL_ENEMY, foot), HOL_YELLOW "Bravo|r");
    foot->s.player = HOL_ENEMY;
    T_STREQ(hol_label(HOL_ENEMY, foot), "");
    T_STREQ(hol_label(HOL_OWNER, foot), HOL_RED "Echo|r");
}

/* Names longer than a pool slot arrive whole, in English and German; they were cut after 31 bytes, which could also
 * split an umlaut. */
TEST(wc3_hover_label, long_names_arrive_whole) {
    hol_world();
    edict_t *foot = hol_unit(HOL_FOOTMAN, HOL_OWNER), *hero = hol_unit(HOL_PALADIN, HOL_OWNER);
    hero->unit_state->proper_name = G_InternAnimationName(HOL_UMLAUT);
    strlcpy(game.clients[HOL_OWNER].jass.name, HOL_LONG, sizeof(game.clients[0].jass.name));
    T_STREQ(hol_label(HOL_ENEMY, foot), HOL_RED HOL_LONG "|r");
    T_STREQ(hol_label(HOL_ENEMY, hero), HOL_RED HOL_LONG "|r\n" HOL_UMLAUT "\nLevel 1");
    strlcpy(game.clients[HOL_OWNER].jass.name, HOL_UMLAUT, sizeof(game.clients[0].jass.name));
    T_STREQ(hol_label(HOL_ALLY, foot), HOL_YELLOW HOL_UMLAUT "|r");
    T_STREQ(hol_label(HOL_OWNER, hero), HOL_UMLAUT "\nLevel 1");
}

/* 1.29.2 keeps the bar of a unit made invulnerable, by Avul or by script, and drops a building's. */
TEST(wc3_hover_label, only_invulnerable_buildings_lose_the_bar) {
    hol_world();
    edict_t *foot = hol_unit(HOL_FOOTMAN, HOL_OWNER), *farm = hol_building(HOL_FARM, HOL_OWNER, &hol_plain);
    FOR_LOOP(viewer, HOL_ENEMY + 1) T_ASSERT(hol_bar(viewer, foot) && hol_bar(viewer, farm));
    G_SetUnitFlag(foot, UNIT_FLAG_INVULNERABLE, true);
    G_SetUnitFlag(farm, UNIT_FLAG_INVULNERABLE, true);
    FOR_LOOP(viewer, HOL_ENEMY + 1) T_ASSERT(hol_bar(viewer, foot) && !hol_bar(viewer, farm));
}

/* A breakable object keeps its bar when a script makes it invulnerable (#3089), unlike a building. */
TEST(wc3_hover_label, an_invulnerable_gate_keeps_its_bar) {
    static DestructableData_t const row = { .file = "Gate.mdx", .displayName = "Gate", .selectable = true };
    destructable_t component = { 0 };
    edict_t gate = { .inuse = true, .svflags = SVF_STATIC_SCENERY, .targtype = TARG_DEBRIS, .s.model = 1,
        .class_id = MAKEFOURCC('L','T','g','1'), .data.DestructableData = &row,
        .health = { .value = 500, .max_value = 500 } };
    hol_world();
    G_AttachComponent(&gate, &component.component, COMPONENT_DESTRUCTABLE);
    T_ASSERT(hol_bar(HOL_OWNER, &gate));
    T_STREQ(hol_label(HOL_OWNER, &gate), "Gate");
    G_SetUnitFlag(&gate, UNIT_FLAG_INVULNERABLE, true);
    T_ASSERT(hol_bar(HOL_OWNER, &gate));
    T_STREQ(hol_label(HOL_OWNER, &gate), "Gate");
}

/* Debris whose row is not selectable (a Cityscape building, spikes, a wharf) is scenery under the cursor in TFT: no
 * name, no bar and no ring (input-label-view.j, s37 and s38). Ours named it. */
static cstring_t hol_expansion(cstring_t name, cstring_t fallback) {
    return name && !strcmp(name, "fs_expansion") ? "1" : fallback;
}

TEST(wc3_hover_label, unselectable_debris_is_scenery) {
    static DestructableData_t const row = { .file = "Wharf.mdx", .displayName = "Wharf" };
    cstring_t (*cvar)(cstring_t, cstring_t) = gi.CvarString;
    destructable_t component = { 0 };
    edict_t wharf = { .inuse = true, .svflags = SVF_STATIC_SCENERY, .targtype = TARG_DEBRIS, .s.model = 1,
        .class_id = MAKEFOURCC('A','T','w','f'), .data.DestructableData = &row,
        .health = { .value = 500, .max_value = 500 } };
    hol_world();
    G_AttachComponent(&wharf, &component.component, COMPONENT_DESTRUCTABLE);
    gi.CvarString = hol_expansion;
    T_STREQ(hol_label(HOL_OWNER, &wharf), "");
    T_ASSERT(!hol_bar(HOL_OWNER, &wharf));
    gi.CvarString = cvar;
}

/* The places of a transport show to its owner alone, and only while someone is inside (input-label-view.j, s20 to s25). */
TEST(wc3_hover_label, cargo_shows_to_the_owner_of_a_loaded_holder) {
    static UnitAbilities_t const abilities = { .abilList = "Abun" };
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\nC;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;Y2;X1;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K1\nC;X4;K4\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    cargo_t cargo = { .count = 0 };
    hol_world();
    edict_t *burrow = hol_building(MAKEFOURCC('o','t','r','b'), HOL_OWNER, &hol_plain);
    burrow->data.UnitAbilities = &abilities;
    G_AttachComponent(burrow, &cargo.component, COMPONENT_CARGO);
    FOR_LOOP(i, 2) cargo.units[i] = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0.0f, 0.0f);
    FOR_LOOP(count, 3) {
        cargo.count = count;
        FOR_LOOP(viewer, HOL_ENEMY + 1) {
            entityState_t state = burrow->s;
            globals.CustomizeEntity(viewer, burrow, &state);
            T_EQ(state.stats[ENT_CARGO], count && viewer == HOL_OWNER ? EntityCargoPack(count, 4) : 0);
        }
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

static void hol_clear_pool(void) {
    FOR_LOOP(i, CS_MAX_NAMES / ENT_NAMES_PER_CS) gi.configstring(CS_GENERAL + i, "");
    G_ResetStringCaches();
}

TEST(wc3_hover_label, pool_texts_of_every_length_stay_apart) {
    enum { FIRST = 25, LAST = 70 }; // bytes: below one slot, its edges at 31, 32 and 33, two slots and over
    char text[LAST + 1];
    uint16_t packed[LAST + 1];
    hol_world();
    hol_clear_pool();
    for (uint32_t len = FIRST; len <= LAST; len++) {
        memset(text, 'a' + len % 26, len), text[len] = '\0';
        packed[len] = G_NameConfigstring(text);
        T_ASSERT(packed[len] > 0);
    }
    for (uint32_t len = FIRST; len <= LAST; len++) {
        memset(text, 'a' + len % 26, len), text[len] = '\0';
        T_STREQ(hol_pool_text(packed[len]), text);
        T_EQ(G_NameConfigstring(text), packed[len]);
        G_ResetStringCaches();
        T_EQ(G_NameConfigstring(text), packed[len]);
    }
    hol_clear_pool();
}

/* Texts past a whole configstring are cut between characters; a full pool gives no label instead of another's. */
TEST(wc3_hover_label, pool_cuts_at_a_character_and_reports_a_full_table) {
    char text[MAX_PATHLEN + 64];
    uint32_t stored = 0;
    hol_world();
    hol_clear_pool();
    FOR_LOOP(i, sizeof(text) / 2) memcpy(text + i * 2, "\xC3\xBC", 2);
    text[sizeof(text) - 2] = '\0';
    uint16_t const cut = G_NameConfigstring(text);
    T_EQ(strlen(hol_pool_text(cut)), MAX_PATHLEN - 2);
    T_EQ(G_NameConfigstring(text), cut);
    FOR_LOOP(i, CS_MAX_NAMES) {
        snprintf(text, sizeof(text), "Two slots for the label number %04u", (unsigned)i);
        if (!G_NameConfigstring(text)) break;
        stored++;
    }
    T_EQ(stored, (CS_MAX_NAMES - ENT_NAMES_PER_CS) / 2);
    T_EQ(G_NameConfigstring("one more label that does not fit into the pool"), 0);
    T_STREQ(hol_pool_text(G_NameConfigstring("Two slots for the label number 0000")), "Two slots for the label number 0000");
    hol_clear_pool();
}

/* Slots of the pool that hold a text, and whether one of them holds this one. */
static uint32_t hol_pool_count(cstring_t text) {
    uint32_t count = 0;
    FOR_LOOP(i, CS_MAX_NAMES) {
        cstring_t const cs = gi.GetConfigstring(CS_GENERAL + i / ENT_NAMES_PER_CS);
        size_t const at = i % ENT_NAMES_PER_CS * ENT_NAME_SLOT_SIZE;
        if (!cs || strlen(cs) <= at || entity_name_slot_empty(cs + at)) continue;
        count += !text || entity_name_slot_equals(cs + at, text);
    }
    return count;
}

static uint32_t hol_sets; /* configstrings set, each of which reaches every client */
static __typeof__(gi.configstring) hol_old_set;
static void hol_set(uint32_t index, cstring_t value) { hol_sets++, hol_old_set(index, value); }

/* A first sight sends nothing (#2207). A Hero's label was one text for each player and Hero, which came with its first
 * use and told every client who had just been met. */
TEST(wc3_hover_label, a_first_sight_names_nothing) {
    static UnitAbilities_t const haunted = { .abilList = "Abgm" };
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X2;Y2;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
        "C;X1;Y2;K\"ugol\"\nC;X2;K\"Abgm\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("UnitAbilities", rows);
    char want[128];
    hol_world();
    hol_clear_pool();
    edict_t *hero = hol_unit(HOL_PALADIN, HOL_OWNER);
    edict_t *mine = hol_building(MAKEFOURCC('u','g','o','l'), HOL_OWNER, &hol_plain);
    edict_t const *const units[] = { hol_unit(HOL_FOOTMAN, HOL_OWNER), hero, mine };
    mine->data.UnitAbilities = &haunted;
    hero->unit_state->proper_name = G_InternAnimationName("Aurrius");
    FOR_LOOP(i, HOL_ENEMY + 1) UI_NameHoverOwner(i);
    G_NameConfigstring("Aurrius"); /* as the map's start names every Hero's (G_NameHeroes) and unit's name */
    G_NameConfigstring(G_UnitDisplayName(mine));
    hol_sets = 0, hol_old_set = gi.configstring, gi.configstring = hol_set;
    FOR_LOOP(viewer, HOL_ENEMY + 1)
        FOR_LOOP(i, sizeof(units) / sizeof(units[0])) hol_label(viewer, units[i]);
    gi.configstring = hol_old_set;
    T_EQ(hol_sets, 0);
    T_STREQ(hol_label(HOL_ENEMY, hero), HOL_RED "Bravo|r\nAurrius\nLevel 1");
    snprintf(want, sizeof(want), HOL_RED "Bravo|r\n%s\nGold: 0", G_UnitDisplayName(mine));
    T_STREQ(hol_label(HOL_ENEMY, mine), want);
    G_SetSLKRows("UnitAbilities", old);
    free_slk_rows(rows);
    hol_clear_pool();
}

/* A map that counts kills in its players' names names the new lines at once and gives the old ones back, except those of
 * another player with the old name: the computers of a game share one. */
TEST(wc3_hover_label, a_new_name_takes_the_place_of_the_old_one) {
    hol_world();
    hol_clear_pool();
    strlcpy(game.clients[HOL_ALLY].jass.name, "Bravo", sizeof(game.clients[0].jass.name));
    FOR_LOOP(i, HOL_ENEMY + 1) UI_NameHoverOwner(i);
    uint32_t const lines = hol_pool_count(HOL_RED "Bravo|r"), before = hol_pool_count(NULL);
    T_EQ(lines, 1);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i == 300\n"
        "    call SetPlayerName(Player(1), \"Bravo \" + I2S(i))\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    T_EQ(hol_pool_count(HOL_RED "Bravo|r"), 1);
    T_EQ(hol_pool_count(HOL_RED "Bravo 298|r"), 0);
    T_EQ(hol_pool_count(HOL_RED "Bravo 299|r"), 1);
    T_ASSERT(hol_pool_count(NULL) > before && hol_pool_count(NULL) <= before * 2);
    T_STREQ(hol_label(HOL_ENEMY, hol_unit(HOL_FOOTMAN, HOL_OWNER)), HOL_RED "Bravo 299|r");
    hol_clear_pool();
}

static uiNameTag_t hol_tag; /* the label's payload in the last written hover layout */

static void hol_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && frame->flags.type == FT_NAMETAG) hol_tag = *(uiNameTag_t const *)frame->buffer.data;
}

static void hol_unicast(edict_t *ent) { (void)ent; }
static int hol_font(cstring_t name, uint32_t size) { (void)name; return (int)size; } /* a font's index is its size */

/* 1.29.2 at 1600x1200 writes the lines at MiscUI.txt's UnitTipUnitName height, 31.5 px apart, in a box 46 px tall for one
 * (#2987). Ours were a tenth smaller, in the HUD's font of 0.010. */
TEST(wc3_hover_label, its_lines_have_the_height_and_the_distance_of_the_data) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*unicast)(edict_t *) = gi.unicast;
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    hol_world();
    G_SetClientConnected(&g_edicts[0], true);
    hol_tag = (uiNameTag_t){ 0 };
    gi.Write = hol_write, gi.unicast = hol_unicast, game_test_media.FontIndex = hol_font;
    UI_WriteHoverLayout(&g_edicts[0]);
    gi.Write = write, gi.unicast = unicast, game_test_media.FontIndex = font;
    float const line = hol_tag.text.lineheight / (float)UI_FRAMEPOINT_SCALE;
    T_EQ(hol_tag.text.font, 12u); /* the fixture's 0.012 */
    T_FEQ(line, 0.01575f, 0.0001f);
    T_FEQ(line + 2.0f * hol_tag.padding_y, 0.023f, 0.0001f);
}

#endif
