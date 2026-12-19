#ifdef BZ_TESTS
/* renw, "Enable Weapons" (UpgradeEffectMetaData type attackBits, 0..3, Base only): the research replaces the unit's
 * weapsOn mask. The rows are 1.29.2's: Flying Machine Bombs (Rhgb, 3) on the Flying Machine (weapsOn 1, attack 1 air,
 * attack 2 ground), Corrosive Breath (Recb, 3) on the Chimaera (weapsOn 2, attack 1 siege on structures) and Impaling
 * Bolt (Repb, effect 2 = 2) on the Glaive Thrower (weapsOn 1). Rnw1 is a non-stock mask of 1 in the third effect
 * slot, so no test passes on a stock value, a stock slot or on "or the mask in". */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
cstring_t Test_TempPath(cstring_t name);

#define ID_HGYR MAKEFOURCC('h','g','y','r')
#define ID_ECHM MAKEFOURCC('e','c','h','m')
#define ID_EBAL MAKEFOURCC('e','b','a','l')
#define ID_HGRY MAKEFOURCC('h','g','r','y')
#define ID_HFOO MAKEFOURCC('h','f','o','o')
#define ID_HHOU MAKEFOURCC('h','h','o','u')
#define ID_RHGB MAKEFOURCC('R','h','g','b')
#define ID_RECB MAKEFOURCC('R','e','c','b')
#define ID_REPB MAKEFOURCC('R','e','p','b')
#define ID_RNW1 MAKEFOURCC('R','n','w','1')

static char const renw_upgrades[] =
    "ID;PWXL;N;EBB;Y5;X12\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"used\"\n"
    "C;Y1;X4;K\"effect1\"\nC;Y1;X5;K\"base1\"\nC;Y1;X6;K\"mod1\"\n"
    "C;Y1;X7;K\"effect2\"\nC;Y1;X8;K\"base2\"\nC;Y1;X9;K\"mod2\"\n"
    "C;Y1;X10;K\"effect3\"\nC;Y1;X11;K\"base3\"\nC;Y1;X12;K\"mod3\"\n"
    "C;Y2;X1;K\"Rhgb\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K\"renw\"\nC;Y2;X5;K3\nC;Y2;X6;K\"-\"\n"
    "C;Y2;X7;K\"_\"\nC;Y2;X8;K\"-\"\nC;Y2;X9;K\"-\"\nC;Y2;X10;K\"_\"\nC;Y2;X11;K\"-\"\nC;Y2;X12;K\"-\"\n"
    "C;Y3;X1;K\"Recb\"\nC;Y3;X2;K1\nC;Y3;X3;K1\nC;Y3;X4;K\"renw\"\nC;Y3;X5;K3\nC;Y3;X6;K\"-\"\n"
    "C;Y3;X7;K\"_\"\nC;Y3;X8;K\"-\"\nC;Y3;X9;K\"-\"\nC;Y3;X10;K\"_\"\nC;Y3;X11;K\"-\"\nC;Y3;X12;K\"-\"\n"
    "C;Y4;X1;K\"Repb\"\nC;Y4;X2;K1\nC;Y4;X3;K1\nC;Y4;X4;K\"rasd\"\nC;Y4;X5;K200\nC;Y4;X6;K\"-\"\n"
    "C;Y4;X7;K\"renw\"\nC;Y4;X8;K2\nC;Y4;X9;K\"-\"\nC;Y4;X10;K\"_\"\nC;Y4;X11;K\"-\"\nC;Y4;X12;K\"-\"\n"
    "C;Y5;X1;K\"Rnw1\"\nC;Y5;X2;K1\nC;Y5;X3;K1\nC;Y5;X4;K\"_\"\nC;Y5;X7;K\"_\"\n"
    "C;Y5;X10;K\"renw\"\nC;Y5;X11;K1\nE\n";

/* hgry is the fixture's Gryphon Rider, here with both attacks on (weapsOn 3) for the non-stock mask. */
static char const renw_weapons[] =
    "ID;PWXL;N;EBB;Y7;X18\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"acquire\"\n"
    "C;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"atkType1\"\nC;Y1;X6;K\"weapTp1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\n"
    "C;Y1;X9;K\"dice1\"\nC;Y1;X10;K\"sides1\"\nC;Y1;X11;K\"dmgplus1\"\n"
    "C;Y1;X12;K\"targs2\"\nC;Y1;X13;K\"atkType2\"\nC;Y1;X14;K\"weapTp2\"\nC;Y1;X15;K\"rangeN2\"\nC;Y1;X16;K\"cool2\"\n"
    "C;Y1;X17;K\"dice2\"\nC;Y1;X18;K\"sides2\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K1\nC;Y2;X3;K500\n"
    "C;Y2;X4;K\"air\"\nC;Y2;X5;K\"pierce\"\nC;Y2;X6;K\"instant\"\nC;Y2;X7;K500\nC;Y2;X8;K2\n"
    "C;Y2;X9;K1\nC;Y2;X10;K2\nC;Y2;X11;K13\n"
    "C;Y2;X12;K\"ground,structure,debris,item,ward\"\nC;Y2;X13;K\"siege\"\nC;Y2;X14;K\"missile\"\nC;Y2;X15;K100\n"
    "C;Y2;X16;K2.5\nC;Y2;X17;K1\nC;Y2;X18;K2\n"
    "C;Y3;X1;K\"echm\"\nC;Y3;X2;K2\nC;Y3;X3;K900\n"
    "C;Y3;X4;K\"structure,debris\"\nC;Y3;X5;K\"siege\"\nC;Y3;X6;K\"missile\"\nC;Y3;X7;K850\nC;Y3;X8;K2.5\n"
    "C;Y3;X9;K1\nC;Y3;X10;K11\nC;Y3;X11;K44\n"
    "C;Y3;X12;K\"ground,item,ward,structure,debris\"\nC;Y3;X13;K\"magic\"\nC;Y3;X14;K\"msplash\"\nC;Y3;X15;K450\n"
    "C;Y3;X16;K2.5\nC;Y3;X17;K1\nC;Y3;X18;K17\n"
    "C;Y4;X1;K\"ebal\"\nC;Y4;X2;K1\nC;Y4;X3;K1150\n"
    "C;Y4;X4;K\"ground,structure,debris,wall,item,ward\"\nC;Y4;X5;K\"siege\"\nC;Y4;X6;K\"aline\"\nC;Y4;X7;K1150\n"
    "C;Y4;X8;K3.5\nC;Y4;X9;K1\nC;Y4;X10;K18\nC;Y4;X11;K35\n"
    "C;Y4;X12;K\"ground,structure,debris,wall,item,ward,tree\"\nC;Y4;X13;K\"siege\"\nC;Y4;X14;K\"aline\"\n"
    "C;Y4;X15;K1150\nC;Y4;X16;K3.5\nC;Y4;X17;K1\nC;Y4;X18;K18\n"
    "C;Y5;X1;K\"hgry\"\nC;Y5;X2;K3\nC;Y5;X3;K600\n"
    "C;Y5;X4;K\"ground,structure,debris,item,ward\"\nC;Y5;X5;K\"magic\"\nC;Y5;X6;K\"missile\"\nC;Y5;X7;K450\n"
    "C;Y5;X8;K2.2\nC;Y5;X9;K1\nC;Y5;X10;K10\nC;Y5;X11;K45\n"
    "C;Y5;X12;K\"air\"\nC;Y5;X13;K\"pierce\"\nC;Y5;X14;K\"missile\"\nC;Y5;X15;K450\nC;Y5;X16;K2.2\n"
    "C;Y5;X17;K1\nC;Y5;X18;K10\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K1\nC;Y6;X3;K500\n"
    "C;Y6;X4;K\"ground,structure,debris,item,ward\"\nC;Y6;X5;K\"normal\"\nC;Y6;X6;K\"normal\"\nC;Y6;X7;K90\n"
    "C;Y6;X8;K1.35\nC;Y6;X9;K1\nC;Y6;X10;K2\nC;Y6;X11;K11\n"
    "C;Y7;X1;K\"hhou\"\nC;Y7;X2;K0\nE\n";

static char const renw_balance[] =
    "ID;PWXL;N;EBB;Y7;X5\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"spd\"\nC;Y1;X4;K\"isbldg\"\nC;Y1;X5;K\"upgrades\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K200\nC;Y2;X3;K400\nC;Y2;X4;K0\nC;Y2;X5;K\"Rhar,Rhra,Rhgb,Rhfc,Rguv\"\n"
    "C;Y3;X1;K\"echm\"\nC;Y3;X2;K1000\nC;Y3;X3;K250\nC;Y3;X4;K0\nC;Y3;X5;K\"Resw,Rerh,Recb,Reuv\"\n"
    "C;Y4;X1;K\"ebal\"\nC;Y4;X2;K300\nC;Y4;X3;K270\nC;Y4;X4;K0\nC;Y4;X5;K\"Resm,Reuv,Repb\"\n"
    "C;Y5;X1;K\"hgry\"\nC;Y5;X2;K825\nC;Y5;X3;K400\nC;Y5;X4;K0\nC;Y5;X5;K\"Rnw1\"\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K420\nC;Y6;X3;K270\nC;Y6;X4;K0\nC;Y6;X5;K\"_\"\n"
    "C;Y7;X1;K\"hhou\"\nC;Y7;X2;K500\nC;Y7;X3;K0\nC;Y7;X4;K1\nC;Y7;X5;K\"_\"\nE\n";

static char const renw_data[] =
    "ID;PWXL;N;EBB;Y7;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K\"air\"\nC;Y2;X3;K\"fly\"\n"
    "C;Y3;X1;K\"echm\"\nC;Y3;X2;K\"air\"\nC;Y3;X3;K\"fly\"\n"
    "C;Y4;X1;K\"ebal\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\n"
    "C;Y5;X1;K\"hgry\"\nC;Y5;X2;K\"air\"\nC;Y5;X3;K\"fly\"\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K\"ground\"\nC;Y6;X3;K\"foot\"\n"
    "C;Y7;X1;K\"hhou\"\nC;Y7;X2;K\"structure\"\nC;Y7;X3;K\"_\"\nE\n";

static char const renw_ui[] =
    "ID;PWXL;N;EBB;Y7;X4\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"modelScale\"\nC;Y1;X4;K\"scale\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y2;X3;K1\nC;Y2;X4;K1\n"
    "C;Y3;X1;K\"echm\"\nC;Y3;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y3;X3;K1\nC;Y3;X4;K1\n"
    "C;Y4;X1;K\"ebal\"\nC;Y4;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y4;X3;K1\nC;Y4;X4;K1\n"
    "C;Y5;X1;K\"hgry\"\nC;Y5;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y5;X3;K1\nC;Y5;X4;K1\n"
    "C;Y6;X1;K\"hfoo\"\nC;Y6;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y6;X3;K1\nC;Y6;X4;K1\n"
    "C;Y7;X1;K\"hhou\"\nC;Y7;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y7;X3;K1\nC;Y7;X4;K1\nE\n";

/* The five tables one renw test replaces, and what was there before. */
typedef struct {
    slkTestData_t *rows[5], *old[5];
} renwFixture_t;

static cstring_t const renw_tables[5] = { "UpgradeData", "UnitWeapons", "UnitBalance", "UnitData", "UnitUI" };
static char const *const renw_texts[5] = { renw_upgrades, renw_weapons, renw_balance, renw_data, renw_ui };

static void renw_begin(renwFixture_t *fix) {
    reset_entities(); setup_test_world();
    FOR_LOOP(i, 5) {
        fix->rows[i] = parse_slk_string(renw_texts[i]);
        fix->old[i] = G_SetSLKRows(renw_tables[i], fix->rows[i]);
    }
    FOR_LOOP(i, 2) {
        game.clients[i].ps.number = i;
        memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    }
}

static void renw_end(renwFixture_t *fix) {
    reset_entities();
    FOR_LOOP(i, 2) memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    FOR_LOOP(i, 5) {
        G_SetSLKRows(renw_tables[i], fix->old[i]);
        free_slk_rows(fix->rows[i]);
    }
    setup_test_world();
}

static edict_t *renw_unit(uint32_t player, uint32_t id, float x, float y) {
    return unit_create(player, id, &(vec2_t){ x, y }, 270.0f);
}

/* Flying Machine Bombs: before it a Flying Machine shoots air only; after it attack 2 drops bombs on ground units
 * and buildings, for the machines that exist and for the ones built later, and only for the researching player. */
TEST(wc3_upgrade_enable_weapons, flying_machine_bombs_let_flying_machines_attack_ground) {
    renwFixture_t fix;
    edict_t *gyro, *later, *theirs, *foot, *farm, *air;

    renw_begin(&fix);
    gyro = renw_unit(0, ID_HGYR, 0, 0);
    theirs = renw_unit(1, ID_HGYR, 0, 300);
    foot = renw_unit(1, ID_HFOO, 300, 0);
    farm = renw_unit(1, ID_HHOU, 600, 0);
    air = renw_unit(1, ID_HGRY, 300, 300);
    T_ASSERT(gyro && theirs && foot && farm && air);
    if (gyro && theirs && foot && farm && air) {
        T_EQ(gyro->unit_state->attack2.type, ATK_SIEGE);
        T_ASSERT(S_AttackCanTarget(gyro, air));
        T_ASSERT(!S_AttackCanTarget(gyro, foot));
        T_ASSERT(!S_AttackCanTarget(gyro, farm));
        T_ASSERT(!S_UnitAttackSlotEnabled(gyro, 1));

        G_SetPlayerTechResearched(&game.clients[0], ID_RHGB, 1);
        T_ASSERT(S_UnitAttackSlotEnabled(gyro, 0));
        T_ASSERT(S_UnitAttackSlotEnabled(gyro, 1));
        T_ASSERT(S_AttackCanTarget(gyro, foot));
        T_ASSERT(S_AttackCanTarget(gyro, farm));
        T_ASSERT(S_AttackWeapon(gyro, foot) == &gyro->unit_state->attack2);
        T_ASSERT(S_AttackWeapon(gyro, air) == &gyro->unit_state->attack1);
        T_ASSERT(G_FindNearestEnemy(gyro, 500.0f) != NULL);
        /* The other player has not researched it. */
        T_ASSERT(!S_UnitAttackSlotEnabled(theirs, 1));

        later = renw_unit(0, ID_HGYR, -300, 0);
        T_ASSERT(later != NULL);
        if (later) {
            T_ASSERT(S_AttackCanTarget(later, foot));
            T_ASSERT(S_AttackWeapon(later, foot) == &later->unit_state->attack2);
        }

        /* SetPlayerTechResearched lowering the level takes the bombs away again. */
        G_SetPlayerTechResearched(&game.clients[0], ID_RHGB, 0);
        T_ASSERT(!S_AttackCanTarget(gyro, foot));
        T_ASSERT(!S_UnitAttackSlotEnabled(gyro, 1));
        T_ASSERT(S_AttackCanTarget(gyro, air));
        if (later) T_ASSERT(!S_AttackCanTarget(later, foot));
    }
    renw_end(&fix);
}

/* Corrosive Breath: a Chimaera's splash attack 2 reaches buildings already; the research adds attack 1, siege on
 * structures, which then is the one chosen against a building. Ground units still take attack 2. */
TEST(wc3_upgrade_enable_weapons, corrosive_breath_gives_chimaeras_the_siege_attack_on_buildings) {
    renwFixture_t fix;
    edict_t *chim, *foot, *farm;

    renw_begin(&fix);
    chim = renw_unit(0, ID_ECHM, 0, 0);
    foot = renw_unit(1, ID_HFOO, 300, 0);
    farm = renw_unit(1, ID_HHOU, 0, 400);
    T_ASSERT(chim && foot && farm);
    if (chim && foot && farm) {
        T_ASSERT(!S_UnitAttackSlotEnabled(chim, 0));
        T_ASSERT(S_AttackWeapon(chim, farm) == &chim->unit_state->attack2);
        T_EQ(S_AttackWeapon(chim, farm)->type, ATK_MAGIC);

        G_SetPlayerTechResearched(&game.clients[0], ID_RECB, 1);
        T_ASSERT(S_UnitAttackSlotEnabled(chim, 0));
        T_ASSERT(S_UnitAttackSlotEnabled(chim, 1));
        T_ASSERT(S_AttackCanTarget(chim, farm));
        T_ASSERT(S_AttackWeapon(chim, farm) == &chim->unit_state->attack1);
        T_EQ(S_AttackWeapon(chim, farm)->type, ATK_SIEGE);
        T_FEQ(S_AttackWeapon(chim, farm)->range, 850.0f, 0.001f);
        T_ASSERT(S_AttackWeapon(chim, foot) == &chim->unit_state->attack2);
    }
    renw_end(&fix);
}

/* The value is the new mask, not bits added to the old one: Impaling Bolt's 2 moves the Glaive Thrower from attack 1
 * to attack 2 (the row with "tree"), and the non-stock 1 takes attack 2 from a unit authored with both. */
TEST(wc3_upgrade_enable_weapons, the_researched_mask_replaces_the_units_own) {
    renwFixture_t fix;
    edict_t *glaive, *both, *foot, *air;

    renw_begin(&fix);
    glaive = renw_unit(0, ID_EBAL, 0, 0);
    both = renw_unit(0, ID_HGRY, 0, 300);
    foot = renw_unit(1, ID_HFOO, 600, 0);
    air = renw_unit(1, ID_HGRY, 600, 300);
    T_ASSERT(glaive && both && foot && air);
    if (glaive && both && foot && air) {
        edict_t *tree = G_Spawn();
        tree->class_id = MAKEFOURCC('L','T','l','t'), tree->targtype = TARG_TREE;
        G_AddDestructable(tree);
        tree->health.value = tree->health.max_value = 50;
        T_ASSERT(S_AttackWeapon(glaive, foot) == &glaive->unit_state->attack1);
        T_ASSERT(!S_AttackCanTarget(glaive, tree) && !S_AttackCanTarget(foot, tree)); /* #3008 */
        G_SetPlayerTechResearched(&game.clients[0], ID_REPB, 1);
        T_ASSERT(S_AttackCanTarget(glaive, tree));
        T_ASSERT(S_AttackWeapon(glaive, tree) == &glaive->unit_state->attack2);
        T_ASSERT(!S_UnitAttackSlotEnabled(glaive, 0));
        T_ASSERT(S_UnitAttackSlotEnabled(glaive, 1));
        T_ASSERT(S_AttackCanTarget(glaive, foot));
        T_ASSERT(S_AttackWeapon(glaive, foot) == &glaive->unit_state->attack2);

        T_ASSERT(S_AttackCanTarget(both, air));
        G_SetPlayerTechResearched(&game.clients[0], ID_RNW1, 1);
        T_ASSERT(S_UnitAttackSlotEnabled(both, 0));
        T_ASSERT(!S_UnitAttackSlotEnabled(both, 1));
        T_ASSERT(!S_AttackCanTarget(both, air));
        T_ASSERT(S_AttackCanTarget(both, foot));
        G_SetPlayerTechResearched(&game.clients[0], ID_RNW1, 0);
        T_ASSERT(S_AttackCanTarget(both, air));
    }
    renw_end(&fix);
}

/* The mask is the unit's own state: a saved game brings it back, a unit that changes hands takes the new owner's
 * research, and a unit that becomes another type does not keep a mask its new type never researched. */
TEST(wc3_upgrade_enable_weapons, the_mask_follows_the_unit_through_save_capture_and_morph) {
    renwFixture_t fix;
    cstring_t filename = Test_TempPath("wc3-upgrade-enable-weapons-save-test.bin");
    edict_t *gyro, *foot;
    uint32_t number;

    renw_begin(&fix);
    gyro = renw_unit(0, ID_HGYR, 0, 0);
    foot = renw_unit(1, ID_HFOO, 300, 0);
    T_ASSERT(gyro && foot);
    if (gyro && foot) {
        number = gyro->s.number;
        G_SetPlayerTechResearched(&game.clients[0], ID_RHGB, 1);
        T_ASSERT(S_AttackCanTarget(gyro, foot));
        T_ASSERT(WriteGame(filename));
        gyro->unit_state->weaps_on = 0;
        T_ASSERT(ReadGame(filename));
        remove(filename);
        gyro = &globals.edicts[number];
        foot = NULL;
        FILTER_EDICTS(ent, ent->inuse && ent->class_id == ID_HFOO) foot = ent;
        T_ASSERT(gyro->inuse && gyro->class_id == ID_HGYR && foot);
        if (gyro->inuse && gyro->class_id == ID_HGYR && foot) {
            T_ASSERT(S_UnitAttackSlotEnabled(gyro, 1));
            T_ASSERT(S_AttackCanTarget(gyro, foot));

            /* Player 1 has no bombs: the captured machine loses them, and gets them back with its first owner. */
            G_SetUnitPlayer(gyro, 1);
            T_ASSERT(!S_UnitAttackSlotEnabled(gyro, 1));
            G_SetUnitPlayer(gyro, 0);
            T_ASSERT(S_UnitAttackSlotEnabled(gyro, 1));

            T_ASSERT(G_TransformUnitType(gyro, ID_HFOO));
            T_ASSERT(S_UnitAttackSlotEnabled(gyro, 0));
            T_ASSERT(!S_UnitAttackSlotEnabled(gyro, 1));
        }
    }
    renw_end(&fix);
}
#endif
