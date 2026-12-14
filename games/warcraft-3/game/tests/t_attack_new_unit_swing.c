#ifdef BZ_TESTS
/* A unit made by CreateUnit and ordered at once to attack an enemy in range swings as one that already stood there
 * (#1732). 1.29.2 (tools/parity/probes/attack-first-swing.j): 15 new Riflemen, Archers and Footmen swung 0.04 to 0.25
 * s after the order (mean 0.14), the ReactionDelay draw alone; ours took 0.2 to 0.4 s (mean 0.29). */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

#define FSW_FRAMES 8 // frames; past the 0.25 s ReactionDelay and a 0.1 s tick

static cstring_t const fsw_script =
    "globals\n"
    "  unit g_fsw_att = null\n"
    "  unit g_fsw_tgt = null\n"
    "endglobals\n"
    "function fsw_make takes nothing returns nothing\n"
    "  set g_fsw_tgt = CreateUnit(Player(1), 'hfoo', 0.0, -100.0, 90.0)\n"
    "  call PauseUnit(g_fsw_tgt, true)\n"
    "  call ShowUnit(g_fsw_tgt, false)\n"
    "endfunction\n"
    "function fsw_make_attacker takes nothing returns nothing\n"
    "  set g_fsw_att = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)\n"
    "endfunction\n"
    "function fsw_order takes nothing returns nothing\n"
    "  call ShowUnit(g_fsw_tgt, true)\n"
    "  call IssueTargetOrder(g_fsw_att, \"attack\", g_fsw_tgt)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

/* The player's newest unit. */
static edict_t *fsw_unit(uint32_t player) {
    edict_t *found = NULL;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.player == player) found = &g_edicts[i];
    return found;
}

/* Make the paused target, hidden so it is not acquired, and the attacker (the fixture's Footman has no weapon row,
 * target type or collision, so the test gives them), let `stand` frames pass, then show the target and order the attack, as the
 * probe's AFS_Go does in one timer callback for `stand` 0. The frame of the attacker's first
 * EVENT_PLAYER_UNIT_ATTACKED after the order; -1: no swing. */
static int fsw_swing_frame(int stand) {
    edict_t *att, *tgt;
    uint32_t seen;
    jass_callbyname(level.vm, "fsw_make", false);
    if (!(tgt = fsw_unit(1))) return -2;
    tgt->targtype = TARG_GROUND, tgt->collision = 16.0f;
    jass_callbyname(level.vm, "fsw_make_attacker", false);
    if (!(att = fsw_unit(0))) return -2;
    att->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.35f, .damagePoint = 0.5f, .backswingPoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    att->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    att->collision = 16.0f;
    FOR_LOOP(f, stand) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    seen = level.events.write;
    jass_callbyname(level.vm, "fsw_order", false);
    FOR_LOOP(f, FSW_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type == EVENT_PLAYER_UNIT_ATTACKED && e->source == att) return (int)f;
        }
    }
    return -1;
}

/* With no ReactionDelay a unit in range and facing swings in the order call, made in that instant or not. */
TEST(wc3_attack_new_unit_swing, a_new_unit_swings_as_an_old_one) {
    float const delay = game.constants.reactionDelay;
    int frames[2];
    game.constants.reactionDelay = 0.0f;
    FOR_LOOP(i, 2) {
        reset_entities();
        setup_test_world();
        level.time = 1000;
        memset(level.alliances, 0, sizeof(level.alliances));
        FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
        T_ASSERT(run_test_jass(fsw_script));
        frames[i] = fsw_swing_frame(i ? 0 : 20);
    }
    game.constants.reactionDelay = delay;
    T_EQ(frames[0], 0); /* old: made 2 s before */
    T_EQ(frames[1], frames[0]); /* new: made in the order's instant */
}

/* With the stock 0.25 s ReactionDelay the same draw gives a new unit the same swing frame as an old one. */
TEST(wc3_attack_new_unit_swing, a_new_unit_waits_the_same_draw) {
    float const delay = game.constants.reactionDelay;
    int frames[2], diff = 0;
    game.constants.reactionDelay = 0.25f;
    FOR_LOOP(seed, 20) {
        FOR_LOOP(i, 2) {
            reset_entities();
            setup_test_world();
            level.time = 1000;
            memset(level.alliances, 0, sizeof(level.alliances));
            FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
            T_ASSERT(run_test_jass(fsw_script));
            G_SeedRandom(1732 + seed);
            frames[i] = fsw_swing_frame(i ? 0 : 20);
        }
        diff += frames[1] - frames[0];
    }
    game.constants.reactionDelay = delay;
    T_EQ(diff, 0);
}
#endif
