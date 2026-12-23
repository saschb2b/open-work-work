#ifdef BZ_TESTS
/*
 * t_paused_buffs.c - what PauseUnit and ShowUnit keep from a unit (#3114) and how Unholy Frenzy hurts (#3115).
 *
 * 1.29.2 (tools/parity/probes/held-buffs.j, held-ticks.j, held-beats.j, held-area.j): on a paused unit every buff's time
 * stands still, and so do the beats of the buffs that hurt it, with Soul Burn and the healing buffs as exceptions.
 * Repeated area damage hits a paused unit once, or not at all when it was hit within the last beat. A hidden unit is
 * spared by every area spell. frenzy-ticks.j: Unholy Frenzy is one hit a second by its caster, the first at the cast.
 * Here a paused and a hidden unit took every hit, and Unholy Frenzy took the life away without an event or a killer.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../skills/s_pulse_marks.h"
bool check_jass(cstring_t func);

#define PBF_START 1000u // milliseconds; level.time at the cast
#define PBF_PAUSE 3000u // milliseconds; how long the unit is held
#define PBF_LIFE 2000.0f // hit points; more than any scene takes

/* Dur 6 (Unholy Frenzy, Soul Burn), else 5. DataA to DataF and the areas are no stock numbers. */
static char const pbf_rows[] =
    "ID;PWXL;N;E\nB;X17;Y13;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\nC;X7;K\"Area1\"\n"
    "C;X8;K\"Rng1\"\nC;X9;K\"Cast1\"\nC;X10;K\"DataA1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\nC;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\n"
    "C;X15;K\"DataF1\"\nC;X16;K\"BuffID1\"\nC;X17;K\"EfctID1\"\n"
#define PBF_ROW(Y, CODE, BASE, TARGS, DUR, AREA, A, B, C, D, E, BUFF) \
    "C;Y" #Y ";X1;K\"" CODE "\"\nC;X2;K\"" BASE "\"\nC;X3;K1\nC;X4;K\"" TARGS "\"\nC;X5;K" #DUR "\nC;X6;K" #DUR "\nC;X7;K" #AREA "\n" \
    "C;X8;K900\nC;X9;K1\nC;X10;K" #A "\nC;X11;K" #B "\nC;X12;K" #C "\nC;X13;K" #D "\nC;X14;K" #E "\nC;X16;K\"" BUFF "\"\n"
    PBF_ROW(2, "Auhf", "Auhf", "air,ground,organic", 6, 0, 0.75, 4, 0, 0, 0, "BUhf")
    PBF_ROW(3, "ANso", "ANso", "ground,enemy", 6, 0, 7, 1, 0.5, 0, 0, "BNso")
    PBF_ROW(4, "AEim", "AEim", "ground,enemy,neutral,organic", 0, 170, 11, 0, 0, 0, 0, "BEim")
    PBF_ROW(5, "ANpi", "ANpi", "ground,enemy,neutral,organic", 0, 170, 12, 0, 0, 0, 0, "BNpi")
    PBF_ROW(6, "AIcf", "ANpi", "ground,enemy,neutral", 0, 170, 13, 0, 0, 0, 0, "BIcf")
    PBF_ROW(7, "AOww", "AOww", "ground,structure,debris,enemy,neutral", 5, 210, 95, 0, 0, 0, 0, "BOww")
    PBF_ROW(8, "Alsh", "Alsh", "ground,friend,enemy,neutral", 5, 170, 30, 0, 0, 0, 0, "Blsh,Blsa")
    PBF_ROW(9, "ANrf", "ANrf", "ground,enemy", 1, 200, 5, 21, 1, 0.5, 0, "BNrd,BNrf")
    PBF_ROW(10, "AHbz", "AHbz", "ground,enemy", 1, 200, 5, 22, 1, 0.5, 0, "BHbd,BHbz")
    PBF_ROW(11, "AOeq", "AOeq", "ground,structure", 5, 250, 0.5, 45, 0, 0, 0, "BOeq,BOea")
    PBF_ROW(12, "ANbf", "ANbf", "ground,air", 5, 125, 65, 520, 375, 300, 8, "BNbf")
    PBF_ROW(13, "AEsh", "AEsh", "ground,enemy", 15, 0, 10, 0.5, 0, 0, 75, "BEsh") "C;X9;K3\n" /* a beat of 3 s */ "E\n";

static UnitBalance_t const pbf_still = { .healthRegenType = "none" };
static slkTestData_t *pbf_old, *pbf_new;

static edict_t *pbf_unit(uint32_t player, float x, UnitAbilities_t const *skills) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0.0f);
    if (skills) unit->data.UnitAbilities = skills;
    unit->s.player = player, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->stand = unit_stand;
    unit->data.UnitBalance = &pbf_still;
    unit->health.value = unit->health.max_value = PBF_LIFE;
    unit->mana.value = unit->mana.max_value = 1000.0f;
    unit->unit_state->armor_value = 0.0f, unit->unit_state->weaps_on = WC3_WEAPS_ON_SET; /* nobody fights */
    unit_stand(unit);
    unit->think = monster_think;
    return unit;
}

static void pbf_begin(void) {
    reset_entities(); setup_test_world(); level.time = PBF_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    pbf_new = parse_slk_string(pbf_rows), pbf_old = G_SetSLKRows("AbilityData", pbf_new);
    T_ASSERT(G_TestPushAbilityConfig("[ANbf]\nMissilespeed=1050\n"));
}

static void pbf_end(void) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", pbf_old); free_slk_rows(pbf_new);
}

static void pbf_run_to(uint32_t ms) {
    while (level.time < PBF_START + ms) { level.time += FRAMETIME; level.framenum++; G_RunEntities(); G_RunEvents(); }
}

static void pbf_hide(edict_t *unit) {
    unit->s.renderfx |= RF_HIDDEN;
    G_SetUnitFlag(unit, UNIT_FLAG_SCRIPT_HIDDEN, true);
}

/* How a scene's source goes to work on the target, or on the point it stands at. */
typedef enum { PBF_AT_UNIT, PBF_AT_POINT, PBF_AT_ONCE, PBF_OWNED, PBF_SHIELD, PBF_HAZED } pbfCast_t;
typedef struct { cstring_t code; pbfCast_t cast; cstring_t mark; bool building; } pbfScene_t;

static edict_t *pbf_cast(pbfScene_t const *scene, edict_t *target) {
    static UnitAbilities_t skills;
    uint32_t const code = FS_SLKKey(scene->code);
    skills = (UnitAbilities_t){ .abilList = scene->cast == PBF_SHIELD ? NULL : scene->code };
    edict_t *source = pbf_unit(0, scene->cast == PBF_AT_POINT ? 700.0f : 100.0f, &skills);
    switch (scene->cast) {
    case PBF_AT_POINT: T_ASSERT(S_CastPointTargetSpell(source, code, &target->s.origin2)); break;
    case PBF_AT_ONCE: T_ASSERT(S_CastNoTargetSpell(source, code)); break;
    case PBF_OWNED: break;
    case PBF_HAZED:
        T_NOT_NULL(unit_applystatus(target, &MAKE(status_application_t, .buff = "BNdh", .level = 1, .duration = 60.0f)));
        T_ASSERT(S_CastPointTargetSpell(source, code, &target->s.origin2));
        break;
    default: {
        abilityitem_t item = S_AbilityItem(code);
        spellTarget_t const at = { .type = SPELL_TARGET_UNIT, .entity = scene->cast == PBF_SHIELD ? source : target };
        S_AbilityMessage(source, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &at));
    } }
    return source;
}

static edict_t *pbf_target(pbfScene_t const *scene) {
    edict_t *target = pbf_unit(1, 0.0f, NULL);
    if (scene->building) target->targtype = TARG_STRUCTURE, target->s.flags |= EF_BUILDING;
    return target;
}

typedef struct { float lost, held; uint32_t last; } pbfTrace_t;

/* Twelve seconds of a scene, the target paused for PBF_PAUSE from 1.5 s on if `pause` says so. */
static pbfTrace_t pbf_trace(pbfScene_t const *scene, bool pause) {
    pbfTrace_t trace = { 0 };
    pbf_begin();
    edict_t *target = pbf_target(scene);
    pbf_cast(scene, target);
    for (uint32_t ms = 0; ms <= 12000; ms += FRAMETIME) {
        float const before = target->health.value;
        if (pause && ms == 1500) G_PauseUnit(target, true);
        if (pause && ms == 1500 + PBF_PAUSE) G_PauseUnit(target, false);
        if (ms) pbf_run_to(ms);
        float const lost = (ms ? before : PBF_LIFE) - target->health.value;
        if (lost > 0.0f) trace.last = ms, trace.lost += lost;
        if (ms >= 1500 + FRAMETIME && ms <= 1500 + PBF_PAUSE) trace.held += lost;
    }
    pbf_end();
    return trace;
}

/* Unholy Frenzy, Breath of Fire's burn and Rain of Fire's: nothing is lost, it all comes later. */
TEST(wc3_paused_buffs, the_beats_that_hurt_wait_for_the_unpause) {
    static pbfScene_t const scenes[] = { { "Auhf", PBF_AT_UNIT }, { "ANbf", PBF_HAZED } };
    FOR_LOOP(i, sizeof(scenes) / sizeof(*scenes)) {
        pbfTrace_t const run = pbf_trace(scenes + i, false), held = pbf_trace(scenes + i, true);
        T_ASSERT(run.lost > 0.0f);
        T_FEQ(held.held, 0.0f, 0.001f);
        T_FEQ(held.lost, run.lost, 0.01f);
        /* A whole second passes after the unpause, not the rest of the one the pause broke off. */
        T_EQ(held.last, run.last + PBF_PAUSE + (1500 - run.last % 1000) % 1000);
    }
}

/* Soul Burn's beat goes on while its time stands still, so a pause makes it hurt more. */
TEST(wc3_paused_buffs, soul_burn_goes_on_and_lasts_longer) {
    static pbfScene_t const scene = { "ANso", PBF_AT_UNIT };
    pbfTrace_t const run = pbf_trace(&scene, false), held = pbf_trace(&scene, true);
    T_FEQ(run.lost, 6 * 7.0f, 0.01f);
    T_FEQ(held.held, 3 * 7.0f, 0.01f);
    T_FEQ(held.lost, 9 * 7.0f, 0.01f);
    T_EQ(held.last, run.last + PBF_PAUSE);
}

/* Which beats wait: the ability behind the buff says so, whatever the buff is called. */
TEST(wc3_paused_buffs, only_the_beats_of_damage_wait) {
    static struct { cstring_t code; bool waits; } const rows[] = {
        { "Aven", true }, { "Aspo", true }, { "AEsh", true }, { "AEer", true }, { "ANdo", true }, { "Apxf", true },
        { "Auhf", true }, { "Aliq", true }, { "Abof", true }, { "Arej", false }, { "ANso", false }, { "AOwk", false },
        { "Acyc", false }, { "Amfl", false },
    };
    pbf_begin();
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *unit = pbf_unit(1, 0.0f, NULL);
        heroabilitystatus_t *status = unit_applystatus(unit, &MAKE(status_application_t, .buff = "Bzzz", .level = 1,
                                                                   .duration = 20.0f, .source_ability = FS_SLKKey(rows[i].code)));
        uint32_t const beat = status->next_tick = level.time + 700u, end = status->timestamp;
        S_HoldPausedBuffs(unit);
        if (status->next_tick != beat || status->timestamp != end) T_STREQ(rows[i].code, "runs on a free unit");
        G_PauseUnit(unit, true);
        S_HoldPausedBuffs(unit);
        uint32_t const held = level.time + FRAMETIME + (FS_SLKKey(rows[i].code) == FS_SLKKey("AEsh") ? 3000u : 1000u);
        if (status->next_tick != (rows[i].waits ? held : beat)) T_STREQ(rows[i].code, "waits or goes on");
        T_EQ(status->timestamp, end + FRAMETIME);
        status->next_tick = level.time; /* laid during the pause: due as soon as it is over */
        S_HoldPausedBuffs(unit);
        if (rows[i].waits) T_EQ(status->next_tick, level.time + 1u);
        G_FreeEdict(unit);
    }
    pbf_end();
}

static pbfScene_t const pbf_pulses[] = {
    { "AEim", PBF_AT_ONCE, "BEim" }, { "ANpi", PBF_OWNED, "BNpi" }, { "AIcf", PBF_OWNED, "BIcf" },
    { "AOww", PBF_AT_ONCE, "BOww" }, { "Alsh", PBF_SHIELD, "Blsh" }, { "ANrf", PBF_AT_POINT, "BNrf" },
    { "AHbz", PBF_AT_POINT, "BHbz" }, { "AOeq", PBF_AT_POINT, "BOea", true },
};

static uint32_t pbf_hits(edict_t const *target, uint32_t ms) {
    float life = target->health.value;
    uint32_t hits = 0;
    for (uint32_t at = level.time - PBF_START; at < ms;) {
        pbf_run_to(at += FRAMETIME);
        if (target->health.value < life - 0.001f) hits++;
        life = target->health.value;
    }
    return hits;
}

/* A unit paused before the first pulse takes that one alone, one paused after a hit none until the pause is over. */
TEST(wc3_paused_buffs, repeated_area_damage_hits_a_paused_unit_once) {
    FOR_LOOP(i, sizeof(pbf_pulses) / sizeof(*pbf_pulses)) {
        pbfScene_t const *scene = pbf_pulses + i;
        pbf_begin();
        edict_t *target = pbf_target(scene);
        G_PauseUnit(target, true);
        pbf_cast(scene, target);
        uint32_t const held = pbf_hits(target, 3400) + (target->health.value < PBF_LIFE && scene->cast == PBF_SHIELD);
        if (held != 1) { T_EQ(held, 1u); T_STREQ(scene->code, "one hit while it is paused"); }
        T_ASSERT(S_UnitHasStatus(target, FS_SLKKey(scene->mark)) || S_UnitHasPulseMark(target, FS_SLKKey(scene->mark)));
        G_PauseUnit(target, false);
        uint32_t const free = pbf_hits(target, 4600);
        if (!free) T_STREQ(scene->code, "hits again after the unpause");
        G_PauseUnit(target, true);
        uint32_t const again = pbf_hits(target, 6000);
        if (again) T_STREQ(scene->code, "no hit in a pause that follows one");
        pbf_end();
    }
}

TEST(wc3_paused_buffs, area_spells_pass_over_a_hidden_unit) {
    static pbfScene_t const once = { "ANbf", PBF_HAZED };
    FOR_LOOP(i, sizeof(pbf_pulses) / sizeof(*pbf_pulses) + 1) {
        pbfScene_t const *scene = i < sizeof(pbf_pulses) / sizeof(*pbf_pulses) ? pbf_pulses + i : &once;
        pbf_begin();
        edict_t *target = pbf_target(scene), *beside = pbf_target(scene);
        pbf_hide(target);
        pbf_cast(scene, target);
        pbf_run_to(3500);
        if (target->health.value < PBF_LIFE) T_STREQ(scene->code, "spares a hidden unit");
        if (beside->health.value == PBF_LIFE) T_STREQ(scene->code, "hits the one beside it");
        pbf_end();
    }
}

/* Chain Lightning and the other bouncing spells jump past it. */
TEST(wc3_paused_buffs, a_bounce_passes_over_a_hidden_unit) {
    pbf_begin();
    edict_t *source = pbf_unit(0, 0.0f, NULL), *first = pbf_unit(1, 100.0f, NULL), *next = pbf_unit(1, 200.0f, NULL);
    T_ASSERT(S_SpellBounceTargetAllowed(source, FS_SLKKey("ANrf"), first, next, 500.0f, false));
    pbf_hide(next);
    T_ASSERT(!S_SpellBounceTargetAllowed(source, FS_SLKKey("ANrf"), first, next, 500.0f, false));
    T_ASSERT(S_SpellAllowsTarget(FS_SLKKey("ANrf"), source, next)); /* a spell at the unit itself still reaches it */
    pbf_end();
}

/* The carrier's shield stands still with it, and one that is taken off the map strikes nobody any more. */
TEST(wc3_paused_buffs, a_paused_carriers_lightning_shield_waits) {
    static pbfScene_t const scene = { "Alsh", PBF_SHIELD };
    pbf_begin();
    edict_t *target = pbf_target(&scene), *carrier = pbf_cast(&scene, target);
    pbf_run_to(1100);
    float const life = target->health.value;
    T_FEQ(life, PBF_LIFE - 45.0f, 0.01f); /* at 0, 0.5 and 1 s */
    G_PauseUnit(carrier, true);
    pbf_run_to(4100);
    T_FEQ(target->health.value, life, 0.001f);
    G_PauseUnit(carrier, false);
    pbf_run_to(12000);
    T_FEQ(target->health.value, PBF_LIFE - 10 * 15.0f, 0.01f); /* 5 s of it in all */
    pbf_end();
    pbf_begin();
    target = pbf_target(&scene), carrier = pbf_cast(&scene, target);
    float const struck = target->health.value;
    level.time += 600;
    G_DeferFreeEdict(carrier);
    FILTER_EDICTS(ent, ent->inuse && ent->think == lsh_think) { ent->think(ent); break; }
    T_FEQ(target->health.value, struck, 0.001f);
    pbf_end();
}

/* A source of a pulse beside the target, with an ability list of its own. */
static edict_t *pbf_source(pbfScene_t const *scene, UnitAbilities_t *skills, float x) {
    uint32_t const code = FS_SLKKey(scene->code);
    *skills = (UnitAbilities_t){ .abilList = scene->cast == PBF_SHIELD ? NULL : scene->code };
    edict_t *source = pbf_unit(0, x, skills);
    abilityitem_t item = S_AbilityItem(code);
    spellTarget_t const self = { .type = SPELL_TARGET_UNIT, .entity = source };
    if (scene->cast == PBF_AT_ONCE) T_ASSERT(S_CastNoTargetSpell(source, code));
    if (scene->cast == PBF_SHIELD) S_AbilityMessage(source, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &self));
    return source;
}

/* The life the target loses in the 4 s after b starts, 0.5 s after a, while both work (a Dur of 5 s ends a first);
 * b NULL for a alone. */
static float pbf_pair(pbfScene_t const *a, pbfScene_t const *b) {
    static UnitAbilities_t skills[2];
    pbf_begin();
    edict_t *target = pbf_unit(1, 0.0f, NULL);
    pbf_source(a, &skills[0], 100.0f);
    pbf_run_to(500);
    if (b) pbf_source(b, &skills[1], -100.0f);
    float const life = target->health.value;
    pbf_run_to(4500);
    float const lost = life - target->health.value;
    pbf_end();
    return lost;
}

/* Two sources of a kind beside one unit hit it as one: 1.29.2's unit took all of it from the first (pulse-stack.j,
 * #3202). Here it took both. Different kinds, an Immolation and a Lightning Shield, still both hit. */
TEST(wc3_paused_buffs, two_sources_of_a_kind_hit_as_one) {
    static pbfScene_t const immolation = { "AEim", PBF_AT_ONCE }, permanent = { "ANpi", PBF_OWNED },
        cloak = { "AIcf", PBF_OWNED }, bladestorm = { "AOww", PBF_AT_ONCE }, shield = { "Alsh", PBF_SHIELD };
    static struct { pbfScene_t const *a, *b; } const pairs[] = {
        { &immolation, &immolation }, { &immolation, &permanent }, { &immolation, &cloak }, { &permanent, &cloak },
        { &bladestorm, &bladestorm }, { &shield, &shield },
    };
    FOR_LOOP(i, sizeof(pairs) / sizeof(*pairs)) {
        float const alone = pbf_pair(pairs[i].a, NULL), both = pbf_pair(pairs[i].a, pairs[i].b);
        T_ASSERT(alone > 0.0f);
        if (fabsf(both - alone) > 0.01f) { T_FEQ(both, alone, 0.01f); T_STREQ(pairs[i].b->code, "hits as one"); }
    }
    T_ASSERT(pbf_pair(&immolation, &shield) > pbf_pair(&immolation, NULL) + 1.0f);
}

/* Unholy Frenzy, seen by a script. */
static char const pbf_script[] =
    "globals\n unit caster\n unit other\n unit victim\n integer hits = 0\n integer zeros = 0\n integer byother = 0\n real sum = 0\n"
    " integer deaths = 0\n boolean mine = true\nendglobals\n"
    "function Hit takes nothing returns nothing\n"
    " if GetEventDamage() > 0.0 then\n  set hits = hits + 1\n  set sum = sum + GetEventDamage()\n"
    "  set mine = mine and GetEventDamageSource() == caster\n"
    "  if GetEventDamageSource() == other then\n   set byother = byother + 1\n  endif\n"
    " else\n  set zeros = zeros + 1\n endif\nendfunction\n"
    "function Dies takes nothing returns nothing\n if GetKillingUnit() == caster then\n  set deaths = deaths + 1\n endif\nendfunction\n"
    "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
    " set caster = CreateUnit(Player(0), 'hfoo', 3600, 3000, 180)\n set other = CreateUnit(Player(0), 'hfoo', 3600, 3200, 180)\n"
    " set victim = CreateUnit(Player(0), 'hfoo', 3000, 3000, 0)\n"
    " call SetUnitUserData(caster, 11)\n call SetUnitUserData(other, 12)\n call SetUnitUserData(victim, 13)\n"
    " call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DAMAGED)\n call TriggerAddAction(t, function Hit)\n"
    " set t = CreateTrigger()\n call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DEATH)\n call TriggerAddAction(t, function Dies)\nendfunction\n"
    "function First takes nothing returns nothing\n call BJassAssert(hits == 1 and mine and sum == 4.0, \"the first at the cast\")\nendfunction\n"
    "function All takes nothing returns nothing\n call BJassAssert(hits == 6 and mine and sum == 24.0, \"one a second for Dur\")\nendfunction\n"
    "function Kill takes nothing returns nothing\n call BJassAssert(hits == 2 and deaths == 1, \"the caster's kill\")\nendfunction\n"
    "function Zeros takes nothing returns nothing\n call BJassAssert(hits == 1 and zeros == 3, \"0 on an invulnerable unit\")\nendfunction\n"
    "function Taken takes nothing returns nothing\n call BJassAssert(hits == 9 and byother == 6, \"the other caster's, at the old beat\")\nendfunction\n"
    "function Alone takes nothing returns nothing\n call BJassAssert(hits == 6 and not mine, \"goes on without its caster\")\nendfunction\n";

static edict_t *pbf_jass_unit(int data) {
    static UnitAbilities_t const skills = { .abilList = "Auhf" };
    FILTER_EDICTS(ent, ent->inuse && ent->user_data == data) {
        ent->data.UnitAbilities = &skills, ent->data.UnitBalance = &pbf_still;
        ent->health.value = ent->health.max_value = PBF_LIFE;
        return ent;
    }
    return NULL;
}

static void pbf_frenzy(edict_t *caster, edict_t *victim) {
    abilityitem_t item = S_AbilityItem(FS_SLKKey("Auhf"));
    spellTarget_t const at = { .type = SPELL_TARGET_UNIT, .entity = victim };
    S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &at));
}

TEST(wc3_paused_buffs, unholy_frenzy_is_a_hit_a_second_by_its_caster) {
    static cstring_t const checks[] = { "All", "Kill", "Zeros", "Taken", "Alone" };
    FOR_LOOP(i, sizeof(checks) / sizeof(*checks)) {
        reset_test_state();
        pbf_begin();
        T_ASSERT(run_test_jass(pbf_script));
        edict_t *caster = pbf_jass_unit(11), *other = pbf_jass_unit(12), *victim = pbf_jass_unit(13);
        T_ASSERT(caster && other && victim);
        if (i == 1) victim->health.value = 7.0f;
        pbf_frenzy(caster, victim);
        pbf_run_to(200);
        T_ASSERT(check_jass("First"));
        if (i == 2) G_SetUnitFlag(victim, UNIT_FLAG_INVULNERABLE, true), pbf_run_to(3500);
        if (i == 3) pbf_run_to(2500), pbf_frenzy(other, victim); /* three of the first, then six from 3 s to 8 s */
        if (i == 4) G_FreeEdict(caster);
        if (i != 2) pbf_run_to(11000);
        if (!check_jass(checks[i])) T_STREQ(checks[i], "as 1.29.2");
        pbf_end();
    }
}
#endif
