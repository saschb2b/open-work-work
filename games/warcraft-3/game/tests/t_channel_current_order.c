#ifdef BZ_TESTS

/* A channelling unit's current order is its channel's (issue #1361). Retail 1.29.2 (hero probe,
 * build/retail/heroprobe.py human): three Archmages ordered to Blizzard by IssuePointOrder still read
 * GetUnitCurrentOrder "blizzard" 3 s later, in the middle of the channel, standing, moving and attacking before the
 * order alike; Earthquake, Big Bad Voodoo and Death and Decay the same. The engine read 0 from the channel's start. */

#include "test.h"
#include "../skills/s_skills.h"

#define CCO_START 1000u // milliseconds; level.time when every test orders
#define CCO_LIFE 1000.0f // hit points; every unit's, far above the waves' damage
#define CCO_POINT 0.3f // seconds; the Archmage's castpt, so the channel begins on a later frame than the order
#define CCO_FRAMES 30u // frames; 3 s, inside Blizzard's six 1 s waves, when the probe read the order
#define CCO_AFTER 50u // frames; 5 s more, past the sixth wave

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Blizzard as 1.29.2's AbilityData row has it: six waves 1 s apart (DataA, Cast), 30 damage, 200 area. */
static char const cco_abilities[] =
    "ID;PWXL;N;E\nB;X16;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cast1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"DataE1\"\n"
    "C;X13;K\"DataF1\"\nC;X14;K\"EfctID1\"\nC;X15;K\"BuffID1\"\nC;X16;K\"Rng1\"\n"
    "C;X1;Y2;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K200\nC;X8;K6\nC;X9;K30\nC;X10;K6\nC;X11;K0.5\nC;X12;K0\nC;X13;K150\n"
    "C;X14;K\"XHbz\"\nC;X15;K\"BHbd,BHbz\"\nC;X16;K800\n"
    "E\n";
static char const cco_profile[] = "[AHbz]\nOrder=blizzard\n";
static UnitAbilities_t const cco_spells = { .abilList = "AHbz" };

static edict_t *cco_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = CCO_LIFE;
    ent->mana.value = ent->mana.max_value = 1000;
    ent->stand = unit_stand; unit_stand(ent);
    return ent;
}

/* Ordered by script at an enemy 300 away, the Blizzard channels and its order stays current 3 s in; when the waves
 * run out the order ends. */
TEST(wc3_channel_current_order, a_blizzard_keeps_its_order_while_it_channels) {
    slkTestData_t *rows = parse_slk_string(cco_abilities), *old;
    edict_t *caster, *enemy;
    UnitData_t data;

    reset_entities(); setup_test_world(); level.time = CCO_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(cco_profile));
    caster = cco_unit(0, 0), enemy = cco_unit(1, 300);
    caster->data.UnitAbilities = &cco_spells;
    data = *caster->data.UnitData, data.castPoint = CCO_POINT, caster->data.UnitData = &data;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','b','z'), .level = 1);
    T_ASSERT(unit_issueorder(caster, "blizzard", &enemy->s.origin2));
    FOR_LOOP(i, CCO_FRAMES) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    T_ASSERT(enemy->health.value < CCO_LIFE);
    T_ASSERT(S_SpellIsChanneling(caster));
    T_EQ(G_GetCurrentOrderId(caster), G_OrderId("blizzard"));
    FOR_LOOP(i, CCO_AFTER) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    T_ASSERT(!S_SpellIsChanneling(caster));
    T_EQ(G_GetCurrentOrderId(caster), 0u); /* run out, the order is done */
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
