#ifdef BZ_TESTS

/* Which of the buffs whose target lists name no side Abolish Magic takes, as measured in 1.29.2
 * (docs/games/warcraft-3/dispel-magic.md#measured-in-1292): a Dryad of the buffed unit's player and one of its enemy
 * cast Abolish Magic on twin targets. Banish goes from an ally only, Unholy Frenzy from an enemy only; Berserk,
 * Purge's slow, Storm Bolt's stun BPSE and Slow Poison stay on both. Before (issue #599) Banish stayed on both and
 * Unholy Frenzy went from an ally only. */

#include "test.h"
#include "../skills/s_skills.h"

#define BSM(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define BSM_AADM BSM('A', 'a', 'd', 'm')
#define BSM_LIFE 500.0f // hit points; Purge's summon damage is 0 here and nothing else hurts
#define BSM_TIME 60.0f // seconds; every buff outlasts the test

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* 1.29.2's target lists and BuffIDs of the producers (Purge's slow factor and mana cells left out), with durations
 * that outlast the test. */
static char const bsm_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y8;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataA1\"\n"
    "C;X1;Y2;K\"Aadm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\nC;X5;K500\n"
    "C;X1;Y3;K\"AHbn\"\nC;X2;K\"AHbn\"\nC;X3;K1\nC;X4;K\"air,ground,nonsapper,organic\"\nC;X5;K800\nC;X6;K60\n"
    "C;X7;K60\nC;X8;K\"BHbn\"\n"
    "C;X1;Y4;K\"Auhf\"\nC;X2;K\"Auhf\"\nC;X3;K1\nC;X4;K\"air,ground,organic\"\nC;X5;K500\nC;X6;K60\nC;X7;K60\n"
    "C;X8;K\"BUhf\"\n"
    "C;X1;Y5;K\"Absk\"\nC;X2;K\"Absk\"\nC;X3;K1\nC;X4;K\"_\"\nC;X6;K60\nC;X7;K60\nC;X8;K\"Bbsk\"\n"
    "C;X1;Y6;K\"Aprg\"\nC;X2;K\"Aprg\"\nC;X3;K1\nC;X4;K\"air,ground,ward,vuln,invu,tree\"\nC;X5;K700\nC;X6;K60\n"
    "C;X7;K60\nC;X8;K\"Bprg\"\nC;X9;K1\n"
    "C;X1;Y7;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"air,ground,debris,enemy,neutral,organic\"\nC;X8;K\"BPSE\"\n"
    "C;X1;Y8;K\"Aspo\"\nC;X2;K\"Aspo\"\nC;X3;K1\nC;X4;K\"air,ground,organic\"\nC;X8;K\"Bspo,Bssd\"\n"
    "E\n";

typedef struct { slkTestData_t *rows, *old; edict_t *dryad, *maker; } bsmWorld_t;

static edict_t *bsm_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(BSM('h', 'f', 'o', 'o'), x, y);
    unit->s.player = player; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = BSM_LIFE;
    unit->mana.value = unit->mana.max_value = BSM_LIFE;
    return unit;
}

/* Player 0's Dryad with Abolish Magic, and player 1's unit that casts the producers. */
static bsmWorld_t bsm_begin(void) {
    bsmWorld_t w = { .rows = parse_slk_string(bsm_abilities) };
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    w.dryad = bsm_unit(0, 0, 0);
    w.dryad->unit_state->ranks[0] = MAKE(heroability_t, .code = BSM_AADM, .level = 1);
    w.maker = bsm_unit(0, 300, 1);
    return w;
}

static void bsm_end(bsmWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* `code`'s buff on `target`, as the producer's execute applies it: cast by the target on itself for a self buff
 * (Berserk), else by a unit of the other player (Purge slows enemies only). */
static void bsm_produce(bsmWorld_t const *w, cstring_t code, edict_t *target, bool self) {
    abilityitem_t item = S_AbilityItem(FS_SLKKey(code));
    spellTarget_t const st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &st);
    edict_t *caster = self ? target : w->maker;
    w->maker->s.player = target->s.player ? 0 : 1;
    caster->unit_state->ranks[1] = MAKE(heroability_t, .code = FS_SLKKey(code), .level = 1);
    S_AbilityMessage(caster, A_EXECUTE, &call);
}

/* Whether `buff`, applied by `code` (or added with no side when `code` is NULL), is still on the Dryad's ally and on
 * its enemy after it cast Abolish Magic on each: bit 0 the ally, bit 1 the enemy. */
static uint32_t bsm_left(cstring_t code, cstring_t buff, bool self) {
    bsmWorld_t w = bsm_begin();
    edict_t *mine = bsm_unit(-200, 0, 0), *theirs = bsm_unit(200, 0, 1);
    uint32_t const id = FS_SLKKey(buff);
    uint32_t left = 0;
    FOR_LOOP(i, 2) {
        edict_t *t = i ? theirs : mine;
        if (code) bsm_produce(&w, code, t, self);
        else T_ASSERT(unit_addtimedstatus(t, buff, 1, BSM_TIME));
        T_ASSERT(S_UnitHasStatus(t, id));
        T_ASSERT(S_CastUnitTargetSpell(w.dryad, BSM_AADM, t));
        left |= S_UnitHasStatus(t, id) ? 1u << i : 0;
    }
    bsm_end(w);
    return left;
}

/* Banish is negative: Abolish Magic takes it off an ally and leaves it on an enemy. */
TEST(wc3_buff_side_measured, banish_goes_from_an_ally_only) {
    T_EQ(bsm_left("AHbn", "BHbn", false), 2u);
}

/* Unholy Frenzy is positive: Abolish Magic takes it off an enemy and leaves it on an ally. */
TEST(wc3_buff_side_measured, unholy_frenzy_goes_from_an_enemy_only) {
    T_EQ(bsm_left("Auhf", "BUhf", false), 1u);
}

/* Berserk, Purge's slow, Storm Bolt's BPSE (its list names enemies) and Slow Poison stay on both. */
TEST(wc3_buff_side_measured, berserk_purge_storm_bolt_and_slow_poison_stay_on_both) {
    T_EQ(bsm_left("Absk", "Bbsk", true), 3u);
    T_EQ(bsm_left("Aprg", "Bprg", false), 3u);
    T_EQ(bsm_left(NULL, "BPSE", false), 3u);
    T_EQ(bsm_left(NULL, "Bspo", false), 3u);
}

#endif
