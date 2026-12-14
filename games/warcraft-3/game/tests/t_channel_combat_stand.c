#ifdef BZ_TESTS

/* Life Drain at a Footman 300 away runs on (issue #1486). Retail 1.29.2 (tools/parity/probes/remove-channel-endcast.j,
 * round 2): a level 6 Dark Ranger, invulnerable, ordered by script to drain Neutral Hostile's paused Footman 300 away,
 * which the script showed just before the order, was still draining 2 s after the order. The engine cut the channel
 * at 1.70 s, 1.3 s after EFFECT, with ENDCAST alone naming the Footman: the first pulse put the caster in combat, and
 * at its Stand clip's next loop it swapped stand for stand ready, a move change that cut the channel. */

#include "t_utils.h"

#define CHST_START 1000u // milliseconds; level.time when the test orders
#define CHST_LIFE 1000.0f // hit points; both units'
#define CHST_POINT 0.4f // seconds; the caster's castpt, so EFFECT comes 0.4 s in as the probe's did
#define CHST_FRAMES 40u // frames; 4 s, past the first pulse and the caster's next Stand loop

/* Life Drain as 1.29.2's ANdr rank 1: 8 s, 500 range, 800 break area, 30 life a second (DataA) every 1 s (DataC). */
static char const chst_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"Dur1\"\n"
    "C;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"Cost1\"\n"
    "C;Y2;X1;K\"ANdr\"\nC;Y2;X2;K\"AHdr\"\nC;Y2;X3;K\"air,ground,organic\"\nC;Y2;X4;K\"500\"\nC;Y2;X5;K\"8\"\n"
    "C;Y2;X6;K\"8\"\nC;Y2;X7;K\"800\"\nC;Y2;X8;K\"30\"\nC;Y2;X9;K\"1\"\nC;Y2;X10;K\"50\"\nE\n";
static char const chst_profile[] = "[ANdr]\nOrder=drain\n";
static UnitAbilities_t const chst_spells = { .abilList = "ANdr" };

static edict_t *chst_unit(uint32_t player, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, y);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = CHST_LIFE;
    ent->mana.value = ent->mana.max_value = 1000.0f;
    /* A model with a Stand clip, so the caster's stand loops (M_MoveFrame) as a hero's does in a game. */
    ent->s.model = G_RegisterModel("TestUI\\Models\\anim_pulse.mdx");
    ent->stand = unit_stand; ent->die = unit_die; ent->think = monster_think; unit_stand(ent);
    return ent;
}

static void chst_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

TEST(wc3_channel_combat_stand, a_drain_at_a_shown_paused_creep_300_away_runs_on) {
    slkTestData_t *rows = parse_slk_string(chst_abilities), *old;
    UnitData_t data;
    edict_t *caster, *foe;
    uint32_t const from = level.events.write;

    reset_entities(); setup_test_world(); level.time = CHST_START;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(chst_profile));
    caster = chst_unit(0, 0), foe = chst_unit(PLAYER_NEUTRAL_AGGRESSIVE, -300);
    caster->data.UnitAbilities = &chst_spells;
    data = *caster->data.UnitData, data.castPoint = CHST_POINT, caster->data.UnitData = &data;
    G_SetUnitFlag(caster, UNIT_FLAG_INVULNERABLE, true);
    G_PauseUnit(foe, true);
    foe->s.renderfx |= RF_HIDDEN; /* ShowUnit(false) until its round, then ShowUnit(true) just before the order */
    chst_run(10);
    foe->s.renderfx &= ~RF_HIDDEN;
    T_ASSERT(unit_issuetargetorder(caster, "drain", foe));
    chst_run(CHST_FRAMES);
    T_ASSERT(S_SpellIsChanneling(caster));
    for (uint32_t i = from; i < level.events.write; i++)
        T_ASSERT(G_QueuedEvent(i)->type != EVENT_PLAYER_UNIT_SPELL_ENDCAST);
    T_ASSERT(foe->health.value < CHST_LIFE - 25.0f); /* the first pulse came 1 s after EFFECT */
    T_ASSERT(caster->combatentity == foe); /* in combat all through, and its stand loop ran past the pulse */
    T_STREQ(caster->currentmove->animation, "stand");
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* The control: a unit that channels nothing still takes stand ready at its stand loop's end once in combat. */
TEST(wc3_channel_combat_stand, an_idle_unit_in_combat_still_takes_stand_ready) {
    edict_t *unit, *foe;

    reset_entities(); setup_test_world(); level.time = CHST_START;
    unit = chst_unit(0, 0), foe = chst_unit(PLAYER_NEUTRAL_AGGRESSIVE, -300);
    G_PauseUnit(foe, true);
    T_STREQ(unit->currentmove->animation, "stand");
    unit_entercombat(unit, foe);
    chst_run(CHST_FRAMES);
    T_STREQ(unit->currentmove->animation, "stand ready");
    reset_entities();
}

#endif
