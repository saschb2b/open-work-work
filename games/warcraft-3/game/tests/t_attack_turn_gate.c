#ifdef BZ_TESTS
/*
 * t_attack_turn_gate.c - a turning attacker swings on the update its turn brings it within 0.2 rad (#1560).
 *
 * 1.29.2 (tools/parity/probes/attack-turn-gate.j): arrows, which wait no ReactionDelay, ordered 30 to 180 degrees off
 * at turnRate 0.3 to 1.0 fired on update 1 + ceil((angle - 0.2) / turnRate) of the 0.03 s movement timer, counted
 * from the first update after the order, on all 92 orders. The engine gated the swing on AttackHalfAngle (0.5 rad), so
 * a turning attacker swung one or two updates early, and on the update that turned it within the gate, where 1.29.2
 * checks before it turns and swings on the next. Covered: four turn rates and angles against that count, through the
 * real attack thinkers, reading the swing's start from its backdated cooldown. Where that update falls in the tick
 * after the turn ended, the engine swings at the end of the turn's tick instead, at most 30 ms before it.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define ATG_ORDER 1000 // ms; the order's moment, between the movement updates at 990 and 1020 ms of game time
#define ATG_FIRST 1020 // ms; the first movement update after the order (updates fall where time + 3000 is a multiple of 30)
#define ATG_COOL 1500  // ms; the weapon cooldown, from the swing's start
#define ATG_FRAMES 10  // ticks; past the slowest turn here (turnRate 0.3, 180 degrees: 11 updates)

typedef struct { float turn, deg; uint32_t update; } atgCase_t;

static atgCase_t const atg_cases[] = {
    { 0.6f, 30.0f, 2 },
    { 0.6f, 90.0f, 4 },
    { 0.6f, 180.0f, 6 },
    { 0.3f, 90.0f, 6 },
    { 0.3f, 180.0f, 11 },
    { 1.0f, 60.0f, 2 },
    { 1.0f, 180.0f, 4 },
    { 0.4f, 150.0f, 8 },
};

/* An arrow's one-shot from a Rifleman of turnRate `turn`, `deg` off a Footman 300 away, with no ReactionDelay draw;
 * says when its first swing started (ms), 0 for none. */
static uint32_t atg_swing_start(float turn, float deg) {
    static UnitData_t data;
    edict_t *archer = NULL, *foe = NULL;
    float const delay = game.constants.reactionDelay;
    uint32_t start = 0;
    reset_entities(); setup_test_world(); level.time = ATG_ORDER;
    game.constants.reactionDelay = 0.0f;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -300.0f * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->health.value = unit->health.max_value = 5000;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = turn;
        unit->collision = 16.0f;
        unit->unit_state->armor_value = 0;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = ATG_COOL / 1000.0f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &foe : &archer) = unit;
    }
    data = *archer->data.UnitData, data.turnRate = turn;
    archer->data.UnitData = &data;
    archer->s.angle = archer->facing = -M_PI / 2 + deg * (float)M_PI / 180.0f;
    foe->unit_state->attack1.type = ATK_NONE;
    archer->unit_state->statuses[0] = MAKE(heroabilitystatus_t, .level = 1, .code = MAKEFOURCC('A','N','f','a'), .buff_flags = WC3_STATUS_BUFF_ONE_SHOT_ATTACK);
    T_ASSERT(unit_issuetargetorder(archer, "attack", foe));
    FOR_LOOP(f, ATG_FRAMES) {
        if (archer->unit_state->attack_cooldown_end_time) break;
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    }
    if (archer->unit_state->attack_cooldown_end_time) start = archer->unit_state->attack_cooldown_end_time - ATG_COOL;
    game.constants.reactionDelay = delay;
    reset_entities();
    return start;
}

/* Each case's swing starts on its measured update, ATG_FIRST plus 30 ms for each update after the first, or at the end
 * of the 100 ms tick holding the update before it when the measured one falls in the next tick. */
TEST(wc3_attack_turn_gate, a_turning_attacker_swings_on_the_measured_update) {
    FOR_LOOP(i, sizeof(atg_cases) / sizeof(*atg_cases)) {
        atgCase_t const *c = &atg_cases[i];
        uint32_t const retail = ATG_FIRST + 30u * (c->update - 1), tick = (retail - 30u + FRAMETIME - 1) / FRAMETIME * FRAMETIME;
        T_EQ(atg_swing_start(c->turn, c->deg), MIN(retail, tick));
    }
}
#endif
