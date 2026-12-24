#ifdef BZ_TESTS
/*
 * t_attack_take_up.c - who waits a reaction before an attack, and where the walk after it begins (#2269, #2319).
 *
 * In 1.29.2 (chase-start.j, attack-reaction-delay.md) every unit that has no fight and takes an enemy on stands for a
 * random part of ReactionDelay first: by its own look, also on an attack-move, on patrol and on Hold Position, by a hit
 * and by a friend's call. One in a fight turns to the next enemy at once, and a computer's or a camp's unit on an
 * attack-move goes on without a stop. Ours waited only after a standing unit's own look and an Attack order. The first
 * step after an Attack order's wait took the whole tick, however late in it the wait had ended.
 */
#include "t_ai_cast_boulder.h"
#include "t_utils.h"
#include "../core/map_control.h"
#include "../skills/attack_lost.h"

#define ATU_SPEED 270.0f // world units a second; the fixture's MoveSpeed
#define ATU_TICKS 12     // frames; past a look (0.5 s) and the longest wait (0.25 s)

typedef struct { edict_t *unit, *foe; float delay; } atuPair_t;

/* Player 0's Footman at the origin, facing east, and player 1's `dist` east of it, paused and unarmed. */
static atuPair_t atu_begin(uint32_t owner, float dist) {
    atuPair_t p = { .delay = game.constants.reactionDelay };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    p.unit = boulder_unit("hfoo", owner, 0);
    p.foe = boulder_unit("hfoo", 1, dist);
    G_SetUnitFlag(p.foe, UNIT_FLAG_PAUSED, true);
    p.unit->unitinfo.TurnSpeed = 0.6f;
    p.unit->unitinfo.PropWindow = DEG2RAD(60);
    p.unit->facing = p.unit->s.angle = 0;
    p.unit->orders->react_end = 0;
    game.constants.reactionDelay = 0.25f;
    G_SeedRandom(7);
    return p;
}

static void atu_end(atuPair_t const *p) {
    game.constants.reactionDelay = p->delay;
    game.clients[0].jass.controller = MAP_CONTROL_USER;
    reset_entities();
}

static void atu_tick(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunTimers();
    G_RunEntities();
}

/* The unit has just taken its enemy on: it stands until the wait is over, then walks from the first movement update. */
static void atu_waits_then_walks(atuPair_t const *p) {
    edict_t *unit = p->unit;
    float const from = unit->s.origin2.x;
    T_EQ(S_UnitAttackTarget(unit), p->foe);
    T_ASSERT(unit->orders->react_end > level.time);
    T_ASSERT(unit->orders->react_end <= level.time + 250);
    uint32_t const first = S_NextMoveUpdate(unit->orders->react_end);
    while (level.time + FRAMETIME <= first) {
        atu_tick();
        T_FEQ(unit->s.origin2.x, from, 0.01f);
    }
    atu_tick();
    T_FEQ(unit->s.origin2.x - from, ATU_SPEED * (level.time - first) / 1000.0f, 0.01f);
}

/* Runs until the unit has the enemy, and says how far it went in that very tick; -1 when it never did. */
static float atu_takes_on(atuPair_t const *p) {
    FOR_LOOP(i, ATU_TICKS) {
        float const before = p->unit->s.origin2.x;
        atu_tick();
        if (S_UnitAttackTarget(p->unit) == p->foe) return p->unit->s.origin2.x - before;
    }
    return -1;
}

TEST(wc3_attack_take_up, a_hit_is_answered_after_a_wait) {
    atuPair_t p = atu_begin(0, 400);
    p.unit->runtime.acquisition_range = 60;
    T_Damage(p.unit, p.foe, 5);
    atu_waits_then_walks(&p);
    atu_end(&p);
}

TEST(wc3_attack_take_up, a_call_is_answered_after_a_wait) {
    atuPair_t p = atu_begin(0, 400);
    p.unit->runtime.acquisition_range = 60;
    S_AttackCalled(p.unit, p.foe);
    atu_waits_then_walks(&p);
    atu_end(&p);
}

TEST(wc3_attack_take_up, a_players_attack_move_stops_for_the_wait) {
    atuPair_t p = atu_begin(0, 700);
    T_ASSERT(unit_issueorder(p.unit, "attack", &(vec2_t){ 900, 0 }));
    T_FEQ(atu_takes_on(&p), 0, 0.01f);
    atu_waits_then_walks(&p);
    atu_end(&p);
}

TEST(wc3_attack_take_up, a_patrol_stops_for_the_wait) {
    atuPair_t p = atu_begin(0, 700);
    T_ASSERT(unit_issueorder(p.unit, "patrol", &(vec2_t){ 900, 0 }));
    T_FEQ(atu_takes_on(&p), 0, 0.01f);
    atu_waits_then_walks(&p);
    atu_end(&p);
}

TEST(wc3_attack_take_up, a_computers_attack_move_goes_on) {
    atuPair_t p = atu_begin(0, 700);
    game.clients[0].jass.controller = MAP_CONTROL_COMPUTER;
    T_ASSERT(unit_issueorder(p.unit, "attack", &(vec2_t){ 900, 0 }));
    T_FEQ(atu_takes_on(&p), ATU_SPEED * FRAMETIME / 1000.0f, 0.01f);
    T_EQ(p.unit->orders->react_end, 0);
    atu_end(&p);
}

TEST(wc3_attack_take_up, a_creeps_attack_move_goes_on) {
    atuPair_t p = atu_begin(PLAYER_NEUTRAL_AGGRESSIVE, 700);
    T_ASSERT(unit_issueorder(p.unit, "attack", &(vec2_t){ 900, 0 }));
    T_FEQ(atu_takes_on(&p), ATU_SPEED * FRAMETIME / 1000.0f, 0.01f);
    T_EQ(p.unit->orders->react_end, 0);
    atu_end(&p);
}

/* Hit on the way by somebody it does not see by itself, a computer's unit goes on as well. */
TEST(wc3_attack_take_up, a_hit_does_not_stop_a_computers_attack_move) {
    atuPair_t p = atu_begin(0, 700);
    p.unit->runtime.acquisition_range = 60;
    game.clients[0].jass.controller = MAP_CONTROL_COMPUTER;
    T_ASSERT(unit_issueorder(p.unit, "attack", &(vec2_t){ 900, 0 }));
    atu_tick();
    atu_tick();
    T_Damage(p.unit, p.foe, 5);
    T_EQ(S_UnitAttackTarget(p.unit), p.foe);
    float const from = p.unit->s.origin2.x;
    atu_tick();
    T_FEQ(p.unit->s.origin2.x - from, ATU_SPEED * FRAMETIME / 1000.0f, 0.01f);
    atu_end(&p);
}

/* A Footman after a Peasant is struck by a Footman, which weighs more: it turns there without a new wait. */
TEST(wc3_attack_take_up, a_unit_in_a_fight_turns_at_once) {
    static UnitWeapons_t const none = { .attacksEnabled = 0 };
    atuPair_t p = atu_begin(0, 400);
    edict_t *peasant = boulder_unit("hpea", 1, 450);
    peasant->data.UnitWeapons = &none;
    G_SetUnitFlag(peasant, UNIT_FLAG_PAUSED, true);
    G_SetUnitFlag(p.foe, UNIT_FLAG_PAUSED, false);
    p.unit->runtime.acquisition_range = 60;
    S_AttackCalled(p.unit, peasant);
    FOR_LOOP(i, 4) atu_tick();
    T_EQ(S_UnitAttackTarget(p.unit), peasant);
    uint32_t const waited = p.unit->orders->react_end;
    float const from = p.unit->s.origin2.x;
    T_ASSERT(from > 0);
    T_Damage(p.unit, p.foe, 5);
    T_EQ(S_UnitAttackTarget(p.unit), p.foe);
    T_EQ(p.unit->orders->react_end, waited);
    atu_tick();
    T_FEQ(p.unit->s.origin2.x - from, ATU_SPEED * FRAMETIME / 1000.0f, 0.01f);
    atu_end(&p);
}

TEST(wc3_attack_take_up, an_ordered_chase_counts_from_the_end_of_the_wait) {
    atuPair_t p = atu_begin(0, 700);
    T_ASSERT(unit_issuetargetorder(p.unit, "attack", p.foe));
    atu_waits_then_walks(&p);
    atu_end(&p);
}

TEST(wc3_attack_take_up, hold_position_waits_before_the_swing) {
    atuPair_t p = atu_begin(0, 100);
    T_ASSERT(unit_issueimmediateorder(p.unit, "holdposition"));
    T_FEQ(atu_takes_on(&p), 0, 0.01f);
    T_ASSERT(p.unit->orders->react_end > level.time);
    T_EQ(p.unit->unit_state->attack_hit_time, 0);
    atu_end(&p);
}

/* In reach and facing its enemy, a unit swings from the first movement update after the wait, not from the tick's end. */
TEST(wc3_attack_take_up, a_swing_counts_from_the_end_of_the_wait) {
    atuPair_t p = atu_begin(0, 100);
    p.unit->runtime.acquisition_range = 0;
    T_Damage(p.unit, p.foe, 5);
    T_EQ(S_UnitAttackTarget(p.unit), p.foe);
    uint32_t const first = S_NextMoveUpdate(p.unit->orders->react_end);
    while (level.time < first) {
        T_EQ(p.unit->unit_state->attack_hit_time, 0);
        atu_tick();
    }
    T_EQ(p.unit->unit_state->attack_hit_time, first + 300);
    T_EQ(p.unit->unit_state->attack_cooldown_end_time, first + 1500);
    atu_end(&p);
}
#endif
