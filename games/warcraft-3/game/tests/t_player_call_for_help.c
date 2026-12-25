#ifdef BZ_TESTS
/*
 * t_player_call_for_help.c — a player's idle units answer a hit on one of their own.
 *
 * Units\MiscGame.txt has two radii: CreepCallForHelp ("Combat - Call For Help Range, Creeps") and CallForHelp
 * ("Combat - Call For Help Range"), both 600 in 1.29.2. The engine read only the first, so a Footman shot from
 * beyond his neighbours' acquisition range fought alone while they stood beside him. Covered: an idle unit of the
 * victim's player inside the radius attacks the attacker and walks back to its Stop point afterwards; a unit beyond
 * the radius, on Hold Position, under an explicit order, already fighting, unable to hit the attacker, or owned by
 * a passive ally stays as it is; a gathering worker keeps gathering; the radius is the Misc value, which a map can
 * change. What 1.29.2 measured for allies, workers and acquisition range 0 is in t_ally_call_for_help.c.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define CH_ACQUIRE 500.0f // world units; the Footman's acquire cell in UnitWeapons.slk
#define CH_VICTIM 100.0f // world x; the Footman that is hit
#define CH_NEAR 400.0f // world x; 300 from the victim, inside [Misc] CallForHelp (600)
#define CH_ENEMY 1100.0f // world x; 1000 from the victim and 700 from CH_NEAR, beyond CH_ACQUIRE of both
#define CH_REACH 1150.0f // world units; the Mortar Team's range, enough to hit the victim from CH_ENEMY
#define CH_OWNER 0u // player slot; the Footmen's owner
#define CH_FOE 1u // player slot; the attacker's owner, at war with CH_OWNER
#define CH_ALLY 2u // player slot; allied with CH_OWNER both ways

/* A unit for `owner` at x on the y=0 line with one ground weapon of `range`, standing idle under the scheduler. */
static edict_t *ch_unit(float x, uint32_t owner, float range) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 300;
    ent->health.value = ent->health.max_value = 500;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = range;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = CH_ACQUIRE;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* The victim, and the ranged enemy that hits it from outside everyone's acquisition range. */
typedef struct { edict_t *victim, *enemy; stbIniCache_t misc; } helpFix_t;

static void ch_setup(helpFix_t *fix, cstring_t misc) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 3)
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    level.alliances[CH_OWNER][CH_ALLY] = level.alliances[CH_ALLY][CH_OWNER] = 1u << ALLIANCE_PASSIVE;
    fix->misc = game.config.misc;
    game.config.misc = (stbIniCache_t){ 0 };
    if (misc) Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    fix->victim = ch_unit(CH_VICTIM, CH_OWNER, 30.0f);
    fix->enemy = ch_unit(CH_ENEMY, CH_FOE, CH_REACH);
}

/* A person or a computer plays the victim's side, as the map's load sets it. */
static void ch_owner_is(playerType_t type) {
    ((mapInfo_t *)level.mapinfo)->players[CH_OWNER].playerType = type;
    game.clients[CH_OWNER].jass.controller = type == kPlayerTypeComputer;
}

static void ch_done(helpFix_t *fix) {
    ch_owner_is(kPlayerTypeHuman);
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = fix->misc;
    reset_entities(); setup_test_world();
}

static void ch_run(uint32_t ms) {
    FOR_LOOP(i, ms / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

static bool ch_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* The production hit: the enemy's shot lands on the victim, who survives it. */
static void ch_hit(helpFix_t *fix) { T_Damage(fix->victim, fix->enemy, 10); }

TEST(wc3_player_call_for_help, idle_neighbor_attacks_the_attacker_and_returns) {
    helpFix_t fix;
    edict_t *mate;
    ch_setup(&fix, NULL);
    mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    order_stop(mate);
    /* A second of idle scans: the enemy is beyond the acquisition range, so nobody moves by himself. */
    ch_run(1000);
    T_ASSERT(!ch_attacks(mate, fix.enemy));
    T_FEQ(mate->s.origin2.x, CH_NEAR, 0.001f);
    ch_hit(&fix);
    T_ASSERT(ch_attacks(mate, fix.enemy));
    T_EQ(mate->orders->guard_state, GUARD_COMBAT);
    /* He closes in through the scheduler; once the enemy is dead he walks back to where he was called, 48 short of it. */
    ch_run(1000);
    T_ASSERT(mate->s.origin2.x > CH_NEAR + 100.0f);
    T_ASSERT(ch_attacks(mate, fix.enemy));
    T_Damage(fix.enemy, mate, (int)fix.enemy->health.value + 100);
    T_ASSERT(M_IsDead(fix.enemy));
    T_EQ(mate->orders->guard_state, GUARD_RETURNING);
    ch_run(4000);
    T_EQ(mate->orders->guard_state, GUARD_NONE);
    T_FEQ(mate->s.origin2.x, CH_NEAR + 48, 3.0f);
    ch_done(&fix);
}

/* The call is one fan-out per hit: a helper is not a victim, so units beyond the radius are not chained in. */
TEST(wc3_player_call_for_help, unit_beyond_the_radius_stays) {
    helpFix_t fix;
    edict_t *far;
    ch_setup(&fix, NULL);
    far = ch_unit(CH_VICTIM - 700.0f, CH_OWNER, 30.0f);
    ch_hit(&fix);
    T_ASSERT(!ch_attacks(far, fix.enemy));
    T_ASSERT(far->currentmove->think == ai_stand);
    ch_done(&fix);
}

TEST(wc3_player_call_for_help, hold_position_is_not_overridden) {
    helpFix_t fix;
    edict_t *mate;
    ch_setup(&fix, NULL);
    mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    T_ASSERT(S_HoldPosition(mate));
    ch_hit(&fix);
    ch_run(1000);
    T_ASSERT(!ch_attacks(mate, fix.enemy));
    T_ASSERT(mate->orders->holding_position);
    T_FEQ(mate->s.origin2.x, CH_NEAR, 0.001f);
    ch_done(&fix);
}

/* A unit walking under an order and a unit fighting somebody else keep what they are doing. */
TEST(wc3_player_call_for_help, explicit_order_and_running_fight_are_kept) {
    helpFix_t fix;
    edict_t *walker, *fighter, *other;
    ch_setup(&fix, NULL);
    walker = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    fighter = ch_unit(CH_VICTIM + 100.0f, CH_OWNER, 30.0f);
    other = ch_unit(CH_VICTIM + 150.0f, CH_FOE, 30.0f);
    order_move(walker, Waypoint_add(&MAKE(vec2_t, CH_VICTIM - 400.0f, 0)));
    order_attack(fighter, other);
    T_ASSERT(walker->currentmove->proc == CAbilityMove);
    T_ASSERT(ch_attacks(fighter, other));
    ch_hit(&fix);
    T_ASSERT(walker->currentmove->proc == CAbilityMove);
    T_ASSERT(ch_attacks(fighter, other));
    ch_done(&fix);
}

/* The same target checks automatic acquisition makes: a ground weapon does not answer an attacker in the air, and an
 * unarmed unit answers nobody. A script's acquisition range of 0 does not keep a unit out (t_ally_call_for_help.c). */
TEST(wc3_player_call_for_help, unit_that_cannot_hit_the_attacker_stays) {
    helpFix_t fix;
    edict_t *mate, *unarmed;
    ch_setup(&fix, NULL);
    mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    unarmed = ch_unit(CH_NEAR - 100.0f, CH_OWNER, 30.0f);
    unarmed->unit_state->attack1 = (unitAttack_t){ 0 };
    fix.enemy->targtype = TARG_AIR;
    ch_hit(&fix);
    T_ASSERT(!ch_attacks(mate, fix.enemy));
    T_ASSERT(!ch_attacks(unarmed, fix.enemy));
    fix.enemy->targtype = TARG_GROUND;
    ch_hit(&fix);
    T_ASSERT(ch_attacks(mate, fix.enemy));
    T_ASSERT(!ch_attacks(unarmed, fix.enemy));
    ch_done(&fix);
}

/* An ally with a passive alliance alone does not answer (one that answers help requests does:
 * t_ally_call_for_help.c). Friendly damage calls nobody. */
TEST(wc3_player_call_for_help, only_the_victims_own_units_answer_an_enemy) {
    helpFix_t fix;
    edict_t *mate, *ally;
    ch_setup(&fix, NULL);
    mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    ally = ch_unit(CH_NEAR - 100.0f, CH_ALLY, 30.0f);
    T_Damage(fix.victim, ally, 10);
    T_ASSERT(!ch_attacks(mate, ally));
    ch_hit(&fix);
    T_ASSERT(ch_attacks(mate, fix.enemy));
    T_ASSERT(!ch_attacks(ally, fix.enemy));
    ch_done(&fix);
}

/* The radius is [Misc] CallForHelp, so a map's war3mapMisc.txt changes it; 0 turns the call off. */
TEST(wc3_player_call_for_help, radius_is_the_misc_value) {
    helpFix_t fix;
    edict_t *mate;
    ch_setup(&fix, "[Misc]\nCallForHelp=250\nCreepCallForHelp=900\n");
    mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    ch_hit(&fix);
    T_ASSERT(!ch_attacks(mate, fix.enemy));
    ch_done(&fix);

    ch_setup(&fix, "[Misc]\nCallForHelp=0\n");
    mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    ch_hit(&fix);
    T_ASSERT(!ch_attacks(mate, fix.enemy));
    ch_done(&fix);

    ch_setup(&fix, "[Misc]\nCallForHelp=850\n");
    mate = ch_unit(CH_VICTIM - 800.0f, CH_OWNER, 30.0f);
    ch_hit(&fix);
    T_ASSERT(ch_attacks(mate, fix.enemy));
    ch_done(&fix);
}

/* However often a unit is hit, it calls once in three seconds, and one of a computer twice a second, whether a script runs
 * for it or not (0x67e330, ally-defend.j). Ours called at each hit. */
TEST(wc3_player_call_for_help, a_unit_calls_once_in_three_seconds) {
    FOR_LOOP(human, 2) {
        helpFix_t fix;
        uint32_t const pause = human ? 3000 : 500;
        ch_setup(&fix, NULL);
        ch_owner_is(human ? kPlayerTypeHuman : kPlayerTypeComputer);
        ch_hit(&fix);
        edict_t *mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
        level.time += pause - FRAMETIME;
        ch_hit(&fix);
        T_ASSERT(!ch_attacks(mate, fix.enemy));
        level.time += FRAMETIME;
        ch_hit(&fix);
        T_ASSERT(ch_attacks(mate, fix.enemy));
        ch_done(&fix);
    }
}

/* A computer's unit is heard 900 away, whatever [Misc] says (0x694290; guard-friend-850 and -1000 in ai-item-rules.j). Ours
 * took CallForHelp's 600 for it too. */
TEST(wc3_player_call_for_help, a_computers_unit_is_heard_farther) {
    static struct { float away; bool comes; } const cases[] = {
        { 850, true },
        { 900, true },
        { 901, false },
    };
    FOR_LOOP(human, 2) FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        helpFix_t fix;
        ch_setup(&fix, human ? NULL : "[Misc]\nCallForHelp=250\n");
        ch_owner_is(human ? kPlayerTypeHuman : kPlayerTypeComputer);
        edict_t *mate = ch_unit(CH_VICTIM - cases[i].away, CH_OWNER, 30.0f);
        ch_hit(&fix);
        T_EQ(ch_attacks(mate, fix.enemy), !human && cases[i].comes);
        ch_done(&fix);
    }
}

/* Nobody goes for an attacker whom their player does not see (0x67fb80): three idle Footmen of 1.29.2's let one in the fog
 * strike the hall beside them four times (ai-home-army.j, scene 17). Ours went to him at the first. A shot lights the place it
 * comes from, and they go. */
TEST(wc3_player_call_for_help, nobody_goes_for_one_in_the_fog) {
    static struct { float sight; bool shot; } const cases[] = {
        { 400, false },
        { 900, false },
        { 400, true },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        helpFix_t fix;
        ch_setup(&fix, NULL);
        edict_t *mate = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
        mate->runtime.sight_radius.day = mate->runtime.sight_radius.night = cases[i].sight;
        fix.victim->runtime.sight_radius = mate->runtime.sight_radius;
        G_FowInit();
        FOR_LOOP(p, 2) G_FowConnectPlayer(p);
        G_FowUpdate();
        if (cases[i].shot) S_RevealShot(fix.enemy, fix.victim);
        T_EQ(G_FowPlayerCanHoverEntity(CH_OWNER, fix.enemy), i > 0);
        ch_hit(&fix);
        T_EQ(ch_attacks(mate, fix.enemy), i > 0);
        G_FowShutdown();
        ch_done(&fix);
    }
}

/* A Peasant on his way into the mine is under the Harvest order, armed or not. */
TEST(wc3_player_call_for_help, gathering_worker_keeps_gathering) {
    static char const mine_data[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Data11\"\nC;Y1;X4;K\"Data12\"\nC;Y1;X5;K\"Data13\"\n"
        "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\nC;Y2;X3;K12500\nC;Y2;X4;K1\nC;Y2;X5;K1\nE\n";
    static UnitAbilities_t const mine_abilities = { .abilList = "Agld" }, worker_abilities = { .abilList = "Ahar" };
    helpFix_t fix;
    edict_t *worker, *idle, *mine;
    slkTestData_t *rows = parse_slk_string(mine_data), *old;
    umove_t const *gather;
    ch_setup(&fix, NULL);
    old = G_SetSLKRows("AbilityData", rows);
    worker = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    idle = ch_unit(CH_NEAR, CH_OWNER, 30.0f);
    idle->s.origin2.y = idle->s.origin.y = 100.0f;
    gi.LinkEntity(idle);
    worker->data.UnitAbilities = idle->data.UnitAbilities = &worker_abilities;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), CH_NEAR, -400.0f);
    mine->data.UnitAbilities = &mine_abilities;
    mine->resources = 1000;
    mine->health.value = mine->health.max_value = 1000.0f;
    T_ASSERT(G_IssueUnitTargetOrder(worker, "harvest", mine, false, 0));
    gather = worker->currentmove;
    T_ASSERT(gather && gather->think != ai_stand);
    ch_hit(&fix);
    T_ASSERT(!ch_attacks(worker, fix.enemy));
    T_ASSERT(worker->currentmove == gather);
    /* A unit with Harvest but no UNIT_TYPE_PEON classification and nothing to do is an idle armed unit like any
     * other; a real worker (a Peasant, type "peon") never answers (t_ally_call_for_help.c). */
    T_ASSERT(ch_attacks(idle, fix.enemy));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    ch_done(&fix);
}

#endif
