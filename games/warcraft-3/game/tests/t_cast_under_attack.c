#ifdef BZ_TESTS

/* A hit taken during a cast leaves the cast alone. Retail 1.29.2 (build/retail hero probe, issue #1335): a Paladin
 * that an enemy footman struck all through its Holy Light still held its whole 1.67 s castbsw (ENDCAST 2.25 s after
 * the order, the effect at 0.59 s), standing, moving and attacking alike. The engine's caster answered the first hit
 * of its backswing with its retaliation attack, which replaced the cast's move and cut the backswing to 0.2 s; a hit
 * during the cast point cut the cast before its effect. */

#include "test.h"
#include "../skills/s_skills.h"

#define CUA_NOVA MAKEFOURCC('A', 'U', 'f', 'n')
#define CUA_X 512.0f // world x; the caster's place, well inside the test world
#define CUA_Y 512.0f // world y; every unit's row
#define CUA_NEAR 300.0f // world units; caster to enemy, inside Frost Nova's 800 range
#define CUA_FOE 100.0f // world units; caster to the enemy that strikes it, in melee reach, behind the caster
#define CUA_LIFE 1000.0f // hit points; every unit's
#define CUA_POINT 0.5f // seconds; the caster's castpt, the Paladin's in UnitWeapons
#define CUA_SWING 1.67f // seconds; the caster's castbsw, the Paladin's, which retail held under the hits
#define CUA_HIT 10 // hit points; one enemy blow, far below the caster's life
#define CUA_LIMIT 40 // frames; the bound of the wait loop, above the 17 the backswing takes

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Frost Nova with 1.29.2's targets, range and damage and an 8 s cooldown. */
static char const cua_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"BuffID1\"\nC;X10;K\"Cool1\"\n"
    "C;X1;Y2;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K75\nC;X5;K800\nC;X6;K200\n"
    "C;X7;K50\nC;X8;K100\nC;X9;K\"Bfro\"\nC;X10;K8\n"
    "E\n";

static UnitAbilities_t const cua_spells = { .abilList = "AUfn" };
static UnitWeapons_t const cua_weapons = { .attacksEnabled = 1 }; /* Attack 1, with no cast timings of its own */

typedef struct { slkTestData_t *rows, *old; UnitData_t data; } cuaFix_t;

static edict_t *cua_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, CUA_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = CUA_LIFE;
    ent->data.UnitWeapons = &cua_weapons;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 90, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit_stand(ent);
    return ent;
}

/* A caster facing its enemy, at war with player 1, with the Paladin's cast timings and Frost Nova. */
static edict_t *cua_begin(cuaFix_t *fix) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(cua_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    caster = cua_unit(0, CUA_X);
    fix->data = *caster->data.UnitData;
    fix->data.castPoint = CUA_POINT, fix->data.castBackSwing = CUA_SWING;
    caster->data.UnitData = &fix->data;
    caster->data.UnitAbilities = &cua_spells;
    caster->mana.value = caster->mana.max_value = 1000;
    caster->s.angle = 0.0f;
    return caster;
}

static void cua_end(cuaFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void cua_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static uint32_t cua_frames(float seconds) { return (uint32_t)ceilf(seconds * 1000.0f / FRAMETIME - 0.001f); }
static bool cua_standing(edict_t const *ent) { return ent->currentmove && ent->currentmove->think == ai_stand; }

/* Struck every frame of its backswing by another enemy than its target, the caster holds all of it, then takes up
 * the fight with the one that struck it. */
TEST(wc3_cast_under_attack, a_struck_caster_holds_its_whole_backswing) {
    cuaFix_t fix;
    edict_t *caster = cua_begin(&fix), *enemy = cua_unit(1, CUA_X + CUA_NEAR), *foe = cua_unit(1, CUA_X - CUA_FOE);
    uint32_t held = 0;

    T_ASSERT(S_CastUnitTargetSpell(caster, CUA_NOVA, enemy));
    cua_run(cua_frames(CUA_POINT));
    T_ASSERT(enemy->health.value < CUA_LIFE);
    while (!cua_standing(caster) && caster->goalentity != foe && held < CUA_LIMIT)
        T_DamageEx(caster, foe, CUA_HIT, true), cua_run(1), held++;
    T_EQ(held, cua_frames(CUA_SWING));
    T_DamageEx(caster, foe, CUA_HIT, true);
    T_ASSERT(caster->goalentity == foe); /* done casting, it answers the next blow */
    cua_end(&fix);
}

/* Struck during its cast point by another enemy than its target, the caster still casts: the effect comes at the
 * cast point and the cooldown starts. */
TEST(wc3_cast_under_attack, a_struck_caster_keeps_its_cast_point) {
    cuaFix_t fix;
    edict_t *caster = cua_begin(&fix), *enemy = cua_unit(1, CUA_X + CUA_NEAR), *foe = cua_unit(1, CUA_X - CUA_FOE);

    T_ASSERT(S_CastUnitTargetSpell(caster, CUA_NOVA, enemy));
    FOR_LOOP(i, cua_frames(CUA_POINT)) {
        T_FEQ(enemy->health.value, CUA_LIFE, 0.001f);
        T_DamageEx(caster, foe, CUA_HIT, true), cua_run(1);
    }
    T_ASSERT(enemy->health.value < CUA_LIFE - 100.0f);
    T_ASSERT(!S_SpellCooldownReady(caster, CUA_NOVA));
    cua_end(&fix);
}

#endif
