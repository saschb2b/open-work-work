#ifdef BZ_TESTS

/* Which of a computer's units step back from a blow, and how far (SetUnitsFlee, SetHeroesFlee; #868, #1372, #3395). Every row
 * of the first table is a unit 1.29.2 was recorded with: a computer's, at one life, struck once for 5 (ai-hit-step.j,
 * docs/games/warcraft-3/ai-unit-flee.md). What lies between them is read in its code (0xb65920, 0xba94a0, 0xb67ce0). Ours had
 * every unit step 189, from a shooter as from a fighter, and a Hero run from an enemy who only stood near him. */

#include "test.h"
#include "t_ai_cast_forms.h"
#include "t_home_army_fixture.h"

/* What the rule asks of a type: its life, its weapon's range, 0 without a weapon, and whether it is a Hero, flies or is a
 * building. */
typedef struct {
    cstring_t name;
    float life, range;
    bool hero, flies, stands;
} sbkType_t;

typedef enum {
    SBK_FOOTMAN,
    SBK_KNIGHT,
    SBK_RIFLEMAN,
    SBK_MORTAR,
    SBK_PEASANT,
    SBK_WISP,
    SBK_ELEMENTAL,
    SBK_GARGOYLE,
    SBK_GRYPHON,
    SBK_TOWER,
    SBK_KING,
    SBK_MAGE,
    SBK_PALADIN,
} sbkWho_t;

static sbkType_t const sbk_types[] = {
    [SBK_FOOTMAN] = { "Footman", 420, 90 },
    [SBK_KNIGHT] = { "Knight", 835, 100 },
    [SBK_RIFLEMAN] = { "Rifleman", 535, 400 },
    [SBK_MORTAR] = { "Mortar Team", 360, 1150 },
    [SBK_PEASANT] = { "Peasant", 220, 90 },
    [SBK_WISP] = { "Wisp", 120, 0 },
    [SBK_ELEMENTAL] = { "Water Elemental", 525, 300 },
    [SBK_GARGOYLE] = { "Gargoyle", 410, 300, .flies = true },
    [SBK_GRYPHON] = { "Gryphon Rider", 825, 450, .flies = true },
    [SBK_TOWER] = { "Guard Tower", 500, 700, .stands = true },
    [SBK_KING] = { "Mountain King", 700, 100, .hero = true },
    [SBK_MAGE] = { "Archmage", 450, 600, .hero = true },
    [SBK_PALADIN] = { "Paladin", 650, 100, .hero = true },
};

typedef struct {
    sbkWho_t who;
    float life; /* before the blow */
    sbkWho_t by;
    float gap; /* world units to the one that strikes */
    int runs; /* world units; 0 when it stays */
    bool holds; /* he is on Hold Position */
} sbkCase_t;

/* One of `type` at (x, 0). Its weapon is for buildings too, and for flyers when it shoots. */
static edict_t *sbk_unit(sbkType_t const *type, float x, uint32_t player) {
    static UnitBalance_t const plain = { .speed = 270, .level = 2 }, hero = { .speed = 270, .strength = 20 };
    edict_t *unit = capt_unit(x, 0, player);
    unit->data.UnitBalance = type->hero ? &hero : &plain;
    if (type->hero) unit->class_id = MAKEFOURCC('H', 'p', 'a', 'l');
    unit->health.value = unit->health.max_value = type->life;
    unitAttack_t *weapon = &unit->unit_state->attack1;
    weapon->type = type->range ? ATK_NORMAL : ATK_NONE;
    weapon->range = type->range;
    weapon->targetsAllowed |= WC3_TARGET_FLAG_STRUCTURE;
    if (type->range > 200) weapon->weapon = WPN_INSTANT, weapon->targetsAllowed |= WC3_TARGET_FLAG_AIR;
    if (type->flies) unit->targtype = TARG_AIR;
    if (type->stands) {
        unit->s.flags |= EF_BUILDING;
        unit->aiflags |= AI_IMMOBILE;
        unit->movetype = MOVETYPE_NONE;
        unit->targtype = TARG_STRUCTURE;
    }
    return unit;
}

/* A computer with these policies, its unit at the origin and an enemy west of it. */
static edict_t *sbk_scene(sbkCase_t const *row, uint32_t policies, edict_t **foe) {
    hom_begin(HOM_MADE, true);
    level.bots[CAPT_BOT].flags = policies;
    edict_t *unit = sbk_unit(sbk_types + row->who, 0, CAPT_BOT);
    *foe = sbk_unit(sbk_types + row->by, -row->gap, CAPT_FOE);
    if (row->holds) T_ASSERT(S_HoldPosition(*foe));
    unit->health.value = row->life;
    return unit;
}

/* How far the unit has been told to run, 0 when it has not, straight away from the enemy west of it. */
static int sbk_runs(edict_t const *unit) {
    vec2_t point;
    if (G_GetCurrentOrderId(unit) != G_OrderId("move") || !G_GetIssuedOrderPoint(unit, &point)) return 0;
    T_FEQ(point.y, unit->s.origin2.y, 0.01f);
    return (int)lroundf(point.x - unit->s.origin2.x);
}

/* Each of these at one blow under these policies. */
static void sbk_check(sbkCase_t const *rows, uint32_t count, uint32_t policies) {
    FOR_LOOP(i, count) {
        sbkCase_t const *row = rows + i;
        char got[80], want[80], blow[64];
        edict_t *foe, *unit = sbk_scene(row, policies, &foe);
        T_DamageEx(unit, foe, 5, true);
        snprintf(blow, sizeof(blow), "%s at %g by a %s", sbk_types[row->who].name, row->life, sbk_types[row->by].name);
        snprintf(got, sizeof(got), "%s%s: %d", blow, row->holds ? " that holds" : "", sbk_runs(unit));
        snprintf(want, sizeof(want), "%s%s: %d", blow, row->holds ? " that holds" : "", row->runs);
        T_STREQ(got, want);
        hom_done();
    }
}
#define SBK_CHECK(rows, policies) sbk_check(rows, sizeof(rows) / sizeof(*(rows)), policies)

/* A script gives a life of 410 a hair more by regeneration before the blow, so the first recording had 411 stay and the full
 * 410 of a Gargoyle step: the bands take in their upper end. */
TEST(wc3_bot_step, each_case_recorded_in_1_29_2) {
    static sbkCase_t const rows[] = {
        { SBK_FOOTMAN, 409, SBK_FOOTMAN, 100, 190 },
        { SBK_FOOTMAN, 411, SBK_FOOTMAN, 100, 0 },
        { SBK_KNIGHT, 609, SBK_FOOTMAN, 100, 190 },
        { SBK_KNIGHT, 611, SBK_FOOTMAN, 100, 0 },
        { SBK_KNIGHT, 611, SBK_FOOTMAN, 100, 190, .holds = true },
        { SBK_GARGOYLE, 410, SBK_RIFLEMAN, 300, 500 },
        { SBK_FOOTMAN, 405, SBK_RIFLEMAN, 300, 0 },
        { SBK_FOOTMAN, 205, SBK_RIFLEMAN, 300, 500 },
        { SBK_RIFLEMAN, 405, SBK_RIFLEMAN, 300, 500 },
        { SBK_KNIGHT, 505, SBK_RIFLEMAN, 300, 0 },
        { SBK_FOOTMAN, 100, SBK_RIFLEMAN, 300, 500 },
        { SBK_FOOTMAN, 350, SBK_GRYPHON, 300, 550 },
        { SBK_RIFLEMAN, 350, SBK_GRYPHON, 300, 0 },
        { SBK_FOOTMAN, 205, SBK_GRYPHON, 300, 550 },
        { SBK_PEASANT, 200, SBK_FOOTMAN, 100, 190 },
        { SBK_RIFLEMAN, 350, SBK_FOOTMAN, 100, 0 },
        { SBK_RIFLEMAN, 310, SBK_FOOTMAN, 100, 190, .holds = true },
        { SBK_MORTAR, 350, SBK_TOWER, 500, 800 },
        { SBK_RIFLEMAN, 450, SBK_TOWER, 500, 0 },
        { SBK_FOOTMAN, 205, SBK_TOWER, 500, 800 },
        { SBK_FOOTMAN, 405, SBK_TOWER, 500, 0 },
        { SBK_MAGE, 440, SBK_TOWER, 500, 0 },
        { SBK_KING, 405, SBK_FOOTMAN, 100, 190 },
        { SBK_KING, 405, SBK_RIFLEMAN, 300, 500 },
        { SBK_KING, 505, SBK_RIFLEMAN, 300, 0 },
        { SBK_KING, 230, SBK_FOOTMAN, 100, 1200 },
        { SBK_KING, 340, SBK_FOOTMAN, 100, 0 },
        { SBK_KING, 340, SBK_FOOTMAN, 100, 190, .holds = true },
        { SBK_KING, 605, SBK_FOOTMAN, 100, 190 },
        { SBK_KING, 605, SBK_RIFLEMAN, 300, 0 },
        { SBK_MAGE, 440, SBK_KING, 100, 200 },
        { SBK_MAGE, 440, SBK_FOOTMAN, 100, 0 },
        { SBK_MAGE, 195, SBK_FOOTMAN, 100, 1200 },
        { SBK_PALADIN, 210, SBK_FOOTMAN, 100, 1200 },
        { SBK_WISP, 110, SBK_FOOTMAN, 100, 190 },
        { SBK_ELEMENTAL, 100, SBK_FOOTMAN, 100, 190 },
    };
    SBK_CHECK(rows, BOT_UNITS_FLEE | BOT_HEROES_FLEE);
}

/* Each policy is for its own kind. Without one, only who cannot strike back runs, and that by the same length. */
TEST(wc3_bot_step, without_the_policy_only_who_cannot_strike_back_runs) {
    static sbkCase_t const units[] = {
        { SBK_FOOTMAN, 100, SBK_FOOTMAN, 100, 0 },
        { SBK_RIFLEMAN, 405, SBK_RIFLEMAN, 300, 0 },
        { SBK_FOOTMAN, 420, SBK_GRYPHON, 300, 550 },
    };
    static sbkCase_t const heroes[] = {
        { SBK_KING, 100, SBK_FOOTMAN, 100, 0 },
        { SBK_MAGE, 440, SBK_KING, 100, 0 },
        { SBK_KING, 100, SBK_GRYPHON, 300, 1200 },
    };
    SBK_CHECK(units, BOT_HEROES_FLEE);
    SBK_CHECK(heroes, BOT_UNITS_FLEE);
}

/* What the code asks of the attacker: from one without a weapon nobody steps back who has one himself, and one that is held
 * where he is counts as a building does. */
TEST(wc3_bot_step, the_attacker_counts_too) {
    static sbkCase_t const row = { SBK_RIFLEMAN, 350, SBK_FOOTMAN, 100 };
    edict_t *foe, *unit = sbk_scene(&row, BOT_UNITS_FLEE, &foe);
    unit_addtimedstatus(foe, "Bens", 1, 10);
    T_ASSERT(S_UnitIsBound(foe));
    T_DamageEx(unit, foe, 5, true);
    T_EQ(sbk_runs(unit), 190);
    hom_done();
    static sbkCase_t const wisp[] = { { SBK_FOOTMAN, 100, SBK_WISP, 100, 0 }, { SBK_WISP, 110, SBK_WISP, 100, 300 } };
    SBK_CHECK(wisp, BOT_UNITS_FLEE);
}

/* Who never does: one its script has released, an illusion, a summoned one, one on its "move" or on Hold Position, a slow one,
 * and one whose type does not flee. Nor does a buff's damage over time count, but a spell's does. */
TEST(wc3_bot_step, who_never_steps_back) {
    enum { SPELL, RELEASED, IMAGE, SUMMONED, MOVES, HOLDS, SLOW, NEVER, TICK, CASES };
    FOR_LOOP(i, CASES) {
        static sbkCase_t const row = { SBK_FOOTMAN, 100, SBK_FOOTMAN, 100 };
        static UnitBalance_t const slow = { .speed = 90, .minSpeed = 50, .level = 2 }; /* one that may be under the usual 150 */
        UnitData_t const stays = { 0 };
        edict_t *foe, *unit = sbk_scene(&row, BOT_UNITS_FLEE, &foe);
        if (i == RELEASED) G_BotRemoveGuardPosition(unit);
        if (i == IMAGE) unit->aiflags |= AI_ILLUSION;
        if (i == SUMMONED) unit->script_unit_types |= 1u << WC3_UNIT_TYPE_SUMMONED;
        if (i == MOVES) T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 700, 0)));
        if (i == HOLDS) T_ASSERT(S_HoldPosition(unit));
        if (i == SLOW) unit->data.UnitBalance = &slow, unit->unitinfo.MoveSpeed = 90;
        if (i == NEVER) unit->data.UnitData = &stays;
        if (i == TICK) T_DamageTick(unit, foe, 5, false);
        else T_DamageEx(unit, foe, 5, i != SPELL);
        T_EQ(sbk_runs(unit), i == SPELL ? 190 : i == MOVES ? 700 : 0);
        hom_done();
    }
}

/* 1.29.2's Footman, struck from its own spot, stepped 190 the way it looked. Ours stayed. */
TEST(wc3_bot_step, from_its_own_spot_it_steps_the_way_it_looks) {
    static sbkCase_t const row = { SBK_FOOTMAN, 100, SBK_FOOTMAN, 0 };
    edict_t *foe, *unit = sbk_scene(&row, BOT_UNITS_FLEE, &foe);
    vec2_t point = { 0 };
    unit->s.angle = (float)M_PI / 2;
    T_DamageEx(unit, foe, 5, true);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_ASSERT(G_GetIssuedOrderPoint(unit, &point));
    T_FEQ(point.x, 0, 0.1f);
    T_FEQ(point.y, 190, 0.1f);
    hom_done();
}

/* 1.29.2's Mountain King at 100 life stood by a Footman 300 off who did not strike him. Ours ran from him on a scan. */
TEST(wc3_bot_step, a_hero_runs_from_the_blow_not_from_the_enemy) {
    static sbkCase_t const row = { SBK_KING, 100, SBK_FOOTMAN, 300 };
    edict_t *foe, *hero = sbk_scene(&row, BOT_HEROES_FLEE, &foe);
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    foe->health.value = foe->health.max_value = CAPT_LASTS;
    uint32_t const from = level.events.write;
    capt_run(2000);
    T_ASSERT(hom_got(hero, from, ""));
    T_DamageEx(hero, foe, 5, true);
    vec2_t point = hero->s.origin2; /* it has gone up to him, so its way is not quite along x */
    T_EQ(G_GetCurrentOrderId(hero), G_OrderId("move"));
    T_ASSERT(G_GetIssuedOrderPoint(hero, &point));
    T_FEQ(Vector2_distance(&point, &hero->s.origin2), 1200, 0.1f);
    hom_done();
}

/* The spells that answer a hit come first, and the step takes the place of their order: 1.29.2 asks a unit's own abilities
 * before its legs (0x6678c0). Mana Shield is up by then, a meal ends there. Ours cast after the blow, and the unit stayed. */
TEST(wc3_bot_step, its_spell_comes_before_the_step) {
    static UnitAbilities_t const shield = { .abilList = "ANms" }, eats = { .abilList = "Acn2" };
    static UnitData_t const flesh = { .deathType = 3 };
    static struct {
        float life;
        UnitAbilities_t const *has;
        cstring_t orders;
    } const cases[] = {
        { 100, &shield, "852589 851986@190 " },
        { 101, &shield, "851986@190 " },
        { 140, &eats, "852188 852188:widget 851986@190 " },
        { 160, &eats, "852188 852188:widget " },
        { 215, &eats, "" },
    };
    slkTestData_t *rows = parse_slk_string(acf_data);
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        sbkCase_t const row = { SBK_FOOTMAN, cases[i].life, SBK_FOOTMAN, 100 };
        edict_t *foe, *unit = sbk_scene(&row, BOT_UNITS_FLEE, &foe), *corpse = capt_unit(0, 20, CAPT_FOE); /* at its feet */
        slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
        T_ASSERT(G_TestPushAbilityConfig("[ANms]\nOrderon=manashieldon\nOrderoff=manashieldoff\n[Acn2]\nOrder=cannibalize\n"));
        unit->data.UnitAbilities = cases[i].has;
        unit->mana.value = unit->mana.max_value = 100;
        corpse->data.UnitData = &flesh;
        unit_die(corpse, unit);
        uint32_t const from = level.events.write;
        T_DamageEx(unit, foe, 5, true);
        T_ASSERT(hom_got(unit, from, cases[i].orders));
        T_EQ(unit_findstatus(unit, MAKEFOURCC('B','N','m','s')) != NULL, !i);
        capt_run(300);
        T_EQ(S_SpellIsChanneling(unit), cases[i].life == 160);
        hom_done();
        G_TestPopAbilityConfig();
        G_SetSLKRows("AbilityData", old);
    }
    free_slk_rows(rows);
}

/* The step is an order before the damage is dealt, as each flight is (unarmed-owner.j). */
TEST(wc3_bot_step, the_damage_event_sees_the_order) {
    static char const script[] =
        "globals\n"
        "  integer order = 0\n"
        "endglobals\n"
        "function hurt takes nothing returns nothing\n"
        "  set order = GetUnitCurrentOrder(GetTriggerUnit())\n"
        "endfunction\n"
        "function watch takes unit whom returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, whom, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(t, function hurt)\n"
        "endfunction\n"
        "function seen takes nothing returns boolean\n"
        "  return order == 851986\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n";
    static sbkCase_t const row = { SBK_FOOTMAN, 100, SBK_FOOTMAN, 100 };
    edict_t *foe, *unit = sbk_scene(&row, BOT_UNITS_FLEE, &foe);
    T_ASSERT(run_test_jass(script));
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "watch"));
    jass_pushlighthandle(level.vm, unit, "unit");
    jass_call(level.vm, 1);
    S_ResolveAttackHit(foe, unit, 5);
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "seen"));
    jass_call(level.vm, 0);
    T_ASSERT(jass_popboolean(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    hom_done();
}

#endif
