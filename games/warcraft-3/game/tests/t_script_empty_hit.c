#ifdef BZ_TESTS
/*
 * t_script_empty_hit.c — a script's hit of 0 or less, and a hit on an invulnerable unit (#2953).
 *
 * Every expectation is 1.29.2's (tools/parity/probes/zero-damage.j): UnitDamageTarget answers true for all of them, the
 * unit's damage event runs with 0 and the unit hit and its friends answer the source as they do a real hit.
 * ATTACK_TYPE_NORMAL with a negative amount heals. A magical hit on a spell-immune unit and a hit on a dead one do
 * nothing at all, and a script cannot turn the 0 of the event into damage.
 */
#include "test.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
extern player_t *currentplayer;

#define SEH_LIFE 300.0f // hit points; the victim's before each hit, below its full 420 so that a heal shows
#define SEH_FOE_X 1100.0f // world x; the source, beyond the 500 everyone acquires at

/* Each call is one hit of `amount` by player 0's unit on a wounded unit of player 1. `n` counts its damage events. */
#define SEH_JASS(before, checks) \
    "globals\n  unit s = null\n  unit t = null\n  integer n = 0\n  real got = 99.0\n  real write = 0.0\n" \
    "  boolean ok = false\nendglobals\n" \
    "function seen takes nothing returns nothing\n" \
    "  set n = n + 1\n  set got = GetEventDamage()\n" \
    "  if write > 0.0 then\n    call BlzSetEventDamage(write)\n  endif\n" \
    "endfunction\n" \
    "function hit takes real amount, integer at, integer dt returns nothing\n" \
    "  set n = 0\n  set got = 99.0\n" \
    "  set ok = UnitDamageTarget(s, t, amount, true, false, ConvertAttackType(at), ConvertDamageType(dt), null)\n" \
    "endfunction\n" \
    "function main takes nothing returns nothing\n" \
    "  local trigger trig = CreateTrigger()\n" \
    "  set s = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n" \
    "  set t = CreateUnit(Player(1), 'hfoo', 900.0, 0.0, 0.0)\n" \
    "  call SetUnitState(t, UNIT_STATE_MAX_LIFE, 420.0)\n" \
    "  call SetWidgetLife(t, 300.0)\n" \
    "  call TriggerRegisterUnitEvent(trig, t, EVENT_UNIT_DAMAGED)\n" \
    "  call TriggerAddAction(trig, function seen)\n" \
    before checks "endfunction\n"
#define SEH_POINT(amount, at) "  set n = 0\n  call UnitDamagePoint(s, 0.0, 50.0, 900.0, 0.0, " amount ", true, false, " \
    "ConvertAttackType(" at "), ConvertDamageType(4), null)\n"
#define SEH_CHECK(test, text) "  call BJassAssert(" test ", \"" text "\")\n"

static void seh_script(cstring_t src) {
    reset_entities(); setup_test_world();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(src));
}

TEST(wc3_script_empty_hit, a_hit_for_nothing_answers_true_and_raises_its_event) {
    seh_script(SEH_JASS("",
        "  call hit(0.0, 1, 4)\n"
        SEH_CHECK("ok and n == 1 and got == 0.0", "0 damage")
        "  call hit(0.0, 4, 14)\n"
        SEH_CHECK("ok and n == 1 and got == 0.0", "0 magic damage")
        "  call hit(-5.0, 1, 4)\n"
        SEH_CHECK("ok and n == 1 and got == 0.0 and GetWidgetLife(t) == 300.0", "negative melee damage is 0")
        "  set write = 50.0\n"
        "  call hit(0.0, 1, 4)\n"
        SEH_CHECK("n == 1 and GetWidgetLife(t) == 300.0", "the event cannot make damage of a 0")));
}

TEST(wc3_script_empty_hit, an_invulnerable_unit_raises_the_event_with_0) {
    seh_script(SEH_JASS("  call SetUnitInvulnerable(t, true)\n",
        "  call hit(40.0, 1, 4)\n"
        SEH_CHECK("ok and n == 1 and got == 0.0 and GetWidgetLife(t) == 300.0", "40 at the invulnerable")
        "  call hit(0.0, 1, 4)\n"
        SEH_CHECK("ok and n == 1 and got == 0.0", "0 at the invulnerable")
        "  call hit(-40.0, 0, 4)\n"
        SEH_CHECK("ok and n == 1 and got == 0.0 and GetWidgetLife(t) == 300.0", "no heal either")));
}

/* The stock rows: Spells against Large is 1, armor 2 takes 10.7 percent of a DAMAGE_TYPE_NORMAL hit. */
TEST(wc3_script_empty_hit, a_negative_spells_hit_heals) {
    seh_script(SEH_JASS("",
        "  call hit(-5.0, 0, 26)\n"
        SEH_CHECK("ok and n == 1 and got < 0.0", "the event reads the negative amount")
        SEH_CHECK("RAbsBJ(GetWidgetLife(t) - (300.0 - got)) < 0.01", "and the unit gains it")));
}

TEST(wc3_script_empty_hit, the_dead_raise_nothing_and_no_source_is_refused) {
    seh_script(SEH_JASS("",
        "  call KillUnit(t)\n"
        "  call hit(0.0, 1, 4)\n"
        SEH_CHECK("ok and n == 0", "0 at the dead")
        "  call hit(40.0, 1, 4)\n"
        SEH_CHECK("ok and n == 0", "40 at the dead")
        "  set s = null\n"
        "  call hit(40.0, 1, 4)\n"
        SEH_CHECK("not ok", "no source")));
}

/* An idle unit of `owner` at x with a ground weapon, under the scheduler. */
static edict_t *seh_unit(float x, uint32_t owner) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand, ent->die = unit_die, ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 300;
    ent->health.value = SEH_LIFE, ent->health.max_value = 420.0f;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .range = 90, .cooldown = 1, .damageBase = 10,
                                    .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = 500.0f;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

typedef struct { edict_t *victim, *mate, *foe; } sehFix_t;

static void seh_begin(sehFix_t *fix, uint32_t source) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    fix->victim = seh_unit(100, 0), fix->mate = seh_unit(350, 0), fix->foe = seh_unit(SEH_FOE_X, source);
}

static void seh_end(void) { reset_entities(); setup_test_world(); }
static bool seh_fights(edict_t const *unit, edict_t const *foe) {
    return unit->goalentity == foe && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}
static void seh_hit(sehFix_t const *fix, float amount, uint32_t atk) {
    S_ScriptDamageTarget(fix->victim, &MAKE(scriptDamage_t, .source = fix->foe, .amount = amount, .atk = atk,
                                            .dtype = 4 /* DAMAGE_TYPE_NORMAL */, .attack = true), 0);
}

TEST(wc3_script_empty_hit, the_unit_and_its_friend_answer_a_hit_for_nothing) {
    static struct { float amount; uint32_t atk; bool closed; } const hits[] = {
        { 0.0f, 1, false }, { -5.0f, 1, false }, { -5.0f, 0, false }, { 0.0f, 1, true }, { 40.0f, 1, true },
    };
    FOR_LOOP(i, sizeof(hits) / sizeof(*hits)) {
        sehFix_t fix;
        seh_begin(&fix, 1);
        if (hits[i].closed) G_SetUnitFlag(fix.victim, UNIT_FLAG_INVULNERABLE, true);
        seh_hit(&fix, hits[i].amount, hits[i].atk);
        T_ASSERT(seh_fights(fix.victim, fix.foe));
        T_ASSERT(seh_fights(fix.mate, fix.foe));
        if (!hits[i].atk) T_ASSERT(fix.victim->health.value > SEH_LIFE); /* the heal */
        else T_FEQ(fix.victim->health.value, SEH_LIFE, 0.001f);
        seh_end();
    }
}

/* UnitDamagePoint's 0 does nothing; its -5 gives 5 past armor and raises no event, and is answered all the same. */
TEST(wc3_script_empty_hit, a_negative_damage_point_heals_and_is_answered) {
    static float const amounts[] = { 0.0f, -5.0f };
    FOR_LOOP(i, 2) {
        sehFix_t fix;
        seh_begin(&fix, 1);
        G_ScriptDamagePoint(&MAKE(scriptDamagePoint_t, .at = fix.victim->s.origin2, .radius = 50,
            .dmg = { .source = fix.foe, .amount = amounts[i], .atk = 1, .dtype = 4 }));
        T_FEQ(fix.victim->health.value, SEH_LIFE - amounts[i], 0.001f);
        T_EQ(seh_fights(fix.victim, fix.foe), i == 1);
        T_EQ(seh_fights(fix.mate, fix.foe), i == 1);
        seh_end();
    }
    seh_script(SEH_JASS("", "") "function point takes nothing returns nothing\n"
        SEH_POINT("-5.0", "0")
        SEH_CHECK("n == 0 and GetWidgetLife(t) == 305.0", "5 more life and no event")
        SEH_POINT("0.0", "0")
        SEH_CHECK("n == 0", "no event for 0")
        SEH_POINT("5.0", "1")
        SEH_CHECK("n == 1 and got > 0.0", "a real hit raises one")
        "endfunction\n");
    FILTER_EDICTS(e, e->inuse && e->unit_state) e->targtype = TARG_GROUND; /* the fixture's rows name none */
    jass_callbyname(level.vm, "point", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Nor do units answer magic at a spell-immune unit, which passes it by. */
TEST(wc3_script_empty_hit, nobody_answers_its_own_player_or_magic_at_the_immune) {
    FOR_LOOP(immune, 2) {
        sehFix_t fix;
        seh_begin(&fix, immune);
        if (immune) T_ASSERT(unit_addtimedstatus(fix.victim, "Bams", 1, 60.0f) && S_UnitSpellImmune(fix.victim));
        seh_hit(&fix, 0.0f, immune ? 4 /* ATTACK_TYPE_MAGIC */ : 1);
        T_ASSERT(!seh_fights(fix.victim, fix.foe) && !seh_fights(fix.mate, fix.foe));
        seh_end();
    }
}
#endif
