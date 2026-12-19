#ifdef BZ_TESTS
/*
 * t_damage_alerts.c — which damage alerts the victim's owner, and what damage over time sets off (#2959).
 *
 * 1.29.2 (tools/parity/probes/alert-sources.j, alert-spells.j, alert-ticks.j, tick-reaction.j, tabled in
 * docs/games/warcraft-3/alerts-and-minimap-pings.md): a script's hit of any amount, a spell and a splash alert as a
 * weapon's hit does; only a buff's damage over time is silent. Only weapon hits alerted here. Most such ticks call no
 * friend and make nobody flee either, but the unit they hit still goes for a source it can attack.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static unsigned dal_pings;

static void dal_ping(edict_t *ent, vec2_t const *at, float duration, color32_t color, uint32_t flags) {
    (void)ent; (void)at; (void)duration; (void)color;
    if (flags & MINIMAP_PING_ALERT) dal_pings++;
}

/* An idle unit of `owner` with a ground weapon, under the scheduler, far from player 0's view. */
static edict_t *dal_unit(float x, uint32_t owner) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 3000.0f);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand, ent->die = unit_die, ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 300;
    ent->health.value = ent->health.max_value = 500;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .range = 90, .cooldown = 1, .damageBase = 10,
                                    .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = 500.0f;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* Player 0's victim, its friend 250 away and the source 1000 away, beyond what either acquires at. */
typedef struct {
    __typeof__(gi.MinimapPing) ping;
    edict_t *victim, *mate, *source;
} dalFix_t;

static void dal_begin(dalFix_t *fix, uint32_t source) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][PLAYER_NEUTRAL_PASSIVE] = level.alliances[PLAYER_NEUTRAL_PASSIVE][0] = 1u << ALLIANCE_PASSIVE;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    game.clients[0].ps.number = 0, game.clients[0].connected = true, g_edicts[0].client = &game.clients[0];
    game.clients[0].camera.state.position = (vec2_t){ 0.0f, 0.0f };
    game.constants.attackNotifyRange = 1250.0f, game.constants.attackNotifyDelay = 30.0f;
    G_ResetAttackAlerts();
    fix->ping = gi.MinimapPing, gi.MinimapPing = dal_ping;
    fix->victim = dal_unit(3000, 0), fix->mate = dal_unit(3250, 0), fix->source = dal_unit(4000, source);
    dal_pings = 0;
}

static void dal_end(dalFix_t *fix) {
    gi.MinimapPing = fix->ping;
    game.clients[0].connected = false;
    G_ResetAttackAlerts();
    reset_entities(); setup_test_world();
}

static void dal_script(dalFix_t *fix, float amount, uint32_t atk, uint32_t dtype) {
    S_ScriptDamageTarget(fix->victim, &MAKE(scriptDamage_t, .source = fix->source, .amount = amount, .atk = atk, .dtype = dtype), 0);
}

static void dal_script_hit(dalFix_t *fix) { dal_script(fix, 5.0f, 1, 4); }
static void dal_script_zero(dalFix_t *fix) { dal_script(fix, 0.0f, 1, 4); }
static void dal_script_heal(dalFix_t *fix) { dal_script(fix, -5.0f, 0, 4); }
static void dal_script_closed(dalFix_t *fix) {
    G_SetUnitFlag(fix->victim, UNIT_FLAG_INVULNERABLE, true);
    dal_script(fix, 5.0f, 1, 4);
}
static void dal_script_lethal(dalFix_t *fix) { dal_script(fix, 5000.0f, 1, 4); }
static void dal_script_immune(dalFix_t *fix) {
    T_ASSERT(unit_addtimedstatus(fix->victim, "Bams", 1, 60.0f) && S_UnitSpellImmune(fix->victim));
    dal_script(fix, 5.0f, 4, 14);
}
static void dal_script_point(dalFix_t *fix) {
    G_ScriptDamagePoint(&MAKE(scriptDamagePoint_t, .at = fix->victim->s.origin2, .radius = 50,
        .dmg = { .source = fix->source, .amount = 5.0f, .atk = 1, .dtype = 4 }));
}
static void dal_spell(dalFix_t *fix) { T_ASSERT(S_SpellDamage(fix->victim, fix->source, 5)); }
static void dal_tick(dalFix_t *fix) { T_ASSERT(S_SpellTickDamage(fix->victim, fix->source, 5, TICK_PLAIN)); }
static void dal_tick_answered(dalFix_t *fix) { T_ASSERT(S_SpellTickDamage(fix->victim, fix->source, 5, TICK_ANSWERED)); }

TEST(wc3_damage_alerts, every_hit_but_a_buffs_tick_alerts_the_owner) {
    static struct { void (*hit)(dalFix_t *); uint32_t source; unsigned alerts; } const rows[] = {
        { dal_script_hit, 1, 1 },
        { dal_script_hit, PLAYER_NEUTRAL_AGGRESSIVE, 1 },
        { dal_script_hit, PLAYER_NEUTRAL_PASSIVE, 0 },
        { dal_script_hit, 0, 0 },
        { dal_script_zero, 1, 1 },
        { dal_script_heal, 1, 1 },
        { dal_script_closed, 1, 1 },
        { dal_script_lethal, 1, 1 },
        { dal_script_immune, 1, 0 },
        { dal_script_point, 1, 1 },
        { dal_spell, 1, 1 },
        { dal_tick, 1, 0 },
        { dal_tick_answered, 1, 0 },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        dalFix_t fix;
        dal_begin(&fix, rows[i].source);
        rows[i].hit(&fix);
        T_EQ(dal_pings, rows[i].alerts);
        dal_end(&fix);
    }
}

static bool dal_fights(edict_t const *unit, edict_t const *foe) {
    return unit->goalentity == foe && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

TEST(wc3_damage_alerts, a_tick_brings_the_victim_back_but_calls_no_friend) {
    dalFix_t fix;
    dal_begin(&fix, 1);
    dal_tick(&fix);
    T_FEQ(fix.victim->health.value, 495.0f, 0.001f);
    T_ASSERT(dal_fights(fix.victim, fix.source));
    T_ASSERT(!dal_fights(fix.mate, fix.source));
    dal_end(&fix);
    for (void (*hits[])(dalFix_t *) = { dal_spell, dal_tick_answered }, (**hit)(dalFix_t *) = hits; hit < hits + 2; hit++) {
        dal_begin(&fix, 1);
        (*hit)(&fix); /* a spell's own hit calls it, and Shadow Strike's and Acid Bomb's ticks do */
        T_ASSERT(dal_fights(fix.victim, fix.source) && dal_fights(fix.mate, fix.source));
        dal_end(&fix);
    }
}

/* Envenomed Spears from a Wind Rider and Phoenix Fire: 1.29.2's Footman stands and burns. */
TEST(wc3_damage_alerts, a_tick_from_a_source_out_of_reach_makes_nobody_flee) {
    FOR_LOOP(ticks, 2) {
        dalFix_t fix;
        dal_begin(&fix, 1);
        UnitData_t row = *fix.victim->data.UnitData;
        row.canFlee = 1, fix.victim->data.UnitData = &row;
        fix.source->targtype = TARG_AIR;
        fix.source->s.origin2.x = 3300.0f, gi.LinkEntity(fix.source); /* in its sight */
        if (ticks) dal_tick(&fix);
        else dal_script_hit(&fix);
        T_EQ(fix.victim->currentmove->think == ai_stand, ticks);
        dal_end(&fix);
    }
}
#endif
