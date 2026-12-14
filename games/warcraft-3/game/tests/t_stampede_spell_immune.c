#ifdef BZ_TESTS
/*
 * t_stampede_spell_immune.c - Stampede's beasts trample spell-immune units.
 *
 * 1.29.2 measured (tools/parity/probes/hero-effects-neutral2.j, round Stampede; Beastmaster, level 1, 60 damage a
 * beast): a magic-immune Footman took 15 hits, 900 damage, in area 0 and was hit in all four areas, as a plain Footman
 * was. The engine spared it: Stampede was missing from the abilities that reach spell-immune units, and its blast
 * dealt ordinary spell damage, which immunity refuses (#1826).
 */
#include "t_utils.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

#define SSI_LIFE 500.0f // hit points; every unit's life before the blast
#define SSI_DAMAGE 80u // damage; the fixture beast's DataC, not stock 60, so the hit is read from the beast

static char const ssi_abilities[] =
    "ID;PWXL;N;EBB;Y2;X3\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs\"\n"
    "C;Y2;X1;K\"Arsp\"\nC;X2;K\"ANst\"\n"
    "C;X3;K\"ground,structure,enemy,neutral\"\nE\n";
static UnitBalance_t const ssi_balance = { .healthRegenType = "none" }; /* only the blast changes life */

static edict_t *ssi_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = SSI_LIFE;
    ent->data.UnitBalance = (UnitBalance_t *)&ssi_balance;
    return ent;
}

/* One beast's blast through its production think: the spell-immune enemy takes the beast's damage like a plain one;
 * an invulnerable enemy and an ally take none. */
TEST(wc3_stampede_spell_immune, beast_blast_hits_a_spell_immune_enemy) {
    slkTestData_t *rows = parse_slk_string(ssi_abilities), *old = G_SetSLKRows("AbilityData", rows);
    status_application_t const immunity = {
        .buff = "Biyy", .level = 1, .duration = 10.0f, .state_mask = WC3_STATUS_STATE_MAGIC_IMMUNE
    };
    uint32_t const code = MAKEFOURCC('A','r','s','p');
    edict_t *caster, *plain, *immune, *invuln, *ally, *beast;
    reset_entities(); setup_test_world(); memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = ssi_unit(0, 500), plain = ssi_unit(1, 100), immune = ssi_unit(1, 110);
    invuln = ssi_unit(1, 90), ally = ssi_unit(0, 95);
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    G_SetUnitFlag(invuln, UNIT_FLAG_INVULNERABLE, true);
    T_NOT_NULL(unit_applystatus(immune, &immunity));
    T_ASSERT(S_UnitSpellImmune(immune));
    T_ASSERT(S_SpellAllowsAreaTarget(code, caster, immune));
    beast = S_SpellIdentityThinker(caster, code, NULL);
    T_NOT_NULL(beast);
    if (beast) {
        beast->resources = 1, beast->damage = SSI_DAMAGE, beast->wait = 275, beast->freetime = G_Time();
        beast->s.origin2 = MAKE(vec2_t, 100, 0);
        stampede_blast_think(beast);
        T_ASSERT(!beast->inuse);
    }
    T_FEQ(plain->health.value, SSI_LIFE - SSI_DAMAGE, 0.001f);
    T_FEQ(immune->health.value, SSI_LIFE - SSI_DAMAGE, 0.001f);
    T_FEQ(invuln->health.value, SSI_LIFE, 0.001f);
    T_FEQ(ally->health.value, SSI_LIFE, 0.001f);
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
