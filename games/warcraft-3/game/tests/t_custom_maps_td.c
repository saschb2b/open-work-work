#ifdef BZ_TESTS
/* Regression tests for tower defense maps (Legion TD, Wintermaul, Element TD, GREEN TD): towers, creeps, kings and
 * the waves between them. See the tower defense section of docs/games/warcraft-3/custom-map-compatibility.md.
 * No test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include <string.h>
#include <stdio.h>

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
bool run_test_jass(cstring_t source);

/* Legion TD's King authors targs1 "enemies" and its creeps "enemies,vulnerable": no ground, air or structure. A
 * target list that names no type admits every unit type (the rule spells already follow), so leaked creeps and the
 * King fight. The engine read such a list as "attacks nothing": creeps stood at the King for good and the level never
 * ended. A list that says "none" still attacks nothing. */
TEST(wc3_custom_maps, weapon_targets_without_a_type_attack_every_unit_type) {
    static char const weapons[] =
        "ID;PWXL;N;EBB;Y4;X8\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
        "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"rangeN1\"\nC;Y1;X7;K\"acquire\"\nC;Y1;X8;K\"dice1\"\n"
        "C;Y2;X1;K\"hbar\"\nC;Y2;X2;K1\nC;Y2;X3;K\"enemies\"\nC;Y2;X4;K\"hero\"\nC;Y2;X5;K\"missile\"\n"
        "C;Y2;X6;K715\nC;Y2;X7;K750\nC;Y2;X8;K1\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"enemies,vulnerable\"\nC;Y3;X4;K\"pierce\"\nC;Y3;X5;K\"normal\"\n"
        "C;Y3;X6;K90\nC;Y3;X7;K600\nC;Y3;X8;K1\n"
        "C;Y4;X1;K\"hpea\"\nC;Y4;X2;K1\nC;Y4;X3;K\"none\"\nC;Y4;X4;K\"normal\"\nC;Y4;X5;K\"normal\"\n"
        "C;Y4;X6;K90\nC;Y4;X7;K600\nC;Y4;X8;K1\nE\n";
    static char const data[] =
        "ID;PWXL;N;EBB;Y4;X3\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
        "C;Y2;X1;K\"hbar\"\nC;Y2;X2;K\"structure\"\nC;Y2;X3;K\"_\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\n"
        "C;Y4;X1;K\"hpea\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\nE\n";
    slkTestData_t *rows = parse_slk_string(weapons), *data_rows = parse_slk_string(data), *old_rows, *old_data;
    edict_t *king = NULL, *creep = NULL, *idle = NULL;
    bool ok;

    reset_entities(); setup_test_world();
    old_rows = G_SetSLKRows("UnitWeapons", rows);
    old_data = G_SetSLKRows("UnitData", data_rows);
    ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call CreateUnit(Player(0), 'hbar', 0.0, 0.0, 270.0)\n"
        "    call CreateUnit(Player(1), 'hfoo', 300.0, 0.0, 270.0)\n"
        "    call CreateUnit(Player(1), 'hpea', 0.0, 300.0, 270.0)\n"
        "endfunction\n");
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','b','a','r')) king = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) creep = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) idle = ent;
    T_ASSERT(ok);
    T_ASSERT(king && creep && idle);
    if (king && creep && idle) {
        T_ASSERT(S_AttackCanTarget(king, creep));
        T_ASSERT(S_AttackCanTarget(creep, king));
        T_ASSERT(G_FindNearestEnemy(king, 750.0f) == creep);
        T_ASSERT(S_OrderAttack(creep, king));
        T_ASSERT(creep->goalentity == king);
        T_ASSERT(!S_AttackCanTarget(idle, king));
        T_ASSERT(!S_AttackCanTarget(idle, creep));
    }
    G_SetSLKRows("UnitWeapons", old_rows);
    G_SetSLKRows("UnitData", old_data);
    free_slk_rows(data_rows);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

#endif
