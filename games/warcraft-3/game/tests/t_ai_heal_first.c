#ifdef BZ_TESTS

/* When a creep's or a computer's first heal of a fight is decided (#912). 1.29.2, measured with
 * tools/parity/probes/ai-heal-timing.j (a creep Shadow Hunter with Healing Wave or a creep Paladin with Holy Light,
 * paused wounded friends of its camp, player 0's Footmen ordered to attack): the first heal's order came 0.04 to
 * 0.45 s into the fight, before the enemy's first hit (0.53 to 0.77 s), and with a Footman walking in from 700 away,
 * 0.41 s in while it was still some 600 away. Its target was the friend created first. The engine gave the caster its
 * first cast turn only once its own first swing had hit, so the enemy's first hit had made the caster the unit hit
 * last, and the wave went to it. Each test puts the caster into a fight through the ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define HF(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define HF_WAVE HF('A', 'O', 'h', 'w')
#define HF_FOE 1 // player slot; the human enemy the caster fights
#define HF_MANA 500.0f // mana; every unit's pool
#define HF_LIFE 1000.0f // hit points; every unit's maximum
#define HF_FIGHT 40 // frames; 4 s, longer than the probes' first heal took to be ordered

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Healing Wave as 1.29.2's AbilityData.slk has it at rank 1, except the heal (150, not the stock 130); it does not
 * bounce, so that only its target is healed. */
static char const hf_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\n"
    "C;X1;Y2;K\"AOhw\"\nC;X2;K\"AOhw\"\nC;X3;K\"air,ground,friend,self,vuln,invu,organic\"\n"
    "C;X4;K90\nC;X5;K9\nC;X6;K700\nC;X7;K500\nC;X8;K150\nC;X9;K0\nC;X10;K0\n"
    "E\n";

static UnitWeapons_t const hf_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const hf_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } hfWorld_t;

static hfWorld_t hf_begin(void) {
    hfWorld_t w = { parse_slk_string(hf_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[HF_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void hf_end(hfWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker with `share` of its life, with a melee attack when `armed`. */
static edict_t *hf_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed, float share) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = HF_LIFE;
    unit->health.value = HF_LIFE * share;
    unit->mana.value = unit->mana.max_value = HF_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &hf_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probe's scene: an unarmed friend X of the camp 400 south at half its life, the creep Shadow Hunter at the origin,
 * and an enemy Footman `away` east of him, ordered to attack him. */
typedef struct { edict_t *x, *caster, *foe; } hfScene_t;

static hfScene_t hf_scene(float away) {
    hfScene_t s = { hf_unit(HF('n', 'o', 'g', 'r'), 0, -400, PLAYER_NEUTRAL_AGGRESSIVE, false, 0.5f) };
    s.caster = hf_unit(HF('O', 's', 'h', 'd'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true, 1.0f);
    s.caster->data.UnitBalance = &hf_stats;
    unit_learnability(s.caster, HF_WAVE);
    G_CreepGuardInit(s.caster);
    s.foe = hf_unit(HF('h', 'f', 'o', 'o'), away, 0, HF_FOE, true, 1.0f);
    s.foe->unit_state->attack1.damagePoint = 0.5f; /* the Footman's dmgpt1; the probes' first hits came 0.53 s in */
    T_ASSERT(G_IssueUnitTargetOrder(s.foe, "attack", s.caster, false, HF_FOE));
    return s;
}

/* Runs HF_FIGHT frames or until the caster has ordered a heal: the queue index of its order event, else UINT32_MAX. */
static uint32_t hf_order(hfScene_t const *s) {
    uint32_t const from = level.events.write;
    FOR_LOOP(i, HF_FIGHT) {
        for (uint32_t n = from; n < level.events.write; n++)
            if (G_QueuedEvent(n)->edict == s->caster && G_QueuedEvent(n)->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
                return n;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return UINT32_MAX;
}

/* The Footman beside him attacks him: the wave is ordered before anyone is hit, on X. */
TEST(wc3_ai_heal_first, first_wave_is_ordered_before_the_first_hit) {
    hfWorld_t w = hf_begin();
    hfScene_t s = hf_scene(90.0f);
    uint32_t const order = hf_order(&s);
    T_ASSERT(order != UINT32_MAX);
    T_FEQ(s.caster->health.value, HF_LIFE, 0.001f); /* the Footman had not hit him */
    T_FEQ(s.foe->health.value, HF_LIFE, 0.001f); /* nor he the Footman */
    T_EQ(G_QueuedEvent(order)->source, s.x);
    hf_end(w);
}

/* The Footman walks in from 700 away: the wave is ordered as the Shadow Hunter takes him on, long before a hit. */
TEST(wc3_ai_heal_first, first_wave_is_ordered_as_the_enemy_comes) {
    hfWorld_t w = hf_begin();
    hfScene_t s = hf_scene(700.0f);
    uint32_t const order = hf_order(&s);
    T_ASSERT(order != UINT32_MAX);
    T_ASSERT(Vector2_distance(&s.foe->s.origin2, &s.caster->s.origin2) > 300.0f);
    T_EQ(G_QueuedEvent(order)->source, s.x);
    hf_end(w);
}

#endif
