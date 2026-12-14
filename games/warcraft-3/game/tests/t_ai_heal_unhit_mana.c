#ifdef BZ_TESTS

/* Whom a Paladin lights when no friend is hit (#1548). 1.29.2 on Plunder Isle (tools/parity/probes/
 * ai-hero-restoration.j, #1548 runs 1 and 2): a Human computer's Paladin hit by a Footman, beside its Knight held at
 * 700 (or 400) of 1000 that nobody hit, lit the Knight every cooldown at its full 155 mana and never at 70, 100, 125,
 * 135 or 145 of 155, nor at 125 to 200 of 310. Neutral Hostile's Paladin (ai-heal-unhit-creep.j) lit such a friend at
 * 70 of 255 too, and a computer's Paladin at 70 lit a friend an enemy was hitting (run 3 of #580). The engine lit the
 * un-hit friend at any mana for both. The tests run the computer's AI script and the ordinary thinkers. */

#include "t_utils.h"

#define HUM(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define HUM_LIGHT HUM('A', 'H', 'h', 'b')
#define HUM_BOT 2 // player slot; the computer player whose AI script runs
#define HUM_FOE 1 // player slot; the human enemy
#define HUM_LIFE 1000.0f // hit points; the Paladin's and the Knight's maximum
#define HUM_HURT 700.0f // hit points; the probe's Knight
#define HUM_POOL 155.0f // mana; the probe's Paladin
#define HUM_WAIT 40 // frames; 4 s, the probe's first light came 3.6 s into the scene

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

/* Holy Light as 1.29.2's AbilityData.slk has it, except the cost (67, not the stock 65). */
static char const hum_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"levels\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K0\nC;X10;K3\n"
    "E\n";

static UnitWeapons_t const hum_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const hum_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } humWorld_t;

/* Player HUM_BOT is a computer whose AI script runs, HUM_FOE a human enemy. */
static humWorld_t hum_begin(void) {
    humWorld_t w = { parse_slk_string(hum_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[HUM_BOT].playerType = kPlayerTypeComputer;
    ((mapInfo_t *)level.mapinfo)->players[HUM_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[HUM_BOT].ps.number = HUM_BOT;
    T_ASSERT(G_BotStart(&game.clients[HUM_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void hum_end(humWorld_t w) {
    G_BotStop(HUM_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit of `player` on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *hum_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = player == HUM_FOE ? 20000.0f : HUM_LIFE;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &hum_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probe's scene for `owner`'s Paladin at the origin with Holy Light and `mana` of `pool`, its Knight 150 south at
 * HUM_HURT; an enemy Footman attacks the Knight when `hit`, else the Paladin. Returns the Knight's life after HUM_WAIT
 * frames or the first light. */
static float hum_knight_after(uint32_t owner, float mana, float pool, bool hit) {
    edict_t *paladin = hum_unit(HUM('H', 'p', 'a', 'l'), 0, 0, owner, true);
    edict_t *knight = hum_unit(HUM('h', 'k', 'n', 'i'), 0, -150, owner, false);
    edict_t *foe = hum_unit(HUM('h', 'f', 'o', 'o'), 0, hit ? -250 : 100, HUM_FOE, true);
    paladin->data.UnitBalance = &hum_stats;
    unit_learnability(paladin, HUM_LIGHT);
    paladin->mana.max_value = pool;
    paladin->mana.value = mana;
    knight->health.value = HUM_HURT;
    T_ASSERT(unit_issuetargetorder(foe, "attack", hit ? knight : paladin));
    FOR_LOOP(i, HUM_WAIT) {
        if (!S_SpellCooldownReady(paladin, HUM_LIGHT)) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
        CM_ProcessPathJobs(65536);
    }
    return knight->health.value;
}

TEST(wc3_ai_heal_unhit_mana, computer_paladin_at_full_mana_lights_the_unhit_knight) {
    humWorld_t w = hum_begin();
    T_ASSERT(hum_knight_after(HUM_BOT, HUM_POOL, HUM_POOL, false) > HUM_HURT + 100.0f);
    hum_end(w);
}

TEST(wc3_ai_heal_unhit_mana, computer_paladin_short_of_full_mana_leaves_the_unhit_knight) {
    float const short_of[] = { 70.0f, 145.0f };
    FOR_LOOP(i, sizeof(short_of) / sizeof(*short_of)) {
        humWorld_t w = hum_begin();
        T_FEQ(hum_knight_after(HUM_BOT, short_of[i], HUM_POOL, false), HUM_HURT, 0.001f);
        hum_end(w);
    }
}

TEST(wc3_ai_heal_unhit_mana, computer_paladin_at_70_lights_the_knight_an_enemy_hits) {
    humWorld_t w = hum_begin();
    T_ASSERT(hum_knight_after(HUM_BOT, 70.0f, HUM_POOL, true) > HUM_HURT + 100.0f);
    hum_end(w);
}

TEST(wc3_ai_heal_unhit_mana, creep_paladin_at_70_lights_the_unhit_knight) {
    humWorld_t w = hum_begin();
    T_ASSERT(hum_knight_after(PLAYER_NEUTRAL_AGGRESSIVE, 70.0f, 255.0f, false) > HUM_HURT + 100.0f);
    hum_end(w);
}

#endif
