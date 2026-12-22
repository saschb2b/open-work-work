#ifdef BZ_TESTS

/* A spell's SPELL_EFFECT triggers run before anything of the effect happens (issue #643). Measured in 1.29.2 with JASS
 * probe maps (docs/games/warcraft-3/spell-cast-phases.md#trigger-events): at EFFECT the caster still has its mana, the
 * cooldown has not started and the effect has not landed (Divine Shield's buff, Holy Light's heal); then the mana is
 * spent, whatever the handlers did, down to 0 at most. A handler that killed the caster, or stopped one in its cast
 * point, leaves no effect and no cooldown; an instant spell's effect and cooldown survive a stop. The engine spent the
 * mana and ran the effect first, and the triggers a frame later.
 *
 * Each test casts through the shared cast entry and runs whole simulation frames through G_RunEntities, with the
 * script's EFFECT trigger recording what it sees in globals that a check function asserts on. */

#include "test.h"
#include "jass/jass.h"
#include "../skills/s_channel_end.h"
#include "../skills/s_skills.h"

#define SEM(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SEM_NOVA SEM('A', 'U', 'f', 'n')
#define SEM_SHIELD SEM('A', 'H', 'd', 's')
#define SEM_X 256.0f // world x; the caster's place, inside the test world
#define SEM_Y 192.0f // world y; every unit's row
#define SEM_NEAR 200.0f // world units; caster to enemy, inside Frost Nova's range
#define SEM_POINT 0.4f // seconds; the caster's castpt, the Mountain King's in UnitWeapons
#define SEM_SWING 0.5f // seconds; the caster's castbsw, the Mountain King's
#define SEM_MANA 100.0f // mana; the caster's at the order, more than both costs
#define SEM_LIFE 1000.0f // hit points; every unit's, so Frost Nova's damage shows

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
bool run_test_jass_reforged(cstring_t src);

/* Frost Nova and Divine Shield with 1.29.2's targets and buffs and the test's own costs and cooldowns (not retail's
 * 125/25 and 8/35, so no constant can stand in for the data). */
static char const sem_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"Cool1\"\n"
    "C;X1;Y2;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K30\nC;X5;K800\nC;X6;K200\n"
    "C;X7;K50\nC;X8;K100\nC;X9;K4\nC;X10;K2\nC;X11;K\"Bfro\"\nC;X12;K7\n"
    "C;X1;Y3;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K\"\"\nC;X4;K20\nC;X9;K15\nC;X10;K15\nC;X11;K\"BHds\"\nC;X12;K30\n"
    "E\n";

static UnitAbilities_t const sem_spells = { .abilList = "AUfn,AHds" };

/* The EFFECT trigger records the caster's mana, the spell's cooldown, Divine Shield's buff and the target's life, then
 * does what `act` says: 1 stops the caster, 2 kills it, 3 leaves it 5 mana. */
static char const sem_script[] =
    "globals\n"
    "  integer act = 0\n"
    "  integer seen = 0\n"
    "  real mana = -1.0\n"
    "  real cool = -1.0\n"
    "  integer buff = -1\n"
    "  real life = -1.0\n"
    "endglobals\n"
    "function onEffect takes nothing returns nothing\n"
    "  local unit u = GetTriggerUnit()\n"
    "  set seen = seen + 1\n"
    "  set mana = GetUnitState(u, UNIT_STATE_MANA)\n"
    "  set cool = BlzGetUnitAbilityCooldownRemaining(u, GetSpellAbilityId())\n"
    "  set buff = GetUnitAbilityLevel(u, 'BHds')\n"
    "  if GetSpellTargetUnit() != null then\n"
    "    set life = GetWidgetLife(GetSpellTargetUnit())\n"
    "  endif\n"
    "  if act == 1 then\n"
    "    call IssueImmediateOrder(u, \"stop\")\n"
    "  elseif act == 2 then\n"
    "    call KillUnit(u)\n"
    "  elseif act == 3 then\n"
    "    call SetUnitState(u, UNIT_STATE_MANA, 5.0)\n"
    "  endif\n"
    "endfunction\n"
    "function act_stop takes nothing returns nothing\n"
    "  set act = 1\n"
    "endfunction\n"
    "function act_kill takes nothing returns nothing\n"
    "  set act = 2\n"
    "endfunction\n"
    "function act_drain takes nothing returns nothing\n"
    "  set act = 3\n"
    "endfunction\n"
    /* Once per player-form EFFECT: the trigger is the player's. Nothing of the effect has happened yet. */
    "function check_unspent takes nothing returns nothing\n"
    "  call BJassAssert(seen == 1, \"EFFECT seen \" + I2S(seen) + \" times\")\n"
    "  call BJassAssert(mana == 100.0, \"mana at EFFECT \" + R2S(mana))\n"
    "  call BJassAssert(cool == 0.0, \"cooldown at EFFECT \" + R2S(cool))\n"
    "  call BJassAssert(buff == 0, \"Divine Shield's buff at EFFECT\")\n"
    "  call BJassAssert(life == -1.0 or life == 1000.0, \"target's life at EFFECT \" + R2S(life))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)\n"
    "  call TriggerAddAction(t, function onEffect)\n"
    "endfunction\n";

/* The swapped-in AbilityData and the caster's own UnitData row, with its turn rate and cast timings. */
typedef struct { slkTestData_t *rows, *old; UnitData_t data; } semFix_t;

static edict_t *sem_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(SEM('h', 'f', 'o', 'o'), x, SEM_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = SEM_LIFE;
    unit_stand(ent);
    return ent;
}

/* A caster of player 0 at SEM_X facing east, at war with player 1, with Frost Nova and Divine Shield, and the script's
 * EFFECT trigger; `act` names the script function that sets what the trigger does, or NULL. */
static edict_t *sem_begin(semFix_t *fix, cstring_t act) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(sem_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    caster = sem_unit(0, SEM_X);
    fix->data = *caster->data.UnitData;
    fix->data.turnRate = 0.5f, fix->data.castPoint = SEM_POINT, fix->data.castBackSwing = SEM_SWING;
    caster->data.UnitData = &fix->data;
    caster->data.UnitAbilities = &sem_spells;
    caster->mana.value = SEM_MANA; caster->mana.max_value = 1000;
    caster->facing = 0.0f;
    T_ASSERT(run_test_jass_reforged(sem_script));
    if (act) jass_callbyname(level.vm, act, false);
    return caster;
}

static void sem_end(semFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void sem_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static uint32_t sem_frames(float seconds) { return (uint32_t)ceilf(seconds * 1000.0f / FRAMETIME - 0.001f); }

/* Whether the script's checks hold: what `fn` asserts. */
static bool sem_check(cstring_t fn) {
    jass_callbyname(level.vm, fn, false);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_spell_effect_mana: %s\n", jass_rterror_message(level.vm));
    return false;
}

static uint32_t sem_cuts; /* ENDCASTs that ran inside an order, past the event queue (#3278) */
static void sem_heard(gameEvent_t const *event) { sem_cuts += event->type == EVENT_PLAYER_UNIT_SPELL_ENDCAST; }

/* The count of ENDCAST and of FINISH events `caster` fired since `from`, player forms. */
static void sem_ends(edict_t const *caster, uint32_t from, uint32_t *endcast, uint32_t *finish) {
    *endcast = sem_cuts, *finish = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != caster) continue;
        *endcast += evt->type == EVENT_PLAYER_UNIT_SPELL_ENDCAST;
        *finish += evt->type == EVENT_PLAYER_UNIT_SPELL_FINISH;
    }
}

/* Divine Shield, an instant spell: its EFFECT trigger runs inside the order, before the mana, the cooldown and the
 * buff; after it all three are there. 1.29.2: 300 mana at EFFECT, 275 and 35 s of cooldown at FINISH. */
TEST(wc3_spell_effect_mana, an_instant_spells_effect_trigger_sees_nothing_spent) {
    semFix_t fix;
    edict_t *caster = sem_begin(&fix, NULL);

    T_ASSERT(S_CastNoTargetSpell(caster, SEM_SHIELD));
    T_ASSERT(sem_check("check_unspent"));
    T_FEQ(caster->mana.value, SEM_MANA - 20.0f, 0.001f);
    T_ASSERT(!S_SpellCooldownReady(caster, SEM_SHIELD));
    T_NOT_NULL(unit_findstatus(caster, SEM('B', 'H', 'd', 's')));
    sem_end(&fix);
}

/* Frost Nova at its cast point: the trigger runs inside the frame the cast point ends, before the mana, the cooldown
 * and the damage. 1.29.2 Storm Bolt: 270 mana at EFFECT, 195 after. */
TEST(wc3_spell_effect_mana, a_cast_points_effect_trigger_sees_nothing_spent) {
    semFix_t fix;
    edict_t *caster = sem_begin(&fix, NULL), *enemy = sem_unit(1, SEM_X + SEM_NEAR);

    T_ASSERT(S_CastUnitTargetSpell(caster, SEM_NOVA, enemy));
    sem_run(sem_frames(SEM_POINT));
    T_ASSERT(sem_check("check_unspent"));
    T_FEQ(caster->mana.value, SEM_MANA - 30.0f, 0.001f);
    T_ASSERT(!S_SpellCooldownReady(caster, SEM_NOVA));
    T_ASSERT(enemy->health.value < SEM_LIFE);
    sem_end(&fix);
}

/* A trigger that stops the caster at its cast point's EFFECT: the mana is spent, but nothing lands and no cooldown
 * starts, and the cast ends with ENDCAST alone. 1.29.2 Holy Light and Blizzard: the mana went, the target kept its
 * life, the cooldown stayed at 0. */
TEST(wc3_spell_effect_mana, a_stop_in_the_effect_trigger_cuts_a_cast_point_spell) {
    semFix_t fix;
    edict_t *caster = sem_begin(&fix, "act_stop"), *enemy = sem_unit(1, SEM_X + SEM_NEAR);
    uint32_t const from = level.events.write;
    uint32_t endcast, finish;
    sem_cuts = 0, S_TestChannelEnd = sem_heard;

    T_ASSERT(S_CastUnitTargetSpell(caster, SEM_NOVA, enemy));
    sem_run(sem_frames(SEM_POINT));
    T_ASSERT(sem_check("check_unspent"));
    T_FEQ(caster->mana.value, SEM_MANA - 30.0f, 0.001f);
    T_ASSERT(S_SpellCooldownReady(caster, SEM_NOVA));
    T_FEQ(enemy->health.value, SEM_LIFE, 0.001f);
    sem_run(sem_frames(SEM_SWING) + 1);
    sem_ends(caster, from, &endcast, &finish);
    T_EQ(endcast, 1u);
    T_EQ(finish, 0u);
    sem_end(&fix);
}

/* An instant spell keeps its effect and its cooldown through a stop in its EFFECT trigger. 1.29.2 Divine Shield:
 * ENDCAST alone, 275 mana, the buff and 35 s of cooldown. */
TEST(wc3_spell_effect_mana, a_stop_in_the_effect_trigger_leaves_an_instant_spell) {
    semFix_t fix;
    edict_t *caster = sem_begin(&fix, "act_stop");

    T_ASSERT(S_CastNoTargetSpell(caster, SEM_SHIELD));
    T_ASSERT(sem_check("check_unspent"));
    T_FEQ(caster->mana.value, SEM_MANA - 20.0f, 0.001f);
    T_ASSERT(!S_SpellCooldownReady(caster, SEM_SHIELD));
    T_NOT_NULL(unit_findstatus(caster, SEM('B', 'H', 'd', 's')));
    sem_end(&fix);
}

/* A trigger that kills the caster: the mana is spent, but no buff and no cooldown. 1.29.2 Divine Shield and Holy
 * Light alike. */
TEST(wc3_spell_effect_mana, a_caster_killed_in_the_effect_trigger_casts_nothing) {
    semFix_t fix;
    edict_t *caster = sem_begin(&fix, "act_kill");
    uint32_t const from = level.events.write;
    uint32_t endcast, finish;
    sem_cuts = 0, S_TestChannelEnd = sem_heard;

    T_ASSERT(S_CastNoTargetSpell(caster, SEM_SHIELD));
    T_ASSERT(sem_check("check_unspent"));
    T_ASSERT(M_IsDead(caster));
    T_FEQ(caster->mana.value, SEM_MANA - 20.0f, 0.001f);
    T_ASSERT(S_SpellCooldownReady(caster, SEM_SHIELD));
    T_NULL(unit_findstatus(caster, SEM('B', 'H', 'd', 's')));
    sem_ends(caster, from, &endcast, &finish);
    T_EQ(endcast, 1u);
    T_EQ(finish, 0u);
    sem_end(&fix);
}

/* A trigger that drains the caster's mana below the cost: the cast still goes off and the mana ends at 0, not below
 * and not refused. 1.29.2: mana set to 10 at EFFECT, Divine Shield (25) and Holy Light (65) left 0 and took effect. */
TEST(wc3_spell_effect_mana, mana_drained_in_the_effect_trigger_is_spent_to_zero) {
    semFix_t fix;
    edict_t *caster = sem_begin(&fix, "act_drain"), *enemy = sem_unit(1, SEM_X + SEM_NEAR);

    T_ASSERT(S_CastUnitTargetSpell(caster, SEM_NOVA, enemy));
    sem_run(sem_frames(SEM_POINT));
    T_ASSERT(sem_check("check_unspent"));
    T_FEQ(caster->mana.value, 0.0f, 0.001f);
    T_ASSERT(!S_SpellCooldownReady(caster, SEM_NOVA));
    T_ASSERT(enemy->health.value < SEM_LIFE);
    sem_end(&fix);
}

#endif
