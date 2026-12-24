/*
 * A computer's new unit hit on its walk home (#1006). 1.29.2 (homing kit probes `fight` and `fight2`, Plunder Isle):
 * at the first hit a Footman walking home issued a point attack where its attacker stood. When the attacker died or
 * was removed it issued 851974, a point attack at the attacker's last place and AImove home in the same instant. With
 * its guard position removed it answered as any idle unit does, with no order. The engine let it walk on.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "guard_terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
void unit_stand(edict_t *self);

#define CWH_BOT 2 // player slot; the computer, Player(2) in JASS
#define CWH_FIGHT 80 // frames; 8 s, long enough for the Footman to kill an attacker of 20 life

static UnitAbilities_t const cwh_mine_abilities = { .abilList = "Agld" };
static UnitWeapons_t const cwh_weapons = { .attacksEnabled = 1 };

/* Player CWH_BOT is a computer running its AI with a Town Hall at (0, 0) and a Gold Mine at (512, 576), so its home is
 * (256, 288). Its Footman U is made 1780 from it at 1.0 s; an enemy Footman E of player 0 is made beside its walk.
 * The log holds U's order ids, a point order's point after "@". */
static void cwh_begin(void) {
    edict_t *hall, *mine;
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances)); /* E's player 0 is the computer's enemy */
    ((mapInfo_t *)level.mapinfo)->players[CWH_BOT].playerType = kPlayerTypeComputer;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    game.clients[CWH_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    game.clients[CWH_BOT].ps.number = CWH_BOT;
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = CWH_BOT; hall->svflags |= SVF_MONSTER; hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &cwh_mine_abilities; mine->resources = 10000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  unit made = null\n"
        "  unit foe = null\n"
        "  string at = \"\"\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set log = log + I2S(GetIssuedOrderId()) + \" \"\n"
        "endfunction\n"
        "function RecordPoint takes nothing returns nothing\n"
        "  set log = log + I2S(GetIssuedOrderId()) + \"@\" + I2S(R2I(GetOrderPointX())) + \",\" + I2S(R2I(GetOrderPointY())) + \" \"\n"
        "endfunction\n"
        "function Make takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hfoo', -1500., 500., 0.)\n"
        "endfunction\n"
        "function Foe takes nothing returns nothing\n"
        "  set foe = CreateUnit(Player(0), 'hfoo', -1040., 496., 0.)\n"
        "  call SetWidgetLife(foe, 20.)\n"
        "endfunction\n"
        "function Unguard takes nothing returns nothing\n"
        "  call RemoveGuardPosition(made)\n"
        "endfunction\n"
        "function Remove takes nothing returns nothing\n"
        "  call RemoveUnit(foe)\n"
        "endfunction\n"
        "function Clear takes nothing returns nothing\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Expect takes string want returns nothing\n"
        "  call BJassAssert(log == want, \"[\" + log + \"] wanted [\" + want + \"]\")\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Answered takes nothing returns nothing\n"
        "  call Expect(\"851983@\" + I2S(R2I(GetUnitX(foe))) + \",\" + I2S(R2I(GetUnitY(foe))) + \" \")\n"
        "endfunction\n"
        "function Home takes nothing returns nothing\n"
        "  call Expect(\"851974 851983@\" + I2S(R2I(GetUnitX(foe))) + \",\" + I2S(R2I(GetUnitY(foe))) + \" 851988@256,288 \")\n"
        "endfunction\n"
        "function Mark takes nothing returns nothing\n"
        "  set at = I2S(R2I(GetUnitX(foe))) + \",\" + I2S(R2I(GetUnitY(foe)))\n"
        "endfunction\n"
        "function HomeFromMark takes nothing returns nothing\n"
        "  call Expect(\"851974 851983@\" + at + \" 851988@256,288 \")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local trigger p = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "  call TriggerRegisterPlayerUnitEvent(p, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerAddAction(p, function RecordPoint)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    T_ASSERT(G_BotStart(&game.clients[CWH_BOT].ps, "test_idle.ai", BOT_MELEE));
    level.started = level.scriptsStarted = true;
}

static void cwh_end(void) {
    G_BotStop(CWH_BOT);
    game.clients[CWH_BOT].jass.controller = 0;
    reset_entities();
}

/* Runs a function of the test script, then the triggers it raised. */
static void cwh_call(cstring_t name) {
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "computer unit walk hit: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void cwh_frame(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* The Footman of `player`: U of the computer, E of player 0. */
static edict_t *cwh_unit(uint32_t player) {
    FILTER_EDICTS(ent, ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == player) return ent;
    return NULL;
}

/* The fixture has no UnitWeapons.slk: the Footman's melee attack and speed as 1.29.2's data gives them (dmgpt1 0.5,
 * cool1 1.35, spd 270). */
static void cwh_arm(edict_t *unit) {
    unit->data.UnitWeapons = &cwh_weapons;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->targtype = TARG_GROUND;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11, .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
}

/* U made at 1.0 s on its walk home, its creation orders forgotten, then E made on the walk at 2.4 s attacking it.
 * Runs on until U is first hit, at most CWH_FIGHT frames; true when it was. */
static bool cwh_hit(bool unguard) {
    edict_t *made;
    cwh_call("Make");
    cwh_arm(cwh_unit(CWH_BOT));
    if (unguard) cwh_call("Unguard");
    cwh_call("Clear");
    while (level.time < 2400) cwh_frame();
    cwh_call("Foe");
    /* 1.29.2's attacker stood 106 ahead of the walking Footman when made (a stopped one: 106 east of it) */
    edict_t *foe = cwh_unit(0), *walker = cwh_unit(CWH_BOT);
    vec2_t ahead = walker->goalentity ? Vector2_sub(&walker->goalentity->s.origin2, &walker->s.origin2) : MAKE(vec2_t, 1, 0);
    Vector2_normalize(&ahead);
    foe->s.origin2 = Vector2_mad(&walker->s.origin2, 106.0f, &ahead);
    foe->s.origin.x = foe->s.origin2.x, foe->s.origin.y = foe->s.origin2.y;
    gi.LinkEntity(foe);
    cwh_arm(foe);
    T_ASSERT(G_IssueUnitTargetOrder(foe, "attack", walker, false, 0));
    if (!(made = cwh_unit(CWH_BOT))) return false;
    FOR_LOOP(i, CWH_FIGHT) {
        if (made->health.value < made->health.max_value) return true;
        cwh_frame();
    }
    return false;
}

/* The answer is a point attack at the place the attacker stood in when its hit landed. */
TEST(wc3_computer_unit_walk_hit, the_first_hit_is_answered_with_an_attack_where_the_attacker_stands) {
    cwh_begin();
    T_ASSERT(cwh_hit(false));
    cwh_call("Answered");
    cwh_end();
}

/* Once the attacker is dead: 851974, a point attack at its last place and AImove home, together. */
TEST(wc3_computer_unit_walk_hit, the_attackers_death_sends_it_home) {
    vec2_t point;
    cwh_begin();
    T_ASSERT(cwh_hit(false));
    edict_t *made = cwh_unit(CWH_BOT), *foe = cwh_unit(0);
    cwh_call("Clear");
    FOR_LOOP(i, CWH_FIGHT) {
        if (M_IsDead(foe)) break;
        cwh_frame();
    }
    T_ASSERT(M_IsDead(foe));
    cwh_frame(); /* the AI's pass comes before the units' thinkers in a frame: a frame after the death */
    cwh_call("Home");
    T_EQ(G_GetIssuedOrderId(made), G_OrderId("AImove"));
    T_ASSERT(G_GetIssuedOrderPoint(made, &point));
    T_FEQ(point.x, 256.0f, 0.5f);
    T_FEQ(point.y, 288.0f, 0.5f);
    cwh_end();
}

/* A removed attacker sends it home the same way. */
TEST(wc3_computer_unit_walk_hit, the_attackers_removal_sends_it_home) {
    cwh_begin();
    T_ASSERT(cwh_hit(false));
    edict_t *made = cwh_unit(CWH_BOT);
    cwh_call("Remove");
    cwh_frame();
    T_EQ(G_GetIssuedOrderId(made), G_OrderId("AImove"));
    T_EQ(made->orders->queue.count, 0);
    cwh_end();
}

/* An attacker whose edict was freed and taken by another unit is gone: the new one is never attacked. */
TEST(wc3_computer_unit_walk_hit, a_reused_attacker_slot_is_never_attacked) {
    cwh_begin();
    T_ASSERT(cwh_hit(false));
    edict_t *foe = cwh_unit(0);
    cwh_call("Mark");
    cwh_call("Clear");
    foe->spawn_time++; /* the slot now holds another incarnation, elsewhere */
    foe->s.origin2 = MAKE(vec2_t, 0, -1500);
    foe->s.origin.x = 0, foe->s.origin.y = -1500;
    gi.LinkEntity(foe);
    cwh_frame();
    cwh_call("HomeFromMark");
    cwh_end();
}

/* With its guard position removed it answers as any idle unit does: no order of its own. */
TEST(wc3_computer_unit_walk_hit, a_unit_without_a_guard_position_issues_no_answer) {
    cwh_begin();
    T_ASSERT(cwh_hit(true));
    edict_t *made = cwh_unit(CWH_BOT);
    T_ASSERT(G_GetIssuedOrderId(made) != G_OrderId("attack"));
    cwh_end();
}
#endif
