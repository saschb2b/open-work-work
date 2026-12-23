#ifdef BZ_TESTS
/* #3077: a Phoenix does not die in 1.29.2 (tools/parity/probes/phoenix-egg-times.j and phoenix-egg-data.j). What takes its
 * last life turns the unit itself into the egg, which hatches into it again. Ours killed it, with its death events, and
 * made a second unit the egg. Each event of a turn appends its letter (O the order phoenixmorph, then C SPELL_CHANNEL,
 * S SPELL_CAST, E SPELL_EFFECT, F SPELL_FINISH, X SPELL_ENDCAST, D the death), the unit's type (P Phoenix, E egg, W a
 * walking type with the ability), "m" while its order is phoenixmorph, "x" when it reads dead, and its life. */
#include "t_utils.h"
#include "../skills/s_phoenix_egg.h"

#define PEG_BIRD MAKEFOURCC('h','p','h','x')
#define PEG_EGG MAKEFOURCC('h','p','x','e')
#define PEG_WALKER MAKEFOURCC('h','0','0','3')
#define PEG_MORPH 852482u // the order phoenixmorph
#define PEG_START 1000u // milliseconds; level.time when every test begins
#define PEG_FALL 10u // frames; Altitude Adjustment Duration (0.5 s) and Dur (0.5 s), from a flyer's last life to the egg
#define PEG_DUR 5u // frames; Dur alone, which is all a walking type takes
#define PEG_LIE 20u // frames; HeroDur here, 2 s, 10 s in the game
#define PEG_HEIGHT 240.0f // world units; the Phoenix's moveHeight
#define PEG_TABLES 5 // the SLK tables the turn reads, each with its fixture text
#define PEG_BEGINS(who) "O" who " C" who " S" who " E" who " " // a cast's order, CHANNEL, CAST and EFFECT, in one call
#define PEG_ENDS(who) "F" who " X" who " " // its FINISH and ENDCAST

/* Phoenix Morphing's row in 1.29.2, but for HeroDur. */
static char const peg_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X7;K\"UnitID1\"\nC;X8;K\"Cast1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\n"
    "C;X1;Y2;K\"Aphx\"\nC;X2;K\"Aphx\"\nC;X3;K1\nC;X4;K\"hphx\"\nC;X5;K0.5\nC;X6;K0.5\nC;X7;K\"hpxe\"\nC;X8;K0.7\n"
    "C;X9;K0.5\nC;X10;K2\nE\n";
/* One model for all, as the Phoenix and its egg have. This one's Morph and Morph Alternate last 1 s each. */
static char const peg_unit_ui[] =
    "ID;PWXL;N;EBB;Y4;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"hphx\"\nC;Y2;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\n"
    "C;Y3;X1;K\"hpxe\"\nC;Y3;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\n"
    "C;Y4;X1;K\"h003\"\nC;Y4;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nE\n";
static char const peg_unit_data[] =
    "ID;PWXL;N;EBB;Y4;X4\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"moveHeight\"\n"
    "C;Y2;X1;K\"hphx\"\nC;Y2;X2;K\"air\"\nC;Y2;X3;K\"fly\"\nC;Y2;X4;K240\n"
    "C;Y3;X1;K\"hpxe\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nC;Y3;X4;K0\n"
    "C;Y4;X1;K\"h003\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\nC;Y4;X4;K0\nE\n";
static char const peg_unit_balance[] =
    "ID;PWXL;N;EBB;Y4;X5\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"spd\"\nC;Y1;X4;K\"fused\"\n"
    "C;Y1;X5;K\"collision\"\n"
    "C;Y2;X1;K\"hphx\"\nC;Y2;X2;K1250\nC;Y2;X3;K320\nC;Y2;X4;K2\nC;Y2;X5;K8\n"
    "C;Y3;X1;K\"hpxe\"\nC;Y3;X2;K200\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K32\n"
    "C;Y4;X1;K\"h003\"\nC;Y4;X2;K420\nC;Y4;X3;K270\nC;Y4;X4;K2\nC;Y4;X5;K31\nE\n";
static char const peg_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y4;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X1;Y2;K\"hphx\"\nC;X2;K\"Aphx\"\n"
    "C;X1;Y3;K\"hpxe\"\nC;X2;K\"Aphx\"\nC;X1;Y4;K\"h003\"\nC;X2;K\"Aphx\"\nE\n";
static char const *const peg_tables[PEG_TABLES] = { "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities" };

static cstring_t const peg_script =
    "globals\n"
    "  unit u = null\n"
    "  string seen = \"\"\n"
    "endglobals\n"
    "function peg_reads takes unit w returns string\n"
    "  local integer id = GetUnitTypeId(w)\n"
    "  local string s = \"?\"\n"
    "  if id == 'hphx' then\n"
    "    set s = \"P\"\n"
    "  elseif id == 'hpxe' then\n"
    "    set s = \"E\"\n"
    "  elseif id == 'h003' then\n"
    "    set s = \"W\"\n"
    "  endif\n"
    "  if GetUnitCurrentOrder(w) == 852482 then\n"
    "    set s = s + \"m\"\n"
    "  endif\n"
    "  if IsUnitType(w, UNIT_TYPE_DEAD) then\n"
    "    set s = s + \"x\"\n"
    "  endif\n"
    "  return s + I2S(R2I(GetWidgetLife(w)))\n"
    "endfunction\n"
    "function peg_note takes string what returns nothing\n"
    "  set seen = seen + what + peg_reads(GetTriggerUnit()) + \" \"\n"
    "endfunction\n"
    "function peg_order takes nothing returns nothing\n"
    "  if GetIssuedOrderId() == 852482 then\n"
    "    call peg_note(\"O\")\n"
    "  else\n"
    "    call peg_note(I2S(GetIssuedOrderId()))\n"
    "  endif\n"
    "endfunction\n"
    "function peg_spell takes string what returns nothing\n"
    "  if GetSpellAbilityId() == 'Aphx' then\n"
    "    call peg_note(what)\n"
    "  endif\n"
    "endfunction\n"
    "function peg_channel takes nothing returns nothing\n"
    "  call peg_spell(\"C\")\n"
    "endfunction\n"
    "function peg_cast takes nothing returns nothing\n"
    "  call peg_spell(\"S\")\n"
    "endfunction\n"
    "function peg_effect takes nothing returns nothing\n"
    "  call peg_spell(\"E\")\n"
    "endfunction\n"
    "function peg_finish takes nothing returns nothing\n"
    "  call peg_spell(\"F\")\n"
    "endfunction\n"
    "function peg_endcast takes nothing returns nothing\n"
    "  call peg_spell(\"X\")\n"
    "endfunction\n"
    "function peg_death takes nothing returns nothing\n"
    "  call peg_note(\"D\")\n"
    "endfunction\n"
    "function peg_hear takes playerunitevent e, code c returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n"
    "  call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call peg_hear(EVENT_PLAYER_UNIT_ISSUED_ORDER, function peg_order)\n"
    "  call peg_hear(ConvertPlayerUnitEvent(275), function peg_channel)\n"
    "  call peg_hear(ConvertPlayerUnitEvent(276), function peg_cast)\n"
    "  call peg_hear(ConvertPlayerUnitEvent(277), function peg_effect)\n"
    "  call peg_hear(ConvertPlayerUnitEvent(278), function peg_finish)\n"
    "  call peg_hear(ConvertPlayerUnitEvent(279), function peg_endcast)\n"
    "  call peg_hear(EVENT_PLAYER_UNIT_DEATH, function peg_death)\n"
    "endfunction\n"
    "function peg_take takes unit w returns nothing\n"
    "  set u = w\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function peg_check takes string expected returns nothing\n"
    "  call BJassAssert(seen == expected, \"seen \" + seen)\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function peg_kill takes nothing returns nothing\n"
    "  call KillUnit(u)\n"
    "endfunction\n"
    "function peg_life takes nothing returns nothing\n"
    "  call SetWidgetLife(u, 0.0)\n"
    "endfunction\n"
    "function peg_early takes nothing returns nothing\n"
    "  set seen = seen + \"early \" + peg_reads(u) + \" \"\n"
    "endfunction\n"
    "function peg_late takes nothing returns nothing\n"
    "  set seen = seen + \"late \" + peg_reads(u) + \" \"\n"
    "endfunction\n"
    "function peg_timed takes nothing returns nothing\n"
    "  call TimerStart(CreateTimer(), 0.25, false, function peg_kill)\n"
    "  call TimerStart(CreateTimer(), 1.24, false, function peg_early)\n"
    "  call TimerStart(CreateTimer(), 1.26, false, function peg_late)\n"
    "endfunction\n";

/* The rows in place of the shared fixture's, and the unit under test. */
typedef struct {
    slkTestData_t *rows[PEG_TABLES], *old[PEG_TABLES];
    edict_t *unit;
} pegFix_t;

static void peg_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static void peg_ran(void) { T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", ""); }

static void peg_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    peg_ran();
}

/* The events since the last look. */
static void peg_seen(cstring_t expected) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "peg_check"));
    jass_pushstring(level.vm, expected);
    jass_call(level.vm, 1);
    peg_ran();
}

/* A unit of `type` as a script creates it, which the script's functions act on. */
static edict_t *peg_begin(pegFix_t *fix, uint32_t type) {
    char const *const texts[PEG_TABLES] = { peg_abilities, peg_unit_ui, peg_unit_data, peg_unit_balance, peg_unit_abilities };

    reset_entities(); setup_test_world(); level.time = PEG_START;
    FOR_LOOP(i, 2) {
        g_edicts[i].client = &game.clients[i];
        game.clients[i].ps.number = (uint32_t)i;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    }
    currentplayer = NULL;
    FOR_LOOP(i, PEG_TABLES)
        fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(peg_tables[i], fix->rows[i]);
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(peg_script));
    fix->unit = unit_place(0, type, &MAKE(vec2_t, 0, 0), 0);
    G_ActivateUnitFood(fix->unit);
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "peg_take"));
    jass_pushlighthandle(level.vm, fix->unit, "unit");
    jass_call(level.vm, 1);
    peg_ran();
    return fix->unit;
}

static void peg_end(pegFix_t *fix) {
    reset_entities();
    FOR_LOOP(i, PEG_TABLES) G_SetSLKRows(peg_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* What a script and a player read of the unit. */
static void peg_is(edict_t const *unit, uint32_t type, float life, uint32_t order) {
    T_ASSERT(unit->inuse && !G_UnitDied(unit));
    T_EQ(unit->class_id, type);
    T_FEQ(unit->health.value, life, 0.001f);
    T_EQ(G_GetCurrentOrderId(unit), order);
}

/* One unit all the way: it burns 1.0 s, lies as the egg for HeroDur, is back at once with all its life and keeps its order
 * for Dur more. */
TEST(wc3_phoenix_egg, a_killed_phoenix_turns_into_its_egg_and_back) {
    static cstring_t const ways[] = { "peg_kill", "peg_life" };
    FOR_LOOP(i, 2) {
        pegFix_t fix;
        edict_t *const unit = peg_begin(&fix, PEG_BIRD);
        uint32_t const serial = unit->serial;
        uint32_t const *const food = &G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_FOOD_USED];
        T_FEQ(unit->unitinfo.FlyHeight, PEG_HEIGHT, 0.001f);
        T_EQ(*food, 2);

        peg_call(ways[i]);
        peg_seen(PEG_BEGINS("Pm0")); /* inside the call; no death */
        peg_is(unit, PEG_BIRD, 0, PEG_MORPH);
        T_FEQ(S_UnitFlyHeight(unit), 0, 0.001f); /* as a script reads it, at once */
        peg_run(PEG_FALL - 1);
        peg_is(unit, PEG_BIRD, 0, PEG_MORPH);
        T_EQ(*food, 2);
        peg_seen("");
        peg_run(1);
        peg_seen(PEG_ENDS("Em200"));
        peg_is(unit, PEG_EGG, 200, 0);
        T_EQ(*food, 0);

        peg_run(PEG_LIE - 1);
        peg_is(unit, PEG_EGG, 200, 0);
        peg_seen("");
        peg_run(1);
        peg_seen(PEG_BEGINS("Em200"));
        peg_is(unit, PEG_BIRD, 1250, PEG_MORPH);
        T_FEQ(S_UnitFlyHeight(unit), PEG_HEIGHT, 0.001f);
        T_EQ(*food, 2);
        peg_run(PEG_DUR - 1);
        peg_is(unit, PEG_BIRD, 1250, PEG_MORPH);
        peg_seen("");
        peg_run(1);
        peg_seen(PEG_ENDS("Pm1250"));
        peg_is(unit, PEG_BIRD, 1250, 0);
        T_FEQ(unit->unitinfo.FlyHeight, PEG_HEIGHT, 0.001f);
        T_EQ(unit->serial, serial);
        T_NULL(G_GetPhoenix(unit));

        peg_call("peg_kill"); /* and again */
        peg_seen(PEG_BEGINS("Pm0"));
        peg_end(&fix);
    }
}

/* A walking type has no height to lose, and comes back only when Dur is over: as itself, not as the row's DataA, and with an
 * ENDCAST alone. */
TEST(wc3_phoenix_egg, a_walking_type_is_back_after_dur) {
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_WALKER);
    peg_call("peg_kill");
    peg_seen(PEG_BEGINS("Wm0"));
    peg_run(PEG_DUR - 1);
    peg_is(unit, PEG_WALKER, 0, PEG_MORPH);
    peg_seen("");
    peg_run(1);
    peg_seen(PEG_ENDS("Em200"));
    peg_is(unit, PEG_EGG, 200, 0);
    peg_run(PEG_LIE);
    peg_seen(PEG_BEGINS("Em200"));
    peg_is(unit, PEG_EGG, 200, PEG_MORPH);
    peg_run(PEG_DUR - 1);
    peg_is(unit, PEG_EGG, 200, PEG_MORPH);
    peg_seen("");
    peg_run(1);
    peg_seen("XWm420 ");
    peg_is(unit, PEG_WALKER, 420, 0);
    T_NULL(G_GetPhoenix(unit));
    peg_end(&fix);
}

/* 1.0 s after a kill at 0.25 s, between two timers of one frame. */
TEST(wc3_phoenix_egg, the_egg_comes_at_its_moment_inside_a_frame) {
    pegFix_t fix;
    peg_begin(&fix, PEG_BIRD);
    peg_call("peg_timed");
    peg_run(13);
    peg_seen(PEG_BEGINS("Pm0") "early Pm0 " PEG_ENDS("Em200") "late E200 ");
    peg_end(&fix);
}

/* A lethal blow of an enemy: no death, and the enemy's order against it is over. */
TEST(wc3_phoenix_egg, a_lethal_blow_turns_it) {
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_BIRD);
    edict_t *const foe = unit_place(1, PEG_WALKER, &MAKE(vec2_t, 200, 0), 0);
    T_Damage(unit, foe, 5000.0f);
    peg_seen(PEG_BEGINS("Pm0"));
    peg_is(unit, PEG_BIRD, 0, PEG_MORPH);
    T_Damage(unit, foe, 5000.0f); /* nothing is left to take */
    peg_seen("");
    peg_run(PEG_FALL);
    peg_is(unit, PEG_EGG, 200, 0);
    T_Damage(unit, foe, 5000.0f); /* the egg dies for good */
    T_ASSERT(G_UnitDied(unit));
    peg_run(PEG_LIE + 1);
    T_ASSERT(!unit->inuse || unit->class_id == PEG_EGG);
    peg_end(&fix);
}

/* 1.29.2 kills a paused Phoenix; a paused egg's clock stands still. */
TEST(wc3_phoenix_egg, a_pause_lets_it_die_and_stops_the_eggs_clock) {
    pegFix_t fix;
    edict_t *unit = peg_begin(&fix, PEG_BIRD);
    G_PauseUnit(unit, true);
    peg_call("peg_kill");
    T_ASSERT(G_UnitDied(unit));
    T_NULL(G_GetPhoenix(unit));
    peg_end(&fix);

    unit = peg_begin(&fix, PEG_BIRD);
    peg_call("peg_kill");
    peg_run(PEG_FALL + 5);
    G_PauseUnit(unit, true);
    peg_run(PEG_LIE);
    peg_is(unit, PEG_EGG, 200, 0);
    G_PauseUnit(unit, false);
    peg_run(PEG_LIE - 5 - 1);
    peg_is(unit, PEG_EGG, 200, 0);
    peg_run(1);
    peg_is(unit, PEG_BIRD, 1250, PEG_MORPH);
    peg_end(&fix);
}

/* A stunned one has no life left and turns when the stun is over. */
TEST(wc3_phoenix_egg, a_stunned_one_turns_after_the_stun) {
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_BIRD);
    unit_applystatus(unit, &(status_application_t){
        .buff = "BPSE", .level = 1, .duration = 0.5f, .state_mask = WC3_STATUS_STATE_STUNNED });
    T_ASSERT(unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED));
    peg_seen("");
    peg_call("peg_kill");
    peg_run(3);
    peg_seen("");
    T_ASSERT(!G_UnitDied(unit));
    T_FEQ(unit->health.value, 0, 0.001f);
    peg_run(3);
    peg_seen(PEG_BEGINS("Pm0"));
    peg_run(PEG_FALL);
    peg_is(unit, PEG_EGG, 200, 0);
    peg_end(&fix);
}

/* The turn takes its buffs, not its timed life, whose end kills the egg. */
TEST(wc3_phoenix_egg, the_turn_takes_the_buffs_but_the_timed_life) {
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_BIRD);
    unit_applystatus(unit, &(status_application_t){
        .buff = "Binf", .level = 1, .duration = 60.0f, .buff_flags = WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL });
    unit_addtimedstatus(unit, "BTLF", 1, 2.0f);
    T_EQ(G_UnitStatusLevel(unit, MAKEFOURCC('B','i','n','f')), 1u);
    peg_call("peg_kill");
    T_EQ(G_UnitStatusLevel(unit, MAKEFOURCC('B','i','n','f')), 0u);
    T_EQ(G_UnitStatusLevel(unit, MAKEFOURCC('B','T','L','F')), 1u);
    peg_run(PEG_FALL);
    peg_is(unit, PEG_EGG, 200, 0);
    peg_run(PEG_FALL + 1);
    T_ASSERT(!unit->inuse || G_UnitDied(unit));
    peg_end(&fix);
}

/* An egg a script makes hatches too, into the row's DataA; one that lost the ability stays an egg. */
TEST(wc3_phoenix_egg, an_egg_a_script_makes_hatches) {
    pegFix_t fix;
    edict_t *unit = peg_begin(&fix, PEG_EGG);
    peg_run(PEG_LIE - 1);
    peg_is(unit, PEG_EGG, 200, 0);
    peg_run(1);
    peg_is(unit, PEG_BIRD, 1250, PEG_MORPH);
    peg_end(&fix);

    unit = peg_begin(&fix, PEG_EGG);
    S_DisableAbility(unit, MAKEFOURCC('A','p','h','x'));
    peg_run(PEG_LIE + 1);
    peg_is(unit, PEG_EGG, 200, 0);
    peg_end(&fix);
}

/* An image, and one a unit has swallowed, leave no egg. */
TEST(wc3_phoenix_egg, an_image_and_a_swallowed_one_die) {
    static uint32_t const flags[] = { AI_ILLUSION, AI_DEVOURED };
    FOR_LOOP(i, 2) {
        pegFix_t fix;
        edict_t *const unit = peg_begin(&fix, PEG_BIRD);
        unit->aiflags |= flags[i];
        peg_call("peg_kill");
        T_ASSERT(!unit->inuse || G_UnitDied(unit));
        T_NULL(G_GetPhoenix(unit));
        peg_end(&fix);
    }
}

/* Over closed ground the egg comes down on a free spot, at once. */
TEST(wc3_phoenix_egg, it_comes_down_beside_closed_ground) {
    enum { CELLS = 64, FROM = 28, TO = 36 }; /* pathmap cells per side of the map, and the closed ones in its middle */
    static uint8_t cells[CELLS * CELLS];
    float const half = CELLS * 16.0f;
    uint8_t flags;
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_BIRD);
    memset(cells, 0, sizeof(cells));
    for (uint32_t y = FROM; y < TO; y++) for (uint32_t x = FROM; x < TO; x++) cells[y * CELLS + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(CELLS, CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -half, -half }, .max = { half, half }));
    peg_call("peg_kill");
    T_ASSERT(CM_GetPathingFlagsAt(&unit->s.origin2, &flags) && !(flags & CM_PATHING_UNWALKABLE));
    T_ASSERT(CM_PointIsPathableForRadiusFlags(&unit->s.origin2, 32.0f, CM_PATHING_UNWALKABLE));
    T_ASSERT(Vector2_len(&unit->s.origin2) < 300.0f);
    vec2_t const at = unit->s.origin2;
    peg_run(PEG_FALL);
    T_FEQ(unit->s.origin2.x, at.x, 0.001f);
    T_FEQ(unit->s.origin2.y, at.y, 0.001f);
    peg_end(&fix);
}

/* The unit burns up in Morph, which goes on over the change of type: 2.5 s in the game's model, 1 s here, of which a walking
 * type's Dur is half. The egg then lies in the model's "alternate" clips. */
TEST(wc3_phoenix_egg, the_fire_goes_on_over_the_change_of_type) {
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_WALKER);
    peg_call("peg_kill");
    animation_t const *const fall = unit->animation;
    T_ASSERT(fall && G_AnimationHasPrimary(fall, "morph") && !strstr(fall->name, "lternate"));
    peg_run(PEG_DUR - 1);
    uint32_t const frame = unit->s.frame;
    T_ASSERT(frame > fall->interval[0]);
    peg_run(1);
    T_EQ(unit->class_id, PEG_EGG);
    T_STREQ(unit->animation_props, "alternate");
    T_ASSERT(unit->animation == fall);
    T_ASSERT(unit->s.frame >= frame);
    peg_run(PEG_DUR + 2);
    T_ASSERT(unit->animation && !G_AnimationHasPrimary(unit->animation, "morph"));
    T_STREQ(unit->animation_props, "alternate");
    peg_end(&fix);
}

/* The flight down is the clip's, so the unit's own height goes to 0 in DataC. The flight up is the unit's, from the
 * hatching on, while the egg breaks open in Morph Alternate. */
TEST(wc3_phoenix_egg, a_flyer_comes_down_and_rises_again) {
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_BIRD);
    peg_call("peg_kill");
    T_FEQ(unit->unitinfo.FlyHeight, PEG_HEIGHT, 0.001f);
    peg_run(PEG_DUR);
    T_FEQ(unit->unitinfo.FlyHeight, 0, 0.001f);
    peg_run(PEG_FALL - PEG_DUR + PEG_LIE);
    T_EQ(unit->class_id, PEG_BIRD);
    T_ASSERT(unit->animation && G_AnimationHasPrimary(unit->animation, "morph") && strstr(unit->animation->name, "lternate"));
    T_STREQ(unit->animation_props, "");
    T_ASSERT(unit->unitinfo.FlyHeight < PEG_HEIGHT);
    peg_run(PEG_DUR);
    T_FEQ(unit->unitinfo.FlyHeight, PEG_HEIGHT, 0.001f);
    peg_run(PEG_DUR + 2);
    T_ASSERT(unit->animation && !G_AnimationHasPrimary(unit->animation, "morph"));
    peg_end(&fix);
}

/* An order given to a hatching Phoenix waits for the morph's end. */
TEST(wc3_phoenix_egg, an_order_waits_until_it_is_back) {
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_EGG);
    peg_run(PEG_LIE);
    peg_is(unit, PEG_BIRD, 1250, PEG_MORPH);
    T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 600, 0)));
    T_EQ(G_GetCurrentOrderId(unit), PEG_MORPH);
    T_ASSERT(!G_UnitIsMoving(unit));
    peg_run(PEG_DUR + 1);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_ASSERT(G_UnitIsMoving(unit));
    peg_end(&fix);
}

/* Each step goes on after a load: with what is left of its time, and into the type it was. */
TEST(wc3_phoenix_egg, a_save_keeps_the_step) {
    cstring_t const path = Test_TempPath("phoenix-egg.bin");
    pegFix_t fix;
    edict_t *const unit = peg_begin(&fix, PEG_WALKER);
    unit_die(unit, NULL);
    peg_run(2);
    uint32_t const at = G_GetPhoenix(unit)->at;
    T_ASSERT(WriteGame(path));
    peg_run(PEG_DUR + 5);
    T_EQ(G_GetPhoenix(unit)->stage, (uint32_t)PHOENIX_EGG);
    T_ASSERT(ReadGame(path));
    remove(path);
    phoenix_t const *bird = G_GetPhoenix(unit);
    T_NOT_NULL(bird);
    if (bird) {
        T_EQ(bird->stage, (uint32_t)PHOENIX_TURNS);
        T_EQ(bird->at, at);
        T_EQ(bird->form, PEG_WALKER);
        T_EQ(bird->ability, MAKEFOURCC('A','p','h','x'));
        peg_is(unit, PEG_WALKER, 0, PEG_MORPH);
        T_ASSERT(S_PhoenixHolds(unit));
    }
    peg_end(&fix);
}
#endif
