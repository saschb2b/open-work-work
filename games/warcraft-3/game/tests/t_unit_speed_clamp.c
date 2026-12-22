#ifdef BZ_TESTS
/* The limits a unit's movement speed is held to. Retail 1.29.2's Units\MiscGame.txt sets MinUnitSpeed=150,
 * MaxUnitSpeed=400, MinBldgSpeed=25 and MaxBldgSpeed=400, and Units\UnitBalance.slk gives a unit type its own minSpd
 * or maxSpd (critters 100, the Naga Sea Witch 522). The engine multiplied its modifiers and used the product as it
 * came: a Footman (270) under Slow (Aslo DataA 0.6) walked at 108, a Blademaster (320) under level 3 Endurance Aura
 * (AOae DataA 0.3) ran at 416, and at 494 with Boots of Speed (AIms DataA 60). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows the tests read, at their retail values: Slow, Endurance Aura's level 3 as a unit ability, Boots of Speed.
 * Cripple is not retail's 0.75: at 1.5 it takes all of a unit's speed without holding the unit. */
static char const speed_abilities[] =
    "ID;PWXL;N;EBB;Y5;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y2;X1;K\"Aslo\"\nC;Y2;X2;K\"Aslo\"\nC;Y2;X4;K0.6\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"AOr2\"\nC;Y3;X2;K\"AOae\"\nC;Y3;X3;K900\nC;Y3;X4;K0.3\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"AIms\"\nC;Y4;X2;K\"AIms\"\nC;Y4;X4;K60\nC;Y4;X5;K1\n"
    "C;Y5;X1;K\"Acri\"\nC;Y5;X2;K\"Acri\"\nC;Y5;X4;K1.5\nC;Y5;X5;K1\nE\n";

/* One test's world: the ability rows above, the four limits at chosen values, and a map of a chosen w3i format. */
typedef struct {
    slkTestData_t *rows, *old;
    mapInfo_t mapinfo;
    mapInfo_t const *saved;
} speedFix_t;

static void speed_init(speedFix_t *f, float lo, float hi) {
    reset_entities();
    setup_test_world();
    f->rows = parse_slk_string(speed_abilities);
    f->old = G_SetSLKRows("AbilityData", f->rows);
    f->mapinfo = (mapInfo_t){ .fileFormat = 25 };
    f->saved = level.mapinfo;
    level.mapinfo = &f->mapinfo;
    game.constants.minUnitSpeed = lo;
    game.constants.maxUnitSpeed = hi;
    game.constants.minBldgSpeed = 25.0f;
    game.constants.maxBldgSpeed = 400.0f;
}

static void speed_done(speedFix_t *f) {
    level.mapinfo = f->saved;
    G_SetSLKRows("AbilityData", f->old);
    free_slk_rows(f->rows);
}

/* A living unit of player 0 whose type is `row`: its speed, its own limits and whether it is a building. */
static edict_t *speed_unit(UnitBalance_t const *row, float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);

    unit->data.UnitBalance = row;
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 500;
    return unit;
}

/* The speed the unit walks at: unit_movedistance is its step per frame. */
static float speed_of(edict_t *unit) { return unit_movedistance(unit) * (float)FRAMETIME / 10.0f; }

static void speed_wear_boots(edict_t *unit) {
    abilityitem_t boots = S_AbilityItem(FS_SLKKey("AIms"));

    boots.ability->proc(unit, A_ENABLE, &(abilityCall_t){ .item = &boots });
}

TEST(wc3_unit_speed_clamp, slowed_footman_walks_at_the_minimum) {
    static UnitBalance_t const footman = { .speed = 270.0f }, knight = { .speed = 400.0f };
    speedFix_t f;
    edict_t *slow, *fast;

    speed_init(&f, 150.0f, 400.0f);
    slow = speed_unit(&footman, 0);
    fast = speed_unit(&knight, 100);
    T_FEQ(speed_of(slow), 270.0f, 0.01f);
    T_ASSERT(unit_addstatus(slow, "Bslo", 1));
    T_ASSERT(unit_addstatus(fast, "Bslo", 1));
    T_FEQ(speed_of(slow), 150.0f, 0.01f); /* 270 * 0.4 = 108 */
    T_FEQ(speed_of(fast), 160.0f, 0.01f); /* 400 * 0.4: above the minimum, left as it is */
    game.constants.minUnitSpeed = 180.0f; /* not a constant in the code: the limit is the Misc value */
    T_FEQ(speed_of(slow), 180.0f, 0.01f);
    T_FEQ(speed_of(fast), 180.0f, 0.01f);
    speed_done(&f);
}

TEST(wc3_unit_speed_clamp, aura_and_boots_stop_at_the_maximum) {
    static UnitBalance_t const blademaster = { .speed = 320.0f }, chieftain = { .speed = 270.0f };
    static UnitAbilities_t const endurance = { .abilList = "AOr2" };
    speedFix_t f;
    edict_t *hero, *aura;

    speed_init(&f, 150.0f, 400.0f);
    hero = speed_unit(&blademaster, 0);
    aura = speed_unit(&chieftain, 100);
    aura->data.UnitAbilities = &endurance;
    T_FEQ(S_EnduranceMoveBonus(hero), 0.3f, 0.001f);
    T_FEQ(speed_of(aura), 351.0f, 0.01f); /* 270 * 1.3: below the maximum, left as it is */
    T_FEQ(speed_of(hero), 400.0f, 0.01f); /* 320 * 1.3 = 416 */
    speed_wear_boots(hero);
    T_FEQ(unit_status_modifier_total(hero, WC3_STATUS_MOD_MOVE_SPEED_FLAT), 60.0f, 0.001f);
    T_FEQ(speed_of(hero), 400.0f, 0.01f); /* (320 + 60) * 1.3 = 494 */
    game.constants.maxUnitSpeed = 450.0f;
    T_FEQ(speed_of(hero), 450.0f, 0.01f);
    game.constants.maxUnitSpeed = 522.0f;
    T_FEQ(speed_of(hero), 494.0f, 0.01f);
    speed_done(&f);
}

/* The minimum is for a unit that can move. A unit without a speed keeps 0, and so does one an effect holds through
 * its speed (Aerial Shackles' Bmlt stuns its target). A unit only slowed to nothing still gets the minimum. */
TEST(wc3_unit_speed_clamp, unit_that_cannot_move_keeps_zero) {
    static UnitBalance_t const tower = { .speed = 0.0f, .isBuilding = true }, footman = { .speed = 270.0f };
    speedFix_t f;
    edict_t *still, *held, *slow;

    speed_init(&f, 150.0f, 400.0f);
    still = speed_unit(&tower, 0);
    held = speed_unit(&footman, 100);
    slow = speed_unit(&footman, 200);
    T_FEQ(speed_of(still), 0.0f, 0.001f);
    T_ASSERT(unit_addstatus(held, "Bmlt", 1));
    T_ASSERT(unit_hasstatusstate(held, WC3_STATUS_STATE_STUNNED));
    T_ASSERT(!S_UnitCanTranslate(held));
    T_FEQ(speed_of(held), 0.0f, 0.001f);
    unit_removestatus(held, unit_findstatus(held, MAKEFOURCC('B','m','l','t')), STATUS_REMOVE_DISPEL);
    T_FEQ(speed_of(held), 270.0f, 0.01f);
    T_NOT_NULL(S_SpellApplyTimedStatus(slow, "Bcri", 1, 30.0f));
    T_FEQ(unit_status_modifier_total(slow, WC3_STATUS_MOD_MOVE_SPEED_PERCENT), -1.5f, 0.001f);
    T_ASSERT(S_UnitCanTranslate(slow));
    T_FEQ(speed_of(slow), 150.0f, 0.01f);
    speed_done(&f);
}

/* An uprooted Ancient is a building that walks: MinBldgSpeed and MaxBldgSpeed are its limits, so its 40 is not
 * raised to a unit's 150. */
TEST(wc3_unit_speed_clamp, building_type_uses_the_building_limits) {
    static UnitBalance_t const ancient = { .speed = 40.0f, .isBuilding = true };
    speedFix_t f;
    edict_t *tree;

    speed_init(&f, 150.0f, 400.0f);
    tree = speed_unit(&ancient, 0);
    T_FEQ(speed_of(tree), 40.0f, 0.01f);
    T_ASSERT(unit_addstatus(tree, "Bslo", 1));
    T_FEQ(speed_of(tree), 25.0f, 0.01f); /* 40 * 0.4 = 16 */
    game.constants.minBldgSpeed = 10.0f;
    T_FEQ(speed_of(tree), 16.0f, 0.01f);
    game.constants.maxBldgSpeed = 30.0f;
    unit_removestatus(tree, unit_findstatus(tree, MAKEFOURCC('B','s','l','o')), STATUS_REMOVE_DISPEL);
    T_FEQ(speed_of(tree), 30.0f, 0.01f);
    speed_done(&f);
}

/* UnitBalance's minSpd and maxSpd replace the Misc limit for that unit type where they are set: a critter (spd 100,
 * minSpd 100) keeps walking at 100, the Naga Sea Witch (spd 405, maxSpd 522) is faster than 400. */
TEST(wc3_unit_speed_clamp, unit_type_limits_replace_the_misc_ones) {
    static UnitBalance_t const critter = { .speed = 100.0f, .minSpeed = 100.0f };
    static UnitBalance_t const witch = { .speed = 405.0f, .maxSpeed = 522.0f }, vulture = { .speed = 100.0f };
    speedFix_t f;
    edict_t *pig, *naga, *bird;

    speed_init(&f, 150.0f, 400.0f);
    pig = speed_unit(&critter, 0);
    naga = speed_unit(&witch, 100);
    bird = speed_unit(&vulture, 200);
    T_FEQ(speed_of(pig), 100.0f, 0.01f);
    T_FEQ(speed_of(naga), 405.0f, 0.01f);
    T_FEQ(speed_of(bird), 150.0f, 0.01f); /* no limit of its own: the Misc minimum lifts its 100 */
    T_ASSERT(unit_addstatus(pig, "Bslo", 1));
    T_FEQ(speed_of(pig), 100.0f, 0.01f);
    speed_wear_boots(naga);
    speed_wear_boots(pig);
    T_FEQ(speed_of(naga), 465.0f, 0.01f);
    T_FEQ(speed_of(pig), 100.0f, 0.01f); /* (100 + 60) * 0.4 = 64 */
    speed_done(&f);
}

/* Where the two limits cross, 1.29.2 holds the unit to the maximum (own-speed-limits.j, #3245): LegoWars' Siege Tower
 * (umas=10) walks at 10, under MinBldgSpeed, its Star Destroyer (umas=120) at 120. The minimum won: 25 and 150. */
TEST(wc3_unit_speed_clamp, maximum_wins_over_a_higher_minimum) {
    static UnitBalance_t const tower = { .speed = 10.0f, .maxSpeed = 10.0f, .isBuilding = true };
    static UnitBalance_t const slow = { .speed = 270.0f, .maxSpeed = 120.0f };
    static UnitBalance_t const fast = { .speed = 270.0f, .minSpeed = 450.0f };
    static UnitBalance_t const crossed = { .speed = 270.0f, .minSpeed = 300.0f, .maxSpeed = 200.0f };
    speedFix_t f;
    edict_t *unit;

    speed_init(&f, 150.0f, 400.0f);
    T_FEQ(speed_of(speed_unit(&tower, 0)), 10.0f, 0.01f);
    T_FEQ(speed_of(speed_unit(&fast, 100)), 400.0f, 0.01f);
    T_FEQ(speed_of(speed_unit(&crossed, 200)), 200.0f, 0.01f);
    unit = speed_unit(&slow, 300);
    T_FEQ(speed_of(unit), 120.0f, 0.01f);
    T_FEQ(S_UnitSetMoveSpeed(unit, 50.0f), 120.0f, 0.01f);
    T_FEQ(S_UnitSetMoveSpeed(unit, 600.0f), 120.0f, 0.01f);
    speed_done(&f);
}

/* MiscGame.txt: "Maps saved with a Reign of Chaos version of the editor will use 25 for the min unit speed value
 * since it wasn't increased to 150 until Frozen Throne." Every retail .w3m is w3i format 18, every .w3x format 25.
 * 1.29.2 does not do that (#1681): on (4)LostTemple.w3m a Footman (270) under Slow, two Slows, Cripple or Slow and
 * Cripple reads 150 from GetUnitMoveSpeed and walks about 150 a second, where this engine used 108, 107, 62 and 25. */
TEST(wc3_unit_speed_clamp, reign_of_chaos_map_uses_the_misc_minimum) {
    static UnitBalance_t const footman = { .speed = 270.0f }, blademaster = { .speed = 320.0f };
    speedFix_t f;
    edict_t *slow, *fast;

    speed_init(&f, 150.0f, 400.0f);
    f.mapinfo.fileFormat = 18;
    T_ASSERT(G_IsReignOfChaosMap(level.mapinfo));
    slow = speed_unit(&footman, 0);
    fast = speed_unit(&blademaster, 100);
    T_ASSERT(unit_addstatus(slow, "Bslo", 1));
    T_FEQ(speed_of(slow), 150.0f, 0.01f); /* 270 * 0.4 = 108 */
    T_NOT_NULL(S_SpellApplyTimedStatus(slow, "Bcri", 1, 30.0f));
    T_FEQ(speed_of(slow), 150.0f, 0.01f);
    speed_wear_boots(fast);
    speed_wear_boots(fast);
    fast->unitinfo.MoveSpeed = 380.0f;
    T_FEQ(speed_of(fast), 400.0f, 0.01f); /* the maximum is the same on every map */
    game.constants.minUnitSpeed = 120.0f; /* the Misc value, also on this map */
    T_FEQ(speed_of(slow), 120.0f, 0.01f);
    speed_done(&f);
}

/* Reads the four limits from a Misc cache holding only `text`, as a map load does after it loaded the Misc tables
 * (war3mapMisc.txt before Units\MiscGame.txt: test_map_launch.c covers that order). */
static bool speed_init_constants(cstring_t text) {
    stbIniCache_t saved = game.config.misc;
    bool loaded;

    game.config.misc = (stbIniCache_t){ 0 };
    loaded = Stb_IniCacheLoadBuffer(&game.config.misc, text);
    G_InitSpeedConstants();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = saved;
    return loaded;
}

TEST(wc3_unit_speed_clamp, map_misc_values_win_over_the_stock_ones) {
    static UnitBalance_t const footman = { .speed = 270.0f }, blademaster = { .speed = 320.0f };
    cstring_t const stock = "[Misc]\nMinUnitSpeed=150\nMaxUnitSpeed=400\nMinBldgSpeed=25\nMaxBldgSpeed=400\n";
    speedFix_t f;
    edict_t *slow, *fast;

    speed_init(&f, 0.0f, 0.0f);
    slow = speed_unit(&footman, 0);
    fast = speed_unit(&blademaster, 100);
    T_ASSERT(unit_addstatus(slow, "Bslo", 1));
    speed_wear_boots(fast);
    fast->unitinfo.MoveSpeed = 400.0f;

    T_ASSERT(speed_init_constants(stock));
    T_FEQ(speed_of(slow), 150.0f, 0.01f);
    T_FEQ(speed_of(fast), 400.0f, 0.01f);

    T_ASSERT(speed_init_constants("[Misc]\nMinUnitSpeed=120\nMaxUnitSpeed=522\nMinBldgSpeed=5\nMaxBldgSpeed=300\n"));
    T_FEQ(game.constants.minBldgSpeed, 5.0f, 0.001f);
    T_FEQ(game.constants.maxBldgSpeed, 300.0f, 0.001f);
    T_FEQ(speed_of(slow), 120.0f, 0.01f);
    T_FEQ(speed_of(fast), 460.0f, 0.01f);

    /* A data set without the keys falls back to MiscGame.txt 1.29.2's values, each key by itself. */
    T_ASSERT(speed_init_constants("[Misc]\nDecayTime=88\nMaxUnitSpeed=431\n"));
    T_FEQ(game.constants.minUnitSpeed, 150.0f, 0.001f);
    T_FEQ(game.constants.maxUnitSpeed, 431.0f, 0.001f);
    T_FEQ(game.constants.minBldgSpeed, 25.0f, 0.001f);
    T_FEQ(game.constants.maxBldgSpeed, 400.0f, 0.001f);
    speed_done(&f);
}
#endif
