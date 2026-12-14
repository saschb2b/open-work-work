#ifdef BZ_TESTS

/* Life Drain does not stop when its caster is at full health (issue #1375). Retail 1.29.2 (build/retail/drain.j,
 * four level 10 Dark Rangers draining paused Footmen 250 away): a full-health caster and one at half health took the
 * same 30 life a second from their victims, and every channel ran its whole 8 s to ENDCAST at 8.41 s after the
 * order. The engine ended the channel once the caster was full, and drained no more than the caster could heal. */

#include "test.h"
#include "../skills/s_skills.h"

#define LDF_START 1000u // milliseconds; level.time when every test orders
#define LDF_LIFE 1000.0f // hit points; every unit's, so the caster starts full
#define LDF_HALF 70u // frames; 7 s, inside the 8 s channel
#define LDF_AFTER 20u // frames; 2 s more, past the channel's end
#define LDF_REGEN 4.0f // hit points; the Footman victim's 0.5 a second regeneration over the channel

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Life Drain as 1.29.2's ANdr rank 1: 8 s, 500 range, 800 break area, 30 life a second (DataA) every 1 s (DataC). */
static char const ldf_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"Dur1\"\n"
    "C;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataC1\"\n"
    "C;Y2;X1;K\"ANdr\"\nC;Y2;X2;K\"AHdr\"\nC;Y2;X3;K\"air,ground,enemy\"\nC;Y2;X4;K\"500\"\nC;Y2;X5;K\"8\"\n"
    "C;Y2;X6;K\"8\"\nC;Y2;X7;K\"800\"\nC;Y2;X8;K\"30\"\nC;Y2;X9;K\"1\"\nE\n";
static UnitAbilities_t const ldf_spells = { .abilList = "ANdr" };

static edict_t *ldf_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = LDF_LIFE;
    ent->stand = unit_stand; unit_stand(ent);
    return ent;
}

static void ldf_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* A full-health caster drains a Footman 250 away for the whole channel: 30 life each second, the caster staying full,
 * and the channel ends with its duration. */
TEST(wc3_life_drain_full_caster, a_full_caster_drains_the_whole_channel) {
    slkTestData_t *rows = parse_slk_string(ldf_abilities), *old;
    edict_t *caster, *enemy;

    reset_entities(); setup_test_world(); level.time = LDF_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    caster = ldf_unit(0, 0), enemy = ldf_unit(1, 250);
    caster->data.UnitAbilities = &ldf_spells;
    T_ASSERT(S_CastUnitTargetSpell(caster, FS_SLKKey("ANdr"), enemy));
    ldf_run(LDF_HALF);
    T_ASSERT(S_SpellIsChanneling(caster));
    T_FEQ(caster->health.value, LDF_LIFE, .001f);
    T_FEQ(enemy->health.value, LDF_LIFE - 7 * 30.0f, LDF_REGEN); /* 7 pulses, none held back for a full caster */
    ldf_run(LDF_AFTER);
    T_ASSERT(!S_SpellIsChanneling(caster));
    T_FEQ(enemy->health.value, LDF_LIFE - 8 * 30.0f, LDF_REGEN);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
