#ifdef BZ_TESTS
#include "t_utils.h"

static char const rc_spell[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"HeroDur1\"\n"
    "C;X6;K\"DataA1\"\nC;X7;K\"UnitID1\"\nC;X8;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ANcr\"\nC;X2;K\"ANcr\"\nC;X3;K1\nC;X4;K%s\nC;X5;K%s\nC;X6;K\"Nalc\"\n"
    "C;X7;K\"Nalm\"\nC;X8;K\"BNcr\"\nE\n";
static char const rc_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Nalc\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Nalm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const rc_hp[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\n"
    "C;Y2;X1;K\"Nalc\"\nC;Y2;X2;K700\nC;Y3;X1;K\"Nalm\"\nC;Y3;X2;K700\nE\n";

/* #2193. The two shorter HeroDur controls vary only the authored durations. */
static void rc_run(cstring_t dur, uint32_t start, uint32_t end) {
    char spell[sizeof(rc_spell) + 32];
    bool const stock = !strcmp(dur, "0.35");
    uint32_t const expiry = end + (stock ? 15000 : 2250);
    snprintf(spell, sizeof(spell), rc_spell, dur, stock ? "15" : "2.25");
    uint32_t const base = MAKEFOURCC('N','a','l','c'), form = MAKEFOURCC('N','a','l','m');
    uint32_t const code = MAKEFOURCC('A','N','c','r'), buff = MAKEFOURCC('B','N','c','r');
    cstring_t const tables[] = { "AbilityData", "UnitUI", "UnitBalance" };
    cstring_t const data[] = { spell, rc_ui, rc_hp };
    slkTestData_t *rows[3], *old[3];
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 3) {
        rows[i] = parse_slk_string(data[i]);
        old[i] = G_SetSLKRows(tables[i], rows[i]);
    }
    T_ASSERT(G_TestPushAbilityConfig("[ANcr]\nOrder=chemicalrage\n"));
    level.time = start == 1000 ? 900 : 1000;
    edict_t *hero = alloc_test_unit(base, 0, 0);
    hero->svflags |= SVF_MONSTER;
    hero->s.player = 0;
    hero->stand = unit_stand;
    hero->health.value = hero->health.max_value = 700;
    hero->mana.value = hero->mana.max_value = 500;
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    unit_stand(hero);
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  integer seen = -1\n"
        "  integer form = 0\n"
        "  integer order = 0\n"
        "endglobals\n"
        "function ended takes nothing returns nothing\n"
        "  set seen = GetUnitAbilityLevel(GetTriggerUnit(), 'BNcr')\n"
        "  set form = GetUnitTypeId(GetTriggerUnit())\n"
        "  set order = GetUnitCurrentOrder(GetTriggerUnit())\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(form == 'Nalm' and order == OrderId(\"chemicalrage\"), \"form and order at endcast\")\n"
        "  call BJassAssert(seen == 0, \"buff at endcast \" + I2S(seen))\n"
        "endfunction\n"
        "function cast takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
        "  call IssueImmediateOrder(FirstOfGroup(g), \"chemicalrage\")\n"
        "  call DestroyGroup(g)\n"
        "endfunction\n"
        "function shifted takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.03, false, function cast)\n"
        "endfunction\n"
        "function aligned takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.1, false, function cast)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)\n"
        "  call TriggerAddAction(t, function ended)\n"
        "endfunction\n"));
    jass_callbyname(level.vm, start == 1000 ? "aligned" : "shifted", false);
    level.time += FRAMETIME;
    G_RunTimers();
    T_ASSERT(S_SpellIsHeld(hero));
    level.time = end / FRAMETIME * FRAMETIME;
    G_RunTimers();
    T_EQ(hero->class_id, base);
    level.time += FRAMETIME;
    G_RunTimers();
    T_EQ(hero->class_id, form);
    T_ASSERT(S_UnitHasStatus(hero, buff));
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    edict_t *back = NULL;
    FILTER_EDICTS(e, e->inuse && e->think == morph_end && e->owner == hero) back = e;
    T_ASSERT(back && back->spawn_time == expiry);
    level.time = expiry / FRAMETIME * FRAMETIME + FRAMETIME;
    G_RunTimers();
    T_ASSERT(!S_UnitHasStatus(hero, buff));
    T_EQ(hero->class_id, form);
    uint32_t const normal = expiry + end - start;
    T_ASSERT(back && back->freetime == normal);
    level.time = (normal + FRAMETIME - 1) / FRAMETIME * FRAMETIME;
    G_RunTimers();
    if (level.time == normal) G_RunEntities();
    T_EQ(hero->class_id, base);
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 3) {
        G_SetSLKRows(tables[i], old[i]);
        free_slk_rows(rows[i]);
    }
}

TEST(wc3_rage_clock, stock_order_returns_at_the_frame_boundary) {
    rc_run("0.35", 1000, 1350);
}

TEST(wc3_rage_clock, timer_order_keeps_both_holds_and_the_free_return_on_phase) {
    rc_run("0.35", 1030, 1380);
}

TEST(wc3_rage_clock, shorter_hold_ends_before_the_third_frame) {
    rc_run("0.29", 1000, 1290);
}

TEST(wc3_rage_clock, longer_hold_ends_before_the_fourth_frame) {
    rc_run("0.37", 1000, 1370);
}
#endif
