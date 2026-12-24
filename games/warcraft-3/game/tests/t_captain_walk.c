#ifdef BZ_TESTS

/* #2139: a computer's attack captain walks the map by itself, and CaptainIsHome, CaptainAtGoal and CaptainRetreating
 * tell its script where it is. 1.29.2, measured on Plunder Isle with the ai-captain probes
 * (docs/games/warcraft-3/player-ai-captain-walk.md). Ours asked where its units were: one without units was never home,
 * and AMAI, which ends a retreat only once its captain is home, stayed in its first one for the rest of the game.
 * The answers read (H)ome, at the (G)oal, (R)etreating, in the order the script gets them. */

#include "test.h"
#include "t_captain_fixture.h"

#define CWK_WEAK 30.0f // hit points; a foe that dies to the group's first blows
#define CWK_FAR 1200.0f // distance; a goal 2400 from the home, past everything the captain does near it
#define CWK_LONG 30000 // ms; past the longest of these marches and the way back

/* An enemy that stands where it is until it is hit. */
static edict_t *cwk_foe(float x, float y, float life) {
    edict_t *foe = capt_unit(x, y, CAPT_FOE);
    foe->health.value = life;
    foe->runtime.acquisition_range = 0;
    return foe;
}

static botCaptain_t *cwk_captain(void) { return level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK; }

/* Runs until the captain retreats. */
static bool cwk_retreats(void) {
    FOR_LOOP(i, CWK_LONG / FRAMETIME) {
        if (G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps)) return true;
        capt_frame();
    }
    return false;
}

TEST(wc3_captain_walk, an_empty_captain_is_home_and_at_its_goal) {
    capt_camp(0);
    T_STREQ(capt_answers(), "HG-");
}

/* Without a group it leaves, is home for the first 700, gets to its goal and is home again in that instant. */
TEST(wc3_captain_walk, sent_without_units_it_walks_there_and_is_home_again) {
    player_t *player = capt_camp(0);
    G_BotCaptainAttack(player, CWK_FAR, 0);
    T_ASSERT(capt_tells("H-- ---", 4000));
    T_ASSERT(capt_tells("-G- HG-", 4000));
}

TEST(wc3_captain_walk, a_group_that_meets_nobody_walks_home_and_does_not_retreat) {
    player_t *player = capt_camp(4);
    G_BotCaptainAttack(player, 0, 0);
    T_ASSERT(capt_tells("H-- --- -G- ---", 4800));
    T_ASSERT(capt_all_ordered("move"));
    T_ASSERT(capt_tells("--- HG-", 5000));
    T_ASSERT(Vector2_distance(&cwk_captain()->units[0]->s.origin2, &MAKE(vec2_t, CAPT_BASE, 0)) < 200);
}

/* Its script's SleepUntilAtGoal waits for the captain, whoever is left: 1.29.2's walked on from 477 from its home when its
 * three Footmen were released there and when they were killed (ai-captain-place.j, scenes 3 and 5). Farther out the death of
 * the last one ends its march (t_captain_losses.c). */
TEST(wc3_captain_walk, it_walks_on_when_its_group_dies_or_is_released) {
    static struct { int32_t dead; uint32_t after; cstring_t told; } const cases[] = {
        { 4, 1700, "H-- --- -G- HG-" },
        { 2, 1700, "H-- --- -G- HG-" },
        { 0, 3000, "--- -G- HG-" },
    };
    FOR_LOOP(n, sizeof(cases) / sizeof(*cases)) {
        edict_t *unit[4];
        player_t *player = capt_camp(4);
        FOR_LOOP(i, 4) unit[i] = cwk_captain()->units[i];
        G_BotCaptainAttack(player, CWK_FAR, 0);
        capt_run(cases[n].after);
        FOR_LOOP(i, cases[n].dead) T_Damage(unit[i], NULL, CAPT_LIFE);
        for (int32_t i = cases[n].dead; i < 4; i++) G_BotRemoveGuardPosition(unit[i]);
        T_EQ(G_BotCaptainGroupSize(player), 0u);
        T_ASSERT(capt_tells(cases[n].told, 9000));
    }
}

TEST(wc3_captain_walk, called_home_without_units_it_is_there_at_once) {
    player_t *player = capt_camp(0);
    G_BotCaptainAttack(player, CWK_FAR, 0);
    capt_run(3000);
    G_BotCaptainGoHome(player);
    T_STREQ(capt_answers(), "HG-");
}

/* CaptainGoHome turns a group round on the way, and changes nothing near the home, on the way out too. */
TEST(wc3_captain_walk, go_home_counts_only_away_from_home) {
    player_t *player = capt_camp(4);
    G_BotCaptainAttack(player, CWK_FAR, 0);
    capt_run(1000);
    G_BotCaptainGoHome(player);
    T_STREQ(capt_answers(), "H--");
    T_ASSERT(capt_all_ordered("AImove"));
    capt_run(2500);
    G_BotCaptainGoHome(player);
    T_ASSERT(capt_all_ordered("move"));
    T_ASSERT(capt_tells("--- HG-", 3000));
}

/* The last enemy's death: it runs ahead of its Footmen and retreats until it stands at home. */
TEST(wc3_captain_walk, it_retreats_after_its_last_kill_until_it_is_home) {
    player_t *player = capt_camp(4);
    cwk_foe(0, 0, CWK_WEAK);
    G_BotCaptainAttack(player, 0, 0);
    T_ASSERT(cwk_retreats());
    G_BotCaptainGoHome(player);
    T_ASSERT(capt_tells("--R HGR HG-", 1200));
    T_ASSERT(Vector2_distance(&cwk_captain()->units[0]->s.origin2, &MAKE(vec2_t, CAPT_BASE, 0)) > 700);
}

/* AttackMoveKill, CaptainAttack (AttackMoveXY too) and SuicidePlayer each end the retreat and take the group along. */
TEST(wc3_captain_walk, every_attack_order_calls_a_retreating_captain_back) {
    FOR_LOOP(i, 3) {
        player_t *player = capt_camp(4);
        cwk_foe(0, 0, CWK_WEAK);
        edict_t *next = cwk_foe(CWK_FAR, 800, CAPT_LIFE);
        G_BotCaptainAttack(player, 0, 0);
        T_ASSERT(cwk_retreats());
        if (i == 0) G_BotAttackMoveKill(player, next);
        else if (i == 1) G_BotCaptainAttack(player, CWK_FAR, 800);
        else T_ASSERT(G_BotSuicidePlayer(player, CAPT_FOE, false));
        T_STREQ(capt_answers(), "---");
        T_ASSERT(capt_all_ordered("AImove"));
    }
}

/* A guard on the way is all a CaptainAttack finds to fight, so its death turns the group. AttackMoveKill goes on. */
TEST(wc3_captain_walk, only_attack_move_kill_goes_on_past_a_dead_guard) {
    player_t *player = capt_camp(4);
    cwk_foe(0, 0, CWK_WEAK);
    G_BotCaptainAttack(player, CWK_FAR, 0);
    T_ASSERT(capt_tells("H-- --- --R HGR HG-", 15000));
    player = capt_camp(4);
    cwk_foe(0, 0, CWK_WEAK);
    G_BotAttackMoveKill(player, cwk_foe(CWK_FAR, 0, CAPT_LIFE));
    T_ASSERT(capt_tells("H-- --- -G- --R HGR HG-", CWK_LONG));
}

/* Its target gone, one without a group is home at once, and one with a group walks to where the target was. */
TEST(wc3_captain_walk, a_target_that_dies_on_the_way_ends_only_an_empty_captains_march) {
    edict_t *foe;
    player_t *player = capt_camp(0);
    G_BotAttackMoveKill(player, foe = cwk_foe(CWK_FAR, 0, CAPT_LIFE));
    capt_run(2000);
    T_STREQ(capt_answers(), "---");
    T_Damage(foe, NULL, CAPT_LIFE);
    capt_run(FRAMETIME);
    T_STREQ(capt_answers(), "HG-");
    player = capt_camp(4);
    G_BotAttackMoveKill(player, foe = cwk_foe(CWK_FAR, 0, CAPT_LIFE));
    capt_run(3000);
    T_Damage(foe, NULL, CAPT_LIFE);
    T_ASSERT(capt_tells("--- -G- --- HG-", CWK_LONG));
}

/* It stays at a target nobody can hurt, and goes after one that has walked off since. */
TEST(wc3_captain_walk, it_waits_at_a_living_target_and_follows_it) {
    player_t *player = capt_camp(4);
    edict_t *foe = cwk_foe(0, 0, CAPT_LIFE);
    G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, true);
    G_BotAttackMoveKill(player, foe);
    T_ASSERT(capt_tells("H-- --- -G-", 20000));
    player = capt_camp(4);
    foe = cwk_foe(0, 0, CAPT_LIFE);
    G_BotAttackMoveKill(player, foe);
    foe->s.origin2 = MAKE(vec2_t, 600, 1000);
    gi.LinkEntity(foe);
    T_ASSERT(capt_tells("H-- --- -G- --- -G-", 11000));
    T_ASSERT(Vector2_distance(&cwk_captain()->units[0]->s.origin2, &foe->s.origin2) < 300);
}

/* Teleported, it stays at rest where it is put, and walks on from there when it is out. */
TEST(wc3_captain_walk, teleported_it_rests_or_walks_on_from_there) {
    player_t *player = capt_camp(0);
    G_BotTeleportCaptain(player, 0, 0);
    T_ASSERT(capt_tells("---", 3000));
    G_BotCaptainAttack(player, CWK_FAR, 0);
    capt_run(500);
    G_BotTeleportCaptain(player, CWK_FAR - 250, 0);
    T_STREQ(capt_answers(), "-G-");
    T_ASSERT(capt_tells("HG-", 500));
}

/* SetCaptainHome names the place and moves nobody (t_captain_home.c has those it does move). */
TEST(wc3_captain_walk, a_new_home_does_not_move_it) {
    player_t *player = capt_camp(3);
    G_BotSetCaptainHome(player, 1, CWK_FAR, 0);
    T_STREQ(capt_answers(), "-G-");
    G_BotCaptainGoHome(player);
    T_STREQ(capt_answers(), "---");
    T_ASSERT(capt_all_ordered("move"));
}

/* A melee script's captain that is sent out with units it has only just got begins beside the one nearest to their middle:
 * 1.29.2's came to three 624 to 654 away (ai-captain-sent.j, scenes 10 to 13) and to three 304 away
 * (ai-captain-regroup.j, scene 6). Ours came only to those 600 or more away, and a campaign script's stays where it is. */
TEST(wc3_captain_walk, it_comes_to_the_units_it_has_just_got) {
    FOR_LOOP(i, 3) {
        player_t *player = capt_camp(0);
        float const off = i ? 640 : 300;
        FOR_LOOP(n, 3) capt_unit(CAPT_BASE + off, 64.0f * n, CAPT_BOT);
        level.bots[CAPT_BOT].threat.melee = i < 2;
        G_BotInitAssault(player);
        T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
        G_BotCaptainAttack(player, CWK_FAR, 0);
        T_FEQ(cwk_captain()->at.x, CAPT_BASE + (i < 2 ? off : 0), 1.0f);
        T_FEQ(cwk_captain()->at.y, i < 2 ? 64 : 0, 1.0f);
    }
}

/* common.ai repeats AttackMoveKill every three seconds. A member that cannot leave its home must not pull the captain back
 * each time, or it never gets there and its script waits for good. Once the captain is there the others come too. */
TEST(wc3_captain_walk, sent_again_on_the_way_it_keeps_its_place) {
    player_t *player = capt_camp(3);
    edict_t *foe = cwk_foe(CWK_FAR, 0, 100 * CAPT_LIFE);
    level.bots[CAPT_BOT].threat.melee = true;
    cwk_captain()->units[0]->unitinfo.MoveSpeed = 0;
    G_BotAttackMoveKill(player, foe);
    FOR_LOOP(i, 6) {
        capt_run(3000);
        vec2_t const at = cwk_captain()->at;
        G_BotAttackMoveKill(player, foe);
        T_ASSERT(Vector2_distance(&at, &cwk_captain()->at) < 1);
    }
    T_ASSERT(G_BotCaptainInCombat(player, true));
    FOR_LOOP(i, 2) T_EQ(cwk_captain()->units[i + 1]->goalentity, foe);
}

/* The nearest enemy within 470 of where it stops holds it, though its Footmen did not notice it. */
TEST(wc3_captain_walk, it_takes_an_enemy_its_group_has_not_noticed) {
    FOR_LOOP(i, 2) {
        player_t *player = capt_camp(4);
        FOR_EACH_ARRAY(edict_t *, member, cwk_captain()->units) (*member)->runtime.acquisition_range = 100;
        edict_t *foe = cwk_foe(i ? 400 : 200, 0, CWK_WEAK);
        G_BotCaptainAttack(player, 0, 0);
        T_ASSERT(capt_tells(i ? "H-- --- -G- --- HG-" : "H-- --- -G- --R HGR HG-", 12000));
        T_EQ(M_IsDead(foe), !i);
    }
}

/* Only an enemy that the captain itself has taken turns it home when it dies. 1.29.2's went on to its goal when a Farm
 * died about 500 ahead of it, with one of its Ghouls there already (ai-captain-pass.j, scene 3). */
TEST(wc3_captain_walk, a_kill_far_ahead_of_it_does_not_turn_it_home) {
    player_t *player = capt_camp(4);
    edict_t *foe = cwk_foe(CAPT_BASE + 1300, 0, CAPT_LIFE);
    G_BotCaptainAttack(player, CWK_FAR, 0);
    capt_run(2600);
    float const ahead = Vector2_distance(&foe->s.origin2, &cwk_captain()->at);
    T_ASSERT(ahead > 500 && ahead < 800);
    T_Damage(foe, cwk_captain()->units[0], CAPT_LIFE);
    T_ASSERT(M_IsDead(foe));
    T_EQ(cwk_captain()->state, BOT_CAPTAIN_ACTIVE);
    T_ASSERT(capt_all_ordered("AImove"));
    T_ASSERT(capt_tells("--- -G- --- HG-", CWK_LONG));
}

/* CaptainAttack at an invulnerable Farm: 1.29.2's captain went home 0.3 s after it got there (ai-captain-goal.j, scene
 * 2). Ours stood beside it for good. */
TEST(wc3_captain_walk, an_enemy_nobody_can_hurt_does_not_hold_it) {
    player_t *player = capt_camp(4);
    G_SetUnitFlag(cwk_foe(0, 0, CAPT_LIFE), UNIT_FLAG_INVULNERABLE, true);
    G_BotCaptainAttack(player, 0, 0);
    T_ASSERT(capt_tells("H-- --- -G- --- HG-", 12000));
}

/* SetStagePoint's place first, then the enemy, and home from there. */
TEST(wc3_captain_walk, a_suicide_wave_goes_by_its_stage) {
    player_t *player = capt_camp(4);
    edict_t *foe = cwk_foe(CWK_FAR, 0, CAPT_LIFE);
    G_BotSetStagePoint(player, 0, 1000);
    T_ASSERT(G_BotSuicidePlayer(player, CAPT_FOE, false));
    T_ASSERT(capt_tells("H-- --- -G- ---", 8000));
    T_ASSERT(cwk_captain()->units[0]->s.origin2.y > 500);
    T_ASSERT(capt_tells("--- -G- --R HGR HG-", CWK_LONG));
    T_ASSERT(M_IsDead(foe));
}

/* Round a wall it takes the way its units would, and into a closed place it walks straight: it always gets there. */
TEST(wc3_captain_walk, it_walks_round_a_wall_and_arrives_in_a_closed_place) {
    enum { WALL = CAPT_CELLS / 2, GAP = 100, BOX = 96 };
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(y, CAPT_CELLS) if (y < GAP || y > GAP + 3) cells[y * CAPT_CELLS + WALL] = CM_PATHING_UNWALKABLE;
    player_t *player = capt_camp(0);
    capt_world(cells);
    G_BotCaptainAttack(player, CWK_FAR, 0);
    T_ASSERT(capt_tells("H-- ---", 5500)); /* 2400 straight on takes 4.2 s; the gap is 1200 north of that line */
    T_ASSERT(capt_tells("--- -G- HG-", 3000));
    memset(cells, 0, sizeof(cells));
    for (int i = -8; i <= 8; i++) {
        cells[(WALL - 8) * CAPT_CELLS + BOX + i] = cells[(WALL + 8) * CAPT_CELLS + BOX + i] = CM_PATHING_UNWALKABLE;
        cells[(WALL + i) * CAPT_CELLS + BOX - 8] = cells[(WALL + i) * CAPT_CELLS + BOX + 8] = CM_PATHING_UNWALKABLE;
    }
    player = capt_camp(0);
    capt_world(cells);
    G_BotCaptainAttack(player, (BOX - WALL) * 32.0f, 0);
    T_ASSERT(capt_tells("H-- --- -G- HG-", 10000));
}

/* The flow field's directions swing round its last cell. On its way through the trees to a goal behind a small clearing
 * the captain walked to and fro at that cell for good, from some of these places. */
TEST(wc3_captain_walk, it_goes_on_past_a_clearing_before_its_goal) {
    enum { MID = CAPT_CELLS / 2, CLEAR = 101, WIDE = 8, WAYS = 16 };
    vec2_t const goal = { 11, (CLEAR + 1 - MID) * 32.0f + 16 + 216 };
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    memset(cells, CM_PATHING_UNWALKABLE, sizeof(cells));
    for (int x = MID - WIDE; x < MID + WIDE; x++) cells[CLEAR * CAPT_CELLS + x] = cells[(CLEAR + 1) * CAPT_CELLS + x] = 0;
    player_t *player = capt_camp(0);
    capt_world(cells);
    FOR_LOOP(i, WAYS) {
        cwk_captain()->at = MAKE(vec2_t, goal.x - 0.537f * (1500 + 4 * i), goal.y - 0.843f * (1500 + 4 * i));
        G_BotCaptainAttack(player, goal.x, goal.y);
        capt_run(4000);
        T_EQ(cwk_captain()->state, BOT_CAPTAIN_IDLE);
    }
}

/* #3394: on every frame of its way the captain asked where that ends in a new copy of the path map with all units in it,
 * a fifth of the computer players' time with twelve of them. */
TEST(wc3_captain_walk, its_way_round_a_wall_takes_no_copy_of_the_path_map) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    memset(cells, 0, sizeof(cells));
    capt_wall(cells, MAKE(box2_t, .min = { 0, -2048 }, .max = { 32, 1000 }));
    player_t *player = capt_camp(0);
    capt_world(cells);
    G_BotCaptainAttack(player, CWK_FAR, 0);
    CM_ResetTestPathPerfStats();
    T_ASSERT(capt_tells("H-- ---", 4000));
    T_EQ(CM_GetTestPathPerfStats().unit_stamps, 0u);
}

/* That copy also moved the end of the way off its goal when units stood there, its own at home too: beside such a crowd
 * the captain left the flow field and went straight on, here through the wall. */
TEST(wc3_captain_walk, a_crowd_on_its_goal_sends_it_through_no_wall) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    memset(cells, 0, sizeof(cells));
    capt_wall(cells, MAKE(box2_t, .min = { 0, -2048 }, .max = { 32, 1000 }));
    player_t *player = capt_camp(0);
    capt_world(cells);
    FOR_LOOP(i, 169) capt_unit(-40 + 40.0f * (i % 13), -240 + 40.0f * (i / 13), PLAYER_NEUTRAL_PASSIVE)->think = NULL;
    cwk_captain()->at = MAKE(vec2_t, -60, 0);
    G_BotCaptainAttack(player, 200, 0);
    capt_run(1500);
    T_ASSERT(cwk_captain()->at.y > 500);
}
#endif
