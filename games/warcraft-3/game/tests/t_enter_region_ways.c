#ifdef BZ_TESTS
/* #3045: 1.29.2 raises EVENT_GAME_ENTER_REGION for every newly made unit, not only for CreateUnit's: a summon, an
 * illusion, a trained unit, a construction site, RestoreUnit (tools/parity/probes/enter-ways.j). The filter runs when
 * the unit is made, before the event that tells of it, and the actions after that event's triggers, one registration
 * after the other. A unit that only comes back (raised, shown, revived where it fell) enters nothing; a Hero revived on
 * the other side of a region's edge enters or leaves it (enter-while-away.j). Ours took the map centre as the place a
 * summon came from, so a map-wide region never saw one, and told nobody of RestoreUnit or a quiet summon. */
#include "t_utils.h"
#include "t_training_io.h"
#include "../skills/s_skills.h"

void build_build(edict_t *ent);

#define ERW_FOOT MAKEFOURCC('h','f','o','o')
#define ERW_IN MAKE(vec2_t, 400.0f, 0.0f) // world units; inside both regions, off the map centre at 0, 0

/* Two regions: "map" holds the map centre, "spot" does not. Every line of the log ends in a bar. */
static char const erw_script[] =
    "globals\n"
    "  string erw_log = \"\"\n"
    "  string erw_want = \"%s\"\n"
    "  unit erw_hero = null\n"
    "endglobals\n"
    "function erw_add takes string s, unit u returns nothing\n"
    "  if GetUnitTypeId(u) == 'hfoo' then\n"
    "    set s = s + \" foot\"\n"
    "  endif\n"
    "  if IsUnitIllusion(u) then\n"
    "    set s = s + \"*\"\n"
    "  endif\n"
    "  if GetUnitState(u, UNIT_STATE_LIFE) <= 0.0 then\n"
    "    set s = s + \"+\"\n"
    "  endif\n"
    "  if IsUnitHidden(u) then\n"
    "    set s = s + \"-\"\n"
    "  endif\n"
    "  set erw_log = erw_log + s + \"|\"\n"
    "endfunction\n"
    "function erw_filter_map takes nothing returns boolean\n"
    "  call erw_add(\"f map\", GetFilterUnit())\n"
    "  return true\n"
    "endfunction\n"
    "function erw_filter_spot takes nothing returns boolean\n"
    "  call erw_add(\"f spot\", GetFilterUnit())\n"
    "  return true\n"
    "endfunction\n"
    "function erw_enter_map takes nothing returns nothing\n"
    "  call erw_add(\"map\", GetEnteringUnit())\n"
    "endfunction\n"
    "function erw_enter_spot takes nothing returns nothing\n"
    "  call erw_add(\"spot\", GetEnteringUnit())\n"
    "endfunction\n"
    "function erw_leave_spot takes nothing returns nothing\n"
    "  call erw_add(\"leave\", GetLeavingUnit())\n"
    "endfunction\n"
    "function erw_summon takes nothing returns nothing\n"
    "  call erw_add(\"summon\", GetSummonedUnit())\n"
    "endfunction\n"
    "function erw_trained takes nothing returns nothing\n"
    "  call erw_add(\"trained\", GetTrainedUnit())\n"
    "endfunction\n"
    "function erw_site takes nothing returns nothing\n"
    "  call erw_add(\"construct\", GetConstructingStructure())\n"
    "endfunction\n"
    "function erw_revived takes nothing returns nothing\n"
    "  call erw_add(\"revived\", GetTriggerUnit())\n"
    "endfunction\n"
    "function erw_on takes playerunitevent e, code c returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n"
    "  call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function erw_region takes region r, code f, code c returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterEnterRegion(t, r, Filter(f))\n"
    "  call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function erw_restore takes nothing returns nothing\n"
    "  local gamecache c = InitGameCache(\"erw.w3v\")\n"
    "  local unit u = CreateUnit(Player(0), 'hfoo', 400.0, 0.0, 0.0)\n"
    "  call BJassAssert(StoreUnit(c, \"m\", \"k\", u), \"StoreUnit\")\n"
    "  call RemoveUnit(u)\n"
    "  set erw_log = \"\"\n"
    "  call BJassAssert(RestoreUnit(c, \"m\", \"k\", Player(0), 400.0, 0.0, 0.0) != null, \"RestoreUnit\")\n"
    "  set erw_log = erw_log + \"back|\"\n"
    "endfunction\n"
    "function erw_fall takes real x returns nothing\n"
    "  set erw_hero = CreateUnit(Player(0), 'Hpal', x, 0.0, 0.0)\n"
    "  call KillUnit(erw_hero)\n"
    "endfunction\n"
    "function erw_fall_in takes nothing returns nothing\n"
    "  call erw_fall(400.0)\n"
    "endfunction\n"
    "function erw_fall_out takes nothing returns nothing\n"
    "  call erw_fall(-400.0)\n"
    "endfunction\n"
    "function erw_revive takes real x returns nothing\n"
    "  set erw_log = \"\"\n"
    "  call BJassAssert(ReviveHero(erw_hero, x, 0.0, false), \"ReviveHero\")\n"
    "  set erw_log = erw_log + \"back|\"\n"
    "endfunction\n"
    "function erw_revive_in takes nothing returns nothing\n"
    "  call erw_revive(400.0)\n"
    "endfunction\n"
    "function erw_revive_out takes nothing returns nothing\n"
    "  call erw_revive(-400.0)\n"
    "endfunction\n"
    "function erw_clear takes nothing returns nothing\n"
    "  set erw_log = \"\"\n"
    "endfunction\n"
    "function erw_range takes nothing returns nothing\n"
    "  call erw_add(\"range\", GetTriggerUnit())\n"
    "endfunction\n"
    "function erw_watch takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  local unit u = CreateUnit(Player(0), 'hpea', 400.0, 200.0, 0.0)\n"
    "  call TriggerRegisterUnitInRange(t, u, 400.0, null)\n"
    "  call TriggerAddAction(t, function erw_range)\n"
    "endfunction\n"
    "function erw_no_foot takes nothing returns nothing\n"
    "  local integer i = 0\n"
    "  loop\n"
    "    exitwhen i >= StringLength(erw_log)\n"
    "    call BJassAssert(SubString(erw_log, i, i + 4) != \"foot\", erw_log)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "endfunction\n"
    "function erw_create takes nothing returns nothing\n"
    "  call CreateUnit(Player(0), 'hfoo', 400.0, 0.0, 0.0)\n"
    "endfunction\n"
    "function erw_blight takes nothing returns nothing\n"
    "  call BJassAssert(CreateBlightedGoldmine(Player(0), 400.0, 0.0, 0.0) != null, \"CreateBlightedGoldmine\")\n"
    "  set erw_log = erw_log + \"back|\"\n"
    "endfunction\n"
    "function erw_verify takes nothing returns nothing\n"
    "  call BJassAssert(erw_log == erw_want, \"[\" + erw_log + \"] not [\" + erw_want + \"]\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local region m = CreateRegion()\n"
    "  local region s = CreateRegion()\n"
    "  local trigger t = CreateTrigger()\n"
    "  call RegionAddRect(s, Rect(150.0, -700.0, 700.0, 700.0))\n" /* the one added last comes first (#3071) */
    "  call RegionAddRect(m, Rect(-900.0, -900.0, 900.0, 900.0))\n"
    "  call erw_region(m, function erw_filter_map, function erw_enter_map)\n"
    "  call erw_region(s, function erw_filter_spot, function erw_enter_spot)\n"
    "  call TriggerRegisterLeaveRegion(t, s, null)\n"
    "  call TriggerAddAction(t, function erw_leave_spot)\n"
    "  call erw_on(EVENT_PLAYER_UNIT_SUMMON, function erw_summon)\n"
    "  call erw_on(EVENT_PLAYER_UNIT_TRAIN_FINISH, function erw_trained)\n"
    "  call erw_on(EVENT_PLAYER_UNIT_CONSTRUCT_START, function erw_site)\n"
    "  call erw_on(ConvertPlayerUnitEvent(46), function erw_revived)\n"
    "endfunction\n";

static void erw_begin(cstring_t want) {
    static char script[sizeof(erw_script) + 512];
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    level.started = level.scriptsStarted = true;
    snprintf(script, sizeof(script), erw_script, want);
    T_ASSERT(run_test_jass(script));
}

static void erw_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_enter_region_ways: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* One frame, in which the whole log has to come. */
static void erw_end(void) {
    globals.RunFrame();
    erw_call("erw_verify");
    reset_entities();
}

static edict_t *erw_caster(void) {
    edict_t *caster = alloc_test_unit(ERW_FOOT, 64.0f, 0.0f);
    caster->svflags |= SVF_MONSTER;
    caster->stand = unit_stand;
    caster->old_origin = caster->s.origin2;
    return caster;
}

TEST(wc3_enter_region_ways, a_summon_enters_before_the_summon_trigger_and_acts_after_it) {
    erw_begin("f map foot|f spot foot|summon foot|map foot|spot foot|");
    T_NOT_NULL(S_SummonAt(erw_caster(), ERW_FOOT, &ERW_IN, 30.0f));
    erw_end();
}

/* A Locust or a factory's Goblin raises no summon event, and the second unit's filters do not wait for the first's
 * actions. */
TEST(wc3_enter_region_ways, quiet_summons_run_one_registration_after_the_other) {
    erw_begin("f map foot|f spot foot|f map foot|f spot foot|map foot|map foot|spot foot|spot foot|");
    edict_t *caster = erw_caster();
    T_NOT_NULL(S_SummonQuietAt(caster, ERW_FOOT, &ERW_IN, 30.0f));
    T_NOT_NULL(S_SummonQuietAt(caster, ERW_FOOT, &MAKE(vec2_t, 400.0f, 200.0f), 30.0f));
    erw_end();
}

TEST(wc3_enter_region_ways, an_illusion_is_one_already_in_the_filter) {
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;EBB;Y2;X9\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Rng1\"\n"
        "C;Y2;X1;K\"AIil\"\nC;Y2;X2;K\"AIil\"\nC;Y2;X3;K\"ground,air,friend,self\"\nC;Y2;X4;K\"60\"\nC;Y2;X5;K\"0\"\n"
        "C;Y2;X6;K\"2\"\nC;Y2;X7;K\"0\"\nC;Y2;X8;K\"BIil\"\nC;Y2;X9;K\"500\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    erw_begin("f map foot*|f spot foot*|summon foot*|map foot*|spot foot*|");
    edict_t *caster = erw_caster(), *target = alloc_test_unit(ERW_FOOT, ERW_IN.x, ERW_IN.y);
    target->svflags |= SVF_MONSTER;
    target->old_origin = target->s.origin2;
    target->stand = unit_stand;
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','I','i','l'));
    spellTarget_t const at = { .type = SPELL_TARGET_UNIT, .entity = target };
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &at)));
    erw_end();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* The trainee exists from the moment it is queued here. It enters nothing until it is done. */
TEST(wc3_enter_region_ways, a_trainee_enters_when_it_is_done) {
    UnitProfile_t const profile = { .trains = "hfoo" };
    erw_begin("f map foot|f spot foot|trained foot|map foot|spot foot|");
    edict_t *barracks = SP_SpawnAtLocationNoBirth(FS_SLKKey("hbar"), 0, &ERW_IN);
    G_UnitEnteredWorld(barracks);
    barracks->data.UnitProfile = &profile;
    G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    struct game_import saved = training_mute_hud();
    globals.RunFrame();
    T_ASSERT(SP_TrainUnit(barracks, ERW_FOOT));
    edict_t *trainee = barracks->build;
    T_NOT_NULL(trainee);
    erw_call("erw_clear");
    FOR_LOOP(i, 5) globals.RunFrame();
    T_ASSERT(G_UnitHasFlag(trainee, UNIT_FLAG_TRAINING));
    trainee->health.value = trainee->health.max_value;
    globals.RunFrame();
    T_ASSERT(!G_UnitHasFlag(trainee, UNIT_FLAG_TRAINING));
    gi = saved;
    erw_call("erw_verify");
    reset_entities();
}

TEST(wc3_enter_region_ways, a_construction_site_enters_before_its_start_event) {
    static UnitProfile_t const profile = { .builds = "hbar" };
    vec2_t point = { 384.0f, 64.0f };
    erw_begin("f map|f spot|construct|map|spot|");
    gameClient_t *client = &game.clients[0];
    edict_t *worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 64.0f, 0.0f);
    worker->data.UnitProfile = &profile;
    worker->s.player = client->ps.number;
    worker->svflags |= SVF_MONSTER;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->think = monster_think;
    worker->collision = 16.0f;
    gi.LinkEntity(worker);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    T_ASSERT(G_IssueBuildOrder(worker, MAKEFOURCC('h','b','a','r'), &point));
    build_build(worker);
    T_NOT_NULL(worker->build);
    G_RunEvents();
    erw_call("erw_verify");
    reset_entities();
}

TEST(wc3_enter_region_ways, restore_unit_filters_before_it_returns) {
    erw_begin("f map foot|f spot foot|back|map foot|spot foot|");
    erw_call("erw_restore");
    erw_end();
}

/* A Graveyard's corpse: the filters see the unit alive, the actions its corpse. */
TEST(wc3_enter_region_ways, a_graveyard_corpse_is_alive_in_the_filter) {
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;EBB;Y2;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Cool1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"UnitID1\"\n"
        "C;Y2;X1;K\"Agyd\"\nC;Y2;X2;K\"Agyd\"\nC;Y2;X3;K1\nC;Y2;X4;K1\nC;Y2;X5;K1\nC;Y2;X6;K64\nC;Y2;X7;K128\n"
        "C;Y2;X8;K\"hfoo\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    erw_begin("f map foot|f spot foot|map foot+|spot foot+|");
    edict_t *graveyard = alloc_test_unit(MAKEFOURCC('u','g','r','v'), ERW_IN.x, ERW_IN.y);
    graveyard->svflags |= SVF_MONSTER;
    graveyard->health.value = graveyard->health.max_value = 900;
    graveyard->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','g','y','d'), .level = 1);
    S_RunAbilityUpdates(graveyard);
    level.time += 1000;
    FILTER_EDICTS(ent, ent->inuse && ent->owner == graveyard && ent->think == graveyard_think) graveyard_think(ent);
    G_RunEvents();
    erw_call("erw_verify");
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* 1.29.2 raises nothing for it (enter-ways.j, case "egg"), as it is no new unit. */
TEST(wc3_enter_region_ways, a_phoenix_egg_enters_nothing) {
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"UnitID1\"\n"
        "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\n"
        "C;Y2;X1;K\"Aphx\"\nC;Y2;X2;K\"Aphx\"\nC;Y2;X3;K1\nC;Y2;X4;K\"hpea\"\nC;Y2;X5;K\"hfoo\"\nC;Y2;X6;K1\n"
        "C;Y2;X7;K10\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    erw_begin("");
    edict_t *bird = alloc_test_unit(MAKEFOURCC('h','p','e','a'), ERW_IN.x, ERW_IN.y);
    bird->svflags |= SVF_MONSTER;
    bird->stand = unit_stand;
    bird->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','p','h','x'), .level = 1);
    unit_die(bird, NULL);
    level.time += 1000;
    S_RunAbilityUpdates(bird);
    T_EQ(bird->class_id, ERW_FOOT); /* the unit itself (#3077) */
    T_ASSERT(!M_IsDead(bird));
    erw_end();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A dismount reports the Archer (DataA) before the Hippogryph (DataB), though the mount is placed first. */
TEST(wc3_enter_region_ways, a_dismounted_archer_enters_before_its_mount) {
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;EBB;Y2;X6\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y1;X6;K\"DataB1\"\n"
        "C;Y2;X1;K\"Adec\"\nC;Y2;X2;K\"Adec\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X5;K\"hfoo\"\nC;Y2;X6;K\"hpea\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    erw_begin("f map foot|f spot foot|f map|f spot|map foot|map|spot foot|spot|");
    edict_t *rider = alloc_test_unit(ERW_FOOT, ERW_IN.x, ERW_IN.y);
    rider->svflags |= SVF_MONSTER;
    rider->stand = unit_stand;
    rider->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','d','e','c'), .level = 1);
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','d','e','c'));
    spellTarget_t const at = { .type = SPELL_TARGET_NONE };
    T_ASSERT(S_AbilityMessage(rider, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &at)));
    erw_end();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A unit no event tells of. */
TEST(wc3_enter_region_ways, an_unannounced_unit_enters_in_the_frame_it_is_made) {
    erw_begin("f map foot|f spot foot|map foot|spot foot|");
    T_NOT_NULL(SP_SpawnAtLocationNoBirth(ERW_FOOT, 0, &ERW_IN));
    erw_end();
}

/* Animate Dead and Resurrection tell of a unit that was in play already. */
TEST(wc3_enter_region_ways, a_raised_unit_enters_nothing) {
    erw_begin("summon foot|");
    edict_t *caster = erw_caster(), *raised = alloc_test_unit(ERW_FOOT, ERW_IN.x, ERW_IN.y);
    raised->svflags |= SVF_MONSTER;
    raised->stand = unit_stand;
    raised->old_origin = raised->s.origin2;
    G_PublishSummonEvents(caster, raised);
    erw_end();
}

/* A unit that comes into play inside a watched unit's range counts as coming within it, at the next look and once
 * (enter-in-range.j). */
static void erw_in_range(cstring_t create, cstring_t want) {
    erw_begin(want);
    edict_t *caster = create ? NULL : erw_caster(); /* stands there before the summon: it comes within range itself */
    erw_call("erw_watch");
    FOR_LOOP(i, 3) globals.RunFrame();
    erw_call("erw_clear");
    if (create) erw_call(create);
    else T_NOT_NULL(S_SummonQuietAt(caster, ERW_FOOT, &ERW_IN, 30.0f));
    FOR_LOOP(i, 3) globals.RunFrame();
    erw_end();
}

TEST(wc3_enter_region_ways, a_created_unit_comes_within_range) {
    erw_in_range("erw_create", "f map foot|f spot foot|map foot|spot foot|range foot|");
}

TEST(wc3_enter_region_ways, a_summon_comes_within_range) {
    erw_in_range(NULL, "f map foot|f spot foot|map foot|spot foot|range foot|");
}

/* Both mines CreateBlightedGoldmine makes enter, the Gold Mine under the haunted one first and not hidden yet. */
TEST(wc3_enter_region_ways, a_blighted_mine_enters_after_the_mine_under_it) {
    erw_begin("f map|f spot|f map|f spot|back|map-|map|spot-|spot|");
    erw_call("erw_blight");
    erw_end();
}

/* A trainee in its queue stands hidden in its producer: nobody's range sees it. */
TEST(wc3_enter_region_ways, a_hidden_trainee_is_in_nobodys_range) {
    erw_begin("");
    edict_t *barracks = SP_SpawnAtLocationNoBirth(FS_SLKKey("hbar"), 0, &ERW_IN);
    UnitProfile_t const profile = { .trains = "hfoo" };
    barracks->data.UnitProfile = &profile;
    G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    struct game_import saved = training_mute_hud();
    T_ASSERT(SP_TrainUnit(barracks, ERW_FOOT));
    FOR_LOOP(i, 3) globals.RunFrame();
    erw_call("erw_watch");
    FOR_LOOP(i, 3) globals.RunFrame();
    T_ASSERT(barracks->build && G_UnitHasFlag(barracks->build, UNIT_FLAG_TRAINING));
    gi = saved;
    erw_call("erw_no_foot");
    reset_entities();
}

static void erw_revive(cstring_t fall, cstring_t revive, cstring_t want) {
    erw_begin(want);
    erw_call(fall);
    FOR_LOOP(i, 3) globals.RunFrame();
    erw_call(revive);
    erw_end();
}

TEST(wc3_enter_region_ways, a_hero_revived_where_it_fell_enters_nothing) {
    erw_revive("erw_fall_in", "erw_revive_in", "revived|back|");
}

TEST(wc3_enter_region_ways, a_hero_revived_in_another_region_enters_it) {
    erw_revive("erw_fall_out", "erw_revive_in", "f spot|revived|back|spot|");
}

/* The range trigger waits for the end of the script too. */
TEST(wc3_enter_region_ways, a_hero_revived_within_range_is_seen_after_the_script) {
    erw_begin("f spot|revived|back|spot|range|");
    erw_call("erw_watch");
    erw_call("erw_fall_out");
    FOR_LOOP(i, 3) globals.RunFrame();
    erw_call("erw_revive_in");
    erw_end();
}

TEST(wc3_enter_region_ways, a_hero_revived_outside_its_region_leaves_it) {
    erw_revive("erw_fall_in", "erw_revive_out", "revived|back|leave|");
}
#endif
