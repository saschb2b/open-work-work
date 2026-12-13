#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* The spell, status and passive aura paths each have a different owner for the recipient sound (#756). */
edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

enum { RCS_SNORE = 86, RCS_SOUL, RCS_WATER };
static cstring_t const rcs_tables[] = { "AbilityData", "AbilityBuffData", "AbilitySounds", "AmbienceSounds" };
static cstring_t const rcs_rows[] = {
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"Dur1\"\n"
    "C;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"UnitID1\"\nC;Y1;X8;K\"Area1\"\nC;Y1;X9;K\"DataA1\"\n"
    "C;Y2;X1;K\"ANsl\"\nC;Y2;X2;K\"ANsl\"\nC;Y2;X3;K\"air,ground,organic,nonhero\"\nC;Y2;X4;K1000\n"
    "C;Y2;X5;K2\nC;Y2;X6;K\"BNsl\"\nC;Y2;X7;K\"nzom\"\n"
    "C;Y3;X1;K\"Aoar\"\nC;Y3;X2;K\"Aoar\"\nC;Y3;X6;K\"Boar\"\n"
    "C;Y4;X1;K\"ACnr\"\nC;Y4;X2;K\"Aoar\"\nC;Y4;X3;K\"ground,organic\"\nC;Y4;X8;K500\nC;Y4;X9;K3\n"
    "C;Y5;X1;K\"ANre\"\nC;Y5;X2;K\"Aarm\"\nC;Y5;X3;K\"ground,organic\"\nC;Y5;X8;K500\nC;Y5;X9;K4\nE\n",
    "ID;PWXL;N;E\nC;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsoundlooped\"\nC;Y1;X3;K\"Effectsound\"\nC;Y1;X4;K\"TargetArt\"\n"
    "C;Y2;X1;K\"BUsl\"\nC;Y2;X2;K\"CreepSleepSnoreLoop\"\nC;Y2;X4;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"BNsl\"\nC;Y3;X3;K\"SoulPreservation\"\n"
    "C;Y4;X1;K\"Boar\"\nC;Y4;X2;K\"FountainOfLifeLoop\"\nC;Y4;X4;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"Barm\"\nC;Y5;X2;K\"FountainOfLifeLoop\"\nC;Y5;X4;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n",
    "ID;PWXL;N;E\nC;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"SoulPreservation\"\nC;Y2;X2;K\"soul.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K127\n"
    "C;Y3;X1;K\"FountainOfLifeLoop\"\nC;Y3;X2;K\"water.wav\"\nC;Y3;X3;K\"TestUI\\Sounds\\\"\nC;Y3;X4;K127\nE\n",
    "ID;PWXL;N;E\nC;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"CreepSleepSnoreLoop\"\nC;Y2;X2;K\"snore.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K120\nE\n"
};
static slkTestData_t *rcs_old[4], *rcs_data[4];
static gameTestMedia_t rcs_media;
static int rcs_plays;
static float rcs_x;

static int rcs_sound(cstring_t path, cstring_t alias) {
    if (strstr(path, "soul.wav")) return RCS_SOUL;
    return strstr(path, "snore.wav") ? RCS_SNORE : RCS_WATER;
}

static void rcs_emit(vec3_t const *pos, edict_t *ent, int channel, int sound, float vol, float att, float ofs, soundPolicy_t const *policy) {
    if (sound == RCS_SOUL) {
        rcs_plays++;
        rcs_x = pos->x;
    }
}

static void rcs_setup(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 4) {
        rcs_data[i] = parse_slk_string(rcs_rows[i]);
        rcs_old[i] = G_SetSLKRows(rcs_tables[i], rcs_data[i]);
    }
    rcs_media = game_test_media;
    game_test_media.SoundIndexAlias = rcs_sound;
    game_test_media.SoundPolicy = rcs_emit;
    rcs_plays = 0;
}

static void rcs_done(void) {
    game_test_media = rcs_media;
    FOR_LOOP(i, 4) {
        G_SetSLKRows(rcs_tables[i], rcs_old[i]);
        free_slk_rows(rcs_data[i]);
    }
}

static edict_t *rcs_unit(uint32_t code, float x) {
    edict_t *unit = alloc_test_unit(code, x, 0);
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 240;
    unit->mana.value = unit->mana.max_value = 100;
    unit->stand = unit_stand;
    unit_stand(unit);
    return unit;
}

static edict_t *rcs_loop(edict_t *unit, int sound) {
    FILTER_EDICTS(e, e->goalentity == unit && e->s.sound == sound) return e;
    return NULL;
}

TEST(wc3_recipient_sound, sleep_buff_uses_ambient_volume_until_expiry) {
    rcs_setup();
    edict_t *unit = rcs_unit(FS_SLKKey("hfoo"), 100);
    T_ASSERT(unit_addtimedstatus(unit, "BUsl", 1, 5));
    edict_t *loop = rcs_loop(unit, RCS_SNORE);
    T_NOT_NULL(loop);
    if (loop) T_ASSERT(loop->s.flags & EF_SOUND_AMBIENT);
    level.time += 5001;
    unit_updatestatuses(unit);
    T_NULL(rcs_loop(unit, RCS_SNORE));
    rcs_done();
}

TEST(wc3_recipient_sound, soul_preservation_sounds_once_on_the_living_zombie) {
    static UnitAbilities_t spells = { .abilList = "ANsl" };
    rcs_setup();
    edict_t *caster = rcs_unit(FS_SLKKey("Umal"), 0);
    edict_t *target = rcs_unit(FS_SLKKey("nzom"), 125);
    caster->data.UnitAbilities = &spells;
    T_ASSERT(!S_CastUnitTargetSpell(caster, FS_SLKKey("ANsl"), rcs_unit(FS_SLKKey("hfoo"), 100)));
    T_EQ(rcs_plays, 0);
    T_ASSERT(S_CastUnitTargetSpell(caster, FS_SLKKey("ANsl"), target));
    T_NOT_NULL(unit_findstatus(target, FS_SLKKey("BNsl")));
    T_EQ(rcs_plays, 1);
    T_FEQ(rcs_x, target->s.origin2.x, 0.01f);
    level.time += 1999;
    unit_updatestatuses(target);
    T_ASSERT(!M_IsDead(target));
    level.time += 2;
    unit_updatestatuses(target);
    T_ASSERT(M_IsDead(target));
    T_EQ(rcs_plays, 1);
    rcs_done();
}

TEST(wc3_recipient_sound, fountain_loop_follows_the_resource_being_restored) {
    static UnitAbilities_t auras = { .abilList = "ACnr,ANre" };
    rcs_setup();
    edict_t *source = rcs_unit(FS_SLKKey("nfoh"), 0);
    edict_t *unit = rcs_unit(FS_SLKKey("Hpal"), 100);
    source->data.UnitAbilities = &auras;
    S_UpdateRegenerationAuraEffects(unit);
    T_NULL(rcs_loop(unit, RCS_WATER));
    unit->health.value = 120;
    S_UpdateRegenerationAuraEffects(unit);
    edict_t *loop = rcs_loop(unit, RCS_WATER);
    T_NOT_NULL(loop);
    if (loop) T_ASSERT(!(loop->s.flags & EF_SOUND_AMBIENT));
    unit->health.value = unit->health.max_value;
    S_UpdateRegenerationAuraEffects(unit);
    T_NULL(rcs_loop(unit, RCS_WATER));
    unit->mana.value = 10;
    S_UpdateRegenerationAuraEffects(unit);
    T_NOT_NULL(rcs_loop(unit, RCS_WATER));
    unit->s.origin2.x = 700;
    level.time += AURA_UPDATE_MS;
    S_UpdateRegenerationAuraEffects(unit);
    T_NULL(rcs_loop(unit, RCS_WATER));
    rcs_done();
}
#endif
