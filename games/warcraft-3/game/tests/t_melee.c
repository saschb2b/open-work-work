#ifdef BZ_TESTS
/*
 * t_melee.c — Blizzard.j melee rules through the real JASS VM and scheduler.
 *
 * The fixture Blizzard.j carries the cripple part of retail
 * MeleeInitVictoryDefeat: a team with structures but no Town Hall, Great Hall,
 * Tree of Life or Necropolis (or one of their upgrades) gets a reveal
 * countdown, and when it ends CripplePlayer exposes it to its enemies. The
 * engine suite runs these in both its ROC and TFT shards.
 *
 * Covered:
 *   Cripple   — no countdown with a Town Hall, countdown once it is lost,
 *               exposure when it ends, exposure taken back on a rebuild
 *   Strings   — GetLocalizedString resolves GlobalStrings.fdf keys
 *   Names     — UnitId and GetPlayerTypedUnitCount read UnitUI.slk "name",
 *               includeUpgrades follows Upgrade (Town Hall -> Keep)
 *   Fog       — CripplePlayer lends the exposed player's unit sight
 *
 * Scripts load generated fixtures from build/tests/tests.mpq — no War3.mpq.
 */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define MELEE_CRIPPLE_TIMEOUT_MS 120000 // ms; Blizzard.j bj_MELEE_CRIPPLE_TIMEOUT, the reveal countdown
#define MELEE_START_CHECK_MS 2000 // ms; MeleeInitVictoryDefeat's first cripple check, after the map has loaded

/* The fixture's GlobalStrings.fdf text, deliberately not retail wording. */
static cstring_t const melee_timer_title = "Fixture Human reveal countdown";
static cstring_t const melee_warning = "Fixture: raise a Town Hall or be revealed.";

/* Two playing Human slots, as the lobby leaves them for a 1v1 melee game. */
static void melee_test_slots(void) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, 2) {
        info->players[i].used = true;
        info->players[i].playerType = kPlayerTypeHuman;
        game.clients[i].mapplayer = &info->players[i];
        game.clients[i].ps.race = kPlayerRaceHuman;
    }
}

/* Advance the server the way the host does: one FRAMETIME tick per G_RunFrame. */
static void melee_run_ms(uint32_t ms) {
    uint32_t const end = level.time + ms;
    level.started = level.scriptsStarted = true;
    while (level.time < end) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

/* The live unit, so a corpse of the same type is never picked up. */
static edict_t *melee_find_unit(uint32_t player, uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].s.player == player && g_edicts[i].class_id == class_id &&
            !M_IsDead(&g_edicts[i]))
            return &g_edicts[i];
    return NULL;
}

/* MeleeInitVictoryDefeat allocates one countdown dialog per playing slot, in slot order. */
static timerdialog_t const *melee_cripple_dialog(uint32_t player) { return &level.timer_dialogs[player]; }

/* A melee start: each player owns a Town Hall and a Barracks. The Town Hall is
 * "townhall" in UnitUI.slk, so nobody may get the reveal countdown. Then
 * Player 0 loses the Town Hall: with the Barracks still standing the team is
 * crippled, the countdown shows the GlobalStrings title, and when it ends the
 * player is exposed to the enemy. Placing a new Town Hall takes that back. */
TEST(wc3_melee, town_hall_keeps_player_unrevealed_until_lost) {
    edict_t *hall, *rebuilt;
    gameClient_t *gc = &game.clients[0];

    setup_test_world();
    melee_test_slots();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit hall = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  call SetPlayerName(Player(0), \"Uther\")\n"
        "  set hall = CreateUnit(Player(0), 'htow', 64.0, 64.0, 0.0)\n"
        "  call CreateUnit(Player(0), 'hbar', 256.0, 64.0, 0.0)\n"
        "  call CreateUnit(Player(1), 'htow', 64.0, 320.0, 0.0)\n"
        "  call CreateUnit(Player(1), 'hbar', 256.0, 320.0, 0.0)\n"
        "  call MeleeInitVictoryDefeat()\n"
        "endfunction\n"
        "function verifyNobodyCrippled takes nothing returns nothing\n"
        "  call BJassAssert(not bj_playerIsCrippled[0], \"Player 0 has a Town Hall\")\n"
        "  call BJassAssert(not bj_playerIsCrippled[1], \"Player 1 has a Town Hall\")\n"
        "endfunction\n"
        "function killHall takes nothing returns nothing\n"
        "  call KillUnit(hall)\n"
        "endfunction\n"
        "function verifyCrippled takes nothing returns nothing\n"
        "  call BJassAssert(bj_playerIsCrippled[0], \"Player 0 lost its last key structure\")\n"
        "  call BJassAssert(not bj_playerIsCrippled[1], \"Player 1 keeps its Town Hall\")\n"
        "endfunction\n"
        "function verifyExposed takes nothing returns nothing\n"
        "  call BJassAssert(bj_playerIsExposed[0], \"countdown ran out\")\n"
        "  call BJassAssert(not bj_playerIsExposed[1], \"Player 1 is not exposed\")\n"
        "endfunction\n"
        "function rebuildHall takes nothing returns nothing\n"
        "  set hall = CreateUnit(Player(0), 'htow', 64.0, 64.0, 0.0)\n"
        "endfunction\n"
        "function verifyRebuilt takes nothing returns nothing\n"
        "  call BJassAssert(not bj_playerIsCrippled[0], \"a new Town Hall ends the cripple\")\n"
        "  call BJassAssert(not bj_playerIsExposed[0], \"and takes the reveal back\")\n"
        "endfunction\n"));
    T_STREQ(melee_cripple_dialog(0)->title, melee_timer_title);
    T_STREQ(melee_cripple_dialog(1)->title, melee_timer_title);

    melee_run_ms(MELEE_START_CHECK_MS + FRAMETIME);
    jass_callbyname(level.vm, "verifyNobodyCrippled", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(melee_cripple_dialog(0)->visible_clients, 0);
    T_EQ(melee_cripple_dialog(1)->visible_clients, 0);
    T_EQ(level.exposed[0], 0);

    hall = melee_find_unit(0, MAKEFOURCC('h','t','o','w'));
    T_NOT_NULL(hall);
    if (!hall) return;
    T_ASSERT(G_UnitIsStructure(hall));
    jass_callbyname(level.vm, "killHall", false);
    melee_run_ms(FRAMETIME);
    jass_callbyname(level.vm, "verifyCrippled", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(melee_cripple_dialog(0)->visible_clients, 1u << 0);
    T_EQ(melee_cripple_dialog(1)->visible_clients, 0);
    T_STREQ(gc->message.lines[0].text, melee_warning);

    melee_run_ms(MELEE_CRIPPLE_TIMEOUT_MS);
    jass_callbyname(level.vm, "verifyExposed", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(melee_cripple_dialog(0)->visible_clients, 0);
    T_ASSERT(level.exposed[0] & (1u << 1));
    T_ASSERT(!(level.exposed[0] & (1u << 0)));
    T_EQ(level.exposed[1], 0);
    /* MeleeGetCrippledRevealedMessage joins prefix + name + postfix; the spaces are inside the FDF quotes. */
    T_STREQ(game.clients[1].message.lines[0].text, "Fixture reveals Uther to every enemy.");

    /* s_build.c publishes EVENT_PLAYER_UNIT_CONSTRUCT_START when a worker places a
     * building; the fixture has no worker, so publish it as placement would. */
    jass_callbyname(level.vm, "rebuildHall", false);
    rebuilt = melee_find_unit(0, MAKEFOURCC('h','t','o','w'));
    T_NOT_NULL(rebuilt);
    if (!rebuilt) return;
    G_PublishEvent(rebuilt, EVENT_PLAYER_UNIT_CONSTRUCT_START);
    melee_run_ms(FRAMETIME);
    jass_callbyname(level.vm, "verifyRebuilt", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(level.exposed[0], 0);
    T_STREQ(gc->message.lines[0].text, "Fixture: hidden again.");
}

/* Blizzard.j names key structures by UnitUI.slk "name": a Keep is a Town Hall
 * upgrade and counts as "townhall" only with includeUpgrades. UnitId reads the
 * same names, where a rawcode string names nothing (t_unit_names.c covers the
 * rest), and unknown keys pass through GetLocalizedString unchanged. */
TEST(wc3_melee, unit_names_resolve_through_unitui_and_upgrades) {
    edict_t *keep;

    reset_entities();
    setup_test_world();
    /* The fixture authors no Keep balance row, so give it the life a spawn would. */
    keep = alloc_test_unit(MAKEFOURCC('h','k','e','e'), 64.0f, 64.0f);
    keep->s.player = 0;
    keep->health.value = keep->health.max_value = 2000.0f;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(UnitId(\"townhall\") == 'htow', \"UnitId reads the UnitUI name\")\n"
        "  call BJassAssert(UnitId(\"TownHall\") == 'htow', \"names compare without case\")\n"
        "  call BJassAssert(UnitId(\"keep\") == 'hkee', \"Keep name\")\n"
        "  call BJassAssert(UnitId(\"hfoo\") == 0, \"a rawcode string is no name\")\n"
        "  call BJassAssert(UnitId(\"no such unit\") == 0, \"unknown name\")\n"
        "  call BJassAssert(GetPlayerTypedUnitCount(Player(0), \"townhall\", true, true) == 1, \"Keep is a Town Hall upgrade\")\n"
        "  call BJassAssert(GetPlayerTypedUnitCount(Player(0), \"townhall\", true, false) == 0, \"only with includeUpgrades\")\n"
        "  call BJassAssert(GetPlayerTypedUnitCount(Player(0), \"keep\", true, false) == 1, \"Keep by its own name\")\n"
        "  call BJassAssert(GetPlayerTypedUnitCount(Player(0), \"Town Hall\", true, true) == 0, \"not the display name\")\n"
        "  call BJassAssert(GetPlayerTypedUnitCount(Player(1), \"townhall\", true, true) == 0, \"other player\")\n"
        "  call BJassAssert(GetLocalizedString(\"CRIPPLE_TIMER_HUMAN\") == \"Fixture Human reveal countdown\", \"key\")\n"
        "  call BJassAssert(GetLocalizedString(\"Plain map text\") == \"Plain map text\", \"unknown key\")\n"
        "endfunction\n"));
}

/* CripplePlayer(p, force, true) lends p's unit sight to the force; false takes it back. */
TEST(wc3_melee, cripple_player_lends_unit_sight_to_the_force) {
    edict_t *scout;
    uint32_t index;

    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(1);
    G_FowConnectPlayer(2);
    scout = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 64.0f, 64.0f);
    scout->s.player = 0;
    scout->runtime.sight_radius.day = 128.0f;
    scout->health.value = scout->health.max_value = 1.0f;
    index = G_FowWorldToCellY(64.0f) * level.fow.width + G_FowWorldToCellX(64.0f);

    G_FowUpdate();
    T_ASSERT(level.fow.players[0].visible[index]);
    T_ASSERT(!level.fow.players[1].visible[index]);

    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local force enemies = CreateForce()\n"
        "  call ForceAddPlayer(enemies, Player(1))\n"
        "  call CripplePlayer(Player(0), enemies, true)\n"
        "endfunction\n"));
    T_EQ(level.exposed[0], 1u << 1);
    G_FowUpdate();
    T_ASSERT(level.fow.players[1].visible[index]);
    T_ASSERT(level.fow.players[1].explored[index]);
    T_ASSERT(!level.fow.players[2].visible[index]);

    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local force enemies = CreateForce()\n"
        "  call ForceAddPlayer(enemies, Player(1))\n"
        "  call CripplePlayer(Player(0), enemies, false)\n"
        "endfunction\n"));
    T_EQ(level.exposed[0], 0);
    G_FowUpdate();
    T_ASSERT(!level.fow.players[1].visible[index]);
    T_ASSERT(level.fow.players[1].explored[index]);
    G_FowShutdown();
}

#endif /* BZ_TESTS */
