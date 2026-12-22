#ifdef BZ_TESTS

/* #1621: when an outnumbered attack captain turns home. 1.29.2, measured on the Plunder Isle walkback kit
 * (docs/games/warcraft-3/player-ai-captain-measured.md): a computer's four Footmen sent with CaptainAttack at
 * Footmen standing at the goal turned home at the first hit against 6, 8, 12 and 16 (enemy life 1.5 times their own
 * and more), fought on against 1, 3, 4 and 5, and turned home mid-fight once losses tipped the sums to 1.5. */

#include "test.h"
#include "t_captain_fixture.h"

#define CR_CREEP_GAP 1000.0f // distance; Plunder Isle's idle Murlocs stood 1080 to 1320 from the fight, past acquiring it
#define CR_FRAMES 600 // frames; 60 s, past 1.29.2's mid-fight retreat against five 25 s after the first hit
#define CR_COOLDOWN 5000 // ms; past the first blows, 2 to 3 s after CaptainAttack

/* What one fight showed: the frames from the first hit one of its Footmen took to the captain's turn home (-1 when it
 * fought on, -2 when it turned before any hit), the enemies left then (none after a fight it won, which 1.29.2's
 * captain leaves with CaptainRetreating true as well), and whether it sent every living Footman to its home then. */
typedef struct {
    int after_hit, left;
    bool home;
} crResult_t;

static bool cr_hit(botCaptain_t const *captain) {
    FOR_EACH_ARRAY(edict_t *, member, captain->units)
        if ((*member)->health.value < CAPT_LIFE) return true;
    return false;
}

/* Four computer Footmen sent at `foes` enemy Footmen in the stock script's order: home first, then the assault, with
 * `creeps` idle Neutral Hostile Footmen standing CR_CREEP_GAP north of the goal. All but `strikers` of the computer's
 * have just struck, so that they strike no blow of the fight's first seconds. */
static crResult_t cr_fight(int foes, int creeps, uint32_t strikers) {
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    crResult_t result = { .after_hit = -1 };
    int first_hit = -1;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, foes) capt_unit(CAPT_GOAL + 40.0f * (i % 4), -60.0f + 40.0f * (i / 4), CAPT_FOE);
    FOR_LOOP(i, creeps) capt_unit(CAPT_GOAL + 40.0f * i, CR_CREEP_GAP, PLAYER_NEUTRAL_AGGRESSIVE);
    capt_attack();
    for (uint32_t i = strikers; i < ARRAY_COUNT(captain->units); i++)
        captain->units[i]->unit_state->attack_cooldown_end_time = level.time + CR_COOLDOWN;
    FOR_LOOP(frame, CR_FRAMES) {
        capt_frame();
        if (first_hit < 0 && cr_hit(captain)) first_hit = frame;
        if (captain->state != BOT_CAPTAIN_RETREATING) continue;
        result.after_hit = first_hit < 0 ? -2 : frame - first_hit;
        FILTER_EDICTS(ent, ent->s.player == CAPT_FOE && G_BotUnitAlive(ent) && (ent->svflags & SVF_MONSTER)) result.left++;
        result.home = true;
        FOR_EACH_ARRAY(edict_t *, member, captain->units)
            if (G_BotUnitAlive(*member)) result.home &= capt_issued(*member, "move", CAPT_HOME, 0);
        return result;
    }
    return result;
}

/* Against twelve Footmen (enemy life three times its own) the captain turns home at the first hit one of its Footmen
 * takes, not when they pick their targets (1.29.2: attack order at 7.51 s, hit and turn at 8.31 s), to the home the
 * script gave it before InitAssault. */
TEST(wc3_captain_retreat, outnumbered_three_to_one_turns_home) {
    crResult_t result = cr_fight(12, 0, 4);
    T_ASSERT(result.after_hit >= 0 && result.after_hit <= 1);
    T_ASSERT(result.home);
}

/* Against six (enemy life exactly 1.5 times its own) the first hit taken tips the sums (1.29.2: in that tick, 1668 life
 * against 2508 after one blow each). A second blow of its own first would not: 1668 against 2496. */
TEST(wc3_captain_retreat, even_odds_and_a_half_turn_home_at_the_first_hit) {
    crResult_t result = cr_fight(6, 0, 1);
    T_ASSERT(result.after_hit >= 0 && result.after_hit <= 1);
}

/* Against five it fights on at first and turns home once losses tip the sums (1.29.2: 831 vs 1374 life, 25 s in). */
TEST(wc3_captain_retreat, five_turn_home_mid_fight) {
    crResult_t result = cr_fight(5, 0, 4);
    T_ASSERT(result.after_hit > 50);
    T_ASSERT(result.left > 1);
}

/* Two idle creeps near the fight do not count: against five with two Murlocs about 1000 away 1.29.2 fought on at
 * the first hits, where counting them would have tipped the sums. */
TEST(wc3_captain_retreat, idle_creeps_near_the_fight_do_not_count) {
    crResult_t result = cr_fight(5, 2, 4);
    T_ASSERT(result.after_hit > 50);
    T_ASSERT(result.left > 1);
}

/* Against three Footmen it fights on until none is left. */
TEST(wc3_captain_retreat, outnumbering_its_foe_fights_on) {
    crResult_t result = cr_fight(3, 0, 4);
    T_ASSERT(result.after_hit > 50);
    T_EQ(result.left, 0);
}
#endif
