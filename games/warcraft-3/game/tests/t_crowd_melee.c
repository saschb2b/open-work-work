#ifdef BZ_TESTS
/*
 * t_crowd_melee.c — a blob of Footmen meeting a blob of Footmen files out without swerving and packs behind its front
 * line without rocking back and forth; a chaser walled off from its target turns to an enemy it can reach, and one
 * that began its chase itself takes an enemy it meets on the way, while an Attack order keeps its target
 * (docs/games/warcraft-3/crowd-melee.md).
 *
 * The blob scene is tools/parity/probes/crowd-melee.j's on a flat map: 24 Footmen of Player 0 (6 deep, 4 wide, 72
 * apart) at (-900, 0) and 24 of Player 1 at (900, 0), enemies, each block attack-moved by GroupPointOrder to the
 * other's start; every unit's life is topped up every tick, so nobody dies and the rest pile up behind the front. A
 * reversal is a 0.1 s step more than 120 degrees off the unit's previous moving step (both at least CM_MOVING long).
 * In 1.29.2 on Lost Temple no Footman reversed more than 8 times in 25 s; Open Work Work's worst paced along its own
 * front line 85 times there and 40 times here.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);
void reset_entities(void);
void setup_test_world(void);

#define CM_CELLS 160 // pathmap cells per side; 5120 world units, room for both blocks and the fight
#define CM_TICKS 250 // ticks of 100 ms; 25 s, the probe's length
#define CM_COUNT 48 // Footmen, both blocks
#define CM_MOVING 3.0f // world units a tick; a shorter step stands (a Footman walks 27)
#define CM_REVERSE (-0.5f) // cosine; consecutive moving steps more than 120 degrees apart reverse
#define CM_RETAIL_WORST 8u // reversals; the most any of 1.29.2's 48 Footmen made in the probe's 25 s
#define CM_COLLISION 31.0f // world units; hfoo's UnitBalance collision
#define CM_SPEED 270.0f // world units a second; hfoo's spd
#define CM_ACQUIRE 500.0f // world units; hfoo's UnitWeapons acquire
#define CM_TURN 0.6f // radians a 0.03 s update; hfoo's turnRate
#define CM_PROPWIN 60.0f // degrees; hfoo's propWin
#define CM_MARCH 25 // ticks of 100 ms; the 2.5 s before the blocks meet, while the ordered units file out of theirs
#define CM_RETAIL_MARCH 1u // reversals; 1.29.2's Player 0 block, whose ordered half files out round its standing half, made 1 in the probe's first 2.5 s (Open Work Work's 10); here both blocks do, mirrored
#define CM_RETAIL_CLASH 35u // reversals; 1.29.2's 48 Footmen in crowd-melee-all.j, both blocks ordered whole (Open Work Work's 75)
#define CM_PASS_TICKS 6 // ticks of 100 ms; past one 500 ms acquisition interval after the nearer enemy appears
#define CM_RING_TICKS 60 // ticks of 100 ms; 6 s for the walled-off chaser to reach the ring, stall and turn

static uint8_t cm_cells[CM_CELLS * CM_CELLS];

/* 1.29.2's Footman rows (UnitBalance, UnitData, UnitWeapons): the fixture's hfoo carries no weapon, so a test that
 * left these to it would walk two blocks through each other. */
static void cm_footman(edict_t *ent) {
    ent->collision = CM_COLLISION, ent->unitinfo.MoveSpeed = CM_SPEED, ent->unitinfo.AcquireRange = CM_ACQUIRE;
    ent->runtime.acquisition_range = CM_ACQUIRE;
    ent->unitinfo.TurnSpeed = CM_TURN, ent->unitinfo.PropWindow = CM_PROPWIN * (float)M_PI / 180.0f;
    ent->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11,
        .numberOfDice = 1, .sidesPerDie = 2, .damagePoint = 0.5f, .backswingPoint = 0.5f, .cooldown = 1.35f,
        .range = 90.0f, .rangeBuffer = 250.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    ent->targtype = TARG_GROUND;
}

/* A flat open map, Players 0 and 1 enemies, the units made by setup's main, each given cm_footman's rows; returns
 * how many Footmen it made, in creation order. */
static uint32_t cm_world(cstring_t setup, edict_t **units, uint32_t max) {
    uint32_t n = 0;
    reset_entities();
    setup_test_world();
    memset(cm_cells, 0, sizeof(cm_cells));
    CM_SetupTestPathmap(CM_CELLS, CM_CELLS, cm_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-CM_CELLS * 16.0f, -CM_CELLS * 16.0f},
                                          .max = {CM_CELLS * 16.0f, CM_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(setup));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o') || n >= max) continue;
        cm_footman(ent);
        units[n++] = ent;
    }
    return n;
}

/* One tick of the real scheduler. */
static void cm_tick(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Plays the blob scene CM_TICKS ticks; rev[i] counts unit i's reversals, early[i] those of the first CM_MARCH ticks,
 * before the blocks meet. */
static void cm_blob_orders(uint32_t *rev, uint32_t *early, cstring_t orders) {
    edict_t *units[CM_COUNT];
    vec2_t last[CM_COUNT], step[CM_COUNT] = { { 0 } };
    uint32_t const n = cm_world(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i > 23\n"
        "    call CreateUnit(Player(0), 'hfoo', -900.0 + (i / 4 - 2.5) * 72.0, (i - i / 4 * 4 - 1.5) * 72.0, 0.0)\n"
        "    call CreateUnit(Player(1), 'hfoo', 900.0 - (i / 4 - 2.5) * 72.0, (i - i / 4 * 4 - 1.5) * 72.0, 180.0)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n", units, CM_COUNT);
    T_EQ(n, (uint32_t)CM_COUNT);
    FOR_LOOP(i, n) last[i] = units[i]->s.origin2, rev[i] = early[i] = 0;
    T_ASSERT(run_test_jass(orders));
    FOR_LOOP(tick, CM_TICKS) {
        cm_tick();
        FOR_LOOP(i, n) {
            vec2_t const d = Vector2_sub(&units[i]->s.origin2, &last[i]);
            float const len = Vector2_len(&d), prev = Vector2_len(&step[i]);
            bool const back = len >= CM_MOVING && prev >= CM_MOVING && Vector2_dot(&d, &step[i]) < CM_REVERSE * len * prev;
            units[i]->health.value = units[i]->health.max_value;
            rev[i] += back, early[i] += back && tick < CM_MARCH;
            if (len >= CM_MOVING) step[i] = d;
            last[i] = units[i]->s.origin2;
        }
    }
}

/* The probe's orders: one GroupPointOrder per block, which reaches 12 of its 24. */
static void cm_blob(uint32_t *rev, uint32_t *early) {
    cm_blob_orders(rev, early,
        "function main takes nothing returns nothing\n"
        "  local group a = CreateGroup()\n"
        "  local group b = CreateGroup()\n"
        "  call GroupEnumUnitsOfPlayer(a, Player(0), null)\n"
        "  call GroupEnumUnitsOfPlayer(b, Player(1), null)\n"
        "  call BJassAssert(GroupPointOrder(a, \"attack\", 900.0, 0.0), \"ordered a\")\n"
        "  call BJassAssert(GroupPointOrder(b, \"attack\", -900.0, 0.0), \"ordered b\")\n"
        "endfunction\n");
}

/* crowd-melee-all.j's orders: each block attack-moved whole, in two GroupPointOrders of 12. */
static void cm_clash(uint32_t *rev, uint32_t *early) {
    cm_blob_orders(rev, early,
        "function half takes group g returns group\n"
        "  local group h = CreateGroup()\n"
        "  local integer k = 0\n"
        "  local unit u\n"
        "  loop\n"
        "    exitwhen k >= 12\n"
        "    set u = FirstOfGroup(g)\n"
        "    call GroupRemoveUnit(g, u)\n"
        "    call GroupAddUnit(h, u)\n"
        "    set k = k + 1\n"
        "  endloop\n"
        "  return h\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local group a = CreateGroup()\n"
        "  local group b = CreateGroup()\n"
        "  call GroupEnumUnitsOfPlayer(a, Player(0), null)\n"
        "  call GroupEnumUnitsOfPlayer(b, Player(1), null)\n"
        "  call BJassAssert(GroupPointOrder(half(a), \"attack\", 900.0, 0.0), \"ordered a\")\n"
        "  call BJassAssert(GroupPointOrder(a, \"attack\", 900.0, 0.0), \"ordered a's rest\")\n"
        "  call BJassAssert(GroupPointOrder(half(b), \"attack\", -900.0, 0.0), \"ordered b\")\n"
        "  call BJassAssert(GroupPointOrder(b, \"attack\", -900.0, 0.0), \"ordered b's rest\")\n"
        "endfunction\n");
}

TEST(wc3_crowd_melee, a_packed_blob_does_not_rock_back_and_forth) {
    uint32_t rev[CM_COUNT], early[CM_COUNT], total = 0, worst = 0;
    cm_blob(rev, early);
    FOR_LOOP(i, CM_COUNT) total += rev[i], worst = MAX(worst, rev[i]);
    fprintf(stderr, "wc3_crowd_melee: %u reversals, worst unit %u (1.29.2's worst %u)\n", total, worst,
            CM_RETAIL_WORST);
    T_ASSERT(worst <= CM_RETAIL_WORST);
}

TEST(wc3_crowd_melee, the_back_rows_file_out_behind_the_front_without_swerving) {
    uint32_t rev[CM_COUNT], early[CM_COUNT], side[2] = { 0 };
    cm_blob(rev, early);
    FOR_LOOP(i, CM_COUNT) side[i % 2] += early[i]; /* cm_blob's script makes Player 0's and Player 1's in turn */
    fprintf(stderr, "wc3_crowd_melee: %u and %u reversals on the march (1.29.2's block %u)\n", side[0], side[1],
            CM_RETAIL_MARCH);
    T_ASSERT(side[0] <= CM_RETAIL_MARCH);
    T_ASSERT(side[1] <= CM_RETAIL_MARCH);
}

/* Footman a of Player 0 at (-400, 0), enemies e1 at (0, 0) and e2 at (-300, 450), both paused, and a closed ring of
 * twelve paused Footmen of Player 0, 130 from e1, gaps of 5 between them: a reaches the ring and can never come within
 * its 90 range of e1, while e2's way is open from there. e1 is the nearer at the start, e2 beyond a's acquisition range until it nears the ring. */
static cstring_t const cm_ring =
    "globals\n"
    "  unit a = null\n"
    "  unit e1 = null\n"
    "  unit e2 = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  local integer i = 0\n"
    "  set a = CreateUnit(Player(0), 'hfoo', -400.0, 0.0, 0.0)\n"
    "  set e1 = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 180.0)\n"
    "  set e2 = CreateUnit(Player(1), 'hfoo', -300.0, 450.0, 270.0)\n"
    "  call PauseUnit(e1, true)\n"
    "  call PauseUnit(e2, true)\n"
    "  loop\n"
    "    exitwhen i > 11\n"
    "    call PauseUnit(CreateUnit(Player(0), 'hfoo', 130.0 * Cos(i * 0.5236), 130.0 * Sin(i * 0.5236), 0.0), true)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "endfunction\n"
    "function attackmove takes nothing returns nothing\n"
    "  call BJassAssert(IssuePointOrder(a, \"attack\", 800.0, 0.0), \"attack-moved\")\n"
    "endfunction\n"
    "function attack takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(a, \"attack\", e1), \"ordered to attack e1\")\n"
    "endfunction\n";

/* Plays the ring scene after cm_ring's function order issues its order; returns a, e1 and e2. */
static bool cm_ring_play(cstring_t order, edict_t **out) {
    edict_t *units[15];
    if (cm_world(cm_ring, units, 15) != 15) return false;
    FOR_LOOP(i, 3) out[i] = units[i];
    jass_callbyname(level.vm, order, false);
    FOR_LOOP(tick, CM_RING_TICKS) {
        cm_tick();
        if (out[0]->goalentity == out[2]) break;
    }
    return true;
}

TEST(wc3_crowd_melee, an_attack_moving_chaser_walled_off_from_its_target_turns_to_an_open_enemy) {
    edict_t *u[3];
    T_ASSERT(cm_ring_play("attackmove", u));
    T_ASSERT(u[0]->goalentity == u[2]);
    T_ASSERT(u[0]->orders->attackmove_waypoint != NULL);
}

TEST(wc3_crowd_melee, an_attack_order_stays_on_its_walled_off_target) {
    edict_t *u[3];
    T_ASSERT(cm_ring_play("attack", u));
    T_ASSERT(u[0]->goalentity == u[1]);
}

/* Footman a of Player 0 at (-150, 0) chases e1, paused at (300, 0). Once a is on its way, beside makes e2 of Player 1
 * 100 ahead of it and 100 off its line, paused too; fled moves a to (-1000, 0), 1300 from e1, and makes e2 450 off it,
 * nearer than e1 and within a's acquisition range but beyond its 90 range and 250 range buffer. */
static cstring_t const cm_pass =
    "globals\n"
    "  unit a = null\n"
    "  unit e1 = null\n"
    "  unit e2 = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set a = CreateUnit(Player(0), 'hfoo', -150.0, 0.0, 0.0)\n"
    "  set e1 = CreateUnit(Player(1), 'hfoo', 300.0, 0.0, 180.0)\n"
    "  call PauseUnit(e1, true)\n"
    "endfunction\n"
    "function attackmove takes nothing returns nothing\n"
    "  call BJassAssert(IssuePointOrder(a, \"attack\", 800.0, 0.0), \"attack-moved\")\n"
    "endfunction\n"
    "function attack takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(a, \"attack\", e1), \"ordered to attack e1\")\n"
    "endfunction\n"
    "function stand takes nothing returns nothing\n"
    "endfunction\n"
    "function beside takes nothing returns nothing\n"
    "  set e2 = CreateUnit(Player(1), 'hfoo', GetUnitX(a) + 100.0, GetUnitY(a) + 100.0, 270.0)\n"
    "  call PauseUnit(e2, true)\n"
    "endfunction\n"
    "function fled takes nothing returns nothing\n"
    "  call SetUnitX(a, -1000.0)\n" /* SetUnitPosition would end the chase with a stop (#3007) */
    "  call SetUnitY(a, 0.0)\n"
    "  set e2 = CreateUnit(Player(1), 'hfoo', -1000.0, 450.0, 270.0)\n"
    "  call PauseUnit(e2, true)\n"
    "endfunction\n";

/* Plays cm_pass: order, walking until a acquires e1, then (beside or fled), then CM_PASS_TICKS; returns a's target. */
static edict_t *cm_pass_play(cstring_t order, cstring_t then, edict_t **e) {
    edict_t *units[2];
    if (cm_world(cm_pass, units, 2) != 2) return NULL;
    jass_callbyname(level.vm, order, false);
    FOR_LOOP(tick, CM_PASS_TICKS) {
        cm_tick();
        if (units[0]->goalentity == units[1]) break;
    }
    if (units[0]->goalentity != units[1]) return NULL;
    jass_callbyname(level.vm, then, false);
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('h','f','o','o') && g_edicts + i != units[0] &&
            g_edicts + i != units[1])
            cm_footman(*e = g_edicts + i);
    FOR_LOOP(tick, CM_PASS_TICKS) cm_tick();
    return units[0]->goalentity;
}

TEST(wc3_crowd_melee, an_attack_moving_chaser_takes_the_enemy_it_meets_on_the_way) {
    edict_t *e2 = NULL;
    edict_t *const goal = cm_pass_play("attackmove", "beside", &e2);
    T_ASSERT(e2 != NULL);
    T_ASSERT(goal == e2);
}

TEST(wc3_crowd_melee, a_chaser_that_acquired_its_target_standing_takes_the_enemy_it_meets) {
    edict_t *e2 = NULL;
    edict_t *const goal = cm_pass_play("stand", "beside", &e2);
    T_ASSERT(e2 != NULL);
    T_ASSERT(goal == e2);
}

TEST(wc3_crowd_melee, an_attack_order_walks_past_the_enemy_it_meets) {
    edict_t *e2 = NULL;
    edict_t *const goal = cm_pass_play("attack", "beside", &e2);
    T_ASSERT(e2 != NULL);
    T_ASSERT(goal != NULL && goal != e2);
}

TEST(wc3_crowd_melee, a_chaser_whose_target_fled_keeps_it_over_an_enemy_out_of_its_reach) {
    edict_t *e2 = NULL;
    edict_t *const goal = cm_pass_play("attackmove", "fled", &e2);
    T_ASSERT(e2 != NULL);
    T_ASSERT(goal != NULL && goal != e2);
}

TEST(wc3_crowd_melee, an_attack_order_stays_an_order_through_a_save) {
    cstring_t const filename = Test_TempPath("wc3-crowd-melee-save.bin");
    edict_t *units[2];
    T_EQ(cm_world(cm_pass, units, 2), 2u);
    jass_callbyname(level.vm, "attack", false);
    cm_tick();
    uint32_t const index = (uint32_t)(units[0] - g_edicts);
    T_ASSERT(units[0]->goalentity == units[1] && units[0]->orders->attack_ordered);
    T_ASSERT(WriteGame(filename));
    units[0]->orders->attack_ordered = false;
    T_ASSERT(ReadGame(filename));
    T_ASSERT(g_edicts[index].orders->attack_ordered);
    remove(filename);
}
TEST(wc3_crowd_melee, two_whole_blocks_meet_without_stepping_back_and_forth) {
    uint32_t rev[CM_COUNT], early[CM_COUNT], total = 0, worst = 0, march = 0;
    cm_clash(rev, early);
    FOR_LOOP(i, CM_COUNT) total += rev[i], worst = MAX(worst, rev[i]), march += early[i];
    fprintf(stderr, "wc3_crowd_melee: clash %u reversals, %u on the march, worst unit %u (1.29.2's 35, worst 5)\n",
            total, march, worst);
    T_ASSERT(total <= CM_RETAIL_CLASH);
}
#endif
