/*
 * t_computer_unit_walk.c -- a computer player's new unit issues "stop" and order 851974, and with its AI running walks
 * to the middle of its Town Hall and that town's Gold Mine (#1008). Measured in 1.29.2 on Plunder Isle with Player 2 a
 * Human computer (p8 walk-noai, walk-ai, take, guard, train and startb probes, in the AI workers' notes): a Footman
 * made by CreateUnit issued stop and then 851974 inside CreateUnit with or without an AI script; with the melee AI
 * running it went on to a target-order event "move" whose target was no unit but a widget at the hall's and mine's
 * midpoint, S + (256, 288) from the hall at S and the mine at S + (512, 576), and walked there. A Footman trained at a
 * Barracks did the same when its training ended, and a Barracks, Altar or Farm issued stop and 851974 as it was made
 * or finished. Peasants and Militia were sent harvesting instead, a Mortar Team, Catapult, Meat Wagon and Glaive
 * Thrower nowhere; RemoveGuardPosition right after CreateUnit issued "stop" and the unit stayed. The engine issued
 * nothing and the unit stood where it was made.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void unit_stand(edict_t *self);
void ai_train_build(edict_t *ent);

#define CW_BOT 2 // player slot; the computer, Player(2) in JASS
#define CW_FRAMES 40 // frames; 4 s, long enough for a 270-speed Footman to cover most of the 1064 to its home
#define CW_WALKED 300.0f // world units; the least a walking Footman closes on its home in CW_FRAMES
#define CW_STAYED 1.0f // world units; how far a unit that was not sent anywhere may drift
#define CW_HOME_X 256.0f // world units; the middle of the hall at (0, 0) and the mine at (512, 576), as measured
#define CW_HOME_Y 288.0f // world units; see CW_HOME_X

static UnitAbilities_t const cuw_mine_abilities = { .abilList = "Agld" };

/* Player CW_BOT is a computer slot with a Town Hall at (0, 0) and a Gold Mine at (512, 576), with or without its AI
 * script running, and a JASS log of its units' orders: the id, then for a target order whether the target was a unit
 * and where it stood. */
static void cuw_begin(bool ai) {
    edict_t *hall, *mine;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[CW_BOT].playerType = kPlayerTypeComputer;
    game.clients[CW_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    game.clients[CW_BOT].ps.number = CW_BOT;
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = CW_BOT; hall->svflags |= SVF_MONSTER; hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &cuw_mine_abilities; mine->resources = 10000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  unit made = null\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  local widget w = GetOrderTarget()\n"
        "  set log = log + I2S(GetIssuedOrderId())\n"
        "  if w != null then\n"
        "    set log = log + \":\" + I2S(R2I(GetWidgetX(w))) + \",\" + I2S(R2I(GetWidgetY(w)))\n"
        "    if GetOrderTargetUnit() != null then\n"
        "      set log = log + \":unit\"\n"
        "    endif\n"
        "  endif\n"
        "  set log = log + \" \"\n"
        "endfunction\n"
        "function Footman takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hfoo', -768., 0., 0.)\n"
        "endfunction\n"
        "function Peasant takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hpea', -768., -256., 0.)\n"
        "endfunction\n"
        "function Stay takes nothing returns nothing\n"
        "  call RemoveGuardPosition(made)\n"
        "endfunction\n"
        "function Expect takes string want returns nothing\n"
        "  call BJassAssert(log == want, \"[\" + log + \"] wanted [\" + want + \"]\")\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Guarded takes nothing returns nothing\n"
        "  call Expect(\"851972 851974 \")\n"
        "endfunction\n"
        "function Harvesting takes nothing returns nothing\n"
        "  call Expect(\"851974 852018:512,576:unit 851972 851974 852018:512,576:unit \")\n"
        "endfunction\n"
        "function Walking takes nothing returns nothing\n"
        "  call Expect(\"851972 851974 851986:256,288 \")\n"
        "endfunction\n"
        "function Stopped takes nothing returns nothing\n"
        "  call Expect(\"851972 851974 851986:256,288 851972 \")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    if (ai) {
        botCaptain_t const *home = &level.bots[CW_BOT].captains[BOT_CAPTAIN_DEFENSE];
        T_ASSERT(G_BotStart(&game.clients[CW_BOT].ps, "test_idle.ai", BOT_MELEE));
        T_ASSERT(home->home_valid);
        T_FEQ(home->home.x, CW_HOME_X, 0.01f);
        T_FEQ(home->home.y, CW_HOME_Y, 0.01f);
    }
    level.started = level.scriptsStarted = true;
}

static void cuw_end(void) {
    G_BotStop(CW_BOT);
    game.clients[CW_BOT].jass.controller = 0;
    reset_entities();
}

/* Runs a function of the test script, then the triggers it raised. */
static void cuw_call(cstring_t name) {
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
}

/* The log must hold what the script's Guarded, Walking or Stopped expects; the log starts over. */
static void cuw_expect(cstring_t check) {
    cuw_call(check);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "computer unit walk: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static edict_t *cuw_made(uint32_t class_id) {
    edict_t *found = NULL;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id && g_edicts[i].s.player == CW_BOT) found = g_edicts + i;
    return found;
}

static float cuw_to_home(edict_t const *unit) {
    return Vector2_distance(&unit->s.origin2, &MAKE(vec2_t, CW_HOME_X, CW_HOME_Y));
}

static void cuw_run(void) {
    FOR_LOOP(i, CW_FRAMES) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

TEST(wc3_computer_unit_walk, a_computer_unit_issues_stop_and_851974_without_an_ai) {
    edict_t *unit;
    float before;
    cuw_begin(false);
    cuw_call("Footman");
    cuw_expect("Guarded");
    unit = cuw_made(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(unit);
    if (!unit) { cuw_end(); return; }
    T_EQ(G_GetIssuedOrderId(unit), 851974u);
    before = cuw_to_home(unit);
    cuw_run();
    T_FEQ(cuw_to_home(unit), before, CW_STAYED);
    cuw_end();
}

TEST(wc3_computer_unit_walk, with_its_ai_a_new_unit_walks_to_the_middle_of_hall_and_mine) {
    edict_t *unit;
    float before;
    cuw_begin(true);
    cuw_call("Footman");
    cuw_expect("Walking");
    unit = cuw_made(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(unit);
    if (!unit) { cuw_end(); return; }
    before = cuw_to_home(unit);
    cuw_run();
    T_ASSERT(cuw_to_home(unit) < before - CW_WALKED);
    cuw_end();
}

/* Peasants and Militia were sent to harvest, artillery nowhere; the engine's own harvest pass has the workers. */
TEST(wc3_computer_unit_walk, a_worker_and_artillery_are_not_sent_home) {
    static char const weapons[] =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapTp1\"\nC;Y1;X3;K\"weapsOn\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"artillery\"\nC;Y2;X3;K1\nE\n";
    slkTestData_t *rows = parse_slk_string(weapons), *old = G_SetSLKRows("UnitWeapons", rows);
    edict_t *unit;
    float before;
    cuw_begin(true);
    /* 1.29.2 at this spot, with and without a script: 851974, harvest, stop, 851974, harvest (#1191). */
    cuw_call("Peasant");
    cuw_expect("Harvesting");
    cuw_call("Footman");
    cuw_expect("Guarded");
    unit = cuw_made(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(unit);
    if (unit) {
        before = cuw_to_home(unit);
        cuw_run();
        T_FEQ(cuw_to_home(unit), before, CW_STAYED);
    }
    cuw_end();
    G_SetSLKRows("UnitWeapons", old);
    free_slk_rows(rows);
}

TEST(wc3_computer_unit_walk, remove_guard_position_stops_the_walk) {
    edict_t *unit;
    float before;
    cuw_begin(true);
    cuw_call("Footman");
    cuw_call("Stay");
    cuw_expect("Stopped");
    unit = cuw_made(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(unit);
    if (!unit) { cuw_end(); return; }
    before = cuw_to_home(unit);
    cuw_run();
    T_FEQ(cuw_to_home(unit), before, CW_STAYED);
    cuw_end();
}

/* The trained Footman of the train probe: stop, 851974 and the walk when its training ended. */
TEST(wc3_computer_unit_walk, a_trained_unit_walks_home_when_its_training_ends) {
    UnitBalance_t balance = { .buildTime = 1, .foodUsed = 0 };
    edict_t *barracks, *footman;
    cuw_begin(true);
    barracks = alloc_test_unit(MAKEFOURCC('h','b','a','r'), -768, -256);
    footman = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -768, -256);
    barracks->s.player = footman->s.player = CW_BOT;
    footman->svflags |= SVF_MONSTER; footman->stand = barracks->stand = unit_stand;
    barracks->build = footman;
    G_SetUnitFlag(footman, UNIT_FLAG_TRAINING, true);
    footman->data.UnitBalance = &balance;
    footman->health.max_value = 100.0f; footman->health.value = 0.0f;
    FOR_LOOP(i, 100) {
        if (!G_UnitHasFlag(footman, UNIT_FLAG_TRAINING)) break;
        level.time += FRAMETIME;
        ai_train_build(barracks);
    }
    T_ASSERT(!G_UnitHasFlag(footman, UNIT_FLAG_TRAINING));
    cuw_expect("Walking");
    cuw_end();
}

/* The Farm and the Altar of the train probe issued stop and 851974 as their construction ended, and went nowhere. */
TEST(wc3_computer_unit_walk, a_finished_building_issues_stop_and_851974) {
    edict_t *farm;
    cuw_begin(true);
    farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), -768, -256);
    farm->s.player = CW_BOT; farm->svflags |= SVF_MONSTER; farm->stand = unit_stand;
    farm->runtime.flags |= UNIT_BALANCE_BUILDING; farm->s.flags |= EF_BUILDING;
    G_AddConstruction(farm);
    G_CompleteConstruction(farm);
    cuw_expect("Guarded");
    cuw_end();
}
#endif
