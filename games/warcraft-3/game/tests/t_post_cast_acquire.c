#ifdef BZ_TESTS

/* After a cast, 1.29.2 chooses the caster's target again through acquisition (issue #1247, measured with recast*.j in
 * docs/games/warcraft-3/spell-cast-phases.md): 2 to 10 ms after the cast's order ends the caster acquires an enemy
 * within its reach, or stands when there is none, even when its cast interrupted an attack on a unit now out of
 * reach. The engine took the interrupted attack up again and chased, and an ordered cast's caster waited for the
 * staggered 300 ms acquisition scan. An attack the player or a script ordered still resumes: unmeasured. */

#include "test.h"
#include "../skills/s_skills.h"

#define PCA(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define PCA_HEAL PCA('A', 'h', 'e', 'a')
#define PCA_NOVA PCA('A', 'U', 'f', 'n')
#define PCA_X 512.0f      // world x; the caster's place
#define PCA_Y 512.0f      // world y; every unit's row
#define PCA_NEAR 90.0f    // world units; caster to an enemy in melee reach
#define PCA_FAR 800.0f    // world units; caster to an enemy past its 500 acquisition reach, the golem's 550/600 case
#define PCA_ACQUIRE 500.0f // world units; the caster's acquisition range, the Rock Golem's and the Polar Furbolg's
#define PCA_LIFE 1000.0f  // hit points; every unit's
#define PCA_HURT 980.0f   // hit points; the wounded ally's, 20 short: Heal is cast and its 37 fill it, so its order
                          // ends at the cooldown with no next autocast at once (heal-repeat.j: 20 ms later in 1.29.2)
#define PCA_POINT 0.5f    // seconds; the caster's castpt, the Priest's
#define PCA_SWING 0.67f   // seconds; the caster's castbsw, the Priest's
#define PCA_LIMIT 40      // frames; the bound of every wait loop

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void monster_think(edict_t *self);
void order_attack(edict_t *self, edict_t *target);

/* Heal with its retail targets, range, cost and 1 s cooldown; Frost Nova with a cost and damage of the fixture's. */
static char const pca_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"Cool1\"\n"
    "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X4;K5\nC;X5;K250\nC;X6;K37\nC;X8;K\"Bhea\"\nC;X9;K1\n"
    "C;X1;Y3;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K75\nC;X5;K800\nC;X6;K5\nC;X7;K5\n"
    "C;X8;K\"Bfro\"\nC;X9;K8\nE\n";

static UnitAbilities_t const pca_priest = { .abilList = "Ahea,AUfn" };
static UnitWeapons_t const pca_weapons = { .attacksEnabled = 1 }; /* Attack 1 only, with no cast timings */

/* The swapped-in AbilityData and the caster's own UnitData row, which carries its cast timings. */
typedef struct { slkTestData_t *rows, *old; UnitData_t data; } pcaFix_t;

static edict_t *pca_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(PCA('h', 'f', 'o', 'o'), x, PCA_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = PCA_LIFE;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

/* A Priest-shaped caster of player 0, at war with player 1, with Heal on autocast, a melee attack and a 500
 * acquisition range, facing east. */
static edict_t *pca_begin(pcaFix_t *fix) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(pca_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    caster = pca_unit(0, PCA_X);
    fix->data = *caster->data.UnitData;
    fix->data.castPoint = PCA_POINT, fix->data.castBackSwing = PCA_SWING;
    caster->data.UnitData = &fix->data;
    caster->data.UnitAbilities = &pca_priest;
    caster->data.UnitWeapons = &pca_weapons;
    caster->die = unit_die; caster->think = monster_think; caster->movetype = MOVETYPE_STEP;
    caster->runtime.acquisition_range = PCA_ACQUIRE;
    caster->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_MAGIC, .weapon = WPN_NORMAL, .damageBase = 10,
                                       .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f,
                                       .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    caster->mana.value = caster->mana.max_value = 500;
    caster->s.angle = 0;
    return caster;
}

static void pca_end(pcaFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void pca_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static bool pca_attacking(edict_t const *ent, edict_t const *target) {
    return ent->goalentity == target && ent->currentmove && ent->currentmove->proc == CAbilityAttack;
}
static bool pca_casting(edict_t const *ent) {
    return ent->currentmove && ent->currentmove->proc != CAbilityAttack && ent->currentmove->think != ai_stand;
}

/* Runs until the caster has spent its mana on Heal and left the cast; false when it never does. */
static bool pca_heal_over(edict_t *caster) {
    float const mana = caster->mana.value;
    FOR_LOOP(i, PCA_LIMIT) {
        pca_run(1);
        if (caster->mana.value < mana && !pca_casting(caster)) return true;
    }
    return false;
}

/* EVENT_UNIT_ACQUIRED_TARGET events `unit` fired on `target` from queue index `from` on. */
static uint32_t pca_acquired(edict_t const *unit, edict_t const *target, uint32_t from) {
    uint32_t count = 0;
    for (uint32_t i = from; i < level.events.write; i++)
        count += G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == EVENT_UNIT_ACQUIRED_TARGET &&
                 G_QueuedEvent(i)->source == target;
    return count;
}

/* An acquired attack on an enemy in reach, a Heal autocast mid-fight: when the cast's order ends the caster acquires
 * the enemy again, firing EVENT_UNIT_ACQUIRED_TARGET as 1.29.2's Priest and golem did, with no order (it used to take
 * the old attack up in silence). */
TEST(wc3_post_cast_acquire, an_enemy_in_reach_is_acquired_again) {
    pcaFix_t fix;
    edict_t *priest = pca_begin(&fix), *enemy = pca_unit(1, PCA_X + PCA_NEAR), *ally = pca_unit(0, PCA_X - 80.0f);
    ally->health.value = PCA_HURT;
    T_ASSERT(G_SetUnitAutocast(priest, PCA_HEAL, true));
    order_attack(priest, enemy);
    T_EQ(G_GetCurrentOrderId(priest), 0u);
    uint32_t const from = level.events.write;
    T_ASSERT(pca_heal_over(priest));
    T_EQ(pca_acquired(priest, enemy, from), 1u);
    T_ASSERT(pca_attacking(priest, enemy));
    T_EQ(G_GetCurrentOrderId(priest), 0u);
    pca_end(&fix);
}

/* The golem at 550 and 600: its cast interrupted an attack on an enemy now beyond its acquisition reach. After the
 * cast it stands, with no chase; it used to take the attack up again and walk after the enemy. */
TEST(wc3_post_cast_acquire, an_enemy_out_of_reach_is_let_be) {
    pcaFix_t fix;
    edict_t *priest = pca_begin(&fix), *enemy = pca_unit(1, PCA_X + PCA_FAR), *ally = pca_unit(0, PCA_X - 80.0f);
    ally->health.value = PCA_HURT;
    T_ASSERT(G_SetUnitAutocast(priest, PCA_HEAL, true));
    order_attack(priest, enemy);
    T_ASSERT(pca_attacking(priest, enemy));
    T_ASSERT(pca_heal_over(priest));
    T_ASSERT(!pca_attacking(priest, enemy));
    pca_run(10);
    T_ASSERT(!pca_attacking(priest, enemy));
    pca_end(&fix);
}

/* An ordered cast from idle: the Sorceress's Slow acquired its target 2 ms after its order ended. The caster attacks
 * the enemy in reach on the frame its backswing ends, not at its next staggered scan up to 300 ms later. */
TEST(wc3_post_cast_acquire, an_ordered_cast_acquires_when_it_ends) {
    pcaFix_t fix;
    edict_t *priest = pca_begin(&fix), *enemy = pca_unit(1, PCA_X + 300.0f);
    uint32_t frames = 0;
    T_ASSERT(S_CastUnitTargetSpell(priest, PCA_NOVA, enemy));
    while (pca_casting(priest) && frames < PCA_LIMIT) pca_run(1), frames++;
    T_ASSERT(frames < PCA_LIMIT);
    T_ASSERT(pca_attacking(priest, enemy));
    pca_end(&fix);
}

/* TODO (#1247): an attack the player or a script ordered, and an attack-move, still resume after the cast, as before:
 * 1.29.2 is not measured there. t_spell_cast_point.c's an_autocast_during_an_attack_resumes_it_after_the_backswing
 * covers the ordered attack. */

#endif
