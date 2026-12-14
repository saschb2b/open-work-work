#ifdef BZ_TESTS
/* UnitDamageTarget goes through Anti-magic Shell, Defend and Hardened Skin, as in 1.29.2 (#1723,
 * tools/parity/probes/unit-damage-abilities.j). A Footman under a Banshee's shell (Bam2, 300) lost 0, 0, 0 and then 200
 * to four 100-point magic spells (Magic against Large is 2.0: the shell takes the amount before the attack type); with
 * Defend it lost 44.6 to a 100-point pierce attack against 89.3 plain; a Mountain Giant with Hardened Skin lost 6.5 to a
 * 20-point normal attack and 2.4 to a 10-point one, (20 - 12) and the floor 3 before its 4 armor. Ours applied none. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
extern player_t *currentplayer;

/* Source a (player 0) hits d (Defend), g (Hardened Skin) and s (Anti-magic Shell), all player 1's. */
static cstring_t const sdr_jass =
    "globals\n"
    "  unit a = null\n"
    "  unit d = null\n"
    "  unit g = null\n"
    "  unit s = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set d = CreateUnit(Player(1), 'hfoo', 256.0, 0.0, 0.0)\n"
    "  set g = CreateUnit(Player(1), 'hfoo', 384.0, 0.0, 0.0)\n"
    "  set s = CreateUnit(Player(1), 'hfoo', 512.0, 0.0, 0.0)\n"
    "endfunction\n"
    /* ATTACK_TYPE_PIERCE (2) and ATTACK_TYPE_NORMAL (0) attacks with DAMAGE_TYPE_NORMAL (4) */
    "function sdr_defend takes nothing returns nothing\n"
    "  call UnitDamageTarget(a, d, 100.0, true, false, ConvertAttackType(2), ConvertDamageType(4), null)\n"
    "endfunction\n"
    "function sdr_skin20 takes nothing returns nothing\n"
    "  call UnitDamageTarget(a, g, 20.0, true, false, ConvertAttackType(0), ConvertDamageType(4), null)\n"
    "endfunction\n"
    "function sdr_skin10 takes nothing returns nothing\n"
    "  call UnitDamageTarget(a, g, 10.0, true, false, ConvertAttackType(0), ConvertDamageType(4), null)\n"
    "endfunction\n"
    /* ATTACK_TYPE_MAGIC (4) with DAMAGE_TYPE_MAGIC (14), not an attack, as a spell's damage */
    "function sdr_spell takes nothing returns nothing\n"
    "  call UnitDamageTarget(a, s, 100.0, false, false, ConvertAttackType(4), ConvertDamageType(14), null)\n"
    "endfunction\n";

/* Stock-shaped rows: Defend takes 50% of Piercing, Hardened Skin always takes 12 with a floor of 3. */
static char const sdr_slk[] = "ID;PWXL;N;EBB;Y3;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
    "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"DataF1\"\n"
    "C;Y1;X9;K\"DataG1\"\nC;Y1;X10;K\"DataH1\"\n"
    "C;Y2;X1;K\"Adef\"\nC;Y2;X2;K\"Adef\"\nC;Y2;X3;K\"0.5\"\nC;Y2;X4;K\"1\"\nC;Y2;X5;K\"0.3\"\nC;Y2;X7;K\"1\"\n"
    "C;Y2;X8;K\"0\"\nC;Y2;X9;K\"0\"\nC;Y2;X10;K\"1\"\n"
    "C;Y3;X1;K\"Assk\"\nC;Y3;X2;K\"Assk\"\nC;Y3;X3;K\"100\"\nC;Y3;X4;K\"3\"\nC;Y3;X5;K\"12\"\nE\n";

static edict_t *sdr_unit_at(float x) {
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.origin.x == x)
        return &g_edicts[i];
    return NULL;
}

/* The life one sdr_* function takes from its target. */
static float sdr_hit(edict_t *target, cstring_t fn) {
    float const before = target->health.value;
    jass_callbyname(level.vm, fn, false);
    return before - target->health.value;
}

/* Large targets (Magic 2.0, every other type 1.0 against them) with no armor, so each reduction shows alone. */
TEST(wc3_script_damage_reductions, unit_damage_target_meets_shell_defend_and_hardened_skin) {
    static UnitAbilities_t const skin = { .abilList = "Assk" };
    bool const loaded = game.constants.combatConstantsLoaded;
    slkTestData_t *rows, *old;
    edict_t *d, *g, *s;
    heroabilitystatus_t *shell;
    reset_entities(); setup_test_world();
    currentplayer = NULL;
    game.constants.combatConstantsLoaded = false;
    rows = parse_slk_string(sdr_slk), old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(sdr_jass));
    d = sdr_unit_at(256), g = sdr_unit_at(384), s = sdr_unit_at(512);
    T_ASSERT(d && g && s);
    if (d && g && s) {
        for (edict_t *u[] = { d, g, s }, **p = u; p < u + 3; p++) {
            (*p)->unit_state->defense_type = 2, (*p)->unit_state->armor_value = 0.0f;
            (*p)->health.value = (*p)->health.max_value = 1000.0f;
        }
        unit_addstatus(d, "Adef", 1);
        g->data.UnitAbilities = &skin;
        T_ASSERT(unit_addtimedstatus(s, "Bam2", 1, 60.0f));
        shell = unit_findstatus(s, MAKEFOURCC('B','a','m','2'));
        T_ASSERT(shell);
        if (shell) shell->pool = 300.0f;
        T_FEQ(sdr_hit(d, "sdr_defend"), 50.0f, 0.001f);
        T_FEQ(sdr_hit(g, "sdr_skin20"), 8.0f, 0.001f);
        T_FEQ(sdr_hit(g, "sdr_skin10"), 3.0f, 0.001f);
        T_FEQ(sdr_hit(s, "sdr_spell"), 0.0f, 0.001f);
        T_FEQ(sdr_hit(s, "sdr_spell"), 0.0f, 0.001f);
        T_FEQ(sdr_hit(s, "sdr_spell"), 0.0f, 0.001f);
        T_FEQ(sdr_hit(s, "sdr_spell"), 200.0f, 0.001f);
        T_ASSERT(!G_UnitStatusLevel(s, MAKEFOURCC('B','a','m','2')));
    }
    game.constants.combatConstantsLoaded = loaded;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
