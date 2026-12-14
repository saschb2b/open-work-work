#ifdef BZ_TESTS
/*
 * t_stampede_beast_path.c - Where Stampede's beasts start and stop.
 *
 * 1.29.2 measured (tools/parity/probes/stampede-rate.j and stampede-reach.j; Beastmaster, Stampede level 1, Area 1000,
 * Missilespeed 500, cast 250 ahead): a beast starts Area behind the caster, anywhere within Area to either side of the
 * cast line, and runs 2 x Area forward. A Footman 500 behind the caster was hit, one at 1000 ahead was first blasted at
 * 4.55 s (0.5 EFFECT + 1929 / 500 + DataE 0.2 = 4.56), one at 1100 ahead never; one 850 to the side was hit, one 1100
 * to the side never. The engine started beasts on the cast point's line, Area/2 to either side, and ran them Area
 * forward, so they met units near the cast point at once and twice as often (#1826).
 */
#include "t_utils.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

#define SBP_AREA 600.0f // world units; fixture Area1, not stock 1000, so the geometry is read from the data
#define SBP_FRAMES 40u // frames; 4 s of channel, 8 beasts at the fixture's 2 per second
#define SBP_EPS 1.0f // world units; tolerance for the start and end of a beast's run

static char const sbp_abilities[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\nC;X9;K\"DataE1\"\nC;X10;K\"Area1\"\nC;X11;K\"Dur1\"\nC;X12;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"ANst\"\nC;X2;K\"ANst\"\nC;X3;K1\nC;X4;K\"ground,structure,enemy,neutral\"\nC;X5;K2\nC;X6;K55\n"
    "C;X7;K60\nC;X8;K275\nC;X9;K0.2\nC;X10;K600\nC;X11;K30\nC;X12;K30\nE\n";
static char const sbp_profile[] =
    "[ANst]\nOrder=stampede\nMissileart=TestUI\\Models\\anim_projectile.mdx\nMissilespeed=500\n";
static UnitAbilities_t const sbp_spells = { .abilList = "ANst" };

/* Through the order and the scheduler: every beast's run ends Area ahead of the caster, within Area of the cast line,
 * 2 x Area from where it started; and the beasts use more than half of that width. */
TEST(wc3_stampede_beast_path, beasts_run_from_area_behind_the_caster) {
    slkTestData_t *rows = parse_slk_string(sbp_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster;
    uint32_t beasts = 0; /* beast-frames seen */
    float widest = 0.0f;
    reset_entities(); setup_test_world(); level.time = 1000;
    T_ASSERT(G_TestPushAbilityConfig(sbp_profile));
    caster = alloc_test_unit(MAKEFOURCC('N','b','s','t'), 100, 200);
    caster->svflags |= SVF_MONSTER; caster->s.player = 0; caster->targtype = TARG_GROUND;
    caster->mana.value = caster->mana.max_value = 500.0f;
    caster->data.UnitAbilities = &sbp_spells;
    caster->stand = unit_stand; unit_stand(caster);
    T_ASSERT(unit_issueorder(caster, "stampede", &(vec2_t){ 350, 200 }));
    FOR_LOOP(f, SBP_FRAMES) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        FILTER_EDICTS(beast, beast->prethink == stampede_beast_prethink && G_GetChannel(beast)) {
            vec2_t const end = G_GetChannel(beast)->origin;
            float const lateral = end.y - 200.0f;
            /* A beast runs along +x, the cast direction: Area ahead of the caster, within Area of its line */
            T_FEQ(end.x, 100.0f + SBP_AREA, SBP_EPS);
            T_ASSERT(fabsf(lateral) <= SBP_AREA + SBP_EPS);
            T_ASSERT(beast->s.origin2.x >= 100.0f - SBP_AREA - SBP_EPS && beast->s.origin2.x <= end.x + SBP_EPS);
            T_FEQ(beast->s.origin2.y, end.y, SBP_EPS);
            widest = MAX(widest, fabsf(lateral));
            beasts++;
        }
    }
    T_ASSERT(beasts > 0);
    T_ASSERT(widest > SBP_AREA * 0.5f);
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* A blast takes a unit whose collision reaches into DataD, as 1.29.2's area spells do (#1751): a Footman of collision
 * 31 whose centre is 25 past the blast's edge is hit, one 35 past is spared. */
TEST(wc3_stampede_beast_path, blast_reaches_the_unit_collision) {
    slkTestData_t *rows = parse_slk_string(sbp_abilities), *old = G_SetSLKRows("AbilityData", rows);
    static UnitBalance_t const still = { .healthRegenType = "none" };
    uint32_t const code = MAKEFOURCC('A','N','s','t');
    edict_t *caster, *near, *past, *beast;
    reset_entities(); setup_test_world(); memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = alloc_test_unit(MAKEFOURCC('N','b','s','t'), -2000, 0);
    near = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 275 + 25, 0);
    past = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 275 + 35);
    caster->s.player = 0, near->s.player = past->s.player = 1;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    FOR_LOOP(i, 2) {
        edict_t *foot = i ? past : near;
        foot->svflags |= SVF_MONSTER, foot->targtype = TARG_GROUND, foot->collision = 31;
        foot->health.value = foot->health.max_value = 500, foot->data.UnitBalance = (UnitBalance_t *)&still;
    }
    beast = S_SpellIdentityThinker(caster, code, NULL);
    T_NOT_NULL(beast);
    if (beast) {
        beast->resources = 1, beast->damage = 60, beast->wait = 275, beast->freetime = G_Time();
        beast->s.origin2 = MAKE(vec2_t, 0, 0);
        stampede_blast_think(beast);
    }
    T_FEQ(near->health.value, 440.0f, 0.001f);
    T_FEQ(past->health.value, 500.0f, 0.001f);
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
