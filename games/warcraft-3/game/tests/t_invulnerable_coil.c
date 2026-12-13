#ifdef BZ_TESTS

/* An enemy's Death Coil and Holy Light are refused on an invulnerable unit; an ally's Death Coil still heals an
 * invulnerable undead (issue #725). Measured in 1.29.2 with probe maps ds.j, ds2.j and aq.j
 * (docs/games/warcraft-3/spell-immunity.md): an enemy Death Knight's deathcoil was refused on a Footman made
 * invulnerable by SetUnitInvulnerable and on a Paladin who drank a Potion of Invulnerability; a Death Knight's
 * deathcoil on his own Ghoul made invulnerable the same way returned true and healed it from 50% to 100%; a Paladin's
 * holybolt on an invulnerable enemy Ghoul returned false, on a plain one true and killed it. Both spells' targs carry
 * "invu", which admits an invulnerable unit to the friendly branch only. The engine took both enemy casts. */

#include "test.h"
#include "../skills/s_skills.h"

#define IVC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define IVC_COIL IVC('A', 'U', 'd', 'c')
#define IVC_HOLY IVC('A', 'H', 'h', 'b')
#define IVC_X 256.0f // world x; the target's place, inside the test world
#define IVC_Y 192.0f // world y; target and caster share it
#define IVC_GAP 150.0f // world units; the caster west of the target, inside both spells' range

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Death Coil and Holy Light as 1.29.2's AbilityData has them where the casts read them. */
static char const ivc_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Cost1\"\n"
    "C;X7;K\"DataA1\"\n"
    "C;X1;Y2;K\"AUdc\"\nC;X2;K\"AUdc\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X5;K800\nC;X6;K75\nC;X7;K100\n"
    "C;X1;Y3;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X5;K800\nC;X6;K65\nC;X7;K200\n"
    "E\n";

static UnitAbilities_t const ivc_casters = { .abilList = "AUdc,AHhb" };

typedef struct { slkTestData_t *rows, *old; } ivcFix_t;

static edict_t *ivc_unit(uint32_t player, float x, bool undead) {
    edict_t *unit = alloc_test_unit(IVC('h', 'f', 'o', 'o'), x, IVC_Y);
    unit->spawn_time = G_Time(); unit->s.player = player; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->collision = 16.0f; unit_stand(unit);
    unit->health.max_value = 600.0f; unit->health.value = 300.0f;
    unit->mana.value = unit->mana.max_value = 500.0f;
    unit->data.UnitAbilities = &ivc_casters;
    if (undead) unit->script_unit_types |= 1u << 14; /* UNIT_TYPE_UNDEAD, as UnitAddType sets it */
    return unit;
}

/* Whether a caster of `player` takes `code` on a hurt unit of player 0, `undead` or not, `invulnerable` or not. */
static bool ivc_takes(uint32_t player, uint32_t code, bool undead, bool invulnerable) {
    ivcFix_t fix;
    edict_t *target, *caster;
    bool took;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances)); /* players 0 and 1 are enemies */
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    fix.rows = parse_slk_string(ivc_abilities);
    fix.old = G_SetSLKRows("AbilityData", fix.rows);
    target = ivc_unit(0, IVC_X, undead);
    caster = ivc_unit(player, IVC_X - IVC_GAP, false);
    G_SetUnitFlag(target, UNIT_FLAG_INVULNERABLE, invulnerable);
    T_ASSERT(S_UnitInvulnerable(target) == invulnerable);
    took = S_CastUnitTargetSpell(caster, code, target);
    G_SetSLKRows("AbilityData", fix.old);
    free_slk_rows(fix.rows);
    reset_entities(); setup_test_world();
    return took;
}

/* An enemy's Death Coil: taken on a plain living unit, refused on a scripted invulnerable one. */
TEST(wc3_invulnerable_coil, an_enemy_death_coil_is_refused_on_an_invulnerable_unit) {
    T_ASSERT(ivc_takes(1, IVC_COIL, false, false));
    T_ASSERT(!ivc_takes(1, IVC_COIL, false, true));
}

/* An ally's Death Coil heals an invulnerable undead, as on a plain one. */
TEST(wc3_invulnerable_coil, an_allys_death_coil_heals_an_invulnerable_undead) {
    T_ASSERT(ivc_takes(0, IVC_COIL, true, false));
    T_ASSERT(ivc_takes(0, IVC_COIL, true, true));
}

/* An enemy's Holy Light: taken on a plain undead, refused on an invulnerable one. */
TEST(wc3_invulnerable_coil, an_enemy_holy_light_is_refused_on_an_invulnerable_undead) {
    T_ASSERT(ivc_takes(1, IVC_HOLY, true, false));
    T_ASSERT(!ivc_takes(1, IVC_HOLY, true, true));
}

#endif
