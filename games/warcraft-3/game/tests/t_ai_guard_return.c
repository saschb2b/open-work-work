/* The melee AI calls CreateCaptains after startup. Its units still walk to the hall and mine (#1006, #1008). */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "guard_terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void unit_stand(edict_t *self);

#define AGR_BOT 2 // Player slot running the probe AI
#define AGR_PALADIN MAKEFOURCC('H','p','a','l')

static UnitAbilities_t const agr_gold = { .abilList = "Agld" };
static UnitWeapons_t const agr_cast = { .castPoint = 0.5f, .castBackSwing = 1.8f };
static char const agr_light[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\n"
    "C;X6;K\"Rng1\"\nC;X7;K\"DataA1\"\nC;X8;K\"levels\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K65\nC;X5;K5\nC;X6;K800\nC;X7;K210\nC;X8;K3\nE\n";

/* Plunder Isle relative to Player 2's start. Run the script's first turn before the map makes its unit. */
static void agr_begin(cstring_t script) {
    edict_t *hall, *mine;
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[AGR_BOT].playerType = kPlayerTypeComputer;
    game.clients[AGR_BOT].jass.controller = 1;
    game.clients[AGR_BOT].ps.number = AGR_BOT;
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = AGR_BOT;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &agr_gold;
    mine->resources = 10000;
    T_ASSERT(run_test_jass(
        "globals\nstring log = \"\"\nendglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set log = log + I2S(GetIssuedOrderId()) + \" \"\n"
        "endfunction\n"
        "function Clear takes nothing returns nothing\n  set log = \"\"\nendfunction\n"
        "function CheckAttack takes nothing returns nothing\n"
        "  call BJassAssert(log == \"851983 851974 851986 \", log)\nendfunction\n"
        "function CheckBlocked takes nothing returns nothing\n"
        "  call BJassAssert(log == \"851983 851974 851986 851974 851986 \", log)\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\nendfunction\n"));
    T_ASSERT(G_BotStart(&game.clients[AGR_BOT].ps, script, BOT_MELEE));
    level.started = level.scriptsStarted = true;
    G_BotRunFrame();
}

static void agr_end(void) {
    G_BotStop(AGR_BOT);
    game.clients[AGR_BOT].jass.controller = 0;
    reset_entities();
}

static void agr_walking(edict_t *unit) {
    edict_t const *target = G_GetIssuedOrderTarget(unit);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_ASSERT(target);
    if (target) {
        T_FEQ(target->s.origin2.x, 256, 0.1f);
        T_FEQ(target->s.origin2.y, 288, 0.1f);
    }
}

TEST(wc3_ai_guard_return, melee_captains_keep_the_town_destination) {
    agr_begin("test_create_captains.ai");
    agr_walking(unit_create(AGR_BOT, AGR_PALADIN, &MAKE(vec2_t, -1500, 500), 270));
    agr_end();
}

static void agr_until(uint32_t ms) {
    while (level.time < 1000 + ms) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

TEST(wc3_ai_guard_return, paladin_walks_back_after_an_early_move) {
    agr_begin("test_idle.ai");
    edict_t *pal = unit_create(AGR_BOT, AGR_PALADIN, &MAKE(vec2_t, -1500, 500), 270);
    T_ASSERT(G_UnitIsHero(pal));
    agr_until(500);
    T_ASSERT(unit_issueorder(pal, "move", &MAKE(vec2_t, -998, 426)));
    agr_until(2600);
    agr_walking(pal);
    agr_end();
}

TEST(wc3_ai_guard_return, footman_walks_back_after_the_second_move_while_still_far_away) {
    agr_begin("test_idle.ai");
    edict_t *foot = unit_create(AGR_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -1500, 500), 270);
    agr_until(500);
    T_ASSERT(unit_issueorder(foot, "move", &MAKE(vec2_t, -1195, 473)));
    agr_until(4000);
    T_EQ(G_GetCurrentOrderId(foot), 0u);
    T_ASSERT(unit_issueorder(foot, "move", &MAKE(vec2_t, -998, 426)));
    agr_until(5500);
    agr_walking(foot);
    agr_end();
}

TEST(wc3_ai_guard_return, patrol_returns_at_the_first_turn) {
    agr_begin("test_idle.ai");
    edict_t *foot = unit_create(AGR_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -1500, 500), 270);
    agr_until(1500);
    T_ASSERT(unit_issueorder(foot, "patrol", &MAKE(vec2_t, -998, 426)));
    agr_until(2800);
    agr_walking(foot);
    agr_end();
}

TEST(wc3_ai_guard_return, late_move_on_open_ground_stays_there) {
    agr_begin("test_idle.ai");
    edict_t *foot = unit_create(AGR_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -1500, 500), 270);
    agr_until(1500);
    T_ASSERT(unit_issueorder(foot, "move", &MAKE(vec2_t, -1300, 200)));
    agr_until(3500);
    T_EQ(G_GetCurrentOrderId(foot), 0u);
    T_FEQ(foot->s.origin2.x, -1300, 25);
    agr_end();
}

/* Attack-move publishes one guard and move pair for the attack and another for a blocked destination. */
static void agr_attack(bool blocked) {
    agr_begin("test_idle.ai");
    edict_t *foot = unit_create(AGR_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -1500, 500), 270);
    vec2_t point = blocked ? MAKE(vec2_t, -998, 426) : MAKE(vec2_t, -1300, 200);
    agr_until(500);
    jass_callbyname(level.vm, "Clear", true);
    jass_runevents(level.vm); /* Clear runs before the order: the order's trigger runs on the event pass (#1315) */
    T_ASSERT(unit_issueorder(foot, "attack", &point));
    agr_until(2700);
    agr_walking(foot);
    jass_callbyname(level.vm, blocked ? "CheckBlocked" : "CheckAttack", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    agr_end();
}

TEST(wc3_ai_guard_return, open_attack_returns_once) { agr_attack(false); }
TEST(wc3_ai_guard_return, blocked_attack_returns_twice) { agr_attack(true); }

/* A stopped Paladin healed on its own beat, then went home. The same heal ordered by script ended in place. */
static void agr_heal(bool script) {
    agr_begin("test_idle.ai");
    slkTestData_t *rows = parse_slk_string(agr_light), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *pal = unit_create(AGR_BOT, AGR_PALADIN, &MAKE(vec2_t, -900, 0), 270);
    edict_t *mate = unit_create(AGR_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -900, 250), 270);
    mate->health.max_value = 2000;
    mate->targtype = pal->targtype = TARG_GROUND;
    pal->runtime.acquisition_range = 600;
    pal->data.UnitWeapons = &agr_cast;
    mate->health.value = 800;
    pal->mana.value = pal->mana.max_value = 500;
    unit_learnability(pal, MAKEFOURCC('A','H','h','b'));
    G_PauseUnit(mate, true);
    agr_until(500);
    if (script) T_ASSERT(unit_issuetargetorder(pal, "holybolt", mate));
    else T_ASSERT(unit_issueimmediateorder(pal, "stop"));
    agr_until(6000);
    T_FEQ(mate->health.value, 1010, 10);
    if (script) T_EQ(G_GetCurrentOrderId(pal), 0u);
    else agr_walking(pal);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    agr_end();
}

TEST(wc3_ai_guard_return, idle_light_returns) { agr_heal(false); }
TEST(wc3_ai_guard_return, script_light_stays) { agr_heal(true); }
#endif
