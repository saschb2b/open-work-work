#ifdef BZ_TESTS
/*
 * t_bladestorm_ticks.c - Bladestorm deals its damage per second in five ticks a second, the first 0.2 s after the cast.
 *
 * 1.29.2 measured (tools/parity/probes/hero-effects-orc.j, round Bladestorm; Blademaster level 10, AOww level 1,
 * DataA 110, Dur 7, an enemy Footman with 0 armor beside him): 22 damage at 0.20, 0.41, 0.60 ... 7.00, 35 hits for
 * 770. The engine dealt the whole DataA once a second from the cast (110 at 0.0, 1.1, 2.1 ... 6.1, 7 hits; #1789).
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void G_RunEntities(void);

#define BST_AOWW MAKEFOURCC('A', 'O', 'w', 'w') // rawcode; Bladestorm
#define BST_DPS 95.0f // fixture DataA1; damage per second, not stock 110, so a hardcoded 22 cannot pass
#define BST_TICK 19.0f // damage; BST_DPS over 1.29.2's five ticks a second
#define BST_HITS 15 // ticks; the fixture's Dur1 of 3 s at five a second, the last on the expiry
#define BST_FRAMES 50 // frames; five seconds, past the expiry

/* AOww shaped as 1.29.2's AbilityData.slk has it, with a non-stock DataA and duration. */
static char const bst_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"Area1\"\nC;X10;K\"DataA1\"\nC;X11;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AOww\"\nC;X2;K\"AOww\"\nC;X3;K1\nC;X4;K\"ground,structure,debris,enemy,neutral\"\nC;X5;K0\n"
    "C;X6;K180\nC;X7;K3\nC;X8;K2\nC;X9;K200\nC;X10;K95\nC;X11;K\"BOww\"\n"
    "E\n";

typedef struct { slkTestData_t *rows, *old; edict_t *hero, *foe; } bstWorld_t;
static UnitBalance_t bst_balance; /* the Footman's row without regeneration, so each tick reads as a whole loss */

/* Player 0's Blademaster with Bladestorm learned, an enemy Footman of player 1 beside him. */
static bstWorld_t bst_begin(void) {
    bstWorld_t w = { parse_slk_string(bst_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w.hero = alloc_test_unit(MAKEFOURCC('O','b','l','m'), 0, 0);
    w.foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100, 0);
    FOR_LOOP(i, 2) {
        edict_t *unit = i ? w.foe : w.hero;
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i, unit->collision = 16.0f;
        unit->health.value = unit->health.max_value = 2000;
        unit->stand = unit_stand; unit->think = monster_think;
        gi.LinkEntity(unit);
        unit->stand(unit);
    }
    w.foe->unit_state->armor_value = 0.0f; /* the probe's Footman had 0 armor */
    bst_balance = *w.foe->data.UnitBalance, bst_balance.healthRegen = 0.0f, w.foe->data.UnitBalance = &bst_balance;
    w.hero->mana.value = w.hero->mana.max_value = 500;
    w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = BST_AOWW, .level = 1);
    return w;
}

static void bst_end(bstWorld_t *w) {
    reset_entities();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* Through the order and the scheduler, the Footman loses DataA/5 every 0.2 s from 0.2 s to the expiry. */
TEST(wc3_bladestorm_ticks, five_ticks_a_second_from_0_2_s) {
    bstWorld_t w = bst_begin();
    uint32_t const t0 = level.time;
    uint32_t hits = 0, first = 0, last = 0;
    float hp = w.foe->health.value;
    T_ASSERT(unit_issueimmediateorder(w.hero, "whirlwind"));
    T_FEQ(w.foe->health.value, hp, 0.001f); /* nothing at the cast */
    FOR_LOOP(i, BST_FRAMES) {
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
        if (w.foe->health.value < hp - 0.001f) {
            T_FEQ(hp - w.foe->health.value, BST_TICK, 0.001f);
            if (!hits++) first = level.time - t0;
            last = level.time - t0;
            hp = w.foe->health.value;
        }
    }
    T_EQ(hits, (uint32_t)BST_HITS);
    T_EQ(first, 200u);
    T_EQ(last, 3000u);
    T_FEQ(w.foe->health.max_value - w.foe->health.value, BST_DPS * 3, 0.01f);
    bst_end(&w);
}

#endif
