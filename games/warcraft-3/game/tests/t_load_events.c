#ifdef BZ_TESTS
/* #3073: EVENT_PLAYER_UNIT_LOADED and EVENT_UNIT_LOADED never came. Measured in 1.29.2 with
 * tools/parity/probes/load-events.j (docs/games/warcraft-3/trigger-events.md#load-events): they belong to the unit that is
 * taken, for its owner and for itself, and come from every hold, Devour's and the corpses' included. */
#include "t_zeppelin_fixture.h"
#include "skills/s_skills.h"

/* Logs the events of every unit that stands when levt_watch runs, and of both players. */
static char const levt_script[] =
    "globals\n"
    "  string levt_log = \"\"\n"
    "  unit levt_holder = null\n"
    "endglobals\n"
    "function levt_flag takes boolean b returns string\n"
    "  if b then\n"
    "    return \"y\"\n"
    "  endif\n"
    "  return \"n\"\n"
    "endfunction\n"
    "function levt_add takes string who returns nothing\n"
    "  local string s = who\n"
    "  if GetTriggerUnit() == GetLoadedUnit() and GetLoadedUnit() != null then\n"
    "    set s = s + \" \" + GetUnitName(GetLoadedUnit())\n"
    "  endif\n"
    "  if GetTransportUnit() == levt_holder and levt_holder != null then\n"
    "    set s = s + \" into holder\"\n"
    "  endif\n"
    "  set s = s + \" in=\" + levt_flag(IsUnitInTransport(GetLoadedUnit(), levt_holder)) + levt_flag(IsUnitLoaded(GetLoadedUnit()))\n"
    "  set levt_log = levt_log + s + \" hidden=\" + levt_flag(IsUnitHidden(GetLoadedUnit())) + \"|\"\n"
    "endfunction\n"
    "function levt_p0 takes nothing returns nothing\n"
    "  call levt_add(\"p0\")\n"
    "endfunction\n"
    "function levt_p1 takes nothing returns nothing\n"
    "  call levt_add(\"p1\")\n"
    "endfunction\n"
    "function levt_unit takes nothing returns nothing\n"
    "  call levt_add(\"unit\")\n"
    "endfunction\n"
    "function levt_each takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  if GetUnitTypeId(GetEnumUnit()) != 'hfoo' then\n"
    "    set levt_holder = GetEnumUnit()\n"
    "  endif\n"
    "  call TriggerRegisterUnitEvent(t, GetEnumUnit(), ConvertUnitEvent(88))\n"
    "  call TriggerAddAction(t, function levt_unit)\n"
    "endfunction\n"
    "function levt_on takes integer p, code c returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(p), ConvertPlayerUnitEvent(51), null)\n"
    "  call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function levt_watch takes nothing returns nothing\n"
    "  local group g = CreateGroup()\n"
    "  call levt_on(0, function levt_p0)\n"
    "  call levt_on(1, function levt_p1)\n"
    "  call GroupEnumUnitsInRange(g, 0.0, 0.0, 1000.0, null)\n"
    "  call ForGroup(g, function levt_each)\n"
    "endfunction\n"
    "function levt_own takes nothing returns nothing\n"
    "  call BJassAssert(levt_log == \"p0 hfoo into holder in=yy hidden=y|unit hfoo into holder in=yy hidden=y|\", levt_log)\n"
    "endfunction\n"
    "function levt_enemy takes nothing returns nothing\n"
    "  call BJassAssert(levt_log == \"p1 hfoo into holder in=yy hidden=y|unit hfoo into holder in=yy hidden=y|\", levt_log)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static void levt_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_load_events: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void levt_begin(void) {
    level.started = level.scriptsStarted = true;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(levt_script));
}

/* Runs what has been queued and holds the log against `function`. */
static void levt_expect(cstring_t function) {
    G_RunEvents();
    jass_runevents(level.vm);
    levt_call(function);
}

TEST(wc3_load_events, a_transport_tells_of_the_unit_it_takes) {
    zloFix_t fix;
    zlo_setup(&fix);
    levt_begin();
    edict_t *zep = zlo_zeppelin(), *foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 0, NULL, 31.0f);
    levt_call("levt_watch");
    T_ASSERT(S_CargoTryLoad(zep, foot));
    levt_expect("levt_own");
    zlo_done(&fix);
}

/* A load that is refused tells of nothing, and letting a unit out neither. */
TEST(wc3_load_events, only_a_load_tells) {
    zloFix_t fix;
    zlo_setup(&fix);
    levt_begin();
    edict_t *zep = zlo_zeppelin(), *foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 0, NULL, 31.0f);
    edict_t *enemy = zlo_unit(MAKEFOURCC('h','f','o','o'), -100.0f, 1, NULL, 31.0f);
    levt_call("levt_watch");
    T_ASSERT(!S_CargoTryLoad(zep, enemy));
    T_ASSERT(S_CargoTryLoad(zep, foot));
    G_RunEvents();
    S_CargoReleaseUnit(foot);
    T_NULL(S_CargoTransportForUnit(foot));
    levt_expect("levt_own");
    zlo_done(&fix);
}

/* How many stop orders `unit` was told of since the queue stood at `first`. */
static uint32_t levt_stops(edict_t const *unit, uint32_t first) {
    uint32_t stops = 0;
    for (uint32_t i = first; i < level.events.write; i++)
        stops += G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            G_QueuedEvent(i)->value == (int32_t)G_OrderId("stop");
    return stops;
}

/* 1.29.2 gives the passenger of a killed or removed holder a "stop" (tools/parity/probes/passenger-stop.j). */
static void levt_holder_goes(bool killed) {
    zloFix_t fix;
    zlo_setup(&fix);
    edict_t *zep = zlo_zeppelin(), *foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 0, NULL, 31.0f);
    zep->die = unit_die;
    T_ASSERT(S_CargoTryLoad(zep, foot));
    uint32_t const first = level.events.write;
    if (killed) unit_die(zep, NULL);
    else G_FreeEdict(zep);
    T_EQ(levt_stops(foot, first), 1u);
    T_EQ(G_ScriptCurrentOrderId(foot), G_OrderId("stop")); /* the event reads its order, which is over after it (#3286) */
    G_RunEvents();
    T_EQ(G_ScriptCurrentOrderId(foot), 0u);
    T_ASSERT(!(foot->s.renderfx & RF_HIDDEN));
    zlo_done(&fix);
}

TEST(wc3_load_events, a_dying_transport_stops_its_passenger) { levt_holder_goes(true); }
TEST(wc3_load_events, a_removed_transport_stops_its_passenger) { levt_holder_goes(false); }

static char const levt_devour_slk[] =
    "ID;PWXL;N;EBB;Y3;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"DataB1\"\n"
    "C;Y2;X1;K\"Adev\"\nC;Y2;X2;K\"Adev\"\nC;Y2;X3;K\"ground,nonhero,enemy,organic\"\nC;Y2;X4;K300\nC;Y2;X5;K5\n"
    "C;Y3;X1;K\"Advc\"\nC;Y3;X2;K\"Advc\"\nC;Y3;X5;K1\nC;Y3;X6;K1\nE\n";

/* The Kodo's stomach is a hold too: the event is the swallowed unit's, for its own player, and a script reads it as
 * loaded. 1.29.2 takes a paused unit; ours refused it. */
TEST(wc3_load_events, devour_tells_of_the_unit_it_swallows) {
    static UnitAbilities_t const abilities = { .abilList = "Adev,Advc" };
    abilityitem_t item;
    zloFix_t fix;
    zlo_setup(&fix);
    slkTestData_t *rows = parse_slk_string(levt_devour_slk), *old = G_SetSLKRows("AbilityData", rows);
    levt_begin();
    memset(level.alliances, 0, sizeof(level.alliances));
    edict_t *kodo = zlo_unit(MAKEFOURCC('o','k','o','d'), 0.0f, 0, &abilities, 48.0f);
    edict_t *foot = zlo_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 1, NULL, 31.0f);
    G_SetUnitFlag(foot, UNIT_FLAG_PAUSED, true);
    levt_call("levt_watch");
    item = S_AbilityItem(MAKEFOURCC('A','d','e','v'));
    spellTarget_t target = { .type = SPELL_TARGET_UNIT, .entity = foot };
    abilityCall_t const call = { .item = &item, .target = &target };
    T_ASSERT(S_AbilityMessage(kodo, A_EXECUTE, &call));
    levt_expect("levt_enemy");
    uint32_t const first = level.events.write;
    S_DevourUnitExit(kodo); /* the Kodo dies */
    T_EQ(levt_stops(foot, first), 1u);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    zlo_done(&fix);
}
#endif
