#ifdef BZ_TESTS
/*
 * t_blz_ability_levels.c - the level the Blz ability natives count from (#1462). 1.29.2 takes a 1-based level in
 * every one of them (tools/parity/probes/blz-ability-levels.j): BlzGetAbilityCooldown('ANlm', 3) is level 3's 32,
 * not the fourth column's 35. Cooldown and mana cost read 0 outside the ability's levels (0, -1, 4 for a three-level
 * ability), a tooltip reads its last entry there, and the tooltips fill in their <code,field> tags but keep a
 * Researchtip's %d. A setter at level 0 writes nothing. The engine read every level as 0-based (level + 1).
 */
#include "t_utils.h"

#define BAL_BOLT MAKEFOURCC('A', 'H', 't', 'b')

/* Three-level rows whose levels differ: ANlm cools 32, 32, 32 with a stock fourth column of 35, AEsh costs 75, 75, 75
 * and 65, AHtb cools 9, 8, 7 (stock: 9 at each level). */
static char const bal_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cool1\"\nC;X5;K\"Cool2\"\nC;X6;K\"Cool3\"\n"
    "C;X7;K\"Cool4\"\nC;X8;K\"Cost1\"\nC;X9;K\"Cost2\"\nC;X10;K\"Cost3\"\nC;X11;K\"Cost4\"\n"
    "C;X1;Y2;K\"ANlm\"\nC;X2;K\"ANlm\"\nC;X3;K3\nC;X4;K32\nC;X5;K32\nC;X6;K32\nC;X7;K35\n"
    "C;X8;K150\nC;X9;K150\nC;X10;K150\nC;X11;K150\n"
    "C;X1;Y3;K\"AEsh\"\nC;X2;K\"AEsh\"\nC;X3;K3\nC;X4;K8\nC;X5;K8\nC;X6;K8\nC;X7;K8\n"
    "C;X8;K75\nC;X9;K75\nC;X10;K75\nC;X11;K65\n"
    "C;X1;Y4;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K3\nC;X4;K9\nC;X5;K8\nC;X6;K7\nC;X7;K7\n"
    "C;X8;K75\nC;X9;K75\nC;X10;K75\nC;X11;K75\n"
    "E\n";

/* Storm Bolt's and Immolation's texts in 1.29.2's shape: a quoted entry per level, a tag per level, one %d. */
static char const bal_config[] =
    "[AHtb]\n"
    "Tip=\"Storm Bolt - [Level 1]\",\"Storm Bolt - [Level 2]\",\"Storm Bolt - [Level 3]\"\n"
    "Ubertip=\"Stuns, <AHtb,Cool1> s cooldown.\",\"Stuns, <AHtb,Cool2> s cooldown.\",\"Stuns, <AHtb,Cool3> s cooldown.\"\n"
    "Researchtip=\"Learn Storm Bolt - [Level %d]\"\n"
    "[AEim]\n"
    "Untip=\"Deactivate Immolation\"\n";

/* The Footman the script created. */
static edict_t *bal_footman(void) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('h','f','o','o')) return g_edicts + i;
    return NULL;
}

TEST(wc3_blz_ability_levels, levels_count_from_one) {
    slkTestData_t *rows = parse_slk_string(bal_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *unit;
    reset_entities(); setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(bal_config));
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "    call UnitAddAbility(u, 'ANlm')\n"
        "    call UnitAddAbility(u, 'AEsh')\n"
        "    call UnitAddAbility(u, 'AHtb')\n"
        "    call BJassAssert(BlzGetAbilityCooldown('ANlm', 3) == 32.0, \"cooldown level 3\")\n"
        "    call BJassAssert(BlzGetAbilityCooldown('ANlm', 0) == 0.0, \"cooldown level 0\")\n"
        "    call BJassAssert(BlzGetAbilityCooldown('ANlm', 4) == 0.0, \"cooldown past the levels\")\n"
        "    call BJassAssert(BlzGetAbilityManaCost('AEsh', 3) == 75, \"cost level 3\")\n"
        "    call BJassAssert(BlzGetAbilityManaCost('AEsh', -1) == 0, \"cost level -1\")\n"
        "    call BJassAssert(BlzGetAbilityManaCost('AEsh', 4) == 0, \"cost past the levels\")\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(u, 'ANlm', 3) == 32.0, \"unit cooldown level 3\")\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(u, 'ANlm', 4) == 0.0, \"unit cooldown past the levels\")\n"
        "    call BJassAssert(BlzGetUnitAbilityManaCost(u, 'AEsh', 3) == 75, \"unit cost level 3\")\n"
        "    call BJassAssert(BlzGetUnitAbilityManaCost(u, 'AEsh', 0) == 0, \"unit cost level 0\")\n"
        "    call BlzSetUnitAbilityCooldown(u, 'AHtb', 0, 20.0)\n"
        "    call BlzSetUnitAbilityCooldown(u, 'AHtb', 1, 30.0)\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(u, 'AHtb', 1) == 30.0, \"set level 1\")\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(u, 'AHtb', 2) == 8.0, \"level 2 keeps its data\")\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(u, 'AHtb', 0) == 0.0, \"level 0 is no level\")\n"
        "    call BJassAssert(BlzGetAbilityTooltip('AHtb', 1) == \"Storm Bolt - [Level 1]\", \"tip level 1\")\n"
        "    call BJassAssert(BlzGetAbilityTooltip('AHtb', 0) == \"Storm Bolt - [Level 3]\", \"tip level 0: the last\")\n"
        "    call BJassAssert(BlzGetAbilityTooltip('AHtb', 4) == \"Storm Bolt - [Level 3]\", \"tip past the levels\")\n"
        "    call BJassAssert(BlzGetAbilityExtendedTooltip('AHtb', 2) == \"Stuns, 8 s cooldown.\", \"ubertip tags\")\n"
        "    call BJassAssert(BlzGetAbilityResearchTooltip('AHtb', 1) == \"Learn Storm Bolt - [Level %d]\", \"research %d\")\n"
        "    call BJassAssert(BlzGetAbilityActivatedTooltip('AEim', 1) == \"Deactivate Immolation\", \"untip\")\n"
        "endfunction\n"));
    unit = bal_footman();
    T_NOT_NULL(unit);
    if (unit) {
        S_SpellStartCooldown(unit, BAL_BOLT, 1); /* a rank 1 cast commits the cooldown the script set at level 1 */
        T_FEQ(S_SpellCooldownRemaining(unit, BAL_BOLT), 30.0f, 0.01f);
    }
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
