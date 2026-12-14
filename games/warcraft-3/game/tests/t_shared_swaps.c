#ifdef BZ_TESTS
/*
 * t_shared_swaps.c — a unit replaced by another (Possession, Brewmaster's Storm, Earth and Fire) is replaced in the
 * selection of every machine that had it selected (issue #1392, the co-op campaign, docs/games/warcraft-3/coop-campaign.md).
 * The swap selected the new unit with the bit of the view in place only, so on a shared seat the guest's machine lost
 * the old unit and got nothing; each machine's view that held it now gets the new one.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void SV_Physics_Toss(edict_t *ent);

#define TSW_APOS MAKEFOURCC('A', 'p', 'o', 's') // rawcode; Banshee Possession (instant)

/* Possession at 500 range, no cooldown, for nonhero enemies up to level 3. */
#define TSW_APOS_SLK \
    "ID;PWXL;N;EBB;Y2;X9\n" \
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n" \
    "C;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Cool1\"\n" \
    "C;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"Dur1\"\n" \
    "C;Y2;X1;K\"Apos\"\nC;Y2;X2;K\"Apos\"\nC;Y2;X3;K\"1\"\n" \
    "C;Y2;X4;K\"ground,nonhero,enemy,organic,neutral\"\n" \
    "C;Y2;X5;K\"40\"\nC;Y2;X6;K\"0\"\nC;Y2;X7;K\"500\"\nC;Y2;X8;K\"3\"\nC;Y2;X9;K\"0\"\nE\n"

static struct {
    slkTestData_t *rows, *old;
    edict_t *clent, *caster, *enemy, *other;
    UnitBalance_t enemy_bal;
} tsw;

/* Player 0 (a banshee and a footman of its own) against player 1's footman; two machines play player 0. */
static void tsw_setup(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    G_ResetClientViews();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    tsw.rows = parse_slk_string(TSW_APOS_SLK), tsw.old = G_SetSLKRows("AbilityData", tsw.rows);
    tsw.enemy_bal = MAKE(UnitBalance_t, .maxHealth = 500, .level = 2);
    tsw.caster = alloc_test_unit(MAKEFOURCC('u', 'b', 's', 'h'), 0, 0);
    tsw.enemy = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 64, 0);
    tsw.other = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), -200, 0);
    tsw.caster->s.player = tsw.other->s.player = 0, tsw.enemy->s.player = 1;
    FOR_LOOP(i, 3) {
        edict_t *unit = (edict_t *[]){ tsw.caster, tsw.enemy, tsw.other }[i];
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->die = unit_die, unit->stand = unit_stand;
        unit->health.value = unit->health.max_value = 300;
    }
    tsw.enemy->data.UnitBalance = &tsw.enemy_bal;
    tsw.caster->unit_state->ranks[0] = MAKE(heroability_t, .code = TSW_APOS, .level = 1);
    tsw.caster->mana.value = tsw.caster->mana.max_value = 100;
    tsw.clent = &g_edicts[0];
    tsw.clent->client = &game.clients[0];
    game.clients[0].ps.number = 0;
    G_SetClientConnected(tsw.clent, true);
}

static void tsw_done(void) {
    G_SetSLKRows("AbilityData", tsw.old), free_slk_rows(tsw.rows);
    G_ResetClientViews();
}

static void tsw_select(uint32_t view, edict_t *unit) {
    globals.ClientView(tsw.clent, view, CLIENT_VIEW_ENTER);
    G_SelectEntity(tsw.clent->client, unit);
    globals.ClientView(tsw.clent, view, CLIENT_VIEW_EXIT);
}

static bool tsw_selected(uint32_t view, edict_t *unit) {
    globals.ClientView(tsw.clent, view, CLIENT_VIEW_ENTER);
    bool const yes = G_IsEntitySelected(tsw.clent->client, unit);
    globals.ClientView(tsw.clent, view, CLIENT_VIEW_EXIT);
    return yes;
}

/* The banshee's missile flies to its target and lands in the frame, when no machine acts. */
static void tsw_possess(void) {
    edict_t *missile = NULL;
    T_ASSERT(S_CastUnitTargetSpell(tsw.caster, TSW_APOS, tsw.enemy));
    FILTER_EDICTS(ent, ent->inuse && ent->owner == tsw.caster && ent->class_id == TSW_APOS && ent->movetype == MOVETYPE_FLYMISSILE)
        missile = ent;
    T_NOT_NULL(missile);
    for (uint32_t frame = 0; missile && missile->inuse && missile->movetype == MOVETYPE_FLYMISSILE && frame < 32; frame++)
        SV_Physics_Toss(missile);
    T_EQ(tsw.enemy->s.player, 0);
}

/* Both machines had the banshee selected: both get the possessed footman. */
TEST(wc3_shared_swaps, possession_selects_the_target_on_every_machine_that_had_the_caster) {
    tsw_setup();
    tsw_select(1, tsw.caster);
    tsw_select(0, tsw.caster);
    tsw_possess();
    T_ASSERT(tsw_selected(0, tsw.enemy));
    T_ASSERT(tsw_selected(1, tsw.enemy));
    tsw_done();
}

/* Only the guest had the banshee selected: the guest gets the footman, and the host keeps what it had. */
TEST(wc3_shared_swaps, possession_leaves_a_machine_that_had_not_the_caster) {
    tsw_setup();
    tsw_select(1, tsw.caster);
    tsw_select(0, tsw.other);
    tsw_possess();
    T_ASSERT(tsw_selected(1, tsw.enemy));
    T_ASSERT(tsw_selected(0, tsw.other));
    T_ASSERT(!tsw_selected(0, tsw.enemy));
    tsw_done();
}
#endif
