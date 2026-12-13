#ifdef BZ_TESTS

/* A creep casts its autocast spell though a script switched it off (#939). 1.29.2, measured on Lost Temple
 * (ai-heal-autocast.j and ai-heal-beat.j, in the AI workers' notes): a Neutral Hostile Forest Troll Shadow Priest
 * took "creephealoff" (true, then false a second time, "creephealon" true again) and went on healing a wounded Ogre
 * of its camp every 1.53 s with `creepheal`; player 0's Shadow Priest so ordered healed nobody, as player 0's Priest
 * after "healoff"; a creep Kobold Geomancer after "slowoff" slowed the Footman that attacked it at once. The engine
 * switched the creep's autocast off and it healed nobody. Each test stands the units up through the ordinary
 * thinkers. */

#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define CO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CO_HEAL CO('A', 'n', 'h', '1') // the Shadow Priest's Heal; its AbilityData code is Anhe
#define CO_LIFE 1000.0f // hit points; every unit's maximum
#define CO_HEALS 25.0f // hit points; the fixture's Heal, not the stock 15
#define CO_REGEN 5.0f // hit points; more than a fixture unit's own regeneration over CO_TIME
#define CO_TIME 50 // frames; 5 s, three of 1.29.2's heals and more

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The creeps' Heal as 1.29.2's AbilityData.slk has it at rank 1, except its heal (25, not 15). */
static char const co_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Cool1\"\nC;X8;K\"Rng1\"\n"
    "C;X1;Y2;K\"Anh1\"\nC;X2;K\"Anhe\"\nC;X3;K1\nC;X4;K5\nC;X5;K25\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "C;X7;K1\nC;X8;K250\n"
    "E\n";

/* The profile lines as 1.29.2's NeutralAbilityFunc.txt has them. */
static char const co_profile[] = "[Anh1]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n";

static UnitAbilities_t const co_spells = { .abilList = "Anh1", .defaultActiveAbility = CO('A', 'n', 'h', 'e') };
static UnitWeapons_t const co_weapons = { .attacksEnabled = 1 };

typedef struct { slkTestData_t *rows, *old; edict_t *priest, *mate; } coWorld_t;

/* A live ground unit of `player` on the ordinary thinker with `share` of its life and a melee attack. */
static edict_t *co_unit(uint32_t class_id, uint32_t player, float y, float share) {
    edict_t *unit = alloc_test_unit(class_id, 0, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = CO_LIFE;
    unit->health.value = CO_LIFE * share;
    unit->mana.value = unit->mana.max_value = 200.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &co_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* `player`'s Forest Troll Shadow Priest with its Heal's autocast on from birth, an Ogre of its 150 south at 40%. */
static coWorld_t co_begin(uint32_t player) {
    coWorld_t w = { parse_slk_string(co_abilities), NULL, NULL, NULL };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(co_profile));
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.priest = co_unit(CO('n', 'f', 's', 'p'), player, 0, 1.0f);
    w.priest->data.UnitAbilities = &co_spells;
    G_ApplyDefaultAutocast(w.priest);
    w.mate = co_unit(CO('n', 'o', 'g', 'r'), player, -150, 0.4f);
    w.mate->unitinfo.MoveSpeed = 0.0f;
    return w;
}

static void co_end(coWorld_t *w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

static void co_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* The creep takes "creephealoff", once, and heals its mate on. */
TEST(wc3_creep_autocast_off, creep_heals_on_after_creephealoff) {
    coWorld_t w = co_begin(PLAYER_NEUTRAL_AGGRESSIVE);
    T_ASSERT(G_IssueImmediateOrderById(w.priest, G_OrderId("creephealoff")));
    T_ASSERT(!G_UnitAutocastIsOn(w.priest, CO_HEAL));
    T_ASSERT(!G_IssueImmediateOrderById(w.priest, G_OrderId("creephealoff")));
    co_run(CO_TIME);
    T_ASSERT(w.mate->health.value > CO_LIFE * 0.4f + 3.0f * CO_HEALS - 0.5f);
    T_ASSERT(!G_UnitAutocastIsOn(w.priest, CO_HEAL));
    co_end(&w);
}

/* The control: the creep heals as before with its autocast left on. */
TEST(wc3_creep_autocast_off, creep_heals_with_its_autocast_on) {
    coWorld_t w = co_begin(PLAYER_NEUTRAL_AGGRESSIVE);
    co_run(CO_TIME);
    T_ASSERT(w.mate->health.value > CO_LIFE * 0.4f + 3.0f * CO_HEALS - 0.5f);
    co_end(&w);
}

/* Player 0's Shadow Priest so ordered heals nobody. */
TEST(wc3_creep_autocast_off, a_players_priest_heals_nobody_after_creephealoff) {
    coWorld_t w = co_begin(0);
    T_ASSERT(G_IssueImmediateOrderById(w.priest, G_OrderId("creephealoff")));
    co_run(CO_TIME);
    T_FEQ(w.mate->health.value, CO_LIFE * 0.4f, CO_REGEN);
    co_end(&w);
}

#endif
