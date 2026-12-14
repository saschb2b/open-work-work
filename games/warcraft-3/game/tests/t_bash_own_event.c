#ifdef BZ_TESTS
/* Bash's bonus lands as a damage event of its own, just before the attack's, as spell damage (#1711,
 * tools/parity/probes/bash-types.j). In 1.29.2 a Mountain King's bash read 25.000 on a Footman at armor 0 and at
 * armor 10 and on a Medium Rifleman, 17.500 on a Paladin (Spells against Hero is 0.7), and a spell-immune Dryad saw
 * no bonus event at all; each time the attack's own event followed at the same time. Ours added the bonus to the
 * attack: one bigger event that took the attack's armor and attack type. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define BSH_BONUS 30.0f  // damage; the fixture's AHbh DataC1, not retail's 25, so a hardcoded bonus cannot pass
#define BSH_HIT 40.0f    // damage; the attack's roll S_ResolveAttackHit lands (Hero attack: 1.0 against every type here)
#define BSH_ARMOR10 0.625f // damage factor of armor 10 with constants unloaded, 1 / (1 + 0.06 x 10); the attack takes it
#define BSH_LIFE 1000.0f // hit points; every target's, far above one swing

/* Player 1's damage events in order: how many and the first two amounts. */
static cstring_t const bsh_jass =
    "globals\n"
    "  integer bsh_n = 0\n"
    "  real array bsh_dmg\n"
    "endglobals\n"
    "function bsh_on_damaged takes nothing returns nothing\n"
    "  set bsh_dmg[bsh_n] = GetEventDamage()\n"
    "  set bsh_n = bsh_n + 1\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DAMAGED, null)\n"
    "  call TriggerAddAction(t, function bsh_on_damaged)\n"
    "endfunction\n"
    "function bsh_reset takes nothing returns nothing\n"
    "  set bsh_n = 0\n"
    "endfunction\n"
    /* the bonus first, then the attack */
    "function bsh_check_full takes nothing returns nothing\n"
    "  call BJassAssert(bsh_n == 2, \"two damage events\")\n"
    "  call BJassAssert(RAbsBJ(bsh_dmg[0] - 30.0) < 0.001, \"the bonus first, whole\")\n"
    "  call BJassAssert(RAbsBJ(bsh_dmg[1] - 40.0) < 0.001, \"the attack second\")\n"
    "endfunction\n"
    "function bsh_check_armored takes nothing returns nothing\n"
    "  call BJassAssert(bsh_n == 2, \"two damage events at armor 10\")\n"
    "  call BJassAssert(RAbsBJ(bsh_dmg[0] - 30.0) < 0.001, \"the bonus first, whole at armor 10\")\n"
    "  call BJassAssert(RAbsBJ(bsh_dmg[1] - 25.0) < 0.001, \"the attack second, armor's 0.625 of 40\")\n"
    "endfunction\n"
    "function bsh_check_hero takes nothing returns nothing\n"
    "  call BJassAssert(bsh_n == 2, \"two damage events on a hero\")\n"
    "  call BJassAssert(RAbsBJ(bsh_dmg[0] - 21.0) < 0.001, \"Spells against Hero: 0.7 of the bonus\")\n"
    "endfunction\n"
    "function bsh_check_immune takes nothing returns nothing\n"
    "  call BJassAssert(bsh_n == 1, \"no bonus event on a spell-immune unit\")\n"
    "  call BJassAssert(RAbsBJ(bsh_dmg[0] - 40.0) < 0.001, \"only the attack\")\n"
    "endfunction\n";

/* A certain Bash: DataA1 is the chance, DataB1 the stun's (none here), DataC1 the bonus damage. */
static char const bsh_slk[] =
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y2;X1;K\"AHbh\"\nC;Y2;X2;K\"AHbh\"\nC;Y2;X3;K1\nC;Y2;X4;K100\nC;Y2;X5;K0\nC;Y2;X6;K30\nE\n";

/* One swing of the basher on a fresh target of defense type def and armor arm; the life it lost. */
static float bsh_swing(edict_t *atk, uint32_t def, float arm, UnitAbilities_t const *abil) {
    edict_t *t = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 320.0f, 256.0f);
    t->s.player = 1;
    t->unit_state->defense_type = def, t->unit_state->armor_value = arm;
    t->health.value = t->health.max_value = BSH_LIFE;
    if (abil) t->data.UnitAbilities = abil;
    jass_callbyname(level.vm, "bsh_reset", false);
    S_ResolveAttackHit(atk, t, BSH_HIT);
    G_RunEventsNow();
    return BSH_LIFE - t->health.value;
}

/* Runs one bsh_check_* function: true when its assertions held; a failure's message goes to stderr. */
static bool bsh_check(cstring_t fn) {
    bool const ok = (jass_callbyname(level.vm, fn, false), !jass_rterror_pending(level.vm));
    if (!ok) fprintf(stderr, "%s: %s\n", fn, jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
    return ok;
}

TEST(wc3_bash_own_event, the_bonus_is_its_own_spell_damage_event_before_the_attack) {
    static UnitAbilities_t const immune = { .abilList = "ACmi" };
    bool const loaded = game.constants.combatConstantsLoaded;
    slkTestData_t *rows, *old;
    edict_t *atk;
    reset_entities(); setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    game.constants.combatConstantsLoaded = false;
    rows = parse_slk_string(bsh_slk), old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass_reforged(bsh_jass)); /* EVENT_PLAYER_UNIT_DAMAGED is in its common.j */
    atk = alloc_test_unit(MAKEFOURCC('H','m','k','g'), 256.0f, 256.0f);
    atk->s.player = 0;
    atk->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','b','h'), .level = 1);
    /* Large at armor 10 and Medium: the bonus takes neither armor nor the attack's type. */
    T_FEQ(bsh_swing(atk, 2, 10.0f, NULL), BSH_HIT * BSH_ARMOR10 + BSH_BONUS, 0.001f);
    T_ASSERT(bsh_check("bsh_check_armored"));
    T_FEQ(bsh_swing(atk, 1, 0.0f, NULL), BSH_HIT + BSH_BONUS, 0.001f);
    T_ASSERT(bsh_check("bsh_check_full"));
    T_FEQ(bsh_swing(atk, 5, 0.0f, NULL), BSH_HIT + BSH_BONUS * 0.7f, 0.001f);
    T_ASSERT(bsh_check("bsh_check_hero"));
    T_FEQ(bsh_swing(atk, 7, 0.0f, &immune), BSH_HIT, 0.001f);
    T_ASSERT(bsh_check("bsh_check_immune"));
    game.constants.combatConstantsLoaded = loaded;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
