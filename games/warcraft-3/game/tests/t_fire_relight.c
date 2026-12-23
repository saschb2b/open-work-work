#ifdef BZ_TESTS
/*
 * t_fire_relight.c - when the fires of Immolation burn, what puts them out and what lights them again, and which buffs a
 * script's filters count and take, a timed life among them (#3216).
 *
 * 1.29.2: tools/parity/probes/fire-again.j, fire-return.j, fire-filters.j, life-filters.j and life-removal.j.
 */
#include "t_utils.h"
#include "../skills/s_immolation.h"
#include "../units/buff_filter.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define FRL_START 1000u // milliseconds; level.time as a test begins

static char const frl_rows[] =
    "ID;PWXL;N;E\nB;X8;Y4;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AEim\"\nC;X2;K\"AEim\"\nC;X3;K1\nC;X4;K\"ground,enemy,organic\"\nC;X5;K200\nC;X6;K13\nC;X7;K7\nC;X8;K\"BEim\"\n"
    "C;Y3;X1;K\"ANpi\"\nC;X2;K\"ANpi\"\nC;X3;K1\nC;X4;K\"ground,enemy,organic\"\nC;X5;K200\nC;X6;K11\nC;X8;K\"BNpi\"\n"
    "C;Y4;X1;K\"Apig\"\nC;X2;K\"Apig\"\nC;X3;K1\nC;X4;K\"ground,enemy,organic\"\nC;X5;K200\nC;X6;K9\nC;X8;K\"Bpig\"\nE\n";
static slkTestData_t *frl_new, *frl_old;

static void frl_setup(void) {
    reset_entities(); setup_test_world(); level.time = FRL_START, level.fires_out = false;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    frl_new = parse_slk_string(frl_rows), frl_old = G_SetSLKRows("AbilityData", frl_new);
}

static void frl_done(void) {
    reset_entities();
    level.fires_out = false;
    G_SetSLKRows("AbilityData", frl_old); free_slk_rows(frl_new);
}

static edict_t *frl_unit(uint32_t player, float x, cstring_t skills) {
    static UnitBalance_t const still = { .healthRegenType = "none" };
    static UnitAbilities_t lists[2];
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0.0f);
    lists[player].abilList = skills;
    unit->data.UnitAbilities = lists + player, unit->data.UnitBalance = &still;
    unit->s.player = player, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->stand = unit_stand;
    unit->health.value = unit->health.max_value = 1000.0f;
    unit->mana.value = unit->mana.max_value = 500.0f;
    unit->unit_state->armor_value = 0.0f, unit->unit_state->weaps_on = WC3_WEAPS_ON_SET; /* nobody fights */
    unit_stand(unit);
    unit->think = monster_think;
    return unit;
}

static void frl_frames(uint32_t ms) {
    for (uint32_t end = level.time + ms; level.time < end;)
        level.time += FRAMETIME, level.framenum++, G_RunTimers(), G_RunEntities();
}

static void frl_script(cstring_t source, cstring_t entry) {
    T_ASSERT(run_test_jass(source));
    if (entry) jass_callbyname(level.vm, entry, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The first burn came a whole second after the lighting. It falls among the script's timers, before any unit thinks. */
TEST(wc3_fire_relight, the_first_burn_comes_with_the_lighting) {
    static cstring_t const skills[] = { "AEim", "ANpi" };
    static float const damage[] = { 13.0f, 11.0f };
    FOR_LOOP(i, 2) {
        frl_setup();
        edict_t *holder = frl_unit(0, 0.0f, skills[i]), *enemy = frl_unit(1, 100.0f, "");
        T_ASSERT(i ? S_UpdatePermanentImmolation(holder) : S_CastNoTargetSpell(holder, FS_SLKKey("AEim")));
        T_FEQ(enemy->health.value, 1000.0f, 0.01f);
        level.time += FRAMETIME, level.framenum++, G_RunTimers();
        T_FEQ(enemy->health.value, 1000.0f - damage[i], 0.01f);
        G_RunEntities();
        T_FEQ(enemy->health.value, 1000.0f - damage[i], 0.01f);
        frl_frames(900);
        T_FEQ(enemy->health.value, 1000.0f - damage[i], 0.01f);
        frl_frames(FRAMETIME);
        T_FEQ(enemy->health.value, 1000.0f - 2.0f * damage[i], 0.01f);
        frl_done();
    }
}

/* A holder that was hidden for five seconds dealt the five burns it had missed at once. */
TEST(wc3_fire_relight, a_holder_out_of_play_does_not_make_up_for_its_burns) {
    frl_setup();
    edict_t *holder = frl_unit(0, 0.0f, "ANpi"), *enemy = frl_unit(1, 100.0f, "");
    frl_frames(500);
    T_FEQ(enemy->health.value, 989.0f, 0.01f);
    holder->s.renderfx |= RF_HIDDEN;
    frl_frames(5000);
    T_FEQ(enemy->health.value, 989.0f, 0.01f);
    holder->s.renderfx &= ~RF_HIDDEN;
    frl_frames(FRAMETIME);
    T_FEQ(enemy->health.value, 978.0f, 0.01f);
    frl_done();
}

/* A permanent fire came back at its next update, and the lit one could not be put out at all. */
TEST(wc3_fire_relight, a_fire_put_out_stays_out_until_the_player_s_units_change) {
    frl_setup();
    frl_script(
        "globals\n  unit u\nendglobals\n"
        "function lit takes nothing returns boolean\n  return GetUnitAbilityLevel(u, 'BNpi') > 0\nendfunction\n"
        "function out takes string s returns nothing\n"
        "  call BJassAssert(lit(), s + \" lights it\")\n"
        "  call UnitRemoveBuffs(u, true, false)\n"
        "  call BJassAssert(not lit(), s + \", put out\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit v\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
        "  call UnitAddAbility(u, 'ANpi')\n"
        "  call out(\"the ability\")\n"
        "  set v = CreateUnit(Player(1), 'hfoo', 300, 0, 0)\n"
        "  call BJassAssert(not lit(), \"another player's unit\")\n"
        "  set v = CreateUnit(Player(0), 'hfoo', 300, 0, 0)\n"
        "  call out(\"a unit that comes\")\n"
        "  call KillUnit(v)\n"
        "  call out(\"a unit that dies\")\n"
        "  call PauseUnit(u, true)\n"
        "  call BJassAssert(not lit(), \"paused\")\n"
        "  call PauseUnit(u, false)\n"
        "  call out(\"the end of a pause\")\n"
        "  call UnitRemoveAbility(u, 'ANpi')\n"
        "  call UnitAddAbility(u, 'ANpi')\n"
        "  call BJassAssert(lit(), \"the ability again\")\n"
        "  call BJassAssert(UnitRemoveAbility(u, 'BNpi'), \"the buff goes by its code\")\n"
        "  call BJassAssert(not lit(), \"by its code\")\n"
        "endfunction\n", NULL);
    frl_done();
}

/* The lit one goes out for good, and nothing lights it but its button. */
TEST(wc3_fire_relight, a_lit_fire_put_out_needs_its_button) {
    frl_setup();
    edict_t *holder = frl_unit(0, 0.0f, "AEim"), *enemy = frl_unit(1, 100.0f, "");
    T_ASSERT(S_CastNoTargetSpell(holder, FS_SLKKey("AEim")));
    frl_frames(300);
    G_RemoveBuffs(holder, &(buffFilter_t){ .sides = WC3_STATUS_BUFF_POSITIVE });
    T_NULL(S_ImmolationStatus(holder, false));
    S_RelightFires(0), S_RelightFire(holder);
    frl_frames(2000);
    T_NULL(S_ImmolationStatus(holder, false));
    T_FEQ(enemy->health.value, 987.0f, 0.01f);
    T_ASSERT(!level.fires_out);
    frl_done();
}

/* What was put out is no status any more: the unit has to carry it through a save. */
TEST(wc3_fire_relight, a_fire_put_out_stays_out_through_a_save) {
    frl_setup();
    static UnitAbilities_t const skills = { .abilList = "ANpi" };
    edict_t *holder = frl_unit(0, 0.0f, "ANpi");
    T_ASSERT(S_UpdatePermanentImmolation(holder));
    T_ASSERT(G_RemoveUnitBuff(holder, FS_SLKKey("BNpi")));
    T_ASSERT(level.fires_out);
    cstring_t const file = Test_TempPath("fire-relight.bin");
    T_ASSERT(WriteGame(file));
    level.fires_out = false, G_SetUnitFlag(holder, UNIT_FLAG_FIRE_OUT, false);
    T_ASSERT(ReadGame(file));
    remove(file);
    holder->data.UnitAbilities = &skills;
    T_ASSERT(level.fires_out);
    T_ASSERT(!S_UpdatePermanentImmolation(holder));
    T_NULL(S_ImmolationStatus(holder, true));
    S_RelightFires(1);
    T_NULL(S_ImmolationStatus(holder, true));
    S_RelightFires(0);
    T_NOT_NULL(S_ImmolationStatus(holder, true));
    T_ASSERT(!level.fires_out);
    frl_done();
}

/* pos, neg, magic, physical, timed life, aura, auto dispel. A timed life counted alone or not at all, a filter without a
 * side found nothing, and one without a kind took nothing away. */
TEST(wc3_fire_relight, a_filter_takes_what_answers_to_every_question) {
    frl_setup();
    frl_script(
        "globals\n  unit u\nendglobals\n"
        "function n takes boolean p, boolean g, boolean m, boolean h, boolean t, boolean a, boolean d returns integer\n"
        "  return UnitCountBuffsEx(u, p, g, m, h, t, a, d)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
        "  call UnitAddAbility(u, 'ANpi')\n"
        "  call UnitApplyTimedLife(u, 'BTLF', 60)\n"
        "  call BJassAssert(n(true, false, false, false, false, false, false) == 1, \"the fire\")\n"
        "  call BJassAssert(n(false, false, false, false, false, false, false) == 1, \"no side is every side\")\n"
        "  call BJassAssert(n(false, true, false, false, true, true, false) == 0, \"neither is negative\")\n"
        "  call BJassAssert(n(true, false, false, false, true, false, false) == 2, \"with the timed life\")\n"
        "  call BJassAssert(n(true, false, true, false, true, false, false) == 0, \"neither is magic\")\n"
        "  call BJassAssert(n(true, false, false, true, true, false, false) == 0, \"nor physical\")\n"
        "  call BJassAssert(n(true, false, false, false, true, false, true) == 0, \"nor dispelled by itself\")\n"
        "  call UnitRemoveBuffsEx(u, false, false, false, false, true, true, false)\n"
        "  call BJassAssert(n(true, false, false, false, true, false, false) == 2, \"a removal needs a side\")\n"
        "  call UnitRemoveBuffsEx(u, true, true, false, false, false, true, false)\n"
        "  call BJassAssert(n(true, false, false, false, true, false, false) == 1, \"the timed life stays\")\n"
        "  call BJassAssert(GetUnitState(u, UNIT_STATE_LIFE) > 0, \"and so does the unit\")\n"
        "endfunction\n", NULL);
    frl_done();
}

/* UnitRemoveBuffs passed a timed life by, and UnitRemoveAbility(u, 'BTLF') made a summoned unit stay for good. */
TEST(wc3_fire_relight, a_unit_dies_as_its_timed_life_is_taken) {
    static cstring_t const ways[] = {
        "call UnitRemoveBuffs(u, true, false)", "call UnitRemoveAbility(u, 'BTLF')",
        "call UnitRemoveBuffsEx(u, true, false, false, false, true, false, false)",
    };
    FOR_LOOP(i, sizeof(ways) / sizeof(*ways)) {
        char script[1024];
        frl_setup();
        snprintf(script, sizeof(script),
            "globals\n  integer deaths = 0\nendglobals\n"
            "function died takes nothing returns nothing\n  set deaths = deaths + 1\nendfunction\n"
            "function main takes nothing returns nothing\n"
            "  local unit u = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
            "  local trigger t = CreateTrigger()\n"
            "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"
            "  call TriggerAddAction(t, function died)\n"
            "  call UnitApplyTimedLife(u, 'BTLF', 60)\n"
            "  %s\n"
            "  call BJassAssert(GetUnitState(u, UNIT_STATE_LIFE) <= 0, \"dead inside the call\")\n"
            "  call BJassAssert(deaths == 1, \"and its death heard there\")\n"
            "endfunction\n", ways[i]);
        frl_script(script, NULL);
        frl_done();
    }
}
#endif
