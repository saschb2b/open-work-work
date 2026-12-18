#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../units/death_timing.h"

/* #2764: 1.29.2 blows up what an artillery weapon kills: the body is gone at once, its Special Art plays and no corpse
 * stays. Only a unit whose Death Type can be raised blows up, never a Hero. The kinds below are the probe's:
 * tools/parity/probes/artillery-blast.j, results in docs/games/warcraft-3/corpse-mechanics.md. */

#define BLAST_ID(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define BLAST_LIFE 10.0f // hit points; below the 100 damage of the one hit a test resolves
#define BLAST_HIT 100 // damage; the raw roll of that hit

static char const blast_units[] =
    "ID;PWXL;N;EBB;Y6;X2\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"deathType\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K3\n"
    "C;Y3;X1;K\"h001\"\nC;Y3;X2;K1\n"
    "C;Y4;X1;K\"ocat\"\nC;Y4;X2;K2\n"
    "C;Y5;X1;K\"uske\"\nC;Y5;X2;K0\n"
    "C;Y6;X1;K\"Hpal\"\nC;Y6;X2;K3\nE\n";
static char const blast_reincarnation[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Cool1\"\n"
    "C;Y2;X1;K\"ACrn\"\nC;Y2;X2;K\"ACrn\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"5\"\nC;Y2;X5;K\"100\"\nE\n";

static slkTestData_t *blast_rows, *blast_old;

static void blast_begin(void) {
    reset_entities(); setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    blast_rows = parse_slk_string(blast_units);
    blast_old = G_SetSLKRows("UnitData", blast_rows);
}

static void blast_end(void) {
    G_SetSLKRows("UnitData", blast_old);
    free_slk_rows(blast_rows);
    reset_entities(); setup_test_world();
}

static edict_t *blast_unit(uint32_t id, uint32_t player, float x, float life) {
    edict_t *ent = alloc_test_unit(id, x, 0.0f);
    ent->health.value = ent->health.max_value = life;
    ent->svflags |= SVF_MONSTER;
    ent->s.player = player;
    ent->targtype = TARG_GROUND;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->unit_state->defense_type = 7; /* the "none" defense: the hit lands whole */
    ent->unit_state->armor_value = 0.0f;
    return ent;
}

/* Every unit within `full` of the impact takes the whole hit. */
static artillery_t blast_profile(float full) {
    return MAKE(artillery_t, .attack_type = ATK_CHAOS, .targets_allowed = WC3_TARGET_FLAG_GROUND,
                .area_targets = WC3_TARGET_FLAG_GROUND, .area_full = full);
}

static bool blast_blown_up(edict_t const *ent) {
    return (ent->svflags & SVF_DEADMONSTER) && (ent->s.renderfx & RF_HIDDEN) && (ent->aiflags & AI_CORPSE_NO_DECAY) &&
           !G_UnitIsRaisableCorpse(ent);
}

static bool blast_ordinary_death(edict_t const *ent) {
    return (ent->svflags & SVF_DEADMONSTER) && !(ent->s.renderfx & RF_HIDDEN) && !(ent->aiflags & AI_CORPSE_NO_DECAY);
}

/* The aimed unit and one beside it, then every Death Type. */
TEST(wc3_artillery_blast, an_artillery_kill_blows_up_what_can_be_raised) {
    blast_begin();
    edict_t *gun = blast_unit(BLAST_ID('o','c','a','t'), 0, -600.0f, 500.0f);
    edict_t *aimed = blast_unit(BLAST_ID('h','f','o','o'), 1, 0.0f, BLAST_LIFE), *beside = blast_unit(BLAST_ID('h','0','0','1'), 1, 20.0f, BLAST_LIFE);
    edict_t *machine = blast_unit(BLAST_ID('o','c','a','t'), 1, 40.0f, BLAST_LIFE), *bones = blast_unit(BLAST_ID('u','s','k','e'), 1, 60.0f, BLAST_LIFE);
    edict_t *hero = blast_unit(BLAST_ID('H','p','a','l'), 1, 80.0f, BLAST_LIFE);
    edict_t *survivor = blast_unit(BLAST_ID('h','f','o','o'), 1, 100.0f, 500.0f);
    artillery_t const profile = blast_profile(150.0f);

    S_ResolveArtilleryPointHit(gun, aimed, &aimed->s.origin2, BLAST_HIT, &profile);

    T_ASSERT(blast_blown_up(aimed));
    T_ASSERT(blast_blown_up(beside));
    T_ASSERT(blast_ordinary_death(machine));
    T_ASSERT(blast_ordinary_death(bones));
    T_ASSERT(blast_ordinary_death(hero));
    T_FEQ(survivor->health.value, 400.0f, 0.001f);
    unit_die(survivor, NULL); /* the blast that spared it leaves no mark on its later death */
    T_ASSERT(blast_ordinary_death(survivor));
    blast_end();
}

/* A Frost Wyrm's splash and any other weapon leave the corpse. */
TEST(wc3_artillery_blast, a_splash_missile_leaves_the_corpse) {
    blast_begin();
    edict_t *wyrm = blast_unit(BLAST_ID('o','c','a','t'), 0, -600.0f, 500.0f);
    edict_t *aimed = blast_unit(BLAST_ID('h','f','o','o'), 1, 0.0f, BLAST_LIFE), *beside = blast_unit(BLAST_ID('h','f','o','o'), 1, 20.0f, BLAST_LIFE);
    artillery_t const profile = blast_profile(150.0f);

    S_ResolveMissileSplashHit(wyrm, aimed, &aimed->s.origin2, BLAST_HIT, &profile);

    T_ASSERT(blast_ordinary_death(aimed));
    T_ASSERT(blast_ordinary_death(beside));
    blast_end();
}

/* SetUnitExploded follows the same rule: a Demolisher, a Skeleton Warrior and a Hero die as usual under it. */
TEST(wc3_artillery_blast, set_unit_exploded_needs_a_raisable_body) {
    static uint32_t const kinds[] = { BLAST_ID('h','f','o','o'), BLAST_ID('o','c','a','t'), BLAST_ID('u','s','k','e'), BLAST_ID('H','p','a','l') };
    blast_begin();
    FOR_LOOP(i, sizeof(kinds) / sizeof(*kinds)) {
        edict_t *ent = blast_unit(kinds[i], 1, 100.0f * i, BLAST_LIFE);
        ent->aiflags |= AI_SCRIPT_EXPLODED;
        unit_die(ent, NULL);
        T_ASSERT(i == 0 ? blast_blown_up(ent) : blast_ordinary_death(ent));
    }
    blast_end();
}

/* 1.29.2 brought a Footman with Reincarnation back from a Demolisher's kill; blowing it up removed it for good. */
TEST(wc3_artillery_blast, a_unit_that_reincarnates_is_not_blown_up) {
    blast_begin();
    slkTestData_t *rows = parse_slk_string(blast_reincarnation), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *gun = blast_unit(BLAST_ID('o','c','a','t'), 0, -600.0f, 500.0f), *foot = blast_unit(BLAST_ID('h','f','o','o'), 1, 0.0f, BLAST_LIFE);
    artillery_t const profile = blast_profile(50.0f);
    foot->unit_state->overrides.added[0] = BLAST_ID('A','C','r','n');
    foot->unit_state->overrides.added_count = 1;

    S_ResolveArtilleryPointHit(gun, foot, &foot->s.origin2, BLAST_HIT, &profile);

    T_ASSERT(blast_ordinary_death(foot));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    blast_end();
}

/* 1.29.2 takes the shadow with the killing blow and gives it back to a resurrected unit and a revived Hero. */
TEST(wc3_artillery_blast, a_dead_unit_casts_no_shadow) {
    blast_begin();
    edict_t *foot = blast_unit(BLAST_ID('h','f','o','o'), 1, 0.0f, BLAST_LIFE), *hero = blast_unit(BLAST_ID('H','p','a','l'), 1, 100.0f, BLAST_LIFE);
    unit_die(foot, NULL);
    unit_die(hero, NULL);
    T_ASSERT(foot->s.renderfx & RF_NO_SHADOW);
    T_ASSERT(hero->s.renderfx & RF_NO_SHADOW);
    G_ReviveCorpse(foot, 1.0f);
    T_ASSERT(G_ReviveHero(hero, 0.0f, 0.0f));
    T_ASSERT(!(foot->s.renderfx & RF_NO_SHADOW));
    T_ASSERT(!(hero->s.renderfx & RF_NO_SHADOW));
    blast_end();
}
#endif
