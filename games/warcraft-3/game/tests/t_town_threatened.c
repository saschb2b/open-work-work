/* #2908. When TownThreatened answers true, measured in 1.29.2 with tools/parity/probes/town-threatened.j
 * (docs/games/warcraft-3/ai-town-threatened.md). Ours answered for any attack order on any owned unit anywhere, so a
 * computer whose army fought in the field built towers and held its attacks for most of the game. */
#ifdef BZ_TESTS
#include "test.h"
#include "guard_terrain.h"
#include "../skills/s_skills.h"
#include "../ai/bot_threat.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);
void unit_die(edict_t *self, edict_t *attacker);

#define TTH_BOT 2 // the computer's player slot
#define TTH_FOE 1 // an enemy's player slot
#define TTH_FAR 1900.0f // world units from the town's Farm, inside the fixture's terrain and past any reach measured

static edict_t *tth_farm, *tth_foe;
static UnitBalance_t const tth_farm_row = { .collision = 72 };

static edict_t *tth_unit(uint32_t player, uint32_t class_id, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1000; /* survives the test's hits */
    unit->stand = unit_stand;
    unit->die = unit_die;
    unit->targtype = TARG_GROUND;
    gi.LinkEntity(unit);
    return unit;
}

/* A computer's Farm (collision 72) at (-1800, 0) and an enemy Footman out of everyone's reach. */
static void tth_world(bool melee, bool captains) {
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 100; /* any frame before the first whole second */
    ((mapInfo_t *)level.mapinfo)->players[TTH_BOT].playerType = kPlayerTypeComputer;
    game.clients[TTH_BOT].jass.controller = 1;
    game.clients[TTH_BOT].ps.number = TTH_BOT;
    game.clients[TTH_FOE].ps.number = TTH_FOE;
    G_SetPlayerAlliance(&game.clients[TTH_BOT].ps, &game.clients[TTH_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[TTH_FOE].ps, &game.clients[TTH_BOT].ps, ALLIANCE_PASSIVE, false);
    tth_farm = tth_unit(TTH_BOT, MAKEFOURCC('h','h','o','u'), -1800, 0);
    tth_farm->s.flags |= EF_BUILDING;
    tth_farm->data.UnitBalance = &tth_farm_row;
    tth_farm->collision = 64; /* half its pathing core, which the reach must not use */
    tth_foe = tth_unit(TTH_FOE, MAKEFOURCC('h','f','o','o'), -1800, 1900);
    T_ASSERT(G_BotStart(&game.clients[TTH_BOT].ps, "test_idle.ai", BOT_MELEE));
    level.bots[TTH_BOT].threat.melee = melee; /* SetMeleeAI, not how the script was started */
    G_BotStopGathering(&game.clients[TTH_BOT].ps); /* common.ai's InitAI */
    if (captains) G_BotCreateCaptains(&game.clients[TTH_BOT].ps); /* a melee script's looks fall on x.1 s from here */
}

static void tth_done(void) {
    G_BotStop(TTH_BOT);
    game.clients[TTH_BOT].jass.controller = 0;
    reset_entities();
}

static bool tth_is(void) { return G_BotTownThreatened(&game.clients[TTH_BOT].ps); }

static void tth_run_to(uint32_t ms) {
    while (level.time < ms) {
        level.time += FRAMETIME;
        G_BotRunFrame();
    }
}

/* One hit at `ms`, then the answer on the same frame. */
static bool tth_hit(uint32_t ms, edict_t *victim, edict_t *source) {
    tth_run_to(ms);
    T_Damage(victim, source, 5);
    return tth_is();
}

/* An attack order alone is no threat, the hit is. A campaign script's answer ends at the next even game second. */
TEST(wc3_town_threatened, a_hit_counts_until_the_next_even_second) {
    tth_world(false, true);
    order_attack(tth_foe, tth_farm);
    T_ASSERT(!tth_is());
    T_ASSERT(tth_hit(4500, tth_farm, tth_foe));
    tth_run_to(5900);
    T_ASSERT(tth_is());
    tth_run_to(6000);
    T_ASSERT(!tth_is());
    T_ASSERT(tth_hit(7900, tth_farm, tth_foe));
    tth_run_to(8000);
    T_ASSERT(!tth_is());
    tth_done();
}

/* The defence captain of a melee script takes the attacker as his enemy at his next look, once a second from CreateCaptains,
 * and the answer lasts three more looks, 27.102 s to 30.625 with captains from 5.6 s. Each further hit starts the three
 * anew: with hits from 6.5 to 11.5 s it ended at 14.5 (ai-home-army.j, scenes 9 and 21). One that an even second ends
 * first does not last, 19.805 to 20.023. */
TEST(wc3_town_threatened, a_melee_answer_lasts_three_looks) {
    tth_world(true, true);
    T_ASSERT(tth_hit(4900, tth_farm, tth_foe));
    tth_run_to(8000);
    T_ASSERT(tth_is());
    tth_run_to(8100);
    T_ASSERT(!tth_is());
    T_ASSERT(tth_hit(10900, tth_farm, tth_foe));
    T_ASSERT(tth_hit(12100, tth_farm, tth_foe));
    tth_run_to(15000);
    T_ASSERT(tth_is());
    tth_run_to(15100);
    T_ASSERT(!tth_is());
    T_ASSERT(tth_hit(17600, tth_farm, tth_foe));
    tth_run_to(18000);
    T_ASSERT(!tth_is());
    tth_done();
}

/* A unit made while the script runs belongs to its army: hit in the field it is no threat to the town, only within 899
 * of an owned building's collision. The two hits are half a second apart, the pause between two calls of a computer's. */
TEST(wc3_town_threatened, a_hit_on_the_army_counts_only_near_a_building) {
    tth_world(true, true);
    edict_t *unit = unit_create(TTH_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -1800 + 980, 0), 270);
    unit->health.value = 1000;
    T_ASSERT(!tth_hit(1100, unit, tth_foe));
    unit->s.origin2 = MAKE(vec2_t, -1800 + 965, 0);
    gi.LinkEntity(unit);
    T_ASSERT(tth_hit(1600, unit, tth_foe));
    tth_run_to(2000);
    T_ASSERT(!tth_is());
    /* Another player's building is no town of its own. */
    edict_t *other = tth_unit(TTH_FOE, MAKEFOURCC('h','h','o','u'), TTH_FAR - 1800, 0);
    other->s.flags |= EF_BUILDING;
    unit->s.origin2 = MAKE(vec2_t, TTH_FAR - 1800, 100);
    gi.LinkEntity(unit);
    T_ASSERT(!tth_hit(2100, unit, tth_foe));
    tth_done();
}

/* Anything of the town will do, not only a building: beside a worker the army's Footman counts within 899 of its
 * collision, 912 from a Peasant (16) and not 920. */
TEST(wc3_town_threatened, a_hit_on_the_army_counts_beside_a_worker) {
    static UnitBalance_t const peasant = { .collision = 16 };
    tth_world(false, true);
    edict_t *worker = unit_create(TTH_BOT, MAKEFOURCC('h','p','e','a'), &MAKE(vec2_t, TTH_FAR - 1800, 0), 270);
    edict_t *unit = unit_create(TTH_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, TTH_FAR - 1800, 920), 270);
    worker->data.UnitBalance = &peasant;
    unit->health.value = 1000;
    T_ASSERT(!tth_hit(500, unit, tth_foe));
    unit->s.origin2 = MAKE(vec2_t, TTH_FAR - 1800, 912);
    gi.LinkEntity(unit);
    T_ASSERT(tth_hit(1000, unit, tth_foe));
    tth_done();
}

/* Without StopGathering only a captain's units are the army: a new Footman counts wherever it is hit. */
TEST(wc3_town_threatened, a_script_that_gathers_leads_only_its_captains_units) {
    tth_world(true, true);
    level.bots[TTH_BOT].threat.leads = false;
    edict_t *unit = unit_create(TTH_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, TTH_FAR - 1800, 0), 270);
    unit->health.value = 1000;
    T_ASSERT(tth_hit(500, unit, tth_foe));
    tth_run_to(6000);
    T_ASSERT(G_BotAddAssault(&game.clients[TTH_BOT].ps, 1, MAKEFOURCC('h','f','o','o')));
    T_ASSERT(!tth_hit(6500, unit, tth_foe));
    tth_done();
}

/* A captain's member the script took with AddAssault counts as the army too; a unit older than the script and a worker
 * count wherever they stand. */
TEST(wc3_town_threatened, only_the_army_is_held_to_the_town) {
    tth_world(false, true);
    edict_t *old = tth_unit(TTH_BOT, MAKEFOURCC('h','f','o','o'), TTH_FAR - 1800, 0);
    T_ASSERT(tth_hit(500, old, tth_foe));
    tth_run_to(2000);
    T_ASSERT(G_BotAddAssault(&game.clients[TTH_BOT].ps, 1, MAKEFOURCC('h','f','o','o')));
    T_ASSERT(!tth_hit(2100, old, tth_foe));
    edict_t *worker = unit_create(TTH_BOT, MAKEFOURCC('h','p','e','a'), &MAKE(vec2_t, TTH_FAR - 1800, 200), 270);
    worker->health.value = 1000;
    T_ASSERT(tth_hit(2200, worker, tth_foe));
    tth_done();
}

/* Own units, allies and Neutral Passive are no threat, creeps are. */
TEST(wc3_town_threatened, only_an_enemy_threatens) {
    tth_world(false, true);
    edict_t *own = tth_unit(TTH_BOT, MAKEFOURCC('h','f','o','o'), -1800, 300);
    edict_t *passive = tth_unit(PLAYER_NEUTRAL_PASSIVE, MAKEFOURCC('h','f','o','o'), -1800, 500);
    edict_t *creep = tth_unit(PLAYER_NEUTRAL_AGGRESSIVE, MAKEFOURCC('h','f','o','o'), -1800, 700);
    T_ASSERT(!tth_hit(100, tth_foe, own)); /* nor its own unit's attack on an enemy */
    T_ASSERT(!tth_hit(200, tth_farm, own));
    T_ASSERT(!tth_hit(300, tth_farm, passive));
    G_SetPlayerAlliance(&game.clients[TTH_BOT].ps, &game.clients[TTH_FOE].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[TTH_FOE].ps, &game.clients[TTH_BOT].ps, ALLIANCE_PASSIVE, true);
    T_ASSERT(!tth_hit(400, tth_farm, tth_foe));
    G_SetPlayerAlliance(&game.clients[TTH_BOT].ps, &game.clients[TTH_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[TTH_FOE].ps, &game.clients[TTH_BOT].ps, ALLIANCE_PASSIVE, false);
    T_ASSERT(tth_hit(500, tth_farm, creep));
    tth_done();
}

/* The attacker's death ends it at once (221.313 s), and a lethal hit on a worker still counts. */
TEST(wc3_town_threatened, ends_with_its_attacker) {
    tth_world(false, true);
    edict_t *worker = tth_unit(TTH_BOT, MAKEFOURCC('h','p','e','a'), TTH_FAR - 1800, 0);
    worker->health.value = 1;
    T_ASSERT(tth_hit(200, worker, tth_foe));
    tth_foe->health.value = 0;
    tth_foe->svflags |= SVF_DEADMONSTER;
    T_ASSERT(!tth_is());
    tth_done();
}

/* While the computer's own units fight the attacker the answer stays, 204.945 to 221.313 s in 1.29.2, and ends at the
 * next even second after they stop. */
TEST(wc3_town_threatened, stays_while_the_army_fights_the_attacker) {
    tth_world(false, true);
    edict_t *unit = unit_create(TTH_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -1800, 1600), 270);
    unit->health.value = 1000;
    unit->unit_state->attack1.type = ATK_NORMAL;
    unit->unit_state->attack1.range = 90; /* a Footman's */
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    unit->data.UnitWeapons = &(UnitWeapons_t const){ .attacksEnabled = 1 };
    T_ASSERT(tth_hit(500, tth_farm, tth_foe));
    order_attack(unit, tth_foe);
    T_EQ(unit->goalentity, tth_foe);
    unit->s.origin2 = MAKE(vec2_t, -1800, 1000); /* still on its way at the even second: it holds nothing */
    tth_run_to(2000);
    T_ASSERT(!tth_is());
    T_ASSERT(tth_hit(2500, tth_farm, tth_foe));
    unit->s.origin2 = MAKE(vec2_t, -1800, 1820);
    tth_run_to(6500);
    T_ASSERT(tth_is());
    order_stop(unit);
    tth_run_to(7900);
    T_ASSERT(tth_is());
    tth_run_to(8000);
    T_ASSERT(!tth_is());
    tth_done();
}

/* Two thirds of a minute under attack never turned it true for a script without CreateCaptains. */
TEST(wc3_town_threatened, needs_the_captains) {
    tth_world(false, false);
    T_ASSERT(!tth_hit(500, tth_farm, tth_foe));
    G_BotCreateCaptains(&game.clients[TTH_BOT].ps);
    T_ASSERT(tth_hit(1000, tth_farm, tth_foe));
    tth_done();
}

/* A save between two of a melee script's looks keeps the attacker and how long the answer still runs. */
TEST(wc3_town_threatened, survives_a_save) {
    PATHSTR file;
    strlcpy(file, Test_TempPath("town-threatened.bin"), sizeof(file));
    tth_world(true, true);
    uint32_t const foe = (uint32_t)(tth_foe - g_edicts);
    T_ASSERT(tth_hit(500, tth_farm, tth_foe));
    tth_run_to(1500);
    T_ASSERT(WriteGame(file));
    tth_run_to(4100);
    T_ASSERT(!tth_is());
    T_ASSERT(ReadGame(file));
    remove(file);
    T_EQ(level.bots[TTH_BOT].threat.unit, g_edicts + foe);
    T_ASSERT(tth_is());
    tth_run_to(4000);
    T_ASSERT(tth_is());
    tth_run_to(4100);
    T_ASSERT(!tth_is());
    tth_done();
}
#endif
