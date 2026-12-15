#ifdef BZ_TESTS
/* Defend deflects arrows as 1.29.2 does (#1763). tools/parity/probes/defend-deflect.j, six Archers on six Footmen
 * with Defend (Adef stock: DataA 0.5, DataF 30, DataG 0, DataH 1) for 122 arrows: 64 fired EVENT_UNIT_DAMAGED with 0
 * damage (52%), 34 of the arrows came back to their Archer (28%), and a Footman took 3.63 a hit on average. Two
 * rolls of DataF: one at the missile's impact sends the arrow back, one as the hit lands blocks it; each deflected
 * hit fires the damage event with 0 from the attacker. Ours fired nothing for a returned arrow and never blocked a
 * hit: 7.51 a hit. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

void reset_entities(void);
void setup_test_world(void);
void SV_Physics_Toss(edict_t *ent);

#define DDF_HITS 400 // hits; enough that 30% of them lands within the band below
#define DDF_LOW 90   // blocked hits; 30% of 400 is 120, sigma 9.2: more than three sigma below
#define DDF_HIGH 150 // blocked hits; more than three sigma above

/* The stock Adef row with DataF `chance`: 50% Piercing damage taken, no deflected damage, spells never deflected. The
 * parsed table keeps a pointer to its text, so the text outlives the call. */
static slkTestData_t *ddf_rows(cstring_t chance) {
    static char slk[1024];
    snprintf(slk, sizeof(slk), "ID;PWXL;N;EBB;Y2;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"DataF1\"\n"
        "C;Y1;X9;K\"DataG1\"\nC;Y1;X10;K\"DataH1\"\n"
        "C;Y2;X1;K\"Adef\"\nC;Y2;X2;K\"Adef\"\nC;Y2;X3;K\"0.5\"\nC;Y2;X4;K\"1\"\n"
        "C;Y2;X5;K\"0.3\"\nC;Y2;X7;K\"1\"\nC;Y2;X8;K\"%s\"\nC;Y2;X9;K\"0\"\nC;Y2;X10;K\"1\"\nE\n", chance);
    return parse_slk_string(slk);
}

/* The EVENT_UNIT_DAMAGED events on `target` published from `from` on: their count, and in `zero` those with 0. */
static uint32_t ddf_damaged(uint32_t from, edict_t const *target, edict_t const *source, uint32_t *zero) {
    uint32_t n = 0;
    *zero = 0;
    for (uint32_t i = from; i != level.events.write; i++) {
        gameEvent_t const *e = G_QueuedEvent(i);
        if (e->type != EVENT_UNIT_DAMAGED || e->edict != target || e->source != source) continue;
        n++;
        if (e->amount == 0.0f && e->is_attack) (*zero)++;
    }
    return n;
}

/* A Piercing hit that lands on a Defend unit is blocked DataF percent of the time: it fires the damage event with 0
 * and takes no life. A plain hit is never blocked. */
TEST(wc3_defend_deflect, a_landing_pierce_hit_is_blocked_at_the_deflect_chance) {
    slkTestData_t *rows, *old;
    bool const loaded = game.constants.combatConstantsLoaded, deflect = game.constants.defendDeflection;
    edict_t *att = NULL, *tgt = NULL, *other = NULL;
    reset_entities(); setup_test_world();
    rows = ddf_rows("30"), old = G_SetSLKRows("AbilityData", rows);
    game.constants.combatConstantsLoaded = true, game.constants.defendDeflection = true;
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit source = null\n"
        "  unit defending = null\n"
        "  integer hits = 0\n"
        "  integer blocked = 0\n"
        "  integer plain = 0\n"
        "endglobals\n"
        "function on_hit takes nothing returns nothing\n"
        "  call BJassAssert(GetEventDamageSource() == source, \"same attacker across both event paths\")\n"
        "  if GetTriggerUnit() == defending then\n"
        "    set hits = hits + 1\n"
        "    if GetEventDamage() == 0.0 and BlzGetEventIsAttack() then\n"
        "      set blocked = blocked + 1\n"
        "    endif\n"
        "  else\n"
        "    call BJassAssert(GetEventDamage() > 0.0, \"plain hits are never blocked\")\n"
        "    set plain = plain + 1\n"
        "  endif\n"
        "endfunction\n"
        "function verify_hits takes nothing returns nothing\n"
        "  call BJassAssert(hits == " BZ_XSTR(DDF_HITS) ", \"every hit reaches its handler once\")\n"
        "  call BJassAssert(blocked >= " BZ_XSTR(DDF_LOW) " and blocked <= " BZ_XSTR(DDF_HIGH)
        ", \"blocked hits match Defend chance\")\n"
        "  call BJassAssert(plain == 50, \"every plain hit reaches its handler\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set source = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set defending = CreateUnit(Player(0), 'hfoo', 60.0, 0.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(t, defending, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerRegisterUnitEvent(t, CreateUnit(Player(0), 'hfoo', -60.0, 0.0, 0.0), EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(t, function on_hit)\n"
        "endfunction\n"));
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == MAKEFOURCC('h','f','o','o')) {
        if (unit->s.player == 1) att = unit;
        else if (unit->s.origin2.x > 0.0f) tgt = unit;
        else other = unit;
    }
    T_ASSERT(att && tgt && other);
    if (!att || !tgt || !other) goto cleanup;
    att->unit_state->attack1.type = ATK_PIERCE;
    tgt->health.value = tgt->health.max_value = other->health.value = other->health.max_value = 100000.0f;
    unit_addstatus(tgt, "Adef", 1);
    G_SeedRandom(1763);
    FOR_LOOP(i, DDF_HITS) S_ResolveAttackHit(att, tgt, 16.0f);
    FOR_LOOP(i, 50) S_ResolveAttackHit(att, other, 16.0f);
    G_RunEvents();
    jass_callbyname(level.vm, "verify_hits", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
cleanup:
    game.constants.combatConstantsLoaded = loaded, game.constants.defendDeflection = deflect;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* An arrow Defend sends back hits its target for nothing first: the damage event with 0, from the Archer. */
TEST(wc3_defend_deflect, a_returned_arrow_fires_the_damage_event_with_zero) {
    slkTestData_t *rows, *old;
    bool const loaded = game.constants.combatConstantsLoaded, deflect = game.constants.defendDeflection;
    edict_t *att, *tgt, *missile;
    uint32_t from, zero;
    float hp;
    reset_entities(); setup_test_world();
    rows = ddf_rows("100"), old = G_SetSLKRows("AbilityData", rows);
    game.constants.combatConstantsLoaded = true, game.constants.defendDeflection = true;
    memset(level.alliances, 0, sizeof(level.alliances));
    att = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    tgt = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300, 0);
    att->s.player = 1, att->unit_state->attack1.type = ATK_PIERCE;
    unit_addstatus(tgt, "Adef", 1);
    hp = tgt->health.value;
    missile = G_Spawn();
    missile->owner = att, missile->goalentity = tgt, missile->movetype = MOVETYPE_FLYMISSILE;
    G_InitMissile(missile);
    missile->missile->attack_type = ATK_PIERCE, missile->missile->owner_spawn_time = att->spawn_time;
    missile->velocity = 100000.0f, missile->damage = 16, missile->s.origin = tgt->s.origin;
    from = level.events.write;
    SV_Physics_Toss(missile);
    T_ASSERT(missile->inuse && missile->missile->reflected && missile->goalentity == att);
    T_EQ(ddf_damaged(from, tgt, att, &zero), 1);
    T_EQ(zero, 1);
    T_FEQ(tgt->health.value, hp, 0.001f);
    game.constants.combatConstantsLoaded = loaded, game.constants.defendDeflection = deflect;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
/* What a hit blocked as it lands still does; 1.29.2 is not measured for it (#1939). Feedback, which acts before
 * Defend's roll, still burns its mana; what follows the damage (Spiked Carapace's return, life steal, Pillage) sees
 * nothing. A plain hit on a second Carapace unit shows the return works in this fixture. */
TEST(wc3_defend_deflect, a_blocked_hit_burns_feedback_mana_and_returns_nothing) {
    static UnitAbilities_t const fbk = { .abilList = "Afbk" };
    static char const slk[] = "ID;PWXL;N;EBB;Y4;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"DataF1\"\n"
        "C;Y1;X9;K\"DataG1\"\nC;Y1;X10;K\"DataH1\"\n"
        "C;Y2;X1;K\"Afbk\"\nC;Y2;X2;K\"Afbk\"\nC;Y2;X3;K\"20\"\nC;Y2;X4;K\"1\"\nC;Y2;X5;K\"4\"\nC;Y2;X6;K\"1\"\n"
        "C;Y3;X1;K\"AUts\"\nC;Y3;X2;K\"AUts\"\nC;Y3;X3;K\"0.5\"\n"
        "C;Y4;X1;K\"Adef\"\nC;Y4;X2;K\"Adef\"\nC;Y4;X3;K\"0.5\"\nC;Y4;X4;K\"1\"\nC;Y4;X5;K\"0.3\"\n"
        "C;Y4;X7;K\"1\"\nC;Y4;X8;K\"100\"\nC;Y4;X9;K\"0\"\nC;Y4;X10;K\"1\"\nE\n";
    slkTestData_t *rows, *old;
    bool const loaded = game.constants.combatConstantsLoaded, deflect = game.constants.defendDeflection;
    edict_t *att, *tgt, *other;
    uint32_t from, zero;
    float att_hp, tgt_hp;
    reset_entities(); setup_test_world();
    rows = parse_slk_string(slk), old = G_SetSLKRows("AbilityData", rows);
    game.constants.combatConstantsLoaded = true, game.constants.defendDeflection = true;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    att = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    tgt = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 60, 0);
    other = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -60, 0);
    att->s.player = 1, att->data.UnitAbilities = &fbk;
    att->unit_state->attack1.type = ATK_PIERCE, att->unit_state->attack1.weapon = WPN_NORMAL;
    tgt->unit_state->ranks[0] = other->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','U','t','s'), .level = 1);
    tgt->mana.value = tgt->mana.max_value = 50.0f;
    unit_addstatus(tgt, "Adef", 1);
    att_hp = att->health.value, tgt_hp = tgt->health.value;
    from = level.events.write;
    S_ResolveAttackHit(att, tgt, 16.0f);
    T_EQ(ddf_damaged(from, tgt, att, &zero), 1);
    T_EQ(zero, 1);
    T_FEQ(tgt->health.value, tgt_hp, 0.001f);
    T_FEQ(att->health.value, att_hp, 0.001f); /* no Carapace return */
    T_FEQ(tgt->mana.value, 30.0f, 0.001f); /* Feedback burned 20 */
    S_ResolveAttackHit(att, other, 16.0f);
    T_ASSERT(att->health.value < att_hp);
    game.constants.combatConstantsLoaded = loaded, game.constants.defendDeflection = deflect;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
