#ifdef BZ_TESTS

/* Heal's order repeats on its target (#1247). 1.29.2, measured with tools/parity/probes/heal-repeat.j (10 ms samples):
 * a Priest ordered to Heal a Footman of 100/420 life held order `heal` and healed at 0.50, 2.01, 3.52, 5.03 and 6.54 s,
 * each cast starting as Heal's 1 s cooldown was ready; one of 400/420, which one heal fills, and one a script filled
 * 0.3 s after the heal, ended the order 1.02 s after the effect. Inner Fire, also cooling 1 s, ended at the Priest's
 * backswing (0.67 s), as every other cast does. The engine ended Heal at its backswing too, one heal per order. */

#include "test.h"
#include "../skills/s_skills.h"

#define HRO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define HRO_MANA 200.0f // mana; the Priest's pool
#define HRO_COST 7.0f // mana; the fixture's Heal, not the stock 5, so a cast is told by what it paid

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The Priest's Heal as 1.29.2's AbilityData.slk has it at rank 1 (cooldown 1, range 250, 25 life), but for its cost. */
static char const hro_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Cool1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K7\nC;X5;K25\nC;X6;K\"air,ground,friend,vuln,invu,self,organic\"\n"
    "C;X7;K250\nC;X8;K1\n"
    "E\n";

static char const hro_profile[] = "[Ahea]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n";
static UnitAbilities_t const hro_spells = { .abilList = "Ahea" };
static UnitWeapons_t const hro_footman_weapons = { .attacksEnabled = 1 };
/* The Priest's castpt and castbsw in 1.29.2's UnitWeapons.slk. */
static UnitWeapons_t const hro_priest_weapons = { .attacksEnabled = 1, .castPoint = 0.5f, .castBackSwing = 0.67f };

typedef struct { slkTestData_t *rows, *old; edict_t *priest, *side; } hroWorld_t;

/* A live ground unit of player 0 on the ordinary thinker. */
static edict_t *hro_unit(uint32_t class_id, float x, UnitWeapons_t const *weapons) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = 0, unit->s.model = 1;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP, unit->targtype = TARG_GROUND;
    unit->unitinfo.MoveSpeed = 270.0f, unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = 420.0f;
    unit->data.UnitWeapons = weapons;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* A Priest, its autocast off, and a paused Footman 150 east that has `life` of 420; `ordered`, the Priest is ordered to
 * Heal it. */
static hroWorld_t hro_begin(float life, bool ordered) {
    hroWorld_t w = { parse_slk_string(hro_abilities), NULL, NULL, NULL };
    reset_entities(); setup_test_world(); level.time = 1000;
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(hro_profile));
    w.priest = hro_unit(HRO('h', 'm', 'p', 'r'), 0, &hro_priest_weapons);
    w.side = hro_unit(HRO('h', 'f', 'o', 'o'), 150, &hro_footman_weapons);
    w.priest->mana.value = w.priest->mana.max_value = HRO_MANA;
    w.priest->data.UnitAbilities = &hro_spells;
    G_PauseUnit(w.side, true);
    w.side->health.value = life;
    if (ordered) T_ASSERT(G_IssueTargetOrderById(w.priest, G_OrderId("heal"), w.side));
    return w;
}

static void hro_end(hroWorld_t w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
    reset_entities(); setup_test_world();
}

static void hro_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities(), CM_ProcessPathJobs(65536);
}

static uint32_t hro_casts(edict_t const *priest) { return (uint32_t)((HRO_MANA - priest->mana.value) / HRO_COST + 0.5f); }

/* A Footman that needs several heals gets one per cooldown, under the one order: 1.29.2's at 0.50, 2.01, 3.52 s. */
TEST(wc3_heal_order_repeats, heals_again_as_the_cooldown_is_ready) {
    hroWorld_t w = hro_begin(100.0f, true);
    hro_run(7); /* 0.7 s: the first heal, at the cast point */
    T_EQ(hro_casts(w.priest), 1u);
    hro_run(15); /* 2.2 s: the second, 1.5 s after the first */
    T_EQ(hro_casts(w.priest), 2u);
    hro_run(15); /* 3.7 s: the third */
    T_EQ(hro_casts(w.priest), 3u);
    T_EQ(G_GetCurrentOrderId(w.priest), G_OrderId("heal"));
    hro_end(w);
}

/* One heal that fills the Footman holds the order to the cooldown's end, then ends it: 1.29.2's at effect + 1.02 s. */
TEST(wc3_heal_order_repeats, ends_at_the_cooldown_once_the_target_is_full) {
    hroWorld_t w = hro_begin(400.0f, true);
    hro_run(13); /* 1.3 s: effect + 0.8, past the 0.67 backswing */
    T_EQ(hro_casts(w.priest), 1u);
    T_EQ(G_GetCurrentOrderId(w.priest), G_OrderId("heal"));
    hro_run(4); /* 1.7 s: effect + 1.2 */
    T_EQ(G_GetCurrentOrderId(w.priest), 0u);
    T_EQ(hro_casts(w.priest), 1u);
    hro_end(w);
}

/* A Footman filled by something else meanwhile ends the order at the cooldown's end as well, with no second heal. */
TEST(wc3_heal_order_repeats, ends_when_a_script_filled_the_target) {
    hroWorld_t w = hro_begin(100.0f, true);
    hro_run(8); /* 0.8 s: the heal is done */
    w.side->health.value = w.side->health.max_value;
    hro_run(9); /* 1.7 s */
    T_EQ(G_GetCurrentOrderId(w.priest), 0u);
    T_EQ(hro_casts(w.priest), 1u);
    hro_end(w);
}

/* A Footman that dies while the Priest holds for the cooldown ends the order there, with no second heal. */
TEST(wc3_heal_order_repeats, ends_when_the_target_died_meanwhile) {
    hroWorld_t w = hro_begin(100.0f, true);
    hro_run(8); /* 0.8 s: the heal is done */
    T_Damage(w.side, w.priest, (int)w.side->health.value + 100);
    T_ASSERT(M_IsDead(w.side));
    hro_run(9); /* 1.7 s */
    T_EQ(G_GetCurrentOrderId(w.priest), 0u);
    T_EQ(hro_casts(w.priest), 1u);
    hro_end(w);
}

/* An autocast Heal in an attack-move holds to the cooldown's end too, then the attack-move goes on: 1.29.2's Priest
 * took its attack order back 1.02 s after each effect, not at its 0.67 s backswing. */
TEST(wc3_heal_order_repeats, an_autocast_holds_to_the_cooldown_then_walks_on) {
    hroWorld_t w = hro_begin(400.0f, false);
    vec2_t const point = { 1500, 300 };
    float x;
    T_ASSERT(G_SetUnitAutocast(w.priest, HRO('A', 'h', 'e', 'a'), true));
    T_ASSERT(unit_issueorder(w.priest, "attack", &point));
    FOR_LOOP(i, 20) {
        if (hro_casts(w.priest)) break;
        hro_run(1);
    }
    T_EQ(hro_casts(w.priest), 1u);
    x = w.priest->s.origin2.x;
    hro_run(8); /* effect + 0.8: past the backswing, still holding */
    T_FEQ(w.priest->s.origin2.x, x, 1.0f);
    hro_run(6); /* effect + 1.4: walking again */
    T_EQ(G_GetCurrentOrderId(w.priest), G_OrderId("attack"));
    T_ASSERT(w.priest->s.origin2.x > x + 30.0f);
    hro_end(w);
}

#endif
