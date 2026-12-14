#ifdef BZ_TESTS
/*
 * t_locust_swarm_passes.c - A locust bites once a pass and goes home after the bite that starts with enough credit.
 *
 * 1.29.2 measured (tools/parity/probes/locust-swarm.j; Crypt Lord, Locust Swarm level 1: 20 locusts, Area 800, DataD
 * 0.75, DataE 20; uloc speed 400, cooldown 1): each locust flies to a point within Area of the Crypt Lord (uniform in
 * radius, 13 to 754 from it), takes an attackonce order on the nearest enemy, bites once and flies off to the next
 * point: 7 to 12 bites a locust in 30 s, 201 in all, about 2.7 s apart. It flew home after its third bite (heal 30.5 =
 * 0.75 x 14 + 13 + 13 + regeneration): it decides when it fires, before that bite lands, with 0, 14 and 27 of credit.
 * The engine kept a locust on its target, biting every cooldown, 547 bites, and sent it home after the bite that
 * crossed DataE (#1810).
 */
#include "t_utils.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

#define LSP_BITE 13.0f // damage; the fixture locust's attack, under DataE 20 twice but not three times
#define LSP_SECONDS 20u // seconds watched
#define LSP_AREA 600.0f // world units; fixture Area1, not stock 800, so the roaming bound is read from the data

static char const lsp_abilities[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs\"\nC;X5;K\"Dur1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"DataE1\"\nC;X11;K\"UnitID1\"\nC;X12;K\"Area1\"\n"
    "C;Y2;X1;K\"AUls\"\nC;X2;K\"AUls\"\nC;X3;K1\nC;X4;K\"\"\nC;X5;K30\nC;X6;K1\nC;X7;K0.2\nC;X8;K7\nC;X9;K0.75\n"
    "C;X10;K20\nC;X11;K\"hfoo\"\nC;X12;K600\nE\n";
static UnitWeapons_t const lsp_weapon = { .attacksEnabled = 1 };
static UnitBalance_t const lsp_still = { .healthRegenType = "none" };

static edict_t *lsp_locust(void) {
    FILTER_EDICTS(ent, ent->inuse && G_GetLocustMember(ent)) {
        if (ent->data.UnitWeapons != &lsp_weapon) {
            ent->data.UnitWeapons = (UnitWeapons_t *)&lsp_weapon, ent->data.UnitBalance = (UnitBalance_t *)&lsp_still;
            ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
                                            .damageBase = LSP_BITE, .sidesPerDie = 1, .range = 10, .cooldown = 1);
            ent->unitinfo.MoveSpeed = 400.0f;
        }
        return ent;
    }
    return NULL;
}

/* Through the cast and the scheduler, one locust against one Footman: it bites once a pass, roams within Area, and
 * its first heal comes after its third bite, worth DataD times all three. */
TEST(wc3_locust_swarm_passes, one_bite_a_pass_and_home_after_the_third) {
    slkTestData_t *rows = parse_slk_string(lsp_abilities), *old = G_SetSLKRows("AbilityData", rows);
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','U','l','s'));
    edict_t *caster, *foe, *locust;
    uint32_t bites = 0, heals = 0, bites_at_heal = 0, attacking_bites = 0;
    float life, lord, first_heal = 0.0f, bitten = 0.0f, widest = 0.0f;
    reset_entities(); setup_test_world(); level.time = 1000; memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = alloc_test_unit(MAKEFOURCC('U','c','r','l'), 0, 0);
    caster->s.player = 0, caster->svflags |= SVF_MONSTER, caster->targtype = TARG_GROUND;
    caster->health.value = 300.0f, caster->health.max_value = 500.0f;
    caster->data.UnitBalance = (UnitBalance_t *)&lsp_still;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = item.code, .level = 1);
    foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 200, 0);
    foe->s.player = 1, foe->svflags |= SVF_MONSTER, foe->targtype = TARG_GROUND;
    foe->health.value = foe->health.max_value = 5000.0f, foe->unit_state->armor_value = 0.0f;
    foe->data.UnitBalance = (UnitBalance_t *)&lsp_still;
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &(abilityCall_t){ .item = &item }));
    life = foe->health.value, lord = caster->health.value;
    FOR_LOOP(f, LSP_SECONDS * 1000u / FRAMETIME) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (!(locust = lsp_locust())) continue;
        widest = MAX(widest, Vector2_distance(&locust->s.origin2, &caster->s.origin2));
        if (foe->health.value < life - 0.5f) {
            bites++, bitten += life - foe->health.value;
            if (G_GetLocustMember(locust)->state == 2u) attacking_bites++; /* still on its target after the bite */
        }
        if (caster->health.value > lord + 0.5f && !heals++) first_heal = caster->health.value - lord, bites_at_heal = bites;
        life = foe->health.value, lord = caster->health.value;
    }
    /* a pass at a time: about 12 at this Area and distance; the probe compares the rate with 1.29.2's */
    T_ASSERT(bites >= 4u && bites <= 15u);
    T_EQ(attacking_bites, 0u);
    T_EQ(bites_at_heal, 3u);
    T_FEQ(first_heal, 0.75f * 3.0f * LSP_BITE, 0.05f);
    T_ASSERT(widest <= LSP_AREA + 1.0f);
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
