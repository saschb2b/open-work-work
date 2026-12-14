#ifdef BZ_TESTS
/*
 * t_arrow_order_turn.c - an arrow's one-shot order fires in the order call only within 0.2 rad of its target (#1539).
 *
 * 1.29.2 (tools/parity/probes/arrow-turn.j): the Naga Sea Witch's Frost Arrows and the Priestess of the Moon's Searing
 * Arrows fired CHANNEL at 0.00 s up to 11.37 degrees off their target and turned first from 11.49 degrees, firing on
 * the next movement updates. The engine fired in the call anywhere within AttackHalfAngle (0.5 rad, 28.6 degrees).
 * A plain Attack's swing comes on an update (after its ReactionDelay draw), where AttackHalfAngle is the gate.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define AOT_FRAMES 6 // frames; past the 0.3 s damage point of the first swing

typedef struct { edict_t *archer, *foe; float delay, half; UnitData_t data; } aotWorld_t;

/* Player 0's Rifleman with a turn rate, 300 from player 1's Footman (at -pi/2), facing `off` radians away from it;
 * ReactionDelay 0, the draw an arrow order always has, and the stock AttackHalfAngle (the fixture has no MiscData). */
static void aot_begin(aotWorld_t *w, float off) {
    reset_entities(); setup_test_world(); level.time = 1000;
    w->delay = game.constants.reactionDelay, game.constants.reactionDelay = 0.0f; /* both restored by aot_end */
    w->half = game.constants.attackHalfAngle, game.constants.attackHalfAngle = 0.5f;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -300.0f * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->health.value = unit->health.max_value = 5000;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 0.6f;
        unit->collision = 16.0f;
        unit->unit_state->armor_value = 0;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w->foe : &w->archer) = unit;
    }
    w->data = *w->archer->data.UnitData, w->data.turnRate = 0.6f; /* the fixture's Rifleman has none and never turns */
    w->archer->data.UnitData = &w->data;
    w->archer->s.angle = w->archer->facing = -M_PI / 2 + off;
    w->foe->unit_state->attack1.type = ATK_NONE;
}

static void aot_end(aotWorld_t const *w) {
    game.constants.reactionDelay = w->delay, game.constants.attackHalfAngle = w->half;
    reset_entities();
}

/* Arm the arrow's one-shot when `arrow`, order the attack and say on which frame its first swing started (0: in the
 * order call), -1 for none. */
static int aot_swing_frame(aotWorld_t const *w, bool arrow) {
    uint32_t seen = level.events.write;
    if (arrow)
        w->archer->unit_state->statuses[0] = MAKE(heroabilitystatus_t, .level = 1, .code = MAKEFOURCC('A','N','f','a'), .buff_flags = WC3_STATUS_BUFF_ONE_SHOT_ATTACK);
    T_ASSERT(unit_issuetargetorder(w->archer, "attack", w->foe));
    FOR_LOOP(f, AOT_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type == EVENT_PLAYER_UNIT_ATTACKED && e->source == w->archer) return (int)f;
        }
    }
    return -1;
}

/* 10 degrees off, inside 1.29.2's 11.46: the arrow fires in the order call, on either side. */
TEST(wc3_arrow_order_turn, an_arrow_ten_degrees_off_fires_in_the_call) {
    aotWorld_t w;
    FOR_LOOP(side, 2) {
        aot_begin(&w, (side ? -10.0f : 10.0f) * (float)M_PI / 180.0f);
        T_EQ(aot_swing_frame(&w, true), 0);
        aot_end(&w);
    }
}

/* 20 degrees off, inside AttackHalfAngle but past 11.46: no arrow in the call; it turns and fires on the next tick. */
TEST(wc3_arrow_order_turn, an_arrow_twenty_degrees_off_turns_first) {
    aotWorld_t w;
    FOR_LOOP(side, 2) {
        aot_begin(&w, (side ? -20.0f : 20.0f) * (float)M_PI / 180.0f);
        T_EQ(aot_swing_frame(&w, true), 1);
        aot_end(&w);
    }
}

/* A plain Attack 20 degrees off keeps AttackHalfAngle: with no draw left it swings in the call, as before. */
TEST(wc3_arrow_order_turn, a_plain_attack_twenty_degrees_off_keeps_the_half_angle) {
    aotWorld_t w;
    aot_begin(&w, 20.0f * (float)M_PI / 180.0f);
    T_EQ(aot_swing_frame(&w, false), 0);
    aot_end(&w);
}
#endif
