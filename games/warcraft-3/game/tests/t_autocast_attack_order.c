#ifdef BZ_TESTS

/* A unit attacking the unit its Attack or right-click order named casts no autocast between its swings (issue #736).
 * Measured in 1.29.2 with probe maps aq.j, aq2.j and aq3.j (docs/games/warcraft-3/autocast.md#on-an-attack-order):
 * a Sorceress, Banshee, Druid of the Talon, Shaman, Priest, Necromancer and Lich ordered by IssueTargetOrder
 * "attack" onto an enemy in reach attacked it for 12 s and cast none of Slow, Curse, Faerie Fire, Bloodlust, Inner
 * Fire, Heal, Raise Dead or Frost Armor; a right-click ("smart") did the same; the same units that acquired their
 * target by themselves, or attacked on attack-move or Patrol, cast them. A Priest chasing her ordered target still
 * healed (t_autocast_chase.c). The engine gave every attack the combat autocast turn. Each test orders through the
 * ordinary order path (G_IssueUnitTargetOrder, as a click and the natives do) and runs whole simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define AAO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AAO_HEAL AAO('A', 'h', 'e', 'a')
#define AAO_SLOW AAO('A', 's', 'l', 'o')
#define AAO_BSLO AAO('B', 's', 'l', 'o')
#define AAO_HURT 100.0f // hit points; a wounded ally, far below AAO_LIFE
#define AAO_LIFE 5000.0f // hit points; nothing dies of the 10-damage attacks while a test runs
#define AAO_MANA 500.0f // mana; every caster's, enough for many casts
#define AAO_FIGHT 40 // frames; two full 1.5 s weapon cooldowns
#define AAO_LONG 120 // frames; 12 s, the probes' scene

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Heal and Slow as 1.29.2's AbilityData.slk has them. */
static char const aao_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X4;K5\nC;X5;K1\nC;X6;K450\nC;X7;K25\nC;X9;K0\nC;X10;K0\nC;X11;K\"Bhea\"\n"
    "C;X1;Y3;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K\"air,ground,enemy\"\n"
    "C;X4;K50\nC;X5;K1\nC;X6;K700\nC;X7;K0.6\nC;X8;K0.25\nC;X9;K60\nC;X10;K10\nC;X11;K\"Bslo\"\n"
    "E\n";

static UnitAbilities_t const aao_priest = { .abilList = "Ahea" }, aao_sorceress = { .abilList = "Aslo" };
static UnitWeapons_t const aao_weapons = { .attacksEnabled = 1 }; /* Attack 1 only */

typedef struct { slkTestData_t *rows, *old; } aaoWorld_t;

static aaoWorld_t aao_begin(void) {
    aaoWorld_t w = { parse_slk_string(aao_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void aao_end(aaoWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker; WPN_NONE leaves it without an attack. */
static edict_t *aao_unit(float x, uint32_t player, weaponType_t weapon, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(AAO('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AAO_LIFE;
    unit->mana.value = unit->mana.max_value = AAO_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    if (weapon != WPN_NONE) unit->data.UnitWeapons = &aao_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = weapon == WPN_NONE ? ATK_NONE : ATK_MAGIC, .weapon = weapon, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = weapon == WPN_NORMAL ? 100.0f : 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 900.0f });
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

static void aao_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* A Priest with Heal on and a wounded ally beside her attacks an enemy in reach: on `order` ("attack", "smart") she
 * shoots it for 12 s and heals nobody; with no order (she acquires it) she heals. */
static void aao_priest_fights(cstring_t order) {
    aaoWorld_t w = aao_begin();
    edict_t *priest = aao_unit(0, 0, WPN_MISSILE, &aao_priest), *ally = aao_unit(-80, 0, WPN_NONE, NULL);
    edict_t *enemy = aao_unit(300, 1, WPN_NONE, NULL);
    T_ASSERT(G_SetUnitAutocast(priest, AAO_HEAL, true));
    ally->health.value = AAO_HURT;
    if (order) T_ASSERT(G_IssueUnitTargetOrder(priest, order, enemy, false, 0));
    aao_run(AAO_LONG);
    T_ASSERT(enemy->health.value < AAO_LIFE);
    T_EQ(priest->goalentity, enemy);
    if (order) {
        T_FEQ(priest->mana.value, AAO_MANA, 0.001f);
        T_ASSERT(ally->health.value < AAO_HURT + 25.0f); /* its own regeneration, never a heal */
    } else {
        T_ASSERT(priest->mana.value < AAO_MANA);
        T_ASSERT(ally->health.value >= AAO_HURT + 25.0f);
    }
    aao_end(w);
}

TEST(wc3_autocast_attack_order, priest_on_an_attack_order_heals_nobody) { aao_priest_fights("attack"); }
TEST(wc3_autocast_attack_order, priest_on_a_right_click_heals_nobody) { aao_priest_fights("smart"); }
TEST(wc3_autocast_attack_order, priest_that_acquired_her_target_heals) { aao_priest_fights(NULL); }

/* A Sorceress with Slow on, ordered to attack the enemy Footman that hits her Peasant, shoots it and slows nobody;
 * once the order is over (a Stop) she acquires it herself and slows it. */
TEST(wc3_autocast_attack_order, sorceress_on_an_attack_order_slows_nobody) {
    aaoWorld_t w = aao_begin();
    edict_t *sorc = aao_unit(0, 0, WPN_MISSILE, &aao_sorceress), *peasant = aao_unit(300, 0, WPN_NONE, NULL);
    edict_t *enemy = aao_unit(390, 1, WPN_NORMAL, NULL);
    T_ASSERT(G_SetUnitAutocast(sorc, AAO_SLOW, true));
    order_attack(enemy, peasant);
    T_ASSERT(G_IssueUnitTargetOrder(sorc, "attack", enemy, false, 0));
    aao_run(AAO_LONG);
    T_ASSERT(enemy->health.value < AAO_LIFE);
    T_ASSERT(!G_UnitStatusLevel(enemy, AAO_BSLO));
    T_FEQ(sorc->mana.value, AAO_MANA, 0.001f);
    T_ASSERT(unit_issueimmediateorder(sorc, "stop"));
    aao_run(AAO_FIGHT);
    T_ASSERT(G_UnitStatusLevel(enemy, AAO_BSLO));
    aao_end(w);
}

#endif
