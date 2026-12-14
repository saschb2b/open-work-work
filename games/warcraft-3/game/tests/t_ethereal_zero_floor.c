#ifdef BZ_TESTS
/* UnitDamageTarget with a weapon attack type and a magical damage type does nothing to a Banished enemy, as in 1.29.2
 * (#1761, tools/parity/probes/combat-ethereal.j): MELEE, PIERCE, SIEGE, CHAOS and HERO with DAMAGE_TYPE_MAGIC or FIRE
 * took 0.000. They pass the ethereal gate (the damage type is magical) and the attack type's EtherealDamageBonus is 0;
 * ours then applied the "never below min(amount, 1)" floor and took 1. A Banished own unit takes no bonus and lost the
 * whole 100, and Spells (ATTACK_TYPE_NORMAL) took 1.66 times it, on both engines. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
extern player_t *currentplayer;

/* Source a (player 0) hits Banished enemy e and Banished own o; each ezf_* function is one 100-point UnitDamageTarget
 * with common.j's attack and damage type integers. */
#define EZF_HIT(name, who, at, dt) "function " name " takes nothing returns nothing\n" \
    "  call UnitDamageTarget(a, " who ", 100.0, true, false, ConvertAttackType(" at "), ConvertDamageType(" dt "), null)\n" \
    "endfunction\n"
static cstring_t const ezf_jass =
    "globals\n"
    "  unit a = null\n"
    "  unit e = null\n"
    "  unit o = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set e = CreateUnit(Player(1), 'hfoo', 256.0, 0.0, 0.0)\n"
    "  set o = CreateUnit(Player(0), 'hfoo', 384.0, 0.0, 0.0)\n"
    "endfunction\n"
    EZF_HIT("ezf_melee_magic", "e", "1", "14")
    EZF_HIT("ezf_hero_fire", "e", "6", "8")
    EZF_HIT("ezf_chaos_magic", "e", "5", "14")
    EZF_HIT("ezf_own_melee_magic", "o", "1", "14")
    EZF_HIT("ezf_spells_magic", "e", "0", "14");

static edict_t *ezf_unit_at(float x) {
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.origin.x == x)
        return &g_edicts[i];
    return NULL;
}

/* The life the JASS function fn takes from u, starting from full life. */
static float ezf_hit(edict_t *u, cstring_t fn) {
    float before;
    G_SetHealth(u, u->health.max_value);
    before = u->health.value;
    jass_callbyname(level.vm, fn, false);
    return before - u->health.value;
}

TEST(wc3_ethereal_zero_floor, a_weapon_attack_with_magic_damage_does_nothing_to_a_banished_enemy) {
    bool const loaded = game.constants.combatConstantsLoaded;
    edict_t *e, *o;
    reset_entities(); setup_test_world();
    currentplayer = NULL;
    game.constants.combatConstantsLoaded = false;
    T_ASSERT(run_test_jass(ezf_jass));
    e = ezf_unit_at(256), o = ezf_unit_at(384);
    T_ASSERT(e && o);
    if (e && o) {
        for (edict_t *u[] = { e, o }, **p = u; p < u + 2; p++) {
            (*p)->unit_state->defense_type = 1, (*p)->unit_state->armor_value = 0.0f; /* Medium, no numeric armor */
            T_ASSERT(unit_addtimedstatus(*p, "BHbn", 1, 60.0f));
        }
        T_FEQ(ezf_hit(e, "ezf_melee_magic"), 0.0f, 0.001f); /* MELEE x MAGIC */
        T_FEQ(ezf_hit(e, "ezf_hero_fire"), 0.0f, 0.001f);  /* HERO x FIRE */
        T_FEQ(ezf_hit(e, "ezf_chaos_magic"), 0.0f, 0.001f); /* CHAOS x MAGIC */
        T_FEQ(ezf_hit(o, "ezf_own_melee_magic"), 150.0f, 0.001f); /* no bonus for an ally: Normal against Medium */
        T_FEQ(ezf_hit(e, "ezf_spells_magic"), 166.0f, 0.001f); /* Spells take EtherealDamageBonus 1.66 */
    }
    game.constants.combatConstantsLoaded = loaded;
}
#endif
