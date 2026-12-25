#ifdef BZ_TESTS
/*
 * t_target_choice.c: whom a unit takes on by itself, and when it turns to another (target-choice.md).
 *
 * 1.29.2 weighs every enemy in range and takes the heaviest, the nearest of equal ones. A unit in a fight of its own
 * looks round again half a second after it took its target, then once a second, and a hit from a better enemy turns it
 * at once. Ours took the nearest of three classes and stayed with it. Everybody but the one that chooses is a dummy
 * here: it stands where it is and strikes nobody.
 */
#include "t_utils.h"
#include "../skills/attack_lost.h"
#include "../units/call_for_help.h"
#include "../units/creep_camp.h"
#include "../units/target_choice.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define TGC_RANGE 500.0f // world units; how far the unit that chooses looks while it fights nobody
#define TGC_FORT 3u // UnitBalance.defType index for Fortified
#define TGC_ENEMY 1u // player slot; an enemy of player 0's
#define TGC_THIRD 2u // player slot; an enemy of both others

static void tgc_world(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 3) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
}

/* A standing Footman with a blade that reaches 90. */
static edict_t *tgc_dummy(uint32_t owner, float x, float y) {
    edict_t *ent = make_combat_unit(MAKEFOURCC('h','f','o','o'), 5000, x, y);
    ent->s.player = owner;
    ent->targtype = TARG_GROUND;
    ent->unitinfo.MoveSpeed = 270;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90, .cooldown = 1,
        .damageBase = 1, .targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE);
    ent->runtime.acquisition_range = TGC_RANGE;
    gi.LinkEntity(ent);
    return ent;
}

/* One that a script has paused counts as unarmed. */
static edict_t *tgc_paused(uint32_t owner, float x, float y) {
    edict_t *ent = tgc_dummy(owner, x, y);
    G_SetUnitFlag(ent, UNIT_FLAG_PAUSED, true);
    return ent;
}

/* An armed one that cannot hit who stands on the ground: worth more than an unarmed one, less than one that can. */
static edict_t *tgc_flak(uint32_t owner, float x, float y) {
    edict_t *ent = tgc_dummy(owner, x, y);
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_AIR;
    return ent;
}

/* The one that chooses. */
static edict_t *tgc_chooser(uint32_t owner) {
    edict_t *ent = tgc_dummy(owner, 0, 0);
    ent->movetype = MOVETYPE_STEP;
    ent->think = monster_think;
    return ent;
}

static edict_t *tgc_building(uint32_t type, uint32_t owner, float x) {
    edict_t *ent = make_combat_unit(type, 500, x, 0);
    ent->s.player = owner;
    ent->targtype = TARG_STRUCTURE;
    ent->s.flags |= EF_BUILDING;
    ent->runtime.flags |= UNIT_BALANCE_BUILDING;
    ent->aiflags |= AI_IMMOBILE;
    ent->unit_state->defense_type = TGC_FORT;
    gi.LinkEntity(ent);
    return ent;
}

static void tgc_put(edict_t *ent, float x, float y) {
    ent->s.origin2 = MAKE(vec2_t, x, y);
    ent->s.origin.x = x, ent->s.origin.y = y;
    gi.LinkEntity(ent);
}

/* Lets the time go on to `when`, and says whether `unit` fought `whom` all the while. */
static bool tgc_keeps(edict_t *unit, edict_t const *whom, uint32_t when) {
    bool same = unit->goalentity == whom;
    while (level.time < when) {
        level.time += FRAMETIME;
        G_RunEntities();
        same &= unit->goalentity == whom;
    }
    return same;
}

TEST(wc3_target_choice, who_fights_us_comes_first_and_who_fights_our_enemy_last) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *mate = tgc_dummy(0, 0, 100);
    edict_t *idle = tgc_dummy(TGC_ENEMY, 250, 0), *foe = tgc_dummy(TGC_ENEMY, 350, 0);
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == idle);
    order_attack(foe, mate);
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == foe);
    order_attack(idle, me);
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == idle);
    order_attack(idle, tgc_dummy(TGC_THIRD, 700, 0));
    unit_stand(foe);
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == foe);
}

/* A Mortar Team, a Meat Wagon: friends caught in the blast speak against a target, three of them forbid it. */
TEST(wc3_target_choice, a_shell_goes_where_it_spares_friends) {
    static UnitWeapons_t const any = { .attacksEnabled = 1, .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND } };
    static UnitWeapons_t const foes = { .attacksEnabled = 1,
        .attack1 = { .areaTargets = WC3_TARGET_FLAG_GROUND | WC3_SPLASH_FLAG_ENEMY } };
    tgc_world();
    edict_t *me = tgc_chooser(0), *near_one = tgc_dummy(TGC_ENEMY, 200, 0), *alone = tgc_dummy(TGC_ENEMY, 400, 0);
    me->unit_state->attack1.weapon = WPN_ARTILLERY;
    me->unit_state->attack1.areaFull = 80;
    me->unit_state->attack1.areaMedium = 100;
    me->data.UnitWeapons = &any;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == near_one);
    tgc_dummy(0, 200, 90);
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == alone);
    tgc_put(alone, 700, 0);
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == near_one);
    tgc_dummy(0, 200, -90);
    edict_t *third = tgc_dummy(0, 290, 0);
    T_NULL(G_FindNearestEnemy(me, TGC_RANGE));
    T_Damage(me, near_one, 1); /* its hit is not answered then, nor a friend's call against it */
    S_AttackCalled(me, near_one);
    T_NULL(me->goalentity);
    me->data.UnitWeapons = &foes; /* a shell that hurts enemies alone */
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == near_one);
    me->data.UnitWeapons = &any;
    G_DeferFreeEdict(third); /* removed by a script, and still linked until the frame ends */
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == near_one);
}

/* On Hold Position a unit takes whom its weapon reaches, and answers a hit from nobody else. */
TEST(wc3_target_choice, a_holder_takes_whom_it_reaches) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *foot = tgc_dummy(TGC_ENEMY, 200, 0);
    me->orders->holding_position = true;
    T_NULL(G_FindNearestEnemy(me, TGC_RANGE));
    T_Damage(me, foot, 1);
    T_NULL(me->goalentity);
    edict_t *paused = tgc_paused(TGC_ENEMY, 0, 80);
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == paused);
    me->orders->holding_position = false;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == foot);
}

/* A creep takes a flyer that hovers, lets one pass that goes its way or fights, and takes any for 3 s after a hit. */
TEST(wc3_target_choice, a_creep_lets_a_flyer_pass) {
    tgc_world();
    edict_t *creep = tgc_chooser(PLAYER_NEUTRAL_AGGRESSIVE), *bird = tgc_dummy(0, 200, 0), *foot = tgc_dummy(0, 300, 0);
    G_CreepGuardInit(creep);
    creep->unit_state->attack1.targetsAllowed |= WC3_TARGET_FLAG_AIR;
    bird->targtype = TARG_AIR;
    bird->aiflags |= AI_FLYING;
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == bird);
    order_attack(bird, tgc_dummy(PLAYER_NEUTRAL_AGGRESSIVE, 200, 80));
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == foot);
    creep->hurt_time = level.time;
    level.time += 2900;
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == bird);
    level.time += 100;
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == foot);
}

/* An idle creep is left alone from farther than it would come itself. One that fights or goes somewhere is not. */
TEST(wc3_target_choice, an_idle_creep_is_taken_within_its_own_range) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *creep = tgc_dummy(PLAYER_NEUTRAL_AGGRESSIVE, 400, 0);
    creep->runtime.acquisition_range = 200;
    T_NULL(G_FindNearestEnemy(me, TGC_RANGE));
    creep->runtime.acquisition_range = 420;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == creep);
    creep->runtime.acquisition_range = 200;
    order_attack(creep, tgc_dummy(0, 420, 100));
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == creep);
    unit_stand(creep);
    me->aiflags |= AI_IMMOBILE; /* a tower takes whatever it reaches */
    me->unit_state->attack1.range = 450;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == creep);
}

/* A creep of level 7 goes for the hurt one, unless it reaches another from where it stands; one of level 6 does not care. */
TEST(wc3_target_choice, a_strong_creep_goes_for_the_hurt) {
    tgc_world();
    level.setup.difficulty = 1;
    edict_t *creep = tgc_chooser(PLAYER_NEUTRAL_AGGRESSIVE);
    edict_t *sound = tgc_dummy(0, 200, 0), *hurt = tgc_dummy(0, 300, 0);
    creep->runtime.flags |= UNIT_BALANCE_RESTATED;
    creep->runtime.level = 6;
    hurt->health.value = 80;
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == sound);
    creep->runtime.level = 7;
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == hurt);
    tgc_put(sound, 80, 0);
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == sound);
}

/* What a creep does not go for: a building more than 1500 from the place it guards. */
TEST(wc3_target_choice, a_creep_leaves_a_far_building_alone) {
    tgc_world();
    edict_t *creep = tgc_chooser(PLAYER_NEUTRAL_AGGRESSIVE), *farm = tgc_building(MAKEFOURCC('h','h','o','u'), 0, 200);
    G_CreepGuardInit(creep);
    creep->orders->creep_guard_origin.x = -1200;
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == farm);
    creep->orders->creep_guard_origin.x = -1400;
    T_NULL(G_FindNearestEnemy(creep, TGC_RANGE));
}

/* A computer knows a Farm from a Barracks, unless the game is easy or the computer is. */
TEST(wc3_target_choice, a_computer_knows_the_buildings) {
    tgc_world();
    gameClient_t *client = &game.clients[0];
    uint32_t const controller = client->jass.controller, strength = client->jass.ai_difficulty;
    edict_t *me = tgc_chooser(0), *barracks = tgc_building(MAKEFOURCC('h','b','a','r'), TGC_ENEMY, 200);
    edict_t *farm = tgc_building(MAKEFOURCC('h','h','o','u'), TGC_ENEMY, 300);
    level.setup.difficulty = 2;
    client->jass.controller = 0;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == barracks);
    client->jass.controller = 1;
    client->jass.ai_difficulty = WC3_AI_DIFFICULTY_NORMAL;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == farm);
    client->jass.ai_difficulty = WC3_AI_DIFFICULTY_NEWBIE;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == barracks);
    client->jass.ai_difficulty = WC3_AI_DIFFICULTY_NORMAL;
    level.setup.difficulty = 0;
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == barracks);
    client->jass.controller = controller, client->jass.ai_difficulty = strength;
}

/* A computer and a creep take a Serpent Ward for a unit that walks, which counts more than one that stands. */
TEST(wc3_target_choice, a_creep_goes_for_a_serpent_ward) {
    tgc_world();
    edict_t *creep = tgc_chooser(PLAYER_NEUTRAL_AGGRESSIVE), *still = tgc_dummy(0, 200, 0), *ward = tgc_dummy(0, 300, 0);
    still->aiflags |= AI_IMMOBILE;
    ward->aiflags |= AI_IMMOBILE;
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == still);
    ward->class_id = MAKEFOURCC('o','s','p','1');
    T_ASSERT(G_FindNearestEnemy(creep, TGC_RANGE) == ward);
}

/* The looks of a unit that fights: 0.5 s after it took its target, then one a second. */
TEST(wc3_target_choice, a_fighter_looks_round_after_half_a_second_and_then_each_second) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *paused = tgc_paused(TGC_ENEMY, 80, 0);
    order_attack(me, paused);
    T_ASSERT(tgc_keeps(me, paused, 1200));
    edict_t *flak = tgc_flak(TGC_ENEMY, 0, 80);
    T_ASSERT(tgc_keeps(me, paused, 1400));
    tgc_keeps(me, NULL, 1500);
    T_ASSERT(me->goalentity == flak);
    edict_t *foot = tgc_dummy(TGC_ENEMY, 0, -80);
    T_ASSERT(tgc_keeps(me, flak, 2400));
    tgc_keeps(me, NULL, 2500);
    T_ASSERT(me->goalentity == foot);
    order_attack(tgc_dummy(TGC_ENEMY, 40, 0), me); /* nearer and at my throat, but the one I fight and reach is worth more */
    T_ASSERT(tgc_keeps(me, foot, 5000));
}

/* It asks half as far as an idle one, and one its player or a script told to attack asks nobody. */
TEST(wc3_target_choice, a_fighter_looks_half_as_far) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *paused = tgc_paused(TGC_ENEMY, 80, 0), *armed = tgc_dummy(TGC_ENEMY, 0, 300);
    order_attack(me, paused);
    T_ASSERT(tgc_keeps(me, paused, 4000));
    tgc_put(armed, 0, 240);
    tgc_keeps(me, NULL, 5000);
    T_ASSERT(me->goalentity == armed);
    T_ASSERT(S_OrderAttack(me, paused));
    T_ASSERT(tgc_keeps(me, paused, 7000));
}

static bool tgc_goes_round(edict_t const *unit) {
    wc3LocalRoute_t const *route = &unit->movement->local_route;
    return route->valid && route->dynamic_detour && route->goal == unit->goalentity;
}

/* A line of its own shuts the way, so it goes round. All along the line another enemy is the nearest: turning to each, it
 * walked up and down behind the line for good. A better one is worth the turn, and the way round to that one is looked for
 * at once, not after 0.8 s against the backs of the line. */
TEST(wc3_target_choice, one_that_goes_round_a_line_leaves_its_target_only_for_a_better_one) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *paused = tgc_paused(TGC_ENEMY, 310, 0);
    me->unitinfo.MoveSpeed = 100;
    me->collision = 31;
    FOR_LOOP(i, 5) {
        edict_t *mate = tgc_dummy(0, 150, -128.0f + 64.0f * i);
        mate->collision = 31;
        mate->s.model = 1;
        gi.LinkEntity(mate);
    }
    order_attack(me, paused);
    tgc_paused(TGC_ENEMY, 240, 0);
    T_ASSERT(tgc_keeps(me, paused, 1600));
    T_ASSERT(tgc_goes_round(me));
    edict_t *armed = tgc_flak(TGC_ENEMY, 240, 0);
    T_ASSERT(tgc_keeps(me, paused, 2400));
    tgc_keeps(me, NULL, 2600);
    T_ASSERT(me->goalentity == armed && tgc_goes_round(me));
}

/* Another target undoes a swing short of its hit, and the wait for the next one with it. */
TEST(wc3_target_choice, a_new_target_undoes_the_swing) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *paused = tgc_paused(TGC_ENEMY, 80, 0);
    me->unit_state->attack1.damagePoint = 0.8f;
    me->unit_state->attack1.cooldown = 3;
    order_attack(me, paused);
    tgc_dummy(TGC_ENEMY, 80, 20);
    tgc_keeps(me, NULL, 1400);
    T_ASSERT(me->goalentity == paused && me->wait > 0 && me->unit_state->attack_cooldown_end_time > level.time);
    tgc_keeps(me, NULL, 1500);
    T_ASSERT(me->goalentity != paused);
    edict_t *armed = me->goalentity;
    tgc_keeps(me, NULL, 2600);
    T_FEQ(paused->health.value, 5000, 0.01f);
    T_ASSERT(armed->health.value < 5000);
}

/* A hit: from a better one, or from as good a one that is nearer, and not from a worse one. */
TEST(wc3_target_choice, a_hit_turns_a_fighter_to_a_better_enemy) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *flak = tgc_flak(TGC_ENEMY, 80, 0), *paused = tgc_paused(TGC_ENEMY, 0, -80);
    edict_t *foot = tgc_dummy(TGC_ENEMY, 0, 300), *nearer = tgc_dummy(TGC_ENEMY, 0, 200);
    order_attack(me, flak);
    T_Damage(me, paused, 1);
    T_ASSERT(me->goalentity == flak);
    T_Damage(me, foot, 1);
    T_ASSERT(me->goalentity == foot);
    T_Damage(me, nearer, 1);
    T_ASSERT(me->goalentity == nearer);
    T_Damage(me, foot, 1);
    T_ASSERT(me->goalentity == nearer);
    order_attack(me, flak);
    G_SetUnitFlag(me, UNIT_FLAG_PAUSED, true); /* one that cannot turn */
    T_Damage(me, foot, 1);
    G_SetUnitFlag(me, UNIT_FLAG_PAUSED, false);
    T_ASSERT(me->goalentity == flak);
    T_ASSERT(S_OrderAttack(me, paused));
    T_Damage(me, foot, 1);
    T_ASSERT(me->goalentity == paused);
}

/* Who walks an attack-move fights nobody yet, and turns to whoever hits it. The place it goes to was taken for a unit of
 * Player 0's that it fights, so to him and his friends it was worth more than an enemy who stood nearer. */
TEST(wc3_target_choice, one_on_an_attack_moves_way_fights_nobody) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *idle = tgc_dummy(TGC_ENEMY, 250, 0), *walker = tgc_dummy(TGC_ENEMY, 350, 0);
    T_ASSERT(unit_issueorder(walker, "attack", &MAKE(vec2_t, 900, 0)));
    T_ASSERT(S_AttackMoveWalking(walker));
    T_ASSERT(G_FindNearestEnemy(me, TGC_RANGE) == idle);
    T_Damage(walker, me, 1);
    T_ASSERT(walker->goalentity == me);
}

/* A Zeppelin, a Wisp or an Obsidian Statue that goes with an army goes on. A hit, its own or a friend's, asked whether the
 * enemy was better than the place it goes to, and the game ended there: that place has none of a unit's state. */
TEST(wc3_target_choice, an_unarmed_one_on_an_attack_moves_way_goes_on) {
    tgc_world();
    edict_t *ship = tgc_chooser(0), *mate = tgc_dummy(0, 0, 100), *foe = tgc_dummy(TGC_ENEMY, 200, 0);
    memset(&ship->unit_state->attack1, 0, sizeof(ship->unit_state->attack1));
    T_ASSERT(unit_issueorder(ship, "attack", &MAKE(vec2_t, 900, 0)));
    edict_t const *const way = ship->goalentity;
    T_Damage(ship, foe, 1);
    G_UnitCallForHelp(mate, foe);
    T_ASSERT(S_AttackMoveWalking(ship) && ship->goalentity == way);
}

/* Unholy Frenzy as 1.29.2's row is shaped: 4 life a second for 45 s. */
static char const tgc_frenzy_slk[] =
    "ID;PWXL;N;EBB;Y2;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Rng1\"\n"
    "C;Y2;X1;K\"Auhf\"\nC;Y2;X2;K\"Auhf\"\nC;Y2;X3;K\"air,ground,organic\"\nC;Y2;X4;K45\nC;Y2;X5;K45\n"
    "C;Y2;X6;K0.75\nC;Y2;X7;K4\nC;Y2;X8;K\"BUhf\"\nC;Y2;X9;K500\nE\n";
static UnitAbilities_t const tgc_necromancer = { .abilList = "Auhf" };
static UnitBalance_t const tgc_no_regen = { .healthRegenType = "none" };

/* What a buff costs after its caster has left the world is a hit from nobody. A fighter asked whether nobody was the
 * better enemy, and the game ended there: seeds 2 and 8 of AMAI against the stock script (#2139). */
TEST(wc3_target_choice, a_buff_whose_caster_is_gone_turns_nobody) {
    slkTestData_t *rows = parse_slk_string(tgc_frenzy_slk), *old;
    tgc_world();
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *me = tgc_chooser(0), *foe = tgc_dummy(TGC_ENEMY, 80, 0), *necromancer = tgc_dummy(0, 0, -80);
    me->data.UnitBalance = (UnitBalance_t *)&tgc_no_regen; /* only the buff changes its life */
    necromancer->data.UnitAbilities = &tgc_necromancer;
    necromancer->mana.value = necromancer->mana.max_value = 500;
    T_ASSERT(S_CastUnitTargetSpell(necromancer, MAKEFOURCC('A','u','h','f'), me));
    order_attack(me, foe);
    T_ASSERT(tgc_keeps(me, foe, 3000));
    T_ASSERT(G_UnitStatusLevel(me, MAKEFOURCC('B','U','h','f')) > 0);
    G_FreeEdict(necromancer);
    float const life = me->health.value;
    T_ASSERT(tgc_keeps(me, foe, 6000));
    T_FEQ(me->health.value, life - 12, 0.01f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Nobody goes for one who hurt them from more than 2000 away, by a script or a long shot, called or hit. */
TEST(wc3_target_choice, a_hit_from_far_off_is_not_answered) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *foe = tgc_dummy(TGC_ENEMY, 900, 900);
    tgc_put(me, -900, -900);
    T_Damage(me, foe, 1);
    T_NULL(me->goalentity);
    S_AttackCalled(me, foe);
    T_NULL(me->goalentity);
    tgc_put(foe, 900, -900);
    T_Damage(me, foe, 1);
    T_ASSERT(me->goalentity == foe);
}

/* A call for help leaves the clock of the looks alone, as a hit does: the next one comes when an idle unit's would. */
TEST(wc3_target_choice, one_that_is_called_looks_when_it_was_due) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *paused = tgc_paused(TGC_ENEMY, 80, 0), *foot = tgc_dummy(TGC_ENEMY, 0, 80);
    uint32_t const due = level.time + AI_ACQUIRE_INTERVAL - (level.time + G_AcquirePhase(me)) % AI_ACQUIRE_INTERVAL;
    S_AttackCalled(me, paused);
    T_ASSERT(me->goalentity == paused);
    T_EQ(me->orders->target_look, due);
    tgc_keeps(me, NULL, due + FRAMETIME);
    T_ASSERT(me->goalentity == foot);
}

/* It also turns a unit that fights to a better enemy, in the way a hit does. Only who stood idle heard one. */
TEST(wc3_target_choice, a_call_turns_a_fighter_to_a_better_enemy) {
    tgc_world();
    edict_t *me = tgc_chooser(0), *mate = tgc_dummy(0, 0, 200), *flak = tgc_flak(TGC_ENEMY, 80, 0);
    edict_t *paused = tgc_paused(TGC_ENEMY, 0, 270), *foot = tgc_dummy(TGC_ENEMY, 0, 280);
    order_attack(me, flak);
    G_UnitCallForHelp(mate, paused);
    T_ASSERT(me->goalentity == flak);
    G_UnitCallForHelp(mate, foot);
    T_ASSERT(me->goalentity == foot);
    T_ASSERT(S_OrderAttack(me, flak));
    G_UnitCallForHelp(mate, foot);
    T_ASSERT(me->goalentity == flak);
}

/* #2979: so does the call of a camp. */
TEST(wc3_target_choice, a_camps_call_turns_a_creep_to_a_better_enemy) {
    tgc_world();
    edict_t *creep = tgc_chooser(PLAYER_NEUTRAL_AGGRESSIVE), *mate = tgc_dummy(PLAYER_NEUTRAL_AGGRESSIVE, 0, 200);
    G_CreepGuardInit(creep);
    G_CreepGuardInit(mate);
    G_CreepCampJoin(creep);
    G_CreepCampJoin(mate);
    edict_t *farm = tgc_building(MAKEFOURCC('h','h','o','u'), 0, 80), *foot = tgc_dummy(0, 0, 280);
    order_attack(creep, farm);
    G_CreepGuardAutoCombat(creep);
    T_Damage(mate, foot, 1);
    T_ASSERT(creep->goalentity == foot);
}

/* #2313: a creep that had taken a Farm leaves it for the Footman beside it, paused or not. It hacked away for good. */
TEST(wc3_target_choice, a_creep_leaves_the_farm_for_a_footman) {
    tgc_world();
    edict_t *creep = tgc_chooser(PLAYER_NEUTRAL_AGGRESSIVE), *farm = tgc_building(MAKEFOURCC('h','h','o','u'), 0, 80);
    G_CreepGuardInit(creep);
    order_attack(creep, farm);
    G_CreepGuardAutoCombat(creep);
    edict_t *foot = tgc_paused(0, 0, 200);
    T_ASSERT(tgc_keeps(creep, farm, 1400));
    tgc_keeps(creep, NULL, 1500);
    T_ASSERT(creep->goalentity == foot);
}

TEST(wc3_target_choice, a_save_keeps_the_time_of_the_next_look) {
    cstring_t const filename = Test_TempPath("wc3-target-choice.bin");
    tgc_world();
    edict_t *me = tgc_chooser(0), *foe = tgc_dummy(TGC_ENEMY, 80, 0);
    uint32_t const index = me - g_edicts;
    order_attack(me, foe);
    T_EQ(me->orders->target_look, 1500u);
    me->die = foe->die = unit_die; /* a save knows neither the fixture's death nor its row */
    me->data.UnitWeapons = foe->data.UnitWeapons = NULL;
    T_ASSERT(WriteGame(filename));
    me->orders->target_look = 0;
    T_ASSERT(ReadGame(filename));
    remove(filename);
    T_EQ(g_edicts[index].orders->target_look, 1500u);
}
#endif
