#ifdef BZ_TESTS
/* Damage keeps its fractions (#1663): 1.29.2 landed Thunder Clap on a Hero as 45.5 (65 x 0.70) and a Footman's 12
 * against 2 armor as 10.7, both in life and in GetEventDamage of EVENT_UNIT_DAMAGED (hero-effect probe). */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define DFRAC_DEF_LARGE 2u // WC3 defType index for Large (Footman's heavy armor); Normal attacks deal 1.0 to it
#define DFRAC_DEF_HERO 5u // WC3 defType index for Hero; DamageBonusSpells 0.70

void reset_entities(void);
void setup_test_world(void);

static edict_t *dfrac_unit(uint32_t player, float x, uint32_t def, float armor, float hp) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0.0f);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->unit_state->defense_type = def;
    u->unit_state->armor_value = armor;
    u->health.value = u->health.max_value = hp;
    u->die = unit_die;
    u->stand = unit_stand;
    return u;
}

static void dfrac_setup(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
}

TEST(wc3_damage_fraction, spell_damage_on_a_hero_keeps_the_half) {
    dfrac_setup();
    edict_t *caster = dfrac_unit(0, 0.0f, DFRAC_DEF_HERO, 0.0f, 500.0f);
    edict_t *hero = dfrac_unit(1, 64.0f, DFRAC_DEF_HERO, 0.0f, 600.0f);
    T_ASSERT(S_SpellDamage(hero, caster, 65));
    T_FEQ(hero->health.value, 554.5f, 0.001f); /* 1.29.2: 45.5; it landed 45 */
    T_ASSERT(S_SpellDamage(hero, caster, 125));
    T_FEQ(hero->health.value, 467.0f, 0.001f); /* 1.29.2: 87.5; it landed 87 */
}

TEST(wc3_damage_fraction, armor_reduced_attack_keeps_the_fraction) {
    dfrac_setup();
    edict_t *atk = dfrac_unit(0, 0.0f, DFRAC_DEF_LARGE, 0.0f, 500.0f);
    edict_t *tgt = dfrac_unit(1, 64.0f, DFRAC_DEF_LARGE, 2.0f, 500.0f);
    float const k = game.constants.combatConstantsLoaded ? game.constants.defenseArmor : 0.06f;
    float const dmg = G_AttackDamageWithType(atk, tgt, 12, ATK_NORMAL);
    T_FEQ(dmg, 12.0f / (1.0f + 2.0f * k), 0.001f); /* 1.29.2: 10.7; it was 10 */
    atk->unit_state->attack1.type = ATK_NORMAL;
    S_ResolveAttackHit(atk, tgt, 12); /* the roll: the hit takes the attack type and armor itself */
    T_FEQ(tgt->health.value, 500.0f - 12.0f / (1.0f + 2.0f * k), 0.001f);
}

/* The fractions add up: two 10.7 hits kill a unit with 21 life, which survived them at 10 each. */
TEST(wc3_damage_fraction, fractional_hits_sum_to_a_kill) {
    dfrac_setup();
    edict_t *atk = dfrac_unit(0, 0.0f, DFRAC_DEF_LARGE, 0.0f, 500.0f);
    edict_t *tgt = dfrac_unit(1, 64.0f, DFRAC_DEF_LARGE, 2.0f, 21.0f);
    atk->unit_state->attack1.type = ATK_NORMAL;
    S_ResolveAttackHit(atk, tgt, 12);
    T_ASSERT(!M_IsDead(tgt));
    S_ResolveAttackHit(atk, tgt, 12);
    T_ASSERT(M_IsDead(tgt));
}

/* A real hit's EVENT_UNIT_DAMAGED answers GetEventDamage with the fraction that will land. */
TEST(wc3_damage_fraction, live_damaged_event_reads_the_fraction) {
    edict_t *caster, *hero = NULL;
    dfrac_setup();
    caster = dfrac_unit(0, 0.0f, DFRAC_DEF_HERO, 0.0f, 500.0f);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  real g_dfrac = 0.0\n"
        "endglobals\n"
        "function dfrac_on_damaged takes nothing returns nothing\n"
        "  set g_dfrac = GetEventDamage()\n"
        "endfunction\n"
        "function dfrac_verify takes nothing returns nothing\n"
        "  call BJassAssert(g_dfrac > 45.49 and g_dfrac < 45.51, \"GetEventDamage 45.5\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local unit u = CreateUnit(Player(1), 'hfoo', 256.0, 256.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(t, function dfrac_on_damaged)\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].s.player == 1 && g_edicts[i].s.origin2.x > 200.0f) hero = &g_edicts[i];
    T_NOT_NULL(hero);
    if (!hero) return;
    hero->unit_state->defense_type = DFRAC_DEF_HERO;
    G_SetHealth(hero, 400.0f);
    T_ASSERT(S_SpellDamage(hero, caster, 65));
    jass_callbyname(level.vm, "dfrac_verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The fraction survives a save in both places it waits: in a damaged event still queued (gameEvent_t.amount) and in
 * the context of a handler that slept before it read GetEventDamage (the JASS snapshot's eventAmount). */
static cstring_t const dfrac_save_script =
    "globals\n"
    "  real g_dfrac_now = 0.0\n"
    "  real g_dfrac_late = 0.0\n"
    "  unit g_dfrac_vic = null\n"
    "endglobals\n"
    "function dfrac_on_hit takes nothing returns nothing\n"
    "  set g_dfrac_now = GetEventDamage()\n"
    "  call TriggerSleepAction(0.0)\n"
    "  set g_dfrac_late = GetEventDamage()\n"
    "endfunction\n"
    "function dfrac_verify_now takes nothing returns nothing\n"
    "  call BJassAssert(g_dfrac_now > 45.49 and g_dfrac_now < 45.51, \"queued GetEventDamage 45.5 after load\")\n"
    "endfunction\n"
    "function dfrac_verify_asleep takes nothing returns nothing\n"
    "  call BJassAssert(g_dfrac_now > 45.49 and g_dfrac_late == 0.0, \"handler asleep at the save\")\n"
    "endfunction\n"
    "function dfrac_verify_late takes nothing returns nothing\n"
    "  call BJassAssert(g_dfrac_late > 45.49 and g_dfrac_late < 45.51, \"slept GetEventDamage 45.5 after load\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set g_dfrac_vic = CreateUnit(Player(1), 'hfoo', 256.0, 256.0, 0.0)\n"
    "  call TriggerRegisterUnitEvent(t, g_dfrac_vic, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(t, function dfrac_on_hit)\n"
    "endfunction\n";

static edict_t *dfrac_save_setup(bool queued) {
    edict_t *hero = NULL;
    dfrac_setup();
    if (!run_test_jass(dfrac_save_script)) return NULL;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].s.player == 1 && g_edicts[i].s.origin2.x > 200.0f) hero = &g_edicts[i];
    if (!hero) return NULL;
    hero->unit_state->defense_type = DFRAC_DEF_HERO;
    G_SetHealth(hero, 400.0f);
    edict_t *caster = dfrac_unit(0, 0.0f, DFRAC_DEF_HERO, 0.0f, 500.0f);
    if (!queued) return S_SpellDamage(hero, caster, 65) ? hero : NULL;
    /* Supply a queued record directly to exercise the save codec. Actual damaging hits now notify inline. */
    gameEvent_t *event = G_PublishEventWithValue(hero, EVENT_UNIT_DAMAGED, caster, 45);
    if (!event) return NULL;
    event->amount = 45.5f;
    G_SetHealth(hero, 354.5f);
    return hero;
}

TEST(wc3_damage_fraction, queued_damaged_event_keeps_the_fraction_through_a_save) {
    cstring_t path = Test_TempPath("wc3-damage-fraction-queued.sav");
    bool found = false;
    T_NOT_NULL(dfrac_save_setup(true));
    T_ASSERT(WriteGame(path));
    for (uint32_t i = level.events.read; i != level.events.write; i++)
        if (G_QueuedEvent(i)->type == EVENT_UNIT_DAMAGED) G_QueuedEvent(i)->amount = 0.0f, found = true;
    T_ASSERT(found);
    T_ASSERT(ReadGame(path));
    remove(path);
    found = false;
    for (uint32_t i = level.events.read; i != level.events.write; i++)
        if (G_QueuedEvent(i)->type == EVENT_UNIT_DAMAGED) {
            T_FEQ(G_QueuedEvent(i)->amount, 45.5f, 0.001f);
            found = true;
        }
    T_ASSERT(found);
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "dfrac_verify_now", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_damage_fraction, sleeping_handler_keeps_the_fraction_through_a_save) {
    cstring_t path = Test_TempPath("wc3-damage-fraction-slept.sav");
    T_NOT_NULL(dfrac_save_setup(false));
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "dfrac_verify_asleep", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "dfrac_verify_late", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
