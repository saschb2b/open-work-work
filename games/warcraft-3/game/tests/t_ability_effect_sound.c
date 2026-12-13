#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #603: an ability's Effectsound and a buff's Effectsoundlooped ("Effect Sound", "Effect Sound (Looping)")
 * played only where a handler asked for them, so Banish's BanishCaster and BanishLoop, Liquid Fire's and Cyclone's
 * loops were silent. The cast path plays the cast ability's one-shot at its effect, a buff's loop sounds from its
 * lasting art while it lasts, and a handler that plays its own one-shot does not play it a second time
 * (docs/games/warcraft-3/ability-effect-sounds.md). */
#define AES_BOEQ MAKEFOURCC('B','O','e','q') // rawcode; a buff the fixture's OrcAbilityFunc.txt gives TargetArt
#define AES_CAST 71 // sound index the capture gives the cast one-shot
#define AES_DISENCHANT 72 // sound index the capture gives Disenchant's one-shot
#define AES_LOOP 73 // sound index the capture gives the buff's loop

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Banish applies the fixture's BOeq for two seconds; Disenchant's handler plays its own one-shot. */
static char const aes_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"Area1\"\nC;Y1;X9;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AHbn\"\nC;Y2;X2;K\"AHbn\"\nC;Y2;X3;K\"ground\"\nC;Y2;X4;K\"0\"\nC;Y2;X5;K\"800\"\n"
    "C;Y2;X6;K\"2\"\nC;Y2;X7;K\"2\"\nC;Y2;X9;K\"BOeq\"\n"
    "C;Y3;X1;K\"Adch\"\nC;Y3;X2;K\"Adch\"\nC;Y3;X3;K\"ground\"\nC;Y3;X4;K\"0\"\nC;Y3;X5;K\"800\"\n"
    "C;Y3;X8;K\"200\"\nE\n";
/* The rows that name the sounds, with the stock labels: the ability's one-shot, the buff's loop. */
static char const aes_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsound\"\nC;Y1;X3;K\"Effectsoundlooped\"\n"
    "C;Y2;X1;K\"AHbn\"\nC;Y2;X2;K\"BanishCaster\"\n"
    "C;Y3;X1;K\"Adch\"\nC;Y3;X2;K\"Disenchant\"\n"
    "C;Y4;X1;K\"BOeq\"\nC;Y4;X3;K\"BanishLoop\"\nE\n";
static char const aes_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"BanishCaster\"\nC;Y2;X2;K\"cast.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"127\"\n"
    "C;Y3;X1;K\"Disenchant\"\nC;Y3;X2;K\"dispel.wav\"\nC;Y3;X3;K\"TestUI\\Sounds\\\"\nC;Y3;X4;K\"127\"\n"
    "C;Y4;X1;K\"BanishLoop\"\nC;Y4;X2;K\"loop.wav\"\nC;Y4;X3;K\"TestUI\\Sounds\\\"\nC;Y4;X4;K\"127\"\nE\n";

static UnitAbilities_t aes_abilities = { .abilList = "AHbn,Adch" };
static uint32_t aes_plays[3]; /* one-shots emitted, by index less AES_CAST */

static int aes_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    return !strncmp(alias, "BanishCaster", 12) ? AES_CAST : !strncmp(alias, "Disenchant", 10) ? AES_DISENCHANT : AES_LOOP;
}
static void aes_emit(vec3_t const *origin, edict_t *ent, int channel, int sound, float volume, float attenuation, float timeofs, soundPolicy_t const *policy) {
    (void)origin; (void)ent; (void)channel; (void)volume; (void)attenuation; (void)timeofs; (void)policy;
    if (sound >= AES_CAST && sound <= AES_LOOP) aes_plays[sound - AES_CAST]++;
}

typedef struct {
    slkTestData_t *rows[3], *old[3];
    gameTestMedia_t media;
    edict_t *caster, *target;
} aesFix_t;

static edict_t *aes_unit(uint32_t owner, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = owner; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 1000;
    ent->mana.value = ent->mana.max_value = 1000;
    ent->stand = unit_stand; unit_stand(ent);
    return ent;
}

static void aes_setup(aesFix_t *fix) {
    static cstring_t const tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };
    char const *const text[3] = { aes_ability_slk, aes_buff_slk, aes_sound_slk };
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 3) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(tables[i], fix->rows[i]);
    fix->media = game_test_media;
    game_test_media.SoundIndexAlias = aes_sound_index; game_test_media.SoundPolicy = aes_emit;
    memset(aes_plays, 0, sizeof(aes_plays));
    fix->caster = aes_unit(0, 0); fix->caster->data.UnitAbilities = &aes_abilities;
    fix->target = aes_unit(1, 100);
}

static void aes_done(aesFix_t *fix) {
    static cstring_t const tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };
    game_test_media = fix->media;
    FOR_LOOP(i, 3) G_SetSLKRows(tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* The live entity sounding a buff's loop on this unit, if any. */
static edict_t *aes_loop(edict_t *unit) {
    FILTER_EDICTS(e, e->s.sound == AES_LOOP && e->goalentity == unit) return e;
    return NULL;
}

TEST(wc3_ability_effect_sound, spell_plays_its_effect_sound_once_and_its_buff_loops_while_it_lasts) {
    aesFix_t fix;
    edict_t *loop;
    aes_setup(&fix);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("AHbn"), fix.target));
    T_EQ(aes_plays[AES_CAST - AES_CAST], 1u);
    T_NOT_NULL(unit_findstatus(fix.target, AES_BOEQ));
    loop = aes_loop(fix.target);
    T_NOT_NULL(loop);
    if (loop) T_EQ(loop->status_effect_code, AES_BOEQ);
    T_EQ(aes_plays[AES_LOOP - AES_CAST], 0u); /* a loop sounds from its entity, never as a one-shot */
    level.time += 1000; unit_updatestatuses(fix.target);
    T_NOT_NULL(aes_loop(fix.target));
    level.time += 1001; unit_updatestatuses(fix.target);
    T_NULL(unit_findstatus(fix.target, AES_BOEQ));
    T_NULL(aes_loop(fix.target));
    T_EQ(aes_plays[AES_CAST - AES_CAST], 1u);
    aes_done(&fix);
}

TEST(wc3_ability_effect_sound, a_handler_that_plays_its_own_effect_sound_plays_it_once) {
    aesFix_t fix;
    aes_setup(&fix);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, FS_SLKKey("Adch"), &fix.target->s.origin2));
    T_EQ(aes_plays[AES_DISENCHANT - AES_CAST], 1u);
    aes_done(&fix);
}

TEST(wc3_ability_effect_sound, a_spell_whose_rows_name_no_sound_plays_none) {
    aesFix_t fix;
    slkTestData_t *none = parse_slk_string("ID;PWXL;N;E\nC;Y1;X1;K\"alias\"\nC;Y2;X1;K\"Xnon\"\nE\n");
    aes_setup(&fix);
    G_SetSLKRows("AbilityBuffData", none);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, FS_SLKKey("AHbn"), fix.target));
    T_NOT_NULL(unit_findstatus(fix.target, AES_BOEQ));
    T_EQ(aes_plays[0] + aes_plays[1] + aes_plays[2], 0u);
    T_NULL(aes_loop(fix.target));
    G_SetSLKRows("AbilityBuffData", fix.rows[1]); free_slk_rows(none);
    aes_done(&fix);
}
#endif
