#ifdef BZ_TESTS

/* Wind Walk's fade (#2990). 1.29.2, tools/parity/probes/wind-walk-fade.j: the Blademaster has BOwk and its speed from
 * the cast, but he is seen, aimed at and hit until DataA (0.6 s at every rank) is over. Then he hides: a missile in
 * flight does nothing, an enemy's attack or pending Storm Bolt ends, and so does his own attack from before. A blow he
 * lands while he fades has no bonus and leaves the Wind Walk alone; a spell he begins ends it at once. The engine
 * hid him in the cast's frame. */
#include "t_utils.h"
#include "world/unit_tint.h"

#define WF(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define WF_WALK WF('A', 'O', 'w', 'k')
#define WF_BOLT WF('A', 'H', 't', 'b')
#define WF_BUFF WF('B', 'O', 'w', 'k')
#define WF_FOE 1 // player slot; the enemy of every Blademaster
#define WF_LIFE 5000.0f // hit points; every unit's maximum
#define WF_MANA 500.0f // mana; every unit's pool
#define WF_FADE 6 // frames; the rows' DataA of 0.6 s
#define WF_ROLL 10 // damage of every weapon, without a die
#define WF_BONUS 40 // damage; the rows' DataC

/* Wind Walk and Storm Bolt as 1.29.2's AbilityData.slk has them at rank 1, a Wind Walk without a fade and without DataD
 * (AOw0), an Evasion that always evades (ACes) and a Curse that always misses. */
static char const wf_abilities[] =
    "ID;PWXL;N;E\nB;X14;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"Rng1\"\n"
    "C;X13;K\"levels\"\nC;X14;K\"DataD1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K\"air,ground,enemy,neutral\"\nC;X4;K75\nC;X5;K1\nC;X6;K20\nC;X7;K20\n"
    "C;X8;K0.6\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\nC;X13;K1\nC;X14;K1\n"
    "C;X1;Y3;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K\"air,ground,enemy,neutral,organic\"\nC;X4;K75\nC;X5;K9\nC;X6;K5\nC;X7;K3\n"
    "C;X8;K100\nC;X11;K\"BPSE\"\nC;X12;K600\nC;X13;K1\n"
    "C;X1;Y4;K\"AOw0\"\nC;X2;K\"AOwk\"\nC;X3;K\"air,ground,enemy,neutral\"\nC;X4;K75\nC;X5;K1\nC;X6;K20\nC;X7;K20\n"
    "C;X8;K0\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\nC;X13;K1\n"
    "C;X1;Y5;K\"ACes\"\nC;X2;K\"AEev\"\nC;X8;K1\nC;X13;K1\n"
    "C;X1;Y6;K\"Acrs\"\nC;X2;K\"Acrs\"\nC;X8;K1\nC;X11;K\"Bcrs\"\nC;X13;K1\n"
    "E\n";

static UnitWeapons_t const wf_weapons = { .attacksEnabled = 1, .castPoint = 0.4f, .castBackSwing = 0.5f };
static UnitBalance_t const wf_stats = { .strength = 20, .agility = 0, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; edict_t *walker, *foe; } wfWorld_t;

/* A live ground unit on the ordinary thinker that acquires nobody. */
static edict_t *wf_unit(uint32_t class_id, float x, uint32_t player, uint32_t skill) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->s.flags |= EF_UNIT;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = WF_LIFE;
    unit->mana.value = unit->mana.max_value = WF_MANA;
    unit->runtime.acquisition_range = 0.0f;
    unit->data.UnitWeapons = &wf_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = WF_ROLL, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    if (skill) unit->data.UnitBalance = &wf_stats, unit->unit_state->ranks[0] = MAKE(heroability_t, .code = skill, .level = 1);
    return unit;
}

static wfWorld_t wf_begin(uint32_t walk, uint32_t foe, float gap, uint32_t foe_skill) {
    wfWorld_t w = { parse_slk_string(wf_abilities), NULL, NULL, NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[WF_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    w.walker = wf_unit(WF('O', 'b', 'l', 'a'), 0, 0, walk);
    w.foe = wf_unit(foe, gap, WF_FOE, foe_skill);
    return w;
}

static void wf_end(wfWorld_t w) {
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

static void wf_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers(); /* a Storm Bolt lands on the hit clock */
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool wf_walk(edict_t *unit) { return G_IssueImmediateOrderById(unit, G_OrderId("windwalk")); }
static bool wf_hidden(edict_t const *unit) { return S_UnitIsInvisibleToPlayer(unit, WF_FOE); }
static bool wf_order(edict_t *unit, cstring_t order, edict_t *at) { return G_IssueTargetOrderById(unit, G_OrderId(order), at); }
static bool wf_idle(edict_t const *unit) { return G_GetCurrentOrderId(unit) == 0; }
static bool wf_unhurt(edict_t const *unit) { return unit->health.value >= WF_LIFE - 0.01f; }

/* The alpha `player` is told for him; 255 when it is told none. */
static uint32_t wf_alpha_for(edict_t *unit, uint32_t player) {
    color32_t color = COLOR32_WHITE;
    g_edicts[0].client = &game.clients[0], game.clients[0].ps.number = player;
    G_UnitTint(&g_edicts[0], unit, &color);
    g_edicts[0].client->ps.number = 0;
    return color.a;
}

static uint32_t wf_alpha(edict_t *unit) { return wf_alpha_for(unit, 0); }

TEST(wc3_wind_walk_fade, he_fades_evenly_and_hides_at_the_end) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 600, 0);
    T_ASSERT(wf_walk(w.walker));
    T_NOT_NULL(unit_findstatus(w.walker, WF_BUFF));
    T_FEQ(S_WindWalkMoveBonus(w.walker), 0.1f, 0.001f); /* the speed is his from the cast */
    T_ASSERT(!wf_hidden(w.walker));
    T_EQ(wf_alpha(w.walker), 255);
    wf_run(WF_FADE / 2);
    T_ASSERT(!wf_hidden(w.walker) && !S_UnitHasInvisibilityState(w.walker));
    T_EQ(wf_alpha(w.walker), 191);
    wf_run(WF_FADE / 2 - 1);
    T_ASSERT(!wf_hidden(w.walker));
    wf_run(1);
    T_ASSERT(wf_hidden(w.walker) && S_UnitHasInvisibilityState(w.walker));
    T_EQ(wf_alpha(w.walker), 128);
    unit_removestatus(w.walker, unit_findstatus(w.walker, WF_BUFF), STATUS_REMOVE_SCRIPT);
    T_ASSERT(!wf_hidden(w.walker));
    T_EQ(wf_alpha(w.walker), 255);
    wf_end(w);
}

/* An enemy sees the same fade (wind-walk-view.j), then is told nothing; one who detects him sees him at half. */
TEST(wc3_wind_walk_fade, an_enemy_sees_him_fade_too) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 600, 0);
    heroabilitystatus_t *dust;
    w.foe->runtime.sight_radius.day = w.foe->runtime.sight_radius.night = 1400;
    G_FowInit(); G_FowConnectPlayer(0); G_FowConnectPlayer(WF_FOE);
    G_FowUpdate();
    T_ASSERT(wf_walk(w.walker));
    T_EQ(wf_alpha_for(w.walker, WF_FOE), 255);
    wf_run(WF_FADE / 2);
    T_EQ(wf_alpha_for(w.walker, WF_FOE), 191);
    wf_run(WF_FADE / 2);
    T_ASSERT(!G_FowPlayerCanSeeEntity(WF_FOE, w.walker));
    T_EQ(wf_alpha_for(w.walker, WF_FOE), 255);
    dust = unit_applystatus(w.walker, &MAKE(status_application_t, .buff = "Bdet", .level = 1, .duration = 20.0f));
    T_NOT_NULL(dust);
    dust->data = WF_FOE + 1;
    T_EQ(wf_alpha_for(w.walker, WF_FOE), 128);
    G_FowShutdown();
    wf_end(w);
}

/* A map's copy with DataA 0 (an instant Sell ability) has no fade. */
TEST(wc3_wind_walk_fade, without_a_transition_time_he_hides_at_the_cast) {
    wfWorld_t w = wf_begin(WF('A', 'O', 'w', '0'), WF('h', 'f', 'o', 'o'), 600, 0);
    T_ASSERT(wf_walk(w.walker));
    T_ASSERT(wf_hidden(w.walker));
    T_EQ(wf_alpha(w.walker), 128);
    wf_end(w);
}

TEST(wc3_wind_walk_fade, a_saved_fade_runs_on) {
    cstring_t const path = Test_TempPath("wind-walk-fade.bin");
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 600, 0);
    edict_t *walker;
    T_ASSERT(wf_walk(w.walker));
    wf_run(2);
    T_ASSERT(WriteGame(path));
    wf_run(WF_FADE);
    T_ASSERT(wf_hidden(w.walker));
    T_ASSERT(ReadGame(path));
    walker = w.walker;
    T_ASSERT(!wf_hidden(walker));
    T_EQ(wf_alpha(walker), 213); /* a third of the way to a half */
    wf_run(WF_FADE - 2);
    T_ASSERT(wf_hidden(walker));
    remove(path);
    wf_end(w);
}

/* A Footman hits him while he fades and drops his attack as he hides. */
TEST(wc3_wind_walk_fade, an_enemy_attacks_him_until_he_hides) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 90, 0);
    float life;
    T_ASSERT(wf_walk(w.walker));
    T_ASSERT(wf_order(w.foe, "attack", w.walker));
    wf_run(WF_FADE - 1);
    T_ASSERT(w.walker->health.value < WF_LIFE);
    T_ASSERT(!wf_idle(w.foe));
    life = w.walker->health.value;
    wf_run(20);
    T_ASSERT(wf_idle(w.foe));
    T_ASSERT(w.walker->health.value >= life - 0.01f);
    wf_end(w);
}

/* A Storm Bolt thrown at 0 s is in flight as he hides: he loses nothing and is not stunned. */
TEST(wc3_wind_walk_fade, a_storm_bolt_in_flight_does_nothing_once_he_hides) {
    wfWorld_t w = wf_begin(WF_WALK, WF('H', 'm', 'k', 'g'), 560, WF_BOLT);
    T_ASSERT(wf_walk(w.walker));
    T_ASSERT(wf_order(w.foe, "thunderbolt", w.walker));
    wf_run(WF_FADE - 1);
    T_FEQ(w.foe->mana.value, WF_MANA - 75, 1.0f); /* it was thrown */
    wf_run(10);
    T_ASSERT(wf_hidden(w.walker));
    T_ASSERT(wf_unhurt(w.walker));
    T_ASSERT(!unit_hasstatusstate(w.walker, WC3_STATUS_STATE_STUNNED));
    wf_end(w);
}

/* The rule is the hidden target's, not Wind Walk's: Ghost dodged a Storm Bolt in 1.29.2 too. Without it the bolt hits. */
static void wf_bolt_at_a_ghost(bool ghost) {
    wfWorld_t w = wf_begin(0, WF('H', 'm', 'k', 'g'), 560, WF_BOLT);
    T_ASSERT(wf_order(w.foe, "thunderbolt", w.walker));
    wf_run(WF_FADE - 1);
    T_FEQ(w.foe->mana.value, WF_MANA - 75, 1.0f);
    if (ghost) w.walker->runtime.flags |= UNIT_BALANCE_GHOST_INVISIBLE;
    wf_run(10);
    T_EQ(wf_unhurt(w.walker), ghost);
    T_EQ(unit_hasstatusstate(w.walker, WC3_STATUS_STATE_STUNNED), !ghost);
    wf_end(w);
}

TEST(wc3_wind_walk_fade, a_storm_bolt_hits_a_unit_in_sight) { wf_bolt_at_a_ghost(false); }
TEST(wc3_wind_walk_fade, a_storm_bolt_misses_a_unit_that_turned_into_a_ghost) { wf_bolt_at_a_ghost(true); }

/* The same for an attack's missile, unless the shooter's player detects the target (Dust of Appearance's Bdet). */
static void wf_arrow(bool ghost, bool detected) {
    wfWorld_t w = wf_begin(0, WF('e', 'a', 'r', 'c'), 480, 0);
    w.foe->unit_state->attack1.weapon = WPN_MISSILE;
    w.foe->unit_state->attack1.range = 600.0f;
    w.foe->unit_state->attack1.projectile.speed = 900;
    T_ASSERT(wf_order(w.foe, "attack", w.walker));
    FOR_LOOP(i, 20) {
        bool flying = false;
        wf_run(1);
        FILTER_EDICTS(shot, shot->inuse && shot->movetype == MOVETYPE_FLYMISSILE) flying = true;
        if (flying) break;
    }
    T_ASSERT(wf_unhurt(w.walker));
    if (ghost) w.walker->runtime.flags |= UNIT_BALANCE_GHOST_INVISIBLE;
    if (detected) {
        heroabilitystatus_t *dust = unit_applystatus(w.walker, &MAKE(status_application_t, .buff = "Bdet", .level = 1, .duration = 20.0f));
        T_NOT_NULL(dust);
        dust->data = WF_FOE + 1;
    }
    wf_run(7);
    T_EQ(wf_unhurt(w.walker), ghost && !detected);
    wf_end(w);
}

TEST(wc3_wind_walk_fade, an_arrow_hits_a_unit_in_sight) { wf_arrow(false, false); }
TEST(wc3_wind_walk_fade, an_arrow_misses_a_unit_that_turned_into_a_ghost) { wf_arrow(true, false); }
TEST(wc3_wind_walk_fade, an_arrow_hits_a_ghost_its_player_detects) { wf_arrow(true, true); }

/* Its cast point ends after he hid, so the Storm Bolt is not thrown and costs nothing. */
TEST(wc3_wind_walk_fade, a_storm_bolt_still_being_cast_is_cancelled) {
    wfWorld_t w = wf_begin(WF_WALK, WF('H', 'm', 'k', 'g'), 560, WF_BOLT);
    T_ASSERT(wf_walk(w.walker));
    wf_run(4);
    T_ASSERT(wf_order(w.foe, "thunderbolt", w.walker));
    wf_run(10);
    T_FEQ(w.foe->mana.value, WF_MANA, 1.0f);
    T_ASSERT(wf_idle(w.foe));
    T_ASSERT(wf_unhurt(w.walker));
    wf_end(w);
}

/* A blow he lands while he fades has no bonus and does not end the Wind Walk; the order ends once he hid. */
TEST(wc3_wind_walk_fade, his_blow_in_the_fade_is_an_ordinary_one) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 90, 0);
    float lost;
    T_ASSERT(wf_walk(w.walker));
    T_ASSERT(wf_order(w.walker, "attack", w.foe));
    wf_run(WF_FADE - 1);
    lost = WF_LIFE - w.foe->health.value;
    T_ASSERT(lost > 0 && lost < WF_BONUS);
    T_NOT_NULL(unit_findstatus(w.walker, WF_BUFF));
    wf_run(1);
    T_ASSERT(wf_hidden(w.walker));
    T_ASSERT(!wf_idle(w.walker)); /* he stands out the backswing, 0.5 s from the hit */
    wf_run(20);
    T_ASSERT(wf_idle(w.walker));
    T_ASSERT(wf_hidden(w.walker));
    T_ASSERT(WF_LIFE - w.foe->health.value <= lost + 0.01f);
    /* An attack ordered now strikes with the bonus and shows him. */
    T_ASSERT(wf_order(w.walker, "attack", w.foe));
    wf_run(5);
    T_ASSERT(WF_LIFE - w.foe->health.value > lost + WF_BONUS);
    T_NULL(unit_findstatus(w.walker, WF_BUFF));
    wf_end(w);
}

/* DataD ("Never miss"), 1 at every stock rank. 1.29.2 (wind-walk-evasion.j, #3395): the blow out of Wind Walk hit a
 * Footman who always evades and all twelve times a cursed Blademaster dealt it, and the blows after it missed as ever.
 * Every one could miss here, and he stayed hidden then. */
static void wf_blow(uint32_t walk, bool cursed, bool lands) {
    wfWorld_t w = wf_begin(walk, WF('h', 'f', 'o', 'o'), 90, cursed ? 0 : WF('A', 'C', 'e', 's'));
    float life;
    if (cursed) T_NOT_NULL(unit_applystatus(w.walker, &MAKE(status_application_t, .buff = "Bcrs", .level = 1, .duration = 20.0f)));
    T_ASSERT(wf_walk(w.walker));
    wf_run(WF_FADE + 1);
    T_ASSERT(wf_hidden(w.walker));
    T_ASSERT(wf_order(w.walker, "attack", w.foe));
    wf_run(5);
    life = w.foe->health.value;
    T_EQ(WF_LIFE - life > WF_BONUS, lands);
    T_EQ(unit_findstatus(w.walker, WF_BUFF) == NULL, lands);
    wf_run(20); /* another blow, an ordinary one once the Wind Walk is over; the Footman's life regenerates meanwhile */
    T_ASSERT(w.foe->health.value >= life - 0.01f);
    wf_end(w);
}

TEST(wc3_wind_walk_fade, his_blow_out_of_it_cannot_be_evaded) { wf_blow(WF_WALK, false, true); }
TEST(wc3_wind_walk_fade, his_blow_out_of_it_lands_through_a_curse) { wf_blow(WF_WALK, true, true); }
TEST(wc3_wind_walk_fade, a_copy_without_data_d_can_miss) { wf_blow(WF('A', 'O', 'w', '0'), false, false); }

/* The blow in the fade is an ordinary one in this too: 1.29.2's never reached the Footman who evades. */
TEST(wc3_wind_walk_fade, his_blow_in_the_fade_can_be_evaded) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 90, WF('A', 'C', 'e', 's'));
    T_ASSERT(wf_walk(w.walker));
    T_ASSERT(wf_order(w.walker, "attack", w.foe));
    wf_run(WF_FADE + 10);
    T_ASSERT(wf_unhurt(w.foe));
    T_ASSERT(wf_hidden(w.walker));
    wf_end(w);
}

/* A swing under way as he hides is not finished. */
TEST(wc3_wind_walk_fade, hiding_ends_his_swing) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 90, 0);
    T_ASSERT(wf_walk(w.walker));
    wf_run(WF_FADE - 1);
    T_ASSERT(wf_order(w.walker, "attack", w.foe));
    wf_run(10);
    T_ASSERT(wf_unhurt(w.foe));
    T_ASSERT(wf_idle(w.walker));
    T_ASSERT(wf_hidden(w.walker));
    wf_end(w);
}

/* Sent at an enemy 700 away while he fades, he walks up to it under his order and stands there without a blow. */
TEST(wc3_wind_walk_fade, an_attack_ordered_in_the_fade_is_only_a_walk) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 700, 0);
    T_ASSERT(wf_walk(w.walker));
    wf_run(1);
    T_ASSERT(wf_order(w.walker, "attack", w.foe));
    wf_run(WF_FADE);
    T_ASSERT(wf_hidden(w.walker) && !wf_idle(w.walker));
    wf_run(40);
    T_ASSERT(wf_idle(w.walker));
    T_ASSERT(wf_hidden(w.walker) && wf_unhurt(w.foe));
    T_ASSERT(Vector2_distance(&w.walker->s.origin2, &w.foe->s.origin2) < 200.0f);
    wf_end(w);
}

/* Attack-moving under it he passes an enemy beside his way and ends his walk hidden. */
TEST(wc3_wind_walk_fade, his_attack_move_turns_on_nobody) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 400, 0);
    vec2_t const end = { 900, 0 };
    w.foe->s.origin2.y = w.foe->s.origin.y = 100;
    gi.LinkEntity(w.foe);
    w.walker->runtime.acquisition_range = 500.0f;
    T_ASSERT(wf_walk(w.walker));
    T_ASSERT(G_IssuePointOrderById(w.walker, G_OrderId("attack"), &end));
    wf_run(60);
    T_ASSERT(wf_unhurt(w.foe));
    T_ASSERT(wf_hidden(w.walker) && wf_idle(w.walker));
    T_FEQ(w.walker->s.origin2.x, end.x, 40.0f);
    /* Without it the same order ends in a fight. */
    unit_removestatus(w.walker, unit_findstatus(w.walker, WF_BUFF), STATUS_REMOVE_SCRIPT);
    T_ASSERT(G_IssuePointOrderById(w.walker, G_OrderId("attack"), &MAKE(vec2_t, 0, 0)));
    wf_run(40);
    T_ASSERT(!wf_unhurt(w.foe));
    wf_end(w);
}

/* A spell of his own ends the Wind Walk as its cast begins: 1.29.2's Mirror Image 0.02 s after the order, 0.3 s before
 * its effect, in the fade and hidden alike. */
static void wf_casts(uint32_t frames) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 500, 0);
    w.walker->unit_state->ranks[1] = MAKE(heroability_t, .code = WF_BOLT, .level = 1);
    T_ASSERT(wf_walk(w.walker));
    wf_run(frames);
    T_EQ(wf_hidden(w.walker), frames >= WF_FADE);
    T_ASSERT(wf_order(w.walker, "thunderbolt", w.foe));
    wf_run(1);
    T_FEQ(w.walker->mana.value, WF_MANA - 75, 1.0f); /* the Storm Bolt is not thrown yet */
    T_NULL(unit_findstatus(w.walker, WF_BUFF));
    T_ASSERT(!wf_hidden(w.walker));
    wf_run(WF_FADE);
    T_ASSERT(!wf_hidden(w.walker));
    wf_end(w);
}

TEST(wc3_wind_walk_fade, a_spell_begun_in_the_fade_ends_it) { wf_casts(1); }
TEST(wc3_wind_walk_fade, a_spell_begun_while_hidden_shows_him) { wf_casts(WF_FADE + 1); }

/* 1.29.2 refused the order 8 s after the cast, with the cooldown over and mana left. */
TEST(wc3_wind_walk_fade, he_cannot_cast_it_again_under_it) {
    wfWorld_t w = wf_begin(WF_WALK, WF('h', 'f', 'o', 'o'), 600, 0);
    T_ASSERT(wf_walk(w.walker));
    wf_run(30); /* three times its cooldown */
    T_ASSERT(!wf_walk(w.walker));
    T_FEQ(w.walker->mana.value, WF_MANA - 75, 1.0f);
    unit_removestatus(w.walker, unit_findstatus(w.walker, WF_BUFF), STATUS_REMOVE_SCRIPT);
    T_ASSERT(wf_walk(w.walker));
    wf_end(w);
}

#endif
