#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* Monster Lure (AImo): the ward first pulls Neutral Hostile creeps from the row's Area once its DataB activation delay
 * and one DataC interval have passed (measured in 1.29.2; t_monster_lure_repeat.c has the repeats), and a creep
 * attacking the ward is not leashed home. The stock row is Area1=1750, DataB1=5, Dur1=60,
 * BuffID1=BImo (Warcraft III 1.29.2 Units\AbilityData.slk); the fixture archive has no nlur, so the ward is hfoo. */

#define BZ_AIMO MAKEFOURCC('A', 'I', 'm', 'o') // Monster Lure
#define BZ_BIMO MAKEFOURCC('B', 'I', 'm', 'o') // the ward's Monster Lure buff
#define BZ_HFOO MAKEFOURCC('h', 'f', 'o', 'o') // fixture ward UnitID (stock nlur)
#define BZ_LURE_X -900.0f // world units; the ward's place, leaving 1924 units of the test world to its east
#define BZ_STOCK_DELAY 7000u // milliseconds; stock DataB1=5 plus DataC1=2: the first pull, measured in 1.29.2
#define BZ_ODD_DELAY 4000u // milliseconds; the non-stock row's DataB1=2 plus DataC1=2: its first pull

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void G_RunEntities(void);

#define LURE_SLK_HEAD \
    "ID;PWXL;N;EBB;Y2;X13\n" \
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\n" \
    "C;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"Area1\"\n" \
    "C;Y1;X10;K\"DataA1\"\nC;Y1;X11;K\"DataB1\"\nC;Y1;X12;K\"DataC1\"\nC;Y1;X13;K\"UnitID1\"\n" \
    "C;Y1;X14;K\"BuffID1\"\n" \
    "C;Y2;X1;K\"AImo\"\nC;Y2;X2;K\"AImo\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"_\"\n" \
    "C;Y2;X5;K\"75\"\nC;Y2;X6;K\"0\"\nC;Y2;X7;K\"500\"\nC;Y2;X10;K\"1\"\nC;Y2;X12;K\"2\"\n" \
    "C;Y2;X13;K\"hfoo\"\nC;Y2;X14;K\"BImo\"\n"

/* The stock row's cells, and a row whose Area, delay and duration differ from them so no stock constant passes. */
static char const lure_stock_slk[] = LURE_SLK_HEAD "C;Y2;X8;K\"60\"\nC;Y2;X9;K\"1750\"\nC;Y2;X11;K\"5\"\nE\n";
static char const lure_odd_slk[] = LURE_SLK_HEAD "C;Y2;X8;K\"30\"\nC;Y2;X9;K\"900\"\nC;Y2;X11;K\"2\"\nE\n";

/* One cast of the lure: the fixture row, the caster and the ward it placed. */
typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster, *lure;
} lureFix_t;

static edict_t *lure_unit(float x, uint32_t owner) {
    edict_t *ent = alloc_test_unit(BZ_HFOO, x, 0);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->think = monster_think;
    ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 500;
    ent->mana.value = ent->mana.max_value = 500;
    ent->unitinfo.MoveSpeed = 300;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = 30;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_WARD;
    ent->runtime.acquisition_range = 200; /* the "Camp" value every melee map sets */
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* A guarding creep whose camp is `distance` east of the lure. */
static edict_t *lure_creep(float distance) {
    edict_t *creep = lure_unit(BZ_LURE_X + distance, PLAYER_NEUTRAL_AGGRESSIVE);
    G_CreepGuardInit(creep);
    return creep;
}

static void lure_setup(lureFix_t *fix, char const *slk) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(slk); fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->caster = lure_unit(BZ_LURE_X - 100.0f, 0);
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = BZ_AIMO, .level = 1);
    fix->lure = NULL;
}

/* Cast through the real point-spell path and find the ward it summoned. The fixture's hfoo row has no hit points
 * and is a ground unit; give the ward what stock nlur has: HP=200 and targType=ward. */
static void lure_cast(lureFix_t *fix) {
    vec2_t const point = { BZ_LURE_X, 0 };
    T_ASSERT(S_CastPointTargetSpell(fix->caster, BZ_AIMO, &point));
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == BZ_AIMO) fix->lure = ent;
    if (!fix->lure) return;
    fix->lure->health.value = fix->lure->health.max_value = 200;
    fix->lure->targtype = TARG_WARD;
}

static void lure_done(lureFix_t *fix) { G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows); }

static void lure_tick(uint32_t ms) { level.time += ms; G_RunEntities(); }

static bool lure_attacked_by(edict_t const *lure, edict_t const *creep) {
    return creep->goalentity == lure && creep->currentmove && creep->currentmove->proc == CAbilityAttack;
}

/* Put an attacking creep somewhere else without ending its order, as a walk there would. */
static void lure_place(edict_t *creep, float x) {
    creep->s.origin2.x = creep->s.origin.x = x;
    gi.LinkEntity(creep);
}

TEST(wc3_monster_lure, stock_row_pulls_creeps_in_area_after_the_activation_delay) {
    lureFix_t fix; edict_t *near, *far;
    lure_setup(&fix, lure_stock_slk);
    near = lure_creep(1100); far = lure_creep(1800);
    lure_cast(&fix);
    T_NOT_NULL(fix.lure);
    if (!fix.lure) { lure_done(&fix); return; }
    T_EQ(G_UnitStatusLevel(fix.lure, BZ_BIMO), 1);
    T_ASSERT(!lure_attacked_by(fix.lure, near));
    lure_tick(BZ_STOCK_DELAY - 1);
    T_ASSERT(!lure_attacked_by(fix.lure, near));
    T_EQ(near->orders->creep_guard_phase, CREEP_GUARD_IDLE);
    lure_tick(1);
    T_ASSERT(lure_attacked_by(fix.lure, near));
    T_EQ(near->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    T_ASSERT(!lure_attacked_by(fix.lure, far));
    T_EQ(far->orders->creep_guard_phase, CREEP_GUARD_IDLE);
    lure_done(&fix);
}

/* Area and DataB are read from the row: 900 and 2 seconds here, so 1100 away is outside and 800 is inside. */
TEST(wc3_monster_lure, area_and_delay_come_from_the_ability_row) {
    lureFix_t fix; edict_t *inside, *outside;
    lure_setup(&fix, lure_odd_slk);
    inside = lure_creep(800); outside = lure_creep(1100);
    lure_cast(&fix);
    T_NOT_NULL(fix.lure);
    if (!fix.lure) { lure_done(&fix); return; }
    lure_tick(BZ_ODD_DELAY - 1);
    T_ASSERT(!lure_attacked_by(fix.lure, inside));
    lure_tick(1);
    T_ASSERT(lure_attacked_by(fix.lure, inside));
    T_ASSERT(!lure_attacked_by(fix.lure, outside));
    lure_done(&fix);
}

/* The pull repeats every DataC: a creep that walks into the area afterwards is drawn at the next one. It used to be
 * left alone (one pull); 1.29.2 draws it. */
TEST(wc3_monster_lure, pulls_again_at_the_next_interval) {
    lureFix_t fix; edict_t *late;
    lure_setup(&fix, lure_stock_slk);
    late = lure_creep(1800);
    lure_cast(&fix);
    T_NOT_NULL(fix.lure);
    if (!fix.lure) { lure_done(&fix); return; }
    lure_tick(BZ_STOCK_DELAY);
    lure_place(late, BZ_LURE_X + 1100.0f);
    lure_tick(BZ_STOCK_DELAY);
    T_ASSERT(lure_attacked_by(fix.lure, late));
    lure_done(&fix);
}

/* A lured creep is beyond MaxGuardDistance (1000) of its camp before it reaches the ward, and nothing hits it on
 * the way, so both leashes would send it home. Neither does while the ward is its target; both do afterwards. */
TEST(wc3_monster_lure, lured_creep_is_not_leashed_while_it_attacks_the_ward) {
    lureFix_t fix; edict_t *creep, *enemy;
    lure_setup(&fix, lure_stock_slk);
    creep = lure_creep(1100);
    lure_cast(&fix);
    T_NOT_NULL(fix.lure);
    if (!fix.lure) { lure_done(&fix); return; }
    lure_tick(BZ_STOCK_DELAY);
    T_ASSERT(lure_attacked_by(fix.lure, creep));
    lure_place(creep, BZ_LURE_X + 60.0f); /* 1040 from its camp */
    G_CreepGuardTick(creep);
    T_ASSERT(lure_attacked_by(fix.lure, creep));
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    level.time += game.constants.guardReturnMs + 1000; /* the soft leash's time without a hit */
    G_CreepGuardTick(creep);
    T_ASSERT(lure_attacked_by(fix.lure, creep));
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);

    /* Any other target that far from the camp is leashed as before. */
    enemy = lure_unit(BZ_LURE_X + 30.0f, 0);
    order_attack(creep, enemy);
    T_ASSERT(creep->goalentity == enemy);
    G_CreepGuardTick(creep);
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_RETURNING);
    lure_done(&fix);
}

/* When the ward is gone the creep's attack ends and it walks back to its camp. */
TEST(wc3_monster_lure, lured_creep_returns_when_the_ward_is_gone) {
    lureFix_t fix; edict_t *creep;
    lure_setup(&fix, lure_stock_slk);
    creep = lure_creep(1100);
    lure_cast(&fix);
    T_NOT_NULL(fix.lure);
    if (!fix.lure) { lure_done(&fix); return; }
    lure_tick(BZ_STOCK_DELAY);
    T_ASSERT(lure_attacked_by(fix.lure, creep));
    lure_place(creep, BZ_LURE_X + 60.0f);
    G_FreeEdict(fix.lure);
    lure_tick(FRAMETIME);
    lure_tick(FRAMETIME);
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_RETURNING);
    T_ASSERT(creep->currentmove && creep->currentmove->proc == CAbilityMove);
    lure_done(&fix);
}

#endif
