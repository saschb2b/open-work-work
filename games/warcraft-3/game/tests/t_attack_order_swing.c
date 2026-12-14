#ifdef BZ_TESTS
/*
 * t_attack_order_swing.c - an Attack order on a unit that is idle, in range and facing its target (#1437).
 *
 * 1.29.2 starts the swing inside the order call (tools/parity/probes/arrow-spell-events.j: an arrow's CHANNEL, fired
 * when the swing starts, came at 0.00 s for the Priestess, the Dark Ranger and the Firelord). The engine started it
 * on the next frame, 0.10 s later, and every first hit came a frame late. A unit that has to turn first starts on a
 * later frame in both (the Naga's arrow at 0.06 s in retail). A plain Attack order waits a ReactionDelay draw first
 * (t_attack_reaction_delay.c); these cases set ReactionDelay to 0, the draw an arrow order always has.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define AOS_FRAMES 6 // frames; past the 0.3 s damage point of the first swing

typedef struct { edict_t *archer, *foe; float delay; } aosWorld_t;

/* Player 0's Rifleman, idle 300 from player 1's Footman, facing `angle` (the Footman lies at -pi/2). */
static aosWorld_t aos_begin(float angle) {
    aosWorld_t w;
    reset_entities(); setup_test_world(); level.time = 1000;
    w.delay = game.constants.reactionDelay, game.constants.reactionDelay = 0.0f; /* restored by aos_end */
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -300.0f * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->health.value = unit->health.max_value = 5000;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
        unit->collision = 16.0f;
        unit->unit_state->armor_value = 0;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.archer) = unit;
    }
    w.archer->facing = angle;
    w.foe->unit_state->attack1.type = ATK_NONE;
    return w;
}

static void aos_end(aosWorld_t const *w) { game.constants.reactionDelay = w->delay; reset_entities(); }

/* Order the attack and say on which frame its first swing started (0: in the order call), -1 for none. */
static int aos_swing_frame(aosWorld_t const *w) {
    uint32_t seen = level.events.write;
    T_ASSERT(unit_issuetargetorder(w->archer, "attack", w->foe));
    FOR_LOOP(f, AOS_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type == EVENT_PLAYER_UNIT_ATTACKED && e->source == w->archer) return (int)f;
        }
    }
    return -1;
}

TEST(wc3_attack_order_swing, an_idle_unit_facing_its_target_swings_in_the_order) {
    aosWorld_t w = aos_begin(-M_PI / 2);
    T_EQ(aos_swing_frame(&w), 0);
    aos_end(&w);
}

/* Facing away, with a turn rate (the fixture's Rifleman has none and never turns), it turns first: no swing in the
 * order call. */
TEST(wc3_attack_order_swing, a_unit_that_must_turn_swings_later) {
    static UnitData_t data;
    aosWorld_t w = aos_begin(M_PI / 2);
    data = *w.archer->data.UnitData, data.turnRate = 0.6f;
    w.archer->data.UnitData = &data;
    T_ASSERT(aos_swing_frame(&w) > 0);
    aos_end(&w);
}

/* Still cooling down from a swing, it waits for the cooldown. */
TEST(wc3_attack_order_swing, a_unit_cooling_down_swings_later) {
    aosWorld_t w = aos_begin(-M_PI / 2);
    w.archer->unit_state->attack_cooldown_end_time = level.time + 500;
    T_ASSERT(aos_swing_frame(&w) > 0);
    aos_end(&w);
}
#endif
