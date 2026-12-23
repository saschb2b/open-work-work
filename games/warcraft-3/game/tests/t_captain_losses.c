#ifdef BZ_TESTS

/* #3390: a computer's attack captain when its group loses somebody. 1.29.2 asks at each loss whether the group gives up
 * (0xacd509), recorded with ai-captain-losses.j (docs/games/warcraft-3/player-ai-captain-measured.md, "Group retreat"): away
 * from its home one that flees runs there once fewer than three fighters are left, and with nobody left the captain is at
 * home at once. Ours asked only when the captain's own enemy was lost, so the last two of a wave went on to the enemy's
 * base and their captain walked there alone. */

#include "test.h"
#include "t_captain_fixture.h"

#define CLO_GOAL 1200.0f // distance; a goal 2400 from the home
#define CLO_AWAY 4500 // ms; the march is about 1200 from its home then, as in the probe
#define CLO_NEAR 1500 // ms; and here 400, while CaptainIsHome is still true
#define CLO_NEW (CAPT_BASE + 1400.0f) // distance; the other home of a captain at rest, as far as the probe's

static edict_t *clo_member(uint32_t i) { return capt_captain()->units[i]; }

/* The captain of `count`, so long after it was sent out. */
static player_t *clo_march(int count, bool flees, uint32_t ms) {
    player_t *player = capt_camp(count);
    if (!flees) level.bots[CAPT_BOT].flags &= ~BOT_GROUPS_FLEE;
    G_BotCaptainAttack(player, CLO_GOAL, 0);
    capt_run(ms);
    return player;
}

/* The last ones of the group die in one tick. */
static void clo_kill(int count) {
    FOR_LOOP(i, count) T_Damage(clo_member(ARRAY_COUNT(capt_captain()->units) - 1), NULL, CAPT_LIFE);
}

/* Whether everybody left got this order last. */
static bool clo_all_issued(cstring_t order, float x, float y) {
    FOR_EACH_ARRAY(edict_t *const, member, capt_captain()->units) if (!capt_issued(*member, order, x, y)) return false;
    return !IS_ARRAY_EMPTY(capt_captain()->units);
}

TEST(wc3_captain_losses, too_few_for_a_fight_run_home) {
    static struct { int group, lost; bool flees, home; } const cases[] = {
        { 3, 1, true, true },
        { 4, 1, true, false },
        { 4, 2, true, true },
        { 3, 1, false, false },
        { 3, 2, false, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        player_t *player = clo_march(cases[i].group, cases[i].flees, CLO_AWAY);
        T_STREQ(capt_answers(), "---");
        clo_kill(cases[i].lost);
        T_EQ(G_BotCaptainRetreating(player), cases[i].home);
        T_ASSERT(cases[i].home ? clo_all_issued("move", CAPT_BASE, 0) : clo_all_issued("AImove", CLO_GOAL, 0));
        T_ASSERT(capt_tells(cases[i].home ? "--R HGR HG-" : "--- -G- --- HG-", 20000));
    }
}

/* A caster does not count for a melee script here either, and a group that is all casters goes home with its next loss. */
TEST(wc3_captain_losses, casters_alone_run_home) {
    FOR_LOOP(melee, 2) {
        player_t *player = clo_march(4, true, CLO_AWAY);
        level.bots[CAPT_BOT].threat.melee = melee;
        FOR_LOOP(n, 3) clo_member(n)->mana.value = clo_member(n)->mana.max_value = 200;
        clo_kill(1);
        T_EQ(G_BotCaptainRetreating(player), melee);
    }
}

/* One that is taken off the map or goes over to another player is lost as a dead one is, and one that the script releases
 * is not (scenes 7 to 9). */
TEST(wc3_captain_losses, a_released_one_is_no_loss) {
    FOR_LOOP(way, 3) {
        player_t *player = clo_march(3, true, CLO_AWAY);
        edict_t *unit = clo_member(2);
        if (way == 0) G_DeferScriptUnitRemoval(unit);
        else if (way == 1) G_SetUnitPlayer(unit, PLAYER_NEUTRAL_PASSIVE);
        else G_BotRemoveGuardPosition(unit);
        capt_frame();
        T_EQ(G_BotCaptainGroupSize(player), 2u);
        T_EQ(G_BotCaptainRetreating(player), way < 2);
        T_ASSERT(way < 2 ? clo_all_issued("move", CAPT_BASE, 0) : clo_all_issued("AImove", CLO_GOAL, 0));
    }
}

/* Its enemy goes over to a friend: the captain has lost him and goes on, as if he had been removed (0xad7fb0). Ours stood
 * beside him until its patience was at an end. */
TEST(wc3_captain_losses, an_enemy_that_changes_sides_is_let_go) {
    player_t *player = capt_camp(3);
    edict_t *foe = capt_idler(CAPT_BASE + 1200, 0);
    G_BotCaptainAttack(player, CLO_GOAL, 0);
    capt_run(CLO_AWAY);
    T_EQ(capt_captain()->foe, foe);
    G_SetUnitPlayer(foe, CAPT_BOT);
    capt_frame();
    T_NULL(capt_captain()->foe);
    T_ASSERT(clo_all_issued("AImove", CLO_GOAL, 0));
    T_STREQ(capt_answers(), "---");
}

/* Without anybody the captain is at home in that instant, whether its groups flee or not. */
TEST(wc3_captain_losses, the_captain_of_nobody_is_home_at_once) {
    FOR_LOOP(flees, 2) {
        clo_march(3, flees, CLO_AWAY);
        clo_kill(3);
        T_STREQ(capt_answers(), "HG-");
        T_ASSERT(capt_tells("HG-", 5000));
    }
}

/* Near its home nothing changes: 1.29.2's captain went on 474 from there when its last one died (ai-captain-place.j,
 * scene 5). */
TEST(wc3_captain_losses, near_its_home_it_goes_on) {
    clo_march(3, true, CLO_NEAR);
    T_STREQ(capt_answers(), "H--");
    clo_kill(1);
    T_ASSERT(capt_tells("H-- ---", 4000));
    clo_march(3, true, CLO_NEAR);
    clo_kill(3);
    T_ASSERT(capt_tells("H-- --- -G- HG-", 12000));
}

/* A group at rest away from the home it was given since counts as away. */
TEST(wc3_captain_losses, at_rest_away_from_a_new_home_it_runs_there) {
    static struct { int lost; cstring_t told; } const cases[] = {
        { 1, "--R HGR HG-" },
        { 3, "HG-" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        player_t *player = capt_camp(3);
        capt_run(1000);
        G_BotSetCaptainHome(player, 3, CLO_NEW, 0);
        capt_run(2000);
        T_STREQ(capt_answers(), "-G-");
        clo_kill(cases[i].lost);
        T_ASSERT(capt_tells(cases[i].told, 9000));
    }
}

/* Two left in the middle of a fight leave it, though their enemy lives. */
TEST(wc3_captain_losses, too_few_leave_their_fight) {
    FOR_LOOP(flees, 2) {
        player_t *player = capt_camp(3);
        edict_t *foe = capt_idler(CAPT_BASE + 1200, 0);
        if (!flees) level.bots[CAPT_BOT].flags &= ~BOT_GROUPS_FLEE;
        G_BotCaptainAttack(player, CLO_GOAL, 0);
        capt_run(CLO_AWAY);
        T_EQ(capt_captain()->foe, foe);
        clo_kill(1);
        T_EQ(capt_captain()->foe, flees ? NULL : foe);
        T_EQ(G_BotCaptainRetreating(player), flees);
        T_EQ(clo_all_issued("move", CAPT_BASE, 0), flees);
    }
}

/* Nor does anybody stay whose last one that could hit their enemy is dead: a Gryphon Rider above Footmen (0xad2bd0). */
TEST(wc3_captain_losses, nobody_stays_under_an_enemy_out_of_reach) {
    FOR_LOOP(shot, 2) {
        player_t *player = capt_camp(5);
        edict_t *foe = capt_idler(CAPT_BASE + 1200, 0);
        level.bots[CAPT_BOT].flags &= ~BOT_GROUPS_FLEE;
        foe->targtype = TARG_AIR;
        for (uint32_t i = shot ? 3 : 4; i < 5; i++) {
            clo_member(i)->unit_state->attack1.targetsAllowed |= WC3_TARGET_FLAG_AIR;
            clo_member(i)->unit_state->attack1.range = 400;
        }
        G_BotCaptainAttack(player, CLO_GOAL, 0);
        capt_run(CLO_AWAY);
        T_EQ(capt_captain()->foe, foe);
        clo_kill(1);
        T_EQ(G_BotCaptainRetreating(player), !shot);
        T_EQ(capt_captain()->foe, shot ? foe : NULL);
    }
}
#endif
