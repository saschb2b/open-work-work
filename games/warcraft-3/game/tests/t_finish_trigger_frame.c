#ifdef BZ_TESTS
/*
 * t_finish_trigger_frame.c - a cast's FINISH and SUMMON triggers run in the frame 1.29.2 runs them (#1496).
 *
 * 1.29.2: a Mountain King's Storm Bolt (castpt 0.4, castbsw 0.5) fired FINISH and ENDCAST 0.90 s after the order and
 * ran their triggers then, still reading the bolt's order (tools/parity/probes/spell-target-xy.j); Resurrection's
 * SUMMON triggers ran in its EFFECT tick, 0.50 s (summon-events.j). The engine published them on time, inside the
 * frame's entity pass, which comes after the frame's event pass: their triggers ran on the next frame's pass, 0.1 s
 * late. A FINISH trigger that orders or removes the caster owns it from there.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

#define FTF_POINT 0.4f // seconds; the caster's cast point, Storm Bolt's Mountain King's castpt
#define FTF_SWING 0.5f // seconds; the caster's backswing, his castbsw
#define FTF_X 512.0f // world x; the caster's place
#define FTF_Y 512.0f // world y; every unit's row
#define FTF_NEAR 300.0f // world units; caster to enemy, inside the spells' ranges
#define FTF_FRAMES 40 // frames; 4 s, past every cast's end, the 1.5 s channel's too
#define FTF_CORPSES 2 // corpses; Footmen beside the caster for Resurrection to raise

/* Frost Nova as stock; Channel with a point target and a 1.5 s follow-through; Resurrection raising up to 6. */
static char const ftf_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataF1\"\nC;X9;K\"Area1\"\n"
    "C;X1;Y2;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K10\nC;X5;K800\n"
    "C;X1;Y3;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K\"_\"\nC;X4;K0\nC;X5;K500\nC;X6;K1.5\nC;X7;K2\nC;X8;K\"channel\"\n"
    "C;X1;Y4;K\"AHre\"\nC;X2;K\"AHre\"\nC;X3;K\"air,ground,dead,friend\"\nC;X4;K0\nC;X6;K6\nC;X7;K0\nC;X9;K900\n"
    "E\n";

static UnitAbilities_t const ftf_spells = { .abilList = "AUfn,ANcl" };
static UnitData_t const ftf_dead = { .deathType = 3 };

/* The FINISH trigger counts its runs, records the caster's order and, by `mode`, orders the caster on (1) or removes
 * it (2); the SUMMON trigger counts its runs. The check functions assert on what they saw. */
static char const ftf_script[] =
    "globals\n"
    "  integer fins = 0\n"
    "  integer sums = 0\n"
    "  integer order = -1\n"
    "  integer mode = 0\n"
    "endglobals\n"
    "function onFinish takes nothing returns nothing\n"
    "  set fins = fins + 1\n"
    "  set order = GetUnitCurrentOrder(GetTriggerUnit())\n"
    "  if mode == 1 then\n"
    "    call IssuePointOrder(GetTriggerUnit(), \"move\", 512.0, 1500.0)\n"
    "  elseif mode == 2 then\n"
    "    call RemoveUnit(GetTriggerUnit())\n"
    "  endif\n"
    "endfunction\n"
    "function onSummon takes nothing returns nothing\n"
    "  set sums = sums + 1\n"
    "endfunction\n"
    "function set_move takes nothing returns nothing\n"
    "  set mode = 1\n"
    "endfunction\n"
    "function set_remove takes nothing returns nothing\n"
    "  set mode = 2\n"
    "endfunction\n"
    "function check_nova takes nothing returns nothing\n"
    "  call BJassAssert(fins == 1, \"FINISH triggers run \" + I2S(fins))\n"
    "  call BJassAssert(order == OrderId(\"frostnova\"), \"order at FINISH \" + I2S(order))\n"
    "endfunction\n"
    "function check_channel takes nothing returns nothing\n"
    "  call BJassAssert(fins == 1, \"FINISH triggers run \" + I2S(fins))\n"
    "  call BJassAssert(order == OrderId(\"channel\"), \"order at FINISH \" + I2S(order))\n"
    "endfunction\n"
    "function check_summon takes nothing returns nothing\n"
    "  call BJassAssert(sums == 2, \"SUMMON triggers run \" + I2S(sums))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger f = CreateTrigger()\n"
    "  local trigger s = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(f, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)\n"
    "  call TriggerAddAction(f, function onFinish)\n"
    "  call TriggerRegisterPlayerUnitEvent(s, Player(0), EVENT_PLAYER_UNIT_SUMMON, null)\n"
    "  call TriggerAddAction(s, function onSummon)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; UnitData_t data; edict_t *caster, *foe; } ftfWorld_t;

static edict_t *ftf_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, FTF_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 1000.0f;
    unit_stand(ent);
    return ent;
}

/* Player 0's caster with a 0.4 s cast point and a 0.5 s backswing, player 1's Footman FTF_NEAR east, the script. */
static void ftf_begin(ftfWorld_t *w) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w->rows = parse_slk_string(ftf_abilities);
    w->old = G_SetSLKRows("AbilityData", w->rows);
    w->caster = ftf_unit(0, FTF_X), w->foe = ftf_unit(1, FTF_X + FTF_NEAR);
    w->data = *w->caster->data.UnitData, w->data.castPoint = FTF_POINT, w->data.castBackSwing = FTF_SWING;
    w->caster->data.UnitData = &w->data, w->caster->data.UnitAbilities = &ftf_spells;
    w->caster->mana.value = 100.0f; w->caster->mana.max_value = 1000; w->caster->s.angle = 0.0f;
    T_ASSERT(run_test_jass_reforged(ftf_script));
}

static void ftf_end(ftfWorld_t *w) {
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
    reset_entities(); setup_test_world();
}

/* Runs the script's function `name` and reports a failed assertion of it. */
static bool ftf_call(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_finish_trigger_frame: %s\n", jass_rterror_message(level.vm));
    return !jass_rterror_pending(level.vm);
}

static bool ftf_published(edict_t const *caster, uint32_t from, EVENTTYPE type) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == caster && G_QueuedEvent(i)->type == type) return true;
    return false;
}

/* Whole frames until the caster has published `type` since queue index `from`, without the next frame's event pass:
 * what that event's triggers did by then is what they did in its frame. */
static bool ftf_run_until(edict_t const *caster, uint32_t from, EVENTTYPE type) {
    for (uint32_t f = 0; f < FTF_FRAMES && !ftf_published(caster, from, type); f++)
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    return ftf_published(caster, from, type);
}

/* The frame that ends the backswing has run the FINISH triggers by its end, under the cast's order; then the caster
 * stands. */
TEST(wc3_finish_trigger_frame, finish_triggers_run_in_the_backswings_last_frame) {
    ftfWorld_t w;
    uint32_t from;
    ftf_begin(&w);
    from = level.events.write;
    T_ASSERT(unit_issuetargetorder(w.caster, "frostnova", w.foe));
    T_ASSERT(ftf_run_until(w.caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH));
    T_ASSERT(ftf_call("check_nova"));
    T_EQ(G_GetCurrentOrderId(w.caster), 0u);
    ftf_end(&w);
}

/* A FINISH trigger that orders the caster to move: the caster takes the move and does not stand after. */
TEST(wc3_finish_trigger_frame, a_finish_trigger_that_orders_the_caster_keeps_its_order) {
    ftfWorld_t w;
    uint32_t from;
    ftf_begin(&w);
    T_ASSERT(ftf_call("set_move"));
    from = level.events.write;
    T_ASSERT(unit_issuetargetorder(w.caster, "frostnova", w.foe));
    T_ASSERT(ftf_run_until(w.caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH));
    T_ASSERT(ftf_call("check_nova"));
    T_EQ(G_GetCurrentOrderId(w.caster), G_OrderId("move"));
    level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_EQ(G_GetCurrentOrderId(w.caster), G_OrderId("move"));
    ftf_end(&w);
}

/* A FINISH trigger that removes the caster: the backswing's end leaves it alone, and the frames after free it. */
TEST(wc3_finish_trigger_frame, a_finish_trigger_that_removes_the_caster) {
    ftfWorld_t w;
    uint32_t from;
    ftf_begin(&w);
    T_ASSERT(ftf_call("set_remove"));
    from = level.events.write;
    T_ASSERT(unit_issuetargetorder(w.caster, "frostnova", w.foe));
    T_ASSERT(ftf_run_until(w.caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH));
    T_ASSERT(ftf_call("check_nova"));
    T_ASSERT(G_IsDeferredFree(w.caster));
    G_RunDeferredFrees();
    T_ASSERT(!w.caster->inuse);
    level.time += FRAMETIME, level.framenum++, G_RunEntities();
    ftf_end(&w);
}

/* A channel run out: its FINISH triggers run in the frame it ends, under the channel's order. */
TEST(wc3_finish_trigger_frame, a_channels_finish_triggers_run_in_its_last_frame) {
    ftfWorld_t w;
    vec2_t const at = { FTF_X + FTF_NEAR, FTF_Y };
    uint32_t from;
    ftf_begin(&w);
    from = level.events.write;
    T_ASSERT(unit_issueorder(w.caster, "channel", &at));
    T_ASSERT(ftf_run_until(w.caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH));
    T_ASSERT(ftf_call("check_channel"));
    ftf_end(&w);
}

/* Resurrection's SUMMON triggers run in its EFFECT frame, one for each Footman it raises. */
TEST(wc3_finish_trigger_frame, summon_triggers_run_in_the_effects_frame) {
    ftfWorld_t w;
    static UnitAbilities_t const res = { .abilList = "" };
    uint32_t from;
    ftf_begin(&w);
    FOR_LOOP(i, FTF_CORPSES) {
        edict_t *corpse = alloc_test_unit(MAKEFOURCC('h','f','o','o'), FTF_X - 200.0f, FTF_Y - 60.0f + 120.0f * (float)i);
        corpse->s.player = 0, corpse->data.UnitData = &ftf_dead;
        corpse->health.value = 0, corpse->health.max_value = 100;
        corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
        gi.LinkEntity(corpse);
    }
    w.caster->data.UnitAbilities = &res;
    w.caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','r','e'), .level = 1);
    from = level.events.write;
    T_ASSERT(unit_issueimmediateorder(w.caster, "resurrection"));
    T_ASSERT(ftf_run_until(w.caster, from, EVENT_PLAYER_UNIT_SUMMON));
    T_ASSERT(ftf_call("check_summon"));
    ftf_end(&w);
}
#endif
