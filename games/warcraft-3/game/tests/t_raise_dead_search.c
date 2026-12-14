#ifdef BZ_TESTS

/* How far Raise Dead looks for its corpse, as measured in 1.29.2 (docs/games/warcraft-3/raise-dead.md): the gap
 * between the caster's edge and the corpse's edge may be at most the caster type's UnitWeapons acquire. Neither the
 * ability's Area (900) nor its cast range moves the edge, and neither does a script's SetUnitAcquireRange. The
 * command-card cast and autocast search alike. Before (issue #600), the edge was the current acquisition range from
 * the caster's centre to the corpse's. */

#include "test.h"
#include "t_utils.h"

#define RDS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define RDS_X 1000.0f // world x; the caster's place
#define RDS_Y 1000.0f // world y; caster and corpse share it
#define RDS_NECRO_ACQUIRE 600.0f // world units; unec's UnitWeapons acquire in 1.29.2
#define RDS_NECRO_SIZE 16.0f // world units; unec's UnitBalance collision
#define RDS_GHOUL_ACQUIRE 500.0f // world units; ugho's acquire
#define RDS_GHOUL_SIZE 31.0f // world units; ugho's collision
#define RDS_FOOTMAN 31.0f // world units; hfoo's collision, the corpse of most probes
#define RDS_TAUREN 48.0f // world units; otau's collision, a large corpse
#define RDS_PEASANT 16.0f // world units; hpea's collision, a small corpse

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Arai as 1.29.2's AbilityData has it where the search could read it: Rng 600, Area 900. */
static char const rds_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataC1\"\nC;X9;K\"Dur1\"\n"
    "C;X1;Y2;K\"Arai\"\nC;X2;K\"Arai\"\nC;X3;K1\nC;X4;K\"dead\"\nC;X5;K600\nC;X6;K900\nC;X7;K1\nC;X8;K\"uske\"\n"
    "C;X9;K40\n"
    "E\n";

typedef struct { slkTestData_t *rows, *old; UnitWeapons_t weapons; } rdsFix_t;

static UnitAbilities_t const rds_spells = { .abilList = "Arai" };
static UnitData_t const rds_flesh = { .deathType = 3 };

/* A caster of `acquire` and `size` at RDS_X with Raise Dead and the mana for it. */
static edict_t *rds_caster(rdsFix_t *fix, float acquire, float size) {
    edict_t *caster;
    reset_entities(); setup_test_world();
    fix->rows = parse_slk_string(rds_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    caster = alloc_test_unit(RDS('u', 'n', 'e', 'c'), RDS_X, RDS_Y);
    caster->s.player = 0; caster->svflags |= SVF_MONSTER; caster->collision = size;
    caster->health.value = caster->health.max_value = 500.0f;
    caster->mana.value = caster->mana.max_value = 200.0f;
    caster->data.UnitAbilities = &rds_spells;
    fix->weapons = caster->data.UnitWeapons ? *caster->data.UnitWeapons : (UnitWeapons_t){ 0 };
    fix->weapons.acquisitionRange = acquire;
    caster->data.UnitWeapons = &fix->weapons;
    caster->runtime.acquisition_range = acquire;
    return caster;
}

/* An enemy's flesh corpse of `size` at `gap` east of the caster's centre. */
static edict_t *rds_corpse(float gap, float size) {
    edict_t *corpse = alloc_test_unit(RDS('h', 'f', 'o', 'o'), RDS_X + gap, RDS_Y);
    corpse->s.player = 1; corpse->collision = size;
    corpse->data.UnitData = &rds_flesh;
    corpse->health.value = 0.0f; corpse->health.max_value = 100.0f;
    corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
    return corpse;
}

static void rds_end(rdsFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* Whether a caster of `acquire` and `size` finds a corpse of `body` at `gap`: the cast is accepted and raises it. */
static bool rds_raises(float acquire, float size, float set_acquire, float gap, float body) {
    rdsFix_t fix;
    edict_t *caster = rds_caster(&fix, acquire, size), *corpse = rds_corpse(gap, body);
    abilityitem_t item = S_AbilityItem(FS_SLKKey("Arai"));
    spellTarget_t const none = MAKE(spellTarget_t, .type = SPELL_TARGET_NONE);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &none);
    bool took;
    caster->runtime.acquisition_range = set_acquire;
    took = S_AbilityMessage(caster, A_VALIDATE, &call) != 0;
    if (took) S_AbilityMessage(caster, A_EXECUTE, &call);
    took = took && !corpse->inuse;
    rds_end(&fix);
    return took;
}

/* A Necromancer's edge is its acquire 600 from its edge to the corpse's: a Footman corpse at 550 is raised and one
 * at 650 is not, a Tauren's at 655 is and at 675 is not, a Peasant's at 625 is and at 640 is not. */
TEST(wc3_raise_dead_search, the_gap_between_edges_is_at_most_the_casters_acquire) {
    float const a = RDS_NECRO_ACQUIRE, s = RDS_NECRO_SIZE;
    T_ASSERT(rds_raises(a, s, a, 550.0f, RDS_FOOTMAN));
    T_ASSERT(!rds_raises(a, s, a, 650.0f, RDS_FOOTMAN));
    T_ASSERT(rds_raises(a, s, a, 655.0f, RDS_TAUREN));
    T_ASSERT(!rds_raises(a, s, a, 675.0f, RDS_TAUREN));
    T_ASSERT(rds_raises(a, s, a, 625.0f, RDS_PEASANT));
    T_ASSERT(!rds_raises(a, s, a, 640.0f, RDS_PEASANT));
}

/* A Ghoul given Raise Dead searches by its own acquire 500: a Tauren corpse at 570 is raised, a Peasant's at 555 is
 * not. Area 900 never applies: a Footman corpse at 750 stays for the Necromancer. */
TEST(wc3_raise_dead_search, each_caster_type_searches_by_its_own_acquire_and_area_is_not_read) {
    T_ASSERT(rds_raises(RDS_GHOUL_ACQUIRE, RDS_GHOUL_SIZE, RDS_GHOUL_ACQUIRE, 570.0f, RDS_TAUREN));
    T_ASSERT(!rds_raises(RDS_GHOUL_ACQUIRE, RDS_GHOUL_SIZE, RDS_GHOUL_ACQUIRE, 555.0f, RDS_PEASANT));
    T_ASSERT(!rds_raises(RDS_NECRO_ACQUIRE, RDS_NECRO_SIZE, RDS_NECRO_ACQUIRE, 750.0f, RDS_FOOTMAN));
}

/* SetUnitAcquireRange does not move the edge: at 300 a Footman corpse at 450 is still raised, at 1000 one at 750
 * still is not. */
TEST(wc3_raise_dead_search, a_scripts_acquire_range_does_not_move_the_edge) {
    T_ASSERT(rds_raises(RDS_NECRO_ACQUIRE, RDS_NECRO_SIZE, 300.0f, 450.0f, RDS_FOOTMAN));
    T_ASSERT(!rds_raises(RDS_NECRO_ACQUIRE, RDS_NECRO_SIZE, 1000.0f, 750.0f, RDS_FOOTMAN));
}

#endif
