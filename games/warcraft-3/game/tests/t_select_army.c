#ifdef BZ_TESTS
/* "cmd selectarmy" (player/select_army.c, #2964): who belongs to the army, what an army larger than one selection does,
 * and that the key leaves the selection alone without one (docs/games/warcraft-3/army-key.md). 1.29.2 has no such
 * command, so nothing here is measured. */
#include "t_utils.h"
#include "../player/select_army.h"

#define SAR_LIMIT 24 // units; what one selection holds unless the player or the host says 12

/* The rows the units below stand on: a fighter's, a worker's, a Sapper's, one that cannot walk. */
static UnitBalance_t const sar_fighter = { .type = "_", .speed = 270.0f };
static UnitBalance_t const sar_worker = { .type = "Peon", .speed = 190.0f };
static UnitBalance_t const sar_sapper = { .type = "Sapper", .speed = 270.0f };
static UnitBalance_t const sar_ward = { .type = "ward", .speed = 0.0f };

static gameClient_t *sar_begin(void) {
    reset_entities(), setup_test_world();
    FOR_LOOP(i, 2) game.clients[i].ps.number = i;
    game.clients[0].connected = true, g_edicts[0].client = &game.clients[0];
    return &game.clients[0];
}

/* A unit of the first player's with a weapon and without mana, as a Footman. */
static edict_t *sar_unit(UnitBalance_t const *row) {
    static float x;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x += 48.0f, 0.0f);
    unit->svflags |= SVF_MONSTER, unit->s.flags |= EF_UNIT;
    unit->s.player = 0;
    unit->data.UnitBalance = row;
    unit->mana.value = unit->mana.max_value = 0.0f;
    unit->unit_state->attack1.type = ATK_NORMAL;
    return unit;
}

static edict_t *sar_unarmed(UnitBalance_t const *row) {
    edict_t *unit = sar_unit(row);
    unit->unit_state->attack1.type = unit->unit_state->attack2.type = ATK_NONE;
    return unit;
}

static uint32_t sar_press(void) {
    uint32_t n = 0;
    G_ClientCommand(&g_edicts[0], 1, (cstring_t[]){ "selectarmy" });
    FOR_SELECTED_UNITS(&game.clients[0], ent) (void)ent, n++;
    return n;
}

static bool sar_has(edict_t *unit) { return G_IsEntitySelected(&game.clients[0], unit); }

/* The second player as an ally who shares his units. */
static void sar_ally(bool on) {
    player_t const *me = &game.clients[0].ps, *ally = &game.clients[1].ps;
    G_SetPlayerAlliance(me, ally, ALLIANCE_PASSIVE, on), G_SetPlayerAlliance(ally, me, ALLIANCE_PASSIVE, on);
    G_SetPlayerAlliance(ally, me, ALLIANCE_SHARED_CONTROL, on);
}

/* Everybody who goes to a fight: the ones with a weapon, a caster without one, a Sapper without either. */
TEST(wc3_select_army, takes_whoever_strikes_casts_or_blows_up) {
    sar_begin();
    edict_t *footman = sar_unit(&sar_fighter), *priest = sar_unarmed(&sar_fighter), *sapper = sar_unarmed(&sar_sapper);
    priest->mana.value = priest->mana.max_value = 200.0f;
    T_EQ(sar_press(), 3);
    T_ASSERT(sar_has(footman) && sar_has(priest) && sar_has(sapper));
}

/* The rest of the town stays at work: workers, buildings, a Ghoul at the trees, a ward, a Zeppelin, an illusion, a unit
 * in training, a dead one, a loaded one, an ally's although he shares his units, and an enemy's. */
TEST(wc3_select_army, leaves_everybody_else_where_he_is) {
    gameClient_t *client = sar_begin();
    edict_t *footman = sar_unit(&sar_fighter), *others[] = {
        sar_unit(&sar_worker), sar_unit(&sar_fighter), sar_unit(&sar_fighter), sar_unit(&sar_ward),
        sar_unarmed(&sar_fighter), sar_unit(&sar_fighter), sar_unit(&sar_fighter), sar_unit(&sar_fighter),
        sar_unit(&sar_fighter), sar_unit(&sar_fighter),
    };
    others[1]->s.flags |= EF_BUILDING;
    others[2]->s.flags |= EF_GATHERING;
    others[5]->aiflags |= AI_ILLUSION;
    G_SetUnitFlag(others[6], UNIT_FLAG_TRAINING, true);
    others[7]->health.value = 0.0f;
    others[8]->s.renderfx |= RF_HIDDEN;
    others[9]->s.player = 1;
    sar_ally(true);
    T_ASSERT(G_UnitCanControl(client, others[9]));
    T_EQ(sar_press(), 1);
    T_ASSERT(sar_has(footman));
    FOR_LOOP(i, sizeof(others) / sizeof(*others)) T_ASSERT(!sar_has(others[i]));
    sar_ally(false);
}

/* An army of 30 under the usual limit: the first 24 in the panel's order, then the other 6, then the first 24 again. */
TEST(wc3_select_army, a_larger_army_comes_in_parts) {
    edict_t *units[30];
    sar_begin();
    FOR_LOOP(i, 30) units[i] = sar_unit(&sar_fighter);
    T_EQ(sar_press(), SAR_LIMIT);
    FOR_LOOP(i, 30) T_EQ(sar_has(units[i]), i < SAR_LIMIT);
    T_EQ(sar_press(), 30 - SAR_LIMIT);
    FOR_LOOP(i, 30) T_EQ(sar_has(units[i]), i >= SAR_LIMIT);
    T_EQ(sar_press(), SAR_LIMIT);
    T_ASSERT(sar_has(units[0]) && !sar_has(units[29]));
}

/* An army that fills its selections to the last place begins again too, and one of 24 stays selected. */
TEST(wc3_select_army, full_parts_begin_again) {
    edict_t *units[SAR_LIMIT];
    sar_begin();
    FOR_LOOP(i, SAR_LIMIT) units[i] = sar_unit(&sar_fighter);
    FOR_LOOP(i, 3) T_EQ(sar_press(), SAR_LIMIT);
    G_ClientCommand(&g_edicts[0], 3, (cstring_t[]){ "userinfo", "cl_selection_limit", "12" });
    G_UpdateClientSelections();
    T_EQ(sar_press(), 12);
    T_ASSERT(sar_has(units[12]) && sar_has(units[23]) && !sar_has(units[0]));
    T_EQ(sar_press(), 12);
    T_ASSERT(sar_has(units[0]) && !sar_has(units[12]));
    G_ClientCommand(&g_edicts[0], 3, (cstring_t[]){ "userinfo", "cl_selection_limit", "24" });
}

/* Any other selection leads to the first part, a full one of the player's own choice as well. */
TEST(wc3_select_army, another_selection_leads_to_the_first_part) {
    edict_t *units[30], *worker;
    gameClient_t *client = sar_begin();
    FOR_LOOP(i, 30) units[i] = sar_unit(&sar_fighter);
    worker = sar_unit(&sar_worker);
    G_SelectEntity(client, worker);
    T_EQ(sar_press(), SAR_LIMIT);
    T_ASSERT(sar_has(units[0]) && !sar_has(worker));
    G_DeselectEntity(client, units[3]), G_SelectEntity(client, units[27]); /* 24 fighters, but no part of the army */
    T_EQ(sar_press(), SAR_LIMIT);
    T_ASSERT(sar_has(units[3]) && !sar_has(units[27]));
}

/* Without an army a press does nothing, as F8 without an idle worker. */
TEST(wc3_select_army, no_army_keeps_the_selection) {
    gameClient_t *client = sar_begin();
    edict_t *worker = sar_unit(&sar_worker);
    G_SelectEntity(client, worker);
    T_EQ(sar_press(), 1);
    T_ASSERT(sar_has(worker));
}
#endif
