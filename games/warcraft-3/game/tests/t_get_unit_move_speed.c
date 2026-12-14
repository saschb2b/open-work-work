#ifdef BZ_TESTS
/* GetUnitMoveSpeed answers the speed a unit moves at, its modifiers and limits included, as 1.29.2's does. It
 * answered unitinfo.MoveSpeed, the unmodified base. Measured on 1.29.2: a Footman (270) slowed by Thunder Clap reads
 * 150 (135 held at the minimum) and 270 again when the buff ends (#1664, hero-effects probe); a Paladin (290) carrying
 * Boots of Speed (+60) reads 350, and a Footman beside a Paladin carrying the Ancient Janggo of Endurance (+10%) 296
 * (#1693, tools/parity/probes/item-aura.j). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Slow at its retail DataA 0.6, Boots of Speed's AIms (+60), and Endurance Aura's 10% as a unit ability under a
 * non-stock alias, so the bonus comes from the row. */
static char const gms_abilities[] =
    "ID;PWXL;N;EBB;Y4;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y2;X1;K\"Aslo\"\nC;Y2;X2;K\"Aslo\"\nC;Y2;X4;K0.6\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"AIms\"\nC;Y3;X2;K\"AIms\"\nC;Y3;X4;K60\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"AOr7\"\nC;Y4;X2;K\"AOae\"\nC;Y4;X3;K900\nC;Y4;X4;K0.1\nC;Y4;X5;K1\nE\n";

/* A Footman of player 0 through the spawn path, which copies the fixture's hfoo spd 270 into unitinfo.MoveSpeed. */
static edict_t *gms_footman(float x) { return unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ x, 0 }, 0.0f); }

/* Runs `check` on the Footman found where the spawn put it: GetUnitMoveSpeed against `want`. */
static bool gms_reads(edict_t *unit, float want) {
    char src[1024];
    snprintf(src, sizeof(src),
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local unit u\n"
        "  call GroupEnumUnitsInRange(g, %.1f, %.1f, 16.0, null)\n"
        "  set u = FirstOfGroup(g)\n"
        "  call BJassAssert(GetUnitMoveSpeed(u) - %.3f < 0.01 and %.3f - GetUnitMoveSpeed(u) < 0.01, \"speed\")\n"
        "endfunction\n", unit->s.origin2.x, unit->s.origin2.y, want, want);
    return run_test_jass(src);
}

TEST(wc3_get_unit_move_speed, answers_the_speed_the_unit_moves_at) {
    static UnitAbilities_t const endurance = { .abilList = "AOr7" };
    slkTestData_t *rows, *old;
    edict_t *plain, *slowed, *booted, *aura, *chief;
    abilityitem_t boots;

    reset_entities(); setup_test_world();
    rows = parse_slk_string(gms_abilities);
    old = G_SetSLKRows("AbilityData", rows);
    game.constants.minUnitSpeed = 150.0f, game.constants.maxUnitSpeed = 400.0f;
    plain = gms_footman(-3000);
    slowed = gms_footman(-1500);
    booted = gms_footman(0);
    aura = gms_footman(1500);
    chief = alloc_test_unit(MAKEFOURCC('h','f','o','o'), aura->s.origin2.x + 100.0f, aura->s.origin2.y);
    chief->s.player = 0, chief->svflags |= SVF_MONSTER, chief->health.value = chief->health.max_value = 500;
    chief->data.UnitAbilities = &endurance;
    boots = S_AbilityItem(FS_SLKKey("AIms"));
    boots.ability->proc(booted, A_ENABLE, &(abilityCall_t){ .item = &boots });
    T_ASSERT(unit_addstatus(slowed, "Bslo", 1));
    T_FEQ(S_EnduranceMoveBonus(aura), 0.1f, 0.001f);
    T_ASSERT(gms_reads(plain, 270.0f));
    T_ASSERT(gms_reads(slowed, 150.0f)); /* 270 * 0.4 = 108, held at MinUnitSpeed; read 270 */
    T_ASSERT(gms_reads(booted, 330.0f)); /* 270 + 60; read 270 */
    T_ASSERT(gms_reads(aura, 297.0f));   /* 270 * 1.1; read 270 */
    unit_removestatus(slowed, unit_findstatus(slowed, MAKEFOURCC('B','s','l','o')), STATUS_REMOVE_DISPEL);
    T_ASSERT(gms_reads(slowed, 270.0f)); /* the slow's end */
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
