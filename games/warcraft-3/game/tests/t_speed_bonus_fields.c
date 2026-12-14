#ifdef BZ_TESTS
/* The movement-speed bonuses read the AbilityData field whose Units\AbilityMetaData.slk label is "Movement Speed
 * Increase". Retail 1.29.2: Wind Walk (AOwk, and the Pandaren's ANwk) keeps its bonus in DataB (0.1/0.4/0.7, the
 * tooltip's "move <AOwk,DataB1,%>% faster"); DataA (0.6) is the transition time. Potion of Speed (AIsp DataA 0.6) and
 * Scroll and Rune of Speed (AIsa, APsa DataA 2) give DataA as a percentage, which the MaxUnitSpeed limit then caps.
 * Frenzy (Afzy) gives DataA attack rate and DataB movement speed (0.25: "movement speed by <Afzy,DataB1,%>%"), not an
 * armor reduction. The engine read Wind Walk's DataA times 0.01, set a unit under a speed item to MaxUnitSpeed
 * whatever its modifiers, and took Frenzy's DataB off the armor. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Stock-shaped rows. A0wk is a map's own Wind Walk on the stock class with a bonus of its own. */
static char const speed_bonus_rows[] =
    "ID;PWXL;N;EBB;Y9;X17\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"BuffID1\"\n"
    "C;Y1;X9;K\"DataA1\"\nC;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"DataA2\"\nC;Y1;X12;K\"DataB2\"\n"
    "C;Y1;X13;K\"DataA3\"\nC;Y1;X14;K\"DataB3\"\nC;Y1;X15;K\"Dur2\"\nC;Y1;X16;K\"Dur3\"\nC;Y1;X17;K\"DataC1\"\n"
    "C;Y2;X1;K\"AOwk\"\nC;Y2;X2;K\"AOwk\"\nC;Y2;X3;K3\nC;Y2;X6;K20\nC;Y2;X7;K20\nC;Y2;X8;K\"BOwk\"\n"
    "C;Y2;X9;K0.6\nC;Y2;X10;K0.1\nC;Y2;X11;K0.6\nC;Y2;X12;K0.4\nC;Y2;X13;K0.6\nC;Y2;X14;K0.7\n"
    "C;Y2;X15;K20\nC;Y2;X16;K20\nC;Y2;X17;K40\n"
    "C;Y3;X1;K\"A0wk\"\nC;Y3;X2;K\"AOwk\"\nC;Y3;X3;K1\nC;Y3;X6;K20\nC;Y3;X7;K20\nC;Y3;X8;K\"BOwk\"\n"
    "C;Y3;X9;K0.6\nC;Y3;X10;K0.25\n"
    "C;Y4;X1;K\"AIsp\"\nC;Y4;X2;K\"AIsp\"\nC;Y4;X3;K1\nC;Y4;X4;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y4;X6;K45\nC;Y4;X7;K45\nC;Y4;X8;K\"Bspe\"\nC;Y4;X9;K0.6\n"
    "C;Y5;X1;K\"AIsa\"\nC;Y5;X2;K\"AIsa\"\nC;Y5;X3;K1\nC;Y5;X4;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y5;X5;K600\nC;Y5;X6;K10\nC;Y5;X7;K10\nC;Y5;X8;K\"Bspe\"\nC;Y5;X9;K2\n"
    "C;Y6;X1;K\"APsa\"\nC;Y6;X2;K\"AIsa\"\nC;Y6;X3;K1\nC;Y6;X4;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y6;X5;K1200\nC;Y6;X6;K60\nC;Y6;X7;K60\nC;Y6;X8;K\"Bspe\"\nC;Y6;X9;K2\n"
    "C;Y7;X1;K\"Aslo\"\nC;Y7;X2;K\"Aslo\"\nC;Y7;X3;K1\nC;Y7;X9;K0.6\nC;Y7;X10;K0.25\n"
    "C;Y8;X1;K\"Afzy\"\nC;Y8;X2;K\"Afzy\"\nC;Y8;X3;K1\nC;Y8;X4;K\"air,ground,self\"\n"
    "C;Y8;X6;K20\nC;Y8;X7;K20\nC;Y8;X8;K\"Bfzy\"\nC;Y8;X9;K0.4\nC;Y8;X10;K0.25\nC;Y8;X17;K0.3\n"
    "C;Y9;X1;K\"Absk\"\nC;Y9;X2;K\"Absk\"\nC;Y9;X3;K1\nC;Y9;X9;K0.2\nC;Y9;X10;K0.5\nC;Y9;X17;K0.5\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    mapInfo_t mapinfo;
    mapInfo_t const *saved;
} speedBonusFix_t;

static void bonus_init(speedBonusFix_t *f) {
    reset_entities();
    setup_test_world();
    f->rows = parse_slk_string(speed_bonus_rows);
    f->old = G_SetSLKRows("AbilityData", f->rows);
    f->mapinfo = (mapInfo_t){ .fileFormat = 25 };
    f->saved = level.mapinfo;
    level.mapinfo = &f->mapinfo;
    game.constants.minUnitSpeed = 150.0f;
    game.constants.maxUnitSpeed = 400.0f;
}

static void bonus_done(speedBonusFix_t *f) {
    level.mapinfo = f->saved;
    G_SetSLKRows("AbilityData", f->old);
    free_slk_rows(f->rows);
}

/* A living ground unit of player 0 whose type walks at the row's speed. */
static edict_t *bonus_unit(UnitBalance_t const *row, float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);

    unit->data.UnitBalance = row;
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 500;
    gi.LinkEntity(unit);
    return unit;
}

static float bonus_speed(edict_t *unit) { return unit_movedistance(unit) * (float)FRAMETIME / 10.0f; }

/* The status Wind Walk's cast leaves: BOwk at the ability's level, carrying the alias that applied it. */
static void bonus_wind_walk(edict_t *unit, char const *alias, uint32_t level) {
    heroabilitystatus_t *status;

    T_ASSERT(unit_addstatus(unit, "BOwk", level));
    status = unit_findstatus(unit, MAKEFOURCC('B','O','w','k'));
    T_NOT_NULL(status);
    if (status) status->data = FS_SLKKey(alias);
}

/* Uses the item ability `alias` as `unit` would from its inventory. */
static void bonus_use_item(edict_t *unit, char const *alias) {
    abilityitem_t item = S_AbilityItem(FS_SLKKey(alias));

    T_NOT_NULL(item.ability);
    if (item.ability) T_ASSERT(item.ability->proc(unit, A_ITEM_USE, &(abilityCall_t){ .item = &item }));
}

TEST(wc3_speed_bonus_fields, wind_walk_moves_faster_by_data_b) {
    static UnitBalance_t const blademaster = { .speed = 320.0f };
    uint32_t const level_bonus[] = { 10, 40, 70 };
    speedBonusFix_t f;

    bonus_init(&f);
    game.constants.maxUnitSpeed = 600.0f; /* to see the whole bonus of each level */
    FOR_LOOP(i, 3) {
        edict_t *hero = bonus_unit(&blademaster, 200.0f * (float)i);
        bonus_wind_walk(hero, "AOwk", i + 1);
        T_FEQ(bonus_speed(hero), 320.0f * (1.0f + (float)level_bonus[i] / 100.0f), 0.01f); /* 352, 448, 544 */
    }
    bonus_done(&f);
}

TEST(wc3_speed_bonus_fields, wind_walk_stops_at_the_maximum) {
    static UnitBalance_t const blademaster = { .speed = 320.0f };
    speedBonusFix_t f;
    edict_t *one, *two, *three;

    bonus_init(&f);
    one = bonus_unit(&blademaster, 0);
    two = bonus_unit(&blademaster, 200);
    three = bonus_unit(&blademaster, 400);
    bonus_wind_walk(one, "AOwk", 1);
    bonus_wind_walk(two, "AOwk", 2);
    bonus_wind_walk(three, "AOwk", 3);
    T_FEQ(bonus_speed(one), 352.0f, 0.01f);
    T_FEQ(bonus_speed(two), 400.0f, 0.01f);   /* 448 */
    T_FEQ(bonus_speed(three), 400.0f, 0.01f); /* 544 */
    bonus_done(&f);
}

/* A map's own Wind Walk on the stock class gives its own DataB, not the stock row's. */
TEST(wc3_speed_bonus_fields, wind_walk_alias_reads_its_own_row) {
    static UnitBalance_t const footman = { .speed = 270.0f };
    speedBonusFix_t f;
    edict_t *unit;

    bonus_init(&f);
    unit = bonus_unit(&footman, 0);
    bonus_wind_walk(unit, "A0wk", 1);
    T_FEQ(bonus_speed(unit), 337.5f, 0.01f); /* 270 * 1.25 */
    bonus_done(&f);
}

/* Potion of Speed adds AIsp DataA (60%): a Peasant runs at 304; a Footman's 432 stops at the maximum. */
TEST(wc3_speed_bonus_fields, potion_of_speed_adds_its_percentage) {
    static UnitBalance_t const peasant = { .speed = 190.0f }, footman = { .speed = 270.0f };
    speedBonusFix_t f;
    edict_t *slow, *fast;

    bonus_init(&f);
    slow = bonus_unit(&peasant, 0);
    fast = bonus_unit(&footman, 2000);
    bonus_use_item(slow, "AIsp");
    bonus_use_item(fast, "AIsp");
    T_ASSERT(S_ItemSpeedActive(slow));
    T_FEQ(bonus_speed(slow), 304.0f, 0.01f);
    T_FEQ(bonus_speed(fast), 400.0f, 0.01f); /* 432 */
    game.constants.maxUnitSpeed = 522.0f;    /* a map's war3mapMisc.txt: the percentage, not the limit */
    T_FEQ(bonus_speed(fast), 432.0f, 0.01f);
    bonus_done(&f);
}

/* Scroll of Speed adds AIsa DataA (200%) to every ally in its area, which takes a walking unit to the maximum; a
 * Slowed ally keeps its slow, added as 1.29.2 adds speed modifiers (270 * (1 + 2 - 0.6) = 648, #1713), and a unit out
 * of reach is left alone. */
TEST(wc3_speed_bonus_fields, scroll_of_speed_area_adds_its_percentage) {
    static UnitBalance_t const peasant = { .speed = 190.0f }, footman = { .speed = 270.0f };
    speedBonusFix_t f;
    edict_t *hero, *near, *slowed, *far;

    bonus_init(&f);
    hero = bonus_unit(&footman, 0);
    near = bonus_unit(&peasant, 200);
    slowed = bonus_unit(&footman, -200);
    far = bonus_unit(&peasant, 900);
    T_ASSERT(unit_addstatus(slowed, "Bslo", 1));
    bonus_use_item(hero, "AIsa");
    T_FEQ(bonus_speed(hero), 400.0f, 0.01f);   /* 810 */
    T_FEQ(bonus_speed(near), 400.0f, 0.01f);   /* 570 */
    T_FEQ(bonus_speed(slowed), 400.0f, 0.01f); /* 648 */
    T_ASSERT(!S_ItemSpeedActive(far));
    T_FEQ(bonus_speed(far), 190.0f, 0.01f);
    game.constants.maxUnitSpeed = 522.0f;
    T_FEQ(bonus_speed(near), 522.0f, 0.01f);
    game.constants.maxUnitSpeed = 700.0f;
    T_FEQ(bonus_speed(slowed), 648.0f, 0.01f); /* was 700: the item set the speed whatever the slow; then 324 */
    bonus_done(&f);
}

/* The Rune of Speed is the Scroll's class (code AIsa) with its own row. */
TEST(wc3_speed_bonus_fields, rune_of_speed_reads_its_own_row) {
    static UnitBalance_t const peasant = { .speed = 190.0f };
    speedBonusFix_t f;
    edict_t *unit;

    bonus_init(&f);
    game.constants.maxUnitSpeed = 600.0f;
    unit = bonus_unit(&peasant, 0);
    bonus_use_item(unit, "APsa");
    T_FEQ(bonus_speed(unit), 570.0f, 0.01f); /* 190 * 3 */
    bonus_done(&f);
}

/* Frenzy: DataA is attack rate and DataB movement speed; the unit's armor is left as it is. */
TEST(wc3_speed_bonus_fields, frenzy_data_b_is_movement_speed) {
    static UnitBalance_t const quillbeast = { .speed = 270.0f };
    speedBonusFix_t f;
    edict_t *unit;

    bonus_init(&f);
    unit = bonus_unit(&quillbeast, 0);
    T_NOT_NULL(S_SpellApplyTimedStatusFromAbility(unit, MAKEFOURCC('A','f','z','y'), 1, "Bfzy", 20.0f));
    T_FEQ(unit_status_modifier_total(unit, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.4f, 0.001f);
    T_FEQ(unit_status_modifier_total(unit, WC3_STATUS_MOD_ARMOR_FLAT), 0.0f, 0.001f);
    T_FEQ(unit_status_modifier_total(unit, WC3_STATUS_MOD_MOVE_SPEED_PERCENT), 0.25f, 0.001f);
    T_FEQ(bonus_speed(unit), 337.5f, 0.01f); /* 270 * 1.25 */
    bonus_done(&f);
}
#endif
