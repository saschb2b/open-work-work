#ifdef BZ_TESTS
/*
 * t_script_damage.c — UnitDamageTarget's attack and damage types, driven through the JASS native.
 *
 * The hit functions assert the native's return (true, but false for an attack type above 7); a failed assert
 * makes script_damage_hit answer -1. Covered: armor only for DAMAGE_TYPE_NORMAL, the DamageBonus cell of the attack and defense type, spell immunity
 * against magical attack/damage types, ethereal against physical ones, EtherealDamageBonus and its ally exception,
 * the min(amount, 1) floor, an attack type above 7 refused, and the Misc overrides (DamageBonus,
 * EtherealDamageBonus, MagicImmunesResistDamage) replacing the stock values.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
extern player_t *currentplayer;

/* Source a (player 0) and ally b (player 1, the targets' owner) hit plain t, spell-immune im, ethereal et and
 * Divine dv; each hit_* function is one UnitDamageTarget call with common.j's attack and damage type integers. */
static cstring_t const script_damage_jass =
    "globals\n"
    "  unit a = null\n"
    "  unit b = null\n"
    "  unit t = null\n"
    "  unit im = null\n"
    "  unit et = null\n"
    "  unit dv = null\n"
    "endglobals\n"
    "function hit takes unit s, unit w, real amount, integer at, integer dt returns nothing\n"
    "  local boolean ok = UnitDamageTarget(s, w, amount, true, false, ConvertAttackType(at), ConvertDamageType(dt), null)\n"
    "  call BJassAssert(ok == (at < 8), \"UnitDamageTarget refuses only an attack type above 7\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set b = CreateUnit(Player(1), 'hfoo', 128.0, 0.0, 0.0)\n"
    "  set t = CreateUnit(Player(1), 'hfoo', 256.0, 0.0, 0.0)\n"
    "  set im = CreateUnit(Player(1), 'hfoo', 384.0, 0.0, 0.0)\n"
    "  set et = CreateUnit(Player(1), 'hfoo', 512.0, 0.0, 0.0)\n"
    "  set dv = CreateUnit(Player(1), 'hfoo', 640.0, 0.0, 0.0)\n"
    "endfunction\n"
    /* ATTACK_TYPE_PIERCE (2) with DAMAGE_TYPE_NORMAL (4) and ENHANCED (5) */
    "function hit_pierce_normal takes nothing returns nothing\n"
    "  call hit(a, t, 100.0, 2, 4)\n"
    "endfunction\n"
    "function hit_pierce_enhanced takes nothing returns nothing\n"
    "  call hit(a, t, 100.0, 2, 5)\n"
    "endfunction\n"
    /* ATTACK_TYPE_MAGIC (4) with DAMAGE_TYPE_MAGIC (14); ATTACK_TYPE_NORMAL (0) with UNIVERSAL (26) */
    "function hit_immune_magic takes nothing returns nothing\n"
    "  call hit(a, im, 100.0, 4, 14)\n"
    "endfunction\n"
    "function hit_immune_universal takes nothing returns nothing\n"
    "  call hit(a, im, 100.0, 0, 26)\n"
    "endfunction\n"
    /* ATTACK_TYPE_MELEE (1) with DAMAGE_TYPE_NORMAL and UNIVERSAL; ATTACK_TYPE_NORMAL with DAMAGE_TYPE_MAGIC */
    "function hit_ethereal_melee takes nothing returns nothing\n"
    "  call hit(a, et, 100.0, 1, 4)\n"
    "endfunction\n"
    "function hit_ethereal_melee_universal takes nothing returns nothing\n"
    "  call hit(a, et, 100.0, 1, 26)\n"
    "endfunction\n"
    "function hit_ethereal_spell takes nothing returns nothing\n"
    "  call hit(a, et, 100.0, 0, 14)\n"
    "endfunction\n"
    "function hit_ethereal_spell_ally takes nothing returns nothing\n"
    "  call hit(b, et, 100.0, 0, 14)\n"
    "endfunction\n"
    /* ATTACK_TYPE_HERO (6) with ENHANCED against Divine: 10 x 0.05 is below the 1-point floor */
    "function hit_divine_hero takes nothing returns nothing\n"
    "  call hit(a, dv, 10.0, 6, 5)\n"
    "endfunction\n"
    "function hit_bad_attack_type takes nothing returns nothing\n"
    "  call hit(a, t, 100.0, 8, 4)\n"
    "endfunction\n";

typedef struct {
    edict_t *t, *im, *et, *dv;
} scriptDamageFix_t;

static edict_t *script_damage_unit_at(float x) {
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.origin.x == x)
        return &g_edicts[i];
    return NULL;
}

/* Runs the script and readies the targets: medium armor (defense type 1) with 5 armor, Anti-magic Shell on im,
 * Banish on et, Divine (6) on dv. */
static bool script_damage_setup(scriptDamageFix_t *fix) {
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    if (!run_test_jass(script_damage_jass)) return false;
    *fix = (scriptDamageFix_t){ script_damage_unit_at(256), script_damage_unit_at(384), script_damage_unit_at(512),
                                script_damage_unit_at(640) };
    if (!fix->t || !fix->im || !fix->et || !fix->dv) return false;
    for (edict_t **u = &fix->t; u <= &fix->dv; u++) {
        (*u)->unit_state->defense_type = 1;
        (*u)->unit_state->armor_value = 5.0f;
    }
    fix->dv->unit_state->defense_type = 6;
    unit_addtimedstatus(fix->im, "Bams", 1, 60.0f);
    unit_addtimedstatus(fix->et, "BHbn", 1, 60.0f);
    return unit_hasstatusstate(fix->im, WC3_STATUS_STATE_MAGIC_IMMUNE) &&
           unit_hasstatusstate(fix->et, WC3_STATUS_STATE_ETHEREAL);
}

/* The life one hit_* function takes from its target, starting from full life. */
static float script_damage_hit(edict_t *target, cstring_t fn) {
    float before;
    G_SetHealth(target, target->health.max_value);
    before = target->health.value;
    jass_callbyname(level.vm, fn, false);
    return jass_rterror_pending(level.vm) ? -1.0f : before - target->health.value;
}

/* Stock MiscGame: pierce against medium is 0.75, armor 5 divides by 1.3, spells against medium 1.0, Magic and
 * Spells take 1.66 against an ethereal target, the others 0. */
TEST(wc3_script_damage, unit_damage_target_applies_attack_and_damage_types) {
    scriptDamageFix_t fix;
    bool const old_loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false;
    T_ASSERT(script_damage_setup(&fix));
    T_FEQ(script_damage_hit(fix.t, "hit_pierce_normal"), 100.0f / 1.3f * 0.75f, 0.001f);  /* 57.7, kept (#1663) */
    T_FEQ(script_damage_hit(fix.t, "hit_pierce_enhanced"), 75.0f, 0.001f); /* no armor for ENHANCED */
    T_FEQ(script_damage_hit(fix.im, "hit_immune_magic"), 0.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.im, "hit_immune_universal"), 100.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.et, "hit_ethereal_melee"), 0.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.et, "hit_ethereal_melee_universal"), 0.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.et, "hit_ethereal_spell"), 166.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.et, "hit_ethereal_spell_ally"), 100.0f, 0.001f); /* EtherealDamageBonusAlly=0 */
    T_FEQ(script_damage_hit(fix.dv, "hit_divine_hero"), 1.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.t, "hit_bad_attack_type"), 0.0f, 0.001f);
    game.constants.combatConstantsLoaded = old_loaded;
}

/* A map's Misc values replace the stock ones: a non-stock pierce/medium cell and Spells ethereal bonus, and
 * MagicImmunesResistDamage=0, where immunity stops all but NORMAL, ENHANCED, DEMOLITION and UNIVERSAL damage and
 * ethereal stops nothing by itself, but a melee hit's ethereal bonus of 0 still leaves nothing. This asserted the
 * 1-point floor (1.0) for that hit until #1761; 1.29.2 with MagicImmunesResistDamage=0 in war3mapMisc.txt
 * (combat-ethereal.j) took 0.000 from a Banished enemy for every weapon attack type. */
TEST(wc3_script_damage, unit_damage_target_reads_map_misc_values) {
    scriptDamageFix_t fix;
    __typeof__(game.constants) const old = game.constants;
    T_ASSERT(script_damage_setup(&fix));
    game.constants.combatConstantsLoaded = true;
    memcpy(game.constants.etherealDamageBonus, g_stock_ethereal_bonus, sizeof(g_stock_ethereal_bonus));
    game.constants.defenseArmor = 0.06f;
    game.constants.damageBonus[ATK_PIERCE][1] = 0.4f;
    game.constants.damageBonus[ATK_SPELLS][1] = 1.0f;
    game.constants.etherealDamageBonus[ATK_SPELLS] = 2.5f;
    game.constants.etherealBonusAlly = false;
    game.constants.magicImmuneResist = true;
    T_FEQ(script_damage_hit(fix.t, "hit_pierce_normal"), 100.0f / 1.3f * 0.4f, 0.001f); /* 30.8, kept (#1663) */
    T_FEQ(script_damage_hit(fix.et, "hit_ethereal_spell"), 250.0f, 0.001f);
    game.constants.etherealBonusAlly = true;
    T_FEQ(script_damage_hit(fix.et, "hit_ethereal_spell_ally"), 250.0f, 0.001f);
    game.constants.magicImmuneResist = false;
    T_FEQ(script_damage_hit(fix.im, "hit_immune_magic"), 0.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.im, "hit_immune_universal"), 100.0f, 0.001f);
    T_FEQ(script_damage_hit(fix.et, "hit_ethereal_melee_universal"), 0.0f, 0.001f);
    game.constants = old;
}

/* UnitDamagePoint from a at (0,0) on the point (128,0), radius 200, 100 chaos/universal damage (no armor, 1.0 on
 * every defense type): a itself, its own b, enemy t and the invulnerable iv are in reach, far is not. point_delayed
 * waits 2 s; move_far brings far into reach before that. */
static cstring_t const damage_point_jass =
    "globals\n"
    "  unit a = null\n"
    "  unit far = null\n"
    "endglobals\n"
    "function point takes real delay, integer at, integer wt returns nothing\n"
    "  local boolean ok = UnitDamagePoint(a, delay, 200.0, 128.0, 0.0, 100.0, true, false, ConvertAttackType(at), "
    "ConvertDamageType(26), ConvertWeaponType(wt))\n"
    "  call BJassAssert(ok == (at < 8 and wt <= 24), \"UnitDamagePoint refuses attack types above 7, weapons above 24\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local unit iv\n"
    "  set a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  call CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0)\n"
    "  call CreateUnit(Player(1), 'hfoo', 256.0, 0.0, 0.0)\n"
    "  set iv = CreateUnit(Player(1), 'hfoo', 256.0, 128.0, 0.0)\n"
    "  set far = CreateUnit(Player(1), 'hfoo', 768.0, 0.0, 0.0)\n"
    "  call SetUnitInvulnerable(iv, true)\n"
    "endfunction\n"
    "function point_now takes nothing returns nothing\n"
    "  call point(0.0, 5, 0)\n"
    "endfunction\n"
    "function point_delayed takes nothing returns nothing\n"
    "  call point(2.0, 5, 0)\n"
    "endfunction\n"
    "function point_refused takes nothing returns nothing\n"
    "  call point(0.0, 8, 0)\n"
    "  call point(0.0, 5, 25)\n"
    "endfunction\n"
    "function move_far takes nothing returns nothing\n"
    "  call SetUnitPosition(far, 320.0, 0.0)\n"
    "endfunction\n";

typedef struct {
    edict_t *a, *b, *t, *iv, *far;
} damagePointFix_t;

static bool damage_point_setup(damagePointFix_t *fix) {
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    if (!run_test_jass(damage_point_jass)) return false;
    *fix = (damagePointFix_t){ script_damage_unit_at(0), script_damage_unit_at(128), NULL, NULL,
                               script_damage_unit_at(768) };
    FILTER_EDICTS(e, e->inuse && e->unit_state && e->s.origin.x == 256)
        *(e->s.origin.y == 0 ? &fix->t : &fix->iv) = e;
    if (!fix->a || !fix->b || !fix->t || !fix->iv || !fix->far) return false;
    /* The fixture's UnitBalance has no targeted-as column, so the footmen are given the ground type a real one has. */
    for (edict_t **u = &fix->a; u <= &fix->far; u++) {
        (*u)->targtype = TARG_GROUND;
        G_SetHealth(*u, (*u)->health.max_value);
    }
    return true;
}

static float damage_point_lost(edict_t *u) { return u->health.max_value - u->health.value; }

/* Every living, vulnerable unit in reach is hit, whoever owns it, the source too; invulnerable and out-of-reach
 * units are not. Attack types above 7 and weapon types above 24 are refused and hit nothing. */
TEST(wc3_script_damage, unit_damage_point_hits_every_owner_in_reach) {
    damagePointFix_t fix;
    if (!damage_point_setup(&fix)) { T_ASSERT(!"damage_point_setup"); return; }
    jass_callbyname(level.vm, "point_refused", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_FEQ(damage_point_lost(fix.a) + damage_point_lost(fix.b) + damage_point_lost(fix.t), 0.0f, 0.001f);
    jass_callbyname(level.vm, "point_now", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_FEQ(damage_point_lost(fix.a), 100.0f, 0.001f);
    T_FEQ(damage_point_lost(fix.b), 100.0f, 0.001f);
    T_FEQ(damage_point_lost(fix.t), 100.0f, 0.001f);
    T_FEQ(damage_point_lost(fix.iv), 0.0f, 0.001f);
    T_FEQ(damage_point_lost(fix.far), 0.0f, 0.001f);
}

/* A delay waits on the entity scheduler and hits what is in reach when it ends, so far, moved in meanwhile, is hit. */
TEST(wc3_script_damage, unit_damage_point_delay_hits_when_it_ends) {
    damagePointFix_t fix;
    if (!damage_point_setup(&fix)) { T_ASSERT(!"damage_point_setup"); return; }
    level.time = 1000;
    jass_callbyname(level.vm, "point_delayed", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    level.time = 2900; G_RunEntities();
    T_FEQ(damage_point_lost(fix.t), 0.0f, 0.001f);
    jass_callbyname(level.vm, "move_far", false);
    level.time = 3000; G_RunEntities();
    T_FEQ(damage_point_lost(fix.t), 100.0f, 0.001f);
    T_FEQ(damage_point_lost(fix.far), 100.0f, 0.001f);
    T_FEQ(damage_point_lost(fix.iv), 0.0f, 0.001f);
    FILTER_EDICTS(e, e->inuse && e->think == damage_point_think) T_ASSERT(!"the thinker hits once and is freed");
}

/* A pending delayed hit survives a save: its thinker, record and source come back and it still lands. */
TEST(wc3_save, unit_damage_point_delay_round_trips) {
    cstring_t path = Test_TempPath("damage-point-delay.bin");
    damagePointFix_t fix;
    edict_t *thinker = NULL;
    if (!damage_point_setup(&fix)) { T_ASSERT(!"damage_point_setup"); return; }
    uint32_t const t_index = fix.t->s.number, a_index = fix.a->s.number;
    level.time = 1000;
    jass_callbyname(level.vm, "point_delayed", false);
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    FILTER_EDICTS(e, e->inuse && e->think == damage_point_think) thinker = e;
    T_NOT_NULL(thinker);
    T_NOT_NULL(G_GetDamagePoint(thinker));
    T_ASSERT(thinker->owner == g_edicts + a_index);
    T_EQ(G_GetDamagePoint(thinker)->fire_ms, 3000u);
    level.time = 3000; G_RunEntities();
    T_FEQ(damage_point_lost(g_edicts + t_index), 100.0f, 0.001f);
}
#endif
