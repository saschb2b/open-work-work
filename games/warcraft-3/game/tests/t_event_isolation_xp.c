#ifdef BZ_TESTS
/* Footmen Frenzy Hero XP parity tests:
 * 1. Synchronous EnterRegion dispatch during CreateUnit must isolate each trigger's filter and
 *    condition error boundary so a runtime error in one trigger neither skips later EnterRegion
 *    triggers (such as a Hero XP registry) nor unwinds CreateUnit's caller.
 * 2. Reforged ability string level fields, GetSpellAbility, and BlzGetUnitZ return authored data.
 * 3. Trained units entering the world fire EVENT_GAME_ENTER_REGION as created/sold units do.
 * 4. Kill XP looks up the hero's owning client by player number instead of raw client slot index. */
#include <string.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void unit_build(edict_t *self, uint32_t class_id);

/* An error in an earlier EnterRegion trigger's condition or filter during CreateUnit must not
 * skip later EnterRegion triggers or abort the caller of CreateUnit. */
TEST(wc3_event_isolation_xp, create_unit_enter_region_isolates_trigger_errors) {
    player_t *saved = currentplayer;
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  group g_heroes = CreateGroup()\n"
        "  boolean g_after_create = false\n"
        "  unit g_spawned = null\n"
        "endglobals\n"
        "function bad_condition takes nothing returns boolean\n"
        "  call BJassAssert(false, \"broken earlier trigger condition\")\n"
        "  return false\n"
        "endfunction\n"
        "function bad_filter takes nothing returns boolean\n"
        "  call BJassAssert(false, \"broken earlier trigger filter\")\n"
        "  return false\n"
        "endfunction\n"
        "function register_hero takes nothing returns boolean\n"
        "  local unit u = GetFilterUnit()\n"
        "  if IsUnitType(u, UNIT_TYPE_HERO) then\n"
        "    call GroupAddUnit(g_heroes, u)\n"
        "  endif\n"
        "  return false\n"
        "endfunction\n"
        "function spawn_hero takes nothing returns nothing\n"
        "  set g_spawned = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  set g_after_create = true\n"
        "endfunction\n"
        "function verify_xp_registry takes nothing returns nothing\n"
        "  call BJassAssert(g_after_create, \"CreateUnit caller must continue after isolated trigger error\")\n"
        "  call BJassAssert(g_spawned != null, \"hero must be returned by CreateUnit\")\n"
        "  call BJassAssert(IsUnitInGroup(g_spawned, g_heroes), \"later EnterRegion hero registry must still run\")\n"
        "  call SetHeroXP(g_spawned, 250, false)\n"
        "  call BJassAssert(GetHeroXP(g_spawned) == 250, \"registered hero gains scripted XP\")\n"
        "  call BJassAssert(GetHeroLevel(g_spawned) == 2, \"hero levels up from scripted XP\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local region r = CreateRegion()\n"
        "  local trigger t1 = CreateTrigger()\n"
        "  local trigger t2 = CreateTrigger()\n"
        "  local trigger t3 = CreateTrigger()\n"
        "  call RegionAddRect(r, Rect(-512.0, -512.0, 512.0, 512.0))\n"
        "  call TriggerRegisterEnterRegion(t1, r, null)\n"
        "  call TriggerAddCondition(t1, Condition(function bad_condition))\n"
        "  call TriggerRegisterEnterRegion(t2, r, Filter(function bad_filter))\n"
        "  call TriggerRegisterEnterRegion(t3, r, Filter(function register_hero))\n"
        "endfunction\n"));
    jass_callbyname(level.vm, "spawn_hero", true);
    jass_runevents(level.vm);
    T_ASSERT(jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    jass_callbyname(level.vm, "verify_xp_registry", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    currentplayer = saved;
}

/* Reforged natives used by Footmen Frenzy: BlzGetAbilityStringLevelField reads authored ability
 * tooltips, GetSpellAbility returns the cast ability handle, and BlzGetUnitZ returns ground Z. */
TEST(wc3_event_isolation_xp, reforged_ability_string_spell_ability_and_unit_z) {
    player_t *saved = currentplayer;
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  boolean g_spell_ok = false\n"
        "endglobals\n"
        "function on_spell takes nothing returns boolean\n"
        "  local ability a = GetSpellAbility()\n"
        "  local string tip = BlzGetAbilityStringLevelField(a, ABILITY_SLF_TOOLTIP_NORMAL_EXTENDED, 0)\n"
        "  call BJassAssert(a != null, \"GetSpellAbility returns cast ability handle\")\n"
        "  call BJassAssert(not BlzGetAbilityBooleanField(a, ABILITY_BF_ITEM_ABILITY), \"not an item ability\")\n"
        "  call BJassAssert(tip == \"Gather resources from a Gold Mine or tree.\", \"authored Ubertip\")\n"
        "  set g_spell_ok = true\n"
        "  return false\n"
        "endfunction\n"
        "function verify_spell_cb takes nothing returns nothing\n"
        "  call BJassAssert(g_spell_ok, \"spell event read GetSpellAbility and tooltip\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit peon = CreateUnit(Player(0), 'hpea', 64.0, 64.0, 0.0)\n"
        "  local ability ab = BlzGetUnitAbility(peon, 'Ahar')\n"
        "  local ability rep = BlzGetUnitAbility(peon, 'Arep')\n"
        "  local location loc = Location(64.0, 64.0)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call BJassAssert(ab != null and rep != null, \"BlzGetUnitAbility finds Ahar and Arep\")\n"
        "  call BJassAssert(BlzGetAbilityStringLevelField(ab, ABILITY_SLF_TOOLTIP_NORMAL_EXTENDED, 0) == \"Gather resources from a Gold Mine or tree.\", \"direct string level field\")\n"
        "  call BJassAssert(BlzGetAbilityStringLevelField(ab, ABILITY_SLF_TOOLTIP_TURN_OFF_EXTENDED, 0) == \"Return carried resources to a compatible drop-off.\", \"authored turn-off tooltip\")\n"
        "  call BJassAssert(BlzGetAbilityStringLevelField(rep, ABILITY_SLF_TOOLTIP_TURN_OFF_EXTENDED, 0) == \"\", \"absent turn-off tooltip returns empty\")\n"
        "  call BJassAssert(BlzGetAbilityStringLevelField(null, ABILITY_SLF_TOOLTIP_NORMAL_EXTENDED, 0) == \"\", \"null ability returns empty\")\n"
        "  call BJassAssert(GetSpellAbility() == null, \"GetSpellAbility is null outside spell event\")\n"
        "  call SetUnitFlyHeight(peon, 200.0, 0.0)\n"
        "  call BJassAssert(BlzGetUnitZ(peon) == GetLocationZ(loc), \"BlzGetUnitZ returns ground height without fly height\")\n"
        "  call BJassAssert(BlzGetUnitZ(null) == 0.0, \"BlzGetUnitZ(null) is 0\")\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)\n"
        "  call TriggerAddCondition(t, Condition(function on_spell))\n"
        "endfunction\n"));
    {
        edict_t *peon = NULL;
        FOR_LOOP(i, globals.num_edicts)
            if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h','p','e','a')) { peon = globals.edicts + i; break; }
        T_NOT_NULL(peon);
        if (peon) {
            G_PublishEventWithValue(peon, EVENT_PLAYER_UNIT_SPELL_EFFECT, NULL, (int32_t)MAKEFOURCC('A','h','a','r'));
            G_RunEvents();
            jass_runevents(level.vm);
        }
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_callbyname(level.vm, "verify_spell_cb", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    currentplayer = saved;
}

/* A unit trained from a building fires EVENT_GAME_ENTER_REGION when it exits training. */
TEST(wc3_event_isolation_xp, trained_hero_fires_enter_region) {
    player_t *saved = currentplayer;
    edict_t *altar;
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer g_trained_heroes = 0\n"
        "endglobals\n"
        "function on_enter takes nothing returns boolean\n"
        "  if IsUnitType(GetFilterUnit(), UNIT_TYPE_HERO) then\n"
        "    set g_trained_heroes = g_trained_heroes + 1\n"
        "  endif\n"
        "  return false\n"
        "endfunction\n"
        "function verify_trained takes nothing returns nothing\n"
        "  call BJassAssert(g_trained_heroes == 1, \"trained hero must trigger EnterRegion once\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local region r = CreateRegion()\n"
        "  call RegionAddRect(r, GetWorldBounds())\n"
        "  call TriggerRegisterEnterRegion(CreateTrigger(), r, Filter(function on_enter))\n"
        "endfunction\n"));
    altar = SP_SpawnAtLocation(MAKEFOURCC('h','t','o','w'), 0, &(vec2_t){ 0.0f, 0.0f });
    T_NOT_NULL(altar);
    if (!altar) { currentplayer = saved; return; }
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    unit_build(altar, MAKEFOURCC('H','p','a','l'));
    T_NOT_NULL(altar->build);
    if (altar->build) altar->build->health.value = altar->build->health.max_value;
    FOR_LOOP(step, 4) G_RunFrame();
    jass_callbyname(level.vm, "verify_trained", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    currentplayer = saved;
}

/* G_GrantKillXP resolves the hero owner's client by player number, not by raw game.clients[] slot. */
TEST(wc3_event_isolation_xp, kill_xp_uses_player_number_client_lookup) {
    uint32_t saved_num0, saved_num2;
    float saved_hxp0, saved_hxp2;
    edict_t *hero, *victim;
    reset_entities();
    setup_test_world();
    saved_num0 = game.clients[0].ps.number;
    saved_num2 = game.clients[2].ps.number;
    saved_hxp0 = game.clients[0].jass.handicap_xp;
    saved_hxp2 = game.clients[2].jass.handicap_xp;
    /* Slot 0 holds player 2 (non-zero local player); slot 2 holds player 0 with 0x XP handicap. */
    game.clients[0].ps.number = 2;
    game.clients[0].jass.handicap_xp = 2.0f;
    game.clients[2].ps.number = 0;
    game.clients[2].jass.handicap_xp = 0.0f;
    hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0.0f);
    victim = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 0.0f);
    T_NOT_NULL(hero);
    T_NOT_NULL(victim);
    if (hero && victim) {
        hero->s.player = 2;
        hero->svflags |= SVF_MONSTER;
        hero->health.value = hero->health.max_value = 500.0f;
        hero->unit_state->hero.level = 1;
        hero->unit_state->hero.xp = 0;
        victim->s.player = 1;
        victim->svflags |= SVF_MONSTER;
        G_GrantKillXP(victim, hero);
        T_ASSERT(hero->unit_state->hero.xp > 0);
    }
    game.clients[0].ps.number = saved_num0;
    game.clients[2].ps.number = saved_num2;
    game.clients[0].jass.handicap_xp = saved_hxp0;
    game.clients[2].jass.handicap_xp = saved_hxp2;
}
#endif
