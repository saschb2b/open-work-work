#ifdef BZ_TESTS
/*
 * t_summon_events.c - which spells fire EVENT_PLAYER_UNIT_SUMMON (#1379).
 *
 * 1.29.2 fires SUMMON, the caster summoning, in the tick of the spell's EFFECT for each Footman Resurrection revives
 * and Animate Dead raises and for the Phoenix; it fires none for a Locust, the Pocket Factory or the factory's
 * Clockwerk Goblins (tools/parity/probes/summon-events.j). The engine did the reverse. Each test runs the spell's own
 * procedure (A_EXECUTE, what the cast pipeline calls at EFFECT) and counts the SUMMON events since.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SUE(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SUE_CORPSES 3 // corpses; laid beside the caster, fewer than the spells' DataA 6, so each raises all three
#define SUE_FRAMES 60 // frames; 6 s, a Locust's release and three of the factory's 2 s Clockwerks

/* The five spells with test data: UnitID hfoo and DataB ogru stand in for the stock summons, and the Locust and
 * factory schedules are short so a test sees several spawns. */
static char const sue_abilities[] =
    "ID;PWXL;N;E\nB;X15;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"DataD1\"\nC;X11;K\"DataE1\"\nC;X12;K\"UnitID1\"\n"
    "C;X13;K\"Area1\"\nC;X14;K\"Cost1\"\nC;X15;K\"Cool1\"\n"
    "C;X1;Y2;K\"AHre\"\nC;X2;K\"AHre\"\nC;X3;K1\nC;X4;K\"air,ground,dead,friend\"\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K6\nC;X8;K0\nC;X13;K900\nC;X14;K0\nC;X15;K0\n"
    "C;X1;Y3;K\"AUan\"\nC;X2;K\"AUan\"\nC;X3;K1\nC;X4;K\"air,ground,dead\"\nC;X5;K40\nC;X6;K40\n"
    "C;X7;K6\nC;X8;K1\nC;X13;K900\nC;X14;K0\nC;X15;K0\n"
    "C;X1;Y4;K\"AHpx\"\nC;X2;K\"AHpx\"\nC;X3;K1\nC;X4;K\"\"\nC;X12;K\"hfoo\"\nC;X14;K0\nC;X15;K0\n"
    "C;X1;Y5;K\"AUls\"\nC;X2;K\"AUls\"\nC;X3;K1\nC;X4;K\"\"\nC;X5;K5\nC;X7;K3\nC;X8;K0.25\nC;X9;K2\nC;X10;K0.5\n"
    "C;X11;K13\nC;X12;K\"hfoo\"\nC;X13;K420\nC;X14;K0\nC;X15;K0\n"
    "C;X1;Y6;K\"ANsy\"\nC;X2;K\"ANsy\"\nC;X3;K1\nC;X4;K\"\"\nC;X5;K25\nC;X6;K25\nC;X7;K2\nC;X8;K\"ogru\"\nC;X9;K8\n"
    "C;X10;K64\nC;X11;K200\nC;X12;K\"hfoo\"\nC;X14;K0\nC;X15;K0\n"
    "E\n";

static UnitData_t const sue_dead = { .deathType = 3 };

typedef struct { slkTestData_t *rows, *old; edict_t *caster; } sueWorld_t;

/* Player 0's hero `class_id` with `code` learned at the origin, with SUE_CORPSES Footman corpses of `corpses` beside
 * it (none when `corpses` is MAX_PLAYERS). */
static sueWorld_t sue_begin(uint32_t class_id, uint32_t code, uint32_t corpses) {
    sueWorld_t w = { parse_slk_string(sue_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, corpses < MAX_PLAYERS ? SUE_CORPSES : 0) {
        edict_t *corpse = alloc_test_unit(SUE('h','f','o','o'), -200.0f, -60.0f + 60.0f * (float)i);
        corpse->s.player = corpses;
        corpse->data.UnitData = &sue_dead;
        corpse->health.value = 0; corpse->health.max_value = 100;
        corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
        gi.LinkEntity(corpse);
    }
    w.caster = alloc_test_unit(class_id, 256, 256);
    w.caster->s.player = 0; w.caster->svflags |= SVF_MONSTER; w.caster->targtype = TARG_GROUND;
    w.caster->mana.value = w.caster->mana.max_value = 1000;
    w.caster->health.value = w.caster->health.max_value = 1000;
    w.caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    return w;
}

static void sue_end(sueWorld_t *w) {
    reset_entities();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* Run `code`'s procedure at `point` as the cast pipeline does at EFFECT, then SUE_FRAMES frames: the SUMMON events
 * (player form) since, each checked to name a live unit of player 0. */
static uint32_t sue_cast(sueWorld_t *w, uint32_t code, vec2_t point) {
    abilityitem_t item = S_AbilityItem(code);
    spellTarget_t target = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = point);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &target);
    uint32_t seen = level.events.write, count = 0;
    T_NOT_NULL(item.ability);
    T_ASSERT(S_AbilityMessage(w->caster, A_EXECUTE, &call));
    FOR_LOOP(f, SUE_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            if (e->type != EVENT_PLAYER_UNIT_SUMMON) continue;
            count++;
            T_ASSERT(e->source && e->source->inuse && !M_IsDead(e->source) && e->source->s.player == 0);
        }
    }
    return count;
}

TEST(wc3_summon_events, resurrection_summons_each_revived_unit) {
    sueWorld_t w = sue_begin(SUE('H','p','a','l'), SUE('A','H','r','e'), 0);
    T_EQ(sue_cast(&w, SUE('A','H','r','e'), w.caster->s.origin2), SUE_CORPSES);
    sue_end(&w);
}

TEST(wc3_summon_events, animate_dead_summons_each_raised_unit) {
    sueWorld_t w = sue_begin(SUE('U','d','e','a'), SUE('A','U','a','n'), PLAYER_NEUTRAL_AGGRESSIVE);
    T_EQ(sue_cast(&w, SUE('A','U','a','n'), w.caster->s.origin2), SUE_CORPSES);
    sue_end(&w);
}

TEST(wc3_summon_events, phoenix_summons_the_phoenix) {
    sueWorld_t w = sue_begin(SUE('H','b','l','m'), SUE('A','H','p','x'), MAX_PLAYERS);
    T_EQ(sue_cast(&w, SUE('A','H','p','x'), w.caster->s.origin2), 1);
    sue_end(&w);
}

TEST(wc3_summon_events, locust_swarm_summons_nothing) {
    sueWorld_t w = sue_begin(SUE('U','c','r','l'), SUE('A','U','l','s'), MAX_PLAYERS);
    uint32_t locusts = 0;
    T_EQ(sue_cast(&w, SUE('A','U','l','s'), w.caster->s.origin2), 0);
    FILTER_EDICTS(ent, ent->inuse && G_GetLocustMember(ent)) locusts++;
    T_ASSERT(locusts >= 2);
    sue_end(&w);
}

TEST(wc3_summon_events, pocket_factory_and_its_clockwerks_summon_nothing) {
    sueWorld_t w = sue_begin(SUE('N','t','i','n'), SUE('A','N','s','y'), MAX_PLAYERS);
    uint32_t clockwerks = 0;
    T_EQ(sue_cast(&w, SUE('A','N','s','y'), MAKE(vec2_t, 256, 0)), 0);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == SUE('o','g','r','u')) clockwerks++;
    T_ASSERT(clockwerks >= 2);
    sue_end(&w);
}
#endif
