#ifdef BZ_TESTS
/*
 * t_splash_targs.c — UnitWeapons.slk splashTargsN decides who a weapon's splash hits.
 *
 * The column is a target list like targsN, with the sides it reaches (enemy, neutral) in the same text. It
 * was read as a number, so every stock row came out as "no list" and splash used the weapon's own targs: a mortar
 * shell never hurt the building beside its impact, a Chimaera's splash hurt buildings, a Frost Wyrm's never reached
 * the air, and a dragon's flame spared its own side. The rows below are shaped like the stock ones.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#define ST(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ST_LIFE 500.0f // hit points; every unit's, above the 100 damage of the one hit a test resolves
#define ST_HIT 100 // damage; the raw roll of that hit

/* Mortar Team, Cannon Tower, Chimaera (attack 2), Frost Wyrm, Red Dragon and a weapon without a splash list. */
static char const st_weapons[] =
    "ID;PWXL;N;EBB;Y7;X6\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"splashTargs1\"\n"
    "C;Y1;X5;K\"targs2\"\nC;Y1;X6;K\"splashTargs2\"\n"
    "C;Y2;X1;K\"hmtm\"\nC;Y2;X2;K3\nC;Y2;X3;K\"ground,debris,tree,wall,item,ward\"\n"
    "C;Y2;X4;K\"ground,structure,debris,tree,wall\"\nC;Y2;X5;K\"structure\"\nC;Y2;X6;K\"_\"\n"
    "C;Y3;X1;K\"hctw\"\nC;Y3;X2;K3\nC;Y3;X3;K\"ground,debris,tree,wall,ward,item\"\n"
    "C;Y3;X4;K\"ground,structure,debris,tree,wall,notself\"\nC;Y3;X5;K\"structure\"\nC;Y3;X6;K\"_\"\n"
    "C;Y4;X1;K\"echm\"\nC;Y4;X2;K2\nC;Y4;X3;K\"structure,debris\"\nC;Y4;X4;K\"_\"\n"
    "C;Y4;X5;K\"ground,item,ward,structure,debris\"\nC;Y4;X6;K\"ground,debris\"\n"
    "C;Y5;X1;K\"ufro\"\nC;Y5;X2;K3\nC;Y5;X3;K\"ground,structure,debris,item,ward\"\n"
    "C;Y5;X4;K\"ground,air,structure,debris,enemy\"\nC;Y5;X5;K\"air\"\nC;Y5;X6;K\"_\"\n"
    "C;Y6;X1;K\"nrwm\"\nC;Y6;X2;K3\nC;Y6;X3;K\"ground,structure,debris,item,ward\"\n"
    "C;Y6;X4;K\"ground,structure,debris\"\nC;Y6;X5;K\"air\"\nC;Y6;X6;K\"_\"\n"
    "C;Y7;X1;K\"nehy\"\nC;Y7;X2;K1\nC;Y7;X3;K\"ground,structure,debris,air,item,ward\"\n"
    "C;Y7;X4;K\"_\"\nC;Y7;X5;K\"_\"\nC;Y7;X6;K\"_\"\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
} splashFixture_t;

/* Player 0 and player 1 are at war; the parsed table replaces the fixture's. */
static void st_begin(splashFixture_t *fix) {
    reset_entities(); setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(st_weapons);
    fix->old = G_SetSLKRows("UnitWeapons", fix->rows);
}

static void st_end(splashFixture_t *fix) {
    G_SetSLKRows("UnitWeapons", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* A unit of `player` that takes a hit unreduced: no armor, the "none" defense type. */
static edict_t *st_unit(uint32_t class_id, uint32_t player, TARGTYPE type, float x) {
    edict_t *ent = alloc_test_unit(class_id, x, 0.0f);
    ent->health.value = ent->health.max_value = ST_LIFE;
    ent->stand = unit_stand;
    ent->svflags |= SVF_MONSTER;
    ent->s.player = player;
    ent->targtype = type;
    ent->unit_state->defense_type = 7;
    ent->unit_state->armor_value = 0.0f;
    return ent;
}

/* The splash profile a projectile of `id`'s weapon carries: the parsed lists and the stock 50/100/150 rings. */
static artillery_t st_profile(uint32_t id, bool second) {
    UnitWeapons_t const *row = G_UnitWeapons(id);
    UnitWeapon_t const *weapon = second ? &row->attack2 : &row->attack1;
    return MAKE(artillery_t, .attack_type = ATK_CHAOS, .area_targets = (uint32_t)weapon->areaTargets, .targets_allowed = (uint32_t)weapon->targetsAllowed, .area_full = 50.0f, .area_medium = 100.0f, .area_small = 150.0f, .factor_medium = 0.5f, .factor_small = 0.25f);
}

/* The list is text: its unit types become the common.j bits, its sides the bits above them, "_" stays no list. */
TEST(wc3_splash_targs, the_column_is_parsed_as_a_target_list) {
    splashFixture_t fix;
    uint32_t const types = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE | WC3_TARGET_FLAG_DEBRIS;

    st_begin(&fix);
    T_EQ((uint32_t)G_UnitWeapons(ST('h','m','t','m'))->attack1.areaTargets, types | WC3_TARGET_FLAG_TREE | WC3_TARGET_FLAG_WALL);
    T_EQ((uint32_t)G_UnitWeapons(ST('h','c','t','w'))->attack1.areaTargets, types | WC3_TARGET_FLAG_TREE | WC3_TARGET_FLAG_WALL);
    T_EQ((uint32_t)G_UnitWeapons(ST('e','c','h','m'))->attack2.areaTargets, WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_DEBRIS);
    T_EQ((uint32_t)G_UnitWeapons(ST('u','f','r','o'))->attack1.areaTargets, types | WC3_TARGET_FLAG_AIR | WC3_SPLASH_FLAG_ENEMY);
    T_EQ(G_UnitWeapons(ST('e','c','h','m'))->attack1.areaTargets, 0);
    T_EQ(G_UnitWeapons(ST('n','e','h','y'))->attack1.areaTargets, 0);
    st_end(&fix);
}

/* Mortar Team: targs1 has no structure, splashTargs1 has. The shell lands on a Footman; the Farm beside it burns. */
TEST(wc3_splash_targs, artillery_splash_damages_a_structure_beside_the_impact) {
    splashFixture_t fix;
    edict_t *mortar, *footman, *farm;

    st_begin(&fix);
    mortar = st_unit(ST('h','m','t','m'), 0, TARG_GROUND, -600.0f);
    footman = st_unit(ST('h','f','o','o'), 1, TARG_GROUND, 0.0f);
    farm = st_unit(ST('h','h','o','u'), 1, TARG_STRUCTURE, 75.0f);
    mortar->data.UnitWeapons = G_UnitWeapons(ST('h','m','t','m'));
    mortar->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_CHAOS, .weapon = WPN_ARTILLERY, .targetsAllowed = (uint32_t)mortar->data.UnitWeapons->attack1.targetsAllowed, .areaFull = 50.0f, .areaMedium = 100.0f, .areaSmall = 150.0f, .factorMedium = 0.5f, .factorSmall = 0.25f);

    S_ResolveArtilleryHit(mortar, footman, ST_HIT);

    T_FEQ(footman->health.value, ST_LIFE - ST_HIT, 0.001f);
    T_FEQ(farm->health.value, ST_LIFE - ST_HIT * 0.5f, 0.001f);
    st_end(&fix);
}

/* Chimaera: targs2 has structure, splashTargs2 is "ground,debris". The building beside the target is not hit, the
 * unit beside it is, and a building the Chimaera aimed at still takes the hit itself. */
TEST(wc3_splash_targs, missile_splash_spares_a_structure_its_list_leaves_out) {
    splashFixture_t fix;
    edict_t *chimaera, *footman, *farm, *other;
    artillery_t profile;

    st_begin(&fix);
    profile = st_profile(ST('e','c','h','m'), true);
    chimaera = st_unit(ST('e','c','h','m'), 0, TARG_AIR, -600.0f);
    footman = st_unit(ST('h','f','o','o'), 1, TARG_GROUND, 0.0f);
    farm = st_unit(ST('h','h','o','u'), 1, TARG_STRUCTURE, 75.0f);
    other = st_unit(ST('h','f','o','o'), 1, TARG_GROUND, -75.0f);

    S_ResolveMissileSplashHit(chimaera, footman, &footman->s.origin2, ST_HIT, &profile);
    T_FEQ(footman->health.value, ST_LIFE - ST_HIT, 0.001f);
    T_FEQ(other->health.value, ST_LIFE - ST_HIT * 0.5f, 0.001f);
    T_FEQ(farm->health.value, ST_LIFE, 0.001f);

    S_ResolveMissileSplashHit(chimaera, farm, &farm->s.origin2, ST_HIT, &profile);
    T_FEQ(farm->health.value, ST_LIFE - ST_HIT, 0.001f);
    st_end(&fix);
}

/* Frost Wyrm: "ground,air,structure,debris,enemy". Its ground attack's splash reaches the Gryphon above the target
 * and no unit of its own side. */
TEST(wc3_splash_targs, an_enemy_list_reaches_the_air_and_spares_the_own_side) {
    splashFixture_t fix;
    edict_t *wyrm, *footman, *gryphon, *ghoul;
    artillery_t profile;

    st_begin(&fix);
    profile = st_profile(ST('u','f','r','o'), false);
    wyrm = st_unit(ST('u','f','r','o'), 0, TARG_AIR, -600.0f);
    footman = st_unit(ST('h','f','o','o'), 1, TARG_GROUND, 0.0f);
    gryphon = st_unit(ST('h','g','r','y'), 1, TARG_AIR, 75.0f);
    ghoul = st_unit(ST('u','g','h','o'), 0, TARG_GROUND, -75.0f);

    S_ResolveMissileSplashHit(wyrm, footman, &footman->s.origin2, ST_HIT, &profile);

    T_FEQ(footman->health.value, ST_LIFE - ST_HIT, 0.001f);
    T_FEQ(gryphon->health.value, ST_LIFE - ST_HIT * 0.5f, 0.001f);
    T_FEQ(ghoul->health.value, ST_LIFE, 0.001f);
    st_end(&fix);
}

/* Red Dragon: "ground,structure,debris" names no side, so the flame burns the dragon's own Ghoul beside the target. */
TEST(wc3_splash_targs, a_list_without_enemy_hits_the_own_side) {
    splashFixture_t fix;
    edict_t *dragon, *footman, *ghoul;
    artillery_t profile;

    st_begin(&fix);
    profile = st_profile(ST('n','r','w','m'), false);
    dragon = st_unit(ST('n','r','w','m'), 0, TARG_AIR, -600.0f);
    footman = st_unit(ST('h','f','o','o'), 1, TARG_GROUND, 0.0f);
    ghoul = st_unit(ST('u','g','h','o'), 0, TARG_GROUND, 75.0f);

    S_ResolveMissileSplashHit(dragon, footman, &footman->s.origin2, ST_HIT, &profile);

    T_FEQ(footman->health.value, ST_LIFE - ST_HIT, 0.001f);
    T_FEQ(ghoul->health.value, ST_LIFE - ST_HIT * 0.5f, 0.001f);
    st_end(&fix);
}

/* Cannon Tower: its list has structure and ends in notself, so a shell landing at its own foot leaves it whole.
 * The Mortar Team's list has no notself, and the team is spared as well: the attacker never takes its own splash
 * (whether retail hurts it there is not established, see attack-damage.md). */
TEST(wc3_splash_targs, notself_spares_the_attacker) {
    splashFixture_t fix;
    edict_t *tower, *farm, *mortar, *footman;
    artillery_t profile;

    st_begin(&fix);
    tower = st_unit(ST('h','c','t','w'), 0, TARG_STRUCTURE, 75.0f);
    farm = st_unit(ST('h','h','o','u'), 0, TARG_STRUCTURE, -75.0f);
    footman = st_unit(ST('h','f','o','o'), 1, TARG_GROUND, 0.0f);
    profile = st_profile(ST('h','c','t','w'), false);
    S_ResolveArtilleryPointHit(tower, footman, &footman->s.origin2, ST_HIT, &profile);
    T_FEQ(footman->health.value, ST_LIFE - ST_HIT, 0.001f);
    T_FEQ(tower->health.value, ST_LIFE, 0.001f);
    T_FEQ(farm->health.value, ST_LIFE - ST_HIT * 0.5f, 0.001f); /* its own Farm is not spared: the list names no side */

    mortar = st_unit(ST('h','m','t','m'), 0, TARG_GROUND, -120.0f);
    profile = st_profile(ST('h','m','t','m'), false);
    S_ResolveArtilleryPointHit(mortar, footman, &footman->s.origin2, ST_HIT, &profile);
    T_FEQ(footman->health.value, ST_LIFE - 2 * ST_HIT, 0.001f);
    T_FEQ(mortar->health.value, ST_LIFE, 0.001f);
    st_end(&fix);
}

/* A weapon with rings and no list (the Hydra's row) keeps the old rule: its own targs, enemies only for a homing
 * missile, never the attacker. */
TEST(wc3_splash_targs, a_weapon_without_a_list_splashes_by_its_own_targets) {
    splashFixture_t fix;
    edict_t *hydra, *footman, *gryphon, *ally;
    artillery_t profile;

    st_begin(&fix);
    profile = st_profile(ST('n','e','h','y'), false);
    hydra = st_unit(ST('n','e','h','y'), 0, TARG_GROUND, 100.0f);
    footman = st_unit(ST('h','f','o','o'), 1, TARG_GROUND, 0.0f);
    gryphon = st_unit(ST('h','g','r','y'), 1, TARG_AIR, 75.0f);
    ally = st_unit(ST('h','f','o','o'), 0, TARG_GROUND, -75.0f);

    S_ResolveMissileSplashHit(hydra, footman, &footman->s.origin2, ST_HIT, &profile);

    T_FEQ(footman->health.value, ST_LIFE - ST_HIT, 0.001f);
    T_FEQ(gryphon->health.value, ST_LIFE - ST_HIT * 0.5f, 0.001f);
    T_FEQ(ally->health.value, ST_LIFE, 0.001f);
    T_FEQ(hydra->health.value, ST_LIFE, 0.001f);
    st_end(&fix);
}

/* A map's object data edits the list as text too (ua1p), like ua1g. */
TEST(wc3_splash_targs, a_map_edits_the_list_as_text) {
    splashFixture_t fix;
    unitModification_t mods[] = { { .modID = ST('u','a','1','p'), .type = mod_string, .data = "ground,air,enemy,neutral" } };
    unitData_t units[] = { { .originalUnitID = ST('h','m','t','m'), .newUnitID = ST('h','0','0','0'), .numbeOfModifications = 1, .modifications = mods } };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 1, .userCreatedUnits = units };
    mapInfo_t const *saved;

    st_begin(&fix);
    saved = level.mapinfo;
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    T_EQ((uint32_t)G_UnitWeapons(ST('h','0','0','0'))->attack1.areaTargets, WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR | WC3_SPLASH_FLAG_ENEMY | WC3_SPLASH_FLAG_NEUTRAL);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    st_end(&fix);
}

#endif
