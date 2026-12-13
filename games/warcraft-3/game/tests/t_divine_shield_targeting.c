#ifdef BZ_TESTS

/* Divine Shield answers spell targeting as spell immunity (issue #660). Measured in 1.29.2 with JASS probe maps
 * (docs/games/warcraft-3/spell-immunity.md): a Paladin under Divine Shield refused Abolish Magic from an ally and an
 * enemy Dryad and an enemy Death Coil, as a Spell Breaker and an Avatar did, and took an ally's Holy Light and Heal;
 * a Footman made invulnerable by SetUnitInvulnerable took Abolish Magic. The engine took Abolish Magic on the shield.
 * Each test casts Divine Shield and the spells through the shared cast entries. */

#include "test.h"
#include "../skills/s_skills.h"

#define DST(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define DST_SHIELD DST('A', 'H', 'd', 's')
#define DST_ABOLISH DST('A', 'a', 'd', 'm')
#define DST_HOLY DST('A', 'H', 'h', 'b')
#define DST_HEAL DST('A', 'h', 'e', 'a')
#define DST_COIL DST('A', 'U', 'd', 'c')
#define DST_X 256.0f // world x; the target's place, inside the test world
#define DST_Y 192.0f // world y; target and casters share it
#define DST_GAP 150.0f // world units; each caster west of the target, inside every row's range

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The five rows as 1.29.2's AbilityData has them where the casts read them. */
static char const dst_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Cost1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K\"invu,vuln\"\nC;X6;K25\nC;X8;K15\nC;X9;K15\nC;X10;K\"BHds\"\n"
    "C;X1;Y3;K\"Aadm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\nC;X5;K500\nC;X6;K50\n"
    "C;X1;Y4;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X5;K800\nC;X6;K65\nC;X7;K200\n"
    "C;X1;Y5;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K450\nC;X6;K5\nC;X7;K25\n"
    "C;X1;Y6;K\"AUdc\"\nC;X2;K\"AUdc\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X5;K800\nC;X6;K75\nC;X7;K100\n"
    "E\n";

static UnitAbilities_t const dst_paladin = { .abilList = "AHds" };
static UnitAbilities_t const dst_casters = { .abilList = "Aadm,AHhb,Ahea,AUdc" };

/* How the target is protected. */
typedef enum { DST_BARE, DST_DIVINE_SHIELD, DST_SCRIPTED } dstGuard_t;

typedef struct { slkTestData_t *rows, *old; } dstFix_t;

static edict_t *dst_unit(uint32_t player, float x, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(DST('h', 'f', 'o', 'o'), x, DST_Y);
    unit->spawn_time = G_Time(); unit->s.player = player; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->collision = 16.0f; unit_stand(unit);
    unit->health.max_value = 600.0f; unit->health.value = 300.0f;
    unit->mana.value = unit->mana.max_value = 500.0f;
    unit->data.UnitAbilities = abilities;
    return unit;
}

/* A hurt unit of player 0 at DST_X guarded by `guard`. */
static edict_t *dst_begin(dstFix_t *fix, dstGuard_t guard) {
    edict_t *target;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances)); /* players 0 and 1 are enemies */
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(dst_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    target = dst_unit(0, DST_X, &dst_paladin);
    if (guard == DST_DIVINE_SHIELD) T_ASSERT(S_CastNoTargetSpell(target, DST_SHIELD));
    if (guard == DST_SCRIPTED) G_SetUnitFlag(target, UNIT_FLAG_INVULNERABLE, true);
    T_ASSERT(S_UnitInvulnerable(target) == (guard != DST_BARE));
    T_ASSERT(!unit_findstatus(target, DST('B', 'H', 'd', 's')) == (guard != DST_DIVINE_SHIELD));
    return target;
}

static void dst_end(dstFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* Whether a caster of `player` takes the order of `code` on a target guarded by `guard`. */
static bool dst_takes(uint32_t player, uint32_t code, dstGuard_t guard) {
    dstFix_t fix;
    edict_t *target = dst_begin(&fix, guard), *caster = dst_unit(player, DST_X - DST_GAP, &dst_casters);
    bool const took = S_CastUnitTargetSpell(caster, code, target);
    dst_end(&fix);
    return took;
}

/* Abolish Magic from an ally or an enemy is refused on Divine Shield and taken on a scripted invulnerable unit. */
TEST(wc3_divine_shield_targeting, abolish_magic_is_refused_on_divine_shield) {
    FOR_LOOP(player, 2) {
        T_ASSERT(dst_takes(player, DST_ABOLISH, DST_BARE));
        T_ASSERT(!dst_takes(player, DST_ABOLISH, DST_DIVINE_SHIELD));
        T_ASSERT(dst_takes(player, DST_ABOLISH, DST_SCRIPTED));
    }
}

/* An enemy's Death Coil is refused on Divine Shield. */
TEST(wc3_divine_shield_targeting, an_enemy_death_coil_is_refused_on_divine_shield) {
    T_ASSERT(dst_takes(1, DST_COIL, DST_BARE));
    T_ASSERT(!dst_takes(1, DST_COIL, DST_DIVINE_SHIELD));
}

/* An ally's Holy Light and Heal still reach the shielded unit. */
TEST(wc3_divine_shield_targeting, an_allys_heals_reach_divine_shield) {
    T_ASSERT(dst_takes(0, DST_HOLY, DST_DIVINE_SHIELD));
    T_ASSERT(dst_takes(0, DST_HEAL, DST_DIVINE_SHIELD));
}

#endif
