#ifdef BZ_TESTS

/* Which of a clip's numbered variants plays (#3228, #2977). 1.29.2 draws one with the weight 1 / 2^rarity for every request
 * and at every loop's end (0xcc81d0, 0x966c10, 0x983940; filmed by tools/parity/probes/input-clip-variants.j and -2.j): idle
 * Footmen look about, two swings of a fight differ, a geyser bursts. RARITY_RARE and RARITY_FREQUENT leave the rarest and the
 * likeliest ones. Ours drew a walk alone, each variant as likely as the next, and repeated the first of all others. */

#include "t_utils.h"
#include "../core/g_model.h"
#include "../core/g_state_hash.h"
#include "../units/script_clip.h"

#define CVA_DRAWS 13000u // draws; 1000 for each part of the weights 8, 4 and 1 of the three stands
#define CVA_NEAR 150     // draws; four standard deviations of the likeliest stand's count
#define CVA_LEN 300u     // milliseconds; the shortest clip, three ticks

void attack_melee(edict_t *self); /* s_attack.c */

/* The commonest stand is not the first, as in a grave's model, and "Stand  Alternate - 2" has the two spaces of a Naga's. */
enum { CVA_LOOK, CVA_STAND, CVA_RARE, CVA_READY, CVA_ALT, CVA_ALT2, CVA_WALK, CVA_WALK2, CVA_ATTACK, CVA_ATTACK2, CVA_COUNT };
static testSeq_t const cva_seqs[CVA_COUNT] = {
    { "Stand - 1", 0, 500, false, 1 },
    { "Stand - 2", 1000, 1300, false, 0 },
    { "Stand 3", 2000, 2400, false, 3 },
    { "Stand Ready", 3000, 3300, false, -3 },
    { "Stand Alternate - 1", 4000, 4300, false, 0 },
    { "Stand  Alternate - 2", 5000, 5300, false, 0 },
    { "Walk", 6000, 6300, false, 0 },
    { "Walk 2", 7000, 7300, false, 0 },
    { "Attack - 1", 8000, 8900, true, 0 },
    { "Attack - 2", 9000, 9900, true, 0 },
};

/* Player 0's only unit, standing in the commonest stand. */
static edict_t *cva_unit(void) {
    static UnitProfile_t profile;
    static UnitBalance_t balance = { .speed = 270, .buildTime = 60 };
    edict_t *unit;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_SeedRandom(1);
    unit = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 512, 512);
    unit->data.UnitProfile = &profile; unit->data.UnitBalance = &balance;
    unit->s.player = 0; unit->animation_speed = 1; unit->unitinfo.MoveSpeed = 270;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->s.model = test_register_model("clip_variants", cva_seqs, CVA_COUNT);
    G_ResetUnitAnimationProperties(unit);
    unit->animation = NULL;
    unit_stand(unit);
    unit->animation = G_ModelAnimation(unit->s.model, CVA_STAND);
    unit->s.frame = unit->animation->interval[0];
    return unit;
}

static void cva_script(cstring_t calls) {
    char script[1024];
    snprintf(script, sizeof(script), "function main takes nothing returns nothing\n local group g = CreateGroup()\n"
             " local unit u\n call GroupEnumUnitsOfPlayer(g, Player(0), null)\n set u = FirstOfGroup(g)\n"
             " call DestroyGroup(g)\n%s\nendfunction\n", calls);
    T_ASSERT(run_test_jass(script));
}

static uint32_t cva_shown(edict_t const *ent) {
    FOR_LOOP(i, CVA_COUNT) if (ent->s.frame >= cva_seqs[i].start && ent->s.frame < cva_seqs[i].end) return i;
    return CVA_COUNT;
}

/* The clips seen in `ticks`, as bits. Every one starts at its first frame and runs to its end before the next. */
static uint32_t cva_seen(edict_t *ent, uint32_t ticks) {
    uint32_t seen = 1u << cva_shown(ent);
    FOR_LOOP(i, ticks) {
        uint32_t const before = cva_shown(ent), left = cva_seqs[before].end - ent->s.frame;
        level.time += FRAMETIME, level.framenum++;
        ent->think(ent);
        T_STREQ(ent->animation->name, cva_seqs[cva_shown(ent)].name);
        if (cva_shown(ent) != before) T_ASSERT(left <= FRAMETIME && ent->s.frame == cva_seqs[cva_shown(ent)].start);
        seen |= 1u << cva_shown(ent);
    }
    return seen;
}

TEST(wc3_clip_variants, a_step_of_rarity_halves_the_chance) {
    edict_t *unit = cva_unit();
    uint64_t const random = G_RandomState();
    uint32_t drawn[CVA_COUNT] = { 0 };
    animation_t const *first = G_ModelAnimation(unit->s.model, CVA_LOOK);
    FOR_LOOP(i, CVA_DRAWS) {
        level.time += FRAMETIME;
        drawn[G_DrawVariant(unit, first, CLIP_ANY) - first]++;
        T_ASSERT(G_DrawVariant(unit, first, CLIP_RARE) == first + CVA_RARE);
        T_ASSERT(G_DrawVariant(unit, first, CLIP_FREQUENT) == first + CVA_STAND);
        T_ASSERT(G_DrawVariant(unit, first, CLIP_FIRST) == first);
    }
    T_ASSERT(abs((int)drawn[CVA_LOOK] - 4000) < CVA_NEAR);
    T_ASSERT(abs((int)drawn[CVA_STAND] - 8000) < CVA_NEAR);
    T_ASSERT(abs((int)drawn[CVA_RARE] - 1000) < CVA_NEAR);
    T_ASSERT(G_RandomState() == random); /* a script's GetRandomInt is not moved */
    reset_entities();
}

/* Two units of one moment draw apart, and a clip that is not the model's has no variants. */
TEST(wc3_clip_variants, units_of_one_moment_draw_apart) {
    edict_t *unit = cva_unit();
    animation_t const *first = G_ModelAnimation(unit->s.model, CVA_LOOK), other = { .name = "Stand - 1", .interval = { 0, 500 } };
    uint32_t seen = 0;
    FOR_LOOP(i, 64) {
        edict_t *next = g_edicts + 100 + i;
        next->s.model = unit->s.model;
        seen |= 1u << (G_DrawVariant(next, first, CLIP_ANY) - first);
        next->s.model = 0;
    }
    T_EQ(seen, 1u << CVA_LOOK | 1u << CVA_STAND | 1u << CVA_RARE);
    T_ASSERT(G_DrawVariant(unit, &other, CLIP_RARE) == &other);
    T_NULL(G_DrawVariant(unit, NULL, CLIP_ANY));
    reset_entities();
}

TEST(wc3_clip_variants, an_idle_unit_draws_its_next_stand_at_each_loops_end) {
    edict_t *unit = cva_unit();
    T_EQ(cva_seen(unit, 400), 1u << CVA_LOOK | 1u << CVA_STAND | 1u << CVA_RARE);
    G_AddUnitAnimationProperties(unit, "alternate", true);
    unit->think(unit);
    T_EQ(cva_seen(unit, 100), 1u << CVA_ALT | 1u << CVA_ALT2);
    reset_entities();
}

/* Most moves ask for their clip on every tick, and an order given again asks for the walk that runs. */
TEST(wc3_clip_variants, a_request_repeated_keeps_the_variant_that_plays) {
    static struct { cstring_t request; uint32_t plays; } const rows[] = {
        { "stand", CVA_RARE }, { "walk", CVA_WALK2 }, { "attack", CVA_ATTACK2 }, { "stand ready", CVA_READY },
    };
    edict_t *unit = cva_unit();
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        animation_t const *plays = unit->animation = G_ModelAnimation(unit->s.model, rows[i].plays);
        FOR_LOOP(tick, 64) {
            level.time += FRAMETIME;
            G_SetUnitAnimation(unit, rows[i].request);
            T_ASSERT(unit->animation == plays);
        }
    }
    G_SetUnitAnimation(unit, "stand"); /* no variant of "Stand Ready" */
    T_ASSERT(cva_shown(unit) != CVA_READY && G_AnimationHasPrimary(unit->animation, "stand"));
    unit->s.model = test_register_model("clip_variants_2", cva_seqs, CVA_COUNT);
    G_SetUnitAnimation(unit, "stand"); /* and the last model's clip is not this one's */
    T_ASSERT(unit->animation >= G_ModelAnimation(unit->s.model, 0));
    T_ASSERT(unit->animation <= G_ModelAnimation(unit->s.model, CVA_RARE));
    reset_entities();
}

TEST(wc3_clip_variants, each_swing_draws_one_of_the_attacks) {
    edict_t *unit = cva_unit(), *victim = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 560, 512);
    uint32_t seen = 0;
    unit->goalentity = victim;
    FOR_LOOP(i, 32) {
        level.time += FRAMETIME;
        attack_melee(unit);
        T_ASSERT(unit->s.frame == unit->animation->interval[0]);
        seen |= 1u << cva_shown(unit);
        unit->s.frame += 400; /* the next one comes before this one's clip ends */
    }
    T_EQ(seen, 1u << CVA_ATTACK | 1u << CVA_ATTACK2);
    reset_entities();
}

TEST(wc3_clip_variants, a_script_may_ask_for_the_rarest_or_the_likeliest_ones) {
    static struct { cstring_t call; uint32_t seen; } const rows[] = {
        { "call SetUnitAnimation(u, \"stand\")", 1u << CVA_LOOK | 1u << CVA_STAND | 1u << CVA_RARE },
        { "call SetUnitAnimationWithRarity(u, \"stand\", ConvertRarityControl(0))", 1u << CVA_STAND },
        { "call SetUnitAnimationWithRarity(u, \"stand\", ConvertRarityControl(1))", 1u << CVA_RARE },
        { "call SetUnitAnimationByIndex(u, 0)", 1u << CVA_LOOK },
        { "call QueueUnitAnimation(u, \"stand alternate\")", 1u << CVA_ALT | 1u << CVA_ALT2 },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *unit = cva_unit();
        cva_script(rows[i].call);
        while (unit->queued_animation && *unit->queued_animation) level.time += FRAMETIME, unit->think(unit);
        T_EQ(cva_seen(unit, 400), rows[i].seen);
    }
    reset_entities();
}

/* A doodad placed on the map draws its stands. SetDoodadAnimation draws with animRandom alone. */
TEST(wc3_clip_variants, a_doodad_draws_its_stands_and_keeps_the_first_without_anim_random) {
    static char const *slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"numVar\"\n"
        "C;Y2;X1;K\"ASv0\"\n"
        "C;Y2;X2;K\"Buildings\\Other\\ElvenFishVillageBuilding0\\ElvenFishVillageBuilding0\"\n"
        "C;Y2;X3;K1\nE\n";
    slkTestData_t *rows = parse_slk_string(slk), *saved = G_SetSLKRows("Doodads", rows);
    box2_t const area = { .min = { -1, -1 }, .max = { 1, 1 } };
    edict_t *ent = G_Spawn();
    ent->class_id = MAKEFOURCC('A', 'S', 'v', '0');
    SP_CallSpawn(ent); /* same path as a war3map.doo placement */
    T_EQ(G_ClipDraw(ent->animation_request), CLIP_ANY);
    ent->s.model = test_register_model("clip_variants", cva_seqs, CVA_COUNT);
    ent->animation = G_ModelAnimation(ent->s.model, CVA_LOOK), ent->s.frame = 0;
    T_EQ(cva_seen(ent, 400), 1u << CVA_LOOK | 1u << CVA_STAND | 1u << CVA_RARE);
    T_EQ(G_SetDoodadAnimationRect(&area, ent->class_id, "stand", false), 1);
    T_EQ(cva_seen(ent, 400), 1u << CVA_LOOK);
    T_EQ(G_SetDoodadAnimationRect(&area, ent->class_id, "stand", true), 1);
    T_EQ(cva_seen(ent, 400), 1u << CVA_LOOK | 1u << CVA_STAND | 1u << CVA_RARE);
    G_FreeEdict(ent);
    G_SetSLKRows("Doodads", saved); free_slk_rows(rows);
}

/* The clip's pointer is not saved: the request gives its variants and the frame the one that played. */
TEST(wc3_clip_variants, a_save_keeps_the_variant_that_plays_and_the_draw) {
    static struct { cstring_t call; uint32_t plays, seen; } const rows[] = {
        { "", CVA_LOOK, 1u << CVA_LOOK | 1u << CVA_STAND | 1u << CVA_RARE },
        { "call SetUnitAnimation(u, \"stand alternate\")", CVA_ALT2, 1u << CVA_ALT | 1u << CVA_ALT2 },
        { "call SetUnitAnimationWithRarity(u, \"stand\", ConvertRarityControl(1))", CVA_RARE, 1u << CVA_RARE },
        { "call SetUnitAnimationByIndex(u, 1)", CVA_STAND, 1u << CVA_STAND },
    };
    cstring_t const file = Test_TempPath("clip-variants.bin");
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *unit = cva_unit();
        long const index = unit - g_edicts;
        cva_script(rows[i].call);
        unit->animation = G_ModelAnimation(unit->s.model, rows[i].plays);
        unit->s.frame = cva_seqs[rows[i].plays].start + FRAMETIME;
        T_ASSERT(WriteGame(file));
        unit->animation = NULL, unit->s.frame = 0;
        T_ASSERT(ReadGame(file));
        unit = g_edicts + index;
        T_ASSERT(unit->animation == G_ModelAnimation(unit->s.model, rows[i].plays));
        T_EQ(unit->s.frame, cva_seqs[rows[i].plays].start + FRAMETIME);
        T_EQ(cva_seen(unit, 400), rows[i].seen);
    }
    remove(file);
    reset_entities();
}

#endif
