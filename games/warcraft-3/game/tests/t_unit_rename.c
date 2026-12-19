#ifdef BZ_TESTS
/*
 * t_unit_rename.c — BlzSetUnitName and BlzSetHeroProperName (1.29.2 natives, declared by share/Scripts/common.txt
 * where a data set's common.j lacks them).
 *
 * A tower-defense map written in plain JASS names ten neutral-passive Heroes with BlzSetHeroProperName and a spawned
 * boss with BlzSetUnitName, in UTF-8 with umlauts. Each name belongs to that one unit: GetUnitName and
 * GetHeroProperName read it back, the info panel, world hover and Hero bar show it, other units of the type keep the
 * type's Name, and a save keeps it. BlzSetHeroProperName does nothing on a unit that is no Hero.
 *
 * Fixture: hfoo (footman) and Hpal (a Hero: its UnitBalance row has STR/AGI/INT). The names are no retail names.
 */

#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass_reforged(cstring_t src);
void setup_test_world(void);
void reset_entities(void);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define RENAME_BOSS "Frau R\xc3\xa4ger die Herzliche" /* UTF-8, as the map's script stores it */

/* The units the scripts below create, in creation order per owner and type. */
static edict_t *rename_unit(uint32_t player, uint32_t class_id, uint32_t nth) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id && g_edicts[i].s.player == player && !nth--)
            return g_edicts + i;
    return NULL;
}

/* The world-hover name the snapshot carries for this viewer: an index into the CS_GENERAL name pool. */
static bool rename_hover_shows(edict_t *ent, cstring_t name) {
    entityState_t state = { .number = ent->s.number, .flags = EF_UNIT };
    cstring_t pool;
    uint32_t index;
    globals.CustomizeEntity(0, ent, &state);
    if (!state.name) return false;
    index = state.name - 1u;
    pool = gi.GetConfigstring(CS_GENERAL + index / ENT_NAMES_PER_CS);
    return pool && entity_name_slot_equals(pool + index % ENT_NAMES_PER_CS * ENT_NAME_SLOT_SIZE, name);
}

/* Texts of the info-panel frames the game serializes, in write order. */
static char rename_written[16][128];
static uint32_t rename_written_count;

static void rename_capture_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || !frame->text || rename_written_count >= 16) return;
    strlcpy(rename_written[rename_written_count++], frame->text, sizeof(rename_written[0]));
}
static void rename_ignore_unicast(edict_t *ent) { (void)ent; }

static bool rename_was_written(cstring_t text) {
    FOR_LOOP(i, rename_written_count) if (!strcmp(rename_written[i], text)) return true;
    return false;
}

/* Sends one unit's info panel to player 0 through the legacy InfoPanelUnitDetail binding (the fixture archive has no
 * HUD FDF, so the test supplies its two text frames) and records what was written. */
static void rename_send_info_panel(edict_t *viewer, edict_t *unit) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    rename_written_count = 0;
    gi.Write = rename_capture_write, gi.unicast = rename_ignore_unicast;
    UI_SendInfoPanel(viewer, &unit, 1);
    gi.Write = old_write, gi.unicast = old_unicast;
}

/* The map's start-up: ten neutral-passive Heroes named one by one, a boss and a second unit of its type. Names are
 * per unit; GetUnitName of a Hero stays its type's name; a non-Hero takes no proper name. */
TEST(wc3_unit_rename, script_names_read_back_per_unit) {
    edict_t *boss, *other, *hero;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit array heroes\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local unit boss = CreateUnit(Player(11), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit other = CreateUnit(Player(11), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  local string typename = GetUnitName(other)\n"
        "  loop\n"
        "    exitwhen i == 10\n"
        "    set heroes[i] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'Hpal', 128.0 + i * 64.0, 0.0, 270.0)\n"
        "    call BlzSetHeroProperName(heroes[i], \"Max Held \" + I2S(i))\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BlzSetUnitName(boss, \"" RENAME_BOSS "\")\n"
        "  call BlzSetHeroProperName(boss, \"Kein Held\")\n"
        "  call BJassAssert(GetUnitName(boss) == \"" RENAME_BOSS "\", \"the boss reads its own name\")\n"
        "  call BJassAssert(GetUnitName(other) == typename, \"another unit of the type keeps the type's name\")\n"
        "  call BJassAssert(GetHeroProperName(boss) == \"\", \"a unit that is no Hero takes no proper name\")\n"
        "  call BJassAssert(GetHeroProperName(heroes[0]) == \"Max Held 0\", \"first Hero\")\n"
        "  call BJassAssert(GetHeroProperName(heroes[9]) == \"Max Held 9\", \"tenth Hero\")\n"
        "  call BJassAssert(GetUnitName(heroes[3]) != \"Max Held 3\", \"a proper name is not the unit's name\")\n"
        "  call BlzSetUnitName(heroes[3], \"Leibwache\")\n"
        "  call BJassAssert(GetUnitName(heroes[3]) == \"Leibwache\", \"a Hero's unit name\")\n"
        "  call BJassAssert(GetHeroProperName(heroes[3]) == \"Max Held 3\", \"keeps its proper name\")\n"
        "endfunction\n"));
    boss = rename_unit(11, MAKEFOURCC('h','f','o','o'), 0);
    other = rename_unit(11, MAKEFOURCC('h','f','o','o'), 1);
    hero = rename_unit(PLAYER_NEUTRAL_PASSIVE, MAKEFOURCC('H','p','a','l'), 9);
    T_NOT_NULL(boss); T_NOT_NULL(other); T_NOT_NULL(hero);
    if (!boss || !other || !hero) return;
    T_STREQ(G_UnitDisplayName(boss), RENAME_BOSS);
    T_STREQ(G_UnitDisplayName(other), G_UnitName(MAKEFOURCC('h','f','o','o')));
    T_STREQ(G_HeroDisplayName(hero), "Max Held 9");
    T_NULL(boss->unit_state->proper_name);
}

/* What a player sees: the boss's info panel title, the Hero's title over its "Level N <type>" line, and both world
 * hover names (the boss is Neutral Hostile's: another player's unit shows its owner's name, #3011). A rename of a
 * selected unit dirties that player's cached panel so the next frame resends it. */
TEST(wc3_unit_rename, info_panel_and_hover_show_script_names) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 3 };
    InfoPanelUnitDetail_t const old_unit = hud.unit;
    frameDef_t *const old_simple = hud.simple.SimpleInfoPanelUnitDetail;
    gameClient_t *client = &game.clients[0];
    edict_t *viewer = &g_edicts[0], *boss, *hero;
    char class_line[128];

    reset_entities();
    setup_test_world();
    client->connected = true;
    client->ps.number = 0;
    viewer->client = client;
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit boss = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local unit hero = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'Hpal', 128.0, 0.0, 270.0)\n"
        "  set boss = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BlzSetUnitName(boss, \"" RENAME_BOSS "\")\n"
        "  call BlzSetHeroProperName(hero, \"Max Held\")\n"
        "endfunction\n"
        "function rename_boss takes nothing returns nothing\n"
        "  call BlzSetUnitName(boss, \"Herr Wolke\")\n"
        "endfunction\n"));
    boss = rename_unit(PLAYER_NEUTRAL_AGGRESSIVE, MAKEFOURCC('h','f','o','o'), 0);
    hero = rename_unit(PLAYER_NEUTRAL_PASSIVE, MAKEFOURCC('H','p','a','l'), 0);
    T_NOT_NULL(boss); T_NOT_NULL(hero);
    if (!boss || !hero) return;
    /* The fixture archive has no UnitWeapons.slk; the info panel reads the row (alloc_test_unit gives one too). */
    boss->data.UnitWeapons = hero->data.UnitWeapons = &weapons;

    memset(&hud.unit, 0, sizeof(hud.unit));
    hud.simple.SimpleInfoPanelUnitDetail = NULL;
    hud.unit.InfoPanelUnitDetail = UI_Spawn(FT_FRAME, NULL);
    hud.unit.NameValue = UI_Spawn(FT_TEXT, hud.unit.InfoPanelUnitDetail);
    hud.unit.ClassValue = UI_Spawn(FT_TEXT, hud.unit.InfoPanelUnitDetail);
    /* A Hero's panel also writes its attributes and XP into the four icon values. */
    hud.unit.IconValue1 = UI_Spawn(FT_TEXT, hud.unit.InfoPanelUnitDetail);
    hud.unit.IconValue2 = UI_Spawn(FT_TEXT, hud.unit.InfoPanelUnitDetail);
    hud.unit.IconValue3 = UI_Spawn(FT_TEXT, hud.unit.InfoPanelUnitDetail);
    hud.unit.IconValue4 = UI_Spawn(FT_TEXT, hud.unit.InfoPanelUnitDetail);

    rename_send_info_panel(viewer, boss);
    T_STREQ(hud.unit.NameValue->Text, RENAME_BOSS);
    T_ASSERT(rename_was_written(RENAME_BOSS));
    rename_send_info_panel(viewer, hero);
    T_STREQ(hud.unit.NameValue->Text, "Max Held");
    T_ASSERT(rename_was_written("Max Held"));
    snprintf(class_line, sizeof(class_line), "Level 1 %s", G_UnitName(MAKEFOURCC('H','p','a','l')));
    T_STREQ(hud.unit.ClassValue->Text, class_line);
    T_ASSERT(rename_hover_shows(boss, RENAME_BOSS));
    T_ASSERT(rename_hover_shows(hero, "Max Held"));

    G_SelectEntity(client, boss);
    rename_send_info_panel(viewer, boss);
    T_EQ(client->infopanel.entity, boss->s.number);
    jass_callbyname(level.vm, "rename_boss", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(client->infopanel.entity, UINT32_MAX);
    rename_send_info_panel(viewer, boss);
    T_STREQ(hud.unit.NameValue->Text, "Herr Wolke");
    T_ASSERT(rename_hover_shows(boss, "Herr Wolke"));

    hud.unit = old_unit;
    hud.simple.SimpleInfoPanelUnitDetail = old_simple;
}

/* Texts of the Hero-bar buttons the shortcut layer writes. */
static char rename_hero_tooltip[64];

static void rename_capture_hero_button(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type == PF_UIFRAME && frame && frame->onclick && !strncmp(frame->onclick, "herobutton ", 11) && frame->tooltip)
        strlcpy(rename_hero_tooltip, frame->tooltip, sizeof(rename_hero_tooltip));
}
static int rename_test_image(cstring_t name) { (void)name; return 1; }
static int rename_test_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

/* The Hero bar names an owned Hero by its proper name; a script rename marks the owner's roster for rebuilding. */
TEST(wc3_unit_rename, hero_bar_tooltip_shows_script_proper_name) {
    UnitProfile_t profile = { .art = "TestUI\\Textures\\solid_white.blp" };
    gameClient_t *client = &game.clients[0];
    edict_t *clent = &g_edicts[0], *hero;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;

    reset_entities();
    setup_test_world();
    client->connected = true;
    client->ps.number = 0;
    clent->client = client;
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit hero = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set hero = CreateUnit(Player(0), 'Hpal', 64.0, 64.0, 0.0)\n"
        "endfunction\n"
        "function rename takes nothing returns nothing\n"
        "  call BlzSetHeroProperName(hero, \"Max Held\")\n"
        "endfunction\n"));
    hero = rename_unit(0, MAKEFOURCC('H','p','a','l'), 0);
    T_NOT_NULL(hero);
    if (!hero) return;
    hero->data.UnitProfile = &profile;
    T_ASSERT(G_UnitShowsHeroShortcut(client, hero));
    client->shortcuts.dirty = false;
    jass_callbyname(level.vm, "rename", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_STREQ(hero->unit_state->proper_name, "Max Held");
    T_ASSERT(client->shortcuts.dirty);

    rename_hero_tooltip[0] = '\0';
    gi.Write = rename_capture_hero_button, gi.unicast = rename_ignore_unicast;
    game_test_media.ImageIndex = rename_test_image, game_test_media.FontIndex = rename_test_font;
    UI_WriteUnitShortcutLayer(clent);
    gi.Write = old_write, gi.unicast = old_unicast;
    game_test_media.ImageIndex = old_image, game_test_media.FontIndex = old_font;
    G_ClearUnitShortcutVitals(client);
    T_STREQ(rename_hero_tooltip, "Select Max Held");
}

/* Both names are text in the save: they come back after a load even when the script renamed the units after
 * saving, and an unrenamed unit of the same type still shows the type's name. */
TEST(wc3_unit_rename, renamed_unit_and_hero_keep_their_names_across_save_load) {
    cstring_t filename = Test_TempPath("wc3-unit-rename-save.bin");
    edict_t *boss;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit boss = null\n"
        "  unit other = null\n"
        "  unit hero = null\n"
        "  string typename = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set boss = CreateUnit(Player(11), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set other = CreateUnit(Player(11), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  set hero = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'Hpal', 128.0, 0.0, 270.0)\n"
        "  set typename = GetUnitName(other)\n"
        "  call BlzSetUnitName(boss, \"" RENAME_BOSS "\")\n"
        "  call BlzSetHeroProperName(hero, \"Max Held\")\n"
        "endfunction\n"
        "function mutate takes nothing returns nothing\n"
        "  call BlzSetUnitName(boss, \"Anders\")\n"
        "  call BlzSetUnitName(other, \"Anders\")\n"
        "  call BlzSetHeroProperName(hero, \"Anders\")\n"
        "endfunction\n"
        "function check takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitName(boss) == \"" RENAME_BOSS "\", \"boss name after load\")\n"
        "  call BJassAssert(GetUnitName(other) == typename, \"unrenamed unit after load\")\n"
        "  call BJassAssert(GetHeroProperName(hero) == \"Max Held\", \"Hero name after load\")\n"
        "endfunction\n"));
    T_ASSERT(WriteGame(filename));
    jass_callbyname(level.vm, "mutate", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(ReadGame(filename));
    jass_callbyname(level.vm, "check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    boss = rename_unit(11, MAKEFOURCC('h','f','o','o'), 0);
    T_NOT_NULL(boss);
    if (boss) T_STREQ(G_UnitDisplayName(boss), RENAME_BOSS);
    remove(filename);
}

#endif
