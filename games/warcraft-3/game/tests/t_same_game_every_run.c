#ifdef BZ_TESTS
/*
 * t_same_game_every_run.c - a direct launch plays the same game in every run (#2168). Three runs of one binary on
 * DotA 6.83c went apart at tick ~1322, the first creep fights: JASS draws came from the launch's fixed stream, but
 * damage dice, misses and reaction delays drew G_Rand, which G_InitGame seeds from the clock. The fight below runs
 * twice from two G_Rand states that stand for two clocks and must end in the same state hash (core/g_state_hash.c).
 */
#include "test.h"
#include "t_utils.h"
#include "../core/g_state_hash.h"

void setup_test_world(void);
void reset_entities(void);

#define SGR_FRAMES 60 // frames; six seconds: a dozen swings with dice each way

static cstring_t const sgr_script =
    "globals\n"
    "  unit g_sgr_a = null\n"
    "  unit g_sgr_b = null\n"
    "endglobals\n"
    "function sgr_order takes nothing returns nothing\n"
    "  call IssueTargetOrder(g_sgr_a, \"attack\", g_sgr_b)\n"
    "  call IssueTargetOrder(g_sgr_b, \"attack\", g_sgr_a)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set g_sgr_a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)\n"
    "  set g_sgr_b = CreateUnit(Player(1), 'hfoo', 0.0, -120.0, 90.0)\n"
    "endfunction\n";

/* The player's newest unit. */
static edict_t *sgr_unit(uint32_t player) {
    edict_t *found = NULL;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.player == player) found = &g_edicts[i];
    return found;
}

/* A direct launch of a two-player map whose process started from G_Rand state `clock`, then two Footmen fight
 * with 2d6 dice and a random reaction delay; the state hash after SGR_FRAMES frames. The fixture's Footman has no
 * weapon row, target type or collision, so the test gives them. */
static uint64_t sgr_play(uint32_t clock) {
    float const delay = game.constants.reactionDelay;
    mapInfo_t *info;
    uint64_t hash;
    G_SeedRandom(clock);
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    info->flags = 0;
    FOR_LOOP(i, 2) info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    G_ResolveMapPlayers(info);
    G_GameOptionsInitMap(info);
    level.time = 1000;
    level.started = level.scriptsStarted = true;
    memset(level.alliances, 0, sizeof(level.alliances));
    game.constants.reactionDelay = 0.25f;
    T_ASSERT(run_test_jass(sgr_script));
    FOR_LOOP(p, 2) {
        edict_t *u = sgr_unit(p);
        T_ASSERT(u != NULL);
        if (!u) return 0;
        u->targtype = TARG_GROUND, u->collision = 16.0f, u->health.value = u->health.max_value = 400.0f;
        u->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 4, .numberOfDice = 2, .sidesPerDie = 6, .cooldown = 1.0f, .damagePoint = 0.3f, .backswingPoint = 0.3f, .range = 200.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
        u->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    }
    jass_callbyname(level.vm, "sgr_order", false);
    FOR_LOOP(f, SGR_FRAMES) {
        level.time += FRAMETIME;
        G_RunFrame();
    }
    T_ASSERT(sgr_unit(0)->health.value < 400.0f); /* the fight drew dice */
    hash = G_StateHashWorld();
    game.constants.reactionDelay = delay;
    level.started = level.scriptsStarted = false;
    return hash;
}

TEST(wc3_same_game_every_run, a_direct_launch_fights_the_same_whatever_the_clock) {
    uint64_t const first = sgr_play(1), second = sgr_play(0x5eed1e55u);
    T_EQ(first, second);
}

static cstring_t sgr_seed; /* what `+set wc3_seed` gave the run */
static double sgr_clock; // milliseconds; the process clock G_RunSeed reads

static cstring_t sgr_cvar(cstring_t name, cstring_t fallback) { return strcmp(name, "wc3_seed") ? fallback : sgr_seed; }
static double sgr_now(void) { return sgr_clock; }

/* A lobby game takes its seed from the clock. tools/oww_match.py names one, so that each game differs and any of them
 * can be played again (#2139). */
TEST(wc3_same_game_every_run, a_run_starts_from_the_seed_it_is_given) {
    cstring_t (*cvar)(cstring_t, cstring_t) = gi.CvarString;
    double (*clock)(void) = gi.MonotonicMilliseconds;
    gi.CvarString = sgr_cvar, gi.MonotonicMilliseconds = sgr_now;
    sgr_seed = "4000000007";
    T_EQ(G_RunSeed(), 4000000007u);
    sgr_seed = "0";
    T_EQ(G_RunSeed(), 0u);
    sgr_seed = "";
    sgr_clock = 0.0;
    uint32_t const first = G_RunSeed();
    sgr_clock = 1048576.0; /* a bit the seconds that pass between the two calls do not reach */
    T_NE(G_RunSeed(), first);
    gi.CvarString = cvar, gi.MonotonicMilliseconds = clock;
}
#endif
