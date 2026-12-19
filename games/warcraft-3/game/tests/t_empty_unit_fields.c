#ifdef BZ_TESTS
/*
 * t_empty_unit_fields.c — a map's unit types with one emptied or zeroed field (#2939).
 *
 * Every expectation is 1.29.2's on (4)LostTemple.w3m: tools/parity/probes/empty-unit-fields.j, empty-weapon-fields.j,
 * attack-range-0.j, no-movement-type.j, remove-move.j and remove-move-morph.j, tabled in
 * docs/games/warcraft-3/empty-unit-fields.md. The types are Footmen with the stock weapon cells the fixture lacks.
 */
#include "t_utils.h"
#include "guard_terrain.h"

#define EUF_TYPE MAKEFOURCC('h','0','0','0')
#define EUF_FOOT MAKEFOURCC('h','f','o','o')
#define EUF_LIFE 1000.0f // hit points; every unit's, far above what a test's swings take
#define EUF_HIT 10.0f // damage; 9 and one die of one side
#define EUF_EDITS 8 // fields; the most one test's type changes

static char const euf_weapons[] =
    "ID;PWXL;N;EBB;Y2;X13\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\nC;Y1;X12;K\"sides1\"\nC;Y1;X13;K\"RngBuff1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground\"\nC;Y2;X4;K\"normal\"\nC;Y2;X5;K\"normal\"\nC;Y2;X6;K9\n"
    "C;Y2;X7;K90\nC;Y2;X8;K1\nC;Y2;X9;K500\nC;Y2;X10;K0.5\nC;Y2;X11;K1\nC;Y2;X12;K1\nC;Y2;X13;K250\nE\n";
static char const euf_data[] =
    "ID;PWXL;N;EBB;Y2;X7\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\nC;Y1;X5;K\"turnRate\"\n"
    "C;Y1;X6;K\"moveHeight\"\nC;Y1;X7;K\"moveFloor\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K60\nC;Y2;X5;K0.6\nC;Y2;X6;K0\nC;Y2;X7;K0\nE\n";

typedef struct {
    slkTestData_t *weapons, *data, *old_weapons, *old_data;
    unitData_t custom;
    mapInfo_t map;
    edict_t *unit, *enemy;
} eufFix_t;

/* The type with `count` changed fields, one of it at (0,0) looking east and a paused enemy Footman `gap` east of it. */
static void euf_begin(eufFix_t *fix, unitModification_t *edits, uint32_t count, float gap) {
    vec2_t const at = { 0, 0 }, to = { gap, 0 };
    memset(fix, 0, sizeof(*fix));
    reset_entities(); setup_test_world(); guard_terrain(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    fix->weapons = parse_slk_string(euf_weapons), fix->old_weapons = G_SetSLKRows("UnitWeapons", fix->weapons);
    fix->data = parse_slk_string(euf_data), fix->old_data = G_SetSLKRows("UnitData", fix->data);
    fix->custom = MAKE(unitData_t, .originalUnitID = EUF_FOOT, .newUnitID = EUF_TYPE, .numbeOfModifications = count, .modifications = edits);
    fix->map = MAKE(mapInfo_t, .num_userCreatedUnits = 1, .userCreatedUnits = &fix->custom);
    G_SetMapUnitOverrides(&fix->map);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* the frames run its events */
    level.started = level.scriptsStarted = true;
    fix->unit = unit_create(0, EUF_TYPE, &at, 0), fix->enemy = unit_create(1, EUF_FOOT, &to, 180);
    fix->unit->health.value = fix->unit->health.max_value = EUF_LIFE;
    fix->enemy->health.value = fix->enemy->health.max_value = EUF_LIFE;
    G_PauseUnit(fix->enemy, true);
}

static void euf_end(eufFix_t *fix) {
    G_SetMapUnitOverrides(NULL);
    G_SetSLKRows("UnitWeapons", fix->old_weapons), G_SetSLKRows("UnitData", fix->old_data);
    free_slk_rows(fix->weapons), free_slk_rows(fix->data);
    reset_entities(); setup_test_world();
}

static void euf_run(uint32_t msec) {
    for (uint32_t const end = level.time + msec; level.time < end;) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static bool euf_attack(eufFix_t *fix) { return G_IssueUnitTargetOrder(fix->unit, "attack", fix->enemy, false, 0); }
static bool euf_move(edict_t *unit, float x, float y) { return unit_issueorder(unit, "move", &MAKE(vec2_t, x, y)); }
static float euf_lost(eufFix_t const *fix) { return EUF_LIFE - fix->enemy->health.value; }

/* The life an attack order takes off the enemy `gap` away in `msec`, from a type with one text field changed. */
static float euf_text(uint32_t field, cstring_t text, float gap, uint32_t msec) {
    unitModification_t edit = { .modID = field, .type = mod_string, .data = (void *)text };
    eufFix_t fix;
    euf_begin(&fix, &edit, 1, gap);
    T_ASSERT(euf_attack(&fix));
    euf_run(msec);
    float const lost = euf_lost(&fix);
    euf_end(&fix);
    return lost;
}

/* The natives' answers about a new unit of the custom type. */
#define EUF_ASK(checks) run_test_jass("function main takes nothing returns nothing\n" \
    "  local unit u = CreateUnit(Player(0), 'h000', 900.0, 0.0, 0.0)\n" checks "endfunction\n")

/* umvr 0 turns at the setter's floor of 0.001 radians an update: the order stands, nothing comes of it. */
TEST(wc3_empty_unit_fields, turn_rate_0_hardly_turns) {
    float zero = 0;
    unitModification_t edit = { .modID = MAKEFOURCC('u','m','v','r'), .type = mod_real, .data = &zero };
    eufFix_t fix;
    euf_begin(&fix, &edit, 1, -90.0f);
    T_FEQ(fix.unit->unitinfo.TurnSpeed, 0.001f, 0.00001f);
    T_ASSERT(euf_attack(&fix));
    euf_run(2000);
    T_EQ(G_GetCurrentOrderId(fix.unit), G_OrderId("attack"));
    T_EQ(euf_lost(&fix), 0.0f);
    T_ASSERT(fabsf(fix.unit->facing) < 0.1f);
    T_ASSERT(euf_move(fix.unit, 0, 400));
    euf_run(1000);
    T_FEQ(fix.unit->s.origin2.y, 0.0f, 1.0f);
    euf_end(&fix);
}

/* The sheet's own rate still turns it round within the second, so the test above sees the field. */
TEST(wc3_empty_unit_fields, the_stock_rate_hits_behind) {
    eufFix_t fix;
    euf_begin(&fix, NULL, 0, -90.0f);
    T_ASSERT(euf_attack(&fix));
    euf_run(1500);
    T_ASSERT(euf_lost(&fix) > 0.0f);
    euf_end(&fix);
}

/* No movement type with a speed: straight through unwalkable cells and a standing unit, which meet nothing either.
 * SetUnitPathing(u, true) changes nothing. A Footman beside it stops at the block. */
TEST(wc3_empty_unit_fields, no_movement_type_walks_through_everything) {
    unitModification_t edit = { .modID = MAKEFOURCC('u','m','v','t'), .type = mod_string, .data = "" };
    vec2_t const west = { -1300, 512 }, mid = { -700, 512 };
    eufFix_t fix;
    euf_begin(&fix, &edit, 1, 600.0f);
    edict_t *free_walker = unit_create(0, EUF_TYPE, &west, 0), *held = unit_create(0, EUF_FOOT, &mid, 0);
    G_PauseUnit(held, true);
    T_ASSERT(S_UnitCanTranslate(free_walker));
    T_ASSERT(euf_move(free_walker, -500, 512));
    for (int i = 0; i < 40; i++) {
        euf_run(FRAMETIME);
        T_FEQ(free_walker->s.origin2.y, 512.0f, 0.5f);
    }
    T_FEQ(free_walker->s.origin2.x, -500.0f, 1.0f);
    T_ASSERT(G_TransformUnitType(free_walker, EUF_FOOT));
    T_ASSERT(!G_UnitHasFlag(free_walker, UNIT_FLAG_NO_PATHING)); /* a type with feet has its pathing again */
    euf_end(&fix);
}

/* Move is an ability: level 1, taken once, never given back by UnitAddAbility, and back with a morph. */
TEST(wc3_empty_unit_fields, a_unit_without_move_stands_and_hits) {
    eufFix_t fix;
    euf_begin(&fix, NULL, 0, 90.0f);
    edict_t *u = fix.unit;
    T_EQ(G_UnitAbilityLevel(u, BZ_AMOV), 1u);
    T_ASSERT(euf_move(u, 0, 400));
    euf_run(500);
    T_ASSERT(G_ActorRemoveSkill(u, BZ_AMOV));
    float const y = u->s.origin2.y;
    T_ASSERT(y > 10.0f);
    T_EQ(G_GetCurrentOrderId(u), 0u);
    T_ASSERT(!G_ActorRemoveSkill(u, BZ_AMOV) && !G_ActorAddSkill(u, BZ_AMOV));
    T_EQ(G_UnitAbilityLevel(u, BZ_AMOV), 0u);
    u->unitinfo.MoveSpeed = 300.0f; /* what SetUnitMoveSpeed stores */
    T_EQ(S_UnitMoveSpeed(u), 0.0f);
    T_ASSERT(!euf_move(u, 0, 800) && !unit_issueimmediateorder(u, "holdposition"));
    T_ASSERT(!unit_issueorder(u, "patrol", &MAKE(vec2_t, 0, 800)) && !unit_issuetargetorder(u, "move", fix.enemy));
    euf_run(300);
    T_FEQ(u->s.origin2.y, y, 0.01f);
    /* well inside the 90 range: the walk leaves the unit a rounding error off x 0, which put 90 out of reach in CI */
    fix.enemy->s.origin2 = MAKE(vec2_t, 70, y), gi.LinkEntity(fix.enemy);
    float const faced = u->facing;
    T_ASSERT(euf_attack(&fix));
    euf_run(1000);
    T_ASSERT(euf_lost(&fix) > 0.0f);
    T_FEQ(u->facing, faced, 0.001f); /* it hits without turning */
    T_ASSERT(G_TransformUnitType(u, EUF_FOOT));
    T_EQ(G_UnitAbilityLevel(u, BZ_AMOV), 1u);
    T_ASSERT(euf_move(u, 0, 800));
    euf_end(&fix);
}

/* A type without speed has no Move to take or be given, and a tower no Hold Position. */
TEST(wc3_empty_unit_fields, a_unit_that_never_walks_has_no_move) {
    int32_t zero = 0;
    unitModification_t edit = { .modID = MAKEFOURCC('u','m','v','s'), .type = mod_int, .data = &zero };
    eufFix_t fix;
    euf_begin(&fix, &edit, 1, 90.0f);
    T_EQ(G_UnitAbilityLevel(fix.unit, BZ_AMOV), 0u);
    T_ASSERT(!G_ActorRemoveSkill(fix.unit, BZ_AMOV) && !G_ActorAddSkill(fix.unit, BZ_AMOV));
    T_ASSERT(!unit_issueimmediateorder(fix.unit, "holdposition"));
    T_ASSERT(unit_issueimmediateorder(fix.enemy, "holdposition"));
    T_ASSERT(!unit_issuetargetorder(fix.enemy, "smart", fix.enemy)); /* nor a smart at itself, from a walking unit */
    euf_end(&fix);
}

/* No damage dice: no weapon, no Attack, no acquisition; an attack order walks to where the enemy stands. */
TEST(wc3_empty_unit_fields, no_dice_is_no_weapon) {
    int32_t zero = 0;
    unitModification_t edit = { .modID = MAKEFOURCC('u','a','1','d'), .type = mod_int, .data = &zero };
    eufFix_t fix;
    vec2_t point;
    euf_begin(&fix, &edit, 1, 300.0f);
    T_EQ(G_UnitAbilityLevel(fix.unit, BZ_AATK), 0u);
    T_EQ(S_UnitWeaponsOn(fix.unit), 0u);
    T_ASSERT(EUF_ASK("  call BJassAssert(GetUnitAcquireRange(u) == 0.0, \"no range\")\n"
                     "  call BJassAssert(GetUnitDefaultAcquireRange(u) == 500.0, \"the type keeps its range\")\n"
                     "  call BJassAssert(not IsUnitType(u, UNIT_TYPE_ATTACKS_GROUND), \"attacks nothing\")\n"));
    T_ASSERT(euf_attack(&fix));
    T_ASSERT(G_GetIssuedOrderPoint(fix.unit, &point) && fabsf(point.x - 300.0f) < 1.0f);
    euf_run(2000);
    T_EQ(euf_lost(&fix), 0.0f);
    T_ASSERT(fix.unit->s.origin2.x > 150.0f);
    euf_end(&fix);
}

/* weapsOn 0 disarms the same way, but the unit still has Attack. */
TEST(wc3_empty_unit_fields, a_weapon_turned_off_leaves_attack) {
    int32_t zero = 0;
    unitModification_t edit = { .modID = MAKEFOURCC('u','a','e','n'), .type = mod_int, .data = &zero };
    eufFix_t fix;
    euf_begin(&fix, &edit, 1, 90.0f);
    T_EQ(G_UnitAbilityLevel(fix.unit, BZ_AATK), 1u);
    T_EQ(S_UnitWeaponsOn(fix.unit), 0u);
    T_ASSERT(EUF_ASK("  call BJassAssert(GetUnitAcquireRange(u) == 500.0, \"its range\")\n"));
    euf_end(&fix);
}

/* No attack type reads as spells and no armor type as normal. */
TEST(wc3_empty_unit_fields, unknown_types_have_retails_defaults) {
    unitModification_t edits[] = {
        { .modID = MAKEFOURCC('u','a','1','t'), .type = mod_string, .data = "" },
        { .modID = MAKEFOURCC('u','d','t','y'), .type = mod_string, .data = "" },
    };
    eufFix_t fix;
    euf_begin(&fix, edits, 2, 90.0f);
    T_EQ(fix.unit->unit_state->attack1.type, ATK_SPELLS);
    T_STREQ(defense_type[fix.unit->unit_state->defense_type], "normal");
    T_ASSERT(euf_attack(&fix));
    euf_run(1000);
    T_ASSERT(euf_lost(&fix) > 0.0f);
    euf_end(&fix);
}

/* No weapon type: the unit swings and never hits. No target list: ground, air and structures, not wards. */
TEST(wc3_empty_unit_fields, no_weapon_type_never_hits_and_no_targets_hits) {
    unitModification_t edit = { .modID = MAKEFOURCC('u','a','1','g'), .type = mod_string, .data = "" };
    eufFix_t fix;
    T_EQ(euf_text(MAKEFOURCC('u','a','1','w'), "", 90.0f, 2500), 0.0f);
    T_ASSERT(euf_text(MAKEFOURCC('u','a','1','g'), "", 90.0f, 1000) > 0.0f);
    euf_begin(&fix, &edit, 1, 90.0f);
    T_EQ(fix.unit->unit_state->attack1.targetsAllowed, WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR | WC3_TARGET_FLAG_STRUCTURE);
    T_ASSERT(EUF_ASK("  call BJassAssert(not IsUnitType(u, UNIT_TYPE_ATTACKS_GROUND), \"the list names no ground\")\n"
                     "  call BJassAssert(not IsUnitType(u, UNIT_TYPE_ATTACKS_FLYING), \"nor air\")\n"
                     "  call BJassAssert(IsUnitType(u, UNIT_TYPE_MELEE_ATTACKER), \"a melee attacker\")\n"));
    euf_end(&fix);
}

/* A missile of speed 0 hits at its damage point, 0.5 s after the swing began, from any distance. */
TEST(wc3_empty_unit_fields, missile_speed_0_hits_at_the_damage_point) {
    int32_t range = 600;
    float zero = 0;
    unitModification_t edits[] = {
        { .modID = MAKEFOURCC('u','a','1','w'), .type = mod_string, .data = "missile" },
        { .modID = MAKEFOURCC('u','a','1','r'), .type = mod_int, .data = &range },
        { .modID = MAKEFOURCC('u','a','1','z'), .type = mod_real, .data = &zero },
    };
    eufFix_t fix;
    euf_begin(&fix, edits, 3, 500.0f);
    T_ASSERT(euf_attack(&fix));
    euf_run(400);
    T_EQ(euf_lost(&fix), 0.0f);
    euf_run(300);
    T_FEQ(euf_lost(&fix), EUF_HIT, 0.5f);
    euf_end(&fix);
}

/* Range 0 reaches as far as range 30: the first swing that lands is from some 91 between two Footmen's centres. */
TEST(wc3_empty_unit_fields, range_0_hits_beside_the_target) {
    int32_t zero = 0;
    float foot = 31.0f;
    unitModification_t edit = { .modID = MAKEFOURCC('u','a','1','r'), .type = mod_int, .data = &zero };
    eufFix_t fix;
    euf_begin(&fix, &edit, 1, 300.0f);
    fix.unit->collision = fix.enemy->collision = foot, gi.LinkEntity(fix.unit), gi.LinkEntity(fix.enemy);
    T_ASSERT(euf_attack(&fix));
    euf_run(3000);
    T_ASSERT(euf_lost(&fix) > 0.0f);
    T_ASSERT(300.0f - fix.unit->s.origin2.x > 70.0f && 300.0f - fix.unit->s.origin2.x < 96.5f);
    euf_end(&fix);
}

/* A type flies no lower than its moveFloor, as made and as a script sets it; its name may be empty. */
TEST(wc3_empty_unit_fields, the_least_height_and_the_empty_name) {
    float least = 50.0f;
    unitModification_t edits[] = {
        { .modID = MAKEFOURCC('u','m','v','f'), .type = mod_real, .data = &least },
        { .modID = MAKEFOURCC('u','n','a','m'), .type = mod_string, .data = "" },
    };
    eufFix_t fix;
    euf_begin(&fix, edits, 2, 300.0f);
    T_EQ(fix.unit->unitinfo.FlyHeight, 50.0f);
    T_STREQ(G_UnitDisplayName(fix.unit), "");
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'h000', 600.0, 0.0, 270.0)\n"
        "  call BJassAssert(GetUnitDefaultFlyHeight(u) == 0.0, \"the default is umvh\")\n"
        "  call SetUnitFlyHeight(u, 20.0, 0.0)\n"
        "  call BJassAssert(GetUnitFlyHeight(u) == 50.0, \"20 is under the floor\")\n"
        "  call SetUnitFlyHeight(u, 80.0, 0.0)\n"
        "  call BJassAssert(GetUnitFlyHeight(u) == 80.0, \"80 is above it\")\n"
        "  call BJassAssert(GetUnitFacing(u) > 269.0 and GetUnitFacing(u) < 271.0, \"a facing is 0 to 360\")\n"
        "endfunction\n"));
    euf_end(&fix);
}
#endif
