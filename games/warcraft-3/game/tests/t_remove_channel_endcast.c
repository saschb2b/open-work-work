#ifdef BZ_TESTS
/*
 * t_remove_channel_endcast.c - RemoveUnit on a channelling caster fires its ENDCAST inside the call (#1388).
 *
 * 1.29.2 (tools/parity/probes/remove-channel-endcast.j): a hero removed by RemoveUnit while it channels Blizzard, Life
 * Drain or Tranquility fires SPELL_ENDCAST alone, as a cut channel does, before RemoveUnit returns: the probe's line
 * after the call came after the ENDCAST trigger's. The trigger still read the removed hero as its unit, the channel's
 * order as its current order and the channel's target (Blizzard's point, Life Drain's Footman). No FINISH came. The
 * engine freed the caster with its channel and fired nothing.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

#define RCE_X 512.0f // world x; the caster's place, well inside the test world
#define RCE_Y 512.0f // world y; the caster's row and the channel's point
#define RCE_NEAR 300.0f // world units; caster to the channel's point, inside its 500 range
#define RCE_FRAMES 10 // frames; 1 s, past the 0.4 s cast point and short of the 30 s follow-through

/* Channel as 1.29.2 has it, with a point target (DataB 2) and a follow-through (DataA) the test never runs out. */
static char const rce_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataF1\"\n"
    "C;X1;Y2;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K\"_\"\nC;X4;K0\nC;X5;K500\nC;X6;K30\nC;X7;K2\nC;X8;K\"channel\"\n"
    "E\n";

static UnitAbilities_t const rce_spells = { .abilList = "ANcl" };

/* The ENDCAST and FINISH triggers record what they saw; remove_mine removes player 0's one unit and counts, on the
 * line after RemoveUnit, the ENDCASTs that have run. check_cut asserts one did, as the cut channel's, and no FINISH;
 * check_idle that none did. */
static char const rce_script[] =
    "globals\n"
    "  integer ends = 0\n"
    "  integer fins = 0\n"
    "  integer after = -1\n"
    "  integer order = -1\n"
    "  real tx = 0.0\n"
    "  boolean same = false\n"
    "  unit mine = null\n"
    "endglobals\n"
    "function onEnd takes nothing returns nothing\n"
    "  set ends = ends + 1\n"
    "  set order = GetUnitCurrentOrder(GetTriggerUnit())\n"
    "  set tx = GetSpellTargetX()\n"
    "  set same = GetTriggerUnit() == mine\n"
    "endfunction\n"
    "function onFinish takes nothing returns nothing\n"
    "  set fins = fins + 1\n"
    "endfunction\n"
    "function remove_mine takes nothing returns nothing\n"
    "  local group g = CreateGroup()\n"
    "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
    "  set mine = FirstOfGroup(g)\n"
    "  call RemoveUnit(mine)\n"
    "  set after = ends\n"
    "  call DestroyGroup(g)\n"
    "endfunction\n"
    "function check_cut takes nothing returns nothing\n"
    "  call BJassAssert(after == 1, \"ENDCASTs inside RemoveUnit \" + I2S(after))\n"
    "  call BJassAssert(ends == 1 and fins == 0, \"ENDCASTs \" + I2S(ends) + \", FINISHes \" + I2S(fins))\n"
    "  call BJassAssert(same, \"ENDCAST's unit is the removed caster\")\n"
    "  call BJassAssert(order == OrderId(\"channel\"), \"order at ENDCAST \" + I2S(order))\n"
    "  call BJassAssert(R2I(tx) == 812, \"ENDCAST's point x \" + R2S(tx))\n"
    "endfunction\n"
    "function check_idle takes nothing returns nothing\n"
    "  call BJassAssert(after == 0 and ends == 0, \"ENDCASTs \" + I2S(ends))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  local trigger f = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)\n"
    "  call TriggerAddAction(t, function onEnd)\n"
    "  call TriggerRegisterPlayerUnitEvent(f, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)\n"
    "  call TriggerAddAction(f, function onFinish)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; UnitData_t data; edict_t *caster; } rceWorld_t;

/* Player 0's one unit, a caster with Channel and a 0.4 s cast point, and the script's triggers. */
static void rce_begin(rceWorld_t *w) {
    edict_t *ent;
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    w->rows = parse_slk_string(rce_abilities);
    w->old = G_SetSLKRows("AbilityData", w->rows);
    ent = w->caster = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), RCE_X, RCE_Y);
    ent->spawn_time = G_Time(); ent->s.player = 0; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f; ent->s.angle = 0.0f;
    ent->health.value = ent->health.max_value = 1000.0f;
    w->data = *ent->data.UnitData, w->data.castPoint = 0.4f, w->data.castBackSwing = 0.5f;
    ent->data.UnitData = &w->data, ent->data.UnitAbilities = &rce_spells;
    ent->mana.value = 100.0f; ent->mana.max_value = 1000;
    unit_stand(ent);
    T_ASSERT(run_test_jass_reforged(rce_script));
}

static void rce_end(rceWorld_t *w) {
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
    reset_entities(); setup_test_world();
}

static void rce_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* Runs the script's function `name` and reports a failed assertion of it. */
static bool rce_call(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_remove_channel_endcast: %s\n", jass_rterror_message(level.vm));
    return !jass_rterror_pending(level.vm);
}

/* A caster removed while it channels: its ENDCAST runs inside RemoveUnit, alone, naming the channel's point, the
 * removed caster still its unit with the channel's order; nothing more follows once it is freed. */
TEST(wc3_remove_channel_endcast, removing_a_channeller_fires_endcast_inside_the_call) {
    rceWorld_t w;
    vec2_t const at = { RCE_X + RCE_NEAR, RCE_Y };
    rce_begin(&w);
    T_ASSERT(unit_issueorder(w.caster, "channel", &at));
    rce_run(RCE_FRAMES);
    T_ASSERT(S_SpellIsChanneling(w.caster));
    T_ASSERT(rce_call("remove_mine"));
    T_ASSERT(!S_SpellIsChanneling(w.caster));
    G_RunDeferredFrees();
    T_ASSERT(!w.caster->inuse);
    rce_run(2);
    T_ASSERT(rce_call("check_cut"));
    rce_end(&w);
}

/* A caster removed with no channel running fires no ENDCAST. */
TEST(wc3_remove_channel_endcast, removing_an_idle_caster_fires_nothing) {
    rceWorld_t w;
    rce_begin(&w);
    T_ASSERT(rce_call("remove_mine"));
    G_RunDeferredFrees();
    T_ASSERT(!w.caster->inuse);
    rce_run(2);
    T_ASSERT(rce_call("check_idle"));
    rce_end(&w);
}
#endif
