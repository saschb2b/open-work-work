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
        "  call BJassAssert(frame == null, \"frame UI is a null placeholder\")\n"
        "  call BJassAssert(not BlzLoadTOCFile(\"war3mapImported\\\\templates.toc\"), \"TOC files do not load\")\n"
        "  call BlzFrameSetText(frame, \"ignored\")\n"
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

/* Map numbering: classic maps keep neutrals at 12-15; a 1.29+ map has them at 24-27 and no engine player for 12-23.
 * Placement owners 24-27 are the neutrals in either layout. */
TEST(wc3_reforged, map_slots_translate_both_layouts) {
    static mapInfo_t wide = { .fileFormat = 33 };
    uint32_t number;
    setup_test_world();
    T_ASSERT(G_MapSlotPlayer(5, &number) && number == 5);
    T_ASSERT(G_MapSlotPlayer(13, &number) && number == 13);
    T_ASSERT(G_MapSlotPlayer(27, &number) && number == PLAYER_NEUTRAL_PASSIVE);
    T_ASSERT(!G_MapSlotPlayer(20, &number));
    T_EQ(G_PlayerMapSlot(PLAYER_NEUTRAL_PASSIVE), (uint32_t)PLAYER_NEUTRAL_PASSIVE);
    level.mapinfo = &wide;
    T_ASSERT(G_MapSlotPlayer(11, &number) && number == 11);
    T_ASSERT(!G_MapSlotPlayer(12, &number));
    T_ASSERT(!G_MapSlotPlayer(23, &number));
    T_ASSERT(G_MapSlotPlayer(24, &number) && number == PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(G_PlayerMapSlot(PLAYER_NEUTRAL_PASSIVE), 27u);
    T_EQ(G_PlayerMapSlot(3), 3u);
}

/* JASS sees a 24-slot map's own numbering. Its observer slots are null players, and natives given one do nothing
 * instead of crashing or, for fog modifiers, revealing for Red. */
TEST(wc3_reforged, jass_uses_24_slot_numbering_with_null_observer_slots) {
    static mapInfo_t wide = { .fileFormat = 33 };
    setup_test_world();
    level.mapinfo = &wide;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetPlayerNeutralAggressive() == 24, \"neutral hostile slot\")\n"
        "  call BJassAssert(PLAYER_NEUTRAL_PASSIVE == 27, \"neutral passive constant\")\n"
        "  call BJassAssert(GetBJMaxPlayers() == 24 and GetBJMaxPlayerSlots() == 28, \"slot counts\")\n"
        "  call BJassAssert(GetPlayerId(Player(PLAYER_NEUTRAL_AGGRESSIVE)) == 24, \"neutral id round trip\")\n"
        "  call BJassAssert(GetPlayerId(Player(7)) == 7, \"player id round trip\")\n"
        "  call BJassAssert(Player(12) == null and Player(23) == null, \"observer slots have no player\")\n"
        "  call SetPlayerTeam(Player(13), 4)\n"
        "  call BJassAssert(GetPlayerTeam(Player(13)) == 0, \"null player team\")\n"
        "  call TriggerRegisterPlayerUnitEvent(CreateTrigger(), Player(14), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call BJassAssert(CreateFogModifierRect(Player(12), FOG_OF_WAR_VISIBLE, Rect(0.0, 0.0, 64.0, 64.0), true, false) == null, \"fog modifier for no player\")\n"
        "endfunction\n"));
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

#endif /* BZ_TESTS */
