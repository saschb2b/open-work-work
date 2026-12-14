#ifdef BZ_TESTS

/* A caster made beside an enemy already attacking its side casts at its first autocast scan, right after it is made
 * (#1247). Measured in 1.29.2 with tools/parity/probes/autocast-birth-foe.j (docs/games/warcraft-3/autocast.md,
 * "The idle scan"): Sorceresses made at 1.0, 1.5 and 2.0 s beside an enemy Footman attacking their Peasant, with
 * their attack or without it, ordered Slow 0.03 s after they were made (effect 0.47 s after), and Priests made beside
 * a wounded Peasant ordered Heal 0.03 s after. The engine held a debuff 3 s after the caster was made (issue #737,
 * whose aq2.j and aq4.j foes came 0.3 to 0.5 s after the casters, past that first scan). */

#include "test.h"
#include "../skills/s_skills.h"

#define ABD(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ABD_SLOW ABD('A', 's', 'l', 'o')
#define ABD_HEAL ABD('A', 'h', 'e', 'a')
#define ABD_BSLO ABD('B', 's', 'l', 'o')
#define ABD_START 20000 // ms; the game clock when the caster is made, well into a game
#define ABD_LIFE 5000.0f // hit points; nothing dies while a test runs
#define ABD_MANA 500.0f // mana; enough for every cast here
#define ABD_FIRST 5 // frames; 0.5 s, the first scan right after the caster was made and the spell's cast point

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Slow and Heal as 1.29.2's AbilityData.slk has them. */
static char const abd_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K1\nC;X7;K700\nC;X8;K60\nC;X9;K10\nC;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y3;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K5\nC;X6;K1\nC;X7;K450\nC;X8;K0\nC;X9;K0\nC;X10;K\"Bhea\"\nC;X11;K25\n"
    "E\n";

static UnitAbilities_t const abd_sorceress = { .abilList = "Aslo" }, abd_priest = { .abilList = "Ahea" };

typedef struct { slkTestData_t *abils, *old; } abdWorld_t;

static abdWorld_t abd_begin(void) {
    abdWorld_t w = { parse_slk_string(abd_abilities) };
    reset_entities(); setup_test_world(); level.time = ABD_START;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.abils);
    return w;
}

static void abd_end(abdWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.abils);
}

/* A live unit on the ordinary thinker, made now, with a melee attack it only uses when ordered. */
static edict_t *abd_unit(float x, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(ABD('h', 'f', 'o', 'o'), x, 0);
    unit->spawn_time = G_Time();
    unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ABD_LIFE;
    unit->mana.value = unit->mana.max_value = ABD_MANA;
    unit->unit_state->attack1.type = ATK_NORMAL; unit->unit_state->attack1.range = 100.0f;
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    if (abilities) unit->data.UnitAbilities = abilities, unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

static void abd_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

/* A Sorceress made beside an enemy Footman already attacking her Peasant slows it at once. */
TEST(wc3_autocast_birth_delay, a_new_sorceress_slows_at_once) {
    abdWorld_t w = abd_begin();
    edict_t *sorc = abd_unit(0, 0, &abd_sorceress), *peasant = abd_unit(200, 0, NULL), *foe = abd_unit(260, 1, NULL);
    T_ASSERT(G_SetUnitAutocast(sorc, ABD_SLOW, true));
    order_attack(foe, peasant);
    abd_run(ABD_FIRST);
    T_ASSERT(G_UnitStatusLevel(foe, ABD_BSLO));
    T_ASSERT(sorc->mana.value < ABD_MANA);
    abd_end(w);
}

/* A Priest made beside a wounded friend heals it at once, as the Sorceress slows. */
TEST(wc3_autocast_birth_delay, a_new_priest_heals_at_once) {
    abdWorld_t w = abd_begin();
    edict_t *priest = abd_unit(0, 0, &abd_priest), *friend = abd_unit(100, 0, NULL);
    T_ASSERT(G_SetUnitAutocast(priest, ABD_HEAL, true));
    friend->health.value = 100.0f;
    abd_run(5);
    T_ASSERT(priest->mana.value < ABD_MANA);
    T_ASSERT(friend->health.value >= 125.0f);
    abd_end(w);
}

#endif
