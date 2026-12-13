#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* Crypt Lord Carrion Beetles (AUcb, docs/games/warcraft-3/carrion-beetles.md): a cast eats one corpse and raises
 * DataA beetles of the rank's DataC type, permanent at Dur 0, never more than DataE alive per Crypt Lord, and with
 * autocast switched on the Crypt Lord picks the nearest corpse in range by itself. The row's DataA 2, DataC hpea and
 * DataE 3 are not 1.29.2's 1, ucs1 and 5, so a hardcoded retail constant cannot pass; DataC names the peasant
 * because the fixture archive's UnitBalance.slk has no beetle, and a summon without life there is dead at once. */

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
void SP_monster_unit(edict_t *edict);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define BTL(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define BTL_BEETLE BTL('h','p','e','a') /* the row's DataC1 */
#define BTL_CAST 40 // frames; walk-in, cast point and backswing of one cast with room to spare
#define BTL_COOL 70 // frames; past the row's 6 s Cool1 so the next cast is not refused for cooldown
#define BTL_PER_CAST 2u // beetles; the row's DataA1, not 1.29.2's 1
#define BTL_CAP 3u // beetles; the row's DataE1, not 1.29.2's 5
#define BTL_COST 30.0f // mana; the row's Cost1, as 1.29.2 has it

/* UnitAbilities.slk: the Crypt Lord's hero abilities as 1.29.2 lists them, `auto` blank as it is there. */
static char const btl_units[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\nC;X4;K\"heroAbilList\"\n"
    "C;X1;Y2;K\"Ucrl\"\nC;X2;K\"_\"\nC;X3;K\"AInv\"\nC;X4;K\"AUim,AUts,AUcb,AUls\"\n"
    "E\n";

/* AbilityData.slk: AUcb with 1.29.2's targs, Dur, Cool, Cost, Rng, DataB and BuffID; DataA, DataC and DataE moved
 * off stock as said above. */
static char const btl_abilities[] =
    "ID;PWXL;N;E\nB;X15;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Cost1\"\nC;X8;K\"Area1\"\nC;X9;K\"Rng1\"\nC;X10;K\"DataA1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\n"
    "C;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\nC;X15;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AUcb\"\nC;X2;K\"AUcb\"\nC;X3;K3\nC;X4;K\"dead\"\nC;X5;K0\nC;X6;K6\nC;X7;K30\nC;X8;K900\nC;X9;K900\n"
    "C;X10;K2\nC;X11;K0\nC;X12;K\"hpea\"\nC;X13;K\"-\"\nC;X14;K3\nC;X15;K\"BUcb\"\n"
    "E\n";

/* The two tables a test swaps in, and what they replaced. */
typedef struct { slkTestData_t *units, *abils, *old_units, *old_abils; } btlRows_t;

/* A world with only player 0 and the two tables, and a Crypt Lord of player 0 at the origin that has learned
 * Carrion Beetles at rank 1, through the ordinary unit spawn, with mana for several casts. */
static edict_t *btl_install(btlRows_t *r) {
    edict_t *lord;
    *r = (btlRows_t){ parse_slk_string(btl_units), parse_slk_string(btl_abilities) };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    game.clients[0].ps.number = 0;
    r->old_units = G_SetSLKRows("UnitAbilities", r->units);
    r->old_abils = G_SetSLKRows("AbilityData", r->abils);
    lord = alloc_test_unit(BTL('U','c','r','l'), 0, 0);
    lord->s.player = 0;
    SP_SpawnUnit(lord);
    SP_monster_unit(lord);
    lord->health.value = lord->health.max_value = 900;
    lord->mana.value = lord->mana.max_value = 300;
    lord->runtime.acquisition_range = 600.0f;
    lord->unit_state->ranks[0] = MAKE(heroability_t, .code = BTL('A','U','c','b'), .level = 1);
    gi.LinkEntity(lord);
    return lord;
}

static void btl_restore(btlRows_t r) {
    G_SetSLKRows("AbilityData", r.old_abils);
    G_SetSLKRows("UnitAbilities", r.old_units);
    free_slk_rows(r.abils);
    free_slk_rows(r.units);
}

/* A raisable footman corpse at (x, y). */
static edict_t *btl_corpse(float x, float y) {
    static UnitData_t const data = { .deathType = 3 };
    edict_t *corpse = alloc_test_unit(BTL('h','f','o','o'), x, y);
    corpse->data.UnitData = &data;
    corpse->health.value = 0;
    corpse->health.max_value = 100;
    corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
    gi.LinkEntity(corpse);
    return corpse;
}

static void btl_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Living beetles of `class_id` that `lord`'s Carrion Beetles summoned. */
static uint32_t btl_beetles(edict_t *lord, uint32_t class_id) {
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->inuse && !M_IsDead(unit) && unit->class_id == class_id && unit->owner == lord &&
                  unit->summon_ability == BTL('A','U','c','b'))
        count++;
    return count;
}

/* An ordered cast on a corpse eats it and raises the row's DataA beetles of its DataC type for its Cost; at Dur 0
 * they are still there long after the cast. */
TEST(wc3_carrion_beetles, cast_eats_corpse_and_raises_authored_beetles) {
    uint32_t const aucb = BTL('A','U','c','b');
    btlRows_t rows;
    edict_t *lord = btl_install(&rows), *corpse = btl_corpse(300, 0);
    T_ASSERT(G_UnitAbilityLevel(lord, aucb));
    T_ASSERT(S_CastUnitTargetSpell(lord, aucb, corpse));
    btl_run(BTL_CAST);
    T_ASSERT(!corpse->inuse);
    T_EQ(btl_beetles(lord, BTL_BEETLE), BTL_PER_CAST);
    T_EQ(btl_beetles(lord, BTL('u','c','s','1')), 0u);
    T_FEQ(lord->mana.value, 300.0f - BTL_COST, 1.0f);
    btl_run(BTL_COOL * 4);
    T_EQ(btl_beetles(lord, BTL_BEETLE), BTL_PER_CAST);
    btl_restore(rows);
}

/* DataE caps the living beetles: with 2 alive and a cap of 3 the next cast raises 1, and the one after is refused
 * and leaves its corpse and the mana alone. */
TEST(wc3_carrion_beetles, living_cap_limits_each_cast) {
    uint32_t const aucb = BTL('A','U','c','b');
    btlRows_t rows;
    edict_t *lord = btl_install(&rows), *first = btl_corpse(300, 0), *second = btl_corpse(0, 300), *third;
    T_ASSERT(S_CastUnitTargetSpell(lord, aucb, first));
    btl_run(BTL_COOL);
    T_EQ(btl_beetles(lord, BTL_BEETLE), BTL_PER_CAST);
    T_ASSERT(S_CastUnitTargetSpell(lord, aucb, second));
    btl_run(BTL_COOL);
    T_ASSERT(!second->inuse);
    T_EQ(btl_beetles(lord, BTL_BEETLE), BTL_CAP);
    third = btl_corpse(-300, 0);
    S_CastUnitTargetSpell(lord, aucb, third);
    btl_run(BTL_COOL);
    T_ASSERT(third->inuse);
    T_EQ(btl_beetles(lord, BTL_BEETLE), BTL_CAP);
    T_FEQ(lord->mana.value, 300.0f - 2 * BTL_COST, 1.0f);
    btl_restore(rows);
}

/* Switched on, autocast eats the nearest corpse within Rng 900 by itself and leaves one beyond it. */
TEST(wc3_carrion_beetles, autocast_eats_nearest_corpse_in_range) {
    uint32_t const aucb = BTL('A','U','c','b');
    btlRows_t rows;
    edict_t *lord = btl_install(&rows), *near = btl_corpse(250, 0), *mid = btl_corpse(0, 600), *far = btl_corpse(-1400, 0);
    T_ASSERT(!G_UnitAutocastIsOn(lord, aucb));
    T_ASSERT(G_SetUnitAutocast(lord, aucb, true));
    T_ASSERT(G_UnitAutocastIsOn(lord, aucb));
    btl_run(BTL_CAST);
    T_ASSERT(!near->inuse);
    T_ASSERT(mid->inuse);
    T_EQ(btl_beetles(lord, BTL_BEETLE), BTL_PER_CAST);
    btl_run(BTL_COOL);
    T_ASSERT(!mid->inuse);
    T_ASSERT(far->inuse);
    T_EQ(btl_beetles(lord, BTL_BEETLE), BTL_CAP);
    btl_restore(rows);
}
#endif
