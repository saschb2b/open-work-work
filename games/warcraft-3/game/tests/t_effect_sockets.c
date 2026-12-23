#ifdef BZ_TESTS
/*
 * t_effect_sockets.c - the point of a unit's model that an effect hangs on, as a script or the data names it, and an
 * effect's Death on its unit (#3133, #3134, #3135; units/effect_socket.c). What 1.29.2 shows was measured with
 * tools/parity/probes/input-effect-points.j, input-effect-words.j and input-effect-first.j. Which point of a model
 * answers a name is the renderer's part (tests/test_renderer_socket.c).
 */
#include "t_utils.h"
#include "units/effect_draw.h"

#define ESO_PULSE "TestUI\\Models\\anim_pulse.mdx" // fixture art that lasts and has no Death
#define ESO_DEATH "TestUI\\Models\\anim_projectile.mdx" // fixture art that lasts and has a Death
#define ESO_CODE MAKEFOURCC('B', 'e', 's', 'o') // rawcode of the pushed profile; no stock one

static edict_t *eso_unit(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 100, 200);
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 100;
    return unit;
}

/* The art's point is asked for with words, or not at all. */
static void eso_expect(edict_t const *art, cstring_t words) {
    T_NOT_NULL(art);
    if (!art) return;
    T_EQ(!!(art->s.flags & EF_NAMED_ATTACHMENT), words != NULL);
    if (words) T_EQ(art->s.name, G_NameConfigstring(words));
}

static edict_t *eso_art(void) {
    FILTER_EDICTS(ent, ent->inuse && (ent->unit_flags & UNIT_FLAG_SPECIAL_EFFECT)) return ent;
    return NULL;
}

/* What AddSpecialEffectTarget makes on widget, a JASS expression. */
static edict_t *eso_script(cstring_t widget, cstring_t name, cstring_t want) {
    char source[1024];
    reset_entities();
    setup_test_world();
    snprintf(source, sizeof(source),
        "function main takes nothing returns nothing\n"
        "  local effect e = AddSpecialEffectTarget(\"TestUI\\\\Models\\\\anim_pulse.mdx\", %s, \"%s\")\n"
        "  call BJassAssert(e %s null, \"handle\")\n"
        "endfunction\n", widget, name, want);
    T_ASSERT(run_test_jass(source));
    return eso_art();
}

/* A script's name is cut at blanks alone and a word counts by its first four letters in lower case, so the usual
 * "hand,left" is "hand". A first word 1.29.2 does not know asks for no point. */
TEST(wc3_effect_sockets, a_script_names_a_point_in_words_parted_by_blanks) {
    static struct { cstring_t name, words; } const cases[] = {
        { "origin", "Origin" },
        { "overhead", "Overhead" },
        { "hand left", "Hand Left" },
        { " hand  left ", "Hand Left" },
        { "hand, left", "Hand Left" },
        { "hand,left", "Hand" },
        { "left,hand", "Left" },
        { "HAND LEFT", "? ?" },
        { "nosuch", "?" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        edict_t const *art = eso_script("CreateUnit(Player(0), 'hfoo', 0, 0, 0)", cases[i].name, "!=");
        eso_expect(art, cases[i].words);
        if (art) T_ASSERT(art->s.model);
    }
}

TEST(wc3_effect_sockets, a_name_without_a_word_makes_no_effect) {
    T_NULL(eso_script("CreateUnit(Player(0), 'hfoo', 0, 0, 0)", "", "=="));
    T_NULL(eso_script("CreateUnit(Player(0), 'hfoo', 0, 0, 0)", "  ", "=="));
}

/* Items and destructables have points too, but 1.29.2 shows nothing on them. The script still gets its effect. */
TEST(wc3_effect_sockets, art_on_an_item_shows_nothing) {
    edict_t const *art = eso_script("CreateItem('ratf', 0, 0)", "overhead", "!=");
    eso_expect(art, NULL);
    if (art) T_EQ(art->s.model, 0);
}

TEST(wc3_effect_sockets, the_data_parts_its_words_with_commas) {
    static struct { cstring_t name, words; } const cases[] = {
        { "origin", "Origin" },
        { "hand,left", "Hand Left" },
        { "hand, left", "Hand Left" },
        { "sprite,first", "Sprite First" },
        { "nosuch", "Origin" },
        { "", "*" }, /* the model's first point (#3368); the art stood at the unit's own place */
        { NULL, NULL },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases))
        eso_expect(G_SpawnModelEffect(ESO_PULSE, NULL, eso_unit(), cases[i].name, false), cases[i].words);
}

/* The Demon Hunter's demon form has other hands than the Demon Hunter: "alternate" in its profile asks for those. */
TEST(wc3_effect_sockets, the_unit_type_adds_its_link_words) {
    static UnitProfile_t const demon = { .attachmentLinkProps = "alternate" };
    edict_t *unit = eso_unit(), *art;
    unit->data.UnitProfile = &demon;
    eso_expect(G_SpawnModelEffect(ESO_PULSE, NULL, unit, "hand,left", false), "Hand Left Alternate");
    eso_expect(G_SpawnModelEffect(ESO_PULSE, NULL, unit, "", false), "*");
    art = G_SpawnModelEffect(ESO_PULSE, NULL, unit, NULL, false);
    G_HangEffect(art, "chest", SOCKET_SCRIPT);
    eso_expect(art, "Chest Alternate");
}

/* Most callers name no point. Their art sat at the unit's own place whatever the data said. */
TEST(wc3_effect_sockets, the_datas_point_goes_before_the_callers) {
    edict_t *unit = eso_unit();
    T_ASSERT(G_TestPushAbilityConfig("[Beso]\nTargetart=" ESO_PULSE "\nTargetattach=hand,right\n"
                                     "Casterart=" ESO_PULSE "\nCasterattach=overhead\nSpecialart=" ESO_PULSE "\n"));
    eso_expect(G_SpawnAbilityEffectTarget(ESO_CODE, WC3_EFFECT_TARGET, 0, unit, NULL, true), "Hand Right");
    eso_expect(G_SpawnAbilityEffectTarget(ESO_CODE, WC3_EFFECT_TARGET, 0, unit, "chest", true), "Hand Right");
    eso_expect(G_SpawnAbilityEffectTarget(ESO_CODE, WC3_EFFECT_CASTER, 0, unit, NULL, true), "Overhead");
    eso_expect(G_SpawnAbilityEffectTarget(ESO_CODE, WC3_EFFECT_SPECIAL, 0, unit, "chest", true), "Chest");
    eso_expect(G_SpawnAbilityEffectTarget(ESO_CODE, WC3_EFFECT_SPECIAL, 0, unit, NULL, true), "*");
    G_TestPopAbilityConfig();
}

/* A net's Beng names no point: 1.29.2 has it on the first one of the model, a Footman's left foot (#3368). */
TEST(wc3_effect_sockets, a_buff_whose_data_names_no_point_takes_the_first_one) {
    edict_t *unit = eso_unit();
    T_ASSERT(G_TestPushAbilityConfig("[Beso]\nTargetart=" ESO_PULSE "\n"));
    unit_addtimedstatus(unit, "Beso", 1, 10.0f);
    uint32_t arts = 0;
    FILTER_EDICTS(art, art->inuse && art->status_effect_code == ESO_CODE) {
        eso_expect(art, "*");
        T_EQ(art->s.hover_value, unit->s.number + 1);
        arts++;
    }
    T_EQ(arts, 1);
    G_TestPopAbilityConfig();
}

/* Its art names no point either, but the well's mana gives the water its height: on a point it would lie at that one's. */
TEST(wc3_effect_sockets, the_water_of_a_moon_well_hangs_on_no_point) {
    static UnitAbilities_t const abilities = { .abilList = "Ambt" };
    slkTestData_t *rows = parse_slk_string("ID;PWXL;N;E\nB;X4;Y2;D0\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataD1\"\n"
        "C;Y2;X1;K\"Ambt\"\nC;X2;K\"Ambt\"\nC;X3;K1\nC;X4;K40\nE\n"), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *well = eso_unit(), *water;
    T_ASSERT(G_TestPushAbilityConfig("[Ambt]\nEffectart=" ESO_PULSE "\n"));
    well->data.UnitAbilities = &abilities;
    well->mana.value = 50, well->mana.max_value = 100;
    S_RunAbilityUpdates(well);
    water = eso_art();
    eso_expect(water, NULL);
    if (water) T_FEQ(water->s.origin.z, well->s.origin.z + 20, 0.001f);
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Bloodlust has one glow for each hand. 1.29.2 leaves out the glow of a hand the model lacks, where a single art takes
 * the nearest point. */
TEST(wc3_effect_sockets, each_of_several_arts_takes_its_own_point_only) {
    edict_t *unit = eso_unit();
    uint32_t left = 0, right = 0;
    T_ASSERT(G_TestPushAbilityConfig("[Beso]\nTargetart=" ESO_PULSE "\nTargetattachcount=2\n"
                                     "Targetattach=hand,left\nTargetattach1=hand,right\n"));
    T_NOT_NULL(G_SpawnStatusEffectTarget(ESO_CODE, unit, "origin"));
    FILTER_EDICTS(art, art->inuse && art->status_effect_code == ESO_CODE) {
        left += art->s.name == G_NameConfigstring("=Hand Left");
        right += art->s.name == G_NameConfigstring("=Hand Right");
    }
    T_EQ(left, 1);
    T_EQ(right, 1);
    G_TestPopAbilityConfig();
}

static void eso_frame(void) {
    level.time += FRAMETIME, level.framenum++;
    G_RunEntities();
}

static edict_t *eso_dying(edict_t *unit) {
    edict_t *art = G_SpawnModelEffect(ESO_DEATH, NULL, unit, "origin", false);
    G_DestroyEffect(art);
    T_ASSERT(art->inuse);
    return art;
}

/* A destroyed effect plays its Death on the unit and in the unit's size. It stayed where the unit was. */
TEST(wc3_effect_sockets, a_dying_effect_rides_its_unit) {
    edict_t *unit = eso_unit(), *art = eso_dying(unit);
    T_NULL(art->goalentity); /* no search takes it for living art */
    T_ASSERT(G_EffectWearer(art) == unit);
    unit->s.origin.x = 300, unit->s.scale = 2;
    eso_frame();
    T_ASSERT(art->inuse);
    T_FEQ(art->s.origin.x, 300, 0.001f);
    entityState_t state = art->s;
    globals.CustomizeEntity(0, art, &state);
    T_FEQ(state.scale, 2, 0.001f);
    T_EQ(state.hover_value, unit->s.number + 1);
    FOR_LOOP(i, 100) eso_frame();
    T_ASSERT(!art->inuse); /* and is over with its Death */
}

TEST(wc3_effect_sockets, a_dying_effect_stays_on_a_unit_that_dies_and_goes_with_one_that_is_removed) {
    edict_t *unit = eso_unit(), *art = eso_dying(unit);
    unit->health.value = 0, unit->svflags |= SVF_DEADMONSTER;
    eso_frame();
    T_ASSERT(art->inuse && globals.CanSeeEntity(0, art));
    unit->s.renderfx |= RF_HIDDEN;
    T_ASSERT(!globals.CanSeeEntity(0, art));
    unit->s.renderfx &= ~RF_HIDDEN;
    G_FreeEdict(unit);
    T_ASSERT(!globals.CanSeeEntity(0, art));
    eso_frame();
    T_ASSERT(!art->inuse);
}

/* A new unit in the removed one's place in the entity list does not inherit its art. */
TEST(wc3_effect_sockets, a_dying_effect_does_not_jump_to_the_next_unit) {
    edict_t *unit = eso_unit(), *art = eso_dying(unit);
    unit->spawn_time++;
    T_NULL(G_EffectWearer(art));
    eso_frame();
    T_ASSERT(!art->inuse);
}

static int eso_loaded_model(cstring_t name) { return strstr(name, "anim_projectile") ? 77 : 76; }

/* The numbers of models and names are the map's, made anew by a load: living and dying art find theirs by name. */
TEST(wc3_effect_sockets, a_load_gives_art_its_model_and_point_back) {
    cstring_t const file = Test_TempPath("wc3-effect-sockets.bin");
    edict_t *unit = eso_unit(), *art = G_SpawnModelEffect(ESO_DEATH, NULL, unit, "hand,left", false);
    edict_t *dying = eso_dying(unit);
    int (*const old_index)(cstring_t) = game_test_media.ModelIndex;
    eso_expect(art, "Hand Left");
    T_ASSERT(WriteGame(file));
    FOR_LOOP(i, CS_MAX_NAMES / ENT_NAMES_PER_CS) gi.configstring(CS_GENERAL + i, "");
    G_NameConfigstring("Footman"); /* the loaded map's first name takes the first number */
    game_test_media.ModelIndex = eso_loaded_model;
    T_ASSERT(ReadGame(file));
    game_test_media.ModelIndex = old_index;
    T_EQ(art->s.model, 77);
    eso_expect(art, "Hand Left");
    T_ASSERT(art->goalentity == unit);
    T_EQ(dying->s.model, 77);
    eso_expect(dying, "Origin");
    T_NULL(dying->goalentity);
    T_ASSERT(G_EffectWearer(dying) == unit);
    remove(file);
}
#endif
