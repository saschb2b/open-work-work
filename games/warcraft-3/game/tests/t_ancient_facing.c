#ifdef BZ_TESTS
/*
 * Where a rooted Ancient looks (#3250): 1.29.2 turns one to RootAngle from the moment it is made, whatever angle the
 * script asked for or its site was begun at, and leaves other structures alone (tools/parity/probes/ancient-facing.j
 * and ancient-built.j).
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

enum { AFC_BARRACKS = MAKEFOURCC('h','b','a','r') }; // the fixture's structure, given Root for these tests

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const afc_abilities[] =
    "ID;PWXL;N;E\nB;X5;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\n"
    "C;X1;Y2;K\"Aro1\"\nC;X2;K\"Aroo\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nE\n";
static char const afc_ancient[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X1;Y2;K\"hbar\"\nC;X2;K\"Aro1\"\nE\n";
static char const afc_plain[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X1;Y2;K\"hbar\"\nC;X2;K\"_\"\nE\n";

/* The rows and the angle of one test and what they replaced. */
typedef struct {
    slkTestData_t *units, *abils, *old_units, *old_abils;
    float old_angle;
} afcData_t;

static afcData_t afc_begin(cstring_t units) {
    afcData_t d = { parse_slk_string(units), parse_slk_string(afc_abilities), .old_angle = game.constants.rootAngle };
    reset_entities();
    setup_test_world();
    d.old_units = G_SetSLKRows("UnitAbilities", d.units), d.old_abils = G_SetSLKRows("AbilityData", d.abils);
    game.constants.rootAngle = 250.0f;
    return d;
}

static void afc_end(afcData_t *d) {
    reset_entities();
    G_SetSLKRows("UnitAbilities", d->old_units), G_SetSLKRows("AbilityData", d->old_abils);
    free_slk_rows(d->units), free_slk_rows(d->abils);
    game.constants.rootAngle = d->old_angle;
}

/* The script reads its own angle at first (GetUnitFacing is the drawn one) and the tree turns from there. */
TEST(wc3_ancient_facing, a_rooted_ancient_turns_from_the_script_s_angle_to_root_angle) {
    afcData_t d = afc_begin(afc_ancient);
    edict_t *tree = unit_place(0, AFC_BARRACKS, &MAKE(vec2_t, 64, 64), 90.0f);
    T_ASSERT(tree && S_AncientIsRooted(tree));
    T_FEQ(tree->s.angle, DEG2RAD(90.0f), 0.001f);
    T_FEQ(tree->facing, DEG2RAD(250.0f), 0.001f);

    /* A script's own turn afterwards stays. */
    G_RunEntity(tree);
    tree->facing = DEG2RAD(180.0f);
    G_RunEntity(tree);
    T_FEQ(tree->facing, DEG2RAD(180.0f), 0.001f);
    afc_end(&d);
}

/* A Wisp's site is a spawn without an angle: it stood at 270 for good. */
TEST(wc3_ancient_facing, a_site_turns_too) {
    afcData_t d = afc_begin(afc_ancient);
    edict_t *site = SP_SpawnAtLocation(AFC_BARRACKS, 0, &MAKE(vec2_t, 64, 64));
    T_NOT_NULL(site);
    T_FEQ(site->s.angle, DEG2RAD(-90.0f), 0.001f);
    T_FEQ(site->facing, DEG2RAD(250.0f), 0.001f);
    afc_end(&d);
}

TEST(wc3_ancient_facing, a_structure_without_root_keeps_the_angle_asked_for) {
    afcData_t d = afc_begin(afc_plain);
    edict_t *hall = unit_place(0, AFC_BARRACKS, &MAKE(vec2_t, 64, 64), 90.0f);
    T_ASSERT(hall && !S_AncientIsRooted(hall));
    T_FEQ(hall->facing, DEG2RAD(90.0f), 0.001f);
    T_FEQ(hall->s.angle, DEG2RAD(90.0f), 0.001f);
    afc_end(&d);
}
#endif
