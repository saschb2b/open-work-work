#ifdef BZ_TESTS

/* After an instant cast, a unit stops acquiring until its next ordinary order (issue #1521). 1.29.2
 * (build/retail/tsc3.j with a paused Footman, tsc4.j with a Wisp that holds its place, both 250 from the caster): a
 * unit ordered to attack that enemy, then given a cast that ended inside its order, never attacked it again in the
 * 25 s logged. That held for Immolation, Mana Shield, Divine Shield, a Footman's Defend and a Troll Berserker's
 * Berserk. Thunder Clap, War Stomp and Holy Light, which have a cast point, attacked again 0.5 to 1.8 s after their
 * effect. Stop, hold position, an attack-move and a move (once it arrived) let the Demon Hunter acquire again within
 * 0.75 s; unimmolation, another instant order, did not. While it held, the first hit made the unit issue itself an
 * attack-move away from its attacker (imr3.j, tsc9.j). Units with no current order, idle or in a fight they took on
 * themselves, kept acquiring (tsc8.j, tsc9.j). The engine acquired again about 0.9 s after the cast. */

#include "t_utils.h"

#define ICA(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ICA_X 512.0f      // world x; the caster's place
#define ICA_Y 512.0f      // world y; every unit's row
#define ICA_NEAR 90.0f    // world units; caster to the enemy, within melee reach
#define ICA_ACQUIRE 500.0f // world units; the caster's acquisition range, the Demon Hunter's
#define ICA_LIFE 1000.0f  // hit points; every unit's
#define ICA_HELD 100u     // frames; 10 s, as tsc3/tsc4 waited before their clear orders
#define ICA_CLEAR 10u     // frames; 1 s, past the 0.75 s 1.29.2 took to acquire after a clear order
#define ICA_HIT 5.0f      // hit points; the enemy's blow
#define ICA_BACK 300.0f   // world units; how far behind the hit's attack-move points, 299-300 in tsc5.j and tsc9.j

/* Immolation without damage; Thunder Clap and War Stomp, both with no damage so only the cast changes the fight. */
static char const ica_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"targs1\"\nC;Y1;X10;K\"Dur1\"\n"
    "C;Y1;X11;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"AEim\"\nC;Y2;X2;K\"AEim\"\nC;Y2;X3;K1\nC;Y2;X4;K10\nC;Y2;X5;K160\nC;Y2;X6;K0\nC;Y2;X7;K1\n"
    "C;Y2;X8;K\"BEim\"\n"
    "C;Y3;X1;K\"AHtc\"\nC;Y3;X2;K\"AHtc\"\nC;Y3;X3;K1\nC;Y3;X4;K10\nC;Y3;X5;K300\nC;Y3;X6;K0\nC;Y3;X7;K0\n"
    "C;Y3;X9;K\"ground,enemy\"\nC;Y3;X10;K1\nC;Y3;X11;K1\n"
    "C;Y4;X1;K\"AOws\"\nC;Y4;X2;K\"AOws\"\nC;Y4;X3;K1\nC;Y4;X4;K10\nC;Y4;X5;K300\nC;Y4;X6;K0\nC;Y4;X7;K0\n"
    "C;Y4;X9;K\"ground,enemy\"\nC;Y4;X10;K0.1\nC;Y4;X11;K0.1\n"
    "C;Y5;X1;K\"Adef\"\nC;Y5;X2;K\"Adef\"\nC;Y5;X3;K1\nC;Y5;X4;K0\nC;Y5;X6;K0.5\nE\n";
static char const ica_profile[] =
    "[AEim]\nOrder=immolation\nUnorder=unimmolation\n[AHtc]\nOrder=thunderclap\n[AOws]\nOrder=stomp\n"
    "[Adef]\nOrder=defend\nUnorder=undefend\n";
static UnitAbilities_t const ica_spells = { .abilList = "AEim,AHtc,AOws,Adef" };
static UnitWeapons_t const ica_weapons = { .attacksEnabled = 1 };

#define ICA_POINT 0.4f    // seconds; castpt and castbsw for the casts that have one, about the Mountain King's

typedef struct { slkTestData_t *rows, *old; edict_t *hero, *foe; UnitData_t data; } icaFix_t;

static edict_t *ica_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(ICA('h', 'f', 'o', 'o'), x, ICA_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->die = unit_die; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = ICA_LIFE;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

/* A melee hero of player 0 with Immolation and no order, an enemy of player 1 beside it that does not fight back. */
static void ica_setup(icaFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(ica_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(ica_profile));
    fix->hero = ica_unit(0, ICA_X), fix->foe = ica_unit(1, ICA_X + ICA_NEAR);
    fix->hero->data.UnitAbilities = &ica_spells;
    fix->hero->data.UnitWeapons = &ica_weapons;
    fix->hero->think = monster_think; fix->hero->movetype = MOVETYPE_STEP;
    fix->hero->runtime.acquisition_range = ICA_ACQUIRE;
    fix->hero->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1,
                                          .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f,
                                          .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    fix->hero->mana.value = fix->hero->mana.max_value = 500;
}

/* The same hero ordered to attack that enemy, as tsc3-tsc5 ordered theirs (IssueTargetOrder). */
static void ica_begin(icaFix_t *fix) {
    ica_setup(fix);
    T_ASSERT(unit_issuetargetorder(fix->hero, "attack", fix->foe));
}

static void ica_end(icaFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void ica_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

static bool ica_attacking(edict_t const *ent, edict_t const *target) {
    return ent->goalentity == target && ent->currentmove && ent->currentmove->proc == CAbilityAttack;
}

/* Whether `unit` was issued `order` by an EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER since queue index `from`. */
static bool ica_issued_point(edict_t const *unit, cstring_t order, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER &&
            G_QueuedEvent(i)->value == (int32_t)G_OrderId(order)) return true;
    return false;
}

/* Immolation while attacking: the hero stands beside the enemy for 10 s, and unimmolation does not wake it. */
TEST(wc3_instant_cast_acquire, an_instant_toggle_holds_acquisition) {
    icaFix_t fix;
    ica_begin(&fix);
    ica_run(5);
    T_ASSERT(ica_attacking(fix.hero, fix.foe));
    T_ASSERT(unit_issueimmediateorder(fix.hero, "immolation"));
    T_EQ(G_GetCurrentOrderId(fix.hero), 0u);
    ica_run(ICA_HELD);
    T_ASSERT(!ica_attacking(fix.hero, fix.foe));
    T_EQ(G_GetCurrentOrderId(fix.hero), 0u);
    T_ASSERT(unit_issueimmediateorder(fix.hero, "unimmolation"));
    ica_run(ICA_CLEAR * 3);
    T_ASSERT(!ica_attacking(fix.hero, fix.foe));
    ica_end(&fix);
}

/* Defend, a plain toggle: the Footman stood beside the enemy it had attacked as long as an instant cast holds. */
TEST(wc3_instant_cast_acquire, defend_holds_acquisition) {
    icaFix_t fix;
    ica_begin(&fix);
    ica_run(5);
    T_ASSERT(ica_attacking(fix.hero, fix.foe));
    T_ASSERT(unit_issueimmediateorder(fix.hero, "defend"));
    G_RunEvents(); /* as the script's native runs them; the order ends after its own (#3323) */
    ica_run(ICA_HELD);
    T_ASSERT(!ica_attacking(fix.hero, fix.foe));
    ica_end(&fix);
}

/* A walking Footman given Defend stops where it is and stays (tsc5.j: it stood 14 s at the point of the order). */
TEST(wc3_instant_cast_acquire, a_toggle_stops_a_walking_unit) {
    icaFix_t fix;
    vec2_t const far = { ICA_X - 900.0f, ICA_Y };
    vec2_t at;
    ica_begin(&fix);
    T_ASSERT(unit_issueorder(fix.hero, "move", &far));
    ica_run(5);
    at = fix.hero->s.origin2;
    T_ASSERT(at.x < ICA_X - 1.0f); /* it was walking */
    T_ASSERT(unit_issueimmediateorder(fix.hero, "defend"));
    T_EQ(G_GetCurrentOrderId(fix.hero), G_OrderId("defend")); /* what its own event reads (toggle-orders-twice.j) */
    G_RunEvents();
    T_EQ(G_GetCurrentOrderId(fix.hero), 0u);
    ica_run(ICA_CLEAR);
    T_FEQ(fix.hero->s.origin2.x, at.x, 1.0f);
    T_FEQ(fix.hero->s.origin2.y, at.y, 1.0f);
    ica_end(&fix);
}

/* Stop and hold position end the hold: the hero takes the enemy beside it on again within a second. */
TEST(wc3_instant_cast_acquire, stop_and_hold_position_end_the_hold) {
    cstring_t const clears[] = { "stop", "holdposition" };
    FOR_LOOP(i, 2) {
        icaFix_t fix;
        ica_begin(&fix);
        ica_run(5);
        T_ASSERT(unit_issueimmediateorder(fix.hero, "immolation"));
        ica_run(ICA_CLEAR * 3);
        T_ASSERT(!ica_attacking(fix.hero, fix.foe));
        T_ASSERT(unit_issueimmediateorder(fix.hero, clears[i]));
        ica_run(ICA_CLEAR);
        T_ASSERT(ica_attacking(fix.hero, fix.foe));
        ica_end(&fix);
    }
}

/* Thunder Clap and War Stomp have a cast point: their order ends in the cast's end, which acquires the enemy again
 * (1.29.2 attacked 0.99 and 1.32 s after the order). No hold is left. */
TEST(wc3_instant_cast_acquire, casts_with_a_cast_point_do_not_hold) {
    cstring_t const orders[] = { "thunderclap", "stomp" };
    FOR_LOOP(i, 2) {
        icaFix_t fix;
        ica_begin(&fix);
        fix.data = *fix.hero->data.UnitData;
        fix.data.castPoint = ICA_POINT, fix.data.castBackSwing = ICA_POINT;
        fix.hero->data.UnitData = &fix.data;
        ica_run(5);
        T_ASSERT(unit_issueimmediateorder(fix.hero, orders[i]));
        ica_run(ICA_CLEAR * 2);
        T_ASSERT(!fix.hero->orders->acquire_held);
        T_ASSERT(ica_attacking(fix.hero, fix.foe));
        ica_end(&fix);
    }
}

/* The hold is the unit's order state: a save keeps it, and the loaded hero still stands beside the enemy. */
TEST(wc3_save, instant_cast_acquire_hold_round_trips) {
    icaFix_t fix;
    cstring_t path = Test_TempPath("wc3-save-instant-cast-hold.bin");
    ica_begin(&fix);
    ica_run(5);
    T_ASSERT(unit_issueimmediateorder(fix.hero, "immolation"));
    T_ASSERT(fix.hero->orders->acquire_held);
    T_ASSERT(WriteGame(path));
    fix.hero->orders->acquire_held = false;
    T_ASSERT(ReadGame(path));
    T_ASSERT(fix.hero->inuse && fix.hero->orders && fix.hero->orders->acquire_held);
    ica_run(ICA_CLEAR * 3);
    T_ASSERT(!ica_attacking(fix.hero, fix.foe));
    remove(path);
    ica_end(&fix);
}

/* The first hit while the hold lasts: the hero issues itself an attack-move to the point 300 behind it, away from its
 * attacker (tsc9.j: attackers east, north, west 400 and north 900 gave points 300 west, south, east and south), and
 * takes on the enemy beside it on the way. */
TEST(wc3_instant_cast_acquire, a_hit_issues_an_attack_move_away_from_the_attacker) {
    icaFix_t fix;
    uint32_t from;
    vec2_t at;
    ica_begin(&fix);
    ica_run(5);
    T_ASSERT(unit_issueimmediateorder(fix.hero, "immolation"));
    ica_run(ICA_CLEAR * 3);
    from = level.events.write;
    T_DamageEx(fix.hero, fix.foe, ICA_HIT, true);
    T_ASSERT(ica_issued_point(fix.hero, "attack", from));
    T_EQ(G_GetCurrentOrderId(fix.hero), G_OrderId("attack"));
    T_ASSERT(G_GetIssuedOrderPoint(fix.hero, &at));
    T_FEQ(at.x, fix.hero->s.origin2.x - ICA_BACK, 1.0f);
    T_FEQ(at.y, fix.hero->s.origin2.y, 1.0f);
    ica_run(ICA_CLEAR);
    T_ASSERT(ica_attacking(fix.hero, fix.foe));
    ica_end(&fix);
}

/* An idle caster has no order for the cast to end: it acquires as before. tsc8.j: seven idle Demon Hunters given
 * Immolation took on Wisps made 250 to 600 away a second later, within 0.5 to 1.8 s. */
TEST(wc3_instant_cast_acquire, an_idle_caster_keeps_acquiring) {
    icaFix_t fix;
    vec2_t const away = { ICA_X + 2000.0f, ICA_Y };
    ica_setup(&fix);
    fix.foe->s.origin2 = away, gi.LinkEntity(fix.foe);
    ica_run(ICA_CLEAR);
    T_ASSERT(!ica_attacking(fix.hero, fix.foe));
    T_EQ(G_GetCurrentOrderId(fix.hero), 0u);
    T_ASSERT(unit_issueimmediateorder(fix.hero, "immolation"));
    T_ASSERT(!fix.hero->orders->acquire_held);
    fix.foe->s.origin2 = MAKE(vec2_t, ICA_X + ICA_NEAR, ICA_Y), gi.LinkEntity(fix.foe);
    ica_run(ICA_CLEAR * 2);
    T_ASSERT(ica_attacking(fix.hero, fix.foe));
    ica_end(&fix);
}

/* A unit attacking an enemy it took on by itself reads no current order either: tsc9.j's Demon Hunter went on
 * attacking its Wisp 0.73 s after Immolation, while the one ordered to attack stood. */
TEST(wc3_instant_cast_acquire, an_acquired_fight_goes_on) {
    icaFix_t fix;
    ica_setup(&fix);
    ica_run(ICA_CLEAR);
    T_ASSERT(ica_attacking(fix.hero, fix.foe));
    T_EQ(G_GetCurrentOrderId(fix.hero), 0u);
    T_ASSERT(unit_issueimmediateorder(fix.hero, "immolation"));
    T_ASSERT(!fix.hero->orders->acquire_held);
    ica_run(ICA_CLEAR * 2);
    T_ASSERT(ica_attacking(fix.hero, fix.foe));
    ica_end(&fix);
}

#endif /* BZ_TESTS */
