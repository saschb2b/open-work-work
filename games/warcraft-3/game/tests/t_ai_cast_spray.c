#ifdef BZ_TESTS

/* When a computer's or a creep's Alchemist sprays a wounded friend with Healing Spray (#581). 1.29.2, measured with
 * tools/parity/probes/ai-cast-left-out-2.j (a creep Alchemist, level 10, beside paused Footmen of its camp whose life
 * was stepped down every 3 s): no spray while a Footman stood at 60% or above, a spray within 1 s of one at 59%, in
 * a fight; out of one, a spray at the next idle turn once one was under 60%. Each test runs simulation frames
 * through the ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define ASP(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ASP_SPRAY ASP('A', 'N', 'h', 's')
#define ASP_FOE 1 // player slot; the human enemy
#define ASP_MANA 500.0f // mana; every unit's pool
#define ASP_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks while a test runs
#define ASP_FRIEND 1000.0f // hit points; the paused friend's max life
#define ASP_WAIT 40 // frames; 4 s, past retail's 1 s and the engine's 300 ms cast turns

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Healing Spray as 1.29.2's AbilityData.slk has it at rank 1, except a non-stock cost (70, retail's 75). */
static char const asp_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"levels\"\n"
    "C;X1;Y2;K\"ANhs\"\nC;X2;K\"ANhs\"\nC;X3;K\"friend,self,ground,air,organic\"\nC;X4;K70\nC;X5;K0\nC;X6;K800\n"
    "C;X7;K250\nC;X8;K40\nC;X9;K1\nC;X10;K6\nC;X11;K280\nC;X12;K1\n"
    "E\n";

static UnitWeapons_t const asp_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const asp_stats = { .strength = 15, .agility = 10, .intelligence = 20 };

typedef struct { slkTestData_t *rows, *old; } aspWorld_t;

static aspWorld_t asp_begin(void) {
    aspWorld_t w = { parse_slk_string(asp_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ASP_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void asp_end(aspWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live armed ground unit on the ordinary thinker. */
static edict_t *asp_unit(uint32_t class_id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ASP_LIFE;
    unit->mana.value = unit->mana.max_value = ASP_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &asp_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A creep Alchemist with Healing Spray at the origin beside a Footman of its camp at `life` of its life that stands
 * still (no thinker), fighting an enemy Footman when `fight`; runs ASP_WAIT frames or until the Alchemist's mana
 * drops. True when he sprayed. */
static bool asp_scene(float life, bool fight) {
    edict_t *friend = alloc_test_unit(ASP('h', 'f', 'o', 'o'), -200, 150), *alch;
    friend->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    friend->svflags |= SVF_MONSTER;
    friend->targtype = TARG_GROUND;
    friend->health.max_value = ASP_FRIEND;
    friend->health.value = ASP_FRIEND * life;
    gi.LinkEntity(friend);
    alch = asp_unit(ASP('N', 'a', 'l', 'c'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE);
    alch->data.UnitBalance = &asp_stats;
    unit_learnability(alch, ASP_SPRAY);
    G_CreepGuardInit(alch);
    if (fight) asp_unit(ASP('h', 'f', 'o', 'o'), 90, 0, ASP_FOE);
    FOR_LOOP(i, ASP_WAIT) {
        if (alch->mana.value < ASP_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return alch->mana.value < ASP_MANA - 0.5f;
}

/* A friend at 62% in a fight: no spray. */
TEST(wc3_ai_cast_spray, no_spray_on_a_friend_above_three_fifths) {
    aspWorld_t w = asp_begin();
    T_ASSERT(!asp_scene(0.62f, true));
    asp_end(w);
}

/* A friend at 58% in a fight: sprayed. */
TEST(wc3_ai_cast_spray, spray_on_a_friend_under_three_fifths_in_a_fight) {
    aspWorld_t w = asp_begin();
    T_ASSERT(asp_scene(0.58f, true));
    asp_end(w);
}

/* A friend at 58% and no enemy near: sprayed at an idle turn; at 62% not. */
TEST(wc3_ai_cast_spray, spray_out_of_a_fight) {
    aspWorld_t w = asp_begin();
    T_ASSERT(asp_scene(0.58f, false));
    asp_end(w);
    w = asp_begin();
    T_ASSERT(!asp_scene(0.62f, false));
    asp_end(w);
}

#endif
