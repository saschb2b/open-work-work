#ifdef BZ_TESTS

/* #2139, #1734, #1633: the fight of a computer's attack captain. 1.29.2, measured on Plunder Isle with ai-captain-combat.j,
 * ai-captain-fight.j, ai-captain-stray.j, ai-captain-creeps.j, ai-captain-kills.j and ai-captain-replaced.j
 * (docs/games/warcraft-3/player-ai-captain-fight.md): the captain looks for enemies, its whole group is told "attack" at
 * one place, and CaptainInCombat answers for that fight. Ours let every unit attack-move by itself and asked whether one
 * of them had ever fought somebody who still lived. */

#include "test.h"
#include "t_captain_fixture.h"
#include "../ai/bot_captain.h"
#include "../skills/s_skills.h"

#define CCB_GOAL 1200.0f // distance; a goal 2400 from the home

static player_t *ccb_player(void) { return &game.clients[CAPT_BOT].ps; }
static botCaptain_t *ccb_captain(void) { return level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK; }
static edict_t *ccb_member(uint32_t i) { return ccb_captain()->units[i]; }
static bool ccb_fights(void) { return G_BotCaptainInCombat(ccb_player(), true); }

/* So many at home that notice no enemy by themselves, so that only their captain does. */
static player_t *ccb_group(int count) {
    player_t *player = capt_camp(count);
    FOR_LOOP(i, count) ccb_member(i)->runtime.acquisition_range = 0;
    return player;
}

static player_t *ccb_camp(void) { return ccb_group(3); }

/* A creep that sleeps in the night, with the Footmen beyond its own reach. */
static void ccb_sleep(edict_t *creep) {
    G_SetPlayerAlliance(ccb_player(), G_GetPlayerByNumber(PLAYER_NEUTRAL_AGGRESSIVE), ALLIANCE_PASSIVE, false);
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    creep->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    creep->runtime.acquisition_range = 0;
    ((sleep_t *)G_AddSleep(creep))->can_sleep = true;
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    G_SetTimeOfDay(game.constants.duskTimeGameHours);
    G_UpdateTimeOfDay();
    G_UnitSleepIfNight(creep);
    T_ASSERT(G_UnitIsSleeping(creep));
}

/* A hit by `foe`, as the damage path reports one that `unit` survives. */
static void ccb_hit(edict_t *unit, edict_t *foe) { G_BotFleeHit(unit, foe, unit->health.value); }

/* Whether the captain fights `foe` and every member was told to attack at his place and goes for him. */
static bool ccb_all_at(edict_t const *foe) {
    FOR_EACH_ARRAY(edict_t *, member, ccb_captain()->units)
        if (!capt_issued(*member, "attack", foe->s.origin2.x, foe->s.origin2.y) || (*member)->goalentity != foe) return false;
    return ccb_fights() && ccb_captain()->foe == foe;
}

static bool ccb_all_sent(cstring_t order, float x, float y) {
    FOR_EACH_ARRAY(edict_t *, member, ccb_captain()->units) if (!capt_issued(*member, order, x, y)) return false;
    return true;
}

/* At its look each half second it takes the nearest enemy in its reach, though none of its units has noticed him: half as
 * far as its group may spread, 437.5 for three and 550 for twelve, to his edge. Ours reached 470 with any number. */
TEST(wc3_captain_combat, it_takes_the_nearest_enemy_in_its_reach) {
    static struct { int count; float off; bool nearer, takes; } const cases[] = {
        { 3, 450, false, true },
        { 3, 460, false, false },
        { 3, 450, true, true },
        { 12, 560, false, true },
        { 12, 575, false, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        ccb_group(cases[i].count);
        edict_t *foe = capt_idler(CAPT_BASE + cases[i].off, 0);
        if (cases[i].nearer) foe = capt_idler(CAPT_BASE, 400);
        capt_run(500);
        T_EQ(ccb_fights(), cases[i].takes);
        T_EQ(ccb_all_at(foe), cases[i].takes);
    }
}

/* AImove is a plain walk: nobody on it takes an enemy by himself, however near. The captain does it for all of them. */
TEST(wc3_captain_combat, on_the_way_only_the_captain_takes_an_enemy) {
    player_t *player = capt_camp(3);
    capt_idler(0, 490);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(5500);
    T_ASSERT(!ccb_fights() && capt_all_ordered("AImove"));
    edict_t *foe = capt_idler(800, 300);
    capt_run(1500);
    T_ASSERT(ccb_all_at(foe));
}

/* It leaves alone whom nobody in its group can hit, an invulnerable one and a creep asleep, but for the creep that
 * AttackMoveKill named. */
TEST(wc3_captain_combat, it_leaves_those_it_cannot_hit_and_those_asleep) {
    enum { FLYER, INVULNERABLE, ASLEEP, NAMED, CASES };
    float const hour = G_GetTimeOfDay();
    FOR_LOOP(i, CASES) {
        player_t *player = ccb_camp();
        edict_t *foe = capt_idler(CAPT_BASE + 400, 0);
        if (i == FLYER) foe->targtype = TARG_AIR;
        if (i == INVULNERABLE) G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, true);
        if (i >= ASLEEP) ccb_sleep(foe);
        if (i == NAMED) G_BotAttackMoveKill(player, foe);
        capt_run(1000);
        T_EQ(ccb_fights(), i == NAMED);
    }
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
}

/* A member goes for an enemy of its own that is close by before the captain's. */
TEST(wc3_captain_combat, a_member_takes_an_enemy_close_by_before_the_captains) {
    FOR_LOOP(i, 2) {
        ccb_camp();
        capt_run(3000); /* they stand at home, without an order */
        capt_put(ccb_member(2), CAPT_BASE, 800);
        edict_t *foe = capt_idler(CAPT_BASE + 400, 0), *own = capt_idler(CAPT_BASE, i ? 1160 : 1090);
        capt_run(500);
        T_EQ(ccb_captain()->foe, foe);
        FOR_LOOP(n, 2) T_EQ(ccb_member(n)->goalentity, foe);
        T_EQ(ccb_member(2)->goalentity, i ? foe : own);
    }
}

/* Three at home that pick targets as Footmen do, hit by a paused enemy in the fog. Then their player sees everything. */
static edict_t *ccb_hit_from_the_fog(float x, float y) {
    ccb_camp();
    edict_t *foe = capt_idler(x, y);
    G_FowInit();
    ccb_hit(ccb_member(0), foe);
    T_ASSERT(ccb_fights() && ccb_all_sent("attack", x, y));
    game.clients[CAPT_BOT].ps.rdflags |= RDF_NOFOG | RDF_NOFOGMASK;
    FOR_LOOP(i, 3) ccb_member(i)->runtime.acquisition_range = 500;
    return foe;
}

static void ccb_fog_back(void) { game.clients[CAPT_BOT].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK); }

static bool ccb_all_walk(void) {
    FOR_LOOP(i, 3) if (!S_AttackMoveWalking(ccb_member(i))) return false;
    return true;
}

/* An enemy nobody saw when he struck: they walk at his place and take whom they meet. Seeing him on the way changes
 * nothing, 707 and 570 away in 1.29.2. Once one of them is near enough to take him up, all three do in that look
 * (ai-captain-stray.j, scene 9). Ours took him from afar as soon as somebody saw him. */
TEST(wc3_captain_combat, they_only_walk_at_an_enemy_they_do_not_see) {
    edict_t *foe = ccb_hit_from_the_fog(-200, 1000);
    capt_run(1500);
    T_ASSERT(ccb_all_walk());
    capt_put(ccb_member(2), -200, 600);
    capt_run(500);
    T_ASSERT(ccb_all_at(foe));
    ccb_fog_back();
}

/* The way there takes its time: 1.29.2's captain met him 4 s after the hit, had struck no blow 5.5 s after it and fought
 * on. Ours let him go on the way. That counts once: one they have met and do not strike it lets go as any other. */
TEST(wc3_captain_combat, its_patience_starts_again_once_they_have_met) {
    edict_t *foe = ccb_hit_from_the_fog(600, 0);
    uint32_t const hit = level.time;
    FOR_LOOP(i, 55) if (ccb_all_walk()) capt_frame();
    uint32_t const met = level.time;
    T_ASSERT(met - hit > 4000 && ccb_all_at(foe));
    FOR_LOOP(i, 3) G_SetUnitFlag(ccb_member(i), UNIT_FLAG_PAUSED, true);
    FOR_LOOP(i, 100) if (ccb_fights()) capt_frame();
    T_ASSERT(level.time - met >= 5000 && level.time - met <= 6000);
    ccb_fog_back();
}

/* The hit itself, through the damage path. All three get "attack" at the hitter's place in 1.29.2 (ai-captain-stray.j,
 * scenes 9 and 10). Ours sent the victim alone: his idle neighbours had already answered his call for help. */
TEST(wc3_captain_combat, nobody_in_its_group_answers_a_call_for_help) {
    ccb_camp();
    edict_t *foe = capt_idler(CAPT_BASE + 900, 0);
    capt_run(3000); /* they stand at home, without an order */
    uint32_t const from = level.events.write;
    S_ResolveAttackHit(foe, ccb_member(1), 10);
    T_ASSERT(ccb_all_at(foe));
    FOR_LOOP(i, 3) T_STREQ(capt_orders(ccb_member(i), from), "851983@-300 ");
}

/* An enemy behind a wall. 1.29.2's captain goes round with its group, 700 to the other side and more (ai-captain-stray.j,
 * scene 11). Ours went through the wall and met other enemies there. */
TEST(wc3_captain_combat, it_goes_round_a_wall_with_its_group) {
    enum { WALL = CAPT_CELLS / 2, GAP = WALL + 9 };
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(y, CAPT_CELLS) if (y < GAP || y > GAP + 3) cells[y * CAPT_CELLS + WALL] = CM_PATHING_UNWALKABLE;
    player_t *player = ccb_camp();
    capt_world(cells);
    edict_t *foe = capt_idler(300, 0);
    G_BotTeleportCaptain(player, -400, 0);
    FOR_LOOP(i, 3) capt_put(ccb_member(i), -400, 48.0f * i);
    ccb_hit(ccb_member(0), foe);
    vec2_t const *at = &ccb_captain()->at;
    FOR_LOOP(i, 50) {
        capt_frame();
        T_EQ(cells[(uint32_t)(at->y / 32 + WALL) * CAPT_CELLS + (uint32_t)(at->x / 32 + WALL)], 0);
    }
    T_ASSERT(ccb_all_at(foe) && Vector2_distance(at, &foe->s.origin2) < 210);
}

/* It takes an enemy that hits one of them however far off he stands and however strong his side is: at rest, on the way
 * out and on the way home. The next hit turns so weak a group round, unless it is at home. */
TEST(wc3_captain_combat, a_hit_sets_the_whole_group_on_the_hitter) {
    FOR_LOOP(i, 3) {
        player_t *player = ccb_camp();
        edict_t *foe = capt_idler(i ? 600 : -500, 700);
        FOR_LOOP(n, 8) capt_idler(foe->s.origin2.x - 64.0f * (n % 4), 800 + 64 * (n / 4));
        if (i) G_BotCaptainAttack(player, CCB_GOAL, 0), capt_run(4000);
        if (i == 2) G_BotCaptainGoHome(player), capt_run(500);
        T_ASSERT(!ccb_fights());
        ccb_hit(ccb_member(1), foe);
        T_ASSERT(ccb_all_at(foe) && !G_BotCaptainRetreating(player));
        capt_run(200);
        ccb_hit(ccb_member(1), foe); /* too soon to change anything */
        T_ASSERT(ccb_all_at(foe) && !G_BotCaptainRetreating(player));
        capt_run(200);
        ccb_hit(ccb_member(1), foe);
        T_EQ(G_BotCaptainRetreating(player), i > 0);
        T_EQ(ccb_fights(), !i);
        T_ASSERT(!i || ccb_all_sent("move", CAPT_BASE, 0));
    }
}

/* In a fight a second hitter changes nothing. */
TEST(wc3_captain_combat, it_stays_with_its_enemy_when_another_one_hits) {
    ccb_camp();
    edict_t *foe = capt_idler(CAPT_BASE + 300, 0), *other = capt_idler(CAPT_BASE, 1000);
    capt_run(1000);
    ccb_hit(ccb_member(0), other);
    capt_run(1000);
    T_ASSERT(ccb_all_at(foe));
}

/* On its run home from a fight it turns on a hitter only once it is within 700 of its home (#1633). */
TEST(wc3_captain_combat, on_its_run_home_it_turns_on_a_hitter_near_it) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(0, 0), *hitter = capt_idler(600, 1000);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(5000);
    T_Damage(foe, NULL, CAPT_LASTS);
    T_ASSERT(G_BotCaptainRetreating(player) && !ccb_fights());
    capt_run(400);
    ccb_hit(ccb_member(0), hitter);
    T_ASSERT(G_BotCaptainRetreating(player) && ccb_all_sent("move", CAPT_BASE, 0));
    FOR_LOOP(i, 10) if (!G_BotCaptainIsHome(player)) capt_frame();
    T_STREQ(capt_answers(), "HGR");
    ccb_hit(ccb_member(0), hitter);
    T_ASSERT(ccb_all_at(hitter) && !G_BotCaptainRetreating(player));
}

/* Its enemy dies while another one stands in its reach, too far from its units for one of them to take him up: AImove to
 * the goal for everybody, no fight in that instant, and the other enemy at the next look (ai-captain-kills.j, scene 3). */
TEST(wc3_captain_combat, a_kill_with_another_enemy_in_reach_sends_everybody_on) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(0, 0), *other = capt_idler(-150, 440);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(5000);
    T_ASSERT(ccb_all_at(foe));
    T_Damage(foe, NULL, CAPT_LASTS);
    T_ASSERT(!ccb_fights() && !G_BotCaptainRetreating(player));
    T_ASSERT(ccb_all_sent("AImove", CCB_GOAL, 0));
    capt_run(500);
    T_ASSERT(ccb_all_at(other));
}

/* The next enemy stands beside the dead one: they take him in that tick and the fight goes on. */
TEST(wc3_captain_combat, a_kill_with_another_enemy_beside_it_keeps_the_fight) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(0, 0), *other = capt_idler(150, 0);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(5000);
    T_ASSERT(ccb_all_at(foe));
    T_Damage(foe, NULL, CAPT_LASTS);
    T_ASSERT(ccb_fights() && ccb_captain()->foe == other);
    FOR_LOOP(i, 3) T_EQ(ccb_member(i)->goalentity, other);
    T_ASSERT(ccb_all_sent("attack", 0, 0));
}

/* Only its own enemy's death counts. A member whose own one died gets no order and goes for the captain's, 706 away in
 * 1.29.2 (ai-captain-kills.j, scene 6). */
TEST(wc3_captain_combat, the_death_of_a_members_own_enemy_changes_nothing) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(0, 0), *own = capt_idler(0, 700);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(2000);
    capt_put(ccb_member(2), 0, 600);
    capt_run(2000);
    T_EQ(ccb_captain()->foe, foe);
    T_EQ(ccb_member(2)->goalentity, own);
    uint32_t const from = level.events.write;
    T_Damage(own, NULL, CAPT_LASTS);
    T_EQ(ccb_captain()->foe, foe);
    capt_run(500);
    FOR_LOOP(i, 3) {
        T_EQ(ccb_member(i)->goalentity, foe);
        T_STREQ(capt_orders(ccb_member(i), from), "");
    }
}

/* At rest a kill sends them back to its home on AImove, and it does not retreat (ai-captain-kills.j, scene 8). */
TEST(wc3_captain_combat, a_kill_at_rest_is_no_retreat) {
    ccb_camp();
    edict_t *foe = capt_idler(CAPT_BASE + 400, 0);
    capt_run(3000);
    T_ASSERT(ccb_all_at(foe));
    T_Damage(foe, NULL, CAPT_LASTS);
    T_ASSERT(!ccb_fights() && ccb_all_sent("AImove", CAPT_BASE, 0));
    T_ASSERT(capt_tells("HG-", 3000));
}

/* An enemy that is taken off the map is no kill: the group goes on to its goal, and one that took him on its way home goes
 * on home, also with "AImove" (ai-captain-kills.j, scene 10). Called home in the middle of the fight it stays on its
 * "move" from then: the captain's last order is no other. */
TEST(wc3_captain_combat, an_enemy_that_vanishes_is_no_kill) {
    static struct { bool back, called; cstring_t order; float to; } const cases[] = {
        { false, false, "AImove", CCB_GOAL },
        { true, false, "AImove", CAPT_BASE },
        { false, true, "move", CAPT_BASE },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        player_t *player = ccb_camp();
        edict_t *foe = capt_idler(300, 0);
        if (cases[i].back) {
            G_BotTeleportCaptain(player, 900, 0);
            FOR_LOOP(n, 3) capt_put(ccb_member(n), 900, 64.0f * n);
            G_BotCaptainGoHome(player);
        } else {
            G_BotCaptainAttack(player, CCB_GOAL, 0);
        }
        capt_run(5500);
        T_ASSERT(ccb_all_at(foe));
        if (cases[i].called) G_BotCaptainGoHome(player), capt_run(500);
        G_FreeEdict(foe);
        capt_run(500);
        T_ASSERT(!ccb_fights() && !G_BotCaptainRetreating(player));
        T_ASSERT(ccb_all_sent(cases[i].order, cases[i].to, 0));
    }
}

/* One that can no longer be hurt is as good as killed. */
TEST(wc3_captain_combat, an_enemy_made_invulnerable_ends_the_fight_as_a_kill_does) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(0, 0);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(5000);
    G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, true);
    capt_run(500);
    T_ASSERT(!ccb_fights() && G_BotCaptainRetreating(player));
    T_ASSERT(ccb_all_sent("move", CAPT_BASE, 0));
}

/* An enemy that none of them has struck for 5.5 to 6 s it lets go. Ours waited for a dead one, and SleepInCombat with it. */
TEST(wc3_captain_combat, it_lets_go_of_an_enemy_nobody_strikes) {
    ccb_camp();
    capt_idler(CAPT_BASE + 400, 0);
    capt_run(500);
    T_ASSERT(ccb_fights());
    FOR_LOOP(i, 3) G_SetUnitFlag(ccb_member(i), UNIT_FLAG_PAUSED, true);
    uint32_t const since = ccb_captain()->turned;
    FOR_LOOP(i, 100) if (ccb_fights()) capt_frame();
    T_ASSERT(level.time - since >= 5500 && level.time - since <= 6000);
}

/* CaptainAttack in a fight sends the captain alone. It walks to its goal and comes back, and its group fights on. */
TEST(wc3_captain_combat, captain_attack_leaves_the_group_in_its_fight) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(CAPT_BASE + 400, 0);
    capt_run(2000);
    uint32_t const from = level.events.write;
    G_BotCaptainAttack(player, 0, 0);
    T_ASSERT(capt_tells("H-- --- -G- --- H--", 8000));
    T_ASSERT(ccb_all_at(foe));
    FOR_LOOP(i, 3) T_STREQ(capt_orders(ccb_member(i), from), "");
}

/* CaptainGoHome takes the group along, but the fight is not over: near its home they are all sent at the same enemy
 * again. */
TEST(wc3_captain_combat, captain_go_home_takes_the_group_out_of_a_fight_and_back) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(0, 0);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(5000);
    G_BotCaptainGoHome(player);
    T_ASSERT(ccb_all_sent("move", CAPT_BASE, 0));
    capt_run(1500);
    T_ASSERT(ccb_fights() && capt_all_ordered("move") && !G_BotCaptainRetreating(player));
    FOR_LOOP(i, 20) if (capt_all_ordered("move")) capt_frame();
    T_ASSERT(ccb_all_at(foe));
    T_ASSERT(fabsf(ccb_captain()->at.x - (CAPT_BASE + BOT_CAPTAIN_REST)) < 30);
}

/* common.ai repeats AttackMoveKill every three seconds. For a group that fights a guard on the way it changes nothing. */
TEST(wc3_captain_combat, attack_move_kill_does_not_call_them_out_of_a_fight) {
    player_t *player = ccb_camp();
    edict_t *target = capt_idler(CCB_GOAL, 0), *guard = capt_idler(-200, 100);
    G_BotAttackMoveKill(player, target);
    capt_run(4500);
    uint32_t const from = level.events.write;
    G_BotAttackMoveKill(player, target);
    capt_run(1000);
    T_ASSERT(ccb_all_at(guard));
    FOR_LOOP(i, 3) T_STREQ(capt_orders(ccb_member(i), from), "");
    T_Damage(guard, NULL, CAPT_LASTS);
    T_ASSERT(ccb_all_sent("AImove", CCB_GOAL, 0) && !G_BotCaptainRetreating(player));
}

/* A new member gets 851974 and "move" to the captain, and the enemy once the captain has found it near, a second later in
 * 1.29.2 (ai-captain-fight.j, scene 6). The others get nothing. */
TEST(wc3_captain_combat, a_new_member_joins_the_fight) {
    player_t *player = ccb_camp();
    edict_t *foe = capt_idler(CAPT_BASE + 400, 0), *late = capt_unit(CAPT_BASE - 600, 0, CAPT_BOT);
    late->runtime.acquisition_range = 0;
    capt_run(2000);
    uint32_t const from = level.events.write;
    T_ASSERT(G_BotAddAssault(player, 1, CAPT_FOOT));
    T_EQ(ccb_member(3), late);
    T_STREQ(capt_orders(late, from), "851974 851986:widget ");
    capt_run(1000);
    T_STREQ(capt_orders(late, from), "851974 851986:widget 851983@-800 ");
    T_EQ(late->goalentity, foe);
    FOR_LOOP(i, 3) T_STREQ(capt_orders(ccb_member(i), from), "");
}

/* A member that a trigger has sent away in the fight: the captain leaves it alone when it turns home, and AImove takes it
 * along when the group goes on (ai-captain-replaced.j, scenes 5 and 6). */
TEST(wc3_captain_combat, a_member_sent_away_by_a_trigger_is_left_alone_on_the_way_home) {
    FOR_LOOP(i, 2) {
        player_t *player = ccb_camp();
        edict_t *foe = capt_idler(0, 0), *away;
        if (i) capt_idler(-150, 440);
        G_BotCaptainAttack(player, CCB_GOAL, 0);
        capt_run(5000);
        away = ccb_member(1);
        T_ASSERT(ccb_all_at(foe) && unit_issueorder(away, "move", &MAKE(vec2_t, -300, -600)));
        capt_run(500);
        T_ASSERT(capt_issued(away, "move", -300, -600));
        T_Damage(foe, NULL, CAPT_LASTS);
        T_EQ(ccb_all_sent("AImove", CCB_GOAL, 0), i == 1);
        FOR_LOOP(n, i ? 0 : 3)
            T_ASSERT(ccb_member(n) == away ? capt_issued(away, "move", -300, -600) : capt_issued(ccb_member(n), "move", CAPT_BASE, 0));
    }
}

/* While the captain walks, a member that has nothing to do is called to him: 851974 and AImove on the way out, "move" on
 * the way home. Nobody is once he rests (ai-captain-replaced.j, scenes 6 and 10). Ours stayed where it was held up. */
TEST(wc3_captain_combat, a_member_with_nothing_to_do_follows_a_walking_captain) {
    FOR_LOOP(i, 2) {
        player_t *player = ccb_camp();
        G_BotCaptainAttack(player, CCB_GOAL, 0);
        capt_run(4000);
        if (i) G_BotCaptainGoHome(player);
        uint32_t from = level.events.write;
        order_stop(ccb_member(1));
        G_EndCurrentOrder(ccb_member(1));
        capt_run(500);
        T_STREQ(capt_orders(ccb_member(1), from), i ? "851974 851986:widget " : "851974 851988:widget ");
        FOR_LOOP(n, 2) T_STREQ(capt_orders(ccb_member(2 * n), from), "");
        capt_run(4000);
        T_ASSERT(Vector2_distance(&ccb_member(1)->s.origin2, &ccb_captain()->at) < BOT_CAPTAIN_REST);
        if (!i) continue;
        T_EQ(ccb_captain()->state, BOT_CAPTAIN_IDLE);
        from = level.events.write;
        order_stop(ccb_member(1));
        G_EndCurrentOrder(ccb_member(1));
        capt_run(1000);
        T_STREQ(capt_orders(ccb_member(1), from), "");
    }
}

/* One that is home before the captain has done what it was told, while it is near him: of twelve, one up to 1116 away. Ours
 * called it again every half second. The captain walks home beside a lame member, at 150. */
TEST(wc3_captain_combat, a_member_at_home_first_is_not_called) {
    player_t *player = ccb_group(12);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    capt_run(3900);
    capt_put(ccb_member(1), CAPT_BASE + 60, 60);
    ccb_member(0)->unitinfo.MoveSpeed = 40;
    G_BotCaptainGoHome(player);
    capt_run(1000);
    T_EQ(G_GetCurrentOrderId(ccb_member(1)), 0);
    uint32_t const from = level.events.write;
    capt_run(1000);
    T_STREQ(capt_answers(), "---");
    T_STREQ(capt_orders(ccb_member(1), from), "");
}

/* 1.29.2 orders twelve units at a time: 15 Footmen came home to a grid of twelve and three more round the same point
 * (ai-captain-replaced.j, scene 10). Ours put all of them into one grid, or sent those past the first twelve one by one. */
TEST(wc3_captain_combat, a_large_group_walks_twelve_by_twelve) {
    player_t *player = capt_camp(15);
    G_BotCaptainAttack(player, CCB_GOAL, 0);
    T_ASSERT(ccb_all_sent("AImove", CCB_GOAL, 0));
    uint32_t const first = ccb_member(0)->movement->group_move_id, last = ccb_member(14)->movement->group_move_id;
    T_ASSERT(first && last && first != last);
    FOR_LOOP(i, 15) T_EQ(ccb_member(i)->movement->group_move_id, i < 3 ? first : last);
}

/* An enemy that a member at rest has taken on by itself, out of the captain's own reach, is the captain's too (one 905
 * from it in 1.29.2). */
TEST(wc3_captain_combat, it_joins_a_member_that_fights) {
    capt_camp(3);
    capt_run(1000);
    capt_put(ccb_member(2), CAPT_BASE, 800);
    edict_t *foe = capt_idler(CAPT_BASE + 100, 880);
    capt_run(1000);
    T_ASSERT(ccb_fights() && ccb_captain()->foe == foe);
    FOR_LOOP(i, 3) T_EQ(ccb_member(i)->goalentity, foe);
}
#endif
