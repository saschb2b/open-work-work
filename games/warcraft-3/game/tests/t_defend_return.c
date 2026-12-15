#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

void reset_entities(void);
void setup_test_world(void);

/* Force the first roll so every run exercises both ends of the same Piercing arrow (#1939). */
TEST(wc3_defend_return, footman_returns_piercing_damage_to_an_archer_with_grace) {
    static UnitAbilities_t const abilities = { .abilList = "Aegr" };
    static char data[] = "ID;PWXL;N;EBB;Y3;X6\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataF1\"\nC;Y1;X6;K\"DataG1\"\n"
        "C;Y2;X1;K\"Adef\"\nC;Y2;X2;K\"Adef\"\nC;Y2;X3;K0.5\nC;Y2;X4;K1\nC;Y2;X5;K100\nC;Y2;X6;K0\n"
        "C;Y3;X1;K\"Aegr\"\nC;Y3;X2;K\"AIdd\"\nC;Y3;X3;K0.65\nE\n";
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(data);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    bool const loaded = game.constants.combatConstantsLoaded, deflect = game.constants.defendDeflection;
    game.constants.combatConstantsLoaded = true;
    game.constants.defendDeflection = true;
    memset(level.alliances, 0, sizeof(level.alliances));
    edict_t *archer = alloc_test_unit(MAKEFOURCC('e','a','r','c'), 0, 0);
    edict_t *foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300, 0);
    archer->s.player = 1;
    archer->health.max_value = archer->health.value = 100;
    archer->data.UnitAbilities = &abilities;
    archer->unit_state->defense_type = 1;
    archer->unit_state->attack1.type = ATK_PIERCE;
    foot->unit_state->attack1.type = ATK_NORMAL;
    unit_addstatus(foot, "Adef", 1);
    edict_t *arrow = G_Spawn();
    arrow->owner = archer;
    arrow->goalentity = foot;
    arrow->movetype = MOVETYPE_FLYMISSILE;
    G_InitMissile(arrow);
    arrow->missile->attack_type = ATK_PIERCE;
    arrow->missile->owner_spawn_time = archer->spawn_time;
    arrow->velocity = 100000.0f;
    arrow->damage = 16;
    arrow->s.origin = foot->s.origin;
    SV_Physics_Toss(arrow);
    T_ASSERT(arrow->inuse && arrow->goalentity == archer);
    T_ASSERT(arrow->owner == foot);
    SV_Physics_Toss(arrow);
    T_FEQ(100.0f - archer->health.value, 7.8f, 0.001f);
    game.constants.combatConstantsLoaded = loaded;
    game.constants.defendDeflection = deflect;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
