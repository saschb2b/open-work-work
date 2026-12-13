#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #756: Aerial Shackles' caster marker Bmlc (Effectsoundlooped AerialShacklesLoop) never sounded, as the channel
 * put only Bmlt on the victim. Measured in 1.29.2 (tools/oww.py retail --audio, probe pw5,
 * docs/games/warcraft-3/ability-effect-sounds.md#where-they-play): during the channel GetUnitAbilityLevel(caster, 'Bmlc')
 * is 1 and MagicLariatLoop1.wav loops until Stop. */
#define SCL_LOOP 85 // sound index the capture gives the stock label AerialShacklesLoop

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

/* Stock-shaped Amls: 10 s, 30 damage a second, the caster/victim pair Bmlc,Bmlt. */
static char const scl_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\n"
    "C;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Amls\"\nC;Y2;X2;K\"Amls\"\nC;Y2;X3;K\"air,enemy\"\nC;Y2;X4;K\"800\"\n"
    "C;Y2;X5;K\"10\"\nC;Y2;X6;K\"10\"\nC;Y2;X7;K\"30\"\nC;Y2;X8;K\"Bmlc,Bmlt\"\nE\n";
static char const scl_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsoundlooped\"\n"
    "C;Y2;X1;K\"Bmlc\"\nC;Y2;X2;K\"AerialShacklesLoop\"\nE\n";
static char const scl_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"AerialShacklesLoop\"\nC;Y2;X2;K\"lariat.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"127\"\nE\n";

static cstring_t const scl_tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };

typedef struct {
    slkTestData_t *rows[3], *old[3];
    gameTestMedia_t media;
    edict_t *caster, *target;
} sclFix_t;

static int scl_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    return alias && !strncmp(alias, "AerialShacklesLoop", 18) ? SCL_LOOP : 0;
}

/* The live entity sounding the caster's loop, if any. */
static edict_t *scl_loop(void) {
    FILTER_EDICTS(e, e->inuse && e->s.sound == SCL_LOOP) return e;
    return NULL;
}

/* The channel's thinker of this caster, if any. */
static edict_t *scl_thinker(edict_t *caster, edict_t *except) {
    FILTER_EDICTS(e, e != except && e->owner == caster && e->think == human_ability_think) return e;
    return NULL;
}

/* A Dragonhawk Rider of player 0 beside player 1's air unit. */
static void scl_setup(sclFix_t *fix) {
    static UnitAbilities_t list = { .abilList = "Amls" };
    char const *const text[3] = { scl_ability_slk, scl_buff_slk, scl_sound_slk };
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 3) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(scl_tables[i], fix->rows[i]);
    fix->media = game_test_media;
    game_test_media.SoundIndexAlias = scl_sound_index;
    fix->caster = alloc_test_unit(MAKEFOURCC('h','d','h','w'), 0, 0);
    fix->target = alloc_test_unit(MAKEFOURCC('o','w','y','v'), 100, 0);
    fix->caster->data.UnitAbilities = &list; fix->caster->s.player = 0; fix->target->s.player = 1;
    fix->caster->svflags |= SVF_MONSTER;
    fix->target->svflags |= SVF_MONSTER; fix->target->targtype = TARG_AIR;
    fix->target->health.value = fix->target->health.max_value = 1000;
}

static void scl_done(sclFix_t *fix) {
    game_test_media = fix->media;
    FOR_LOOP(i, 3) G_SetSLKRows(scl_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

TEST(wc3_shackles_caster_loop, the_caster_carries_bmlc_and_its_loop_until_the_channel_ends) {
    sclFix_t fix;
    edict_t *thinker, *loop;
    scl_setup(&fix);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("Amls"), fix.target));
    thinker = scl_thinker(fix.caster, NULL);
    T_NOT_NULL(thinker);
    T_ASSERT(G_UnitStatusLevel(fix.caster, FS_SLKKey("Bmlc")));
    T_ASSERT(!G_UnitStatusLevel(fix.target, FS_SLKKey("Bmlc")));
    loop = scl_loop();
    T_NOT_NULL(loop);
    if (loop) T_ASSERT(loop->goalentity == fix.caster || loop->owner == fix.caster);
    S_SpellCancelChannel(fix.caster);
    if (thinker) G_RunEntity(thinker);
    T_ASSERT(!G_UnitStatusLevel(fix.caster, FS_SLKKey("Bmlc")));
    T_NULL(scl_loop());
    scl_done(&fix);
}

/* A second cast replaces the first channel: the first thinker's cleanup must leave the new cast's marker. */
TEST(wc3_shackles_caster_loop, a_replacing_cast_keeps_its_marker_when_the_old_thinker_ends) {
    sclFix_t fix;
    edict_t *first, *second;
    scl_setup(&fix);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("Amls"), fix.target));
    first = scl_thinker(fix.caster, NULL);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("Amls"), fix.target));
    second = scl_thinker(fix.caster, first);
    T_NOT_NULL(second);
    if (first) G_RunEntity(first);
    T_ASSERT(S_SpellIsChanneling(fix.caster));
    T_ASSERT(G_UnitStatusLevel(fix.caster, FS_SLKKey("Bmlc")));
    T_NOT_NULL(scl_loop());
    S_SpellCancelChannel(fix.caster);
    if (second) G_RunEntity(second);
    T_ASSERT(!G_UnitStatusLevel(fix.caster, FS_SLKKey("Bmlc")));
    T_NULL(scl_loop());
    scl_done(&fix);
}
#endif
