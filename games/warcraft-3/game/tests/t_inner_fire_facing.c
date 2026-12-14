#ifdef BZ_TESTS

/* Which fighting friend autocast Inner Fire goes to first (#1856). 1.29.2, tools/parity/probes/autocast-friend-pick.j
 * (scenes i2-i11): a Priest put it on the attacking friend with the smallest angle off its facing, not the nearest,
 * and on itself when it attacked, after its friends. The engine took the nearest and never the Priest. Each case lets
 * the thinkers cast in simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define IFP(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define IFP_AINF IFP('A', 'i', 'n', 'f')
#define IFP_MANA 500.0f // mana; the Priest's start, of 1000, so a cast shows and nothing regenerates past it
#define IFP_LIFE 5000.0f // hit points; nothing dies while a test runs
#define IFP_START 5000 // ms; the game clock, past the 3 s a caster waits after it was made (#737)
#define IFP_SCAN 32 // frames; one 3 s autocast scan and a cast, the time one cast may take here

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Ainf as 1.29.2's AbilityData.slk has it (target list with self, cost, range, buff), a 1 s cooldown for a short test. */
static char const ifp_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\n"
    "C;X5;K35\nC;X6;K1\nC;X7;K500\nC;X8;K60\nC;X9;K60\nC;X10;K\"Binf\"\nC;X11;K0.1\n"
    "E\n";

static UnitAbilities_t const ifp_priest_abils = { .abilList = "Ainf" };

typedef struct { slkTestData_t *abils, *old; } ifpWorld_t;

static ifpWorld_t ifp_begin(void) {
    ifpWorld_t w = { parse_slk_string(ifp_abilities) };
    reset_entities(); setup_test_world(); level.time = IFP_START;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.abils);
    return w;
}

static void ifp_end(ifpWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.abils);
}

/* A live unit of `player` on the ordinary thinker with a melee attack it uses only when told to. */
static edict_t *ifp_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(IFP('h', 'f', 'o', 'o'), x, y);
    unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = IFP_LIFE;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* An own Footman at `dist` from the Priest at `deg` degrees, attacking a paused enemy 60 beyond it. */
static edict_t *ifp_fighter(float deg, float dist) {
    float const a = deg * (float)M_PI / 180.0f;
    edict_t *unit = ifp_unit(cosf(a) * dist, sinf(a) * dist, 0);
    edict_t *foe = ifp_unit(cosf(a) * (dist + 60.0f), sinf(a) * (dist + 60.0f), 1);
    G_PauseUnit(foe, true);
    order_attack(unit, foe);
    return unit;
}

/* Player 0's Priest at the origin facing `deg` degrees, its Inner Fire autocast on and no attack. */
static edict_t *ifp_priest(float deg) {
    edict_t *priest = ifp_unit(0, 0, 0);
    priest->data.UnitAbilities = &ifp_priest_abils;
    priest->mana.value = IFP_MANA; priest->mana.max_value = 2.0f * IFP_MANA;
    priest->unit_state->attack1.type = ATK_NONE;
    priest->facing = priest->s.angle = deg * (float)M_PI / 180.0f;
    T_ASSERT(G_SetUnitAutocast(priest, IFP_AINF, true));
    return priest;
}

static void ifp_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

static bool ifp_has(edict_t *unit) { return S_SpellTargetHasOwnBuff(unit, IFP_AINF); }

/* Runs the thinkers until `a` or `b` has Inner Fire, at most IFP_SCAN frames: the first cast alone. */
static void ifp_first(edict_t *a, edict_t *b) {
    for (uint32_t i = 0; i < IFP_SCAN && !ifp_has(a) && !ifp_has(b); i++) ifp_run(1);
}

/* i6, i7: the Footman straight ahead, 400 off, before the one 45 degrees aside and 283 off, whichever was made first. */
TEST(wc3_inner_fire_facing, the_friend_ahead_before_the_nearer_one_aside) {
    FOR_LOOP(order, 2) {
        ifpWorld_t w = ifp_begin();
        edict_t *priest = ifp_priest(0), *ahead, *aside;
        if (order) aside = ifp_fighter(-45, 283), ahead = ifp_fighter(0, 400);
        else ahead = ifp_fighter(0, 400), aside = ifp_fighter(-45, 283);
        ifp_first(ahead, aside);
        T_ASSERT(ifp_has(ahead));
        T_ASSERT(!ifp_has(aside));
        T_FEQ(priest->mana.value, IFP_MANA - 35.0f, 0.001f);
        ifp_end(w);
    }
}

/* i11: facing west, the Footman 300 west before the one 250 east. */
TEST(wc3_inner_fire_facing, facing_west_the_west_friend_first) {
    ifpWorld_t w = ifp_begin();
    edict_t *priest = ifp_priest(180), *west = ifp_fighter(180, 300), *east = ifp_fighter(0, 250);
    ifp_first(west, east);
    T_ASSERT(ifp_has(west));
    T_ASSERT(!ifp_has(east));
    T_FEQ(priest->mana.value, IFP_MANA - 35.0f, 0.001f);
    ifp_end(w);
}

/* i5: a Priest attacking takes it itself; i2: after the Footman fighting beside it, not before. */
TEST(wc3_inner_fire_facing, a_priest_attacking_takes_it_after_its_friends) {
    ifpWorld_t w = ifp_begin();
    edict_t *priest = ifp_priest(0), *foot = ifp_fighter(90, 250), *foe = ifp_unit(60, 0, 1);
    priest->unit_state->attack1.type = ATK_NORMAL;
    G_PauseUnit(foe, true);
    order_attack(priest, foe);
    ifp_first(foot, priest);
    T_ASSERT(ifp_has(foot));
    T_ASSERT(!ifp_has(priest));
    ifp_run(IFP_SCAN);
    T_ASSERT(ifp_has(priest));
    ifp_end(w);
}

#endif
