#ifdef BZ_TESTS
/*
 * t_stampede_custom_targs.c - Custom w3a Stampede and wave target lists (#2778).
 *
 * Retail 1.29.2 measured (build/stampede_probe custom w3a probes, 2026-12-17):
 * World Editor saves UI\UnitEditorData.txt [targetList] names ("enemies", "allies",
 * and 4-letter alts like "grou,enem") in war3map.w3a atar. S_SpellAllowsAreaTarget
 * searched for literal "enemy"/"ally" substrings, so custom Stampede/Shockwave/
 * Carrion Swarm/Breath of Fire/Cluster Rockets with "...,enemies,neutral" rejected
 * every enemy player unit (0 hits), while "ground,enemies" hit allies and own units.
 * Retail also rejects "none", preserves the cast rank for in-flight Stampede beasts
 * after ability removal, and still spawns colliding beasts when Missileart is empty.
 */
#include "t_utils.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"
#include "../units/hero_ability_delete.h"

#define SCT_LIFE 5000.0f // hit points; enough to absorb multiple Stampede/wave hits without dying
#define SCT_FRAMES 25u // frames; 2.5 s at 100 ms/frame, enough for beasts/waves to travel and detonate

static UnitBalance_t const sct_balance = { .healthRegenType = "none" };

/* AbilityData rows mirroring custom w3a Stampede and wave/rocket variants. */
static char const sct_abilities[] =
    "ID;PWXL;N;EBB;Y12;X24\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"reqLevel\"\n"
    "C;X5;K\"targs1\"\nC;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"DataE1\"\n"
    "C;X11;K\"DataF1\"\nC;X12;K\"Area1\"\nC;X13;K\"Rng1\"\nC;X14;K\"Dur1\"\nC;X15;K\"HeroDur1\"\n"
    "C;X16;K\"targs2\"\nC;X17;K\"DataA2\"\nC;X18;K\"DataB2\"\nC;X19;K\"DataC2\"\nC;X20;K\"DataD2\"\n"
    "C;X21;K\"DataE2\"\nC;X22;K\"Area2\"\nC;X23;K\"Dur2\"\nC;X24;K\"HeroDur2\"\n"
    /* A0s1: Stampede with World Editor plural "enemies,neutral" and reqLevel=1 */
    "C;Y2;X1;K\"A0s1\"\nC;X2;K\"ANst\"\nC;X3;K1\nC;X4;K1\n"
    "C;X5;K\"ground,structure,debris,enemies,neutral\"\nC;X6;K10\nC;X7;K55\nC;X8;K100\nC;X9;K275\nC;X10;K0.1\n"
    "C;X12;K200\nC;X13;K300\nC;X14;K2\nC;X15;K2\n"
    /* A0s2: Stampede with "ground,enemies" (no neutral) */
    "C;Y3;X1;K\"A0s2\"\nC;X2;K\"ANst\"\nC;X3;K1\nC;X4;K6\n"
    "C;X5;K\"ground,enemies\"\nC;X6;K10\nC;X7;K55\nC;X8;K100\nC;X9;K275\nC;X10;K0.1\n"
    "C;X12;K200\nC;X13;K300\nC;X14;K2\nC;X15;K2\n"
    /* A0s3: Stampede with "ground,allies" */
    "C;Y4;X1;K\"A0s3\"\nC;X2;K\"ANst\"\nC;X3;K1\nC;X4;K6\n"
    "C;X5;K\"ground,allies\"\nC;X6;K10\nC;X7;K55\nC;X8;K100\nC;X9;K275\nC;X10;K0.1\n"
    "C;X12;K200\nC;X13;K300\nC;X14;K2\nC;X15;K2\n"
    /* A0s4: Stampede with 4-letter alt tokens "grou,enem" */
    "C;Y5;X1;K\"A0s4\"\nC;X2;K\"ANst\"\nC;X3;K1\nC;X4;K6\n"
    "C;X5;K\"grou,enem\"\nC;X6;K10\nC;X7;K55\nC;X8;K100\nC;X9;K275\nC;X10;K0.1\n"
    "C;X12;K200\nC;X13;K300\nC;X14;K2\nC;X15;K2\n"
    /* A0s5: Stampede with "none" */
    "C;Y6;X1;K\"A0s5\"\nC;X2;K\"ANst\"\nC;X3;K1\nC;X4;K6\n"
    "C;X5;K\"none\"\nC;X6;K10\nC;X7;K55\nC;X8;K100\nC;X9;K275\nC;X10;K0.1\n"
    "C;X12;K200\nC;X13;K300\nC;X14;K2\nC;X15;K2\n"
    /* A0s6: Stampede with empty Missileart */
    "C;Y7;X1;K\"A0s6\"\nC;X2;K\"ANst\"\nC;X3;K1\nC;X4;K6\n"
    "C;X5;K\"ground,enemies\"\nC;X6;K10\nC;X7;K55\nC;X8;K100\nC;X9;K275\nC;X10;K0.1\n"
    "C;X12;K200\nC;X13;K300\nC;X14;K2\nC;X15;K2\n"
    /* A0s7: Multi-level Stampede (lvl1=structure,enemies 50 dmg; lvl2=ground,enemies 123 dmg) */
    "C;Y8;X1;K\"A0s7\"\nC;X2;K\"ANst\"\nC;X3;K2\nC;X4;K6\n"
    "C;X5;K\"structure,enemies\"\nC;X6;K10\nC;X7;K55\nC;X8;K50\nC;X9;K275\nC;X10;K0.1\n"
    "C;X12;K400\nC;X13;K300\nC;X14;K2\nC;X15;K2\n"
    "C;X16;K\"ground,enemies\"\nC;X17;K10\nC;X18;K55\nC;X19;K123\nC;X20;K275\nC;X21;K0.1\n"
    "C;X22;K400\nC;X23;K2\nC;X24;K2\n"
    /* A0w1: Shockwave with "ground,structure,enemies,neutral" */
    "C;Y9;X1;K\"A0w1\"\nC;X2;K\"AOsh\"\nC;X3;K1\nC;X4;K1\n"
    "C;X5;K\"ground,structure,enemies,neutral\"\nC;X6;K100\nC;X7;K900\nC;X8;K400\nC;X9;K125\n"
    "C;X12;K125\nC;X13;K700\n"
    /* A0w2: Shockwave with "none" */
    "C;Y10;X1;K\"A0w2\"\nC;X2;K\"AOsh\"\nC;X3;K1\nC;X4;K1\n"
    "C;X5;K\"none\"\nC;X6;K100\nC;X7;K900\nC;X8;K400\nC;X9;K125\n"
    "C;X12;K125\nC;X13;K700\n"
    /* A0w3: Carrion Swarm with "ground,air,enemies,neutral" */
    "C;Y11;X1;K\"A0w3\"\nC;X2;K\"AUcs\"\nC;X3;K1\nC;X4;K1\n"
    "C;X5;K\"ground,air,enemies,neutral\"\nC;X6;K100\nC;X7;K900\nC;X8;K400\nC;X9;K300\n"
    "C;X12;K100\nC;X13;K700\n"
    /* A0w4: Cluster Rockets with "air,ground,enemies,neutral,structure" */
    "C;Y12;X1;K\"A0w4\"\nC;X2;K\"ANcs\"\nC;X3;K1\nC;X4;K1\n"
    "C;X5;K\"air,ground,enemies,neutral,structure\"\nC;X6;K25\nC;X7;K0.25\nC;X8;K6\nC;X9;K200\nC;X10;K1\n"
    "C;X11;K1.01\nC;X12;K200\nC;X13;K800\nC;X14;K1.01\nC;X15;K1.01\nE\n";

static char const sct_profile[] =
    "[ANst]\nOrder=stampede\nMissileart=TestUI\\Models\\anim_projectile.mdx\nMissilespeed=500\n"
    "[A0s6]\nOrder=stampede\nMissileart=\nMissilespeed=500\n"
    "[AOsh]\nOrder=shockwave\nMissileart=TestUI\\Models\\anim_projectile.mdx\nMissilespeed=1050\n"
    "[AUcs]\nOrder=carrionswarm\nMissileart=TestUI\\Models\\anim_projectile.mdx\nMissilespeed=1100\n"
    "[ANcs]\nOrder=clusterrockets\nMissileart=TestUI\\Models\\anim_projectile.mdx\nMissilespeed=700\n";

static void sct_setup_alliances(void) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    memset(level.alliances, 0, sizeof(level.alliances));
    info->players[0].playerType = kPlayerTypeHuman;
    info->players[1].playerType = kPlayerTypeHuman;
    info->players[2].playerType = kPlayerTypeHuman;
    G_InitPlayerAlliances(info);
    /* Player 0 and Player 2 are allies; Player 1 is an enemy; Neutral Passive is passive to all. */
    level.alliances[0][2] = (1u << ALLIANCE_PASSIVE) | (1u << ALLIANCE_SHARED_SPELLS);
    level.alliances[2][0] = (1u << ALLIANCE_PASSIVE) | (1u << ALLIANCE_SHARED_SPELLS);
}

static edict_t *sct_unit(uint32_t class_id, uint32_t player, float x, float y, TARGTYPE targtype) {
    edict_t *u = alloc_test_unit(class_id, x, y);
    u->svflags |= SVF_MONSTER;
    u->s.player = player;
    u->targtype = targtype;
    u->collision = 31.0f;
    u->health.value = u->health.max_value = SCT_LIFE;
    u->mana.value = u->mana.max_value = 500.0f;
    u->data.UnitBalance = (UnitBalance_t *)&sct_balance;
    u->stand = unit_stand;
    u->die = unit_die;
    unit_stand(u);
    return u;
}

static void sct_step(uint32_t frames) {
    FOR_LOOP(f, frames) { level.time += FRAMETIME; level.framenum++; G_RunEntities(); }
}

/* World Editor's plural "enemies,neutral" and "ground,enemies" / "ground,allies" / "grou,enem" / "none" masks. */
TEST(wc3_stampede_custom_targs, world_editor_plural_and_alt_target_masks) {
    slkTestData_t *rows = parse_slk_string(sct_abilities), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t const s1 = MAKEFOURCC('A','0','s','1'), s2 = MAKEFOURCC('A','0','s','2');
    uint32_t const s3 = MAKEFOURCC('A','0','s','3'), s4 = MAKEFOURCC('A','0','s','4');
    uint32_t const s5 = MAKEFOURCC('A','0','s','5');
    edict_t *caster, *enemy, *ally, *own, *nhost, *npass, *air;
    reset_entities(); setup_test_world(); sct_setup_alliances();
    caster = sct_unit(MAKEFOURCC('N','b','s','t'), 0, 0, 0, TARG_GROUND);
    enemy = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 100, 0, TARG_GROUND);
    ally = sct_unit(MAKEFOURCC('h','f','o','o'), 2, 100, 0, TARG_GROUND);
    own = sct_unit(MAKEFOURCC('h','f','o','o'), 0, 100, 0, TARG_GROUND);
    nhost = sct_unit(MAKEFOURCC('h','f','o','o'), PLAYER_NEUTRAL_AGGRESSIVE, 100, 0, TARG_GROUND);
    npass = sct_unit(MAKEFOURCC('h','f','o','o'), PLAYER_NEUTRAL_PASSIVE, 100, 0, TARG_GROUND);
    air = sct_unit(MAKEFOURCC('h','g','r','y'), 1, 100, 0, TARG_AIR);

    /* "ground,structure,debris,enemies,neutral" hits enemies & neutrals, spares ally, own and air. */
    T_ASSERT(S_SpellAllowsAreaTarget(s1, caster, enemy));
    T_ASSERT(S_SpellAllowsAreaTarget(s1, caster, nhost));
    T_ASSERT(S_SpellAllowsAreaTarget(s1, caster, npass));
    T_ASSERT(!S_SpellAllowsAreaTarget(s1, caster, ally));
    T_ASSERT(!S_SpellAllowsAreaTarget(s1, caster, own));
    T_ASSERT(!S_SpellAllowsAreaTarget(s1, caster, air));

    /* "ground,enemies" (no neutral) hits enemy & neutral hostile, spares ally, own and neutral passive. */
    T_ASSERT(S_SpellAllowsAreaTarget(s2, caster, enemy));
    T_ASSERT(S_SpellAllowsAreaTarget(s2, caster, nhost));
    T_ASSERT(!S_SpellAllowsAreaTarget(s2, caster, ally));
    T_ASSERT(!S_SpellAllowsAreaTarget(s2, caster, own));
    T_ASSERT(!S_SpellAllowsAreaTarget(s2, caster, npass));

    /* "ground,allies" hits ally only, spares own and enemy. */
    T_ASSERT(S_SpellAllowsAreaTarget(s3, caster, ally));
    T_ASSERT(!S_SpellAllowsAreaTarget(s3, caster, own));
    T_ASSERT(!S_SpellAllowsAreaTarget(s3, caster, enemy));

    /* 4-letter alt tokens "grou,enem" hit enemy and spare ally. */
    T_ASSERT(S_SpellAllowsAreaTarget(s4, caster, enemy));
    T_ASSERT(!S_SpellAllowsAreaTarget(s4, caster, ally));

    /* "none" rejects every target. */
    T_ASSERT(!S_SpellAllowsAreaTarget(s5, caster, enemy));
    T_ASSERT(!S_SpellAllowsAreaTarget(s5, caster, ally));

    /* G_GetTargetType handles ally/allies/alli, enemy/enemies/enem, and oversized tokens safely. */
    T_EQ(G_GetTargetType("ally"), TARG_ALLIES);
    T_EQ(G_GetTargetType("allies"), TARG_ALLIES);
    T_EQ(G_GetTargetType("alli"), TARG_ALLIES);
    T_EQ(G_GetTargetType("enemy"), TARG_ENEMIES);
    T_EQ(G_GetTargetType("enemies"), TARG_ENEMIES);
    T_EQ(G_GetTargetType("enem"), TARG_ENEMIES);
    T_EQ(G_GetTargetType("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"), TARG_NONE);

    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* End-to-end custom Stampede cast through the order pipeline: beasts collide and damage enemies with "enemies,neutral". */
TEST(wc3_stampede_custom_targs, custom_stampede_enemies_plural_collides_and_damages) {
    slkTestData_t *rows = parse_slk_string(sct_abilities), *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const abil_s1 = { .abilList = "A0s1" };
    static UnitAbilities_t const abil_s5 = { .abilList = "A0s5" };
    edict_t *caster1, *enemy1, *ally1, *caster5, *enemy5;
    reset_entities(); setup_test_world(); sct_setup_alliances(); level.time = 1000;
    T_ASSERT(G_TestPushAbilityConfig(sct_profile));

    caster1 = sct_unit(MAKEFOURCC('N','b','s','t'), 0, 0, 0, TARG_GROUND);
    caster1->data.UnitAbilities = &abil_s1;
    enemy1 = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 100, 0, TARG_GROUND);
    ally1 = sct_unit(MAKEFOURCC('h','f','o','o'), 2, 100, 40, TARG_GROUND);

    caster5 = sct_unit(MAKEFOURCC('N','b','s','t'), 0, 0, 1500, TARG_GROUND);
    caster5->data.UnitAbilities = &abil_s5;
    enemy5 = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 100, 1500, TARG_GROUND);

    T_ASSERT(unit_issueorder(caster1, "stampede", &(vec2_t){ 200, 0 }));
    T_ASSERT(unit_issueorder(caster5, "stampede", &(vec2_t){ 200, 1500 }));
    sct_step(SCT_FRAMES);

    T_ASSERT(enemy1->health.value < SCT_LIFE);
    T_FEQ(ally1->health.value, SCT_LIFE, 0.001f);
    T_FEQ(enemy5->health.value, SCT_LIFE, 0.001f);

    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Retail 1.29.2 (s10_noart_en): empty Missileart still spawns colliding Stampede beasts that damage enemies. */
TEST(wc3_stampede_custom_targs, empty_missile_art_still_deals_damage) {
    slkTestData_t *rows = parse_slk_string(sct_abilities), *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const abil_s6 = { .abilList = "A0s6" };
    edict_t *caster, *enemy;
    reset_entities(); setup_test_world(); sct_setup_alliances(); level.time = 1000;
    T_ASSERT(G_TestPushAbilityConfig(sct_profile));

    caster = sct_unit(MAKEFOURCC('N','b','s','t'), 0, 0, 0, TARG_GROUND);
    caster->data.UnitAbilities = &abil_s6;
    enemy = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 100, 0, TARG_GROUND);

    T_ASSERT(unit_issueorder(caster, "stampede", &(vec2_t){ 200, 0 }));
    sct_step(SCT_FRAMES);
    T_ASSERT(enemy->health.value < SCT_LIFE);

    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Retail 1.29.2 (a010_rm_mid): in-flight level-2 Stampede beasts retain level 2's targs after caster loses the skill. */
TEST(wc3_stampede_custom_targs, inflight_beast_retains_cast_rank_after_ability_removed) {
    slkTestData_t *rows = parse_slk_string(sct_abilities), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t const code = MAKEFOURCC('A','0','s','7');
    edict_t *caster, *enemy;
    reset_entities(); setup_test_world(); sct_setup_alliances(); level.time = 1000;
    T_ASSERT(G_TestPushAbilityConfig(sct_profile));

    caster = sct_unit(MAKEFOURCC('N','b','s','t'), 0, 0, 0, TARG_GROUND);
    T_ASSERT(G_ActorAddSkill(caster, code));
    T_EQ(G_UnitSetAbilityLevel(caster, code, 2), 2u);
    /* Place enemy 300 ahead (Area=400 -> beasts spawn at x=-400, 700 away -> 1.4 s flight). */
    enemy = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 300, 0, TARG_GROUND);

    T_ASSERT(unit_issueorder(caster, "stampede", &(vec2_t){ 200, 0 }));
    sct_step(6); /* beasts have launched and are still in flight */
    T_ASSERT(G_DeleteHeroAbility(caster, code));
    sct_step(25);
    /* Level 2 deals 123 dmg and allows ground; falling back to level 1 ("structure,enemies") deals 0. */
    T_ASSERT(enemy->health.value <= SCT_LIFE - 123.0f + 0.01f);

    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Audit of wave and rocket spells: Shockwave, Carrion Swarm, Cluster Rockets with World Editor "enemies,neutral" / "none". */
TEST(wc3_stampede_custom_targs, wave_and_rocket_spells_accept_world_editor_enemies_plural) {
    slkTestData_t *rows = parse_slk_string(sct_abilities), *old = G_SetSLKRows("AbilityData", rows);
    static UnitAbilities_t const abil_w1 = { .abilList = "A0w1" };
    static UnitAbilities_t const abil_w2 = { .abilList = "A0w2" };
    static UnitAbilities_t const abil_w3 = { .abilList = "A0w3" };
    static UnitAbilities_t const abil_w4 = { .abilList = "A0w4" };
    edict_t *c1, *e1, *a1, *c2, *e2, *c3, *e3, *c4, *e4, *a4;
    reset_entities(); setup_test_world(); sct_setup_alliances(); level.time = 1000;
    T_ASSERT(G_TestPushAbilityConfig(sct_profile));

    c1 = sct_unit(MAKEFOURCC('O','t','c','h'), 0, 0, 0, TARG_GROUND); c1->data.UnitAbilities = &abil_w1;
    e1 = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 150, 0, TARG_GROUND);
    a1 = sct_unit(MAKEFOURCC('h','f','o','o'), 2, 150, 40, TARG_GROUND);

    c2 = sct_unit(MAKEFOURCC('O','t','c','h'), 0, 0, 1000, TARG_GROUND); c2->data.UnitAbilities = &abil_w2;
    e2 = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 150, 1000, TARG_GROUND);

    c3 = sct_unit(MAKEFOURCC('U','d','r','e'), 0, 0, 2000, TARG_GROUND); c3->data.UnitAbilities = &abil_w3;
    e3 = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 150, 2000, TARG_GROUND);

    c4 = sct_unit(MAKEFOURCC('N','t','i','n'), 0, 0, 3000, TARG_GROUND); c4->data.UnitAbilities = &abil_w4;
    e4 = sct_unit(MAKEFOURCC('h','f','o','o'), 1, 200, 3000, TARG_GROUND);
    a4 = sct_unit(MAKEFOURCC('h','f','o','o'), 2, 200, 3040, TARG_GROUND);

    T_ASSERT(unit_issueorder(c1, "shockwave", &(vec2_t){ 200, 0 }));
    T_ASSERT(unit_issueorder(c2, "shockwave", &(vec2_t){ 200, 1000 }));
    T_ASSERT(unit_issueorder(c3, "carrionswarm", &(vec2_t){ 200, 2000 }));
    T_ASSERT(unit_issueorder(c4, "clusterrockets", &(vec2_t){ 200, 3000 }));
    sct_step(SCT_FRAMES);

    T_FEQ(e1->health.value, SCT_LIFE - 100.0f, 0.01f);
    T_FEQ(a1->health.value, SCT_LIFE, 0.01f);
    T_FEQ(e2->health.value, SCT_LIFE, 0.01f);
    T_FEQ(e3->health.value, SCT_LIFE - 100.0f, 0.01f);
    T_ASSERT(e4->health.value < SCT_LIFE);
    T_FEQ(a4->health.value, SCT_LIFE, 0.01f);

    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
