#ifdef BZ_TESTS

/* #3391: whom the alarm of a computer's town calls besides those at home, and for which of two attackers. 1.29.2, read in its
 * code (0xac3890, docs/games/warcraft-3/player-ai-home-army.md): the wave and the waves of its computer allies come when a hit
 * is serious, and a second attacker counts only if he is nearer and no less than the first one. Ours called nobody. */

#include "test.h"
#include "t_home_army_fixture.h"

#define HAL_PALADIN MAKEFOURCC('H', 'p', 'a', 'l')
#define HAL_RUIN 800.0f // hit points of the hall's 1500; less than 60 %, a serious hit

static UnitBalance_t const hal_hero = { .speed = 270, .strength = 22, .level = 5 };

/* An enemy whose blow lands on the hall. */
static edict_t *hal_attacker(float x, float y) {
    edict_t *foe = capt_idler(x, y);
    T_Damage(hom_hall(), foe, 5);
    return foe;
}

/* Three of five are a wave, still at the home. */
static botCaptain_t *hal_wave(player_t *player) {
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 3, CAPT_FOOT));
    capt_run(2000);
    return hom_wave();
}

/* A computer that is allied with the first one, with a wave of so many at rest at (CAPT_BASE, 1400). */
static botCaptain_t *hal_ally(int size) {
    player_t *ally = &game.clients[HOM_ALLY].ps, *enemy = &game.clients[CAPT_FOE].ps;
    hom_ally(true);
    G_SetPlayerAlliance(ally, enemy, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(enemy, ally, ALLIANCE_PASSIVE, false);
    FOR_LOOP(i, size) capt_unit(CAPT_BASE + 40.0f * i, 1400, HOM_ALLY);
    T_ASSERT(G_BotStart(ally, "test_idle.ai", BOT_MELEE));
    G_BotCreateCaptains(ally);
    G_BotSetCaptainHome(ally, 1, CAPT_BASE, 1400);
    G_BotTeleportCaptain(ally, CAPT_BASE, 1400);
    G_BotInitAssault(ally);
    T_ASSERT(G_BotAddAssault(ally, size, CAPT_FOOT));
    capt_run(2000);
    return level.bots[HOM_ALLY].captains + BOT_CAPTAIN_ATTACK;
}

/* On its way out the wave comes back for its town, but not one that its script has sent to die. */
TEST(wc3_home_army_alarm, a_suicide_wave_goes_on) {
    FOR_LOOP(suicide, 2) {
        player_t *player = hom_world(5, true);
        botCaptain_t const *wave = hal_wave(player);
        hom_building(MAKEFOURCC('h','h','o','u'), CAPT_FOE, CAPT_BASE + 2000, 0);
        if (suicide) T_ASSERT(G_BotSuicidePlayer(player, CAPT_FOE, false));
        else G_BotCaptainAttack(player, CAPT_BASE + 2000, 0);
        capt_run(1000);
        hom_hall()->health.value = HAL_RUIN;
        hal_attacker(CAPT_BASE - 300, -900);
        T_EQ(wave->called, !suicide);
        T_EQ(capt_issued(wave->units[0], "AImove", CAPT_BASE - 300, -900), !suicide);
        hom_done();
    }
}

/* A wave in a fight goes on with that and comes for its town once it is over. */
TEST(wc3_home_army_alarm, a_wave_in_a_fight_comes_after_it) {
    player_t *player = hom_world(5, true);
    botCaptain_t const *wave = hal_wave(player);
    G_BotCaptainAttack(player, CAPT_BASE + 2000, 0);
    capt_run(3000);
    edict_t *own = capt_idler(wave->at.x + 200, 0);
    capt_run(1000);
    T_EQ(wave->foe, own);
    hom_hall()->health.value = HAL_RUIN;
    hal_attacker(CAPT_BASE - 300, -900);
    T_ASSERT(wave->called);
    FOR_EACH_ARRAY(edict_t *const, member, wave->units) T_EQ((*member)->goalentity, own);
    T_Damage(own, wave->units[0], CAPT_LASTS + 1);
    FOR_EACH_ARRAY(edict_t *const, member, wave->units) T_ASSERT(capt_issued(*member, "AImove", CAPT_BASE - 300, -900));
    hom_done();
}

/* A wave that has waited for one of its own goes on to the attacker of its town once all are together, with its goal still where
 * it was: 1.29.2's was called to its captain at 14.5 and got "AImove" to him at 16.5 (ai-home-army.j, scene 17). Ours went
 * back to its place with "move", as a campaign's does (0xad21a0). The hall stands too far from them for its call for help,
 * which a computer's units hear 900 away. */
TEST(wc3_home_army_alarm, a_wave_together_again_goes_to_the_attacker) {
    FOR_LOOP(melee, 2) {
        botCaptain_t const *wave = hal_wave(hom_world(5, melee));
        float const goal = wave->goal.x;
        capt_put(hom_hall(), CAPT_BASE - 1100, 0);
        edict_t *foe = hal_attacker(CAPT_BASE, 1500);
        capt_put(wave->units[0], CAPT_BASE + 1120, 0);
        capt_run(1000);
        T_EQ(G_BotCaptainMissing(wave), 1u);
        T_ASSERT(!wave->called);
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
        T_EQ(G_BotCaptainMissing(wave), 0u);
        T_EQ(wave->called, melee);
        T_FEQ(wave->goal.x, goal, 0.01f);
        FOR_EACH_ARRAY(edict_t *const, member, wave->units)
            T_ASSERT(capt_issued(*member, melee ? "AImove" : "move", CAPT_BASE, melee ? 1500 : 0));
        hom_done();
    }
}

/* The computer of a melee script calls its computer allies' waves too, if it is serious and they are three or more. */
TEST(wc3_home_army_alarm, an_allys_wave_comes_too) {
    static struct { int size; bool melee, serious; } const cases[] = {
        { 3, true, true },
        { 2, true, true },
        { 3, false, true },
        { 3, true, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        hom_world(3, cases[i].melee);
        botCaptain_t const *wave = hal_ally(cases[i].size);
        if (cases[i].serious) hom_hall()->health.value = HAL_RUIN;
        edict_t *foe = hal_attacker(CAPT_BASE - 300, -900);
        T_EQ(wave->called, i == 0);
        T_EQ(capt_issued(wave->units[0], "AImove", CAPT_BASE - 300, -900), i == 0);
        T_EQ(G_BotThreatFoe(level.bots + HOM_ALLY), i == 0 ? foe : NULL);
        G_BotStop(HOM_ALLY);
        hom_done();
    }
}

/* All of them walk to the first one, their captain with them, who has him for his enemy. A second one is heard if he is nearer
 * to the captain then, but not before the next even second: all of them get "attack" at the first one's place. He is the town's
 * attacker from his blow on, and when the first one is gone they go on to him. After a Hero he is not, and they go home. */
TEST(wc3_home_army_alarm, a_nearer_attacker_is_next) {
    static struct { vec2_t at; uint32_t wait; bool hero, heard; } const cases[] = {
        { { CAPT_BASE + 600, 700 }, 2200, false, true },
        { { CAPT_BASE + 600, 700 }, 0, false, false },
        { { CAPT_BASE + 600, 1100 }, 2200, false, false },
        { { CAPT_BASE + 600, 700 }, 2200, true, true },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        vec2_t const at = cases[i].at, next = i == 0 ? at : MAKE(vec2_t, CAPT_BASE, 0);
        hom_world(3, true);
        edict_t *first = capt_idler(CAPT_BASE + HOM_FAR, 0);
        if (cases[i].hero) first->class_id = HAL_PALADIN, first->data.UnitBalance = &hal_hero;
        T_Damage(hom_hall(), first, 5);
        capt_run(cases[i].wait);
        edict_t *second = hal_attacker(at.x, at.y);
        capt_run(200);
        T_EQ(G_BotThreatFoe(level.bots + CAPT_BOT), i == 0 ? second : first);
        T_ASSERT(hom_all(cases[i].heard ? "attack" : "AImove", CAPT_BASE + HOM_FAR, 0));
        G_DeferScriptUnitRemoval(first);
        T_ASSERT(hom_all("AImove", next.x, next.y));
        hom_done();
    }
}

/* With its units at rest round it the captain sets out half a second after them: one that had walked on alone was 1171 from its
 * home 4.9 s after the alarm (ai-home-late.j, scene 4). So at the look 3 s after a hit from afar it is not away from its home
 * yet, and though it lets him go they walk on without a word (ally-defend.j, scene 4). One whose units still come to it sets
 * out at once and calls them all home then (scene 7). Ours always did, in the middle of the way to a player it helps. */
TEST(wc3_home_army_alarm, the_captain_sets_out_after_its_units) {
    FOR_LOOP(coming, 2) {
        player_t *player = hom_world(coming ? 0 : 3, true);
        FOR_LOOP(i, coming ? 3 : 0) hom_made(CAPT_BASE + 900, 40.0f * i);
        if (coming) capt_run(2000);
        FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units) T_EQ(!!G_GetCurrentOrderId(*member), coming);
        float const home = hom_guards()->at.x;
        T_Damage(hom_hall(), capt_idler(CAPT_BASE + HOM_FAR, 0), 5);
        capt_run(400);
        T_EQ(hom_guards()->at.x > home, coming);
        capt_run(2600);
        T_ASSERT(hom_all("AImove", CAPT_BASE + HOM_FAR, 0));
        T_ASSERT(G_BotCaptainInCombat(player, false));
        capt_run(100);
        T_ASSERT(!G_BotCaptainInCombat(player, false));
        T_ASSERT(!G_BotTownThreatened(player));
        T_ASSERT(coming ? hom_all("move", CAPT_BASE, 0) : hom_all("AImove", CAPT_BASE + HOM_FAR, 0));
        capt_run(2500);
        T_EQ(hom_all("attack", CAPT_BASE + HOM_FAR, 0), !coming);
        hom_done();
    }
}

/* He flies, and one of three can hit him. The other two go to him like that one, and stay there with their captain. */
TEST(wc3_home_army_alarm, who_cannot_hit_him_comes_along) {
    hom_world(3, true);
    hom_guards()->units[1]->unit_state->attack1.targetsAllowed |= WC3_TARGET_FLAG_AIR;
    uint32_t const from = level.events.write;
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    foe->targtype = TARG_AIR;
    FOR_LOOP(i, 12) {
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
    }
    T_EQ(hom_guards()->units[1]->goalentity, foe);
    FOR_EACH_ARRAY(edict_t *const, member, hom_guards()->units) {
        T_ASSERT(Vector2_distance(&(*member)->s.origin2, &foe->s.origin2) < BOT_CAPTAIN_THERE);
        T_ASSERT(!strncmp(capt_orders(*member, from), "851988@300 ", 11));
    }
    hom_done();
}
#endif
