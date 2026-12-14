#ifdef BZ_TESTS

/* Autocast Spell Steal steals again whenever its cooldown allows (#1698). 1.29.2, unit-autocast-idle.j rows
 * `spellsteal`: a Spell Breaker beside an enemy Footman that a Shaman kept Bloodlusted stole at 3.3, 6.6, 9.9 s ...
 * every 3.3 s, and the Footman had no Bloodlust at 30 s. The engine stole once: the stolen Bloodlust sat on the Spell
 * Breaker, its only friend, and a receiver that already had the buff was refused. */

#include "test.h"
#include "../skills/s_skills.h"

#define SSR(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SSR_CODE SSR('A', 's', 'p', 's')
#define SSR_BBLO SSR('B', 'b', 'l', 'o')

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Spell Steal as 1.29.2's row has it, with a 70 range and 32 area so only the caster can receive. */
static char const ssr_slk[] =
    "ID;PWXL;N;EBB;Y2;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Cool1\"\n"
    "C;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Area1\"\n"
    "C;Y2;X1;K\"Asps\"\nC;Y2;X2;K\"Asps\"\nC;Y2;X3;K\"1\"\n"
    "C;Y2;X4;K\"air,ground,friend,enemy,neutral,self\"\n"
    "C;Y2;X5;K\"75\"\nC;Y2;X6;K\"3\"\nC;Y2;X7;K\"70\"\nC;Y2;X8;K\"32\"\nE\n";

static UnitAbilities_t const ssr_abilities = { .abilList = "Asps" };

/* The enemy's Shaman casts Bloodlust on it again. */
static void ssr_bloodlust(edict_t *enemy) {
    status_application_t const app = {
        .buff = "Bblo", .level = 1, .duration = 60.0f,
        .buff_flags = WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL | WC3_STATUS_BUFF_TRANSFERABLE
    };
    T_NOT_NULL(unit_applystatus(enemy, &app));
}

/* The second steal, after the 3 s cooldown, takes the renewed Bloodlust although the Spell Breaker has one. */
TEST(wc3_spell_steal_repeat, steals_again_after_the_cooldown) {
    slkTestData_t *rows = parse_slk_string(ssr_slk), *old;
    reset_entities(); setup_test_world(); level.time = 3000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy = alloc_test_unit(SSR('h', 'f', 'o', 'o'), 64, 0);
    edict_t *breaker = alloc_test_unit(SSR('h', 's', 'p', 't'), 0, 0);
    abilityitem_t item = S_AbilityItem(SSR_CODE);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    breaker->data.UnitAbilities = &ssr_abilities;
    breaker->svflags |= SVF_MONSTER; enemy->svflags |= SVF_MONSTER;
    breaker->targtype = enemy->targtype = TARG_GROUND;
    breaker->s.player = 0; enemy->s.player = 1;
    breaker->mana.value = breaker->mana.max_value = 300;
    breaker->unit_state->ranks[0] = MAKE(heroability_t, .code = SSR_CODE, .level = 1);
    T_ASSERT(G_SetUnitAutocast(breaker, SSR_CODE, true));
    ssr_bloodlust(enemy);
    T_ASSERT(S_AbilityMessage(breaker, A_AUTOCAST_ACQUIRE, &call));
    T_ASSERT(S_UnitHasStatus(breaker, SSR_BBLO));
    T_ASSERT(!S_UnitHasStatus(enemy, SSR_BBLO));
    ssr_bloodlust(enemy);
    level.time += 3300;
    T_ASSERT(S_AbilityMessage(breaker, A_AUTOCAST_ACQUIRE, &call));
    T_ASSERT(!S_UnitHasStatus(enemy, SSR_BBLO));
    T_ASSERT(S_UnitHasStatus(breaker, SSR_BBLO));
    T_FEQ(breaker->mana.value, 150.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
