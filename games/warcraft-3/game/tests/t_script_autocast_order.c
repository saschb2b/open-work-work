#ifdef BZ_TESTS

/* A script's autocast on and off orders turn the autocast on and off (issue #709). Measured in 1.29.2 with probe
 * maps ims2.j and aq.j (docs/games/warcraft-3/autocast.md#script-orders): IssueImmediateOrder(necro, "raisedeadon")
 * returned true and the Necromancer then raised a corpse by autocast; "slowoff", "slowon", "healoff", "healon",
 * "curseoff", "curseon", "faeriefireoff", "faeriefireon", "bloodlustoff", "bloodluston" and "innerfireon" all
 * returned true, each switching the autocast, a Sorceress whose Slow a script turned off cast nothing until "slowon",
 * and a Priest whose Heal it turned off healed again 0.5 s after "healon". An order that would change nothing was
 * refused (probe aq2.j): "healon" on a Priest whose Heal is on from birth and "innerfireoff" on one whose Inner Fire
 * is off returned false. The engine refused them all. Each test orders through the natives' entry point
 * (G_IssueImmediateOrderById with G_StringOrderId's id). */

#include "test.h"
#include "../skills/s_skills.h"

#define SAO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SAO_RAISE SAO('A', 'r', 'a', 'i')
#define SAO_SLOW SAO('A', 's', 'l', 'o')

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Raise Dead and Slow, the columns the autocast switch reads, as 1.29.2's AbilityData has them. */
static char const sao_abilities[] =
    "ID;PWXL;N;E\nB;X4;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X1;Y2;K\"Arai\"\nC;X2;K\"Arai\"\nC;X3;K1\nC;X4;K\"dead\"\n"
    "C;X1;Y3;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic\"\n"
    "E\n";

/* The profile lines 1.29.2's UndeadAbilityFunc.txt and HumanAbilityFunc.txt give them. */
static char const sao_profile[] =
    "[Arai]\nOrder=raisedead\nOrderon=raisedeadon\nOrderoff=raisedeadoff\n"
    "[Aslo]\nOrder=slow\nOrderon=slowon\nOrderoff=slowoff\n";

static UnitAbilities_t const sao_necro = { .abilList = "Arai" };
static UnitAbilities_t const sao_sorc = { .abilList = "Aslo" };

typedef struct { slkTestData_t *rows, *old; } saoFix_t;

/* A unit of player 0 with `spells`, standing, with mana. */
static edict_t *sao_begin(saoFix_t *fix, uint32_t class_id, UnitAbilities_t const *spells) {
    edict_t *unit;
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(sao_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(sao_profile));
    unit = alloc_test_unit(class_id, 256.0f, 192.0f);
    unit->spawn_time = G_Time(); unit->s.player = 0; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->collision = 16.0f;
    unit->mana.value = unit->mana.max_value = 200.0f;
    unit->data.UnitAbilities = spells;
    unit_stand(unit);
    return unit;
}

static void sao_end(saoFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static uint32_t sao_autocast(edict_t *unit) { return unit->unit_state ? unit->unit_state->autocast : 0; }

/* raisedeadon from a script returns true and turns Raise Dead's autocast on; raisedeadoff turns it off. */
TEST(wc3_script_autocast_order, raisedeadon_and_off_switch_the_autocast) {
    saoFix_t fix;
    edict_t *necro = sao_begin(&fix, SAO('u', 'n', 'e', 'c'), &sao_necro);
    G_SetUnitAutocast(necro, SAO_RAISE, false);
    T_ASSERT(G_IssueImmediateOrderById(necro, G_StringOrderId("raisedeadon")));
    T_EQ(sao_autocast(necro), SAO_RAISE);
    T_ASSERT(G_IssueImmediateOrderById(necro, G_StringOrderId("raisedeadoff")));
    T_EQ(sao_autocast(necro), 0);
    sao_end(&fix);
}

/* slowon turns Slow's autocast on and slowoff off; each is refused when the autocast already is so. */
TEST(wc3_script_autocast_order, slowoff_and_on_switch_the_autocast) {
    saoFix_t fix;
    edict_t *sorc = sao_begin(&fix, SAO('h', 's', 'o', 'r'), &sao_sorc);
    G_SetUnitAutocast(sorc, SAO_SLOW, false);
    T_ASSERT(!G_IssueImmediateOrderById(sorc, G_StringOrderId("slowoff")));
    T_EQ(sao_autocast(sorc), 0);
    T_ASSERT(G_IssueImmediateOrderById(sorc, G_StringOrderId("slowon")));
    T_EQ(sao_autocast(sorc), SAO_SLOW);
    T_ASSERT(!G_IssueImmediateOrderById(sorc, G_StringOrderId("slowon")));
    T_EQ(sao_autocast(sorc), SAO_SLOW);
    T_ASSERT(G_IssueImmediateOrderById(sorc, G_StringOrderId("slowoff")));
    T_EQ(sao_autocast(sorc), 0);
    sao_end(&fix);
}

/* A unit without the spell takes neither order. */
TEST(wc3_script_autocast_order, a_unit_without_the_spell_refuses) {
    saoFix_t fix;
    edict_t *necro = sao_begin(&fix, SAO('u', 'n', 'e', 'c'), &sao_necro);
    T_ASSERT(!G_IssueImmediateOrderById(necro, G_StringOrderId("slowon")));
    T_ASSERT(!G_IssueImmediateOrderById(necro, G_StringOrderId("slowoff")));
    T_EQ(sao_autocast(necro) == SAO_SLOW, false);
    sao_end(&fix);
}

#endif
