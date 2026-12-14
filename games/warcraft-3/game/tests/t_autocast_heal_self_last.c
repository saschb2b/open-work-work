#ifdef BZ_TESTS

/* Autocast Heal puts the caster last among wounded friends (#1864). 1.29.2, case h2 of PR #1857's probe: a Priest at
 * 150/290 life beside a Footman at 300/420 healed the Footman first, at 0.02 s, then every 1.53 s. The engine took
 * the nearest wounded unit, the Priest itself at distance 0, every time. */

#include "test.h"
#include "../skills/s_skills.h"

#define HSL_HEAL MAKEFOURCC('A', 'h', 'e', 'a')
#define HSL_AMOUNT 25.0f // hit points; the fixture's DataA, one Heal
#define HSL_REGEN 0.5f // hit points; the units' own regeneration over the run, well under one Heal

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Heal as 1.29.2's row has it: its target list names `self`. */
static char const hsl_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K5\nC;X6;K1\nC;X7;K450\nC;X8;K0\nC;X9;K0\nC;X10;K\"Bhea\"\nC;X11;K25\n"
    "E\n";

static UnitAbilities_t const hsl_priest = { .abilList = "Ahea", .defaultActiveAbility = HSL_HEAL };
static UnitWeapons_t const hsl_weapons = { .acquisitionRange = 600.0f };

typedef struct { slkTestData_t *abils, *old; } hslWorld_t;

static hslWorld_t hsl_begin(void) {
    hslWorld_t w = { parse_slk_string(hsl_abilities) };
    reset_entities(); setup_test_world(); level.time = 20000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    w.old = G_SetSLKRows("AbilityData", w.abils);
    return w;
}

static void hsl_end(hslWorld_t w) {
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.abils);
}

/* A unit of player 0 on the ordinary thinker at `x` with `life` of `max`; the Priest has no attack. */
static edict_t *hsl_unit(float x, float life, float max, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 0);
    unit->spawn_time = G_Time();
    unit->s.player = 0; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->unitinfo.MoveSpeed = 270.0f; unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = max; unit->health.value = life;
    unit->mana.value = unit->mana.max_value = 500.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = (UnitWeapons_t *)&hsl_weapons;
    if (abilities) unit->data.UnitAbilities = abilities, unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    if (abilities) G_ApplyDefaultAutocast(unit);
    unit->stand(unit);
    return unit;
}

/* Runs until the Priest has paid for its first Heal, at most 10 s; Heal has no cast point, so it has landed. */
static void hsl_first_heal(edict_t const *priest) {
    for (uint32_t end = level.time + 10000; level.time < end && priest->mana.value >= 500.0f;) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

/* The wounded Footman is healed before the wounded Priest. */
TEST(wc3_autocast_heal_self_last, a_wounded_friend_comes_before_the_caster) {
    hslWorld_t w = hsl_begin();
    edict_t *priest = hsl_unit(0, 150.0f, 290.0f, &hsl_priest), *foot = hsl_unit(100, 300.0f, 420.0f, NULL);
    hsl_first_heal(priest);
    T_FEQ(foot->health.value, 300.0f + HSL_AMOUNT, HSL_REGEN);
    T_FEQ(priest->health.value, 150.0f, HSL_REGEN);
    hsl_end(w);
}

/* With no other friend wounded, the Priest still heals itself. */
TEST(wc3_autocast_heal_self_last, the_caster_heals_itself_when_nobody_else_is_wounded) {
    hslWorld_t w = hsl_begin();
    edict_t *priest = hsl_unit(0, 150.0f, 290.0f, &hsl_priest), *foot = hsl_unit(100, 420.0f, 420.0f, NULL);
    hsl_first_heal(priest);
    T_FEQ(priest->health.value, 150.0f + HSL_AMOUNT, HSL_REGEN);
    T_FEQ(foot->health.value, 420.0f, HSL_REGEN);
    hsl_end(w);
}
#endif
