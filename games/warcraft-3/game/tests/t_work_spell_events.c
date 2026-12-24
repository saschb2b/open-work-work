#ifdef BZ_TESTS
/* #3201: 1.29.2 raises the spell events for a worker's Repair and a transport's Load and Drop. SPELL_CHANNEL, CAST and
 * EFFECT come as the work begins, inside the order when the target is in reach, FINISH and ENDCAST as it ends, and
 * ENDCAST alone, before the new order's event, when an order or a death cuts it. A "stop" in the EFFECT trigger keeps
 * the work from happening (tools/parity/probes/work-spell-events.j, cargo-spell-events.j). Ours raised none.
 * The log: c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST, then b when it names the target and - when it names none,
 * the target point's x and the unit's current order; o, p, t an order event and its id; L a unit loaded; d a death.
 * See docs/games/warcraft-3/work-spell-events.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"

bool repair_build_primary(edict_t *ent, edict_t *building);

#define WSE_DUR 500 // ms; the stock Zeppelin hold's (Sch3) Dur1, how long Drop lasts past the last unit

static cstring_t const wse_script =
    "globals\n"
    "  unit a = null\n"
    "  unit b = null\n"
    "  string seen = \"\"\n"
    "  integer skill = 0\n"
    "  integer unitform = 0\n"
    "  boolean cut = false\n"
    /* The fixture's common.j has only SPELL_EFFECT; the unit forms are 17 higher. */
    "  integer CHANNEL = 275\n"
    "  integer CAST = 276\n"
    "  integer EFFECT = 277\n"
    "  integer FINISH = 278\n"
    "  integer ENDCAST = 279\n"
    "  integer UNITFORM = 17\n"
    "endglobals\n"
    "function ws_order takes nothing returns nothing\n"
    "  local string s = \"o\"\n"
    "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then\n"
    "    set s = \"p\"\n"
    "  elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then\n"
    "    set s = \"t\"\n"
    "  endif\n"
    "  set seen = seen + s + I2S(GetIssuedOrderId()) + \" \"\n"
    "endfunction\n"
    "function ws_spell takes nothing returns nothing\n"
    "  local integer e = GetHandleId(GetTriggerEventId())\n"
    "  local string s = \"n\"\n"
    "  if e == CHANNEL then\n"
    "    set s = \"c\"\n"
    "  elseif e == CAST then\n"
    "    set s = \"s\"\n"
    "  elseif e == EFFECT then\n"
    "    set s = \"e\"\n"
    "  elseif e == FINISH then\n"
    "    set s = \"f\"\n"
    "  endif\n"
    "  if GetTriggerUnit() != a or GetSpellAbilityId() != skill then\n"
    "    set s = s + \"?\"\n"
    "  endif\n"
    "  if GetSpellTargetUnit() == null then\n"
    "    set s = s + \"-\"\n"
    "  elseif GetSpellTargetUnit() == b then\n"
    "    set s = s + \"b\"\n"
    "  endif\n"
    "  set seen = seen + s + I2S(R2I(GetSpellTargetX())) + \"/\" + I2S(GetUnitCurrentOrder(a)) + \" \"\n"
    "  if cut and e == EFFECT then\n"
    "    call IssueImmediateOrder(a, \"stop\")\n"
    "  endif\n"
    "endfunction\n"
    "function ws_unitform takes nothing returns nothing\n"
    "  set unitform = unitform + 1\n"
    "endfunction\n"
    "function ws_loaded takes nothing returns nothing\n"
    "  set seen = seen + \"L \"\n"
    "endfunction\n"
    "function ws_death takes nothing returns nothing\n"
    "  set seen = seen + \"d \"\n"
    "endfunction\n"
    "function ws_on takes playerunitevent e, code c returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n"
    "  call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function ws_pick takes integer id returns unit\n"
    "  local group g = CreateGroup()\n"
    "  local unit u\n"
    "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
    "  loop\n"
    "    set u = FirstOfGroup(g)\n"
    "    exitwhen u == null or GetUnitTypeId(u) == id\n"
    "    call GroupRemoveUnit(g, u)\n"
    "  endloop\n"
    "  call DestroyGroup(g)\n"
    "  return u\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  local integer e = CHANNEL\n"
    "  set a = ws_pick('hpea')\n"
    "  set b = ws_pick('hbar')\n"
    "  set skill = 'Ahrp'\n"
    "  if a == null then\n"
    "    set a = ws_pick('nzep')\n"
    "    set b = ws_pick('hfoo')\n"
    "    set skill = 'Aloa'\n"
    "  endif\n"
    "  call ws_on(EVENT_PLAYER_UNIT_ISSUED_ORDER, function ws_order)\n"
    "  call ws_on(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function ws_order)\n"
    "  call ws_on(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function ws_order)\n"
    "  loop\n"
    "    exitwhen e > ENDCAST\n"
    "    call ws_on(ConvertPlayerUnitEvent(e), function ws_spell)\n"
    "    call TriggerRegisterUnitEvent(t, a, ConvertUnitEvent(e + UNITFORM))\n"
    "    set e = e + 1\n"
    "  endloop\n"
    "  call ws_on(ConvertPlayerUnitEvent(51), function ws_loaded)\n"
    "  call ws_on(EVENT_PLAYER_UNIT_DEATH, function ws_death)\n"
    "  call TriggerAddAction(t, function ws_unitform)\n"
    "endfunction\n"
    /* The log since the last look, and what the unit reads now. */
    "function ws_check takes string expected, integer order returns nothing\n"
    "  call BJassAssert(seen == expected, \"seen \" + seen)\n"
    "  call BJassAssert(GetUnitCurrentOrder(a) == order, \"reads \" + I2S(GetUnitCurrentOrder(a)))\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function ws_cut takes nothing returns nothing\n"
    "  set cut = true\n"
    "endfunction\n"
    "function ws_repair takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(a, \"repair\", b), \"repair taken\")\n"
    "endfunction\n"
    "function ws_repair_near takes nothing returns nothing\n"
    "  call ws_repair()\n"
    "  call ws_check(\"t852024 cb64/852024 sb64/852024 eb64/852024 \", 852024)\n"
    "endfunction\n"
    "function ws_smart_near takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(a, \"smart\", b), \"smart taken\")\n"
    "  call ws_check(\"t851971 cb64/851971 sb64/851971 eb64/851971 \", 851971)\n"
    "endfunction\n"
    "function ws_repair_cut takes nothing returns nothing\n"
    "  call ws_cut()\n"
    "  call ws_repair()\n"
    "  call ws_check(\"t852024 cb64/852024 sb64/852024 eb64/852024 nb64/852024 o851972 \", 0)\n"
    "endfunction\n"
    "function ws_repair_far takes nothing returns nothing\n"
    "  call ws_repair()\n"
    "  call ws_check(\"t852024 \", 852024)\n"
    "endfunction\n"
    "function ws_walk_stop takes nothing returns nothing\n"
    "  call ws_repair_far()\n"
    "  call IssueImmediateOrder(a, \"stop\")\n"
    "  call ws_check(\"o851972 \", 0)\n"
    "endfunction\n"
    "function ws_arrived takes nothing returns nothing\n"
    "  call ws_check(\"cb400/852024 sb400/852024 eb400/852024 \", 852024)\n"
    "endfunction\n"
    "function ws_quiet takes nothing returns nothing\n"
    "  call ws_check(\"\", 852024)\n"
    "endfunction\n"
    "function ws_repaired takes nothing returns nothing\n"
    "  call ws_check(\"f-0/852024 n-0/852024 \", 0)\n"
    "  call BJassAssert(unitform == 5, \"unit form \" + I2S(unitform))\n"
    "endfunction\n"
    "function ws_stop takes nothing returns nothing\n"
    "  call IssueImmediateOrder(a, \"stop\")\n"
    "  call ws_check(\"nb64/852024 o851972 \", 0)\n"
    "endfunction\n"
    "function ws_move takes nothing returns nothing\n"
    "  call IssuePointOrder(a, \"move\", -300.0, 0.0)\n"
    "  call ws_check(\"nb64/852024 p851986 \", 851986)\n"
    "endfunction\n"
    "function ws_attack takes nothing returns nothing\n"
    "  call IssuePointOrder(a, \"attack\", -300.0, 0.0)\n"
    "  call ws_check(\"nb64/852024 p851983 \", 851983)\n"
    "endfunction\n"
    "function ws_again takes nothing returns nothing\n"
    "  call ws_repair()\n"
    "  call ws_check(\"\", 852024)\n"
    "endfunction\n"
    "function ws_site_begun takes nothing returns nothing\n"
    "  call ws_check(\"t852024 cb0/852024 sb0/852024 eb0/852024 \", 852024)\n"
    "endfunction\n"
    "function ws_forget takes nothing returns nothing\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function ws_taken_over takes nothing returns nothing\n" /* it names no place, as the worker gives itself the order */
    "  call ws_check(\"f-0/852024 n-0/852024 t852024 cb0/852024 sb0/852024 eb0/852024 \", 852024)\n"
    "endfunction\n"
    "function ws_pause takes nothing returns nothing\n"
    "  call PauseUnit(a, true)\n"
    "  call ws_check(\"nb64/852024 p851973 \", 851973)\n"
    "endfunction\n"
    "function ws_unpause takes nothing returns nothing\n"
    "  call PauseUnit(a, false)\n"
    "endfunction\n"
    "function ws_stunned takes nothing returns nothing\n"
    "  call ws_check(\"nb64/852024 t851973 \", 851973)\n"
    "endfunction\n"
    "function ws_begun_anew takes nothing returns nothing\n"
    "  call ws_check(\"t852024 cb64/852024 sb64/852024 eb64/852024 \", 852024)\n"
    "endfunction\n"
    "function ws_cancel takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrderById(b, 851976), \"cancel taken\")\n"
    "  call ws_check(\"o851976 d \", 852024)\n"
    "endfunction\n"
    "function ws_kill takes nothing returns nothing\n"
    "  call KillUnit(a)\n"
    "  call ws_check(\"nb64/852024 d \", 0)\n"
    "endfunction\n"
    "function ws_remove takes nothing returns nothing\n"
    "  call RemoveUnit(a)\n"
    "  call BJassAssert(seen == \"nb64/852024 \", \"seen \" + seen)\n"
    "endfunction\n"
    "function ws_raze takes nothing returns nothing\n"
    "  call KillUnit(b)\n"
    "  call ws_check(\"d \", 852024)\n"
    "endfunction\n"
    "function ws_autocast takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrder(a, \"repairon\"), \"repairon taken\")\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function ws_autocast_begun takes nothing returns nothing\n" /* it names the building, not its place */
    "  call ws_check(\"t852024 cb0/852024 sb0/852024 eb0/852024 \", 852024)\n"
    "endfunction\n"
    "function ws_load takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(a, \"load\", b), \"load taken\")\n"
    "endfunction\n"
    "function ws_load_near takes nothing returns nothing\n"
    "  call ws_load()\n"
    "  call BJassAssert(IsUnitInTransport(b, a), \"in\")\n"
    "  call ws_check(\"t852046 cb100/852046 sb100/852046 eb100/852046 o851972 L \", 852046)\n"
    "endfunction\n"
    "function ws_load_cut takes nothing returns nothing\n"
    "  call ws_cut()\n"
    "  call ws_load()\n"
    "  call ws_check(\"t852046 cb100/852046 sb100/852046 eb100/852046 nb100/852046 o851972 \", 0)\n"
    "endfunction\n"
    "function ws_load_far takes nothing returns nothing\n"
    "  call ws_load()\n"
    "  call ws_check(\"t852046 \", 852046)\n"
    "endfunction\n"
    "function ws_load_done takes nothing returns nothing\n"
    "  call ws_check(\"f-0/852046 n-0/852046 \", 0)\n"
    "endfunction\n"
    "function ws_load_flown takes nothing returns nothing\n"
    "  call BJassAssert(IsUnitInTransport(b, a), \"in\")\n"
    "  call ws_check(\"cb400/852046 sb400/852046 eb400/852046 o851972 L f-0/852046 n-0/852046 \", 0)\n"
    "endfunction\n"
    "function ws_left_out takes nothing returns nothing\n"
    "  call BJassAssert(not IsUnitInTransport(b, a), \"out\")\n"
    "  call ws_check(\"\", 0)\n"
    "endfunction\n"
    "function ws_unloadall takes nothing returns nothing\n"
    "  set skill = 'Adro'\n"
    "  set seen = \"\"\n"
    "  call BJassAssert(IssuePointOrder(a, \"unloadall\", 300.0, 0.0), \"unloadall taken\")\n"
    "  call ws_check(\"p852048 \", 852048)\n"
    "endfunction\n"
    "function ws_unloading takes nothing returns nothing\n"
    "  call BJassAssert(not IsUnitInTransport(b, a), \"out\")\n"
    "  call ws_check(\"c-300/852048 s-300/852048 e-300/852048 o851972 \", 852048)\n"
    "endfunction\n"
    "function ws_unloaded takes nothing returns nothing\n"
    "  call ws_check(\"f-0/852048 n-0/852048 \", 0)\n"
    "endfunction\n"
    "function ws_unload_stop takes nothing returns nothing\n"
    "  call IssueImmediateOrder(a, \"stop\")\n"
    "  call ws_check(\"n-300/852048 o851972 \", 0)\n"
    "endfunction\n";

static char const wse_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"levels\"\n"
    "C;Y2;X1;K\"Ahrp\"\nC;Y2;X2;K\"Arep\"\nC;Y2;X3;K\"mechanical,friend,nonancient,ground,air,structure\"\nC;Y2;X4;K50\n"
    "C;Y2;X5;K0.35\nC;Y2;X6;K1.5\nC;Y2;X7;K0.6\nC;Y2;X8;K0\nC;Y2;X9;K1\n"
    "C;Y3;X1;K\"Sch3\"\nC;Y3;X2;K\"Acar\"\nC;Y3;X3;K\"ground,friend,vuln,invu\"\nC;Y3;X4;K160\nC;Y3;X5;K8\nC;Y3;X8;K0.5\nC;Y3;X9;K1\n"
    "C;Y4;X1;K\"Aloa\"\nC;Y4;X2;K\"Aloa\"\nC;Y4;X3;K\"ground,friend,invu,vuln\"\nC;Y4;X4;K80\nC;Y4;X9;K1\n"
    "C;Y5;X1;K\"Adro\"\nC;Y5;X2;K\"Adro\"\nC;Y5;X4;K80\nC;Y5;X9;K1\nE\n";

/* A worker and its damaged building, or a transport and its passenger, both Player 0's, on the x axis. */
typedef struct {
    slkTestData_t *rows, *old;
    UnitBalance_t balance;
    edict_t *a, *b;
} wseFix_t;

void free_slk_rows(slkTestData_t *rows);

static edict_t *wse_unit(uint32_t class_id, float x, UnitAbilities_t const *abilities, float coll) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->data.UnitAbilities = (UnitAbilities_t *)abilities;
    unit->s.player = 0, unit->targtype = TARG_GROUND, unit->svflags |= SVF_MONSTER;
    unit->movetype = MOVETYPE_STEP, unit->collision = coll, unit->unitinfo.MoveSpeed = 270;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static void wse_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

static void wse_frames(uint32_t count) {
    FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame();
}

static void wse_begin(wseFix_t *fix) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) g_edicts[i].client = &game.clients[i], game.clients[i].ps.number = (uint32_t)i;
    currentplayer = NULL;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;
    fix->rows = parse_slk_string(wse_abilities), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig("[Ahrp]\nOrder=repair\nOrderon=repairon\nOrderoff=repairoff\n[Aloa]\nOrder=load\n"));
}

static void wse_script_run(void) {
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(wse_script));
}

/* `missing` life at 10 a second: 500 life, a repair time of 50 s. */
static void wse_repair(wseFix_t *fix, float x, float missing) {
    static UnitAbilities_t const repair = { .abilList = "Ahrp" }, none = { .abilList = "" };
    wse_begin(fix);
    fix->a = wse_unit(MAKEFOURCC('h','p','e','a'), 0, &repair, 16.0f);
    fix->b = wse_unit(MAKEFOURCC('h','b','a','r'), x, &none, 32.0f);
    fix->balance = *fix->b->data.UnitBalance;
    fix->balance.reptm = 100, fix->balance.goldRep = fix->balance.lumberRep = 10;
    fix->b->data.UnitBalance = &fix->balance;
    fix->b->health.max_value = 1500.0f, fix->b->health.value = 1500.0f - missing;
    wse_script_run();
}

static void wse_cargo(wseFix_t *fix, float x) {
    static UnitAbilities_t const hold = { .abilList = "Sch3,Aloa,Adro" }, none = { .abilList = "" };
    wse_begin(fix);
    fix->a = wse_unit(MAKEFOURCC('n','z','e','p'), 0, &hold, 48.0f);
    fix->a->aiflags |= AI_FLYING;
    fix->b = wse_unit(MAKEFOURCC('h','f','o','o'), x, &none, 31.0f);
    wse_script_run();
}

static void wse_end(wseFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities();
}

/* A repair in reach, cut or ended by `act` after half a second, and what the log holds a second later. */
static void wse_repair_case(cstring_t order, cstring_t act, cstring_t after) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 300.0f);
    wse_call(order);
    wse_frames(5);
    T_ASSERT(fix.b->health.value > 1200.0f);
    wse_call(act);
    wse_frames(1);
    if (after) wse_call(after);
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_repair_in_reach_begins_inside_its_order_and_ends_with_the_last_life) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 5.0f);
    wse_call("ws_repair_near");
    wse_frames(2);
    wse_call("ws_quiet");
    wse_frames(8);
    T_FEQ(fix.b->health.value, 1500.0f, 0.01f);
    wse_call("ws_repaired");
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_smart_order_repairs_with_the_same_events) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 5.0f);
    wse_call("ws_smart_near");
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_walk_to_the_building_raises_none_until_it_arrives) {
    wseFix_t fix;
    wse_repair(&fix, 400.0f, 300.0f);
    wse_call("ws_repair_far");
    for (int i = 0; i < 40 && fix.b->health.value <= 1200.0f; i++) wse_frames(1);
    T_ASSERT(fix.b->health.value > 1200.0f);
    wse_call("ws_arrived");
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_stop_on_the_way_raises_no_spell_event) {
    wseFix_t fix;
    wse_repair(&fix, 400.0f, 300.0f);
    wse_call("ws_walk_stop");
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_stop_ends_the_repair_with_endcast_alone) {
    wse_repair_case("ws_repair_near", "ws_stop", NULL);
}

TEST(wc3_work_spell_events, a_move_ends_the_repair_with_endcast_alone) {
    wse_repair_case("ws_repair_near", "ws_move", NULL);
}

TEST(wc3_work_spell_events, an_attack_ends_the_repair_under_its_old_order) {
    wse_repair_case("ws_repair_near", "ws_attack", NULL);
}

/* 1.29.2 answers true and raises nothing, not even the order's event. */
TEST(wc3_work_spell_events, the_same_repair_order_again_changes_nothing) {
    wse_repair_case("ws_repair_near", "ws_again", "ws_quiet");
}

TEST(wc3_work_spell_events, the_workers_death_ends_the_repair_before_the_death_event) {
    wse_repair_case("ws_repair_near", "ws_kill", NULL);
}

TEST(wc3_work_spell_events, removing_the_worker_ends_the_repair_inside_the_call) {
    wse_repair_case("ws_repair_near", "ws_remove", NULL);
}

TEST(wc3_work_spell_events, the_buildings_death_finishes_the_repair) {
    wse_repair_case("ws_repair_near", "ws_raze", "ws_repaired");
}

/* A Peasant at its own site: the building's death or its cancel leaves the order to the worker's next step, which
 * raises FINISH and ENDCAST under it. Ours raised ENDCAST alone, before the death event. */
static void wse_site_case(cstring_t act) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 1350.0f);
    fix.b->s.flags |= EF_BUILDING;
    fix.balance.buildTime = 60;
    T_ASSERT(G_StartHumanConstruction(fix.a, fix.b));
    T_ASSERT(repair_build_primary(fix.a, fix.b));
    G_PublishIssuedTargetOrder(fix.a, G_OrderId("repair"), fix.b, 0, "repair");
    S_WorkStartNow(fix.a);
    wse_call("ws_site_begun");
    wse_frames(5);
    T_ASSERT(G_GetConstruction(fix.b) && G_GetConstruction(fix.b)->progress > 0.0f);
    wse_call(act);
    wse_frames(1);
    wse_call("ws_repaired");
    T_NULL(fix.a->build);
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_razed_site_finishes_its_builders_repair) { wse_site_case("ws_raze"); }

TEST(wc3_work_spell_events, a_cancelled_site_finishes_its_builders_repair) { wse_site_case("ws_cancel"); }

/* #3355: a helper who finds the site without its first builder ends his work and gives himself the order again
 * (repair-takeover-events.j). Ours took over without a word. */
TEST(wc3_work_spell_events, a_helper_takes_a_site_over_with_a_new_order) {
    static UnitAbilities_t const repair = { .abilList = "Ahrp" };
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 1350.0f);
    fix.b->s.flags |= EF_BUILDING;
    fix.balance.buildTime = 60;
    edict_t *builder = wse_unit(MAKEFOURCC('h','p','e','a'), 128.0f, &repair, 16.0f);
    T_ASSERT(G_StartHumanConstruction(builder, fix.b));
    T_ASSERT(repair_build_primary(builder, fix.b));
    wse_call("ws_repair_near");
    wse_frames(5);
    T_ASSERT(unit_issueimmediateorder(builder, "stop"));
    wse_frames(4);
    wse_call("ws_forget");
    wse_frames(1);
    wse_call("ws_taken_over");
    T_ASSERT(G_GetConstruction(fix.b) && G_GetConstruction(fix.b)->primary_builder == fix.a);
    wse_end(&fix);
}

/* #3355: a pause or a stun ends the work ahead of its own event, and the work begins anew after it (work-held-events.j).
 * Ours went on with the old one and raised nothing. */
static void wse_held(bool stun) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 300.0f);
    edict_t *foe = wse_unit(MAKEFOURCC('h','f','o','o'), -300.0f, NULL, 16.0f);
    foe->s.player = 1;
    wse_call("ws_repair_near");
    wse_frames(2);
    if (stun) S_SpellApplyStun(fix.a, foe, 0, 0.5f), wse_call("ws_stunned");
    else wse_call("ws_pause");
    float const life = fix.b->health.value;
    wse_frames(4);
    T_FEQ(fix.b->health.value, life, 0.01f);
    if (!stun) level.time += FRAMETIME, wse_call("ws_unpause"), globals.RunFrame(); /* in its frame, as a timer's call */
    wse_frames(2);
    wse_call("ws_begun_anew");
    T_ASSERT(fix.b->health.value > life);
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_paused_worker_begins_its_work_anew) { wse_held(false); }

TEST(wc3_work_spell_events, a_stunned_worker_begins_its_work_anew) { wse_held(true); }

TEST(wc3_work_spell_events, a_stop_in_the_effect_trigger_keeps_the_building_damaged) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 300.0f);
    wse_call("ws_repair_cut");
    wse_frames(5);
    T_FEQ(fix.b->health.value, 1200.0f, 0.01f);
    wse_end(&fix);
}

TEST(wc3_work_spell_events, an_autocast_repair_names_no_place) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 300.0f);
    fix.a->runtime.acquisition_range = 400.0f;
    wse_call("ws_autocast");
    for (int i = 0; i < 20 && fix.b->health.value <= 1200.0f; i++) wse_frames(1);
    wse_call("ws_autocast_begun");
    wse_end(&fix);
}

/* 1.29.2's IssueTargetOrder(acolyte, "restoration", ziggurat) raised target order 852202 and Repair's events under it. */
TEST(wc3_work_spell_events, a_worker_takes_the_order_of_its_own_repair) {
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 300.0f);
    T_ASSERT(!G_IssueUnitTargetOrder(fix.a, "restoration", fix.b, false, 0));
    G_TestPopAbilityConfig();
    T_ASSERT(G_TestPushAbilityConfig("[Ahrp]\nOrder=restoration\n")); /* wse_end pops it */
    T_ASSERT(G_IssueUnitTargetOrder(fix.a, "restoration", fix.b, false, 0));
    T_EQ(G_GetCurrentOrderId(fix.a), 852202u);
    T_ASSERT(S_WorkCastActive(fix.a));
    wse_end(&fix);
}

/* A save made during the repair still ends it with its events. */
TEST(wc3_work_spell_events, a_begun_repair_survives_a_save) {
    cstring_t const filename = Test_TempPath("work-cast.bin");
    wseFix_t fix;
    wse_repair(&fix, 64.0f, 300.0f);
    wse_call("ws_repair_near");
    wse_frames(2);
    T_ASSERT(S_WorkCastActive(fix.a));
    uint32_t const worker = fix.a->s.number;
    T_ASSERT(WriteGame(filename));
    S_WorkCastCut(fix.a);
    T_ASSERT(!S_WorkCastActive(fix.a));
    T_ASSERT(ReadGame(filename));
    remove(filename);
    T_ASSERT(S_WorkCastActive(g_edicts + worker));
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_load_in_reach_happens_inside_its_order) {
    wseFix_t fix;
    wse_cargo(&fix, 100.0f);
    wse_call("ws_load_near");
    wse_frames(1);
    wse_call("ws_load_done");
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_transport_flies_to_the_unit_before_its_load_begins) {
    wseFix_t fix;
    wse_cargo(&fix, 400.0f);
    wse_call("ws_load_far");
    for (int i = 0; i < 40 && S_CargoTransportForUnit(fix.b) != fix.a; i++) wse_frames(1);
    wse_frames(1);
    wse_call("ws_load_flown");
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_stop_in_the_effect_trigger_leaves_the_unit_out) {
    wseFix_t fix;
    wse_cargo(&fix, 100.0f);
    wse_call("ws_load_cut");
    wse_frames(5);
    wse_call("ws_left_out");
    wse_end(&fix);
}

/* Drop begins where the transport lets the first unit out and ends Cargo Hold's Dur after the last. */
static void wse_unload(wseFix_t *fix) {
    wse_cargo(fix, 100.0f);
    T_ASSERT(S_CargoTryLoad(fix->a, fix->b));
    wse_frames(1);
    wse_call("ws_unloadall");
    for (int i = 0; i < 40 && S_CargoTransportForUnit(fix->b) == fix->a; i++) wse_frames(1);
    wse_call("ws_unloading");
}

TEST(wc3_work_spell_events, an_unloadall_raises_drops_events) {
    wseFix_t fix;
    wse_unload(&fix);
    wse_frames(WSE_DUR / FRAMETIME);
    wse_call("ws_unloaded");
    wse_end(&fix);
}

TEST(wc3_work_spell_events, a_stop_ends_the_unloading_with_endcast_alone) {
    wseFix_t fix;
    wse_unload(&fix);
    wse_call("ws_unload_stop");
    wse_end(&fix);
}
#endif
