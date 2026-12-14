#ifdef BZ_TESTS
/*
 * t_attack_reaction_delay.c - an Attack order waits a random part of Units\MiscData.txt ReactionDelay (#1511).
 *
 * 1.29.2 (build/swingturn, swingphase, swingsmart and chasestart probes, attack-reaction-delay.md): a Footman already
 * facing its target swung 0.045 to 0.24 s after IssueTargetOrder "attack" or "smart", spread evenly over 0 to 8
 * movement updates, and one 400 away started walking as late. ReactionDelay=0.25 is "max random reaction delay
 * (seconds)". The engine swung in the order call and walked on the first tick. An arrow's one-shot order still
 * swings in the call. Covered: the draw stays within the constant and spans it, the swing waits for react_end and
 * comes on its first tick, the chase waits too, "smart" waits, an arrow does not, and a save keeps the wait.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define ARD_FRAMES 8   // frames; past the 0.25 s wait, a 0.1 s tick and the 0.3 s damage point
#define ARD_DRAWS 200  // orders; enough draws for both ends of a 0.25 s or 0.5 s span to be hit within 30 ms

typedef struct { edict_t *archer, *foe; float delay; } ardWorld_t;

/* Player 0's Rifleman facing player 1's Footman `dist` south (range 600), ReactionDelay set to `delay`. */
static ardWorld_t ard_begin(float dist, float delay) {
    ardWorld_t w;
    reset_entities(); setup_test_world(); level.time = 1000;
    w.delay = game.constants.reactionDelay, game.constants.reactionDelay = delay; /* restored by ard_end */
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman; /* "smart" sees an enemy */
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -dist * i);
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
    w.archer->s.angle = w.archer->facing = -M_PI / 2;
    w.archer->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u; /* its weapon slot, saved with it, not the fixture row's */
    w.foe->unit_state->attack1.type = ATK_NONE;
    return w;
}

static void ard_end(ardWorld_t const *w) { game.constants.reactionDelay = w->delay; reset_entities(); }

/* Run frames after an order given at `start` and say on which its first swing started (0: in the order call), -1 for
 * none; `moved` gets the first frame the archer left its place on, -1 when it never did. */
static int ard_swing_frame(ardWorld_t const *w, uint32_t seen, int *moved) {
    vec2_t const from = w->archer->s.origin2;
    *moved = -1;
    FOR_LOOP(f, ARD_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (*moved < 0 && Vector2_distance(&from, &w->archer->s.origin2) > 0.01f) *moved = (int)f;
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type == EVENT_PLAYER_UNIT_ATTACKED && e->source == w->archer) return (int)f;
        }
    }
    return -1;
}

/* The first frame whose tick ends at or after react_end, for an order given at `start`. */
static int ard_due_frame(edict_t const *archer, uint32_t start) {
    return (int)((archer->orders->react_end - start + FRAMETIME - 1) / FRAMETIME);
}

/* Each draw lies in [0, ReactionDelay], and over many orders they reach both ends: the stock 0.25 s and a non-stock
 * 0.5 s, so the span is the data's and not a constant. */
TEST(wc3_attack_reaction_delay, the_draw_spans_the_reaction_delay) {
    float const delays[] = { 0.25f, 0.5f };
    FOR_LOOP(d, 2) {
        ardWorld_t w = ard_begin(300.0f, delays[d]);
        uint32_t const span = (uint32_t)(delays[d] * 1000.0f), start = level.time;
        uint32_t lo = UINT32_MAX, hi = 0;
        G_SeedRandom(1511);
        FOR_LOOP(i, ARD_DRAWS) {
            T_ASSERT(unit_issueimmediateorder(w.archer, "stop")); /* a repeated Attack on its target is ignored (#1302) */
            T_ASSERT(unit_issuetargetorder(w.archer, "attack", w.foe));
            uint32_t const wait = w.archer->orders->react_end - start;
            lo = MIN(lo, wait), hi = MAX(hi, wait);
        }
        T_ASSERT(hi <= span);
        T_ASSERT(lo < 30u && hi > span - 30u);
        ard_end(&w);
    }
}

/* In range and facing: no swing in the order call or before react_end, the swing on the first tick at or after it,
 * and the unit stands, not walks, while it waits. */
TEST(wc3_attack_reaction_delay, the_swing_waits_for_the_draw) {
    ardWorld_t w = ard_begin(300.0f, 0.25f);
    uint32_t const start = level.time, seen = level.events.write;
    int moved, frame;
    G_SeedRandom(7);
    T_ASSERT(unit_issuetargetorder(w.archer, "attack", w.foe));
    T_ASSERT(w.archer->orders->react_end > start); /* this seed's draw is not the zero that swings in the call */
    T_STREQ(w.archer->currentmove->animation, "stand");
    frame = ard_swing_frame(&w, seen, &moved);
    T_EQ(frame, ard_due_frame(w.archer, start));
    T_ASSERT(frame > 0);
    ard_end(&w);
}

/* Out of range, the chase waits for the draw as well: the archer stays put until the tick of react_end. */
TEST(wc3_attack_reaction_delay, the_chase_waits_for_the_draw) {
    ardWorld_t w = ard_begin(900.0f, 0.25f);
    uint32_t const start = level.time;
    int moved;
    G_SeedRandom(17);
    T_ASSERT(unit_issuetargetorder(w.archer, "attack", w.foe));
    T_ASSERT(w.archer->orders->react_end - start > FRAMETIME); /* this seed's wait is more than one tick */
    ard_swing_frame(&w, level.events.write, &moved);
    T_EQ(moved, ard_due_frame(w.archer, start));
    ard_end(&w);
}

/* A right-click on an enemy waits as "attack" does (build/swingsmart probe). */
TEST(wc3_attack_reaction_delay, smart_on_an_enemy_waits) {
    ardWorld_t w = ard_begin(300.0f, 0.25f);
    uint32_t const start = level.time, seen = level.events.write;
    int moved;
    G_SeedRandom(13);
    T_ASSERT(unit_issuetargetorder(w.archer, "smart", w.foe));
    T_ASSERT(w.archer->orders->react_end > start);
    T_EQ(ard_swing_frame(&w, seen, &moved), ard_due_frame(w.archer, start));
    ard_end(&w);
}

/* An arrow's one-shot order (arrow-spell-events.j: CHANNEL at 0.00 s) draws nothing and swings in the call. */
TEST(wc3_attack_reaction_delay, an_arrow_order_swings_in_the_call) {
    ardWorld_t w = ard_begin(300.0f, 0.25f);
    uint32_t const seen = level.events.write;
    int moved;
    w.archer->unit_state->statuses[0] = MAKE(heroabilitystatus_t, .level = 1, .code = MAKEFOURCC('A','H','f','a'), .buff_flags = WC3_STATUS_BUFF_ONE_SHOT_ATTACK);
    T_ASSERT(unit_issuetargetorder(w.archer, "attack", w.foe));
    T_EQ(ard_swing_frame(&w, seen, &moved), 0);
    ard_end(&w);
}

/* A save during the wait keeps react_end and the wait move (save 229): the swing comes on the same tick. */
TEST(wc3_attack_reaction_delay, a_save_keeps_the_wait) {
    cstring_t const filename = Test_TempPath("wc3-attack-reaction-delay.bin");
    ardWorld_t w = ard_begin(300.0f, 0.25f);
    uint32_t const start = level.time;
    uint32_t index, due;
    int moved, frame;
    G_SeedRandom(17);
    T_ASSERT(unit_issuetargetorder(w.archer, "attack", w.foe));
    T_ASSERT(w.archer->orders->react_end > start);
    index = (uint32_t)(w.archer - g_edicts), due = w.archer->orders->react_end;
    T_ASSERT(WriteGame(filename));
    w.archer->orders->react_end = 0;
    T_ASSERT(ReadGame(filename));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman; /* map data, not saved */
    w.archer = g_edicts + index;
    T_EQ(w.archer->orders->react_end, due);
    T_STREQ(w.archer->currentmove->animation, "stand");
    frame = ard_swing_frame(&w, level.events.write, &moved);
    T_EQ(frame, ard_due_frame(w.archer, start));
    remove(filename);
    ard_end(&w);
}
#endif
