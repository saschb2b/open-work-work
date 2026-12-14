#ifdef BZ_TESTS
/*
 * t_spell_target_xy.c - the point a spell ordered at a unit names on its events (#1485).
 *
 * 1.29.2 (tools/parity/probes/spell-target-xy.j): GetSpellTargetX/Y and GetSpellTargetLoc of a spell ordered at a
 * unit read that unit's position when the cast began, at CHANNEL, and kept it through CAST, EFFECT and a cut ENDCAST.
 * Storm Bolt at a Footman walking east read (0, -400) at EFFECT, with the Footman at (107, -397) by then. Life Drain
 * stopped 1.1 s after EFFECT read the paused Footman's (1600, -300) at its ENDCAST. A FINISH and ENDCAST at the
 * natural end read (0, 0). The engine named only the unit and read (0, 0) on every event.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

#define STX_NOVA MAKEFOURCC('A', 'U', 'f', 'n')
#define STX_CHANNEL MAKEFOURCC('A', 'N', 'c', 'l')
#define STX_X 512.0f // world x; the caster's place, well inside the test world
#define STX_Y 512.0f // world y; the caster's and the enemy's row
#define STX_NEAR 300.0f // world units; caster to enemy, inside both spells' ranges
#define STX_WALK 120.0f // world units; how far the enemy walks between the cast's begin and its EFFECT
#define STX_POINT 0.4f // seconds; the caster's cast point

/* Frost Nova as 1.29.2's AbilityData has it; Channel with a unit target (DataB 1) and a 30 s follow-through. */
static char const stx_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"DataF1\"\n"
    "C;X1;Y2;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K10\nC;X5;K800\nC;X6;K200\n"
    "C;X7;K50\nC;X8;K100\nC;X9;K4\nC;X10;K2\nC;X11;K\"Bfro\"\n"
    "C;X1;Y3;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K0\nC;X5;K500\nC;X7;K30\nC;X8;K1\n"
    "C;X12;K\"channel\"\n"
    "E\n";

static UnitAbilities_t const stx_spells = { .abilList = "AUfn,ANcl" };

/* The triggers record GetSpellTargetX/Y at CHANNEL, EFFECT and ENDCAST; check_xy compares them with the C side's. */
static char const stx_script[] =
    "globals\n"
    "  real cx = -1.0\n"
    "  real cy = -1.0\n"
    "  real ex = -1.0\n"
    "  real ey = -1.0\n"
    "endglobals\n"
    "function onChannel takes nothing returns nothing\n"
    "  set cx = GetSpellTargetX()\n"
    "  set cy = GetSpellTargetY()\n"
    "endfunction\n"
    "function onEffect takes nothing returns nothing\n"
    "  local location l = GetSpellTargetLoc()\n"
    "  set ex = GetLocationX(l)\n"
    "  set ey = GetLocationY(l)\n"
    "  call RemoveLocation(l)\n"
    "endfunction\n"
    "function check_xy takes integer x, integer y returns nothing\n"
    "  call BJassAssert(R2I(cx) == x and R2I(cy) == y, \"CHANNEL \" + R2S(cx) + \",\" + R2S(cy))\n"
    "  call BJassAssert(R2I(ex) == x and R2I(ey) == y, \"EFFECT \" + R2S(ex) + \",\" + R2S(ey))\n"
    "endfunction\n"
    "function check_begin takes nothing returns nothing\n"
    "  call check_xy(812, 512)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger c = CreateTrigger()\n"
    "  local trigger e = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(c, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)\n"
    "  call TriggerAddAction(c, function onChannel)\n"
    "  call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)\n"
    "  call TriggerAddAction(e, function onEffect)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; UnitData_t data; edict_t *caster, *foe; } stxWorld_t;

static edict_t *stx_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, STX_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 1000.0f;
    unit_stand(ent);
    return ent;
}

/* Player 0's caster at STX_X facing east, with a 0.4 s cast point, and player 1's Footman STX_NEAR east of it. */
static void stx_begin(stxWorld_t *w, float point) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w->rows = parse_slk_string(stx_abilities);
    w->old = G_SetSLKRows("AbilityData", w->rows);
    w->caster = stx_unit(0, STX_X), w->foe = stx_unit(1, STX_X + STX_NEAR);
    w->data = *w->caster->data.UnitData;
    w->data.turnRate = 0.5f, w->data.castPoint = point, w->data.castBackSwing = point;
    w->caster->data.UnitData = &w->data, w->caster->data.UnitAbilities = &stx_spells;
    w->caster->mana.value = 100.0f; w->caster->mana.max_value = 1000;
    w->caster->s.angle = 0.0f;
    T_ASSERT(run_test_jass_reforged(stx_script));
}

static void stx_end(stxWorld_t *w) {
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
    reset_entities(); setup_test_world();
}

static void stx_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

static uint32_t stx_frames(float seconds) { return (uint32_t)ceilf(seconds * 1000.0f / FRAMETIME - 0.001f); }

/* Runs the script's function `name` and reports a failed assertion of it. */
static bool stx_call(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_spell_target_xy: %s\n", jass_rterror_message(level.vm));
    return !jass_rterror_pending(level.vm);
}

/* The last event of `type` the caster fired since queue index `from`, NULL when none. */
static gameEvent_t const *stx_event(edict_t const *caster, uint32_t from, EVENTTYPE type) {
    gameEvent_t const *found = NULL;
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == caster && G_QueuedEvent(i)->type == type) found = G_QueuedEvent(i);
    return found;
}

/* A cast at a unit that walks between its begin and its EFFECT: both read where the unit stood at the begin, not
 * where it is at EFFECT; the FINISH and ENDCAST of the natural end read no point. */
TEST(wc3_spell_target_xy, a_unit_target_keeps_its_place_at_the_begin) {
    stxWorld_t w;
    uint32_t from;
    gameEvent_t const *fin, *end;
    stx_begin(&w, STX_POINT);
    from = level.events.write;
    T_ASSERT(S_CastUnitTargetSpell(w.caster, STX_NOVA, w.foe));
    T_ASSERT(stx_event(w.caster, from, EVENT_PLAYER_UNIT_SPELL_CHANNEL) != NULL);
    w.foe->s.origin2.x += STX_WALK; /* walked on before the cast point ends */
    stx_run(stx_frames(STX_POINT) + stx_frames(STX_POINT) + 1);
    T_ASSERT(stx_event(w.caster, from, EVENT_PLAYER_UNIT_SPELL_EFFECT) != NULL);
    T_ASSERT(stx_call("check_begin"));
    fin = stx_event(w.caster, from, EVENT_PLAYER_UNIT_SPELL_FINISH);
    end = stx_event(w.caster, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST);
    T_ASSERT(fin && end && !fin->has_point && !end->has_point);
    stx_end(&w);
}

/* An instant cast at a unit (no cast point) reads the unit's place at its order on every event. */
TEST(wc3_spell_target_xy, an_instant_cast_reads_the_units_place) {
    stxWorld_t w;
    stx_begin(&w, 0.0f);
    T_ASSERT(S_CastUnitTargetSpell(w.caster, STX_NOVA, w.foe));
    T_ASSERT(stx_call("check_begin"));
    stx_end(&w);
}

/* A channel at a unit cut by a stop: its ENDCAST names the unit and the place it had at the begin, after the unit
 * walked on; and so it does after a save and load. */
static void stx_channel_cut(bool save) {
    cstring_t path = Test_TempPath("spell-target-xy-save.bin");
    stxWorld_t w;
    uint32_t from;
    gameEvent_t const *end;
    stx_begin(&w, STX_POINT);
    T_ASSERT(S_CastUnitTargetSpell(w.caster, STX_CHANNEL, w.foe));
    stx_run(stx_frames(STX_POINT) + 2);
    T_ASSERT(S_SpellIsChanneling(w.caster));
    T_ASSERT(stx_call("check_begin"));
    w.foe->s.origin2.x += STX_WALK;
    if (save) {
        T_ASSERT(WriteGame(path));
        G_GetChannel(w.caster)->point = MAKE(vec2_t, 0);
        T_ASSERT(ReadGame(path));
        remove(path);
    }
    from = level.events.write;
    order_stop(w.caster);
    end = stx_event(w.caster, from, EVENT_PLAYER_UNIT_SPELL_ENDCAST);
    T_ASSERT(end && end->source == w.foe && end->has_point);
    T_FEQ(end->point.x, STX_X + STX_NEAR, 0.5f);
    T_FEQ(end->point.y, STX_Y, 0.5f);
    stx_end(&w);
}

TEST(wc3_spell_target_xy, a_cut_channel_names_the_units_place_at_the_begin) { stx_channel_cut(false); }

TEST(wc3_spell_target_xy, a_saved_channel_keeps_the_units_place) { stx_channel_cut(true); }
#endif
