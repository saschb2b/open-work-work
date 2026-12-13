#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #756: a buff's Effectsoundlooped sounded only from its lasting art, so a buff that has none (Aerial Shackles'
 * Bmlc and AerialShacklesLoop, Tornado's BNto and TornadoLoop) was silent. Such a buff now sounds its loop from an
 * effect that shows nothing, on its holder, while it lasts (docs/games/warcraft-3/ability-effect-sounds.md). */
#define BLA_BUFF MAKEFOURCC('B','x','l','a') // rawcode; a buff no fixture Func file gives TargetArt
#define BLA_LOOP 74 // sound index the capture gives the buff's loop

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Banish applies the art-less Bxla for two seconds. */
static char const bla_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AHbn\"\nC;Y2;X2;K\"AHbn\"\nC;Y2;X3;K\"ground\"\nC;Y2;X4;K\"0\"\nC;Y2;X5;K\"800\"\n"
    "C;Y2;X6;K\"2\"\nC;Y2;X7;K\"2\"\nC;Y2;X8;K\"Bxla\"\nE\n";
/* The buff's loop, with the stock label of Aerial Shackles' own. */
static char const bla_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsoundlooped\"\n"
    "C;Y2;X1;K\"Bxla\"\nC;Y2;X2;K\"AerialShacklesLoop\"\nE\n";
static char const bla_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"AerialShacklesLoop\"\nC;Y2;X2;K\"loop.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"127\"\nE\n";

static UnitAbilities_t bla_abilities = { .abilList = "AHbn" };

static int bla_sound_index(cstring_t path, cstring_t alias) { (void)path; (void)alias; return BLA_LOOP; }

static edict_t *bla_unit(uint32_t owner, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = owner; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 1000;
    ent->mana.value = ent->mana.max_value = 1000;
    ent->stand = unit_stand; unit_stand(ent);
    return ent;
}

/* The live entity sounding the buff's loop on this unit, if any. */
static edict_t *bla_loop(edict_t *unit) {
    FILTER_EDICTS(e, e->s.sound == BLA_LOOP && e->goalentity == unit) return e;
    return NULL;
}

TEST(wc3_buff_loop_without_art, a_buff_without_art_sounds_its_loop_while_it_lasts) {
    static cstring_t const tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };
    char const *const text[3] = { bla_ability_slk, bla_buff_slk, bla_sound_slk };
    slkTestData_t *rows[3], *old[3];
    gameTestMedia_t media = game_test_media;
    edict_t *caster, *target, *loop;

    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 3) rows[i] = parse_slk_string(text[i]), old[i] = G_SetSLKRows(tables[i], rows[i]);
    game_test_media.SoundIndexAlias = bla_sound_index;
    caster = bla_unit(0, 0); caster->data.UnitAbilities = &bla_abilities;
    target = bla_unit(1, 100);

    T_ASSERT(S_CastUnitTargetSpell(caster, FS_SLKKey("AHbn"), target));
    T_NOT_NULL(unit_findstatus(target, BLA_BUFF));
    loop = bla_loop(target);
    T_NOT_NULL(loop);
    if (loop) T_EQ(loop->s.model, 0); /* it shows nothing */
    level.time += 1000; unit_updatestatuses(target);
    T_NOT_NULL(bla_loop(target));
    level.time += 1001; unit_updatestatuses(target);
    T_NULL(unit_findstatus(target, BLA_BUFF));
    T_NULL(bla_loop(target));

    game_test_media = media;
    FOR_LOOP(i, 3) G_SetSLKRows(tables[i], old[i]), free_slk_rows(rows[i]);
}
#endif
