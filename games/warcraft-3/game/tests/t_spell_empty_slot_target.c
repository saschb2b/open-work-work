#ifdef BZ_TESTS
/*
 * t_spell_empty_slot_target.c - a script's spell order at a unit of an empty slot (#2220).
 *
 * 1.29.2 takes IssueTargetOrder(banshee, "possession", footman) and IssueTargetOrder(mountainking, "thunderbolt",
 * footman) when the Footman belongs to player 2, a slot nobody plays, and IsUnitEnemy(footman, Player(0)) is true
 * (tools/parity/probes/possession-order.j). S_SpellIsEnemy called an empty slot's units nobody's enemy, so both
 * orders were refused.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SES_GAP 150.0f // world units; the probe's Footman, east of the caster and inside Rng1

/* Possession and Storm Bolt with non-stock Cost1 and Rng1. */
static char const ses_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"DataA1\"\n"
    "C;X1;Y2;K\"Apos\"\nC;X2;K\"Apos\"\nC;X3;K1\nC;X4;K40\nC;X5;K400\nC;X6;K\"ground,nonhero,enemy,organic,neutral\"\n"
    "C;X7;K5\n"
    "C;X1;Y3;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K60\nC;X5;K400\nC;X6;K\"air,ground,enemy,neutral,organic\"\n"
    "C;X7;K100\n"
    "E\n";

static char const ses_profile[] = "[Apos]\nOrder=possession\n[AHtb]\nOrder=thunderbolt\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *foe; UnitBalance_t foe_bal; } sesWorld_t;

/* Player 0's caster with `code` and player 2's Footman SES_GAP east of it; player 2 is an empty slot. */
static void ses_begin(sesWorld_t *w, uint32_t code) {
    *w = (sesWorld_t){ parse_slk_string(ses_abilities) };
    w->old = G_SetSLKRows("AbilityData", w->rows);
    T_ASSERT(G_TestPushAbilityConfig(ses_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[2].playerType = kPlayerTypeNone;
    w->foe_bal = MAKE(UnitBalance_t, .maxHealth = 420, .level = 2);
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('u','b','a','n'), SES_GAP * i, 0);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i ? 2 : 0;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->health.value = unit->health.max_value = 420;
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w->foe : &w->caster) = unit;
    }
    static UnitData_t const data = { .castPoint = 0.5f }; /* a cast point: a cast over at once ends its order inside the call (#3065) */
    w->foe->data.UnitBalance = &w->foe_bal;
    w->caster->data.UnitData = &data;
    w->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    w->caster->mana.value = w->caster->mana.max_value = 400;
}

static void ses_end(sesWorld_t *w) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* The order at the empty slot's Footman is taken, and the Footman is the spell's enemy. */
static void ses_order(uint32_t code, cstring_t order) {
    sesWorld_t w;
    ses_begin(&w, code);
    T_ASSERT(S_SpellIsEnemy(w.caster, w.foe));
    T_ASSERT(unit_issuetargetorder(w.caster, order, w.foe));
    T_EQ(G_GetCurrentOrderId(w.caster), G_OrderId(order));
    ses_end(&w);
}

TEST(wc3_spell_empty_slot_target, possession_at_an_empty_slots_unit_is_taken) {
    ses_order(MAKEFOURCC('A','p','o','s'), "possession");
}

TEST(wc3_spell_empty_slot_target, storm_bolt_at_an_empty_slots_unit_is_taken) {
    ses_order(MAKEFOURCC('A','H','t','b'), "thunderbolt");
}

#endif
