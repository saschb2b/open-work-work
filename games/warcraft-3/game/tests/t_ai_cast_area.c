#ifdef BZ_TESTS

/* A unit of a computer player or of Neutral Hostile never used an area spell: a Centaur Khan never stomped, a
 * computer's Tauren Chieftain never sent a Shockwave. 1.29.2's AI scripts only teach the spells and creeps have no
 * script, so the engine decides the cast (docs/games/warcraft-3/ai-spell-casting.md). Each test puts a caster into
 * a fight through the ordinary thinkers (acquisition, the attack loop) and runs simulation frames: no test calls
 * the cast policy itself. */

#include "test.h"
#include "../skills/s_skills.h"

#define AA(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AA_STOMP AA('A', 'w', 'r', 's')
#define AA_WAVE AA('A', 'O', 's', 'h')
#define AA_HUSH AA('A', 'C', 's', 'i')
#define AA_SNOW AA('A', 'C', 'b', 'z')
#define AA_STUN AA('B', 's', 't', 'u') // the engine's stun status; the rows' BuffID BPSE is its retail name
#define AA_BOT 2 // player slot; the computer player whose AI script runs
#define AA_FOE 1 // player slot; the human enemy of every caster
#define AA_MANA 500.0f // mana; every caster's pool, several casts of any fixture spell
#define AA_STOMP_COST 71.0f // mana; the fixture's War Stomp, not the stock 100, so no constant can pass for it
#define AA_WAVE_COST 83.0f // mana; the fixture's Shockwave, not the stock 100
#define AA_WAVE_HURT 77.0f // hit points; the fixture's Shockwave damage, not the stock 75
#define AA_HUSH_COST 57.0f // mana; the fixture's Silence, not the stock 75
#define AA_SNOW_COST 59.0f // mana; the fixture's Blizzard, not the stock 75
#define AA_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks and one spell while a test runs
#define AA_WAIT 24 // frames; eight 300 ms cast slots
#define AA_FIGHT 40 // frames; two full 1.5 s weapon cooldowns, so a caster that still attacks lands another hit

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, Area, range, cooldown, durations, BuffID), except
 * the costs, Shockwave's damage and Silence's cooldown: one second instead of 20, so only the buff the first cast
 * left on its targets can hold a second cast back. War Stomp names no side at all and Shockwave only `ground` and
 * `structure`: the data alone does not say that these two are for enemies. */
static char const aa_abilities[] =
    "ID;PWXL;N;E\nB;X14;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"Dur1\"\nC;X12;K\"HeroDur1\"\n"
    "C;X13;K\"BuffID1\"\nC;X14;K\"Cast1\"\n"
    "C;X1;Y2;K\"Awrs\"\nC;X2;K\"Awrs\"\nC;X3;K\"ground\"\n"
    "C;X4;K71\nC;X5;K6\nC;X6;K250\nC;X7;K0\nC;X8;K27\nC;X9;K-50\nC;X10;K0\nC;X11;K3\nC;X12;K2\nC;X13;K\"BPSE\"\n"
    "C;X1;Y3;K\"AOsh\"\nC;X2;K\"AOsh\"\nC;X3;K\"ground,structure\"\n"
    "C;X4;K83\nC;X5;K8\nC;X6;K125\nC;X7;K700\nC;X8;K77\nC;X9;K900\nC;X10;K800\nC;X11;K0\nC;X12;K0\nC;X13;K\"BOsh\"\n"
    "C;X1;Y4;K\"ACsh\"\nC;X2;K\"ACsh\"\nC;X3;K\"ground,structure,enemy\"\n"
    "C;X4;K83\nC;X5;K8\nC;X6;K150\nC;X7;K700\nC;X8;K77\nC;X9;K99999\nC;X10;K800\nC;X11;K0\nC;X12;K0\nC;X13;K\"BOsh\"\n"
    "C;X1;Y5;K\"ACsi\"\nC;X2;K\"ACsi\"\nC;X3;K\"air,ground,enemy,organic,neutral\"\n"
    "C;X4;K57\nC;X5;K1\nC;X6;K300\nC;X7;K700\nC;X8;K8\nC;X9;K0\nC;X10;K0\nC;X11;K40\nC;X12;K8.5\nC;X13;K\"BNsi\"\n"
    "C;X1;Y6;K\"ACbz\"\nC;X2;K\"ACbz\"\nC;X3;K\"_\"\n"
    "C;X4;K59\nC;X5;K12\nC;X6;K200\nC;X7;K800\nC;X8;K6\nC;X9;K15\nC;X10;K0\nC;X11;K0\nC;X12;K0\nC;X13;K\"BHbd,BHbz\"\nC;X14;K1\n"
    "E\n";

static UnitAbilities_t const aa_khan = { .abilList = "Awrs" }, aa_both = { .abilList = "Awrs,ACsh" };
static UnitAbilities_t const aa_hush = { .abilList = "ACsi" }, aa_snow = { .abilList = "ACbz" };
static UnitWeapons_t const aa_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const aa_hero = { .strength = 20, .agility = 10, .intelligence = 15 };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } aaWorld_t;

/* Player AA_BOT is a computer whose AI script runs; AA_FOE and player 0 are humans. */
static aaWorld_t aa_begin(void) {
    aaWorld_t w = { parse_slk_string(aa_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[AA_FOE].playerType = kPlayerTypeHuman;
    info->players[AA_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[AA_BOT].ps.number = AA_BOT;
    T_ASSERT(G_BotStart(&game.clients[AA_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void aa_end(aaWorld_t w) {
    G_BotStop(AA_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack on ground and air units when `armed`. */
static edict_t *aa_unit(uint32_t class_id, vec2_t at, uint32_t player, bool armed, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, at.x, at.y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AA_LIFE;
    unit->mana.value = unit->mana.max_value = AA_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    if (armed) unit->data.UnitWeapons = &aa_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE,
        .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* An unarmed enemy footman of the human player, so only the caster's side decides what happens. */
static edict_t *aa_foe(float x, float y) {
    return aa_unit(AA('h', 'f', 'o', 'o'), MAKE(vec2_t, x, y), AA_FOE, false, NULL);
}

/* A Centaur Khan, the creep that carries War Stomp, at the origin. */
static edict_t *aa_khan_of(uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *khan = aa_unit(AA('n', 'c', 'n', 'k'), MAKE(vec2_t, 0, 0), player, true, abilities);
    G_CreepGuardInit(khan);
    return khan;
}

static void aa_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool aa_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* Runs until `unit` has hurt `target`, the proof that its attack is under way, and says whether it got there. */
static bool aa_first_hit(edict_t *unit, edict_t *target) {
    FOR_LOOP(i, AA_FIGHT) {
        if (target->health.value < target->health.max_value) break;
        aa_run(1);
    }
    return target->health.value < target->health.max_value && aa_attacks(unit, target);
}

/* Runs until `target` carries `status`, AA_WAIT frames at most, and says whether it got there. */
static bool aa_gets(edict_t *target, uint32_t status) {
    FOR_LOOP(i, AA_WAIT) {
        if (unit_findstatus(target, status)) break;
        aa_run(1);
    }
    return unit_findstatus(target, status) != NULL;
}

/* A Centaur Khan of Neutral Hostile with three enemy land units inside its War Stomp, the fewest 1.29.2 stomps
 * (#674, t_ai_cast_area_count.c), stuns all three, pays the row's cost, and goes on with its attack in its guard's
 * combat phase. */
TEST(wc3_ai_cast_area, creep_centaur_khan_stomps_three_enemies_and_stays_in_combat) {
    aaWorld_t w = aa_begin();
    edict_t *khan = aa_khan_of(PLAYER_NEUTRAL_AGGRESSIVE, &aa_khan), *one = aa_foe(90, 0), *two = aa_foe(60, 120);
    edict_t *three = aa_foe(60, -120);
    float hits;

    T_ASSERT(aa_first_hit(khan, one));
    T_ASSERT(aa_gets(one, AA_STUN));
    T_NOT_NULL(unit_findstatus(two, AA_STUN));
    T_NOT_NULL(unit_findstatus(three, AA_STUN));
    T_FEQ(khan->mana.value, AA_MANA - AA_STOMP_COST, 0.5f);
    T_ASSERT(!S_SpellCooldownReady(khan, AA_STOMP));
    T_EQ(khan->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    T_ASSERT(aa_attacks(khan, one));

    hits = one->health.value;
    aa_run(AA_FIGHT);
    T_ASSERT(one->health.value < hits);
    T_EQ(khan->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    /* One stomp: the spell is on its 6 s cooldown for the rest of the test's fight. */
    T_FEQ(khan->mana.value, AA_MANA - AA_STOMP_COST, 1.0f);
    aa_end(w);
}

/* The computer's Tauren Chieftain sends Shockwave along the hero it fights: the wave also reaches the unit that
 * stands behind the hero on the same line, far outside the Chieftain's own reach. */
TEST(wc3_ai_cast_area, computer_tauren_chieftain_sends_shockwave_through_its_target) {
    aaWorld_t w = aa_begin();
    edict_t *chief = aa_unit(AA('O', 't', 'c', 'h'), MAKE(vec2_t, 0, 0), AA_BOT, true, NULL);
    edict_t *hero = aa_foe(90, 0), *behind = aa_foe(400, 0), *aside = aa_foe(90, 300);
    float hits;

    chief->data.UnitBalance = hero->data.UnitBalance = &aa_hero;
    unit_learnability(chief, AA_WAVE);
    T_ASSERT(aa_first_hit(chief, hero));
    FOR_LOOP(i, AA_WAIT) {
        if (behind->health.value < AA_LIFE) break;
        aa_run(1);
    }
    T_FEQ(behind->health.value, AA_LIFE - AA_WAVE_HURT, 1.0f);
    T_FEQ(aside->health.value, AA_LIFE, 0.001f);
    T_FEQ(chief->mana.value, AA_MANA - AA_WAVE_COST, 0.5f);
    T_ASSERT(aa_attacks(chief, hero));

    hits = hero->health.value;
    aa_run(AA_FIGHT);
    T_ASSERT(hero->health.value < hits);
    T_ASSERT(aa_attacks(chief, hero));
    aa_end(w);
}

/* War Stomp and Shockwave reach land units only: with nothing but flyers in the fight, neither is cast. */
TEST(wc3_ai_cast_area, no_ground_spell_with_only_air_enemies) {
    aaWorld_t w = aa_begin();
    edict_t *khan = aa_khan_of(PLAYER_NEUTRAL_AGGRESSIVE, &aa_both), *one = aa_foe(90, 0), *two = aa_foe(60, 120);

    one->targtype = two->targtype = TARG_AIR;
    T_ASSERT(aa_first_hit(khan, one));
    aa_run(AA_FIGHT);
    T_FEQ(khan->mana.value, AA_MANA, 0.001f);
    T_NULL(unit_findstatus(one, AA_STUN));
    T_ASSERT(aa_attacks(khan, one));
    aa_end(w);
}

/* The same Khan in a human player's hands only attacks: the cast is the player's to order. */
TEST(wc3_ai_cast_area, human_players_unit_does_not_cast) {
    aaWorld_t w = aa_begin();
    edict_t *khan = aa_khan_of(0, &aa_both), *one = aa_foe(90, 0), *two = aa_foe(60, 120);

    T_ASSERT(aa_first_hit(khan, one));
    aa_run(AA_FIGHT);
    T_FEQ(khan->mana.value, AA_MANA, 0.001f);
    T_NULL(unit_findstatus(one, AA_STUN));
    T_NULL(unit_findstatus(two, AA_STUN));
    aa_end(w);
}

/* One ordinary unit is not worth an area spell; one hero is. */
TEST(wc3_ai_cast_area, a_lone_unit_is_not_stomped_and_a_lone_hero_is) {
    aaWorld_t w = aa_begin();
    edict_t *khan = aa_khan_of(PLAYER_NEUTRAL_AGGRESSIVE, &aa_khan), *one = aa_foe(90, 0);

    T_ASSERT(aa_first_hit(khan, one));
    aa_run(AA_FIGHT);
    T_FEQ(khan->mana.value, AA_MANA, 0.001f);
    T_NULL(unit_findstatus(one, AA_STUN));

    one->data.UnitBalance = &aa_hero;
    T_ASSERT(aa_gets(one, AA_STUN));
    T_FEQ(khan->mana.value, AA_MANA - AA_STOMP_COST, 0.5f);
    aa_end(w);
}

/* A spell with a round area at a point is cast on the unit the caster is attacking and reaches its neighbour,
 * and is not cast again on units that are still silenced, although its cooldown is long over. */
TEST(wc3_ai_cast_area, silence_covers_the_attack_target_and_is_not_repeated_while_it_lasts) {
    static UnitAbilities_t const target_abilities = { .abilList = "Ahea" };
    aaWorld_t w = aa_begin();
    edict_t *caster = aa_unit(AA('n', 'c', 'n', 'k'), MAKE(vec2_t, 0, 0), AA_BOT, true, &aa_hush);
    edict_t *one = aa_foe(90, 0), *two = aa_foe(300, 0), *out = aa_foe(90, 500);
    one->data.UnitAbilities = two->data.UnitAbilities = out->data.UnitAbilities = &target_abilities;

    T_ASSERT(aa_first_hit(caster, one));
    T_ASSERT(aa_gets(one, AA('B', 'N', 's', 'i')));
    T_NOT_NULL(unit_findstatus(two, AA('B', 'N', 's', 'i')));
    T_NULL(unit_findstatus(out, AA('B', 'N', 's', 'i')));
    T_FEQ(caster->mana.value, AA_MANA - AA_HUSH_COST, 0.5f);

    aa_run(AA_FIGHT); /* four seconds: three cooldowns of the fixture's Silence, inside its 40 s buff */
    T_ASSERT(S_SpellCooldownReady(caster, AA_HUSH));
    T_FEQ(caster->mana.value, AA_MANA - AA_HUSH_COST, 1.0f);
    T_ASSERT(aa_attacks(caster, one));
    aa_end(w);
}

/* A creep's channelled Blizzard is cast on the unit it fights and its neighbour, and the channel holds instead of
 * the attack: t_ai_cast_channel.c follows the channel to its end. */
TEST(wc3_ai_cast_area, channelled_blizzard_is_cast_and_held) {
    aaWorld_t w = aa_begin();
    edict_t *caster = aa_khan_of(PLAYER_NEUTRAL_AGGRESSIVE, &aa_snow), *one = aa_foe(90, 0), *two = aa_foe(60, 120);

    (void)two;
    aa_run(AA_WAIT); /* it casts as it takes the Footmen on, before its first swing (#912) */
    T_FEQ(caster->mana.value, AA_MANA - AA_SNOW_COST, 0.5f);
    T_ASSERT(S_SpellIsChanneling(caster));
    T_ASSERT(!aa_attacks(caster, one));
    aa_end(w);
}

#endif
