#ifdef BZ_TESTS
/*
 * t_finish_trigger_frame.c - a cast's FINISH triggers run in the frame its backswing ends (#1496).
 *
 * 1.29.2 (tools/parity/probes/spell-target-xy.j): a Mountain King's Storm Bolt (castpt 0.4, castbsw 0.5) fired FINISH
 * and ENDCAST 0.90 s after the order, and its triggers ran then, still reading the bolt's order. The engine published
 * them at 0.9 s, inside the frame's entity pass, which comes after the frame's event pass: the triggers ran on the
 * next frame's pass, at 1.0 s.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

#define FTF_POINT 0.4f // seconds; the caster's cast point, Storm Bolt's Mountain King's castpt
#define FTF_SWING 0.5f // seconds; the caster's backswing, his castbsw
#define FTF_NEAR 300.0f // world units; caster to enemy, inside the spell's range

static char const ftf_abilities[] =
    "ID;PWXL;N;E\nB;X5;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\n"
    "C;X1;Y2;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K10\nC;X5;K800\n"
    "E\n";

static UnitAbilities_t const ftf_spells = { .abilList = "AUfn" };

/* The FINISH trigger counts its runs and records the caster's order; check_ran asserts one run under the cast's. */
static char const ftf_script[] =
    "globals\n"
    "  integer fins = 0\n"
    "  integer order = -1\n"
    "endglobals\n"
    "function onFinish takes nothing returns nothing\n"
    "  set fins = fins + 1\n"
    "  set order = GetUnitCurrentOrder(GetTriggerUnit())\n"
    "endfunction\n"
    "function check_ran takes nothing returns nothing\n"
    "  call BJassAssert(fins == 1, \"FINISH triggers run \" + I2S(fins))\n"
    "  call BJassAssert(order == OrderId(\"frostnova\"), \"order at FINISH \" + I2S(order))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)\n"
    "  call TriggerAddAction(t, function onFinish)\n"
    "endfunction\n";

static edict_t *ftf_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 512.0f);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 1000.0f;
    unit_stand(ent);
    return ent;
}

static bool ftf_finished(edict_t const *caster, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == caster && G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_SPELL_FINISH) return true;
    return false;
}

/* The frame that publishes FINISH has run its triggers by its end, with the cast's order still current. */
TEST(wc3_finish_trigger_frame, finish_triggers_run_in_the_backswings_last_frame) {
    slkTestData_t *rows = parse_slk_string(ftf_abilities), *old;
    edict_t *caster, *foe;
    UnitData_t data;
    uint32_t from, frames = 0;

    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    caster = ftf_unit(0, 512.0f), foe = ftf_unit(1, 512.0f + FTF_NEAR);
    data = *caster->data.UnitData, data.castPoint = FTF_POINT, data.castBackSwing = FTF_SWING;
    caster->data.UnitData = &data, caster->data.UnitAbilities = &ftf_spells;
    caster->mana.value = 100.0f; caster->mana.max_value = 1000; caster->s.angle = 0.0f;
    T_ASSERT(run_test_jass_reforged(ftf_script));
    from = level.events.write;
    T_ASSERT(unit_issuetargetorder(caster, "frostnova", foe));
    while (!ftf_finished(caster, from) && frames++ < 20) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_ASSERT(ftf_finished(caster, from));
    jass_callbyname(level.vm, "check_ran", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_finish_trigger_frame: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}
#endif
