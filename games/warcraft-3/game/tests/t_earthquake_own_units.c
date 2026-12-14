#ifdef BZ_TESTS

/* Earthquake slows every ground unit in it, the caster's own and the Far Seer himself included (#1790). 1.29.2,
 * hero-effects-orc.j round "Earthquake": BOeq went onto the Far Seer and his own Footman from 1.0 to 27.0 s as onto
 * the enemies; the engine slowed enemies only. The caster's own buildings still take no damage (the patched rule,
 * t_spell.c's earthquake_retail_mask_is_enemy_only_and_reaches_invisible_units). */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define EOU_BOEQ MAKEFOURCC('B', 'O', 'e', 'q')

/* AOeq with 1.29.2's target list and no effect delay. */
static char const eou_slk[] =
    "ID;PWXL;N;EBB;Y2;X14\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
    "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\n"
    "C;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"DataC1\"\nC;Y1;X12;K\"Area1\"\n"
    "C;Y1;X13;K\"BuffID1\"\nC;Y1;X14;K\"levels\"\n"
    "C;Y2;X1;K\"AOeq\"\nC;Y2;X2;K\"AOeq\"\nC;Y2;X3;K\"ground,structure,debris,tree\"\n"
    "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"1000\"\n"
    "C;Y2;X7;K\"5\"\nC;Y2;X8;K\"5\"\nC;Y2;X9;K\"0\"\n"
    "C;Y2;X10;K\"10\"\nC;Y2;X11;K\"0.75\"\nC;Y2;X12;K\"300\"\n"
    "C;Y2;X13;K\"BOeq\"\nC;Y2;X14;K\"1\"\nE\n";

static UnitAbilities_t const eou_abilities = { .abilList = "AOeq" };

static edict_t *eou_unit(uint32_t class_id, uint32_t player, float x) {
    edict_t *u = alloc_test_unit(class_id, x, 0);
    u->s.player = player; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 500;
    u->mana.value = u->mana.max_value = 500;
    u->stand = unit_stand; u->movetype = MOVETYPE_NONE; unit_stand(u);
    return u;
}

TEST(wc3_earthquake_own_units, slows_the_caster_and_his_own_units) {
    slkTestData_t *rows = parse_slk_string(eou_slk), *old;
    reset_entities(); setup_test_world(); level.time = 0;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *seer = eou_unit(MAKEFOURCC('O', 'f', 'a', 'r'), 0, 0), *thinker = NULL;
    edict_t *own = eou_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0, 60), *enemy = eou_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, -60);
    vec2_t const point = { 0, 0 };
    seer->data.UnitAbilities = &eou_abilities;
    T_ASSERT(S_CastPointTargetSpell(seer, MAKEFOURCC('A', 'O', 'e', 'q'), &point));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == seer) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    if (thinker) earthquake_think(thinker);
    T_EQ(G_UnitStatusLevel(enemy, EOU_BOEQ), 1);
    T_EQ(G_UnitStatusLevel(own, EOU_BOEQ), 1);
    T_EQ(G_UnitStatusLevel(seer, EOU_BOEQ), 1);
    S_SpellCancelChannel(seer);
    if (thinker) earthquake_think(thinker);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* The slow lasts 2.0 s from each pulse, and a building whose body reaches into the area is shaken. 1.29.2's BOeq
 * ended 2.0-2.2 s after the last pulse where the engine's ended 1.5 s after it, and its Scout Tower about 310 from
 * the centre of a 250 Earthquake took 50 a second, which the engine never dealt (hero-effects-orc.j). */
TEST(wc3_earthquake_own_units, slow_lasts_two_seconds_and_building_edge_is_hit) {
    slkTestData_t *rows = parse_slk_string(eou_slk), *old;
    reset_entities(); setup_test_world(); level.time = 0;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *seer = eou_unit(MAKEFOURCC('O', 'f', 'a', 'r'), 0, 0), *thinker = NULL;
    edict_t *enemy = eou_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, -60);
    edict_t *tower = eou_unit(MAKEFOURCC('h', 'w', 't', 'w'), 1, 340);
    heroabilitystatus_t *slow;
    vec2_t const point = { 0, 0 };
    tower->targtype = TARG_STRUCTURE; tower->s.flags |= EF_BUILDING; tower->collision = 60.0f;
    seer->data.UnitAbilities = &eou_abilities;
    T_ASSERT(S_CastPointTargetSpell(seer, MAKEFOURCC('A', 'O', 'e', 'q'), &point));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == seer) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    if (thinker) earthquake_think(thinker);
    slow = unit_findstatus(enemy, EOU_BOEQ);
    T_NOT_NULL(slow);
    if (slow) T_EQ(slow->timestamp, G_Time() + 2000u);
    T_FEQ(tower->health.value, 490.0f, 0.001f);
    S_SpellCancelChannel(seer);
    if (thinker) earthquake_think(thinker);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
