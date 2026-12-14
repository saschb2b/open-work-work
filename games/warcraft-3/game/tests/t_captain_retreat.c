#ifdef BZ_TESTS

/* #1621: when an outnumbered attack captain turns home. 1.29.2, measured on the Plunder Isle walkback kit
 * (docs/games/warcraft-3/player-ai-captain-measured.md): a computer's four Footmen sent with CaptainAttack at
 * Footmen standing at the goal turned home at the first hit against 6, 8, 12 and 16 (enemy life 1.5 times their own
 * and more), fought on against 1, 3, 4 and 5, and turned home mid-fight once losses tipped the sums to 1.5. */

#include "test.h"
#include "t_utils.h"

#define CR_FOOT MAKEFOURCC('h', 'f', 'o', 'o')
#define CR_BOT 2 // player slot; the computer whose captain attacks
#define CR_FOE 1 // player slot; the Footmen standing at the goal
#define CR_LIFE 420.0f // hit points; a Footman's
#define CR_GOAL 600.0f // distance; the captain's goal east of its Footmen, where the enemy stands
#define CR_HOME -1500.0f // distance; the attack captain's home west of its Footmen
#define CR_CREEP_GAP 1000.0f // distance; Plunder Isle's idle Murlocs stood 1080 to 1320 from the fight, past acquiring it
#define CR_FRAMES 600 // frames; 60 s, past 1.29.2's mid-fight retreat against five 25 s after the first hit

static UnitWeapons_t const cr_weapons = { .attacksEnabled = 1 };

static edict_t *cr_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(CR_FOOT, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = CR_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->runtime.acquisition_range = 500.0f;
    unit->data.UnitWeapons = &cr_weapons;
    /* A Footman's weapon from 1.29.2's UnitWeapons.slk: 12-13 damage every 1.35 s at melee range. */
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11, .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    G_InitUnitOrders(unit);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* What one fight showed: the frames from the first hit one of its Footmen took to the captain's turn home (-1 when it
 * fought on, -2 when it turned before any hit), and where it sent its Footmen. */
typedef struct {
    int after_hit;
    vec2_t walk_to;
} crResult_t;

static bool cr_hit(botCaptain_t const *captain) {
    FOR_EACH_ARRAY(edict_t *, member, captain->units)
        if ((*member)->health.value < CR_LIFE) return true;
    return false;
}

/* Four computer Footmen sent at `foes` enemy Footmen in the stock script's order: home first, then the assault, with
 * `creeps` idle Neutral Hostile Footmen standing CR_CREEP_GAP north of the goal. */
static crResult_t cr_fight(int foes, int creeps) {
    player_t *player = &game.clients[CR_BOT].ps;
    botCaptain_t *captain = level.bots[CR_BOT].captains + BOT_CAPTAIN_ATTACK;
    crResult_t result = { .after_hit = -1 };
    int first_hit = -1;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 4) cr_unit(-32.0f * (i % 2), 32.0f * (i / 2), CR_BOT);
    FOR_LOOP(i, foes) cr_unit(CR_GOAL + 40.0f * (i % 4), -60.0f + 40.0f * (i / 4), CR_FOE);
    FOR_LOOP(i, creeps) cr_unit(CR_GOAL + 40.0f * i, CR_CREEP_GAP, PLAYER_NEUTRAL_AGGRESSIVE);
    G_SetPlayerAlliance(player, &game.clients[CR_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[CR_FOE].ps, player, ALLIANCE_PASSIVE, false);
    T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_CAMPAIGN));
    level.bots[CR_BOT].flags |= BOT_GROUPS_FLEE;
    G_BotCreateCaptains(player);
    G_BotSetCaptainHome(player, 1, CR_HOME, 0);
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 4, CR_FOOT));
    G_BotCaptainAttack(player, CR_GOAL, 0);
    FOR_LOOP(frame, CR_FRAMES) {
        level.time += FRAMETIME;
        G_BotRunFrame();
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        if (first_hit < 0 && cr_hit(captain)) first_hit = frame;
        if (captain->state != BOT_CAPTAIN_RETREATING) continue;
        result.after_hit = first_hit < 0 ? -2 : frame - first_hit;
        result.walk_to = captain->units[0]->goalentity->s.origin2;
        return result;
    }
    return result;
}

/* Against twelve Footmen (enemy life three times its own) the captain turns home at the first hit one of its Footmen
 * takes, not when they pick their targets (1.29.2: attack order at 7.51 s, hit and turn at 8.31 s), to the home the
 * script gave it before InitAssault. */
TEST(wc3_captain_retreat, outnumbered_three_to_one_turns_home) {
    crResult_t result = cr_fight(12, 0);
    T_ASSERT(result.after_hit >= 0 && result.after_hit <= 1);
    T_FEQ(result.walk_to.x, CR_HOME, 1.0f);
    T_FEQ(result.walk_to.y, 0.0f, 1.0f);
}

/* Against six (enemy life exactly 1.5 times its own) the first hit taken tips the sums (1.29.2: in that tick). */
TEST(wc3_captain_retreat, even_odds_and_a_half_turn_home_at_the_first_hit) {
    crResult_t result = cr_fight(6, 0);
    T_ASSERT(result.after_hit >= 0 && result.after_hit <= 1);
}

/* Against five it fights on at first and turns home once losses tip the sums (1.29.2: 831 vs 1374 life, 25 s in). */
TEST(wc3_captain_retreat, five_turn_home_mid_fight) {
    T_ASSERT(cr_fight(5, 0).after_hit > 50);
}

/* Two idle creeps near the fight do not count: against five with two Murlocs about 1000 away 1.29.2 fought on at
 * the first hits, where counting them would have tipped the sums. */
TEST(wc3_captain_retreat, idle_creeps_near_the_fight_do_not_count) {
    T_ASSERT(cr_fight(5, 2).after_hit > 50);
}

/* Against three Footmen it fights on. */
TEST(wc3_captain_retreat, outnumbering_its_foe_fights_on) {
    T_EQ(cr_fight(3, 0).after_hit, -1);
}
#endif
