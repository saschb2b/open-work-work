#ifdef BZ_TESTS

/* The Lich's autocast Frost Armor (AUfu), issue #1631. 1.29.2, measured with
 * tools/parity/probes/autocast-friend-pick.j: IssueImmediateOrder(lich, "frostarmoron") on a Lich that learned AUfu
 * switched its autocast on, and the Lich then cast Frost Armor by autocast. The engine refused the order: the order
 * table binds AUfu's class to "frostarmor" alone, and the rule that keeps a creep Heal on its own "creephealon"
 * (#873) threw away the profile's Orderon "frostarmoron" too. */

#include "test.h"
#include "../skills/s_skills.h"

#define FRA(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define FRA_ARMOR FRA('A', 'U', 'f', 'u')

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* AUfu as 1.29.2's AbilityData.slk has it (target list, cost, cooldown, range, durations, BuffID, armor). */
static char const fra_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"AUfu\"\nC;X2;K\"AUfu\"\nC;X3;K3\nC;X4;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;X5;K40\nC;X6;K2\nC;X7;K800\nC;X8;K5\nC;X9;K5\nC;X10;K\"BUfa,Bfro\"\nC;X11;K45\n"
    "E\n";

/* The profile lines 1.29.2's UndeadAbilityFunc.txt gives it. */
static char const fra_profile[] = "[AUfu]\nOrder=frostarmor\nOrderon=frostarmoron\nOrderoff=frostarmoroff\n";

static UnitAbilities_t const fra_lich_abils = { .abilList = "AUfu" };
static UnitWeapons_t const fra_windup = { .castPoint = 0.3f, .castBackSwing = 0.5f }; /* a cast that waits */

typedef struct { slkTestData_t *rows, *old; } fraFix_t;

/* A unit of player 0 that has AUfu, standing, with mana. */
static edict_t *fra_begin(fraFix_t *fix) {
    edict_t *lich;
    reset_entities(); setup_test_world(); level.time = 1000;
    fix->rows = parse_slk_string(fra_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(fra_profile));
    lich = alloc_test_unit(FRA('U', 'l', 'i', 'c'), 256.0f, 192.0f);
    lich->spawn_time = G_Time(); lich->s.player = 0; lich->svflags |= SVF_MONSTER; lich->targtype = TARG_GROUND;
    lich->stand = unit_stand; lich->collision = 16.0f;
    lich->mana.value = lich->mana.max_value = 200.0f;
    lich->data.UnitAbilities = &fra_lich_abils;
    unit_stand(lich);
    return lich;
}

static void fra_end(fraFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* frostarmoron from a script switches the Lich's Frost Armor autocast on, frostarmoroff off. */
TEST(wc3_frost_armor_autocast, frostarmoron_and_off_switch_the_autocast) {
    fraFix_t fix;
    edict_t *lich = fra_begin(&fix);
    T_ASSERT(!G_UnitAutocastIsOn(lich, FRA_ARMOR));
    T_ASSERT(G_IssueImmediateOrderById(lich, G_StringOrderId("frostarmoron")));
    T_ASSERT(G_UnitAutocastIsOn(lich, FRA_ARMOR));
    T_ASSERT(G_IssueImmediateOrderById(lich, G_StringOrderId("frostarmoroff")));
    T_ASSERT(!G_UnitAutocastIsOn(lich, FRA_ARMOR));
    fra_end(&fix);
}

/* The Lich's own scene, on the ordinary thinkers: its Frost Armor autocast on, friends and foes as each test puts
 * them. 1.29.2 (autocast-friend-pick.j): the Lich ordered `frostarmor` at a friend as an enemy attack on it reached its
 * damage point, 0.50 s into a Footman's swing (f2) and at the launch of a Rifleman's shot, 0.17 s in (f10); at itself
 * when it was the one attacked (f3); never at an idle friend (f1, f6) or one only attacking (f4). */

#define FRA_LIFE 5000.0f // hit points; nothing dies while a test runs
#define FRA_FRAMES 40 // frames; 4 s, past the 3 s autocast scan, a reaction delay and a swing

typedef struct { fraFix_t fix; edict_t *lich; uint32_t from, frame0; float delay; } fraScene_t;

/* A standing unit of `player` on the ordinary thinkers, without an attack. */
static edict_t *fra_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(FRA('h', 'f', 'o', 'o'), x, y);
    unit->s.player = player; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->collision = 16.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->health.value = unit->health.max_value = FRA_LIFE;
    unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* `unit` gets an attack: a swing with a 0.5 s damage point (WPN_NORMAL, a Footman's), or a shot with a 0.2 s one
 * whose missile is still flying long after (WPN_MISSILE). */
static void fra_arm(edict_t *unit, weaponType_t weapon) {
    bool const shot = weapon == WPN_MISSILE;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = weapon, .damageBase = 1,
        .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.35f, .damagePoint = shot ? 0.2f : 0.5f,
        .backswingPoint = 0.5f, .range = shot ? 600.0f : 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
        .projectile.speed = 200.0f);
    unit->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
}

/* Player 1's unit at (x, y) attacking `victim` with the attack fra_arm gives. */
static edict_t *fra_attacker(float x, float y, edict_t *victim, weaponType_t weapon) {
    edict_t *foe = fra_unit(x, y, 1);
    fra_arm(foe, weapon);
    foe->facing = foe->s.angle = atan2f(victim->s.origin.y - y, victim->s.origin.x - x);
    order_attack(foe, victim);
    return foe;
}

static fraScene_t fra_scene(void) {
    fraScene_t s = { .lich = fra_begin(&s.fix) };
    s.delay = game.constants.reactionDelay, game.constants.reactionDelay = 0; /* restored by fra_scene_end */
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    s.lich->think = monster_think; s.lich->movetype = MOVETYPE_STEP; s.lich->targtype = TARG_GROUND;
    s.lich->health.value = s.lich->health.max_value = FRA_LIFE;
    s.lich->unit_state->attack1.type = ATK_NONE;
    T_ASSERT(G_SetUnitAutocast(s.lich, FRA_ARMOR, true));
    s.from = level.events.write, s.frame0 = level.framenum;
    return s;
}

static void fra_scene_end(fraScene_t *s) { game.constants.reactionDelay = s->delay; fra_end(&s->fix); }

/* The frame, counted from the scene's start, of the first event of `type` from `edict` (any when NULL) since the
 * scene began, with its source in `*source`; -1 for none by FRA_FRAMES. Runs the thinkers until then. */
static int fra_first(fraScene_t *s, edict_t const *edict, EVENTTYPE type, edict_t **source) {
    while (level.framenum - s->frame0 <= FRA_FRAMES) {
        for (uint32_t i = s->from; i < level.events.write; i++) {
            gameEvent_t const *e = G_QueuedEvent(i);
            if (e->type == type && (!edict || e->edict == edict)) return *source = e->source, (int)(level.framenum - s->frame0);
        }
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    }
    return -1;
}

static bool fra_armored(edict_t *unit) { return S_SpellTargetHasOwnBuff(unit, FRA_ARMOR); }

/* f6: an idle Footman nearer the Lich than the one attacked; the Lich orders Frost Armor at the attacked one as the
 * swing's damage point comes, 0.5 s after it began, and at neither the idle one nor itself. */
TEST(wc3_frost_armor_autocast, an_attacked_friend_at_the_swing_damage_point) {
    fraScene_t s = fra_scene();
    edict_t *idle = fra_unit(150, 192, 0), *hit = fra_unit(400, 192, 0), *swing = NULL, *at = NULL;
    edict_t *foe = fra_attacker(460, 192, hit, WPN_NORMAL);
    int const began = fra_first(&s, NULL, EVENT_PLAYER_UNIT_ATTACKED, &swing);
    int const order = fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at);
    T_ASSERT(began >= 0 && swing == foe);
    T_ASSERT(order >= 0 && at == hit);
    T_EQ(order - began, 5); /* frames; the 0.5 s damage point */
    fra_first(&s, s.lich, EVENT_PLAYER_UNIT_SPELL_EFFECT, &at);
    T_ASSERT(fra_armored(hit) && !fra_armored(idle) && !fra_armored(s.lich));
    fra_scene_end(&s);
}

/* f10: a shot is enough at its launch, 0.2 s in here, long before its missile lands. */
TEST(wc3_frost_armor_autocast, an_attacked_friend_at_the_shot_launch) {
    fraScene_t s = fra_scene();
    edict_t *hit = fra_unit(400, 192, 0), *swing = NULL, *at = NULL;
    edict_t *foe = fra_attacker(400, 592, hit, WPN_MISSILE);
    int const began = fra_first(&s, NULL, EVENT_PLAYER_UNIT_ATTACKED, &swing);
    int const order = fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at);
    T_ASSERT(began >= 0 && swing == foe);
    T_ASSERT(order >= 0 && at == hit);
    T_EQ(order - began, 2); /* frames; the 0.2 s damage point */
    fra_scene_end(&s);
}

/* f3: the Lich itself attacked takes it, the idle Footman beside it none. */
TEST(wc3_frost_armor_autocast, the_lich_attacked_armors_itself) {
    fraScene_t s = fra_scene();
    edict_t *idle = fra_unit(450, 192, 0), *at = NULL;
    fra_attacker(316, 192, s.lich, WPN_NORMAL);
    T_ASSERT(fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at) >= 0 && at == s.lich);
    T_ASSERT(!fra_armored(idle));
    fra_scene_end(&s);
}

/* f1, f4: an idle friend and one attacking an enemy that does not fight back get nothing, and nor does the Lich. */
TEST(wc3_frost_armor_autocast, an_idle_or_attacking_friend_gets_none) {
    fraScene_t s = fra_scene();
    edict_t *idle = fra_unit(150, 192, 0), *fighter = fra_unit(400, 192, 0), *at = NULL;
    edict_t *foe = fra_unit(460, 192, 1);
    fra_arm(fighter, WPN_NORMAL);
    G_PauseUnit(foe, true);
    order_attack(fighter, foe);
    T_EQ(fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at), -1);
    T_ASSERT(!fra_armored(idle) && !fra_armored(fighter) && !fra_armored(s.lich));
    fra_scene_end(&s);
}

/* f2, f9, f10: a Lich that switched its autocast on by script and took on the enemy itself still armors the Footman
 * that enemy attacks. The engine waited for the Lich's current order to end, and frostarmoron's never did while it
 * fought, so a fighting Lich cast nothing. */
TEST(wc3_frost_armor_autocast, a_lich_fighting_a_foe_it_acquired_armors_the_attacked_friend) {
    fraScene_t s = fra_scene();
    edict_t *hit = fra_unit(400, 192, 0), *at = NULL;
    edict_t *foe = fra_attacker(460, 192, hit, WPN_NORMAL);
    T_ASSERT(G_SetUnitAutocast(s.lich, FRA_ARMOR, false));
    T_ASSERT(G_IssueImmediateOrderById(s.lich, G_StringOrderId("frostarmoron")));
    fra_arm(s.lich, WPN_MISSILE);
    s.lich->runtime.acquisition_range = 600.0f;
    G_UnitAcquire(s.lich);
    T_ASSERT(S_UnitAttackTarget(s.lich) == foe);
    T_ASSERT(fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at) >= 0 && at == hit);
    fra_scene_end(&s);
}

/* f5 with both hits in one frame: the first friend told keeps the cast it began; the second gets no order over it. */
TEST(wc3_frost_armor_autocast, two_friends_hit_at_once_get_one_order) {
    fraScene_t s = fra_scene();
    edict_t *one = fra_unit(400, 192, 0), *two = fra_unit(256, 448, 0), *at = NULL;
    uint32_t orders = 0;
    s.lich->data.UnitWeapons = &fra_windup;
    fra_attacker(460, 192, one, WPN_NORMAL), fra_attacker(256, 508, two, WPN_NORMAL);
    T_ASSERT(fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at) >= 0);
    for (uint32_t i = s.from; i < level.events.write; i++)
        orders += G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && G_QueuedEvent(i)->edict == s.lich;
    T_EQ(orders, 1);
    fra_first(&s, s.lich, EVENT_PLAYER_UNIT_SPELL_EFFECT, &at);
    T_EQ(fra_armored(one) + fra_armored(two), 1);
    fra_scene_end(&s);
}

/* A Lich its player ordered to attack keeps its shots, as an ordered attack keeps them from every autocast
 * (G_TryUnitSwingAutocast). */
TEST(wc3_frost_armor_autocast, a_lich_ordered_to_attack_casts_none) {
    fraScene_t s = fra_scene();
    edict_t *hit = fra_unit(400, 192, 0), *at = NULL;
    edict_t *foe = fra_attacker(460, 192, hit, WPN_NORMAL);
    fra_arm(s.lich, WPN_MISSILE);
    T_ASSERT(G_IssueUnitTargetOrder(s.lich, "attack", foe, false, 0));
    T_EQ(fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at), 0); /* the attack order itself */
    s.from = level.events.write;
    T_EQ(fra_first(&s, s.lich, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, &at), -1);
    T_ASSERT(!fra_armored(hit));
    fra_scene_end(&s);
}

#endif
