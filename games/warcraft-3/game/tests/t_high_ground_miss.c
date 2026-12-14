#ifdef BZ_TESTS
/*
 * t_high_ground_miss.c — a ranged attack on a target standing on higher ground can miss.
 *
 * Retail 1.29.2's Units\MiscData.txt sets ChanceToMiss=0.25 ("missile chance to miss if target is moving or on high
 * ground") and MissDamageReduction=0.5 (World Editor: "Combat - Missed Attacks Damage Factor"). The engine read
 * neither, so an Archer, a Rifleman or a tower shooting up a cliff landed every shot. Covered, through the real hit
 * resolver on a map whose east half is two cliff levels up: with ChanceToMiss=1 from a Misc table a missile deals
 * nothing uphill and everything on level ground and downhill; a ranged instant weapon (a Rifleman's), a melee weapon,
 * a flying attacker and a flying target are untouched (#1728: 1.29.2's Riflemen landed 124 of 124 shots uphill); an artillery shell that misses deals the factor's share; without the
 * keys nothing misses; and at the stock 0.25 a seeded series misses about a quarter.
 */
#include "test.h"
#include "../skills/s_skills.h"
#include "games/warcraft-3/common/terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define HG(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define HG_LIFE 500.0f // hit points; every unit's, above the 100 damage of the one hit a test resolves
#define HG_HIT 100 // damage; the roll of that hit, landing whole on a Large unit at armor 0 (Pierce 1.0)
#define HG_DEF_LARGE 2u // WC3 defType index for Large; Pierce deals 1.0 to it, so a hit lands as rolled
#define HG_EDGE 4 // tiles; the map's first raised column, so x from 512 on is high ground
#define HG_LOW 192.0f // world x; a place on the low ground (tile 1)
#define HG_HIGH 832.0f // world x; a place on the high ground (tile 6)
#define HG_SHOTS 2000 // hits; the seeded series, long enough that a quarter is 500 with a deviation of 19

/* Player 0 holds the high ground, player 1 attacks, and they are at war. The Misc table is the only source of the
 * two constants, as after a map load; hg_end puts the test binary's own values back. */
typedef struct { float chance, factor; } hgFix_t;

static bool hg_begin(hgFix_t *fix, cstring_t misc) {
    stbIniCache_t saved = game.config.misc;
    war3mapVertex_t *vertices;
    bool loaded;

    reset_entities(); setup_test_world(); level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    vertices = (war3mapVertex_t *)world.map->vertices;
    FOR_LOOP(i, world.map->width * world.map->height)
        vertices[i].level = i % world.map->width >= HG_EDGE ? 2 : 0;
    *fix = MAKE(hgFix_t, .chance = game.constants.missChance, .factor = game.constants.missFactor);
    game.config.misc = (stbIniCache_t){ 0 };
    loaded = Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    G_InitMissConstants();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = saved;
    return loaded;
}

static void hg_end(hgFix_t const *fix) {
    game.constants.missChance = fix->chance;
    game.constants.missFactor = fix->factor;
    reset_entities(); setup_test_world();
}

/* A ground unit of `player` at world x with an Archer's weapon: a piercing missile, range 500. */
static edict_t *hg_unit(uint32_t class_id, uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(class_id, x, 64.0f);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = HG_LIFE;
    ent->unit_state->armor_value = 0, ent->unit_state->defense_type = HG_DEF_LARGE;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_MISSILE, .range = 500.0f);
    ent->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    return ent;
}

/* The life one hit of `attacker` takes from a fresh unit of player 0 standing at world x. */
static float hg_hit(edict_t *attacker, float x, TARGTYPE type) {
    edict_t *target = hg_unit(HG('h','f','o','o'), 0, x);
    target->targtype = type;
    S_ResolveAttackHit(attacker, target, HG_HIT);
    return HG_LIFE - target->health.value;
}

TEST(wc3_high_ground_miss, the_terrain_fixture_has_two_levels) {
    hgFix_t fix;

    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    T_EQ(CM_GetCliffLevelAtPoint(HG_LOW, 64.0f), 0);
    T_EQ(CM_GetCliffLevelAtPoint(HG_HIGH, 64.0f), 2);
    T_FEQ(game.constants.missChance, 1.0f, 0.0001f);
    T_FEQ(game.constants.missFactor, 0.5f, 0.0001f);
    hg_end(&fix);
}

/* An Archer's missile misses uphill, and only uphill; a Rifleman's instant shot (range 400) never does. This asserted
 * a miss uphill for the instant shot until #1728: 1.29.2 (tools/parity/probes/combat-attacks-2.j) landed 124 of 124
 * Rifleman shots up a cliff and 82 of 116 Archer arrows. */
TEST(wc3_high_ground_miss, a_missile_misses_uphill_and_an_instant_shot_hits) {
    hgFix_t fix;
    edict_t *low, *high;

    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    low = hg_unit(HG('e','a','r','c'), 1, HG_LOW);
    high = hg_unit(HG('e','a','r','c'), 1, HG_HIGH);
    T_FEQ(hg_hit(low, HG_HIGH, TARG_GROUND), 0.0f, 0.001f);
    T_FEQ(hg_hit(low, HG_HIGH, TARG_STRUCTURE), 0.0f, 0.001f); /* a tower on the cliff */
    T_FEQ(hg_hit(low, HG_LOW + 128.0f, TARG_GROUND), (float)HG_HIT, 0.001f);
    T_FEQ(hg_hit(high, HG_HIGH - 128.0f, TARG_GROUND), (float)HG_HIT, 0.001f);
    T_FEQ(hg_hit(high, HG_LOW, TARG_GROUND), (float)HG_HIT, 0.001f); /* downhill */
    low->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_INSTANT, .range = 400.0f);
    T_FEQ(hg_hit(low, HG_HIGH, TARG_GROUND), (float)HG_HIT, 0.001f);
    T_FEQ(hg_hit(low, HG_LOW + 128.0f, TARG_GROUND), (float)HG_HIT, 0.001f);
    hg_end(&fix);
}

/* A Footman's swing and an instant weapon in melee range never roll. */
TEST(wc3_high_ground_miss, a_melee_attacker_is_unaffected) {
    hgFix_t fix;
    edict_t *low;

    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    low = hg_unit(HG('h','f','o','o'), 1, HG_LOW);
    low->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f);
    T_FEQ(hg_hit(low, HG_HIGH, TARG_GROUND), (float)HG_HIT, 0.001f);
    low->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_INSTANT, .range = 100.0f);
    T_FEQ(hg_hit(low, HG_HIGH, TARG_GROUND), (float)HG_HIT, 0.001f);
    hg_end(&fix);
}

/* The air has no high ground: a Gryphon Rider over the low ground hits, and so does an Archer shooting at one. */
TEST(wc3_high_ground_miss, a_flying_unit_on_either_side_is_unaffected) {
    hgFix_t fix;
    edict_t *flyer, *low;

    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    flyer = hg_unit(HG('h','g','r','y'), 1, HG_LOW);
    flyer->targtype = TARG_AIR;
    low = hg_unit(HG('e','a','r','c'), 1, HG_LOW);
    T_FEQ(hg_hit(flyer, HG_HIGH, TARG_GROUND), (float)HG_HIT, 0.001f);
    T_FEQ(hg_hit(low, HG_HIGH, TARG_AIR), (float)HG_HIT, 0.001f);
    T_FEQ(hg_hit(low, HG_HIGH, TARG_GROUND), 0.0f, 0.001f); /* the same Archer still misses a ground unit */
    hg_end(&fix);
}

/* A Mortar Team's shell lands anyway: the unit it was aimed at takes the factor's share, at the stock 0.5 and at a
 * map's 0.3, and all of it on level ground. */
TEST(wc3_high_ground_miss, an_artillery_hit_that_misses_deals_the_factor) {
    static unitAttack_t const shell = {
        .type = ATK_CHAOS,
        .weapon = WPN_ARTILLERY,
        .range = 1150.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND,
        .areaFull = 25.0f,
    };
    hgFix_t fix;
    edict_t *mortar, *target;

    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    mortar = hg_unit(HG('h','m','t','m'), 1, HG_LOW);
    mortar->unit_state->attack1 = shell;
    target = hg_unit(HG('h','f','o','o'), 0, HG_HIGH);
    target->unit_state->defense_type = 7; /* "none", which Chaos damage reaches unscaled */
    S_ResolveArtilleryHit(mortar, target, HG_HIT);
    T_FEQ(target->health.value, HG_LIFE - HG_HIT * 0.5f, 0.001f);
    target = hg_unit(HG('h','f','o','o'), 0, HG_LOW + 256.0f);
    target->unit_state->defense_type = 7;
    S_ResolveArtilleryHit(mortar, target, HG_HIT);
    T_FEQ(target->health.value, HG_LIFE - HG_HIT, 0.001f);
    hg_end(&fix);

    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.3\n"));
    mortar = hg_unit(HG('h','m','t','m'), 1, HG_LOW);
    mortar->unit_state->attack1 = shell;
    target = hg_unit(HG('h','f','o','o'), 0, HG_HIGH);
    target->unit_state->defense_type = 7;
    S_ResolveArtilleryHit(mortar, target, HG_HIT);
    T_FEQ(target->health.value, HG_LIFE - HG_HIT * 0.3f, 0.001f);
    hg_end(&fix);
}

/* A data set without the keys has no miss; a chance outside 0..1 is held to it. */
TEST(wc3_high_ground_miss, absent_keys_mean_no_miss) {
    hgFix_t fix;

    T_ASSERT(hg_begin(&fix, "[Misc]\nMaxUnitSpeed=400\n"));
    T_FEQ(game.constants.missChance, 0.0f, 0.0001f);
    T_FEQ(hg_hit(hg_unit(HG('e','a','r','c'), 1, HG_LOW), HG_HIGH, TARG_GROUND), (float)HG_HIT, 0.001f);
    hg_end(&fix);
    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=7\nMissDamageReduction=-2\n"));
    T_FEQ(game.constants.missChance, 1.0f, 0.0001f);
    T_FEQ(game.constants.missFactor, 0.0f, 0.0001f);
    hg_end(&fix);
}

/* Retail's own value: of 2000 seeded shots uphill about a quarter miss, and the same seed gives the same count. */
TEST(wc3_high_ground_miss, the_stock_chance_misses_about_a_quarter) {
    hgFix_t fix;
    edict_t *low, *target;
    uint32_t misses[2] = { 0, 0 };

    T_ASSERT(hg_begin(&fix, "[Misc]\nChanceToMiss=0.25\nMissDamageReduction=0.5\n"));
    low = hg_unit(HG('e','a','r','c'), 1, HG_LOW);
    target = hg_unit(HG('h','f','o','o'), 0, HG_HIGH);
    FOR_LOOP(run, 2) {
        G_SeedRandom(1292);
        FOR_LOOP(i, HG_SHOTS) {
            target->health.value = target->health.max_value = HG_LIFE;
            S_ResolveAttackHit(low, target, 1);
            if (target->health.value >= HG_LIFE) misses[run]++;
        }
    }
    T_ASSERT(misses[0] > HG_SHOTS / 4 - 60 && misses[0] < HG_SHOTS / 4 + 60);
    T_EQ(misses[0], misses[1]);
    hg_end(&fix);
}
#endif
