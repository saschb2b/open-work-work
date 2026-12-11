#ifdef BZ_TESTS
/* Retail gives a player with few heroes more experience per kill, by the tier of their town hall: ItemFunc.txt has
 * [TWN2] XPFactor=0.15,0 and [TWN3] XPFactor=0.30,0 in 1.29.2, lists indexed by the player's hero count less one.
 * The tier is the last of the hero type's own requirement tiers (Requires, Requires1, Requires2) the player meets.
 * Nothing read XPFactor, so a lone Paladin got 48 experience from a level 3 creep beside a Castle as beside a Town
 * Hall, where retail gives 62. docs/games/warcraft-3/hero-abilities.md has how this was measured. */
#include <string.h>
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

#define XPF_HERO MAKEFOURCC('H','0','x','p') // the fixture's Paladin with 1.29.2's Hpal requirement tiers
#define XPF_KEEP MAKEFOURCC('h','k','e','e') // the fixture's tier 2 hall
#define XPF_CASTLE MAKEFOURCC('h','c','a','s') // a tier 3 hall, made from the Keep (the fixture has none)
#define XPF_CREEP MAKEFOURCC('n','0','x','3') // a level 3 unit: 60 experience by the fixture's GrantNormalXP formula
#define XPF_BASE 48 // experience; 60 x HeroFactorXP's 80% for a level 1 hero, with no bonus

/* The retail rows the bonus reads, as 1.29.2's ItemFunc.txt has them. */
static char const xpf_halls[] =
    "[TWN1]\nDependencyOr=htow,ogre,etol,unpl\nXPFactor=0\n"
    "[TWN2]\nDependencyOr=hkee,ostr,etoa,unp1\nXPFactor=0.15,0\n"
    "[TWN3]\nDependencyOr=hcas,ofrt,etoe,unp2\nXPFactor=0.30,0\n";

/* The map overrides that give the fixture retail's hall chain, a hero that requires it and a level 3 creep. */
typedef struct {
    mapInfo_t mapinfo;
    mapInfo_t const *saved;
    unitData_t stock[1], custom[3];
    unitModification_t keep_mods[1], hero_mods[3], creep_mods[1];
    stbIniCache_t misc;
    void *saved_misc;
    edict_t *hero, *creep;
} xpfFix_t;

static int32_t const xpf_level = 3;

static edict_t *xpf_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *ent = alloc_test_unit(class_id, x, 0);
    ent->s.player = player;
    ent->svflags |= SVF_MONSTER;
    ent->health.value = ent->health.max_value = 500;
    return ent;
}

static bool xpf_setup(xpfFix_t *f) {
    memset(f, 0, sizeof(*f));
    f->keep_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','u','p','t'), .type = mod_string, .data = "hcas");
    f->hero_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','r','q','c'), .type = mod_string, .data = "3");
    f->hero_mods[1] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','r','q','1'), .type = mod_string, .data = "hkee");
    f->hero_mods[2] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','r','q','2'), .type = mod_string, .data = "hcas");
    f->creep_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','l','e','v'), .type = mod_int, .data = (void *)&xpf_level);
    f->stock[0] = MAKE(unitData_t, .originalUnitID = XPF_KEEP, .numbeOfModifications = 1, .modifications = f->keep_mods);
    f->custom[0] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('H','p','a','l'), .newUnitID = XPF_HERO, .numbeOfModifications = 3, .modifications = f->hero_mods);
    f->custom[1] = MAKE(unitData_t, .originalUnitID = XPF_KEEP, .newUnitID = XPF_CASTLE);
    f->custom[2] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = XPF_CREEP, .numbeOfModifications = 1, .modifications = f->creep_mods);
    reset_entities(); setup_test_world();
    f->saved = level.mapinfo;
    f->mapinfo = MAKE(mapInfo_t, .num_originalUnits = 1, .originalUnits = f->stock, .num_userCreatedUnits = 3, .userCreatedUnits = f->custom);
    f->mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &f->mapinfo;
    G_SetMapUnitOverrides(&f->mapinfo);
    f->saved_misc = game.config.misc.source;
    if (!Stb_IniCacheLoad(&f->misc, "TestData\\HeroXPFormula.txt") || !G_TestPushAbilityConfig(xpf_halls)) return false;
    game.config.misc.source = f->misc.source;
    g_edicts[0].client->ps.number = 0;
    f->hero = xpf_unit(XPF_HERO, 0, 0);
    f->hero->unit_state->hero.level = 1;
    f->creep = xpf_unit(XPF_CREEP, 100, PLAYER_NEUTRAL_AGGRESSIVE);
    return true;
}

static void xpf_done(xpfFix_t *f) {
    G_TestPopAbilityConfig();
    game.config.misc.source = f->saved_misc;
    Stb_IniCacheFree(&f->misc);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = f->saved;
    reset_entities(); setup_test_world();
}

/* What the hero gains from one more kill of `victim`. */
static int xpf_kill(xpfFix_t *f, edict_t *victim) {
    f->hero->unit_state->hero.level = 1;
    f->hero->unit_state->hero.xp = 0;
    G_GrantKillXP(victim, f->hero);
    return (int)f->hero->unit_state->hero.xp;
}

/* 60 x 0.8 is 48 beside a Town Hall, x 1.15 is 55 beside a Keep and x 1.30 is 62 beside a Castle. */
TEST(wc3_xp_factor, lone_hero_gains_more_by_hall_tier) {
    xpfFix_t f;
    edict_t *hall;

    T_ASSERT(xpf_setup(&f));
    T_EQ(xpf_kill(&f, f.creep), XPF_BASE); /* no hall at all */
    hall = xpf_unit(MAKEFOURCC('h','t','o','w'), 400, 0);
    T_EQ(xpf_kill(&f, f.creep), XPF_BASE);
    G_FreeEdict(hall);
    hall = xpf_unit(XPF_KEEP, 400, 0);
    T_EQ(xpf_kill(&f, f.creep), 55);
    G_FreeEdict(hall);
    xpf_unit(XPF_CASTLE, 400, 0); /* a Castle is a Keep too: the Keep's Upgrade names it */
    T_EQ(xpf_kill(&f, f.creep), 62);
    xpf_done(&f);
}

/* The list's second entry, 0, serves every player with two or more heroes; an enemy's hall gives nothing. */
TEST(wc3_xp_factor, second_hero_ends_the_bonus) {
    xpfFix_t f;
    edict_t *second;

    T_ASSERT(xpf_setup(&f));
    xpf_unit(XPF_CASTLE, 400, 1);
    T_EQ(xpf_kill(&f, f.creep), XPF_BASE);
    xpf_unit(XPF_CASTLE, 400, 0);
    T_EQ(xpf_kill(&f, f.creep), 62);
    second = xpf_unit(XPF_HERO, 5000, 0); /* out of HeroExpRange: it takes no share, and still ends the bonus */
    T_EQ(xpf_kill(&f, f.creep), XPF_BASE);
    second->health.value = 0; /* a dead hero is still one of the player's heroes */
    second->svflags |= SVF_DEADMONSTER;
    T_EQ(xpf_kill(&f, f.creep), XPF_BASE);
    G_FreeEdict(second);
    T_EQ(xpf_kill(&f, f.creep), 62);
    xpf_done(&f);
}

/* Retail applies the bonus to every kill, not to creeps only: an enemy's level 3 unit gives 60, and 78 with it. */
TEST(wc3_xp_factor, bonus_applies_to_player_units_too) {
    xpfFix_t f;
    edict_t *enemy;

    T_ASSERT(xpf_setup(&f));
    enemy = xpf_unit(XPF_CREEP, 100, 1);
    T_EQ(xpf_kill(&f, enemy), 60);
    xpf_unit(XPF_CASTLE, 400, 0);
    T_EQ(xpf_kill(&f, enemy), 78);
    xpf_done(&f);
}

/* A hero type with no requirement tiers (the fixture's Paladin, like the campaign's heroes in retail) meets every
 * tier, so it gets the highest tier's bonus with no hall; TWN4..TWN9 have no list and leave TWN3's 0.30. */
TEST(wc3_xp_factor, hero_without_requirement_tiers_gets_the_top_tier) {
    xpfFix_t f;

    T_ASSERT(xpf_setup(&f));
    G_FreeEdict(f.hero);
    f.hero = xpf_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    T_EQ(xpf_kill(&f, f.creep), 62);
    xpf_done(&f);
}
#endif
