#ifdef BZ_TESTS

/* When a computer's or a creep's unit switches a toggle on by itself (#581). 1.29.2, measured with
 * tools/parity/probes/ai-cast-left-out-2.j:
 * - Defend (two creep Footmen with it researched): against two Riflemen, "defend" at the first shot, 0.5 s into the
 *   fight, and on for the rest of the 25 s (retail re-issued "undefend" and "defend" at the same instant a few
 *   times); against two Footmen never. A Rifleman's attack is Piercing, a Footman's Normal.
 * - Immolation (a creep Demon Hunter): lit as three or six Footmen reached him, never beside one or two in 15-20 s.
 * Each test puts the unit into a fight through the ordinary thinkers and runs simulation frames. */

#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../skills/s_immolation.h"

#define ATG(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ATG_DEFEND ATG('A', 'd', 'e', 'f')
#define ATG_FOE 1 // player slot; the human enemy
#define ATG_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks while a test runs
#define ATG_MANA 500.0f // mana; enough for Immolation's 25 and its drain over a test
#define ATG_FIGHT 40 // frames; 4 s, past retail's 0.5 s and the engine's 300 ms cast turns

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Defend and Immolation as 1.29.2's AbilityData.slk has them at rank 1 (Defend: no cost, DataA the share of
 * Piercing damage taken; Immolation: 25 mana, Area 160, DataA the drain per second, DataB the burn). */
static char const atg_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\n"
    "C;X1;Y2;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nC;X4;K0\nC;X6;K0.5\n"
    "C;X1;Y3;K\"AEim\"\nC;X2;K\"AEim\"\nC;X3;K1\nC;X4;K25\nC;X5;K160\nC;X6;K10\nC;X7;K7\n"
    "E\n";

static char const atg_profile[] =
    "[Adef]\nOrder=defend\nUnorder=undefend\n"
    "[AEim]\nOrder=immolation\nUnorder=unimmolation\n";

static UnitWeapons_t const atg_weapons = { .attacksEnabled = 1 };

typedef struct { slkTestData_t *rows, *old; } atgWorld_t;

static atgWorld_t atg_begin(void) {
    atgWorld_t w = { parse_slk_string(atg_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ATG_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(atg_profile));
    return w;
}

static void atg_end(atgWorld_t w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live armed ground unit on the ordinary thinker whose melee attack is of `type`. */
static edict_t *atg_unit(float x, float y, uint32_t player, attackType_t type) {
    edict_t *unit = alloc_test_unit(ATG('h', 'f', 'o', 'o'), x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ATG_LIFE;
    unit->mana.value = unit->mana.max_value = ATG_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &atg_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = type, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A unit of `player` with the toggles of `list` at the origin fighting `foes` enemies whose attack is of `type`,
 * standing 90 away, run ATG_FIGHT frames. Returns the unit; the first enemy in `foe`. */
static edict_t *atg_fight(UnitAbilities_t const *list, uint32_t player, uint32_t foes, attackType_t type, edict_t **foe) {
    edict_t *unit = atg_unit(0, 0, player, ATK_NORMAL);
    unit->data.UnitAbilities = list;
    G_InitUnitState(unit);
    if (player == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(unit);
    FOR_LOOP(i, foes) {
        edict_t *one = atg_unit(90, 50.0f * (float)i - 25.0f * (float)(foes - 1), ATG_FOE, type);
        if (!i) *foe = one;
    }
    FOR_LOOP(i, ATG_FIGHT) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return unit;
}

static UnitAbilities_t const atg_defend = { .abilList = "Adef" };
static UnitAbilities_t const atg_immolation = { .abilList = "AEim" };

/* Shot at with Piercing attacks, the creep Footman switches Defend on and fights on. */
TEST(wc3_ai_cast_toggle, defend_against_a_piercing_attacker) {
    atgWorld_t w = atg_begin();
    edict_t *foe, *footman = atg_fight(&atg_defend, PLAYER_NEUTRAL_AGGRESSIVE, 1, ATK_PIERCE, &foe);
    T_ASSERT(G_UnitStatusLevel(footman, ATG_DEFEND));
    T_EQ(G_GetIssuedOrderId(footman), G_OrderId("defend"));
    T_ASSERT(S_UnitAttackTarget(footman) == foe);
    atg_end(w);
}

/* Against Normal attacks Defend stays off. */
TEST(wc3_ai_cast_toggle, no_defend_against_a_normal_attacker) {
    atgWorld_t w = atg_begin();
    edict_t *foe, *footman = atg_fight(&atg_defend, PLAYER_NEUTRAL_AGGRESSIVE, 2, ATK_NORMAL, &foe);
    T_ASSERT(!G_UnitStatusLevel(footman, ATG_DEFEND));
    T_ASSERT(S_UnitAttackTarget(footman));
    atg_end(w);
}

/* A human player's Footman is left to the player. */
TEST(wc3_ai_cast_toggle, human_players_footman_does_not_defend) {
    atgWorld_t w = atg_begin();
    edict_t *foe, *footman;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    footman = atg_fight(&atg_defend, 0, 1, ATK_PIERCE, &foe);
    T_ASSERT(!G_UnitStatusLevel(footman, ATG_DEFEND));
    atg_end(w);
}

/* Two enemies beside him: no Immolation, and his mana stays. */
TEST(wc3_ai_cast_toggle, no_immolation_beside_two_enemies) {
    atgWorld_t w = atg_begin();
    edict_t *foe, *unit = atg_fight(&atg_immolation, PLAYER_NEUTRAL_AGGRESSIVE, 2, ATK_NORMAL, &foe);
    T_ASSERT(!S_ImmolationStatus(unit, false));
    T_EQ(unit->mana.value, ATG_MANA);
    atg_end(w);
}

/* Three enemies beside him: Immolation goes on with its order, and he fights on. */
TEST(wc3_ai_cast_toggle, immolation_beside_three_enemies) {
    atgWorld_t w = atg_begin();
    edict_t *foe, *unit = atg_fight(&atg_immolation, PLAYER_NEUTRAL_AGGRESSIVE, 3, ATK_NORMAL, &foe);
    T_ASSERT(S_ImmolationStatus(unit, false));
    T_EQ(G_GetIssuedOrderId(unit), G_OrderId("immolation"));
    T_ASSERT(S_UnitAttackTarget(unit));
    atg_end(w);
}

#endif
