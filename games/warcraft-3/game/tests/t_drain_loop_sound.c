#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #756 listed Life Drain's DrainLoop as silent. Measured in 1.29.2 (tools/oww.py retail --audio, probe pw2,
 * docs/games/warcraft-3/ability-effect-sounds.md): the loop sounds for as long as the Dark Ranger drains. Ours plays
 * it from the channel's thinker (siphon_mana_begin_presentation, since the Life Drain beam): an entity the snapshot
 * sends for its sound alone. This holds it, and that the loop ends with the channel. */
#define DLS_LOOP 77 // sound index the capture gives the stock label DrainLoop

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Life Drain: 8 s, 500 range, 30 life a second from an enemy, transferred every second. */
static char const dls_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"Dur1\"\n"
    "C;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataC1\"\n"
    "C;Y2;X1;K\"ANdr\"\nC;Y2;X2;K\"AHdr\"\nC;Y2;X3;K\"air,ground,enemy\"\nC;Y2;X4;K\"500\"\nC;Y2;X5;K\"8\"\n"
    "C;Y2;X6;K\"8\"\nC;Y2;X7;K\"800\"\nC;Y2;X8;K\"30\"\nC;Y2;X9;K\"1\"\nE\n";
static char const dls_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsoundlooped\"\n"
    "C;Y2;X1;K\"ANdr\"\nC;Y2;X2;K\"DrainLoop\"\nE\n";
static char const dls_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"DrainLoop\"\nC;Y2;X2;K\"drain.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"127\"\nE\n";

static UnitAbilities_t dls_abilities = { .abilList = "ANdr" };

static int dls_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    return alias && !strncmp(alias, "DrainLoop", 9) ? DLS_LOOP : 0;
}

static edict_t *dls_unit(uint32_t owner, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = owner; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 1000;
    ent->stand = unit_stand; unit_stand(ent);
    return ent;
}

/* The live entity sounding the drain's loop, if any. */
static edict_t *dls_loop(void) {
    FILTER_EDICTS(e, e->inuse && e->s.sound == DLS_LOOP) return e;
    return NULL;
}

TEST(wc3_drain_loop_sound, life_drain_sounds_its_loop_while_it_channels) {
    static cstring_t const tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };
    char const *const text[3] = { dls_ability_slk, dls_buff_slk, dls_sound_slk };
    slkTestData_t *rows[3], *old[3];
    gameTestMedia_t media = game_test_media;
    edict_t *caster, *enemy, *loop;
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 3) rows[i] = parse_slk_string(text[i]), old[i] = G_SetSLKRows(tables[i], rows[i]);
    game_test_media.SoundIndexAlias = dls_sound_index;
    caster = dls_unit(0, 0); caster->data.UnitAbilities = &dls_abilities;
    caster->health.value = 500; /* room to heal for the whole channel */
    enemy = dls_unit(1, 100);
    T_ASSERT(S_CastUnitTargetSpell(caster, FS_SLKKey("ANdr"), enemy));
    T_ASSERT(S_SpellIsChanneling(caster));
    loop = dls_loop();
    T_NOT_NULL(loop);
    if (loop) {
        T_ASSERT(!(loop->svflags & SVF_NOCLIENT)); /* the snapshot sends it for its sound */
        T_FEQ(loop->s.origin2.x, caster->s.origin2.x, 0.01f);
    }
    unit_issueimmediateorder(caster, "stop");
    T_ASSERT(!S_SpellIsChanneling(caster));
    G_RunEntities();
    T_NULL(dls_loop());
    game_test_media = media;
    FOR_LOOP(i, 3) G_SetSLKRows(tables[i], old[i]), free_slk_rows(rows[i]);
}
#endif
