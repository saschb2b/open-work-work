#ifdef BZ_TESTS

/* An ally's heals reach a spell-immune unit (issue #717). Measured in 1.29.2 with JASS probe maps
 * (docs/games/warcraft-3/spell-immunity.md): Heal, Holy Light, Rejuvenation and Healing Wave were accepted on a Spell
 * Breaker and on a Mountain King under Avatar and healed them (Holy Light +200 life), while Inner Fire, Bloodlust,
 * Frost Armor, Unholy Frenzy, Invisibility, Abolish Magic and Purge were refused on them. The engine refused all of
 * these. Each test casts through the shared unit-target entry and runs whole frames through G_RunEntities. */

#include "test.h"
#include "../skills/s_skills.h"

#define SIH(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SIH_HEAL SIH('A', 'h', 'e', 'a')
#define SIH_HOLY SIH('A', 'H', 'h', 'b')
#define SIH_REJUV SIH('A', 'r', 'e', 'j')
#define SIH_WAVE SIH('A', 'O', 'h', 'w')
#define SIH_FIRE SIH('A', 'i', 'n', 'f')
#define SIH_ABOLISH SIH('A', 'a', 'd', 'm')
#define SIH_X 256.0f // world x; the caster's place, inside the test world
#define SIH_Y 192.0f // world y; caster and targets share it
#define SIH_GAP 150.0f // world units; the target east of the caster, inside every row's range
#define SIH_HURT 100.0f // hit points the target is left with of SIH_LIFE
#define SIH_LIFE 600.0f // hit points; the target's maximum
#define SIH_HOLY_HEAL 200.0f // hit points; AHhb's DataA1 in 1.29.2
#define SIH_FRAMES 30 // frames; cast point and backswing of one cast with room to spare
#define SIH_REGEN 5.0f // hit points; more than the target's life regeneration over SIH_FRAMES

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The six rows as 1.29.2's AbilityData has them where the casts read them: targs, range, cost and DataA. */
static char const sih_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y7;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Cost1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K450\nC;X6;K5\nC;X7;K25\nC;X8;K0\n"
    "C;X1;Y3;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X5;K800\nC;X6;K65\nC;X7;K200\nC;X8;K0\n"
    "C;X1;Y4;K\"Arej\"\nC;X2;K\"Arej\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,neutral\"\n"
    "C;X5;K400\nC;X6;K125\nC;X7;K400\nC;X8;K12\n"
    "C;X1;Y5;K\"AOhw\"\nC;X2;K\"AOhw\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,vuln,invu,organic\"\n"
    "C;X5;K700\nC;X6;K90\nC;X7;K130\nC;X8;K0\n"
    "C;X1;Y6;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\n"
    "C;X5;K700\nC;X6;K35\nC;X7;K10\nC;X8;K60\n"
    "C;X1;Y7;K\"Aadm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\n"
    "C;X5;K500\nC;X6;K50\nC;X7;K0\nC;X8;K0\n"
    "E\n";

static UnitAbilities_t const sih_spells = { .abilList = "Ahea,AHhb,Arej,AOhw,Ainf,Aadm" };
static UnitAbilities_t const sih_immunity = { .abilList = "Amim" };

typedef struct { slkTestData_t *rows, *old; } sihFix_t;

/* A caster of player 0 with the six spells and a hurt ally of player 0 SIH_GAP east of it, spell-immune through
 * Spell Breaker's Amim when `immune`. */
static edict_t *sih_begin(sihFix_t *fix, bool immune, edict_t **target) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(sih_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    caster = alloc_test_unit(SIH('h', 'f', 'o', 'o'), SIH_X, SIH_Y);
    caster->spawn_time = G_Time(); caster->s.player = 0; caster->svflags |= SVF_MONSTER; caster->targtype = TARG_GROUND;
    caster->stand = unit_stand; caster->collision = 16.0f;
    caster->health.value = caster->health.max_value = 500.0f;
    caster->mana.value = caster->mana.max_value = 1000.0f;
    caster->data.UnitAbilities = &sih_spells;
    unit_stand(caster);
    *target = alloc_test_unit(SIH('h', 'f', 'o', 'o'), SIH_X + SIH_GAP, SIH_Y);
    (*target)->spawn_time = G_Time(); (*target)->s.player = 0; (*target)->svflags |= SVF_MONSTER;
    (*target)->targtype = TARG_GROUND; (*target)->collision = 16.0f;
    (*target)->stand = unit_stand; unit_stand(*target);
    (*target)->health.max_value = SIH_LIFE; (*target)->health.value = SIH_HURT;
    if (immune) (*target)->data.UnitAbilities = &sih_immunity;
    T_ASSERT(S_UnitSpellImmune(*target) == immune);
    return caster;
}

static void sih_end(sihFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* Whether the caster's order of `code` on the ally is taken. */
static bool sih_takes(uint32_t code, bool immune) {
    sihFix_t fix;
    edict_t *target, *caster = sih_begin(&fix, immune, &target);
    bool const took = S_CastUnitTargetSpell(caster, code, target);
    sih_end(&fix);
    return took;
}

/* Heal, Holy Light, Rejuvenation and Healing Wave take a spell-immune ally as a vulnerable one. */
TEST(wc3_spell_immune_heals, heals_target_a_spell_immune_ally) {
    uint32_t const heals[] = { SIH_HEAL, SIH_HOLY, SIH_REJUV, SIH_WAVE };
    FOR_LOOP(i, sizeof(heals) / sizeof(*heals)) {
        T_ASSERT(sih_takes(heals[i], false));
        T_ASSERT(sih_takes(heals[i], true));
    }
}

/* Holy Light lands: the spell-immune ally gains its 200. */
TEST(wc3_spell_immune_heals, holy_light_heals_a_spell_immune_ally) {
    sihFix_t fix;
    edict_t *target, *caster = sih_begin(&fix, true, &target);
    T_ASSERT(S_CastUnitTargetSpell(caster, SIH_HOLY, target));
    FOR_LOOP(i, SIH_FRAMES) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    T_ASSERT(target->health.value >= SIH_HURT + SIH_HOLY_HEAL);
    T_ASSERT(target->health.value < SIH_HURT + SIH_HOLY_HEAL + SIH_REGEN);
    sih_end(&fix);
}

/* Inner Fire and Abolish Magic stay refused on the spell-immune ally and taken on a vulnerable one. */
TEST(wc3_spell_immune_heals, other_spells_stay_refused) {
    T_ASSERT(sih_takes(SIH_FIRE, false));
    T_ASSERT(!sih_takes(SIH_FIRE, true));
    T_ASSERT(sih_takes(SIH_ABOLISH, false));
    T_ASSERT(!sih_takes(SIH_ABOLISH, true));
}

#endif
