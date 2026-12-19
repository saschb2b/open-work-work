#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static UnitAbilities_t const mtn_spells = { .abilList = "AHmt" };
static char const mtn_slk[] =
    "ID;PWXL;N;E\nB;X7;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\n"
    "C;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\n"
    "C;X1;Y2;K\"AHmt\"\nC;X2;K\"AHmt\"\nC;X3;K\"ground,structure,vuln,invu,player,neutral,ally\"\n"
    "C;X4;K100\nC;X5;K5000\nC;X6;K12\nC;X7;K3\nE\n";

/* No neutral unit is a destination (mass-teleport-aims.j, #3065): 1.29.2 refuses one alone, by order and at a point.
 * #1710 had an own unit near the creep, and the order took the caster there. */
TEST(wc3_mass_teleport, neutral_destination) {
    uint32_t code = FS_SLKKey("AHmt");
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    level.alliances[0][1] = 0;
    slkTestData_t *rows = parse_slk_string(mtn_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mage = alloc_test_unit(FS_SLKKey("Hamg"), 0, 0), *dest = alloc_test_unit(FS_SLKKey("hfoo"), 2000, 0);
    edict_t *mate = alloc_test_unit(FS_SLKKey("hfoo"), 2000, 3600);
    uint32_t const owners[] = { 1, PLAYER_NEUTRAL_AGGRESSIVE, PLAYER_NEUTRAL_PASSIVE };
    mage->s.player = mate->s.player = 0;
    mage->targtype = dest->targtype = mate->targtype = TARG_GROUND;
    mage->svflags |= SVF_MONSTER; dest->svflags |= SVF_MONSTER; mate->svflags |= SVF_MONSTER;
    mage->health.value = dest->health.value = mate->health.value = 1000;
    mage->mana.value = mage->mana.max_value = 200;
    mage->data.UnitAbilities = &mtn_spells;
    mage->stand = dest->stand = mate->stand = unit_stand;
    unit_stand(mage); unit_stand(dest); unit_stand(mate);
    FOR_LOOP(i, 3) {
        dest->s.player = owners[i];
        T_ASSERT(!S_CastUnitTargetSpell(mage, code, dest));
        T_ASSERT(!S_CastPointTargetSpell(mage, code, &dest->s.origin2));
    }
    T_ASSERT(!S_IssueUnitTargetSpell(mage, code, mage)); /* the caster is a place: a point order, as at the others */
    T_FEQ(mage->mana.value, 200, .01f);
    mate->s.origin2.y = 600; /* within the 1000 a point snaps over */
    dest->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    T_ASSERT(S_CastPointTargetSpell(mage, code, &dest->s.origin2));
    T_FEQ(mage->mana.value, 100, .01f);
    FILTER_EDICTS(ent, ent->owner == mage && ent->think) {
        level.time = ent->freetime;
        G_RunEntity(ent);
        break;
    }
    T_ASSERT(mage->s.origin2.x > 1000 && mage->s.origin2.y > 300);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
