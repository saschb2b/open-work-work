#ifdef BZ_TESTS

/* How many enemies an area spell of a computer's or a creep's unit waits for (#674). 1.29.2, measured with
 * tools/parity/probes/ai-cast-thresholds.j: a creep Tauren Chieftain never stomped one or two Footmen in 40 s and
 * stomped three, four and five at once; a creep Blood Mage's Flame Strike went on two and not on one. Each test puts
 * the caster into a fight through the ordinary thinkers and runs simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define AAC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AAC_STOMP AAC('A', 'O', 'w', 's')
#define AAC_FIRE AAC('A', 'H', 'f', 's')
#define AAC_BOT 2 // player slot; the computer player whose AI script runs
#define AAC_FOE 1 // player slot; the human enemy of every caster
#define AAC_MANA 500.0f // mana; every caster's pool
#define AAC_STOMP_COST 73.0f // mana; the fixture's War Stomp, not the stock 90
#define AAC_FIRE_COST 131.0f // mana; the fixture's Flame Strike, not the stock 135
#define AAC_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks while a test runs
#define AAC_FIGHT 64 // frames; 6.4 s, the probe's stomp came 0.9 s into the fight

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* War Stomp and Flame Strike as 1.29.2's AbilityData.slk has them at rank 1, except the costs. */
static char const aac_abilities[] =
    "ID;PWXL;N;E\nB;X15;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"Dur1\"\nC;X12;K\"HeroDur1\"\n"
    "C;X13;K\"BuffID1\"\nC;X14;K\"Cast1\"\nC;X15;K\"DataD1\"\n"
    "C;X1;Y2;K\"AOws\"\nC;X2;K\"AOws\"\nC;X3;K\"ground,organic\"\n"
    "C;X4;K73\nC;X5;K6\nC;X6;K\"-\"\nC;X7;K250\nC;X8;K30\nC;X11;K3\nC;X12;K2\nC;X13;K\"BPSE\"\nC;X14;K0\n"
    "C;X1;Y3;K\"AHfs\"\nC;X2;K\"AHfs\"\nC;X3;K\"ground,enemy,neutral,friend,structure,self,tree,debris\"\n"
    "C;X4;K131\nC;X5;K10\nC;X6;K800\nC;X7;K200\nC;X8;K15\nC;X9;K0.33\nC;X10;K4\nC;X11;K9\nC;X12;K2.67\n"
    "C;X13;K\"BHfs\"\nC;X14;K1.33\nC;X15;K1\n"
    "E\n";

static UnitWeapons_t const aac_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const aac_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } aacWorld_t;

/* Player AAC_BOT is a computer whose AI script runs; AAC_FOE and player 0 are humans. */
static aacWorld_t aac_begin(void) {
    aacWorld_t w = { parse_slk_string(aac_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[AAC_FOE].playerType = kPlayerTypeHuman;
    info->players[AAC_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[AAC_BOT].ps.number = AAC_BOT;
    T_ASSERT(G_BotStart(&game.clients[AAC_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void aac_end(aacWorld_t w) {
    G_BotStop(AAC_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *aac_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AAC_LIFE;
    unit->mana.value = unit->mana.max_value = AAC_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &aac_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A creep hero at the origin that has learned `code`, and `foes` armed enemy Footmen around it, all inside 150. */
static edict_t *aac_scene(uint32_t class_id, uint32_t code, uint32_t foes) {
    edict_t *hero = aac_unit(class_id, 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true);
    hero->data.UnitBalance = &aac_stats;
    unit_learnability(hero, code);
    G_CreepGuardInit(hero);
    FOR_LOOP(i, foes) aac_unit(AAC('h', 'f', 'o', 'o'), 90.0f, -90.0f + 70.0f * (float)i, AAC_FOE, true);
    return hero;
}

/* Runs until `unit`'s mana has dropped below AAC_MANA, AAC_FIGHT frames at most: the proof of a cast. */
static bool aac_spent(edict_t *unit) {
    FOR_LOOP(i, AAC_FIGHT) {
        if (unit->mana.value < AAC_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return unit->mana.value < AAC_MANA - 0.5f;
}

/* A creep Tauren Chieftain fighting two Footmen does not stomp. */
TEST(wc3_ai_cast_area_count, war_stomp_waits_while_two_enemies_stand_in_it) {
    aacWorld_t w = aac_begin();
    edict_t *chief = aac_scene(AAC('O', 't', 'c', 'h'), AAC_STOMP, 2);
    T_ASSERT(!aac_spent(chief));
    aac_end(w);
}

/* Three Footmen: he stomps. */
TEST(wc3_ai_cast_area_count, war_stomp_goes_on_three_enemies) {
    aacWorld_t w = aac_begin();
    edict_t *chief = aac_scene(AAC('O', 't', 'c', 'h'), AAC_STOMP, 3);
    T_ASSERT(aac_spent(chief));
    T_FEQ(chief->mana.value, AAC_MANA - AAC_STOMP_COST, 0.5f);
    aac_end(w);
}

/* A creep Blood Mage fighting two Footmen still casts Flame Strike on them. */
TEST(wc3_ai_cast_area_count, flame_strike_goes_on_two_enemies) {
    aacWorld_t w = aac_begin();
    edict_t *mage = aac_scene(AAC('H', 'b', 'l', 'm'), AAC_FIRE, 2);
    T_ASSERT(aac_spent(mage));
    T_FEQ(mage->mana.value, AAC_MANA - AAC_FIRE_COST, 0.5f);
    aac_end(w);
}

#endif
