#ifdef BZ_TESTS

/* When a computer's or a creep's Paladin raises Divine Shield (#677). 1.29.2, measured with
 * tools/parity/probes/ai-cast-thresholds.j (a creep Paladin, Divine Shield rank 3): at full life, 1.2 to 1.3 s into a
 * fight, against six Footmen and against one. Each test puts the Paladin beside an enemy through the ordinary thinkers
 * and runs simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define ADS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ADS_SHIELD ADS('A', 'H', 'd', 's')
#define ADS_FOE 1 // player slot; the human enemy the Paladin fights
#define ADS_MANA 500.0f // mana; every unit's pool
#define ADS_LIFE 5000.0f // hit points; every unit's maximum: a few 10-damage hits leave the Paladin near full life
#define ADS_COST 31.0f // mana; the fixture's Divine Shield, not the stock 25
#define ADS_FIGHT 30 // frames; 3 s, the probe's shield came 1.2 to 1.3 s into the fight

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Divine Shield as 1.29.2's AbilityData.slk has it at rank 1, except the cost. */
static char const ads_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K\"invu,vuln\"\n"
    "C;X4;K31\nC;X5;K35\nC;X6;K15\nC;X7;K15\nC;X8;K\"BHds\"\n"
    "E\n";

static UnitWeapons_t const ads_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ads_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } adsWorld_t;

static adsWorld_t ads_begin(void) {
    adsWorld_t w = { parse_slk_string(ads_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ADS_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void ads_end(adsWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *ads_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ADS_LIFE;
    unit->mana.value = unit->mana.max_value = ADS_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &ads_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A creep Paladin at full life at the origin with Divine Shield and, when `foe`, an armed enemy Footman beside him. */
static edict_t *ads_scene(bool foe) {
    edict_t *paladin = ads_unit(ADS('H', 'p', 'a', 'l'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true);
    paladin->data.UnitBalance = &ads_stats;
    unit_learnability(paladin, ADS_SHIELD);
    G_CreepGuardInit(paladin);
    if (foe) ads_unit(ADS('h', 'f', 'o', 'o'), 90, 0, ADS_FOE, true);
    return paladin;
}

/* Runs ADS_FIGHT frames or until the Paladin's mana drops: whether he cast. */
static bool ads_cast(edict_t *paladin) {
    FOR_LOOP(i, ADS_FIGHT) {
        if (paladin->mana.value < ADS_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return paladin->mana.value < ADS_MANA - 0.5f;
}

/* At full life the shield goes up as the fight starts, and he is invulnerable under it. */
TEST(wc3_ai_cast_divine_shield, shield_goes_up_at_full_life_as_the_fight_starts) {
    adsWorld_t w = ads_begin();
    edict_t *paladin = ads_scene(true);
    T_ASSERT(ads_cast(paladin));
    T_FEQ(paladin->mana.value, ADS_MANA - ADS_COST, 0.5f);
    T_ASSERT(paladin->health.value > ADS_LIFE * 0.95f);
    T_NOT_NULL(unit_findstatus(paladin, ADS('B', 'H', 'd', 's')));
    T_ASSERT(G_UnitHasFlag(paladin, UNIT_FLAG_INVULNERABLE));
    ads_end(w);
}

/* With no enemy near, no shield. */
TEST(wc3_ai_cast_divine_shield, no_shield_without_a_fight) {
    adsWorld_t w = ads_begin();
    edict_t *paladin = ads_scene(false);
    T_ASSERT(!ads_cast(paladin));
    ads_end(w);
}

#endif
