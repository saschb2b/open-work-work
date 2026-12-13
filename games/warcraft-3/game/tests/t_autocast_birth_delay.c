#ifdef BZ_TESTS

/* A caster's first Slow, Curse or Faerie Fire autocast waits 3 s after the caster was made (issue #737). Measured in
 * 1.29.2 with probe maps aq2.j and aq4.j (docs/games/warcraft-3/autocast.md#who-a-debuff-goes-to): Sorceresses made
 * in the map's initialization and 0.5, 1, 2 and 3 s into the game, each fighting two enemy Footmen within 0.5 s,
 * and a Banshee and a Druid of the Talon made at the start, ordered their first Slow, Curse and Faerie Fire 3.0 s
 * after they were made (the spell effect followed after each one's cast point); a Priest made at the start healed
 * at 0.0 s and a Shaman's Bloodlust went out at 1.1 s. The engine slowed at its first acquisition slot. */

#include "test.h"
#include "../skills/s_skills.h"

#define ABD(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ABD_SLOW ABD('A', 's', 'l', 'o')
#define ABD_HEAL ABD('A', 'h', 'e', 'a')
#define ABD_BSLO ABD('B', 's', 'l', 'o')
#define ABD_START 20000 // ms; the game clock when the caster is made, well into a game
#define ABD_LIFE 5000.0f // hit points; nothing dies while a test runs
#define ABD_MANA 500.0f // mana; enough for every cast here
#define ABD_EARLY 28 // frames; 2.8 s after the caster was made, inside the 3 s wait
#define ABD_LATE 8 // frames; 0.8 s more, past the wait and its next acquisition slots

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

/* A Sorceress made beside an enemy Footman already attacking her Peasant slows it only after 3 s. */
TEST(wc3_autocast_birth_delay, a_new_sorceress_slows_after_three_seconds) {
    abdWorld_t w = abd_begin();
    edict_t *sorc = abd_unit(0, 0, &abd_sorceress), *peasant = abd_unit(200, 0, NULL), *foe = abd_unit(260, 1, NULL);
    T_ASSERT(G_SetUnitAutocast(sorc, ABD_SLOW, true));
    order_attack(foe, peasant);
    abd_run(ABD_EARLY);
    T_ASSERT(!G_UnitStatusLevel(foe, ABD_BSLO));
    T_FEQ(sorc->mana.value, ABD_MANA, 0.001f);
    abd_run(ABD_LATE);
    T_ASSERT(G_UnitStatusLevel(foe, ABD_BSLO));
    abd_end(w);
}

/* A Priest made beside a wounded friend heals it at once: the wait is the debuffs' only. */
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
