#ifdef BZ_TESTS
/* An event the simulation raises reaches its triggers in the frame it happens (#1848, #1732). 1.29.2 runs a trigger
 * at its event; G_RunFrame ran the queue only at the start of the next frame, so a swing on the 2.2 s tick reached
 * EVENT_PLAYER_UNIT_ATTACKED at 2.3 s (tools/parity/probes/attack-first-swing.j). One queue drained at one more
 * point keeps the order: the attack, the damage, then the death. The attacked unit's own trigger follows its player's
 * ("A"), whichever a map registered first (native-events.j); it ran before it. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);

#define ESF_FRAMES 20 // frames; acquisition, the swing and its 0.5 s damage point fit in 2 s

static cstring_t const esf_script =
    "globals\n"
    "  string g_esf = \"\"\n"
    "  unit g_esf_att = null\n"
    "  unit g_esf_tgt = null\n"
    "endglobals\n"
    "function esf_on_attacked takes nothing returns nothing\n"
    "  if GetAttacker() == g_esf_att then\n"
    "    set g_esf = g_esf + \"a\"\n"
    "  endif\n"
    "endfunction\n"
    "function esf_on_own_attacked takes nothing returns nothing\n"
    "  set g_esf = g_esf + \"A\"\n"
    "endfunction\n"
    "function esf_on_damaged takes nothing returns nothing\n"
    "  set g_esf = g_esf + \"d\"\n"
    "endfunction\n"
    "function esf_on_death takes nothing returns nothing\n"
    "  set g_esf = g_esf + \"x\"\n"
    "endfunction\n"
    "function esf_swung takes nothing returns nothing\n"
    "  call BJassAssert(g_esf == \"aA\", \"the swing's triggers ran in its frame: \" + g_esf)\n"
    "endfunction\n"
    "function esf_killed takes nothing returns nothing\n"
    "  call BJassAssert(g_esf == \"aAdx\", \"the hit's damage and death triggers ran in its frame, in order: \" + g_esf)\n"
    "endfunction\n"
    "function esf_order takes nothing returns nothing\n"
    "  call IssueTargetOrder(g_esf_att, \"attack\", g_esf_tgt)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger a = CreateTrigger()\n"
    "  local trigger d = CreateTrigger()\n"
    "  local trigger x = CreateTrigger()\n"
    "  local trigger own = CreateTrigger()\n"
    "  set g_esf_tgt = CreateUnit(Player(1), 'hfoo', 0.0, -300.0, 90.0)\n"
    "  call PauseUnit(g_esf_tgt, true)\n"
    "  set g_esf_att = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)\n"
    "  call TriggerRegisterUnitEvent(own, g_esf_tgt, EVENT_UNIT_ATTACKED)\n"
    "  call TriggerAddAction(own, function esf_on_own_attacked)\n"
    "  call TriggerRegisterPlayerUnitEvent(a, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)\n"
    "  call TriggerAddAction(a, function esf_on_attacked)\n"
    "  call TriggerRegisterUnitEvent(d, g_esf_tgt, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(d, function esf_on_damaged)\n"
    "  call TriggerRegisterUnitEvent(x, g_esf_tgt, EVENT_UNIT_DEATH)\n"
    "  call TriggerAddAction(x, function esf_on_death)\n"
    "endfunction\n";

/* The player's newest unit. */
static edict_t *esf_unit(uint32_t player) {
    edict_t *found = NULL;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.player == player) found = &g_edicts[i];
    return found;
}

/* Whether the frame that just ran published an event of `type` from index `from` on. */
static bool esf_published(uint32_t from, EVENTTYPE type) {
    for (uint32_t i = from; i != level.events.write; i++) if (G_QueuedEvent(i)->type == type) return true;
    return false;
}

/* The attacker acquires its paused 5-life target, swings, and kills it at the damage point, all in the entity pass of
 * G_RunFrame. At the end of the frame that published the swing, its trigger has run; at the end of the frame that
 * published the hit, the damage and the death triggers have too. The fixture's Footman has no weapon row, target
 * type or collision, so the test gives them. */
TEST(wc3_event_same_frame, a_swing_and_a_kill_reach_their_triggers_in_their_frame) {
    float const delay = game.constants.reactionDelay;
    edict_t *att, *tgt;
    bool swung = false, killed = false;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    level.started = level.scriptsStarted = true;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    game.constants.reactionDelay = 0.0f;
    T_ASSERT(run_test_jass(esf_script));
    att = esf_unit(0), tgt = esf_unit(1);
    T_ASSERT(att && tgt);
    if (!att || !tgt) return;
    tgt->targtype = TARG_GROUND, tgt->collision = 16.0f;
    tgt->health.value = 5.0f;
    att->collision = 16.0f;
    att->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.35f, .damagePoint = 0.5f, .backswingPoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    att->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    jass_callbyname(level.vm, "esf_order", false);
    FOR_LOOP(f, ESF_FRAMES) {
        uint32_t const from = level.events.write;
        level.time += FRAMETIME;
        G_RunFrame();
        if (!swung && esf_published(from, EVENT_PLAYER_UNIT_ATTACKED)) {
            swung = true;
            jass_callbyname(level.vm, "esf_swung", false);
        }
        if (!killed && esf_published(from, EVENT_UNIT_DEATH)) {
            killed = true;
            jass_callbyname(level.vm, "esf_killed", false);
        }
    }
    game.constants.reactionDelay = delay;
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(swung);
    T_ASSERT(killed);
    T_ASSERT(!jass_rterror_pending(level.vm));
    level.started = level.scriptsStarted = false;
}
#endif
