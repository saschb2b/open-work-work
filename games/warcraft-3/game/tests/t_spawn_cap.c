/*
 * t_spawn_cap.c - spells cast with the edict table full (issue #493). G_Spawn returns NULL at the cap (t_game_error.c);
 * each spell here used to write through that NULL at once and end the process. Now each skips its effect, leaves no
 * half-built state behind and logs what it dropped.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

#define BZ_UWAR MAKEFOURCC('U', 'w', 'a', 'r') // unit; a hero caster from the fixture data
#define BZ_HFOO MAKEFOURCC('h', 'f', 'o', 'o') // unit; fixture unit with a model, the summon and morph form below
#define BZ_AORE MAKEFOURCC('A', 'O', 'r', 'e') // rawcode; Tauren Chieftain Reincarnation

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void G_RunEntities(void);

/* Non-stock cells that get each spell past its own checks to the G_Spawn: Dark Portal's hfoo exits (stock nbal),
 * Inferno's 1 second delay (stock 1.6), Chemical Rage into hfoo (stock Nalm), Reincarnation's 5 seconds (stock 7). */
static char const sc_slk[] =
    "ID;PWXL;N;EBB;Y5;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"UnitID1\"\nC;Y1;X10;K\"Cool1\"\n"
    "C;Y2;X1;K\"ANdp\"\nC;Y2;X2;K\"ANdp\"\nC;Y2;X3;K1\nC;Y2;X4;K\"hfoo\"\nC;Y2;X5;K3\nC;Y2;X6;K3\nC;Y2;X7;K0.5\n"
    "C;Y2;X8;K0.5\n"
    "C;Y3;X1;K\"ANin\"\nC;Y3;X2;K\"ANin\"\nC;Y3;X3;K1\nC;Y3;X6;K1\n"
    "C;Y4;X1;K\"ANcr\"\nC;Y4;X2;K\"ANcr\"\nC;Y4;X3;K1\nC;Y4;X7;K10\nC;Y4;X8;K10\nC;Y4;X9;K\"hfoo\"\n"
    "C;Y5;X1;K\"AOre\"\nC;Y5;X2;K\"AOre\"\nC;Y5;X3;K1\nC;Y5;X4;K5\nC;Y5;X10;K100\nE\n";

/* Per-test world: the rows above in place of AbilityData and the cap restored on the way out. */
typedef struct { slkTestData_t *rows, *old; int cap; edict_t *caster; vec2_t point; } scFix_t;

static scFix_t sc_setup(void) {
    scFix_t fix = { .point = { 128, 96 } };
    reset_entities(); setup_test_world(); level.time = 10000;
    fix.rows = parse_slk_string(sc_slk); fix.old = G_SetSLKRows("AbilityData", fix.rows);
    fix.cap = globals.max_edicts;
    fix.caster = alloc_test_unit(BZ_UWAR, 0, 0);
    fix.caster->s.player = 0; fix.caster->svflags |= SVF_MONSTER; fix.caster->targtype = TARG_GROUND;
    fix.caster->mana.value = fix.caster->mana.max_value = 100;
    return fix;
}

/* Takes every slot G_Spawn could hand out, freed ones included, so the next G_Spawn is the NULL under test. */
static void sc_fill(void) {
    edict_t *ent;
    globals.max_edicts = globals.num_edicts;
    while ((ent = G_Spawn())) ent->svflags |= SVF_NOCLIENT;
    T_NULL(G_Spawn());
}

static void sc_done(scFix_t fix) {
    globals.max_edicts = fix.cap;
    G_SetSLKRows("AbilityData", fix.old); free_slk_rows(fix.rows);
}

static uint32_t sc_count(void (*think)(edict_t *)) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->think == think) count++;
    return count;
}

/* The ability's own A_EXECUTE, as the cast pipeline sends it once mana and cooldown are paid. */
static void sc_execute(edict_t *caster, uint32_t code, spellTarget_t st) {
    abilityitem_t const spell = S_AbilityItem(code);
    abilityCall_t const call = MAKE(abilityCall_t, .item = &spell, .target = &st);
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    T_NOT_NULL(spell.ability);
    spell.ability->proc(caster, A_EXECUTE, &call);
}

static void sc_point(scFix_t const *fix, uint32_t code) {
    sc_execute(fix->caster, code, MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = fix->point));
}

TEST(wc3_spawn_cap, flame_strike_skips_its_ground_fire) {
    scFix_t fix = sc_setup();
    sc_fill();
    sc_point(&fix, MAKEFOURCC('A', 'H', 'f', 's'));
    T_EQ(sc_count(flame_strike_tick), 0u);
    T_ASSERT(fix.caster->inuse && !M_IsDead(fix.caster));
    sc_done(fix);
}

TEST(wc3_spawn_cap, dark_portal_opens_no_portal) {
    uint32_t troops = 0;
    scFix_t fix = sc_setup();
    sc_fill();
    sc_point(&fix, MAKEFOURCC('A', 'N', 'd', 'p'));
    T_EQ(sc_count(dark_portal_think), 0u);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == BZ_HFOO) troops++;
    T_EQ(troops, 0u);
    sc_done(fix);
}

TEST(wc3_spawn_cap, a_delayed_inferno_skips_its_meteor) {
    scFix_t fix = sc_setup();
    sc_fill();
    S_InfernoLand(fix.caster, MAKEFOURCC('A', 'N', 'i', 'n'), 1, &fix.point);
    T_EQ(sc_count(inferno_think), 0u);
    sc_done(fix);
}

TEST(wc3_spawn_cap, rain_of_chaos_skips_its_landings) {
    scFix_t fix = sc_setup();
    sc_fill();
    sc_point(&fix, MAKEFOURCC('A', 'N', 'r', 'c'));
    T_EQ(sc_count(rain_of_chaos_think), 0u);
    sc_done(fix);
}

TEST(wc3_spawn_cap, flare_and_far_sight_reveal_nothing) {
    scFix_t fix = sc_setup();
    sc_fill();
    sc_point(&fix, MAKEFOURCC('A', 'f', 'l', 'a'));
    T_EQ(sc_count(human_ability_think), 0u);
    sc_point(&fix, MAKEFOURCC('A', 'O', 'f', 's'));
    T_EQ(sc_count(far_sight_think), 0u);
    sc_done(fix);
}

/* The thinker is what turns the form back; without one the caster must not morph at all, or it would stay morphed. */
TEST(wc3_spawn_cap, chemical_rage_does_not_morph_without_its_timer) {
    scFix_t fix = sc_setup();
    sc_fill();
    sc_execute(fix.caster, MAKEFOURCC('A', 'N', 'c', 'r'), MAKE(spellTarget_t, .type = SPELL_TARGET_NONE));
    T_EQ(fix.caster->class_id, BZ_UWAR);
    T_EQ(sc_count(morph_end), 0u);
    sc_done(fix);
}

/* The mark is retired and nothing explodes: no blast, and the corpse stays raisable since no explosion consumed it. */
TEST(wc3_spawn_cap, incinerate_retires_the_mark_without_a_blast) {
    scFix_t fix = sc_setup();
    abilityitem_t const spell = S_AbilityItem(MAKEFOURCC('A', 'N', 'i', 'c'));
    edict_t *victim = alloc_test_unit(BZ_HFOO, 64, 0);
    heroabilitystatus_t *slot = S_SpellApplyTimedStatus(victim, "BNic", 1, 10.0f);
    abilityCall_t call = MAKE(abilityCall_t, .item = &spell);
    T_NOT_NULL(slot);
    slot->data = slot->source_ability = spell.code; slot->rank = 1;
    slot->source = fix.caster; slot->source_spawn_time = fix.caster->spawn_time;
    call.status.slot = slot;
    sc_fill();
    T_ASSERT(CAbilityIncinerate(victim, A_STATUS_DEATH, &call));
    T_EQ(sc_count(incinerate_explode_think), 0u);
    T_ASSERT(!(victim->aiflags & AI_CORPSE_UNRAISABLE));
    sc_done(fix);
}

/* A unit that cannot schedule its return dies for good: triggers hear the death and Reincarnation stays ready, where
 * it used to crash (and before that would have left a dead hero that neither died for triggers nor came back). */
TEST(wc3_spawn_cap, a_reincarnation_without_its_timer_is_an_ordinary_death) {
    scFix_t fix = sc_setup();
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('o', 'g', 'r', 'u'), 64, 0);
    uint32_t deaths = 0;
    enemy->s.player = 1; enemy->svflags |= SVF_MONSTER;
    fix.caster->health.value = fix.caster->health.max_value = 400;
    fix.caster->unit_state->ranks[0] = MAKE(heroability_t, .code = BZ_AORE, .level = 1);
    fix.caster->die = unit_die;
    G_FreeEventQueue(); memset(level.events.handlers, 0, sizeof(level.events.handlers));
    sc_fill();
    T_Damage(fix.caster, enemy, 100000);
    T_ASSERT(M_IsDead(fix.caster));
    T_EQ(sc_count(reincarnation_think), 0u);
    for (uint32_t i = level.events.read; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == EVENT_UNIT_DEATH && G_QueuedEvent(i)->edict == fix.caster) deaths++;
    T_EQ(deaths, 1u);
    T_ASSERT(S_SpellCooldownReady(fix.caster, BZ_AORE));
    G_FreeEventQueue(); memset(level.events.handlers, 0, sizeof(level.events.handlers));
    sc_done(fix);
}

/* UnitDamagePoint with a delay keeps its job on an edict; with none to be had the delayed hit is dropped. */
TEST(wc3_spawn_cap, a_delayed_damage_point_is_dropped) {
    scFix_t fix = sc_setup();
    edict_t *victim = alloc_test_unit(BZ_HFOO, 128, 96);
    float const life = victim->health.value = victim->health.max_value = 300;
    victim->svflags |= SVF_MONSTER;
    scriptDamagePoint_t const hit = { .dmg = { .source = fix.caster, .amount = 50 }, .at = fix.point, .radius = 100,
                                      .delay = 1 };
    sc_fill();
    G_ScriptDamagePoint(&hit);
    T_EQ(sc_count(damage_point_think), 0u);
    level.time += 2000; G_RunEntities();
    T_FEQ(victim->health.value, life, 0.001f);
    sc_done(fix);
}

#endif
