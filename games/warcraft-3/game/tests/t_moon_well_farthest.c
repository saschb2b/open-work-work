#ifdef BZ_TESTS

/* A Moon Well's Replenish serves the farthest unit in reach that needs it (#1794). 1.29.2, moon-well-target.j: with
 * a Footman at 100/420 life and a Banshee at 0 mana around a well of 100 mana, the well spent itself on the farther
 * of the two in every layout (Footman 316 / Banshee 208, 325 / 188, 409 / 144: the Footman; 232 / 270: the
 * Banshee). The engine served the nearer one. */

#include "test.h"
#include "../skills/s_skills.h"

#define MWF_AMBT MAKEFOURCC('A', 'm', 'b', 't')

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Ambt as 1.29.2's row is shaped: 1 well mana a mana point, 0.5 a life point, DataC 10 the well's floor, Area 400. */
static char const mwf_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Area1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\n"
    "C;X1;Y2;K\"Ambt\"\nC;X2;K\"Ambt\"\nC;X3;K1\nC;X4;K\"air,ground,invu,vuln,friend,organic\"\nC;X5;K400\n"
    "C;X6;K99999\nC;X7;K1\nC;X8;K0.5\nC;X9;K10\n"
    "E\n";

static UnitAbilities_t const mwf_well_spells = { .abilList = "Ambt" };
static UnitBalance_t const mwf_no_regen = { .healthRegenType = "none" };

static edict_t *mwf_unit(uint32_t class_id, float x, float life, float max_life, float mana, float max_mana) {
    edict_t *u = alloc_test_unit(class_id, x, 0);
    u->s.player = 0; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND;
    u->health.max_value = max_life; u->health.value = life;
    u->mana.max_value = max_mana; u->mana.value = mana;
    u->data.UnitBalance = (UnitBalance_t *)&mwf_no_regen;
    u->collision = 31.0f; /* a Footman's and a Banshee's, as 1.29.2's data has them */
    gi.LinkEntity(u);
    return u;
}

/* One well and the two units at the given distances; returns which got the well's mana: 'f', 'b' or 0. */
static char mwf_serve(float foot_at, float bans_at) {
    slkTestData_t *rows = parse_slk_string(mwf_abilities), *old;
    char served = 0;
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *well = mwf_unit(MAKEFOURCC('e', 'm', 'o', 'w'), 0, 600, 600, 100, 100);
    edict_t *foot = mwf_unit(MAKEFOURCC('h', 'f', 'o', 'o'), foot_at, 100, 420, 0, 0);
    edict_t *bans = mwf_unit(MAKEFOURCC('u', 'b', 'a', 'n'), -bans_at, 300, 300, 0, 250);
    well->data.UnitAbilities = &mwf_well_spells;
    well->stand = unit_stand; unit_stand(well);
    T_ASSERT(G_SetUnitAutocast(well, MWF_AMBT, true));
    {
        abilityitem_t item = S_AbilityItem(MWF_AMBT);
        abilityCall_t call = MAKE(abilityCall_t, .item = &item);
        T_ASSERT(S_AbilityMessage(well, A_AUTOCAST_ACQUIRE, &call));
    }
    FOR_LOOP(i, 10) { level.time += FRAMETIME; G_RunEntities(); }
    served = foot->health.value > 100.0f ? 'f' : bans->mana.value > 0.0f ? 'b' : 0;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    return served;
}

TEST(wc3_moon_well_farthest, serves_the_farther_unit_in_need) {
    T_EQ(mwf_serve(316, 208), 'f');
    T_EQ(mwf_serve(325, 188), 'f');
    T_EQ(mwf_serve(232, 270), 'b');
}

/* The 409 of 1.29.2's third layout is beyond the stock Area 400 from the centre; the Footman's collision (31)
 * reaches into it, and the well served it. */
TEST(wc3_moon_well_farthest, a_unit_whose_body_reaches_the_area_is_served) {
    T_EQ(mwf_serve(409, 144), 'f');
}
#endif
