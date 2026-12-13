#ifdef BZ_TESTS

/* Autocast used to get its turn only in ai_stand, so a caster that had acquired a target, or that travelled by
 * attack-move as every computer army does, cast nothing until the fight was over. Each test here puts a caster
 * into that situation through the ordinary thinkers (acquisition, the attack loop, the attack-move walk) and runs
 * simulation frames: no test calls the autocast scheduler itself. */

#include "test.h"
#include "../skills/s_skills.h"

#define AC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AC_HEAL AC('A', 'h', 'e', 'a')
#define AC_SLOW AC('A', 's', 'l', 'o')
#define AC_BSLO AC('B', 's', 'l', 'o')
#define AC_HEALED 37.0f // hit points; the fixture's Heal amount, not the stock 25, so no constant can pass for it
#define AC_HURT 100.0f // hit points; what a wounded ally is left with, far enough below AC_LIFE for several heals
#define AC_LIFE 5000.0f // hit points; nothing dies of the casters' 10-damage attacks while a test runs
#define AC_WAIT 12 // frames; four 300 ms acquisition slots, the "few scheduler intervals" a cast may take
#define AC_FIGHT 40 // frames; two full 1.5 s weapon cooldowns, so a caster that still attacks lands another hit
/* The attack-move's line across the test world (x from -1024 to 1024): the flyer is in Slow's 700 range from the
 * start, the ground unit only after the Sorceress has walked well past the flyer. */
#define AC_START -900.0f // world x; where the Sorceress sets out
#define AC_FLYER -400.0f // world x; the enemy her ground attack cannot reach
#define AC_WALKER 650.0f // world x; the enemy she attacks, out of Slow's range until she is at -50
#define AC_GOAL 950.0f // world x; the attack-move's waypoint, behind the ground unit

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void order_attackmove(edict_t *self, edict_t *waypoint);

/* Heal and Slow as 1.29.2's AbilityData.slk has them (target lists, cost, cooldown, range, Slow's buff and
 * factors), except Heal's amount; and a Renew that repairs own structures from 128 away. */
static char const ac_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X4;K5\nC;X5;K1\nC;X6;K250\nC;X7;K37\nC;X9;K0\nC;X10;K0\nC;X11;K\"Bhea\"\n"
    "C;X1;Y3;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K\"air,ground,enemy\"\n"
    "C;X4;K50\nC;X5;K1\nC;X6;K700\nC;X7;K0.6\nC;X8;K0.25\nC;X9;K60\nC;X10;K10\nC;X11;K\"Bslo\"\n"
    "C;X1;Y4;K\"Aren\"\nC;X2;K\"Aren\"\nC;X3;K\"ground,structure,friend\"\nC;X6;K128\nC;X7;K1\nC;X8;K1\n"
    "E\n";

static UnitAbilities_t const ac_priest = { .abilList = "Ahea" }, ac_sorceress = { .abilList = "Aslo" };
static UnitAbilities_t const ac_worker = { .abilList = "Aren" };
static UnitWeapons_t const ac_weapons = { .attacksEnabled = 1 }; /* Attack 1 only, as both casters have it */

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } acWorld_t;

static acWorld_t ac_begin(void) {
    acWorld_t w = { parse_slk_string(ac_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void ac_end(acWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker. `weapon` WPN_NONE leaves it without an attack: a target that does
 * not hit back, or an ally that stays where it is. */
static edict_t *ac_unit(float x, uint32_t player, weaponType_t weapon, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(AC('h', 'f', 'o', 'o'), x, 0);
    unitAttack_t *attack = &unit->unit_state->attack1;
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AC_LIFE;
    unit->mana.value = unit->mana.max_value = 500;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    if (weapon != WPN_NONE) unit->data.UnitWeapons = &ac_weapons;
    *attack = MAKE(unitAttack_t, .type = weapon == WPN_NONE ? ATK_NONE : ATK_MAGIC, .weapon = weapon, .damageBase = 10,
                   .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f,
                   .range = weapon == WPN_NORMAL ? 100.0f : 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
                   .projectile = { .speed = 900.0f });
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

static void ac_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Runs until `unit` has hurt `target`, the proof that its attack is under way, and says whether it got there. */
static bool ac_first_hit(edict_t *unit, edict_t *target) {
    FOR_LOOP(i, AC_FIGHT) {
        if (target->health.value < target->health.max_value) break;
        ac_run(1);
    }
    return target->health.value < target->health.max_value && unit->goalentity == target &&
        unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* A Priest that acquired an enemy by itself heals an ally that is wounded during the fight, and keeps attacking
 * its target. `weapon` picks the attack loop: both cooldown thinkers have the opportunity. */
static void ac_priest_heals(weaponType_t weapon, bool ordered) {
    acWorld_t w = ac_begin();
    edict_t *priest = ac_unit(0, 0, weapon, &ac_priest), *ally = ac_unit(-80, 0, WPN_NONE, NULL);
    edict_t *enemy = ac_unit(90, 1, WPN_NONE, NULL);
    float hits;

    T_ASSERT(G_SetUnitAutocast(priest, AC_HEAL, true));
    if (ordered) T_ASSERT(S_OrderAttack(priest, enemy));
    T_ASSERT(ac_first_hit(priest, enemy));
    T_FEQ(ally->health.value, AC_LIFE, 0.001f);

    ally->health.value = AC_HURT;
    ac_run(AC_WAIT);
    T_ASSERT(ally->health.value >= AC_HURT + AC_HEALED - 0.001f);
    T_ASSERT(priest->mana.value <= 495.001f);
    T_EQ(priest->goalentity, enemy);
    T_ASSERT(priest->currentmove && priest->currentmove->proc == CAbilityAttack);

    hits = enemy->health.value;
    ac_run(AC_FIGHT);
    T_ASSERT(enemy->health.value < hits);
    T_EQ(priest->goalentity, enemy);
    ac_end(w);
}

TEST(wc3_autocast_combat, priest_heals_between_missile_attacks) { ac_priest_heals(WPN_MISSILE, false); }
TEST(wc3_autocast_combat, priest_heals_between_melee_attacks) { ac_priest_heals(WPN_NORMAL, false); }
/* The player's own Attack order is not taken from the Priest by the cast: the same target, the next shot. */
TEST(wc3_autocast_combat, priest_on_an_attack_order_heals_and_keeps_its_target) { ac_priest_heals(WPN_MISSILE, true); }

/* Auto Repair answers its turn with a Repair order, which would replace the attack: a worker that is fighting
 * keeps fighting beside a damaged building, and takes the building at its next idle turn. */
TEST(wc3_autocast_combat, auto_repair_does_not_take_a_worker_out_of_its_attack) {
    acWorld_t w = ac_begin();
    edict_t *worker = ac_unit(0, 0, WPN_NORMAL, &ac_worker), *enemy = ac_unit(90, 1, WPN_NONE, NULL);
    edict_t *hall = alloc_test_unit(AC('h', 'b', 'a', 'r'), -100, 0);
    float hits;

    hall->s.player = 0;
    hall->collision = 32.0f;
    hall->health.max_value = AC_LIFE;
    hall->health.value = AC_HURT;
    gi.LinkEntity(hall);
    T_ASSERT(G_SetUnitAutocast(worker, AC('A', 'r', 'e', 'n'), true));
    T_ASSERT(S_OrderAttack(worker, enemy));
    T_ASSERT(ac_first_hit(worker, enemy));
    hits = enemy->health.value;
    ac_run(AC_FIGHT);
    T_ASSERT(enemy->health.value < hits);
    T_EQ(worker->goalentity, enemy);
    T_ASSERT(worker->currentmove && worker->currentmove->proc == CAbilityAttack);
    T_ASSERT(worker->build != hall);

    T_ASSERT(G_TryUnitAutocast(worker));
    T_EQ(worker->build, hall);
    ac_end(w);
}

/* With Heal switched off the same fight heals nobody: the opportunity is the autocast's, not the ability's. */
TEST(wc3_autocast_combat, priest_with_autocast_off_only_attacks) {
    acWorld_t w = ac_begin();
    edict_t *priest = ac_unit(0, 0, WPN_MISSILE, &ac_priest), *ally = ac_unit(-80, 0, WPN_NONE, NULL);
    edict_t *enemy = ac_unit(90, 1, WPN_NONE, NULL);

    T_ASSERT(!G_UnitAutocastIsOn(priest, AC_HEAL));
    T_ASSERT(ac_first_hit(priest, enemy));
    ally->health.value = AC_HURT;
    ac_run(AC_FIGHT);
    T_ASSERT(ally->health.value < AC_HURT + AC_HEALED); /* its own regeneration, never a heal */
    T_FEQ(priest->mana.value, 500, 0.001f);
    ac_end(w);
}

/* A Sorceress on attack-move meets a flyer her ground attack cannot reach: she slows it and walks on, the
 * attack-move still hers. Further on she meets a ground unit: slowed too, and attacked as attack-move does. Each
 * enemy attacks a Peasant of hers, as Slow goes to no other enemy (t_autocast_slow_target.c). */
TEST(wc3_autocast_combat, sorceress_slows_on_attack_move_and_goes_on) {
    acWorld_t w = ac_begin();
    edict_t *sorc = ac_unit(AC_START, 0, WPN_MISSILE, &ac_sorceress), *flyer = ac_unit(AC_FLYER, 1, WPN_NONE, NULL);
    edict_t *walker = ac_unit(AC_WALKER, 1, WPN_NORMAL, NULL), *goal = Waypoint_add(&MAKE(vec2_t, AC_GOAL, 0));

    flyer->targtype = TARG_AIR;
    flyer->unit_state->attack1 = walker->unit_state->attack1;
    order_attack(flyer, ac_unit(AC_FLYER + 60.0f, 0, WPN_NONE, NULL));
    order_attack(walker, ac_unit(AC_WALKER + 60.0f, 0, WPN_NONE, NULL));
    T_ASSERT(G_SetUnitAutocast(sorc, AC_SLOW, true));
    order_attackmove(sorc, goal);
    ac_run(AC_WAIT);
    T_ASSERT(G_UnitStatusLevel(flyer, AC_BSLO));
    T_ASSERT(sorc->mana.value <= 450.001f);
    T_EQ(sorc->orders->attackmove_waypoint, goal);
    T_EQ(sorc->goalentity, goal);

    /* The flyer leaves, so the walker is the only enemy she meets next (a slowed flyer left in range is passed
     * over: t_autocast_no_rebuff.c). */
    flyer->s.origin2.y = AC_GOAL;
    gi.LinkEntity(flyer);
    FOR_LOOP(i, 120) {
        if (G_UnitStatusLevel(walker, AC_BSLO)) break;
        ac_run(1);
    }
    T_ASSERT(sorc->s.origin2.x > AC_FLYER + 100.0f);
    T_ASSERT(G_UnitStatusLevel(walker, AC_BSLO));
    T_ASSERT(ac_first_hit(sorc, walker));
    T_EQ(sorc->orders->attackmove_waypoint, goal);
    ac_end(w);
}

/* Slow switched off: the same march slows nobody and still ends in the attack on the ground unit. */
TEST(wc3_autocast_combat, sorceress_with_autocast_off_slows_nobody) {
    acWorld_t w = ac_begin();
    edict_t *sorc = ac_unit(AC_START, 0, WPN_MISSILE, &ac_sorceress), *flyer = ac_unit(AC_FLYER, 1, WPN_NONE, NULL);
    edict_t *walker = ac_unit(AC_WALKER, 1, WPN_NONE, NULL), *goal = Waypoint_add(&MAKE(vec2_t, AC_GOAL, 0));

    flyer->targtype = TARG_AIR;
    order_attackmove(sorc, goal);
    FOR_LOOP(i, 120) {
        if (sorc->goalentity == walker) break;
        ac_run(1);
    }
    T_ASSERT(ac_first_hit(sorc, walker));
    ac_run(AC_FIGHT);
    T_ASSERT(!G_UnitStatusLevel(flyer, AC_BSLO));
    T_ASSERT(!G_UnitStatusLevel(walker, AC_BSLO));
    T_FEQ(sorc->mana.value, 500, 0.001f);
    ac_end(w);
}

/* A creep caster heals its camp mate in the middle of the fight and stays in combat: the cast neither sends it
 * home nor back to idle. */
TEST(wc3_autocast_combat, creep_caster_heals_and_stays_in_combat) {
    acWorld_t w = ac_begin();
    edict_t *creep = ac_unit(0, PLAYER_NEUTRAL_AGGRESSIVE, WPN_NORMAL, &ac_priest);
    edict_t *mate = ac_unit(-80, PLAYER_NEUTRAL_AGGRESSIVE, WPN_NONE, NULL), *enemy = ac_unit(90, 0, WPN_NONE, NULL);

    G_CreepGuardInit(creep);
    T_ASSERT(G_SetUnitAutocast(creep, AC_HEAL, true));
    T_ASSERT(ac_first_hit(creep, enemy));
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);

    mate->health.value = AC_HURT;
    ac_run(AC_WAIT);
    T_ASSERT(mate->health.value >= AC_HURT + AC_HEALED - 0.001f);
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    T_EQ(creep->goalentity, enemy);
    T_ASSERT(creep->currentmove && creep->currentmove->proc == CAbilityAttack);
    ac_end(w);
}

#endif
