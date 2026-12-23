#ifdef BZ_TESTS

/* #1621: when an outnumbered attack captain turns home, in a real fight. 1.29.2, measured on the Plunder Isle walkback kit
 * (docs/games/warcraft-3/player-ai-captain-measured.md): a computer's four Footmen sent with CaptainAttack at
 * Footmen standing at the goal turned home at the first hit against 8, 12 and 16, and against 6 with two Murlocs near by.
 * Against 4, 5 and 6 they turned mid-fight once losses had made them weak, against 1 and 3 never. The rule itself, one
 * scene at a time: t_captain_odds.c. */

#include "test.h"
#include "t_captain_fixture.h"

#define CR_CREEP_GAP 1000.0f // distance; Plunder Isle's idle Murlocs stood 1080 to 1320 from the fight, past acquiring it
#define CR_FRAMES 600 // frames; 60 s, past 1.29.2's mid-fight retreat against five 25 s after the first hit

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
 * `creeps` idle Neutral Hostile units of level 1 standing CR_CREEP_GAP north of the goal. */
static crResult_t cr_fight(int foes, int creeps) {
    static UnitBalance_t const murloc = { .speed = 270, .level = 1 };
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    crResult_t result = { .after_hit = -1 };
    int first_hit = -1;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, foes) capt_unit(CAPT_GOAL + 40.0f * (i % 4), -60.0f + 40.0f * (i / 4), CAPT_FOE);
    FOR_LOOP(i, creeps)
        capt_unit(CAPT_GOAL + 40.0f * i, CR_CREEP_GAP, PLAYER_NEUTRAL_AGGRESSIVE)->data.UnitBalance = &murloc;
    capt_attack();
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

/* Against twelve Footmen (three times its own) the captain turns home at the first hit one of its Footmen
 * takes, not when they pick their targets (1.29.2: attack order at 7.51 s, hit and turn at 8.31 s), to the home the
 * script gave it before InitAssault. */
TEST(wc3_captain_retreat, outnumbered_three_to_one_turns_home) {
    crResult_t result = cr_fight(12, 0);
    T_ASSERT(result.after_hit >= 0 && result.after_hit <= 1);
    T_ASSERT(result.home);
}

/* Against six, and against five with two idle creeps near by, it fights on at first and turns home once losses have made
 * it weak (1.29.2 against five: 25 s in). */
TEST(wc3_captain_retreat, five_and_six_turn_home_mid_fight) {
    FOR_LOOP(i, 3) {
        crResult_t result = cr_fight(i ? 5 : 6, i == 2 ? 2 : 0);
        T_ASSERT(result.after_hit > 50);
        T_ASSERT(result.left > 1);
    }
}

/* Idle creeps near the fight count: with two Murlocs about 1000 away from it 1.29.2 turned at the first hit against six.
 * Ours left them out, and six alone turned it. */
TEST(wc3_captain_retreat, idle_creeps_near_the_fight_count) {
    crResult_t result = cr_fight(6, 2);
    T_ASSERT(result.after_hit >= 0 && result.after_hit <= 1);
}

/* Against three Footmen it fights on until none is left. */
TEST(wc3_captain_retreat, outnumbering_its_foe_fights_on) {
    crResult_t result = cr_fight(3, 0);
    T_ASSERT(result.after_hit > 50);
    T_EQ(result.left, 0);
}
#endif
