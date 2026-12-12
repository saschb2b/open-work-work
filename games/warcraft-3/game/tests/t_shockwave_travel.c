#ifdef BZ_TESTS

/* Shockwave hit its whole corridor on the cast tick, while its missile art was still at the Tauren. In 1.29.2 the
 * wave travels: measured with paused Footmen (collision 31) in front of Tauren Chieftains, every 0.1 s it hits the
 * units within its area plus their collision of its centre, which starts 125 ahead of the caster and moves its
 * DataC 800 at Missilespeed 1050; the 900 cap splits what is left among the victims of the tick that reaches it
 * (shockwave.md). */

#include "test.h"
#include "../skills/s_skills.h"

#define SWT_CODE MAKEFOURCC('A', 'O', 's', 'h')
#define SWT_DAMAGE 70.0f // hit points; DataA, not the stock 75, so no constant can pass for it
#define SWT_LIFE 300.0f // hit points; every target's life, above one hit
#define SWT_AREA 125.0f // world units; Area1, the wave's radius, as 1.29.2's AOsh row
#define SWT_FOOT 16.0f // world units; the targets' collision radius, added to the wave's area
#define SWT_STEP 105.0f // world units; Missilespeed 1050 over one 100 ms frame
#define SWT_REACH (SWT_AREA + SWT_AREA + SWT_FOOT) // world units; how far ahead the wave hits on the cast tick
#define SWT_END (SWT_AREA + 800.0f + SWT_AREA + SWT_FOOT) // world units; the farthest hit, past DataC 800
#define SWT_FRAMES 12 // frames; 1.2 s, past the 0.76 s the wave takes to travel 800 at 1050

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Shockwave with 1.29.2's targets, cost, range, cap, length and area; damage of the fixture's own. %s is the cap. */
static char const swt_format[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"Area1\"\n"
    "C;X1;Y2;K\"AOsh\"\nC;X2;K\"AOsh\"\nC;X3;K1\nC;X4;K\"ground,structure\"\nC;X5;K100\nC;X6;K700\n"
    "C;X7;K70\nC;X8;K%s\nC;X9;K800\nC;X10;K125\n"
    "E\n";

static UnitAbilities_t const swt_spells = { .abilList = "AOsh" };
static UnitBalance_t const swt_hero = { .strength = 20, .agility = 10, .intelligence = 15 };
static UnitBalance_t const swt_still = { .healthRegenType = "none" }; /* targets keep exactly what the wave left */

/* The swapped-in AbilityData and what it replaced, and the Tauren Chieftain at the origin facing +x. */
typedef struct { slkTestData_t *rows, *old; edict_t *chief; } swtFix_t;

static swtFix_t swt_begin(cstring_t cap) {
    char slk[1024];
    swtFix_t fix;
    snprintf(slk, sizeof(slk), swt_format, cap);
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix.rows = parse_slk_string(slk);
    fix.old = G_SetSLKRows("AbilityData", fix.rows);
    fix.chief = alloc_test_unit(MAKEFOURCC('O', 't', 'c', 'h'), 0, 0);
    fix.chief->s.player = 0;
    fix.chief->svflags |= SVF_MONSTER;
    fix.chief->targtype = TARG_GROUND;
    fix.chief->data.UnitAbilities = &swt_spells;
    fix.chief->data.UnitBalance = &swt_hero;
    fix.chief->unit_state->hero.level = 1;
    fix.chief->health.value = fix.chief->health.max_value = 700;
    fix.chief->mana.value = fix.chief->mana.max_value = 500;
    fix.chief->die = unit_die; fix.chief->stand = unit_stand;
    return fix;
}

static void swt_end(swtFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

/* A standing enemy Footman of player 1 at (x, y), with no armour so every hit is DataA. */
static edict_t *swt_foe(float x, float y) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    u->s.player = 1;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->collision = SWT_FOOT;
    u->health.value = u->health.max_value = SWT_LIFE;
    u->unit_state->armor_value = 0.0f;
    u->data.UnitBalance = &swt_still;
    u->die = unit_die; u->stand = unit_stand;
    gi.LinkEntity(u);
    return u;
}

static void swt_run(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
}

static void swt_cast(swtFix_t *fix) {
    vec2_t const at = { 500.0f, 0.0f };
    T_ASSERT(S_CastPointTargetSpell(fix->chief, SWT_CODE, &at));
}

/* The frame after the cast on which the wave reaches a unit `x` ahead: its centre has to come within the area and
 * the unit's collision. */
static uint32_t swt_frame(float x) { return x <= SWT_REACH ? 0 : (uint32_t)ceilf((x - SWT_REACH) / SWT_STEP); }

/* A unit near the Tauren is hit on the cast tick, one 700 away only when the wave gets there, a unit that steps
 * into the path ahead of the wave is hit as it passes, and nobody twice. */
TEST(wc3_shockwave_travel, the_wave_hits_each_unit_when_it_reaches_it) {
    swtFix_t fix = swt_begin("0");
    edict_t *near = swt_foe(200.0f, 0.0f), *far = swt_foe(700.0f, 0.0f), *step = swt_foe(500.0f, 400.0f);
    uint32_t hit = 0;

    swt_cast(&fix);
    T_FEQ(near->health.value, SWT_LIFE - SWT_DAMAGE, 0.001f);
    T_FEQ(far->health.value, SWT_LIFE, 0.001f);
    swt_run(), hit++;
    step->s.origin2.y = 0.0f, step->s.origin.y = 0.0f;
    gi.LinkEntity(step);
    T_FEQ(step->health.value, SWT_LIFE, 0.001f);
    while (far->health.value >= SWT_LIFE && hit < SWT_FRAMES) swt_run(), hit++;
    T_EQ(hit, swt_frame(700.0f));
    T_FEQ(step->health.value, SWT_LIFE - SWT_DAMAGE, 0.001f);
    FOR_LOOP(i, SWT_FRAMES) swt_run();
    T_FEQ(near->health.value, SWT_LIFE - SWT_DAMAGE, 0.001f);
    T_FEQ(far->health.value, SWT_LIFE - SWT_DAMAGE, 0.001f);
    T_FEQ(step->health.value, SWT_LIFE - SWT_DAMAGE, 0.001f);
    swt_end(&fix);
}

/* The wave hits up to its area and a unit's collision past the end of its DataC 800, and no farther. */
TEST(wc3_shockwave_travel, the_wave_reaches_its_area_past_its_length) {
    swtFix_t fix = swt_begin("0");
    edict_t *last = swt_foe(SWT_END - 5.0f, 0.0f), *beyond = swt_foe(SWT_END + 15.0f, 0.0f);

    swt_cast(&fix);
    FOR_LOOP(i, SWT_FRAMES) swt_run();
    T_FEQ(last->health.value, SWT_LIFE - SWT_DAMAGE, 0.001f);
    T_FEQ(beyond->health.value, SWT_LIFE, 0.001f);
    swt_end(&fix);
}

/* With a 300 cap, the three units of the cast tick take their full 70; the three the next tick reaches share the 90
 * left, 30 each; the unit after them takes nothing. */
TEST(wc3_shockwave_travel, the_cap_splits_among_the_tick_that_reaches_it) {
    swtFix_t fix = swt_begin("300");
    edict_t *first[3] = { swt_foe(150.0f, 0.0f), swt_foe(200.0f, 40.0f), swt_foe(250.0f, -40.0f) };
    edict_t *second[3] = { swt_foe(290.0f, 0.0f), swt_foe(320.0f, 40.0f), swt_foe(350.0f, -40.0f) };
    edict_t *third = swt_foe(420.0f, 0.0f);

    swt_cast(&fix);
    FOR_LOOP(i, SWT_FRAMES) swt_run();
    FOR_LOOP(i, 3) T_FEQ(first[i]->health.value, SWT_LIFE - SWT_DAMAGE, 0.001f);
    FOR_LOOP(i, 3) T_FEQ(second[i]->health.value, SWT_LIFE - 30.0f, 0.001f);
    T_FEQ(third->health.value, SWT_LIFE, 0.001f);
    swt_end(&fix);
}

/* A wave saved on its way loads on its way: its thinker and travel come back and it hits the far unit on the frame
 * it would have. */
TEST(wc3_shockwave_travel, a_saved_wave_travels_on_after_loading) {
    cstring_t path = Test_TempPath("shockwave-travel-save.bin");
    swtFix_t fix = swt_begin("0");
    edict_t *far = swt_foe(700.0f, 0.0f), *wave = NULL;
    uint32_t hit = 1;

    swt_cast(&fix);
    FILTER_EDICTS(ent, ent->owner == fix.chief && ent->think == shockwave_wave_think) wave = ent;
    T_NOT_NULL(wave);
    swt_run();
    T_ASSERT(WriteGame(path));
    wave->think = NULL;
    G_GetCarrionWave(wave)->travelled = 0.0f;
    T_ASSERT(ReadGame(path));
    T_ASSERT(wave->think == shockwave_wave_think);
    T_FEQ(G_GetCarrionWave(wave)->travelled, SWT_STEP, 0.01f);
    while (far->health.value >= SWT_LIFE && hit < SWT_FRAMES) swt_run(), hit++;
    T_EQ(hit, swt_frame(700.0f));
    remove(path);
    swt_end(&fix);
}

#endif
