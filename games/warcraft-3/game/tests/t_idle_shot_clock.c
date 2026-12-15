#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"
#include "../skills/s_hit_clock.h"

/* idle-clock.j, facing a paused Footman. Check the deadline before the normal entity pass. */
static edict_t *isc_begin(float delay) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    edict_t *u = boulder_unit("hsor", 0, 0), *foe = boulder_unit("hfoo", 1, 200);
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    u->facing = u->s.angle = 0;
    u->unit_state->attack1.range = 600;
    u->unit_state->attack1.weapon = WPN_MISSILE;
    u->unit_state->attack1.projectile.speed = 900;
    float const saved = game.constants.reactionDelay;
    game.constants.reactionDelay = delay;
    G_SeedRandom(7);
    G_UnitAcquire(u);
    game.constants.reactionDelay = saved;
    T_ASSERT(u->goalentity == foe);
    T_EQ(u->unit_state->attack_hit_time, 0);
    return u;
}

static void isc_tick(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunTimers();
}

static void isc_shot(float delay, uint32_t at) {
    edict_t *u = isc_begin(delay);
    while (level.time + FRAMETIME < at) {
        isc_tick();
        G_RunEntities();
        T_EQ(u->unit_state->attack_hit_time, 0);
    }
    isc_tick();
    T_EQ(u->unit_state->attack_hit_time, at + 300);
    T_EQ(u->unit_state->attack_cooldown_end_time, at + 1500);
    G_RunEntities();
    T_FEQ(u->wait, (at + 300 - level.time) / 1000.0f, 0.001f);
}

TEST(wc3_idle_shot_clock, zero_draw) { isc_shot(0, 1020); }
TEST(wc3_idle_shot_clock, draw_ends_at_1247) { isc_shot(0.25f, 1260); }

TEST(wc3_idle_shot_clock, cooldown_later_in_the_same_frame) {
    edict_t *u = isc_begin(0);
    u->unit_state->attack_cooldown_end_time = 1080;
    isc_tick();
    T_EQ(u->unit_state->attack_hit_time, 0);
    G_RunEntities();
    T_EQ(u->unit_state->attack_hit_time, 1400);
}

TEST(wc3_idle_shot_clock, timer_observes_attack_between_callbacks) {
    isc_begin(0);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer clock = CreateTimer()\n"
        "  integer at = 0\n"
        "  integer before = -1\n"
        "  integer after = -1\n"
        "endglobals\n"
        "function swing takes nothing returns nothing\n"
        "  set at = R2I(TimerGetElapsed(clock) * 1000.0 + 0.5)\n"
        "endfunction\n"
        "function early takes nothing returns nothing\n"
        "  set before = at\n"
        "endfunction\n"
        "function late takes nothing returns nothing\n"
        "  set after = at\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)\n"
        "  call TriggerAddAction(t, function swing)\n"
        "  call TimerStart(clock, 1.0, false, null)\n"
        "  call TimerStart(CreateTimer(), 0.019, false, function early)\n"
        "  call TimerStart(CreateTimer(), 0.021, false, function late)\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(before == 0 and after == 20, \"swing at 20 ms\")\n"
        "endfunction\n"));
    isc_tick();
    jass_callbyname(level.vm, "verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_idle_shot_clock, paused_before_dispatch) {
    edict_t *u = isc_begin(0);
    level.time += FRAMETIME;
    S_CollectFrameHits();
    uint64_t left;
    T_ASSERT(S_NextFrameHit(&left));
    G_SetUnitFlag(u, UNIT_FLAG_PAUSED, true);
    if (S_NextFrameHit(&left)) S_RunFrameHit();
    G_RunEntities();
    T_EQ(u->unit_state->attack_hit_time, 0);
}

TEST(wc3_idle_shot_clock, redirected_before_dispatch) {
    edict_t *u = isc_begin(0);
    level.time += FRAMETIME;
    S_CollectFrameHits();
    uint64_t left;
    T_ASSERT(S_NextFrameHit(&left));
    edict_t *other = boulder_unit("hfoo", 1, 300);
    T_ASSERT(unit_issuetargetorder(u, "attack", other));
    T_EQ(u->unit_state->attack_hit_time, level.time + 300);
    if (S_NextFrameHit(&left)) S_RunFrameHit();
    T_ASSERT(u->goalentity == other);
    T_EQ(u->unit_state->attack_hit_time, level.time + 300);
}

TEST(wc3_idle_shot_clock, repeated_attack_move_replaces_idle_scan) {
    edict_t *u = isc_begin(0);
    vec2_t const goal = { 800, 0 };
    FOR_LOOP(i, 2) T_ASSERT(unit_issueorder(u, "attack", &goal));
    T_EQ(u->unit_state->attack_hit_time, level.time + 300);
    isc_tick();
    T_EQ(u->unit_state->attack_hit_time, level.time - FRAMETIME + 300);
    T_NOT_NULL(u->orders->attackmove_waypoint);
}
#endif
