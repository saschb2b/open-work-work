#ifdef BZ_TESTS

/* #1622: an attack captain walks home when its goal is cleared. 1.29.2, measured on the Plunder Isle walkback kit
 * (docs/games/warcraft-3/player-ai-captain-measured.md, "Home after a cleared goal"): four Footmen of a computer
 * sent once with CaptainAttack at 1, 3 and 4 Footmen were ordered to move to the captain's home in the frame the
 * last enemy at the goal died, though the script never called CaptainGoHome. */

#include "test.h"
#include "t_captain_fixture.h"

#define CGC_FRAMES 600 // frames; 60 s, past the four Footmen killing three
#define CGC_WEAK 30.0f // hit points; a foe that dies to the first blows, so the fight ends early
#define CGC_AFTER 30 // frames; 3 s after the last kill, past the killers' backswing
#define CGC_WALKED 400.0f // distance; how far west of its spot at the kill each member is by then (270 a second)

/* Whether the captain's first member walked home in the frame the last of `foes` Footmen of CGC_WEAK life died, and
 * all four kept walking for CGC_AFTER frames;
 * *early is whether it already walked home in the frame of an earlier kill. */
static bool cgc_home_at_last_kill(int foes, bool *early) {
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    edict_t *foe[4];
    int alive = foes;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, foes) foe[i] = capt_unit(CAPT_GOAL + 120.0f * i, 0, CAPT_FOE), foe[i]->health.value = CGC_WEAK;
    capt_attack();
    *early = false;
    FOR_LOOP(frame, CGC_FRAMES) {
        int left = 0;
        capt_frame();
        FOR_LOOP(i, foes) left += foe[i]->health.value > 0;
        if (left == alive) continue;
        edict_t *member = captain->units[0];
        bool home = member->currentmove && member->currentmove->proc == CAbilityMove && member->goalentity &&
            fabsf(member->goalentity->s.origin2.x - CAPT_HOME) < 1.0f;
        alive = left;
        if (left == 0) {
            float x[4];
            FOR_LOOP(i, 4) x[i] = captain->units[i]->s.origin.x;
            FOR_LOOP(i, CGC_AFTER) capt_frame();
            FOR_LOOP(i, 4) home &= captain->units[i]->s.origin.x < x[i] - CGC_WALKED;
            return home;
        }
        *early |= home;
    }
    return false;
}

/* The last enemy's death sends the group home in that frame. */
TEST(wc3_captain_goal_cleared, last_kill_sends_the_group_home) {
    bool early;
    T_ASSERT(cgc_home_at_last_kill(1, &early));
}

/* With enemies left after a kill it stays; the last kill sends it home. */
TEST(wc3_captain_goal_cleared, a_kill_with_enemies_left_keeps_fighting) {
    bool early;
    T_ASSERT(cgc_home_at_last_kill(3, &early));
    T_ASSERT(!early);
}
#endif
