#ifdef BZ_TESTS

/* When a computer's or a creep's Shadow Hunter sends Healing Wave (#676). 1.29.2, measured with
 * tools/parity/probes/ai-cast-thresholds.j (a creep Shadow Hunter, Healing Wave rank 3, beside a paused Footman of
 * its side at 95%): a wave 0.6 s into the fight on the Footman, then on itself at 94% and 95% every 9.5 s, its
 * cooldown. Any wounded friend is worth a wave. Each test puts the Shadow Hunter into a fight with an unarmed enemy,
 * so that no one but the friend is wounded, through the ordinary thinkers, and runs simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define AHW(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AHW_WAVE AHW('A', 'O', 'h', 'w')
#define AHW_FOE 1 // player slot; the human enemy the Shadow Hunter fights
#define AHW_MANA 500.0f // mana; every unit's pool
#define AHW_LIFE 400.0f // hit points; every unit's maximum
#define AHW_FIGHT 64 // frames; 6.4 s, the probe's wave came 0.6 s into the fight

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Healing Wave as 1.29.2's AbilityData.slk has it at rank 1, except the cost and the heal. */
static char const ahw_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\n"
    "C;X1;Y2;K\"AOhw\"\nC;X2;K\"AOhw\"\nC;X3;K\"air,ground,friend,self,vuln,invu,organic\"\n"
    "C;X4;K87\nC;X5;K9\nC;X6;K700\nC;X7;K500\nC;X8;K140\nC;X9;K3\nC;X10;K0.25\n"
    "E\n";

static UnitWeapons_t const ahw_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ahw_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } ahwWorld_t;

static ahwWorld_t ahw_begin(void) {
    ahwWorld_t w = { parse_slk_string(ahw_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[AHW_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void ahw_end(ahwWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *ahw_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AHW_LIFE;
    unit->mana.value = unit->mana.max_value = AHW_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &ahw_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A creep Shadow Hunter at the origin attacking an unarmed enemy Footman, and an unarmed Footman of his camp 300
 * away with `life` hit points. Returns the Footman of his camp; the Shadow Hunter in `hunter`. */
static edict_t *ahw_scene(edict_t **hunter, float life) {
    edict_t *friend = ahw_unit(AHW('h', 'f', 'o', 'o'), 0, 300, PLAYER_NEUTRAL_AGGRESSIVE, false);
    *hunter = ahw_unit(AHW('O', 's', 'h', 'd'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true);
    (*hunter)->data.UnitBalance = &ahw_stats;
    unit_learnability(*hunter, AHW_WAVE);
    G_CreepGuardInit(*hunter);
    ahw_unit(AHW('h', 'f', 'o', 'o'), 90, 0, AHW_FOE, false);
    friend->health.value = life;
    return friend;
}

#define AHW_LANDING 300 // ms; the wave heals its first unit 250 ms after it is cast (#3185)

static void ahw_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

/* Runs AHW_FIGHT frames or until the Shadow Hunter's mana drops: whether he cast. Then lets the first bolt land. */
static bool ahw_cast(edict_t *hunter) {
    FOR_LOOP(i, AHW_FIGHT) {
        if (hunter->mana.value < AHW_MANA - 0.5f) break;
        ahw_frame();
    }
    bool const cast = hunter->mana.value < AHW_MANA - 0.5f;
    for (uint32_t const end = level.time + AHW_LANDING; cast && level.time < end;) ahw_frame();
    return cast;
}

/* A friend at 95%, the probe's Footman, gets the wave, which fills it. */
TEST(wc3_ai_cast_healing_wave, wave_on_a_friend_at_95_percent) {
    ahwWorld_t w = ahw_begin();
    edict_t *hunter, *friend = ahw_scene(&hunter, AHW_LIFE * 0.95f);
    T_ASSERT(ahw_cast(hunter));
    T_FEQ(friend->health.value, AHW_LIFE, 0.001f);
    ahw_end(w);
}

/* With no one wounded no wave is sent: a full friend is not worth one. */
TEST(wc3_ai_cast_healing_wave, no_wave_while_no_one_is_wounded) {
    ahwWorld_t w = ahw_begin();
    edict_t *hunter;
    ahw_scene(&hunter, AHW_LIFE);
    T_ASSERT(!ahw_cast(hunter));
    ahw_end(w);
}

#endif
