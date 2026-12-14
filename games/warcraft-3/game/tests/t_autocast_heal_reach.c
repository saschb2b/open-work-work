#ifdef BZ_TESTS

/* Autocast Heal goes to a wounded friend beyond its cast range (#1697). 1.29.2, unit-autocast-idle.j rows `heal`: a
 * Priest (Heal range 250) healed Footman A, 150 away, until it was full, then walked to Footman B, 400 away, and
 * healed it at 8.7 s and every 1.5 s after. The engine searched only the cast range and left B wounded. */

#include "test.h"
#include "../skills/s_skills.h"

#define AHR(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AHR_HEAL AHR('A', 'h', 'e', 'a')
#define AHR_ACQUIRE 600.0f // world units; the Priest's UnitWeapons acquire, as 1.29.2 has it
#define AHR_MANA 500.0f // mana; enough for every cast here

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Heal with the issue's 250 cast range; DataA 25 life per cast. */
static char const ahr_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K5\nC;X6;K1\nC;X7;K250\nC;X8;K0\nC;X9;K0\nC;X10;K\"Bhea\"\nC;X11;K25\n"
    "E\n";

static UnitAbilities_t const ahr_priest = { .abilList = "Ahea", .defaultActiveAbility = AHR_HEAL };
static UnitWeapons_t const ahr_weapons = { .acquisitionRange = AHR_ACQUIRE };

/* A live unit of player 0 on the ordinary thinker at `x`, with `life` of 420; the Priest has no attack. */
static edict_t *ahr_unit(float x, float life, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(AHR('h', 'f', 'o', 'o'), x, 0);
    unit->spawn_time = G_Time();
    unit->s.player = 0; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->unitinfo.MoveSpeed = 270.0f; unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = 420.0f; unit->health.value = life;
    unit->mana.value = unit->mana.max_value = AHR_MANA;
    unit->runtime.acquisition_range = AHR_ACQUIRE;
    unit->data.UnitWeapons = (UnitWeapons_t *)&ahr_weapons;
    if (abilities) unit->data.UnitAbilities = abilities, unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    if (abilities) G_ApplyDefaultAutocast(unit);
    unit->stand(unit);
    return unit;
}

static void ahr_run(uint32_t ms) {
    for (uint32_t end = level.time + ms; level.time < end;) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

/* With no wounded friend inside 250, the Priest goes to the one 400 away and heals it. */
TEST(wc3_autocast_heal_reach, heals_a_wounded_friend_beyond_its_cast_range) {
    slkTestData_t *abils = parse_slk_string(ahr_abilities), *old;
    reset_entities(); setup_test_world(); level.time = 20000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", abils);
    edict_t *priest = ahr_unit(0, 420.0f, &ahr_priest), *far = ahr_unit(400, 100.0f, NULL);
    T_ASSERT(G_UnitAutocastIsOn(priest, AHR_HEAL));
    ahr_run(15000);
    T_ASSERT(far->health.value >= 125.0f);
    T_ASSERT(priest->mana.value < AHR_MANA);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(abils);
}

/* A friend beyond the Priest's acquire is still left alone: the search reaches the acquire, not further. */
TEST(wc3_autocast_heal_reach, leaves_a_friend_beyond_its_acquire) {
    slkTestData_t *abils = parse_slk_string(ahr_abilities), *old;
    reset_entities(); setup_test_world(); level.time = 20000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", abils);
    edict_t *priest = ahr_unit(0, 420.0f, &ahr_priest), *far = ahr_unit(AHR_ACQUIRE + 100.0f, 100.0f, NULL);
    ahr_run(15000);
    T_ASSERT(far->health.value < 125.0f);
    T_FEQ(priest->mana.value, AHR_MANA, 0.01f);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(abils);
}
#endif
