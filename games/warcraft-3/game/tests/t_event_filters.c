#ifdef BZ_TESTS
/* The filters of player-unit and unit events, the sweep of #3072. 1.29.2 runs a filter right before its own trigger,
 * with the event's unit as GetFilterUnit (a unit event with a target asks with the target) and no trigger unit
 * (tools/parity/probes/event-filters.j, event-filter-kinds.j, docs/games/warcraft-3/event-filters.md). Ours dropped the
 * filter of TriggerRegisterPlayerUnitEvent and refused TriggerRegisterFilterUnitEvent. */
#include "../g_local.h"
#include "script/construction_events.h"
#include "t_utils.h"

/* Each registration adds to the log: "f" a filter that passes, "n" one that refuses, then "F", "P" (registered without a
 * filter) and "N" their triggers, each with the unit it saw. */
static char const evf_script[] =
    "globals\n"
    "  string evf_log = \"\"\n"
    "  unit evf_a = null\n"
    "  unit evf_b = null\n"
    "endglobals\n"
    "function evf_saw takes string who, unit u returns nothing\n"
    "  set evf_log = evf_log + who\n"
    "  if u == evf_a then\n"
    "    set evf_log = evf_log + \"a\"\n"
    "  elseif u == evf_b then\n"
    "    set evf_log = evf_log + \"b\"\n"
    "  endif\n"
    "  set evf_log = evf_log + \" \"\n"
    "endfunction\n"
    "function evf_pass takes nothing returns boolean\n"
    "  call evf_saw(\"f\", GetFilterUnit())\n"
    "  call BJassAssert(GetTriggerUnit() == null, \"a filter has no trigger unit\")\n"
    "  return true\n"
    "endfunction\n"
    "function evf_refuse takes nothing returns boolean\n"
    "  call evf_saw(\"n\", GetFilterUnit())\n"
    "  return false\n"
    "endfunction\n"
    "function evf_passed takes nothing returns nothing\n"
    "  call evf_saw(\"F\", GetTriggerUnit())\n"
    "  call BJassAssert(GetFilterUnit() == null, \"an action has no filter unit\")\n"
    "endfunction\n"
    "function evf_plain takes nothing returns nothing\n"
    "  call evf_saw(\"P\", GetTriggerUnit())\n"
    "endfunction\n"
    "function evf_refused takes nothing returns nothing\n"
    "  call evf_saw(\"N\", GetTriggerUnit())\n"
    "endfunction\n"
    "function evf_on takes playerunitevent p, unitevent u, boolexpr filter, code action returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  if u == null then\n"
    "    call TriggerRegisterPlayerUnitEvent(t, Player(0), p, filter)\n"
    "  else\n"
    "    call TriggerRegisterFilterUnitEvent(t, evf_a, u, filter)\n"
    "  endif\n"
    "  call TriggerAddAction(t, action)\n"
    "endfunction\n"
    "function evf_player takes integer e returns nothing\n"
    "  call evf_on(ConvertPlayerUnitEvent(e), null, Filter(function evf_pass), function evf_passed)\n"
    "  call evf_on(ConvertPlayerUnitEvent(e), null, null, function evf_plain)\n"
    "  call evf_on(ConvertPlayerUnitEvent(e), null, Filter(function evf_refuse), function evf_refused)\n"
    "endfunction\n"
    "function evf_unit takes integer e returns nothing\n"
    "  call evf_on(null, ConvertUnitEvent(e), Filter(function evf_pass), function evf_passed)\n"
    "  call evf_on(null, ConvertUnitEvent(e), Filter(function evf_refuse), function evf_refused)\n"
    "endfunction\n"
    "function evf_composite takes integer e returns nothing\n"
    "  call evf_on(ConvertPlayerUnitEvent(e), null, And(Filter(function evf_pass), Not(Filter(function evf_refuse))), function evf_passed)\n"
    "endfunction\n"
    "function evf_region takes integer e returns nothing\n"
    "  local region r = CreateRegion()\n"
    "  local trigger t = CreateTrigger()\n"
    "  call RegionAddRect(r, Rect(300.0, -100.0, 600.0, 100.0))\n"
    "  call TriggerRegisterEnterRegion(t, r, Filter(function evf_pass))\n"
    "  call TriggerAddAction(t, function evf_passed)\n"
    "endfunction\n"
    "function evf_verify takes nothing returns nothing\n"
    "  call BJassAssert(evf_log == \"%s\", \"[\" + evf_log + \"] not [%s]\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set evf_a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set evf_b = CreateUnit(Player(1), 'hpea', 900.0, 0.0, 0.0)\n"
    "  call evf_%s(%d)\n"
    "endfunction\n"
    "function evf_order takes nothing returns nothing\n"
    "  call IssueImmediateOrder(evf_a, \"holdposition\")\n"
    "endfunction\n"
    "function evf_enter takes nothing returns nothing\n"
    "  call SetUnitPosition(evf_a, 450.0, 0.0)\n"
    "endfunction\n"
    "function evf_kill takes nothing returns nothing\n"
    "  call KillUnit(evf_a)\n"
    "endfunction\n";

static edict_t *evf_unit(uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id) return g_edicts + i;
    return NULL;
}

typedef void (*evfRaise_t)(edict_t *a, edict_t *b);

static void evf_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_event_filters: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void evf_order(edict_t *a, edict_t *b) { (void)a; (void)b; evf_call("evf_order"); }
static void evf_kill(edict_t *a, edict_t *b) { (void)a; (void)b; evf_call("evf_kill"); }
static void evf_enter(edict_t *a, edict_t *b) { (void)a; (void)b; evf_call("evf_enter"); }
static void evf_train(edict_t *a, edict_t *b) { G_PublishEventWithSource(a, EVENT_PLAYER_UNIT_TRAIN_FINISH, b); }
static void evf_summon(edict_t *a, edict_t *b) { G_PublishSummonEvents(a, b); }
static void evf_attack(edict_t *a, edict_t *b) { G_PublishEventWithSource(a, EVENT_PLAYER_UNIT_ATTACKED, b); }
static void evf_construct(edict_t *a, edict_t *b) { (void)b; G_RunConstructionFinishEvents(a); }
static void evf_acquire(edict_t *a, edict_t *b) { G_PublishEventWithSource(a, EVENT_UNIT_ACQUIRED_TARGET, b); }

/* Registers `kind` ("player" or "unit") for `event`, raises it and holds the log against `want`. */
static void evf_run(cstring_t kind, uint32_t event, evfRaise_t raise, cstring_t want) {
    static char script[sizeof(evf_script) + 512];
    setup_test_world();
    level.started = level.scriptsStarted = true;
    snprintf(script, sizeof(script), evf_script, want, want, kind, event);
    T_ASSERT(run_test_jass(script));
    edict_t *a = evf_unit(MAKEFOURCC('h','f','o','o')), *b = evf_unit(MAKEFOURCC('h','p','e','a'));
    T_NOT_NULL(a); T_NOT_NULL(b);
    if (!a || !b) return;
    raise(a, b);
    G_RunEvents();
    evf_call("evf_verify");
    reset_entities();
}

TEST(wc3_event_filters, a_filter_decides_for_its_own_trigger) {
    evf_run("player", EVENT_PLAYER_UNIT_ISSUED_ORDER, evf_order, "fa Fa Pa na ");
}

TEST(wc3_event_filters, a_death_does_not_ask_its_filter) {
    evf_run("player", EVENT_PLAYER_UNIT_DEATH, evf_kill, "Fa Pa Na ");
}

/* The player's event asks with the summoner, and its trigger unit is the summoned one. */
TEST(wc3_event_filters, a_summon_asks_with_the_summoner) {
    evf_run("player", EVENT_PLAYER_UNIT_SUMMON, evf_summon, "fa Fb Pb na ");
}

TEST(wc3_event_filters, a_units_summon_asks_with_the_summoned) {
    evf_run("unit", EVENT_UNIT_SUMMON, evf_summon, "fb Fa nb ");
}

TEST(wc3_event_filters, an_acquired_target_asks_with_the_target) {
    evf_run("unit", EVENT_UNIT_ACQUIRED_TARGET, evf_acquire, "fb Fa nb ");
}

TEST(wc3_event_filters, a_units_order_does_not_ask_its_filter) {
    evf_run("unit", EVENT_UNIT_ISSUED_ORDER, evf_order, "Fa Na ");
}

/* A blow is the struck unit's event, but the filter sees who strikes. */
TEST(wc3_event_filters, an_attack_asks_with_the_attacker) {
    evf_run("player", EVENT_PLAYER_UNIT_ATTACKED, evf_attack, "fb Fa Pa nb ");
}

TEST(wc3_event_filters, a_training_asks_with_the_trainee) {
    evf_run("player", EVENT_PLAYER_UNIT_TRAIN_FINISH, evf_train, "fb Fa Pa nb ");
}

/* evf_pass holds that GetTriggerUnit is null. It gave the unit, so a filter could not tell. */
TEST(wc3_event_filters, a_region_filter_has_no_trigger_unit) { evf_run("region", 0, evf_enter, "fa Fa "); }

TEST(wc3_event_filters, a_construction_asks_with_the_building) {
    evf_run("player", EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, evf_construct, "fa Fa Pa na ");
}

/* And, Or and Not gave their operands the unit as trigger unit. */
TEST(wc3_event_filters, a_composite_filter_has_no_trigger_unit) {
    evf_run("composite", EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, evf_construct, "fa na Fa ");
}

TEST(wc3_event_filters, a_units_death_never_comes_with_a_filter) {
    evf_run("unit", EVENT_UNIT_DEATH, evf_kill, "");
}

#endif
