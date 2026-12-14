#ifdef BZ_TESTS
/*
 * t_attack_turn_credit.c - an attack order given inside a tick turns only on the movement updates after its moment
 * (#1560).
 *
 * 1.29.2 (tools/parity/probes/attack-turn-gate.j, attack-reaction-turn.j): a turning attacker swings on update
 * 1 + ceil((angle - 0.2) / turnRate) counted from the first 0.03 s update after the order, or after its ReactionDelay
 * draw ends. The engine runs a script timer's order at the timer's moment (level.timer_at) inside the 0.1 s tick and
 * the attacker's think at the tick's end, and the think turned it on every update of the tick, those before the order
 * and before the draw's end too: a Footman 90 degrees off swung at 0.043 s where 1.29.2 swung at 0.110. Covered: arrows
 * and a melee swing ordered mid-tick with no draw, and a melee swing after a draw, through the real attack thinkers,
 * reading the swing's start from its backdated cooldown.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define ATC_TICK 1100  // ms; the end of the tick the order is given in
#define ATC_AT 1040    // ms; the timer's moment inside that tick, between the movement updates at 1020 and 1050 ms
#define ATC_COOL 1500  // ms; the weapon cooldown, from the swing's start
#define ATC_FRAMES 12  // ticks; past the slowest turn here after the longest draw

typedef struct { float turn, deg, delay; bool melee; uint32_t update; } atcCase_t;

static atcCase_t const atc_cases[] = {
    { 0.6f, 90.0f, 0.0f, false, 4 },
    { 0.6f, 180.0f, 0.0f, false, 6 },
    { 0.3f, 90.0f, 0.0f, false, 6 },
    { 1.0f, 60.0f, 0.0f, false, 2 },
    { 0.6f, 90.0f, 0.0f, true, 4 },
    { 0.6f, 60.0f, 0.0f, true, 3 },
    { 0.6f, 120.0f, 0.25f, true, 5 },
    { 0.4f, 150.0f, 0.25f, true, 8 },
};

/* A Rifleman of turnRate `turn`, `deg` off a Footman, given an attack order by a script timer at ATC_AT with a
 * ReactionDelay of `delay`: an arrow's one-shot 300 away, or a melee swing 100 away. Says when its first swing started
 * (ms), 0 for none, and the order's react_end. */
static uint32_t atc_swing_start(atcCase_t const *c, uint32_t *react) {
    static UnitData_t data;
    edict_t *unit = NULL, *foe = NULL;
    float const delay = game.constants.reactionDelay, gap = c->melee ? 100.0f : 300.0f;
    uint32_t start = 0;
    reset_entities(); setup_test_world(); level.time = ATC_TICK;
    game.constants.reactionDelay = c->delay;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        edict_t *it = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -gap * i);
        it->svflags |= SVF_MONSTER, it->targtype = TARG_GROUND, it->s.player = i;
        it->health.value = it->health.max_value = 5000;
        it->stand = unit_stand; it->die = unit_die; it->think = monster_think; it->movetype = MOVETYPE_STEP;
        it->unitinfo.MoveSpeed = 270.0f; it->unitinfo.TurnSpeed = c->turn;
        it->collision = 16.0f;
        it->unit_state->armor_value = 0;
        it->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = c->melee ? WPN_NORMAL : WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = ATC_COOL / 1000.0f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = c->melee ? 128.0f : 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(it);
        it->stand(it);
        *(i ? &foe : &unit) = it;
    }
    data = *unit->data.UnitData, data.turnRate = c->turn;
    unit->data.UnitData = &data;
    unit->s.angle = unit->facing = -M_PI / 2 + c->deg * (float)M_PI / 180.0f;
    foe->unit_state->attack1.type = ATK_NONE;
    if (!c->melee)
        unit->unit_state->statuses[0] = MAKE(heroabilitystatus_t, .level = 1, .code = MAKEFOURCC('A','N','f','a'), .buff_flags = WC3_STATUS_BUFF_ONE_SHOT_ATTACK);
    level.timer_at = ATC_AT; /* as G_RunTimers sets it around the timer's callback */
    T_ASSERT(unit_issuetargetorder(unit, "attack", foe));
    level.timer_at = 0;
    *react = unit->orders->react_end;
    G_RunEntities(); /* the order's own tick: G_RunFrame thinks after the timers */
    FOR_LOOP(f, ATC_FRAMES) {
        if (unit->unit_state->attack_cooldown_end_time) break;
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    }
    if (unit->unit_state->attack_cooldown_end_time) start = unit->unit_state->attack_cooldown_end_time - ATC_COOL;
    game.constants.reactionDelay = delay;
    reset_entities();
    return start;
}

/* Each swing starts on its measured update counted from the first update after the order, or after react_end when
 * a draw ran past it, or at the end of the 100 ms tick holding the update before it when the measured one falls in the
 * next tick. */
TEST(wc3_attack_turn_credit, a_mid_tick_order_turns_from_its_moment) {
    FOR_LOOP(i, sizeof(atc_cases) / sizeof(*atc_cases)) {
        atcCase_t const *c = &atc_cases[i];
        uint32_t react = 0, start = atc_swing_start(c, &react), from = MAX(react, (uint32_t)ATC_AT);
        uint32_t const first = ((from + 3000) / 30 + 1) * 30 - 3000, retail = first + 30u * (c->update - 1);
        uint32_t const tick = MAX((retail - 30u + FRAMETIME - 1) / FRAMETIME * FRAMETIME, (uint32_t)ATC_TICK);
        T_EQ(start, MIN(retail, tick));
    }
}
#endif
