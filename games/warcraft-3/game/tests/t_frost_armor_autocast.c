#ifdef BZ_TESTS

/* The Lich's autocast Frost Armor (AUfu), issue #1631. 1.29.2, measured with
 * tools/parity/probes/autocast-friend-pick.j: IssueImmediateOrder(lich, "frostarmoron") on a Lich that learned AUfu
 * switched its autocast on, and the Lich then cast Frost Armor by autocast. The engine refused the order: the order
 * table binds AUfu's class to "frostarmor" alone, and the rule that keeps a creep Heal on its own "creephealon"
 * (#873) threw away the profile's Orderon "frostarmoron" too. */

#include "test.h"
#include "../skills/s_skills.h"

#define FRA(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define FRA_ARMOR FRA('A', 'U', 'f', 'u')

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* AUfu as 1.29.2's AbilityData.slk has it (target list, cost, cooldown, range, durations, BuffID, armor). */
static char const fra_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"AUfu\"\nC;X2;K\"AUfu\"\nC;X3;K3\nC;X4;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;X5;K40\nC;X6;K2\nC;X7;K800\nC;X8;K5\nC;X9;K5\nC;X10;K\"BUfa,Bfro\"\nC;X11;K45\n"
    "E\n";

/* The profile lines 1.29.2's UndeadAbilityFunc.txt gives it. */
static char const fra_profile[] = "[AUfu]\nOrder=frostarmor\nOrderon=frostarmoron\nOrderoff=frostarmoroff\n";

static UnitAbilities_t const fra_lich_abils = { .abilList = "AUfu" };

typedef struct { slkTestData_t *rows, *old; } fraFix_t;

/* A unit of player 0 that has AUfu, standing, with mana. */
static edict_t *fra_begin(fraFix_t *fix) {
    edict_t *lich;
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(fra_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(fra_profile));
    lich = alloc_test_unit(FRA('U', 'l', 'i', 'c'), 256.0f, 192.0f);
    lich->spawn_time = G_Time(); lich->s.player = 0; lich->svflags |= SVF_MONSTER; lich->targtype = TARG_GROUND;
    lich->stand = unit_stand; lich->collision = 16.0f;
    lich->mana.value = lich->mana.max_value = 200.0f;
    lich->data.UnitAbilities = &fra_lich_abils;
    unit_stand(lich);
    return lich;
}

static void fra_end(fraFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* frostarmoron from a script switches the Lich's Frost Armor autocast on, frostarmoroff off. */
TEST(wc3_frost_armor_autocast, frostarmoron_and_off_switch_the_autocast) {
    fraFix_t fix;
    edict_t *lich = fra_begin(&fix);
    T_ASSERT(!G_UnitAutocastIsOn(lich, FRA_ARMOR));
    T_ASSERT(G_IssueImmediateOrderById(lich, G_StringOrderId("frostarmoron")));
    T_ASSERT(G_UnitAutocastIsOn(lich, FRA_ARMOR));
    T_ASSERT(G_IssueImmediateOrderById(lich, G_StringOrderId("frostarmoroff")));
    T_ASSERT(!G_UnitAutocastIsOn(lich, FRA_ARMOR));
    fra_end(&fix);
}

#endif
