#ifdef BZ_TESTS

/* An autocast in the middle of an attack-move or an attack order, and what the caster does after it (#1247).
 * 1.29.2, measured with tools/parity/probes/cast-resume-auto.j: two Priests with Heal's autocast on, A under a script
 * attack order on a paused Footman 1500 east, B attack-moving 1500 east; a Footman of their own beside each path lost
 * 20 life. Each Priest healed it, and its order was attack (851983) again 1.0 s after the effect: both walked on, and
 * each acquired the far Footman when it came in reach. The engine took up A's attack but dropped B's attack-move:
 * its goal, the attack-move's waypoint, has no life, and the end of the cast read it as a dead target. */

#include "test.h"
#include "../skills/s_skills.h"

#define ARM(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ARM_HEAL ARM('A', 'h', 'e', 'a')
#define ARM_MANA 200.0f // mana; each Priest's pool
#define ARM_FRAMES 30u // frames; 3 s, time for the heal, its backswing and the walk after
#define ARM_WALKED 150.0f // units; how far a Priest at 270 speed gets in well under a second of walking

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The Priest's Heal as 1.29.2's AbilityData.slk has it at rank 1, but for a cost of 7, not the stock 5. */
static char const arm_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Cool1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K7\nC;X5;K25\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "C;X7;K450\nC;X8;K1\n"
    "E\n";

static char const arm_profile[] = "[Ahea]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n";
static UnitAbilities_t const arm_spells = { .abilList = "Ahea" };
static UnitWeapons_t const arm_weapons = { .attacksEnabled = 1 };
/* The Priest's cast point and backswing (castpt, castbsw), so its Heal has a backswing whose end takes up the order. */
static UnitWeapons_t const arm_priest_weapons = { .attacksEnabled = 1, .castPoint = 0.3f, .castBackSwing = 0.67f };

typedef struct { slkTestData_t *rows, *old; } armWorld_t;

static armWorld_t arm_begin(void) {
    armWorld_t w = { parse_slk_string(arm_abilities), NULL };
    reset_entities(); setup_test_world(); level.time = 1000;
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(arm_profile));
    return w;
}

static void arm_end(armWorld_t w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
    reset_entities(); setup_test_world();
}

/* A live ground unit of `player` on the ordinary thinker. */
static edict_t *arm_unit(uint32_t class_id, uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player, unit->s.model = 1;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP, unit->targtype = TARG_GROUND;
    unit->unitinfo.MoveSpeed = 270.0f, unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = 420.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &arm_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_MAGIC, .weapon = WPN_MISSILE, .damageBase = 8, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 2.0f, .damagePoint = 0.6f, .backswingPoint = 0.4f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* A Priest with Heal's autocast on, and a paused Footman of its own 150 to its south-east, 20 life short. */
static edict_t *arm_priest(float y) {
    edict_t *priest = arm_unit(ARM('h', 'm', 'p', 'r'), 0, 0, y), *side = arm_unit(ARM('h', 'f', 'o', 'o'), 0, 150, y - 100);
    priest->mana.value = priest->mana.max_value = ARM_MANA;
    priest->data.UnitAbilities = &arm_spells, priest->data.UnitWeapons = &arm_priest_weapons;
    T_ASSERT(G_SetUnitAutocast(priest, ARM_HEAL, true));
    G_PauseUnit(side, true);
    side->health.value -= 20.0f;
    return priest;
}

/* Runs until `priest` paid its Heal, then ARM_FRAMES more frames; the x it cast from. */
static float arm_run(edict_t *priest) {
    float x = 0;
    FOR_LOOP(i, ARM_FRAMES * 2) {
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        if (priest->mana.value < ARM_MANA - 0.5f) {
            x = priest->s.origin2.x;
            break;
        }
    }
    T_ASSERT(priest->mana.value < ARM_MANA - 0.5f); /* it healed */
    FOR_LOOP(i, ARM_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities(), CM_ProcessPathJobs(65536);
    return x;
}

/* An attack-move an autocast interrupted goes on after the cast: the order is attack again and the Priest walks. */
TEST(wc3_autocast_resume, an_attack_move_goes_on_after_the_heal) {
    armWorld_t w = arm_begin();
    edict_t *priest = arm_priest(0);
    vec2_t const point = { 1500, 0 };
    float x;
    T_ASSERT(unit_issueorder(priest, "attack", &point));
    x = arm_run(priest);
    T_EQ(G_GetCurrentOrderId(priest), G_OrderId("attack"));
    T_ASSERT(priest->s.origin2.x > x + ARM_WALKED);
    arm_end(w);
}

/* An attack order on a unit out of reach goes on after the cast as well, as it already did. */
TEST(wc3_autocast_resume, an_attack_order_goes_on_after_the_heal) {
    armWorld_t w = arm_begin();
    edict_t *priest = arm_priest(0), *far = arm_unit(ARM('h', 'f', 'o', 'o'), PLAYER_NEUTRAL_AGGRESSIVE, 1500, 0);
    float x;
    G_PauseUnit(far, true);
    T_ASSERT(G_IssueTargetOrderById(priest, G_OrderId("attack"), far));
    x = arm_run(priest);
    T_EQ(G_GetCurrentOrderId(priest), G_OrderId("attack"));
    T_ASSERT(priest->s.origin2.x > x + ARM_WALKED);
    arm_end(w);
}

#endif
