#ifdef BZ_TESTS

/* A spell's thinker holds no ground (issue #1543). Stampede's emitter keeps the spell's Area in `collision`, and the
 * static-obstacle bake stamped every visible non-unit edict with a collision as unwalkable, so a bake while the
 * stampede ran (a lizard ending, a removed destructable) closed a square 2 x Area wide around the target point.
 * heroprobe round 18 then created its units after Stampede's round: every point within 1000 of the old target was
 * unwalkable, the hero was created overlapping and its Footmen 700-1100 away from where CreateUnit asked. */

#include "t_utils.h"

#define TKP_START 1000u // milliseconds; level.time when the test orders
#define TKP_AREA 600.0f // world units; Area1, non-stock (stock 1000) so the stamp would cover the spawn point
#define TKP_FRAMES 5u // frames; the channel starts on the order and keeps running for Dur1 (6 s)

static char const tkp_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"DataE1\"\nC;Y1;X9;K\"Area1\"\nC;Y1;X10;K\"Dur1\"\n"
    "C;Y1;X11;K\"HeroDur1\"\nC;Y1;X12;K\"levels\"\nC;Y1;X13;K\"Rng1\"\n"
    "C;Y2;X1;K\"ANst\"\nC;Y2;X2;K\"ANst\"\nC;Y2;X3;K\"ground,enemy\"\nC;Y2;X4;K2\nC;Y2;X5;K55\nC;Y2;X6;K60\n"
    "C;Y2;X7;K275\nC;Y2;X8;K0.2\nC;Y2;X9;K600\nC;Y2;X10;K6\nC;Y2;X11;K6\nC;Y2;X12;K1\nC;Y2;X13;K800\nE\n";
static char const tkp_profile[] = "[ANst]\nOrder=stampede\n";
static UnitAbilities_t const tkp_spells = { .abilList = "ANst" };

static edict_t *tkp_unit(float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = 0; ent->targtype = TARG_GROUND;
    ent->health.max_value = ent->health.value = 500.0f;
    ent->mana.value = ent->mana.max_value = 500.0f;
    ent->collision = 16.0f;
    ent->stand = unit_stand; ent->die = unit_die; unit_stand(ent);
    return ent;
}

/* heroprobe's layout: the caster at the origin stampedes toward (250,0); the next round asks for a Footman at
 * (-150,150), 427 from the target and inside the emitter's Area, while a static footprint change rebakes pathing. */
TEST(wc3_spell, stampede_emitter_leaves_pathing_open_across_a_static_rebake) {
    slkTestData_t *rows = parse_slk_string(tkp_abilities), *old;
    vec2_t const ask = { -150, 150 };
    edict_t *caster, *emitter = NULL, *footman;
    vec2_t placed;
    reset_entities(); setup_test_world(); level.time = TKP_START;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(tkp_profile));
    caster = tkp_unit(0, 0);
    caster->data.UnitAbilities = &tkp_spells;
    T_ASSERT(unit_issueorder(caster, "stampede", &(vec2_t){ 250, 0 }));
    FOR_LOOP(i, TKP_FRAMES) { level.time += FRAMETIME, level.framenum++; G_RunEntities(); }
    FILTER_EDICTS(ent, ent->think == stampede_channel_think) { emitter = ent; break; }
    T_NOT_NULL(emitter);
    if (!emitter) goto cleanup;
    T_FEQ(emitter->collision, TKP_AREA, 0.001f); /* the Area the stamp used to cover */
    CM_BakeStaticObstacles();
    T_ASSERT(CM_PointIsPathableForRadiusFlags(&ask, 16.0f, CM_PATHING_UNWALKABLE));
    T_ASSERT(CM_PointIsPathableForRadiusFlags(&emitter->s.origin2, 16.0f, CM_PATHING_UNWALKABLE));
    footman = tkp_unit(ask.x, ask.y);
    T_ASSERT(G_FindUnitUnstuckPosition(footman, &ask, &placed));
    T_FEQ(placed.x, ask.x, 0.001f);
    T_FEQ(placed.y, ask.y, 0.001f);
cleanup:
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

#endif /* BZ_TESTS */
