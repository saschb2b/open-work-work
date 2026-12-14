#ifdef BZ_TESTS
/*
 * t_volcano_hero_damage.c - Volcano's damage is spell damage: a Hero takes the Spells-on-Hero factor.
 *
 * 1.29.2 measured (tools/parity/probes/hero-effects-neutral2.j, round Volcano; Firelord, level 1, DataE 100,
 * DataF 0.5): the Archmage took 70 from a full-damage rock and 35 from a half-damage one (DamageBonusSpells 0.70
 * against the hero armor), the Footman 100 and 50, the spell-immune Footman 100 and 50, the Scout Tower 200 (DataD 2).
 * The engine dealt raw damage, 100 to the Archmage (#1833).
 */
#include "t_utils.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

#define VHD_LIFE 500.0f // hit points; every unit's life before the wave
#define VHD_FULL 40.0f // damage; fixture DataE, not stock 100, so the hit is read from the data
#define VHD_DEF_HERO 5u // defense type index; Hero armor in the damage table (small, medium, large, fort, normal, hero)

static char const vhd_abilities[] =
    "ID;PWXL;N;EBB;Y2;X16\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\nC;Y1;X10;K\"Area1\"\n"
    "C;Y1;X11;K\"DataA1\"\nC;Y1;X12;K\"DataB1\"\nC;Y1;X13;K\"DataC1\"\nC;Y1;X14;K\"DataD1\"\nC;Y1;X15;K\"DataE1\"\n"
    "C;Y1;X16;K\"DataF1\"\n"
    "C;Y2;X1;K\"ANvc\"\nC;Y2;X2;K\"ANvc\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"ground,structure,notself\"\nC;Y2;X5;K\"0\"\n"
    "C;Y2;X6;K\"0\"\nC;Y2;X7;K\"800\"\nC;Y2;X8;K\"1\"\nC;Y2;X9;K\"1\"\nC;Y2;X10;K\"400\"\nC;Y2;X11;K\"0\"\n"
    "C;Y2;X12;K\"2\"\nC;Y2;X13;K\"3\"\nC;Y2;X14;K\"3\"\nC;Y2;X15;K\"40\"\nC;Y2;X16;K\"0.25\"\nE\n";
static UnitBalance_t const vhd_unit = { .maxHealth = 500, .healthRegenType = "none" };
static UnitBalance_t const vhd_hero = { .maxHealth = 500, .strength = 20, .healthRegenType = "none" };

static edict_t *vhd_spawn(uint32_t class_id, uint32_t player, float x, UnitBalance_t const *bal) {
    edict_t *ent = alloc_test_unit(class_id, x, 0);
    ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = VHD_LIFE;
    ent->data.UnitBalance = (UnitBalance_t *)bal;
    return ent;
}

/* The first wave's one rock, cast through the production spell path: near it the Footman takes DataE and the Hero DataE
 * times the Spells-on-Hero factor. */
TEST(wc3_volcano_hero_damage, hero_takes_the_spell_factor) {
    slkTestData_t *rows = parse_slk_string(vhd_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *foot, *hero;
    reset_entities(); setup_test_world(); level.time = 1000; memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = vhd_spawn(MAKEFOURCC('H','p','a','l'), 0, -300, &vhd_hero);
    foot = vhd_spawn(MAKEFOURCC('h','f','o','o'), 1, -40, &vhd_unit);
    hero = vhd_spawn(MAKEFOURCC('H','p','a','l'), 1, 40, &vhd_hero);
    hero->unit_state->defense_type = VHD_DEF_HERO;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','v','c'), .level = 1);
    T_ASSERT(G_UnitIsHero(hero));
    T_ASSERT(S_CastPointTargetSpell(caster, MAKEFOURCC('A','N','v','c'), &(vec2_t){ 0, 0 }));
    while (level.time < 1000u + 2750u) level.time += FRAMETIME, G_RunEntities(); /* the wave's one rock (DataA 0) lands */
    T_FEQ(foot->health.value, VHD_LIFE - VHD_FULL, 0.001f);
    T_FEQ(hero->health.value, VHD_LIFE - VHD_FULL * G_AttackTypeDamageMultiplier(ATK_SPELLS, VHD_DEF_HERO), 0.001f);
    T_ASSERT(G_AttackTypeDamageMultiplier(ATK_SPELLS, VHD_DEF_HERO) < 1.0f);
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
