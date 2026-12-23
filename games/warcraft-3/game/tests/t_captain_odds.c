#ifdef BZ_TESTS

/* #3390: when a computer's attack group breaks off a fight. 1.29.2, recorded with ai-captain-odds.j and read in its code
 * (docs/games/warcraft-3/player-ai-captain-measured.md, "Group retreat"): twice a second the captain weighs who stands
 * within 1200 of it, by level and share of life, and a hit on a weak group turns it home. Ours compared hit points at
 * the hit, called 1.5 times its own too much and knew no Heroes, allies or creeps. */

#include "test.h"
#include "t_captain_fixture.h"
#include "../ai/bot_captain.h"

#define CODD_PALADIN MAKEFOURCC('H', 'p', 'a', 'l')
#define CODD_ALLY 3 // player slot; the computer's ally
#define CODD_FRONT 300.0f // distance; the enemies stand so far east of the captain, within its reach
#define CODD_FAR 1350.0f // distance; two more enemies stand so far from it, out of what it weighs
#define CODD_IDLE 60000 // ms; nobody of the group strikes, so that the scene stays as it is made

/* One recorded scene: who is there when a member of the group is hit. */
typedef struct {
    cstring_t scene;
    struct { int foot, hero; float life; } own; /* Footmen, the Paladin's level and the share of his life */
    int ally; /* an ally's Footmen beside the group */
    struct { int count, level, hero, far; } foe; /* their number and level, their Paladin's level, two more far off */
    uint32_t player; /* who has the enemies, CAPT_FOE when 0 */
    bool home; /* 1.29.2's group goes home */
} coddScene_t;

static coddScene_t const codd_scenes[] = {
    { "4 Footmen against 6", { 4 }, 0, { 6, 2 }, 0, false },
    { "against 7", { 4 }, 0, { 7, 2 }, 0, true },
    { "against 7 of the creeps' player", { 4 }, 0, { 7, 2 }, PLAYER_NEUTRAL_AGGRESSIVE, false },
    { "against 4 Grunts", { 4 }, 0, { 4, 3 }, 0, false },
    { "against 7, 2 Footmen of an ally beside them", { 4 }, 2, { 7, 2 }, 0, false },
    { "against 6 and 2 more far off", { 4 }, 0, { 6, 2, 0, 2 }, 0, false },
    { "against 3 and a Paladin of level 1", { 4 }, 0, { 3, 2, 1 }, 0, true },
    { "against 2 and a Paladin of level 1", { 4 }, 0, { 2, 2, 1 }, 0, false },
    { "with a Paladin of level 1 against 7", { 4, 1, 1.0f }, 0, { 7, 2 }, 0, true },
    { "with one of level 1 at 0.3 against 3 and one of level 3", { 4, 1, 0.3f }, 0, { 3, 2, 3 }, 0, true },
    { "with one of level 1 at 0.5 against 3 and one of level 3", { 4, 1, 0.5f }, 0, { 3, 2, 3 }, 0, false },
    { "with one of level 2 at 0.35 against 3 and one of level 1", { 4, 2, 0.35f }, 0, { 3, 2, 1 }, 0, true },
};

static botCaptain_t *codd_captain(void) { return level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK; }

/* A unit that strikes nobody while the scene lasts. */
static edict_t *codd_unit(float x, float y, uint32_t player, int32_t unit_level) {
    static UnitBalance_t balance[4];
    edict_t *unit = capt_unit(x, y, player);
    balance[unit_level] = MAKE(UnitBalance_t, .speed = capt_balance.speed, .level = unit_level);
    unit->data.UnitBalance = &balance[unit_level];
    unit->unit_state->attack_cooldown_end_time = level.time + CODD_IDLE;
    return unit;
}

static edict_t *codd_paladin(float x, float y, uint32_t player, uint32_t hero_level) {
    static UnitBalance_t const balance = { .speed = 270, .strength = 22, .level = 5 };
    edict_t *hero = codd_unit(x, y, player, 0);
    hero->class_id = CODD_PALADIN;
    hero->data.UnitBalance = &balance;
    hero->unit_state->hero.level = hero_level;
    return hero;
}

static void codd_allied(uint32_t player, bool allied) {
    player_t *bot = &game.clients[CAPT_BOT].ps, *other = G_GetPlayerByNumber(player);
    G_SetPlayerAlliance(bot, other, ALLIANCE_PASSIVE, allied);
    G_SetPlayerAlliance(other, bot, ALLIANCE_PASSIVE, allied);
}

/* The scene, with the captain in the middle of a fight 1200 from its home and past its first weighing. */
static edict_t *codd_make(coddScene_t const *scene) {
    player_t *player = capt_camp(0);
    uint32_t const enemy = scene->player ? scene->player : CAPT_FOE;
    edict_t *front = NULL;
    G_BotTeleportCaptain(player, 0, 0);
    codd_allied(enemy, false);
    codd_allied(CODD_ALLY, true);
    FOR_LOOP(i, scene->own.foot) codd_unit(0, 40.0f * i, CAPT_BOT, 2);
    FOR_LOOP(i, scene->ally) codd_unit(-80, 40.0f * i, CODD_ALLY, 2);
    FOR_LOOP(i, scene->foe.count) {
        edict_t *foe = codd_unit(CODD_FRONT + 40.0f * (i / 4), 40.0f * (i % 4), enemy, scene->foe.level);
        if (!front) front = foe;
    }
    FOR_LOOP(i, scene->foe.far) codd_unit(-CODD_FAR, 40.0f * i, enemy, scene->foe.level);
    if (scene->foe.hero) codd_paladin(CODD_FRONT, 200, enemy, scene->foe.hero);
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, scene->own.foot, CAPT_FOOT));
    if (scene->own.hero) {
        edict_t *hero = codd_paladin(0, -60, CAPT_BOT, scene->own.hero);
        hero->health.value = hero->health.max_value * scene->own.life;
        T_ASSERT(G_BotAddAssault(player, 1, CODD_PALADIN));
    }
    FOR_LOOP(i, 20) if (!codd_captain()->foe) capt_frame();
    T_ASSERT(codd_captain()->foe);
    capt_run(BOT_CAPTAIN_TURN);
    return front;
}

static void codd_hit(edict_t *foe) {
    edict_t *member = codd_captain()->units[0];
    G_BotFleeHit(member, foe, member->health.value);
}

TEST(wc3_captain_odds, a_hit_on_a_weak_group_turns_it_home) {
    FOR_LOOP(i, sizeof(codd_scenes) / sizeof(*codd_scenes)) {
        edict_t *foe = codd_make(codd_scenes + i);
        T_ASSERT(!G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps)); /* nobody was hit yet */
        codd_hit(foe);
        bool const home = G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps);
        if (home != codd_scenes[i].home) fprintf(stderr, "scene: %s\n", codd_scenes[i].scene);
        T_EQ(home, codd_scenes[i].home);
    }
}

/* What has lost half its life weighs half: seven at 0.8 of theirs are no more than six. */
TEST(wc3_captain_odds, a_unit_weighs_its_share_of_life) {
    codd_make(&MAKE(coddScene_t, .own = { 4 }, .foe = { 7, 2 }));
    T_ASSERT(codd_captain()->weak);
    FILTER_EDICTS(foe, foe->s.player == CAPT_FOE) foe->health.value = 0.8f * foe->health.max_value;
    capt_run(500);
    T_ASSERT(!codd_captain()->weak);
}

/* A Farm has no level and an illusion is nobody. */
TEST(wc3_captain_odds, buildings_and_illusions_weigh_nothing) {
    codd_make(&MAKE(coddScene_t, .own = { 4 }, .foe = { 6, 2 }));
    FOR_LOOP(i, 4) codd_unit(CODD_FRONT, 300 + 40.0f * i, CAPT_FOE, i % 2 ? 2 : 0)->aiflags |= i % 2 ? AI_ILLUSION : 0;
    capt_run(500);
    T_ASSERT(!codd_captain()->weak);
    codd_unit(CODD_FRONT, 500, CAPT_FOE, 2);
    capt_run(500);
    T_ASSERT(codd_captain()->weak);
}

/* At home it fights on, however weak it is, and a script that never called SetGroupsFlee lets it fight anywhere. */
TEST(wc3_captain_odds, a_weak_group_fights_on_at_home_or_without_groups_flee) {
    FOR_LOOP(i, 2) {
        edict_t *foe = codd_make(&MAKE(coddScene_t, .own = { 4 }, .foe = { 7, 2 }));
        if (i) level.bots[CAPT_BOT].flags &= ~BOT_GROUPS_FLEE;
        else G_BotSetCaptainHome(&game.clients[CAPT_BOT].ps, 1, 0, 700);
        codd_hit(foe);
        T_ASSERT(!G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps) && codd_captain()->foe);
    }
}

/* The captain's enemy is dead and another one is there: a group of three goes for him, one of two goes home, and so does
 * a weak one of any size. Ours went on with the next one each time. */
TEST(wc3_captain_odds, a_small_or_weak_group_goes_home_after_a_kill) {
    static struct { int own, foes; bool home; } const cases[] = {
        { 3, 2, false },
        { 2, 2, true },
        { 4, 8, true },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        codd_make(&MAKE(coddScene_t, .own = { cases[i].own }, .foe = { cases[i].foes, 2 }));
        T_Damage(codd_captain()->foe, NULL, CAPT_LIFE);
        T_EQ(G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps), cases[i].home);
        T_EQ(codd_captain()->foe != NULL, !cases[i].home);
    }
}

/* For a melee script a caster, any unit with mana that is no Hero, is none of the three who go on after a kill. A summoned
 * unit is, and seven go on whoever they are. A campaign's script counts everybody. */
TEST(wc3_captain_odds, casters_do_not_carry_a_melee_scripts_fight) {
    static struct { int foot, hero, casters, summoned; bool melee, home; } const cases[] = {
        { 4, 0, 2, 0, true, true },
        { 4, 0, 2, 0, false, false },
        { 4, 0, 0, 2, true, false },
        { 7, 0, 5, 0, true, false },
        { 2, 1, 0, 0, true, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        codd_make(&MAKE(coddScene_t, .own = { cases[i].foot, cases[i].hero, 1.0f }, .foe = { 2, 2 }));
        botCaptain_t *captain = codd_captain();
        level.bots[CAPT_BOT].threat.melee = cases[i].melee;
        FOR_LOOP(n, cases[i].casters) captain->units[n]->mana.value = captain->units[n]->mana.max_value = 200;
        FOR_LOOP(n, cases[i].summoned) T_ASSERT(unit_addtimedstatus(captain->units[n], "BTLF", 1, 60.0f));
        if (cases[i].hero) captain->units[2]->mana.value = captain->units[2]->mana.max_value = 200;
        T_Damage(captain->foe, NULL, CAPT_LIFE);
        T_EQ(G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps), cases[i].home);
    }
}

/* A hit turns a melee script's group of nothing but casters home, however weak its enemies are: with "move" and without a
 * retreat, so that they come back to the fight from there (ai-captain-odds.j, scenes 20 and 21). Ours stood and died. */
TEST(wc3_captain_odds, a_group_of_casters_turns_home_at_a_hit) {
    static struct { int casters; bool melee, flees, home; } const cases[] = {
        { 3, true, true, true },
        { 2, true, true, false },
        { 3, false, true, false },
        { 3, true, false, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        edict_t *foe = codd_make(&MAKE(coddScene_t, .own = { 3 }, .foe = { 2, 2 }));
        botCaptain_t *captain = codd_captain();
        level.bots[CAPT_BOT].threat.melee = cases[i].melee;
        if (!cases[i].flees) level.bots[CAPT_BOT].flags &= ~BOT_GROUPS_FLEE;
        FOR_LOOP(n, cases[i].casters) captain->units[n]->mana.value = captain->units[n]->mana.max_value = 200;
        capt_run(1000); /* a round finds the new ones near the captain, who would only call them until then */
        codd_hit(foe);
        T_EQ(captain->state == BOT_CAPTAIN_RETURNING, cases[i].home);
        T_ASSERT(captain->foe && !G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps));
        FOR_LOOP(n, 3) T_EQ(capt_issued(captain->units[n], "move", CAPT_BASE, 0), cases[i].home);
    }
}
#endif
