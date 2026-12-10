/* Reforged-era map support: the bundled Reforged declarations (share/Scripts/common.txt, ReforgedBlizzard.j)
 * loaded for what 1.29 lacks, the 24-slot player numbering, and the per-unit stat and field natives.
 * See docs/games/warcraft-3/reforged-maps.md. */
#include "../g_local.h"

#ifdef BZ_TESTS
#include "shared/test.h"

bool run_test_jass(cstring_t src);
bool run_test_jass_reforged(cstring_t src);
void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

static edict_t *reforged_find_unit(uint32_t class_id, uint32_t player) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (ent->inuse && ent->class_id == class_id && ent->s.player == player) return ent;
    }
    return NULL;
}

/* The data set's common.j stays authoritative: a constant both declare keeps the data set's value (the two number
 * some events differently), while Reforged-only types, constants, natives and BJ functions are added. */
TEST(wc3_reforged, declarations_add_only_what_the_data_set_lacks) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local framehandle frame = BlzGetOriginFrame(ORIGIN_FRAME_GAME_UI, 0)\n"
        "  call BJassAssert(EVENT_PLAYER_UNIT_SELL == ConvertPlayerUnitEvent(272), \"data set constant was redefined\")\n"
        "  call BJassAssert(frame != null, \"ORIGIN_FRAME_GAME_UI resolves\")\n"
        "  call BJassAssert(not BlzLoadTOCFile(\"war3mapImported\\\\templates.toc\"), \"missing TOC returns false\")\n"
        "  call BlzFrameSetText(frame, \"ok\")\n"
        "  call BJassAssert(BlzFrameGetText(frame) == \"ok\", \"frame text round-trips\")\n"
        "  call BJassAssert(CAMERA_FIELD_LOCAL_PITCH != null, \"Reforged camera field constant missing\")\n"
        "endfunction\n"));
}

/* Footmen Frenzy restats every spawn: max HP then current HP, armor, attack 1 damage, dice, cooldown, range (a
 * weapon index one up for range), level and bounty. The kill pays the restated bounty, not the table's, which also
 * proves the field constants reach the natives as engine-order rawcodes. */
TEST(wc3_reforged, unit_stat_and_field_natives_restat_a_spawned_unit) {
    edict_t *footman, *knight;
    gameClient_t *receiver = game.clients, *owner = game.clients + 1;

    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0)\n"
        "  call BlzSetUnitMaxHP(u, 900)\n"
        "  call BlzSetUnitRealFieldBJ(u, UNIT_RF_HP, 450.0)\n"
        "  call BJassAssert(BlzGetUnitMaxHP(u) == 900, \"max HP\")\n"
        "  call BJassAssert(GetUnitState(u, UNIT_STATE_LIFE) == 450.0, \"current HP field\")\n"
        "  call BlzSetUnitArmor(u, 7.0)\n"
        "  call BJassAssert(BlzGetUnitArmor(u) == 7.0, \"armor\")\n"
        "  call BlzSetUnitBaseDamage(u, 20, 0)\n"
        "  call BlzSetUnitDiceNumber(u, 2, 0)\n"
        "  call BlzSetUnitDiceSides(u, 3, 0)\n"
        "  call BlzSetUnitWeaponRealFieldBJ(u, UNIT_WEAPON_RF_ATTACK_BASE_COOLDOWN, 0, 1.25)\n"
        "  call BlzSetUnitWeaponRealFieldBJ(u, UNIT_WEAPON_RF_ATTACK_RANGE, 1, 600.0)\n"
        "  call BJassAssert(BlzGetUnitWeaponIntegerField(u, UNIT_WEAPON_IF_ATTACK_DAMAGE_BASE, 0) == 20, \"damage\")\n"
        "  call BJassAssert(BlzGetUnitAttackCooldown(u, 0) == 1.25, \"cooldown\")\n"
        "  call BlzSetUnitIntegerFieldBJ(u, UNIT_IF_LEVEL, 9)\n"
        "  call BJassAssert(GetUnitLevel(u) == 9, \"level\")\n"
        "  call BlzSetUnitIntegerFieldBJ(u, UNIT_IF_GOLD_BOUNTY_AWARDED_BASE, 25)\n"
        "  call BlzSetUnitIntegerFieldBJ(u, UNIT_IF_GOLD_BOUNTY_AWARDED_NUMBER_OF_DICE, 0)\n"
        "  call BJassAssert(not BlzSetUnitIntegerField(u, ConvertUnitIntegerField('zzzz'), 1), \"unknown field\")\n"
        "endfunction\n"));
    footman = reforged_find_unit(MAKEFOURCC('h','f','o','o'), 1);
    knight = reforged_find_unit(MAKEFOURCC('h','f','o','o'), 0);
    T_NOT_NULL(footman);
    T_NOT_NULL(knight);
    if (!footman || !knight) return;
    T_EQ(footman->unit_state->attack1.damageBase, 20u + (uint32_t)footman->unit_state->attack1.permanentDamageBonus);
    T_EQ(footman->unit_state->attack1.numberOfDice, 2u);
    T_EQ(footman->unit_state->attack1.sidesPerDie, 3u);
    T_FEQ(footman->unit_state->attack1.range, 600.0f, 0.001f);
    T_FEQ(footman->unit_state->attack2.range, 0.0f, 0.001f);
    T_ASSERT(footman->runtime.flags & UNIT_BALANCE_RESTATED);
    receiver->ps.number = 0; owner->ps.number = 1;
    receiver->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10;
    owner->ps.stats[PLAYERSTATE_GIVES_BOUNTY] = 1;
    G_AwardKillBounty(footman, knight);
    T_EQ(receiver->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 35);
}

/* BlzPauseUnitEx nests like a stun and shares UNIT_FLAG_PAUSED with PauseUnit without lifting it. */
TEST(wc3_reforged, pause_ex_nests_and_keeps_pause_unit) {
    edict_t *unit;
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit u = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BlzPauseUnitEx(u, true)\n"
        "  call BlzPauseUnitEx(u, true)\n"
        "  call BlzPauseUnitEx(u, false)\n"
        "  call BJassAssert(IsUnitPaused(u), \"one stun left\")\n"
        "  call PauseUnit(u, true)\n"
        "  call BlzPauseUnitEx(u, false)\n"
        "  call BJassAssert(IsUnitPaused(u), \"PauseUnit outlives the stun\")\n"
        "  call PauseUnit(u, false)\n"
        "  call BJassAssert(not IsUnitPaused(u), \"all released\")\n"
        "  call BlzPauseUnitEx(u, true)\n"
        "  call PauseUnit(u, false)\n"
        "  call BJassAssert(IsUnitPaused(u), \"PauseUnit false keeps the stun\")\n"
        "endfunction\n"));
    unit = reforged_find_unit(MAKEFOURCC('h','f','o','o'), 0);
    T_NOT_NULL(unit);
    if (unit) T_EQ(unit->unit_state->pause_count, 1u);
}

/* The engine holds 1.29's layout: players 0-23 and the neutrals at 24-27. A 1.29+ map numbers its slots the same way;
 * a classic map numbers its neutrals 12-15, which move to 24-27, and has no slots 16-23. Placement owners 24-27 are
 * the neutrals in either layout. */
TEST(wc3_reforged, map_slots_translate_both_layouts) {
    static mapInfo_t wide = { .fileFormat = 33 };
    uint32_t number;
    setup_test_world();
    T_EQ(MAX_PLAYERS, 28);
    T_EQ(PLAYER_NEUTRAL_AGGRESSIVE, 24);
    T_ASSERT(G_MapSlotPlayer(5, &number) && number == 5);
    T_ASSERT(G_MapSlotPlayer(12, &number) && number == PLAYER_NEUTRAL_AGGRESSIVE);
    T_ASSERT(G_MapSlotPlayer(13, &number) && number == PLAYER_NEUTRAL_VICTIM);
    T_ASSERT(G_MapSlotPlayer(27, &number) && number == PLAYER_NEUTRAL_PASSIVE);
    T_ASSERT(!G_MapSlotPlayer(16, &number));
    T_ASSERT(!G_MapSlotPlayer(23, &number));
    T_EQ(G_PlayerMapSlot(PLAYER_NEUTRAL_PASSIVE), 15u);
    T_EQ(G_PlayerMapSlot(11), 11u);
    level.mapinfo = &wide;
    T_ASSERT(G_MapSlotPlayer(12, &number) && number == 12);
    T_ASSERT(G_MapSlotPlayer(23, &number) && number == 23);
    T_ASSERT(G_MapSlotPlayer(24, &number) && number == PLAYER_NEUTRAL_AGGRESSIVE);
    T_ASSERT(!G_MapSlotPlayer(28, &number));
    T_EQ(G_PlayerMapSlot(PLAYER_NEUTRAL_PASSIVE), 27u);
    T_EQ(G_PlayerMapSlot(17), 17u);
}

/* A 1.29+ map plays all 24 slots: players 13-24 are real players who own units, join teams and make alliances. */
TEST(wc3_reforged, jass_plays_all_24_slots_of_a_1_29_map) {
    static mapInfo_t wide = { .fileFormat = 33 };
    edict_t *footman;
    setup_test_world();
    level.mapinfo = &wide;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(20), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(GetPlayerNeutralAggressive() == 24, \"neutral hostile slot\")\n"
        "  call BJassAssert(PLAYER_NEUTRAL_PASSIVE == 27, \"neutral passive constant\")\n"
        "  call BJassAssert(GetBJMaxPlayers() == 24 and GetBJMaxPlayerSlots() == 28, \"slot counts\")\n"
        "  call BJassAssert(GetPlayerId(Player(PLAYER_NEUTRAL_AGGRESSIVE)) == 24, \"neutral id round trip\")\n"
        "  call BJassAssert(GetPlayerId(Player(12)) == 12 and GetPlayerId(Player(23)) == 23, \"players 13 to 24\")\n"
        "  call BJassAssert(Player(12) != Player(PLAYER_NEUTRAL_AGGRESSIVE), \"player 13 is not Neutral Hostile\")\n"
        "  call BJassAssert(Player(28) == null, \"no slot past the neutrals\")\n"
        "  call SetPlayerTeam(Player(13), 4)\n"
        "  call BJassAssert(GetPlayerTeam(Player(13)) == 4, \"player 14 changes team\")\n"
        "  call SetPlayerAlliance(Player(12), Player(23), ALLIANCE_PASSIVE, true)\n"
        "  call BJassAssert(GetPlayerAlliance(Player(12), Player(23), ALLIANCE_PASSIVE), \"players 13 and 24 ally\")\n"
        "  call BJassAssert(GetPlayerId(GetOwningPlayer(u)) == 20, \"player 21 owns the footman\")\n"
        "  call SetPlayerColor(Player(20), ConvertPlayerColor(22))\n"
        "  call BJassAssert(GetPlayerColor(Player(20)) == ConvertPlayerColor(22), \"player 21 takes colour 23\")\n"
        "endfunction\n"));
    footman = reforged_find_unit(MAKEFOURCC('h','f','o','o'), 20);
    T_NOT_NULL(footman);
    if (footman) T_EQ(G_GetUnitTeamColor(footman), 22u); /* past TeamColor15, in the entity's 5-bit colour field */
}

/* A classic map keeps its 12-slot numbering: neutrals 12-15, 12 players for Blizzard.j's loops, no players 17-24.
 * Its Neutral Hostile is the engine's player 24 (process_map_launch.direct* checks it takes TeamColor24). */
TEST(wc3_reforged, jass_keeps_a_classic_maps_12_slot_numbering) {
    edict_t *creep;
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(PLAYER_NEUTRAL_AGGRESSIVE == 12 and PLAYER_NEUTRAL_PASSIVE == 15, \"classic neutrals\")\n"
        "  call BJassAssert(GetBJMaxPlayers() == 12 and GetBJMaxPlayerSlots() == 16, \"classic slot counts\")\n"
        "  call BJassAssert(GetPlayerId(Player(12)) == 12 and GetPlayerId(Player(15)) == 15, \"neutral id round trip\")\n"
        "  call BJassAssert(Player(16) == null and Player(23) == null, \"no players 17 to 24\")\n"
        "  call SetPlayerTeam(Player(17), 4)\n"
        "  call BJassAssert(GetPlayerTeam(Player(17)) == 0, \"null player team\")\n"
        "  call TriggerRegisterPlayerUnitEvent(CreateTrigger(), Player(18), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call BJassAssert(CreateFogModifierRect(Player(16), FOG_OF_WAR_VISIBLE, Rect(0.0, 0.0, 64.0, 64.0), true, false) == null, \"fog modifier for no player\")\n"
        "endfunction\n"));
    creep = reforged_find_unit(MAKEFOURCC('h','f','o','o'), PLAYER_NEUTRAL_AGGRESSIVE);
    T_NOT_NULL(creep); /* the script's Player(12) owns it as the engine's 24 */
}

/* SetPlayerHandicapReviveTimeBJ takes a percentage; the native scales the owner's Hero revive time. */
TEST(wc3_reforged, revive_time_handicap_scales_hero_revive_time) {
    static UnitBalance_t balance;
    stbIniCache_t misc = game.config.misc;
    edict_t *hero;
    float full;
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "endfunction\n"));
    hero = reforged_find_unit(MAKEFOURCC('H','p','a','l'), 0);
    T_NOT_NULL(hero);
    if (!hero) return;
    /* The fixture data has no revive constants or Hero build time; author both. */
    balance = *hero->data.UnitBalance;
    balance.buildTime = 55;
    hero->data.UnitBalance = &balance;
    game.config.misc = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc,
        "[Misc]\nReviveBaseFactor=0.4\nReviveLevelFactor=0.1\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
        "ReviveMaxFactor=4\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2\n"));
    game.clients[0].jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    full = G_HeroReviveTime(hero);
    T_FEQ(full, 55.0f * 0.65f, 0.001f);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerHandicapReviveTimeBJ(Player(0), 50.0)\n"
        "  call BJassAssert(GetPlayerHandicapReviveTime(Player(0)) == 0.5, \"stored as a fraction\")\n"
        "endfunction\n"));
    T_FEQ(G_HeroReviveTime(hero), full * 0.5f, 0.001f);
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = misc;
}

/* A numeric global write visits only the variable-event slots; one registered after a thousand other events still
 * fires (G_JassVariableChanged used to scan every handler on every write). */
TEST(wc3_reforged, variable_event_found_among_many_registrations) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  real counter = 0\n"
        "  integer fired = 0\n"
        "endglobals\n"
        "function Fire takes nothing returns nothing\n"
        "  set fired = fired + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local trigger t = CreateTrigger()\n"
        "  loop\n"
        "    exitwhen i == 1000\n"
        "    call TriggerRegisterPlayerChatEvent(CreateTrigger(), Player(0), \"-x\", true)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call TriggerRegisterVariableEvent(t, \"counter\", ConvertLimitOp(4), 2.0)\n"
        "  call TriggerAddAction(t, function Fire)\n"
        "  set counter = 3.0\n"
        "endfunction\n"));
    T_ASSERT(level.events.registry_high_water > 1000);
    T_EQ(level.events.write, 1u);
}

/* BlzGroupGetSize / BlzGroupUnitAt index the group's members; out of range gives null. */
TEST(wc3_reforged, group_size_and_index) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local unit a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit b = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  call GroupAddUnit(g, a)\n"
        "  call GroupAddUnit(g, b)\n"
        "  call BJassAssert(BlzGroupGetSize(g) == 2, \"size\")\n"
        "  call BJassAssert(BlzGroupUnitAt(g, 1) == b, \"second member\")\n"
        "  call BJassAssert(BlzGroupUnitAt(g, 2) == null, \"past the end\")\n"
        "endfunction\n"));
}

/* Restated bounty, level and attribute gains live in edict_t.runtime and the stun count in unit_state; both must
 * survive a save (version 156). */
TEST(wc3_reforged, restated_unit_and_pause_count_round_trip) {
    cstring_t filename = Test_TempPath("wc3-reforged-restat-save.bin");
    edict_t *unit;
    uint32_t index;
    reset_entities();
    setup_test_world();
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 64);
    index = (uint32_t)(unit - g_edicts);
    G_RestatUnit(unit)->bounty[0].base = 25;
    unit->runtime.level = 9;
    unit->runtime.attribute_gain[2] = 3.5f;
    unit->unit_state->pause_count = 2;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    unit = g_edicts + index;
    T_ASSERT(unit->runtime.flags & UNIT_BALANCE_RESTATED);
    T_EQ(unit->runtime.bounty[0].base, 25);
    T_EQ(G_UnitLevel(unit), 9);
    T_FEQ(unit->runtime.attribute_gain[2], 3.5f, 0.0001f);
    T_EQ(unit->unit_state->pause_count, 2u);
    remove(filename);
}

/* A 1.29 map's players 13-24 and its neutrals at 24-27 keep their gold, alliances, reveal and units over a save
 * (version 168): every per-player table is MAX_PLAYERS 28 wide, and each number has its own game client. */
TEST(wc3_save, players_past_twelve_and_the_neutrals_round_trip) {
    static mapInfo_t wide = { .fileFormat = 33 };
    cstring_t filename = Test_TempPath("wc3-24-player-save.bin");
    edict_t *unit, *critter;
    uint32_t index, critter_index;
    reset_entities();
    setup_test_world();
    level.mapinfo = &wide;
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 64);
    critter = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 128, 64);
    unit->s.player = 23, critter->s.player = PLAYER_NEUTRAL_PASSIVE;
    index = (uint32_t)(unit - g_edicts), critter_index = (uint32_t)(critter - g_edicts);
    PLAYER_CLIENT(G_GetPlayerByNumber(23))->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2323;
    PLAYER_CLIENT(G_GetPlayerByNumber(PLAYER_NEUTRAL_PASSIVE))->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2727;
    level.alliances[12][23] = level.alliances[23][12] = 0x5;
    level.exposed[23] = 1u << 12;
    T_ASSERT(WriteGame(filename));
    PLAYER_CLIENT(G_GetPlayerByNumber(23))->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    PLAYER_CLIENT(G_GetPlayerByNumber(PLAYER_NEUTRAL_PASSIVE))->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    level.alliances[12][23] = level.alliances[23][12] = 0;
    level.exposed[23] = 0;
    T_ASSERT(ReadGame(filename));
    T_EQ(PLAYER_CLIENT(G_GetPlayerByNumber(23))->ps.number, 23u);
    T_EQ(PLAYER_CLIENT(G_GetPlayerByNumber(23))->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2323);
    T_EQ(PLAYER_CLIENT(G_GetPlayerByNumber(PLAYER_NEUTRAL_PASSIVE))->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2727);
    T_EQ(level.alliances[12][23], 0x5);
    T_EQ(level.alliances[23][12], 0x5);
    T_EQ(level.exposed[23], 1u << 12);
    T_EQ(g_edicts[index].s.player, 23u);
    T_EQ(g_edicts[critter_index].s.player, (uint32_t)PLAYER_NEUTRAL_PASSIVE);
    remove(filename);
}

#endif /* BZ_TESTS */
