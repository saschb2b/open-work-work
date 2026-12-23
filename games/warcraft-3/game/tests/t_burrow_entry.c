#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* #3340: who may enter a Burrow, and by which order. In 1.29.2 a script's `board` is taken by any unit of the player and
 * lets in those whose type the Battle Stations allow, or everyone where there are none; a `smart` leads in only where
 * there are some. The last of two Battle Stations counts, and one with an empty type lets nobody in. Ours refused `board`,
 * went by the first Battle Stations and took an empty type for everyone's. */

#define BEN_FRAMES 60 // frames; 6 s, several times the walk to the Burrow

static char const ben_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"DataA1\"\nC;X6;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K120\nC;X5;K4\nC;X6;K\"\"\n"
    "C;X1;Y3;K\"Abtl\"\nC;X2;K\"Abtl\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K0\nC;X5;K0\nC;X6;K\"opeo\"\n"
    "C;X1;Y4;K\"A00P\"\nC;X2;K\"Abtl\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K0\nC;X5;K0\nC;X6;K\"hpea\"\n"
    "C;X1;Y5;K\"A00E\"\nC;X2;K\"Abtl\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K0\nC;X5;K0\nC;X6;K\"\"\n"
    "E\n";

typedef struct {
    cstring_t abilities, unit, order;
    bool aboard;
} benCase_t;

static edict_t *ben_actor(uint32_t type, float x, float collision) {
    edict_t *unit = alloc_test_unit(type, x, 0.0f);
    unit->svflags |= SVF_MONSTER, unit->s.player = 0, unit->stand = unit_stand, unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP, unit->collision = collision, unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 250.0f;
    unit->unitinfo.MoveSpeed = 270, unit->unitinfo.TurnSpeed = 1.0f;
    unit_stand(unit);
    gi.LinkEntity(unit);
    return unit;
}

/* Whether the unit, 300 from a Burrow with those abilities, is inside at the end. The order is taken in every case. */
static bool ben_enters(benCase_t const *row) {
    UnitAbilities_t const abilities = { .abilList = row->abilities };
    reset_entities();
    setup_test_world();
    edict_t *burrow = ben_actor(MAKEFOURCC('o','t','r','b'), 0.0f, 72.0f), *unit = ben_actor(FS_SLKKey(row->unit), 300.0f, 16.0f);
    burrow->data.UnitAbilities = &abilities;
    burrow->aiflags |= AI_IMMOBILE;
    T_ASSERT(unit_issuetargetorder(unit, row->order, burrow));
    FOR_LOOP(i, BEN_FRAMES) {
        if (S_CargoTransportForUnit(unit)) break;
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(S_CargoTransportForUnit(unit) || unit->s.origin2.x < 200.0f); /* one that stays outside walked up to it */
    return S_CargoTransportForUnit(unit) != NULL;
}

TEST(wc3_burrow_entry, the_last_battle_stations_say_who_enters) {
    static benCase_t const cases[] = {
        { "Abun,Abtl", "opeo", "board", true },
        { "Abun,Abtl", "hpea", "board", false },
        { "Abun,Abtl", "opeo", "smart", true },
        { "Abun", "opeo", "board", true },
        { "Abun", "hpea", "board", true },
        { "Abun", "opeo", "smart", false },
        { "Abun", "hpea", "smart", false },
        { "Abun,Abtl,A00P", "hpea", "smart", true },
        { "Abun,Abtl,A00P", "hpea", "board", true },
        { "Abun,Abtl,A00P", "opeo", "smart", false },
        { "Abun,Abtl,A00P", "opeo", "board", false },
        { "Abun,A00E", "opeo", "smart", false },
        { "Abun,A00E", "hpea", "smart", false },
    };
    slkTestData_t *rows = parse_slk_string(ben_slk), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t wrong = 0;
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        bool const aboard = ben_enters(cases + i);
        if (aboard == cases[i].aboard) continue;
        fprintf(stderr, "%s, %s, %s: aboard %d\n", cases[i].abilities, cases[i].unit, cases[i].order, aboard);
        wrong++;
    }
    T_EQ(wrong, 0u);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* An enemy's Burrow takes nobody, and `board` at a unit without a hold is no order. */
TEST(wc3_burrow_entry, a_board_order_needs_a_hold_of_no_enemy) {
    static UnitAbilities_t const hold = { .abilList = "Abun" };
    slkTestData_t *rows = parse_slk_string(ben_slk), *old = G_SetSLKRows("AbilityData", rows);
    reset_entities();
    setup_test_world();
    edict_t *burrow = ben_actor(MAKEFOURCC('o','t','r','b'), 0.0f, 72.0f), *unit = ben_actor(MAKEFOURCC('o','p','e','o'), 300.0f, 16.0f);
    burrow->aiflags |= AI_IMMOBILE;
    T_ASSERT(!unit_issuetargetorder(unit, "board", burrow));
    burrow->data.UnitAbilities = &hold;
    burrow->s.player = 1;
    T_ASSERT(!unit_issuetargetorder(unit, "board", burrow));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
