#ifdef BZ_TESTS
#include "t_utils.h"
#include "script/effect_handle.h"

static void erb_call(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", name, jass_rterror_message(level.vm));
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

TEST(wc3_effect_readback, axes_use_creation_even_after_height_and_load) {
    cstring_t file = Test_TempPath("effect-axis.bin");
    reset_entities();
    setup_test_world();
    static char const script[] =
        "globals\n"
        "  effect e\n"
        "  real z\n"
        "endglobals\n"
        "function CheckAxis takes nothing returns nothing\n"
        "  call BlzSetSpecialEffectX(e, 310.)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectY(e) == 200., \"creation Y\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == z, \"creation Z\")\n"
        "  call BlzSetSpecialEffectHeight(e, 90.)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(e) == 310., \"current X\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == 90., \"absolute height\")\n"
        "  call BlzSetSpecialEffectY(e, -400.)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(e) == 100., \"creation X\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == z, \"height reset\")\n"
        "  call BlzSetSpecialEffectZ(e, 50.)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectY(e) == 200., \"Y reset\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == 50., \"new Z\")\n"
        "endfunction\n"
        "function CreateArt takes nothing returns nothing\n"
        "  set e = AddSpecialEffect(\"\", 100., 200.)\n"
        "  set z = BlzGetLocalSpecialEffectZ(e)\n"
        "  call BlzSetSpecialEffectPosition(e, 10., 20., 30.)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n";
    T_ASSERT(run_test_jass_reforged(script));
    erb_call("CreateArt");
    T_ASSERT(WriteGame(file));
    G_ClearSaveRegistries();
    reset_test_state();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(script));
    T_EQ(level.num_effects, 0u);
    T_ASSERT(ReadGame(file));
    remove(file);
    erb_call("CheckAxis");
}

TEST(wc3_effect_readback, rejects_out_of_range_art) {
    cstring_t file = Test_TempPath("effect-invalid.bin");
    reset_entities();
    setup_test_world();
    vec2_t point = { 11, 22 };
    scriptEffect_t *held = G_NewEffectHandle(G_SpawnModelEffect("", &point, NULL, NULL, false));
    held->entity = globals.num_edicts;
    T_ASSERT(WriteGame(file));
    T_ASSERT(!ReadGame(file));
    remove(file);
}

TEST(wc3_effect_readback, retired_alias_survives_reuse_and_reload_then_expires) {
    cstring_t file = Test_TempPath("effect-retired.bin");
    reset_entities();
    setup_test_world();
    level.time = 3000;
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  effect e\n"
        "  hashtable ht\n"
        "  integer id\n"
        "endglobals\n"
        "function Retained takes nothing returns nothing\n"
        "  local effect other = LoadEffectHandle(ht, 1, 2)\n"
        "  call BJassAssert(GetHandleId(e) == id and e == other, \"retired identity\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(e) == 41., \"retired X\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectY(other) == 52., \"saved Y\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == 63., \"retired Z\")\n"
        "  call DestroyEffect(other)\n"
        "endfunction\n"
        "function Expired takes nothing returns nothing\n"
        "  local effect fresh = AddSpecialEffect(\"\", 901., 902.)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(e) == 0., \"expired X\")\n"
        "  call DestroyEffect(e)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(fresh) == 901., \"fresh X\")\n"
        "  call DestroyEffect(fresh)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  set e = AddSpecialEffect(\"\", 100., 200.)\n"
        "  set id = GetHandleId(e)\n"
        "  call SaveEffectHandle(ht, 1, 2, e)\n"
        "  call BlzSetSpecialEffectPosition(e, 41., 52., 63.)\n"
        "  call DestroyEffect(e)\n"
        "endfunction\n"));
    uint32_t const slot = globals.num_edicts - 1;
    T_ASSERT(!g_edicts[slot].inuse);
    level.time += 1200;
    edict_t *other = G_Spawn();
    T_EQ(other, &g_edicts[slot]);
    other->s.origin.x = 888;
    erb_call("Retained");
    T_ASSERT(other->inuse);
    T_ASSERT(WriteGame(file));
    level.time += 6000;
    erb_call("Expired");
    T_ASSERT(ReadGame(file));
    remove(file);
    level.time += 3800;
    erb_call("Retained");
    level.time += 250;
    erb_call("Expired");
}

TEST(wc3_effect_readback, frozen_at_destruction_cannot_pin_the_art_forever) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local effect e = AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 101., 202.)\n"
        "  call BlzSetSpecialEffectTimeScale(e, 0.)\n"
        "  call DestroyEffect(e)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(e) == 101., \"retired X\")\n"
        "endfunction\n"));
    edict_t const *art = &g_edicts[globals.num_edicts - 1];
    T_ASSERT(art->inuse);
    FOR_LOOP(i, 60) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(!art->inuse);
}

TEST(wc3_effect_readback, slow_art_outlasts_readback_and_releases_its_handle_slot) {
    reset_entities();
    setup_test_world();
    level.time = 20000;
    vec2_t point = { 101, 202 };
    cstring_t model = "TestUI\\Models\\anim_pulse.mdx";
    edict_t *art = G_SpawnModelEffect(model, &point, NULL, NULL, false);
    T_ASSERT(art);
    if (!art) return;
    scriptEffect_t *held = G_NewEffectHandle(art);
    art->animation_speed = 0.1f;
    G_DestroyScriptEffect(held);
    FOR_LOOP(i, 50) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(art->inuse);
    T_EQ(G_EffectPosition(held).x, 101);
    level.time += FRAMETIME;
    level.timer_at = level.time - 69;
    T_EQ(G_EffectPosition(held).x, 0);
    level.timer_at = 0;
    T_ASSERT(art->inuse);
    edict_t *next = G_SpawnModelEffect("", &point, NULL, NULL, false);
    T_EQ(G_NewEffectHandle(next), held);
    T_EQ(G_EffectArt(held), next);
    G_FreeEdict(next);
    G_FreeEdict(art);
}
TEST(wc3_effect_readback, expiry_breaks_ties_in_timer_start_order) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  effect e\n"
        "  real early = -1.\n"
        "  real late = -1.\n"
        "endglobals\n"
        "function Earlier takes nothing returns nothing\n"
        "  set early = BlzGetLocalSpecialEffectX(e)\n"
        "endfunction\n"
        "function Later takes nothing returns nothing\n"
        "  set late = BlzGetLocalSpecialEffectX(e)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(early == 101., \"timer started before destruction\")\n"
        "  call BJassAssert(late == 0., \"timer started after destruction\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set e = AddSpecialEffect(\"\", 101., 202.)\n"
        "  call TimerStart(CreateTimer(), 5., false, function Earlier)\n"
        "  call DestroyEffect(e)\n"
        "  call TimerStart(CreateTimer(), 5., false, function Later)\n"
        "endfunction\n"));
    FOR_LOOP(i, 50) {
        level.time += FRAMETIME;
        G_RunTimers();
    }
    erb_call("Verify");
}
#endif
