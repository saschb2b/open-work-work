#ifdef BZ_TESTS

/* A Faerie Dragon phase-shifts when a hit lands, its default autocast (#1752). 1.29.2, unit-misc-abilities.j's
 * "phase" scene: a Dragon with 77 mana attacked by two Archers shifted at 2.6 s (77 to 57 mana), 9.7 s and 17.2 s,
 * each shift 1.5 s, the 6.5 s cooldown plus the next hit apart. The engine never shifted: the hit never reached
 * Phase Shift's handler. */

#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define PSA(a, b, c, d) MAKEFOURCC(a, b, c, d)

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Apsh as 1.29.2's AbilityData.slk has it: 20 mana, 6.5 s cooldown, 1.5 s, Bpsh. */
static char const ps_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\n"
    "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"targs1\"\n"
    "C;Y2;X1;K\"Apsh\"\nC;Y2;X2;K\"Apsh\"\nC;Y2;X3;K1\nC;Y2;X4;K20\nC;Y2;X5;K6.5\nC;Y2;X6;K1.5\nC;Y2;X7;K1.5\n"
    "C;Y2;X8;K\"Bpsh\"\nC;Y2;X9;K\"_\"\n"
    "E\n";

static char const ps_profile[] = "[Apsh]\nOrder=phaseshift\nOrderon=phaseshifton\nOrderoff=phaseshiftoff\n";

static UnitAbilities_t const ps_dragon_spells = { .abilList = "Apsh", .defaultActiveAbility = PSA('A', 'p', 's', 'h') };

typedef struct { slkTestData_t *rows, *old; edict_t *dragon, *archer; } psWorld_t;

static psWorld_t ps_begin(void) {
    psWorld_t w = { parse_slk_string(ps_abilities), NULL, NULL, NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ps_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w.dragon = alloc_test_unit(PSA('e', 'f', 'd', 'r'), 0, 0);
    w.dragon->svflags |= SVF_MONSTER, w.dragon->die = unit_die, w.dragon->stand = unit_stand;
    w.dragon->s.player = 0;
    w.dragon->health.value = w.dragon->health.max_value = 450.0f;
    w.dragon->mana.max_value = 400.0f, w.dragon->mana.value = 77.0f;
    w.dragon->data.UnitAbilities = &ps_dragon_spells;
    G_ApplyDefaultAutocast(w.dragon);
    w.dragon->stand(w.dragon);
    w.archer = alloc_test_unit(PSA('e', 'a', 'r', 'c'), 300, 0);
    w.archer->svflags |= SVF_MONSTER, w.archer->s.player = 1;
    return w;
}

static void ps_end(psWorld_t *w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* The first hit shifts the Dragon out for 1.5 s and spends 20 mana. */
TEST(wc3_phase_shift_autocast, a_hit_shifts_the_dragon) {
    psWorld_t w = ps_begin();
    T_ASSERT(G_UnitAutocastIsOn(w.dragon, PSA('A', 'p', 's', 'h')));
    T_NULL(unit_findstatus(w.dragon, PSA('B', 'p', 's', 'h')));
    T_Damage(w.dragon, w.archer, 16);
    T_NOT_NULL(unit_findstatus(w.dragon, PSA('B', 'p', 's', 'h')));
    T_FEQ(w.dragon->mana.value, 57.0f, 0.01f);
    ps_end(&w);
}

/* A hit inside the 6.5 s cooldown does not shift again; the first hit after it does. */
TEST(wc3_phase_shift_autocast, the_cooldown_spaces_the_shifts) {
    psWorld_t w = ps_begin();
    T_Damage(w.dragon, w.archer, 16);
    level.time += 2000; G_RunEntities();
    T_NULL(unit_findstatus(w.dragon, PSA('B', 'p', 's', 'h')));
    T_Damage(w.dragon, w.archer, 16);
    T_NULL(unit_findstatus(w.dragon, PSA('B', 'p', 's', 'h')));
    T_FEQ(w.dragon->mana.value, 57.0f, 0.01f);
    level.time += 5000; G_RunEntities();
    T_Damage(w.dragon, w.archer, 16);
    T_NOT_NULL(unit_findstatus(w.dragon, PSA('B', 'p', 's', 'h')));
    T_FEQ(w.dragon->mana.value, 37.0f, 0.01f);
    ps_end(&w);
}
#endif
