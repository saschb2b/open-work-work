#ifdef BZ_TESTS

/* A unit chasing a target beyond its weapon's reach had no autocast turn: ai_attack_walk gave the chase only the
 * computer's spells (S_TryUnitAICast), so a player's Priest walked up and swung before she healed anyone. In 1.29.2 a
 * Priest ordered to attack a footman 1000 away healed a wounded Peasant beside her on the first tick of the order,
 * before she moved, and took up the chase after the cast (spell-cast-phases.md, autocast.md). */

#include "test.h"
#include "../skills/s_skills.h"

#define ACC_HEAL MAKEFOURCC('A', 'h', 'e', 'a')
#define ACC_HEALED 37.0f // hit points; the fixture's Heal amount, not the stock 25, so no constant can pass for it
#define ACC_HURT 100.0f // hit points; what the wounded ally is left with
#define ACC_LIFE 5000.0f // hit points; nobody dies of the Priest's 10-damage swings while the test runs
#define ACC_ENEMY 600.0f // world x; the target, 500 beyond the Priest's 100 melee reach: about 2 s of chase
#define ACC_ALLY -80.0f // world x; the wounded ally, behind the Priest and inside Heal's 250 range when she sets out
#define ACC_LIMIT 60 // frames; the bound of the wait for the first swing, above the 2 s chase and a cast

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Heal as 1.29.2's AbilityData.slk has it (targets, cost, cooldown, range, buff), except its amount. */
static char const acc_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X4;K5\nC;X5;K1\nC;X6;K250\nC;X7;K37\nC;X9;K0\nC;X10;K0\nC;X11;K\"Bhea\"\n"
    "E\n";

static UnitAbilities_t const acc_priest = { .abilList = "Ahea" };
static UnitWeapons_t const acc_weapons = { .attacksEnabled = 1 }; /* Attack 1 only */

/* A live ground unit on the ordinary thinker; `armed` gives it a melee weapon, the others do not hit back. */
static edict_t *acc_unit(float x, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ACC_LIFE;
    unit->mana.value = unit->mana.max_value = 500;
    unit->runtime.acquisition_range = 0.0f; /* nobody acquires anyone: only the order fights */
    if (armed) unit->data.UnitWeapons = &acc_weapons, unit->data.UnitAbilities = &acc_priest;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_MAGIC : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* autocast finds units through the area grid */
    unit->stand(unit);
    return unit;
}

static void acc_run(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

/* A Priest with Heal on autocast, ordered to attack an enemy beyond her weapon's reach, heals the wounded ally
 * behind her during the chase, before her first swing, and keeps her target and her attack. */
TEST(wc3_autocast_chase, a_chasing_priest_heals_before_her_first_swing) {
    slkTestData_t *rows = parse_slk_string(acc_abilities), *old;
    edict_t *priest, *ally, *enemy;
    uint32_t frames = 0;

    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    old = G_SetSLKRows("AbilityData", rows);
    priest = acc_unit(0, 0, true), ally = acc_unit(ACC_ALLY, 0, false), enemy = acc_unit(ACC_ENEMY, 1, false);
    ally->health.value = ACC_HURT;
    T_ASSERT(G_SetUnitAutocast(priest, ACC_HEAL, true));
    T_ASSERT(S_OrderAttack(priest, enemy));
    while (ally->health.value < ACC_HURT + ACC_HEALED - 0.001f && enemy->health.value >= ACC_LIFE && frames < ACC_LIMIT)
        acc_run(), frames++;
    T_ASSERT(ally->health.value >= ACC_HURT + ACC_HEALED - 0.001f);
    T_FEQ(enemy->health.value, ACC_LIFE, 0.001f);
    T_ASSERT(priest->goalentity == enemy);
    T_ASSERT(priest->currentmove && priest->currentmove->proc == CAbilityAttack);
    while (enemy->health.value >= ACC_LIFE && frames < ACC_LIMIT) acc_run(), frames++;
    T_ASSERT(enemy->health.value < ACC_LIFE);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
