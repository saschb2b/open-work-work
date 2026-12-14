#ifdef BZ_TESTS
/*
 * t_mana_training_start.c - A caster made after its owner's mana training starts with the same share of the larger pool.
 *
 * 1.29.2 measured (tools/parity/probes/unit-misc-abilities.j, "ward" scene; issue #1757): with Adept Training
 * researched to level 2 (rmnx +100 a level, 400 maximum mana), a new Witch Doctor (mana0 75 of manaN 200) had 151 mana
 * at 1 s: 75 x 400 / 200 plus regeneration. The engine added the whole bonus to the start, 276 mana, enough for a
 * 200-mana Healing Ward at once.
 */
#include "t_utils.h"

#define MTS_TRAINING MAKEFOURCC('R','t','m','t') // rawcode; fixture caster training, not a stock upgrade
#define MTS_START 60.0f // mana; fixture mana0, not the Witch Doctor's 75
#define MTS_MAX 150.0f // mana; fixture manaN, not 200
#define MTS_BONUS 90.0f // mana; level 1's rmnx (base1), and each further level adds mod1 the same

static char const mts_upgrades[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"effect1\"\nC;X4;K\"base1\"\nC;X5;K\"mod1\"\nC;X6;K\"class\"\n"
    "C;X1;Y2;K\"Rtmt\"\nC;X2;K2\nC;X3;K\"rmnx\"\nC;X4;K90\nC;X5;K90\nC;X6;K\"caster\"\nE\n";

/* A caster of player 0 as its spawn leaves it before the owner's research: mana0 of manaN. */
static edict_t *mts_caster(UnitBalance_t *bal) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('o','d','o','c'), 0, 0);
    ent->s.player = game.clients[0].ps.number;
    ent->data.UnitBalance = bal;
    ent->mana.max_value = MTS_MAX, ent->mana.value = MTS_START;
    return ent;
}

/* Through the spawn's research step: level 2 makes the pool 150 + 180 = 330, and the start keeps its share of it. */
TEST(wc3_mana_training_start, a_new_caster_keeps_its_share) {
    slkTestData_t *rows = parse_slk_string(mts_upgrades), *old = G_SetSLKRows("UpgradeData", rows);
    UnitBalance_t bal = { .upgrades = "Rtmt", .maxMana = (int32_t)MTS_MAX, .initialMana = (int32_t)MTS_START };
    gameClient_t *client = &game.clients[0];
    edict_t *caster;
    float const max = MTS_MAX + 2.0f * MTS_BONUS;
    setup_test_world();
    client->ps.number = 0;
    memset(client->tech, 0, sizeof(client->tech));
    G_SetPlayerTechMaxAllowed(client, MTS_TRAINING, 2);
    G_SetPlayerTechResearched(client, MTS_TRAINING, 2);
    caster = mts_caster(&bal);
    G_ApplyPlayerUpgradesToUnit(caster);
    T_FEQ(caster->mana.max_value, max, 0.001f);
    T_FEQ(caster->mana.value, MTS_START * max / MTS_MAX, 0.001f);
    G_SetPlayerTechResearched(client, MTS_TRAINING, 0);
    G_SetPlayerTechMaxAllowed(client, MTS_TRAINING, -1);
    G_SetSLKRows("UpgradeData", old); free_slk_rows(rows);
}

#endif
