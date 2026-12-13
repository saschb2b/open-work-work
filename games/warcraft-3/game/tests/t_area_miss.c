#ifdef BZ_TESTS
/*
 * t_area_miss.c — an area weapon's attack that misses still lands, at the missed-attack damage factor, on the unit it
 * was aimed at and on every unit in its rings alike.
 *
 * Retail 1.29.2's Units\MiscData.txt sets MissDamageReduction=0.5 (World Editor: "Combat - Missed Attacks Damage
 * Factor"), and Blizzard's combat guide gives splash units that get a "Miss!" from Curse, Evasion, Drunken Brawling or
 * Drunken Haze 1/2 damage. Before, Evasion, Drunken Haze and Curse cancelled an area weapon's hit outright, and the
 * high-ground miss halved only the aimed unit's hit while its rings took everything. Covered, through the real splash
 * resolver: a Mortar Team's shell that misses through Evasion, and one that misses uphill, deals half to the aimed unit
 * and half to a unit in its ring; a missile splash does the same; a single-target missile that misses deals nothing;
 * a Misc table's MissDamageReduction=0 makes the missed shell deal nothing at all; and Attack Ground, which has no
 * aimed unit, never rolls.
 */
#include "test.h"
#include "../skills/s_skills.h"
#include "games/warcraft-3/common/terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

#define AM(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AM_LIFE 500.0f // hit points; every unit's, above the 100 damage of the one attack a test resolves
#define AM_HIT 100 // damage; the raw amount of that attack
#define AM_RING 0.4f // factor; the shell's medium ring, deliberately not a stock value
#define AM_NEAR 100.0f // world units; where the ring unit stands from the aimed one, inside the medium ring only
#define AM_EDGE 4 // tiles; the map's first raised column, so x from 512 on is high ground
#define AM_LOW 192.0f // world x; a place on the low ground (tile 1)
#define AM_HIGH 704.0f // world x; a place on the high ground (tile 5), with AM_NEAR east of it still high

/* Evasion at a certain dodge (DataA1=1): the one ability a test gives the aimed unit. */
static char const am_slk[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"AEev\"\nC;Y2;X2;K\"AEev\"\nC;Y2;X3;K1\nC;Y2;X4;K1\nE\n";

/* Player 0 owns the targets, player 1 the attacker, and they are at war; the east half of the map is two cliff levels
 * up. The Misc table is the only source of the two constants, as after a map load; am_end puts everything back. */
typedef struct {
    float chance, factor;
    slkTestData_t *rows, *old_rows;
} amFix_t;

static bool am_begin(amFix_t *fix, cstring_t misc) {
    stbIniCache_t saved = game.config.misc;
    war3mapVertex_t *vertices;
    bool loaded;

    reset_entities(); setup_test_world(); level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    vertices = (war3mapVertex_t *)world.map->vertices;
    FOR_LOOP(i, world.map->width * world.map->height)
        vertices[i].level = i % world.map->width >= AM_EDGE ? 2 : 0;
    *fix = MAKE(amFix_t, .chance = game.constants.missChance, .factor = game.constants.missFactor);
    game.config.misc = (stbIniCache_t){ 0 };
    loaded = Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    G_InitMissConstants();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = saved;
    fix->rows = parse_slk_string(am_slk);
    fix->old_rows = G_SetSLKRows("AbilityData", fix->rows);
    return loaded;
}

static void am_end(amFix_t const *fix) {
    G_SetSLKRows("AbilityData", fix->old_rows); free_slk_rows(fix->rows);
    game.constants.missChance = fix->chance;
    game.constants.missFactor = fix->factor;
    reset_entities(); setup_test_world();
}

/* A ground unit of `player` at world x, defense type "none", which Chaos damage reaches unscaled, with an Archer's
 * missile until a test arms it otherwise. */
static edict_t *am_unit(uint32_t class_id, uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(class_id, x, 64.0f);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = AM_LIFE;
    ent->unit_state->armor_value = 0;
    ent->unit_state->defense_type = 7;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_CHAOS, .weapon = WPN_MISSILE, .range = 500.0f);
    ent->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    memset(ent->unit_state->ranks, 0, sizeof(ent->unit_state->ranks));
    return ent;
}

/* A Mortar Team of player 1 at world x: a Chaos shell whose full ring is 25 and whose medium ring of 150 deals
 * AM_RING. */
static edict_t *am_mortar(uint32_t weapon, float x) {
    edict_t *mortar = am_unit(AM('h','m','t','m'), 1, x);
    mortar->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_CHAOS, .weapon = weapon, .range = 1150.0f,
                                       .targetsAllowed = WC3_TARGET_FLAG_GROUND, .areaFull = 25.0f,
                                       .areaMedium = 150.0f, .factorMedium = AM_RING);
    return mortar;
}

/* The splash profile the shell of `mortar` carries, as the projectile snapshots it at launch. */
static struct artillery_s am_profile(edict_t const *mortar) {
    unitAttack_t const *atk = &mortar->unit_state->attack1;
    return MAKE(struct artillery_s, .attack_type = atk->type, .targets_allowed = atk->targetsAllowed,
                .area_full = atk->areaFull, .area_medium = atk->areaMedium, .factor_medium = atk->factorMedium);
}

static float am_taken(edict_t const *ent) { return AM_LIFE - ent->health.value; }

/* The aimed Demon Hunter dodges the shell: it lands anyway, half on him and half of the ring's share beside him. */
TEST(wc3_area_miss, an_artillery_hit_evaded_deals_half_to_the_aimed_unit_and_its_ring) {
    amFix_t fix;
    edict_t *mortar, *aimed, *ring;

    T_ASSERT(am_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    mortar = am_mortar(WPN_ARTILLERY, AM_LOW);
    aimed = am_unit(AM('E','d','e','m'), 0, AM_LOW + 256.0f);
    aimed->unit_state->ranks[0] = MAKE(heroability_t, .code = AM('A','E','e','v'), .level = 1);
    ring = am_unit(AM('h','f','o','o'), 0, AM_LOW + 256.0f + AM_NEAR);
    S_ResolveArtilleryHit(mortar, aimed, AM_HIT);
    T_FEQ(am_taken(aimed), AM_HIT * 0.5f, 0.001f);
    T_FEQ(am_taken(ring), AM_HIT * AM_RING * 0.5f, 0.001f);
    am_end(&fix);
}

/* Without Evasion the same shell lands whole: the baseline the misses depart from. */
TEST(wc3_area_miss, an_artillery_hit_that_lands_deals_everything) {
    amFix_t fix;
    edict_t *mortar, *aimed, *ring;

    T_ASSERT(am_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    mortar = am_mortar(WPN_ARTILLERY, AM_LOW);
    aimed = am_unit(AM('h','f','o','o'), 0, AM_LOW + 256.0f);
    ring = am_unit(AM('h','f','o','o'), 0, AM_LOW + 256.0f + AM_NEAR);
    S_ResolveArtilleryHit(mortar, aimed, AM_HIT);
    T_FEQ(am_taken(aimed), (float)AM_HIT, 0.001f);
    T_FEQ(am_taken(ring), AM_HIT * AM_RING, 0.001f);
    am_end(&fix);
}

/* A shell fired up the cliff misses: the ring on the high ground takes half its share too, not all of it. */
TEST(wc3_area_miss, a_high_ground_miss_halves_the_ring) {
    amFix_t fix;
    edict_t *mortar, *aimed, *ring;

    T_ASSERT(am_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    mortar = am_mortar(WPN_ARTILLERY, AM_LOW);
    aimed = am_unit(AM('h','f','o','o'), 0, AM_HIGH);
    ring = am_unit(AM('h','f','o','o'), 0, AM_HIGH + AM_NEAR);
    T_EQ(CM_GetCliffLevelAtPoint(AM_HIGH + AM_NEAR, 64.0f), 2);
    S_ResolveArtilleryHit(mortar, aimed, AM_HIT);
    T_FEQ(am_taken(aimed), AM_HIT * 0.5f, 0.001f);
    T_FEQ(am_taken(ring), AM_HIT * AM_RING * 0.5f, 0.001f);
    am_end(&fix);
}

/* A homing missile splash (a Gargoyle's or a Wyvern's kind of weapon) evaded: half on the aimed unit and its ring. */
TEST(wc3_area_miss, a_missile_splash_evaded_deals_half_to_the_aimed_unit_and_its_ring) {
    amFix_t fix;
    edict_t *attacker, *aimed, *ring;
    struct artillery_s profile;

    T_ASSERT(am_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    attacker = am_mortar(WPN_MSPLASH, AM_LOW);
    aimed = am_unit(AM('E','d','e','m'), 0, AM_LOW + 256.0f);
    aimed->unit_state->ranks[0] = MAKE(heroability_t, .code = AM('A','E','e','v'), .level = 1);
    ring = am_unit(AM('h','f','o','o'), 0, AM_LOW + 256.0f + AM_NEAR);
    profile = am_profile(attacker);
    S_ResolveMissileSplashHit(attacker, aimed, &aimed->s.origin2, AM_HIT, &profile);
    T_FEQ(am_taken(aimed), AM_HIT * 0.5f, 0.001f);
    T_FEQ(am_taken(ring), AM_HIT * AM_RING * 0.5f, 0.001f);
    am_end(&fix);
}

/* An Archer's arrow evaded, and one shot up the cliff, deal nothing: a single-target weapon's miss is a miss. */
TEST(wc3_area_miss, a_single_target_missile_that_misses_deals_nothing) {
    amFix_t fix;
    edict_t *archer, *aimed;

    T_ASSERT(am_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    archer = am_unit(AM('e','a','r','c'), 1, AM_LOW);
    aimed = am_unit(AM('E','d','e','m'), 0, AM_LOW + 256.0f);
    aimed->unit_state->ranks[0] = MAKE(heroability_t, .code = AM('A','E','e','v'), .level = 1);
    S_ResolveAttackHit(archer, aimed, AM_HIT);
    T_FEQ(am_taken(aimed), 0.0f, 0.001f);
    aimed = am_unit(AM('h','f','o','o'), 0, AM_HIGH);
    S_ResolveAttackHit(archer, aimed, AM_HIT);
    T_FEQ(am_taken(aimed), 0.0f, 0.001f);
    am_end(&fix);
}

/* A map whose Misc sets the factor to 0: the missed shell lands and hurts nobody, aimed or beside, by either miss. */
TEST(wc3_area_miss, a_zero_factor_makes_the_missed_area_hit_deal_nothing) {
    amFix_t fix;
    edict_t *mortar, *aimed, *ring;

    T_ASSERT(am_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0\n"));
    T_FEQ(game.constants.missFactor, 0.0f, 0.0001f);
    mortar = am_mortar(WPN_ARTILLERY, AM_LOW);
    aimed = am_unit(AM('E','d','e','m'), 0, AM_LOW + 256.0f);
    aimed->unit_state->ranks[0] = MAKE(heroability_t, .code = AM('A','E','e','v'), .level = 1);
    ring = am_unit(AM('h','f','o','o'), 0, AM_LOW + 256.0f + AM_NEAR);
    S_ResolveArtilleryHit(mortar, aimed, AM_HIT);
    T_FEQ(am_taken(aimed), 0.0f, 0.001f);
    T_FEQ(am_taken(ring), 0.0f, 0.001f);
    aimed = am_unit(AM('h','f','o','o'), 0, AM_HIGH);
    ring = am_unit(AM('h','f','o','o'), 0, AM_HIGH + AM_NEAR);
    S_ResolveArtilleryHit(mortar, aimed, AM_HIT);
    T_FEQ(am_taken(aimed), 0.0f, 0.001f);
    T_FEQ(am_taken(ring), 0.0f, 0.001f);
    am_end(&fix);
}

/* Attack Ground up the cliff has no aimed unit, so nothing rolls: every unit at the point takes the whole blast, as
 * 1.29.2's 240 measured shells did (attack-damage.md, Missed area attacks). */
TEST(wc3_area_miss, attack_ground_never_rolls) {
    amFix_t fix;
    edict_t *mortar, *centre, *ring;
    struct artillery_s profile;

    T_ASSERT(am_begin(&fix, "[Misc]\nChanceToMiss=1\nMissDamageReduction=0.5\n"));
    mortar = am_mortar(WPN_ARTILLERY, AM_LOW);
    centre = am_unit(AM('h','f','o','o'), 0, AM_HIGH);
    ring = am_unit(AM('h','f','o','o'), 0, AM_HIGH + AM_NEAR);
    profile = am_profile(mortar);
    S_ResolveArtilleryPointHit(mortar, NULL, &centre->s.origin2, AM_HIT, &profile);
    T_FEQ(am_taken(centre), (float)AM_HIT, 0.001f);
    T_FEQ(am_taken(ring), AM_HIT * AM_RING, 0.001f);
    am_end(&fix);
}
#endif
