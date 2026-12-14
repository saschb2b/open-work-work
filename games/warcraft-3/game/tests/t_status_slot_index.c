#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"
#include "t_utils.h"

/* Status lookups walk the occupied-slot index instead of all MAX_UNIT_STATUSES slots (#2144). These pin what the
 * full scans answered once the index is valid: a status in any slot is found, a removed one is not, and Soul Burn's
 * per-tick check still burns and stops at expiry. */

#define SSI_ANSO MAKEFOURCC('A', 'N', 's', 'o') // rawcode; Soul Burn
#define SSI_BNSO MAKEFOURCC('B', 'N', 's', 'o') // rawcode; Soul Burn's buff
#define SSI_INDEX_VALID (1u << MAX_UNIT_STATUSES) // the timed mask's validity bit (m_unit.c TIMED_STATUS_UPDATE_VALID)

/* Soul Burn with 9 s, DataA 4.5 damage per second and no DataB period (one burn a second). */
#define SSI_SLK \
    "ID;PWXL;N;EBB;Y2;X12\n" \
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n" \
    "C;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Cool1\"\n" \
    "C;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\n" \
    "C;Y1;X10;K\"BuffID1\"\nC;Y1;X11;K\"DataA1\"\nC;Y1;X12;K\"DataC1\"\n" \
    "C;Y2;X1;K\"ANso\"\nC;Y2;X2;K\"ANso\"\nC;Y2;X3;K\"1\"\n" \
    "C;Y2;X4;K\"air,ground,enemy,neutral,organic\"\nC;Y2;X5;K\"40\"\nC;Y2;X6;K\"0\"\n" \
    "C;Y2;X7;K\"700\"\nC;Y2;X8;K\"9\"\nC;Y2;X9;K\"9\"\n" \
    "C;Y2;X10;K\"BNso\"\nC;Y2;X11;K\"4.5\"\nC;Y2;X12;K\"0.35\"\nE\n"

/* A unit whose status index has been built over an empty status array, as every unit's is after its first frame. */
static edict_t *ssi_indexed_unit(float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('o', 'g', 'r', 'u'), x, 0);
    unit_updatestatuses(unit);
    T_EQ(unit->unit_state->timed_status_update_mask, SSI_INDEX_VALID);
    T_EQ(unit->unit_state->status_occupied_mask, 0u);
    return unit;
}

TEST(wc3_status_index, soul_burn_burns_through_the_index_and_stops_at_expiry) {
    slkTestData_t *rows, *old;
    edict_t *caster, *enemy;
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    rows = parse_slk_string(SSI_SLK); old = G_SetSLKRows("AbilityData", rows);
    caster = alloc_test_unit(MAKEFOURCC('N', 'f', 'i', 'r'), 0, 0);
    enemy = ssi_indexed_unit(96);
    caster->s.player = 0; enemy->s.player = 1;
    caster->svflags |= SVF_MONSTER; enemy->svflags |= SVF_MONSTER;
    caster->targtype = enemy->targtype = TARG_GROUND;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = SSI_ANSO, .level = 1);
    caster->mana.value = caster->mana.max_value = 200;
    enemy->health.value = enemy->health.max_value = 500;
    S_SoulBurnTick(enemy);
    T_FEQ(enemy->health.value, 500.0f, 0.001f);
    T_ASSERT(S_CastUnitTargetSpell(caster, SSI_ANSO, enemy));
    T_NOT_NULL(unit_findstatus(enemy, SSI_BNSO));
    T_ASSERT(enemy->unit_state->timed_status_update_mask & SSI_INDEX_VALID);
    S_SoulBurnTick(enemy); /* the first check schedules the first burn a period later */
    T_FEQ(enemy->health.value, 500.0f, 0.001f);
    level.time += 1000; S_SoulBurnTick(enemy);
    T_FEQ(enemy->health.value, 495.0f, 0.001f); /* lroundf(4.5 * 1 s) */
    level.time += 500; S_SoulBurnTick(enemy);
    T_FEQ(enemy->health.value, 495.0f, 0.001f);
    level.time += 500; S_SoulBurnTick(enemy);
    T_FEQ(enemy->health.value, 490.0f, 0.001f);
    level.time += 9000; unit_updatestatuses(enemy);
    T_NULL(unit_findstatus(enemy, SSI_BNSO));
    T_EQ(enemy->unit_state->status_occupied_mask, 0u);
    level.time += 1000; S_SoulBurnTick(enemy);
    T_FEQ(enemy->health.value, 490.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* A status in a high slot, behind removed ones, still answers lookups, modifiers and armor; removal takes it away. */
TEST(wc3_status_index, lookups_find_a_high_slot_and_forget_a_removed_one) {
    wc3_status_modifier_t const armor = { .type = WC3_STATUS_MOD_ARMOR_FLAT, .policy = WC3_STATUS_MOD_ADD, .value = 7 };
    heroabilitystatus_t *slot;
    edict_t *unit;
    float base;
    reset_entities(); setup_test_world(); level.time = 1000;
    unit = ssi_indexed_unit(0);
    base = G_UnitArmorValue(unit);
    FOR_LOOP(i, 5) {
        char buff[5] = { 'B', 'x', 'x', (char)('a' + i), 0 };
        T_NOT_NULL(unit_applystatus(unit, &(status_application_t){ .buff = buff, .level = 1, .duration = 30.0f }));
    }
    slot = unit_applystatus(unit, &(status_application_t){ .buff = "Bzzz", .level = 2, .duration = 30.0f });
    T_NOT_NULL(slot);
    T_EQ((uint32_t)(slot - unit->unit_state->statuses), 5u);
    T_ASSERT(unit_status_setmodifier(slot, 0, &armor));
    FOR_LOOP(i, 5) unit_removestatus(unit, unit->unit_state->statuses + i, STATUS_REMOVE_SCRIPT);
    T_EQ(unit->unit_state->status_occupied_mask, 1u << 5);
    T_EQ(unit_findstatus(unit, MAKEFOURCC('B', 'z', 'z', 'z')), slot);
    T_NULL(unit_findstatus(unit, MAKEFOURCC('B', 'x', 'x', 'a')));
    T_EQ(unit_findstatussource(unit, MAKEFOURCC('B', 'z', 'z', 'z'), NULL), slot);
    T_FEQ(unit_status_modifier_total(unit, WC3_STATUS_MOD_ARMOR_FLAT), 7.0f, 0.001f);
    T_FEQ(G_UnitArmorValue(unit), base + 7.0f, 0.001f);
    unit_removestatus(unit, slot, STATUS_REMOVE_SCRIPT);
    T_NULL(unit_findstatus(unit, MAKEFOURCC('B', 'z', 'z', 'z')));
    T_FEQ(unit_status_modifier_total(unit, WC3_STATUS_MOD_ARMOR_FLAT), 0.0f, 0.001f);
    T_FEQ(G_UnitArmorValue(unit), base, 0.001f);
}

/* An unbuilt index (a fresh or restored unit) still finds a status written straight into a slot by a full scan. */
TEST(wc3_status_index, an_unbuilt_index_scans_every_slot) {
    edict_t *unit;
    reset_entities(); setup_test_world(); level.time = 1000;
    unit = alloc_test_unit(MAKEFOURCC('o', 'g', 'r', 'u'), 0, 0);
    unit_status_invalidate_update_mask(unit);
    unit->unit_state->statuses[12] = (heroabilitystatus_t){ .code = SSI_BNSO, .level = 1 };
    T_EQ(unit_findstatus(unit, SSI_BNSO), unit->unit_state->statuses + 12);
}
#endif
