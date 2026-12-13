#ifdef BZ_TESTS

/* Issue #582: the computer's and the creeps' casters treated their own side badly. An area spell was weighed by the
 * enemies in it only, so a Blood Mage put Flame Strike on a melee fight of his own Footmen; a channel went on over an
 * area its enemies had left; and an idle healer healed only the friends inside its cast range. Each test puts the
 * caster into the situation through the ordinary thinkers (acquisition, the attack loop, the channel, the idle stand)
 * and runs simulation frames: no test calls the cast policy itself. */

#include "test.h"
#include "../skills/s_skills.h"

#define CF(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CF_FIRE CF('A', 'H', 'f', 's')
#define CF_SNOW CF('A', 'H', 'b', 'z')
#define CF_LIGHT CF('A', 'H', 'h', 'b')
#define CF_BOT 2 // player slot; the computer player whose AI script runs
#define CF_FOE 1 // player slot; the human enemy of every caster
#define CF_PERSON 0 // player slot; a human player's caster, which casts nothing by itself
#define CF_MANA 500.0f // mana; every caster's pool, several casts of any fixture spell
#define CF_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks and the fixture's spells while a test runs
#define CF_FIRE_COST 131.0f // mana; the fixture's Flame Strike, not the stock 135, so no constant can pass for it
#define CF_SNOW_COST 59.0f // mana; the fixture's Blizzard, not the stock 75
#define CF_WAIT 30 // frames; ten 300 ms cast slots
#define CF_FIGHT 40 // frames; two full 1.5 s weapon cooldowns
#define CF_WALK 80 // frames; eight seconds, a 270-speed walk of 2000, time enough to reach an ally out of range

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cooldown, range, Area, waves, durations, BuffID,
 * Cast), except the costs and Holy Light's amount. Flame Strike's list names `friend` and `self` beside `enemy`,
 * Blizzard's is empty: both burn the caster's side. */
static char const cf_abilities[] =
    "ID;PWXL;N;E\nB;X15;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"Dur1\"\nC;X12;K\"HeroDur1\"\n"
    "C;X13;K\"BuffID1\"\nC;X14;K\"Cast1\"\nC;X15;K\"DataD1\"\n"
    "C;X1;Y2;K\"AHfs\"\nC;X2;K\"AHfs\"\nC;X3;K\"ground,enemy,neutral,friend,structure,self,tree,debris\"\n"
    "C;X4;K131\nC;X5;K10\nC;X6;K800\nC;X7;K200\nC;X8;K15\nC;X9;K0.33\nC;X10;K4\nC;X11;K9\nC;X12;K2.67\n"
    "C;X13;K\"BHfs\"\nC;X14;K1.33\nC;X15;K1\n"
    "C;X1;Y3;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\n"
    "C;X4;K59\nC;X5;K6\nC;X6;K800\nC;X7;K200\nC;X8;K6\nC;X9;K15\nC;X10;K6\nC;X11;K0\nC;X12;K0\n"
    "C;X13;K\"BHbd,BHbz\"\nC;X14;K1\n"
    "C;X1;Y4;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K0\nC;X10;K0\nC;X11;K0\nC;X12;K0\nC;X14;K0\n"
    "E\n";

static UnitWeapons_t const cf_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const cf_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } cfWorld_t;

/* Player CF_BOT is a computer whose AI script runs; CF_FOE and CF_PERSON are humans. */
static cfWorld_t cf_begin(void) {
    cfWorld_t w = { parse_slk_string(cf_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[CF_PERSON].playerType = info->players[CF_FOE].playerType = kPlayerTypeHuman;
    info->players[CF_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[CF_BOT].ps.number = CF_BOT;
    T_ASSERT(G_BotStart(&game.clients[CF_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void cf_end(cfWorld_t w) {
    G_BotStop(CF_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *cf_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = CF_LIFE;
    unit->mana.value = unit->mana.max_value = CF_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &cf_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* An armed hero at (x, 0) that has learned `code`. */
static edict_t *cf_hero(uint32_t class_id, float x, uint32_t player, uint32_t code) {
    edict_t *hero = cf_unit(class_id, x, 0, player, true);
    hero->data.UnitBalance = &cf_stats;
    unit_learnability(hero, code);
    return hero;
}

static void cf_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Runs until `unit`'s mana has dropped below `mana`, `frames` at most: the proof of a cast. */
static bool cf_spent(edict_t *unit, float mana, uint32_t frames) {
    FOR_LOOP(i, frames) {
        if (unit->mana.value < mana - 0.5f) break;
        cf_run(1);
    }
    return unit->mana.value < mana - 0.5f;
}

/* A computer Blood Mage at the origin fighting the armed enemy Footman beside him, with `foes` more enemy Footmen and
 * `own` unarmed Footmen of his side standing around it, all inside Flame Strike's 200 around that Footman. */
static edict_t *cf_fire_scene(uint32_t foes, uint32_t own) {
    edict_t *mage = cf_hero(CF('H', 'b', 'l', 'm'), 0, CF_BOT, CF_FIRE);
    cf_unit(CF('h', 'f', 'o', 'o'), 90, 0, CF_FOE, true);
    FOR_LOOP(i, foes) cf_unit(CF('h', 'f', 'o', 'o'), 150, -60.0f + 40.0f * (float)i, CF_FOE, false);
    FOR_LOOP(i, own) cf_unit(CF('h', 'f', 'o', 'o'), 60, 50.0f + 30.0f * (float)i, CF_BOT, false);
    return mage;
}

/* Two enemy Footmen beside three of his own and himself: Flame Strike would burn more of his side than of the
 * enemy's, and he does not cast it. */
TEST(wc3_ai_cast_friends, blood_mage_spares_a_fight_of_his_own_footmen) {
    cfWorld_t w = cf_begin();
    edict_t *mage = cf_fire_scene(1, 3);

    T_ASSERT(!cf_spent(mage, CF_MANA, CF_FIGHT + CF_WAIT));
    T_FEQ(mage->mana.value, CF_MANA, 0.5f);
    cf_end(w);
}

/* Four enemy Footmen beside himself alone: he casts it, as before. */
TEST(wc3_ai_cast_friends, blood_mage_strikes_where_the_enemies_outnumber_his_side) {
    cfWorld_t w = cf_begin();
    edict_t *mage = cf_fire_scene(3, 0);

    T_ASSERT(cf_spent(mage, CF_MANA, CF_FIGHT + CF_WAIT));
    T_FEQ(mage->mana.value, CF_MANA - CF_FIRE_COST, 0.5f);
    cf_end(w);
}

/* An Archmage of `player` at the origin with Blizzard learned and two armed enemy Footmen beside him. */
static edict_t *cf_snow_scene(uint32_t player, edict_t **one, edict_t **two) {
    edict_t *mage = cf_hero(CF('H', 'a', 'm', 'g'), 0, player, CF_SNOW);
    if (player == CF_PERSON) mage->data.UnitWeapons = NULL, mage->unit_state->attack1.type = ATK_NONE; /* casts only */
    *one = cf_unit(CF('h', 'f', 'o', 'o'), 90, 0, CF_FOE, true);
    *two = cf_unit(CF('h', 'f', 'o', 'o'), 150, 60, CF_FOE, true);
    return mage;
}

/* Sends both Footmen 1500 away from the storm, out of its 200 and the Archmage's reach. */
static void cf_flee(edict_t *one, edict_t *two) {
    order_move(one, Waypoint_addShared(&MAKE(vec2_t, 1600, 0)));
    order_move(two, Waypoint_addShared(&MAKE(vec2_t, 1600, 60)));
}

/* The computer's Archmage channels Blizzard on the Footmen; when they walk out of it he stops channelling within
 * two seconds instead of storming the empty ground for the rest of its six waves. */
TEST(wc3_ai_cast_friends, archmage_stops_his_blizzard_once_its_area_is_empty) {
    cfWorld_t w = cf_begin();
    edict_t *one, *two, *mage = cf_snow_scene(CF_BOT, &one, &two);
    uint32_t held = 0;

    T_ASSERT(cf_spent(mage, CF_MANA, CF_FIGHT + CF_WAIT));
    T_ASSERT(S_SpellIsChanneling(mage));
    cf_flee(one, two);
    while (held < 60 && S_SpellIsChanneling(mage)) cf_run(1), held++;
    T_ASSERT(!S_SpellIsChanneling(mage));
    T_ASSERT(held <= 20);
    cf_end(w);
}

/* A human player's Archmage, whose Blizzard his player cast, storms on: only a computer or a creep stops by itself. */
TEST(wc3_ai_cast_friends, human_players_blizzard_storms_on) {
    cfWorld_t w = cf_begin();
    edict_t *one, *two, *mage = cf_snow_scene(CF_PERSON, &one, &two);

    T_ASSERT(S_CastPointTargetSpell(mage, CF_SNOW, &one->s.origin2));
    cf_run(10);
    T_ASSERT(S_SpellIsChanneling(mage));
    cf_flee(one, two);
    cf_run(20); /* past the 20 frames the computer's Archmage is given; the storm's six waves last 60 */
    T_ASSERT(S_SpellIsChanneling(mage));
    cf_end(w);
}

/* An idle healer does not walk to a wounded ally beyond its cast range: 1.29.2's creep Paladin left a Footman of its
 * camp at 30% of its life 800 away for 35 s. Nor does a human player's idle Paladin. */
TEST(wc3_ai_cast_friends, idle_paladin_stays_for_an_ally_out_of_range) {
    cfWorld_t w = cf_begin();
    edict_t *paladin = cf_hero(CF('H', 'p', 'a', 'l'), 0, CF_BOT, CF_LIGHT);
    edict_t *far = cf_unit(CF('h', 'f', 'o', 'o'), 1200, 0, CF_BOT, false);
    edict_t *person = cf_hero(CF('H', 'p', 'a', 'l'), -6000, CF_PERSON, CF_LIGHT);
    edict_t *near = cf_unit(CF('h', 'f', 'o', 'o'), -4800, 0, CF_PERSON, false);

    far->health.value = near->health.value = CF_LIFE * 0.3f;
    cf_run(CF_WALK);
    T_FEQ(paladin->mana.value, CF_MANA, 0.5f);
    T_FEQ(paladin->s.origin2.x, 0.0f, 0.5f);
    T_FEQ(person->mana.value, CF_MANA, 0.5f);
    T_FEQ(person->s.origin2.x, -6000.0f, 0.5f);
    cf_end(w);
}

#endif
