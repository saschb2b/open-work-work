#ifdef BZ_TESTS
#include "t_utils.h"

/* Which units have a shadow in 1.29.2 (tools/parity/probes/input-no-shadow.j, #3049). */

enum { US_NONE, US_UNIT, US_HOUSE }; /* image indices of the two shadow textures there are */

static bool us_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    (void)io;
    return mode == GAME_ASSET_PROBE && (!strcmp(path, "ReplaceableTextures\\Shadows\\Shadow.blp") ||
                                        !strcmp(path, "ReplaceableTextures\\Shadows\\ShadowHouse.blp"));
}

static int us_image(cstring_t path) { return strstr(path, "ShadowHouse") ? US_HOUSE : US_UNIT; }

typedef struct {
    struct game_import gi;
    gameTestMedia_t media;
} usWorld_t;

static usWorld_t us_begin(void) {
    usWorld_t const old = { gi, game_test_media };
    reset_entities();
    setup_test_world();
    gi.AccessAsset = us_access;
    game_test_media.ImageIndex = us_image;
    return old;
}

static void us_end(usWorld_t old) {
    gi = old.gi, game_test_media = old.media;
    reset_entities();
}

/* Footmen and Farms with one edited field each. Ours gave every one of them the standard Shadow. */
TEST(wc3_unit_shadow, a_unit_without_a_shadow_in_its_data_has_none) {
    static struct { bool building; UnitUI_t ui; uint32_t want; } const cases[] = {
        { false, { .unitShadowTexture = "Shadow", .shadowWidth = 140, .shadowHeight = 140 }, US_UNIT },
        { false, { .unitShadowTexture = "Shadow.blp", .shadowWidth = 140, .shadowHeight = 140 }, US_UNIT },
        { false, { .unitShadowTexture = "_", .shadowWidth = 140, .shadowHeight = 140 }, US_NONE },
        { false, { .unitShadowTexture = "", .shadowWidth = 140, .shadowHeight = 140 }, US_NONE },
        { false, { .unitShadowTexture = NULL, .shadowWidth = 140, .shadowHeight = 140 }, US_NONE },
        { false, { .unitShadowTexture = "NoSuchShadow", .shadowWidth = 140, .shadowHeight = 140 }, US_NONE },
        { false, { .unitShadowTexture = "Shadow", .shadowHeight = 140 }, US_NONE },
        { false, { .unitShadowTexture = "Shadow", .shadowWidth = 140 }, US_NONE },
        { true, { .buildingShadowTexture = "ShadowHouse" }, US_HOUSE },
        { true, { .buildingShadowTexture = "_" }, US_NONE },
        { true, { .buildingShadowTexture = "NoSuchShadow" }, US_NONE },
        /* the Forgotten One, a building */
        { true, { .buildingShadowTexture = "_", .unitShadowTexture = "Shadow", .shadowWidth = 140, .shadowHeight = 140 }, US_NONE },
        { true, { .buildingShadowTexture = "ShadowHouse", .unitShadowTexture = "Shadow", .shadowWidth = 300, .shadowHeight = 300 }, US_HOUSE },
    };
    usWorld_t const old = us_begin();
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 64);
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        unit->data.UnitUI = &cases[i].ui;
        unit->s.shadow = 99, unit->s.shadow_rect = 99; /* those of the form it had before, as the Crypt Fiend above ground */
        M_SetShadow(unit, cases[i].building);
        T_EQ(unit->s.shadow, cases[i].want);
        T_EQ(unit->s.shadow_rect != 0, cases[i].want == US_UNIT);
    }
    us_end(old);
}

/* An Ancient Protector took its round shadow within 0.4 s of "unroot" and the building's again as its rooting started. */
TEST(wc3_unit_shadow, an_ancient_takes_its_next_forms_shadow_as_the_morph_starts) {
    static UnitUI_t const ui = { .buildingShadowTexture = "ShadowHouse", .unitShadowTexture = "Shadow",
                                 .shadowWidth = 300, .shadowHeight = 300 };
    static UnitAbilities_t const abilities = { .abilList = "Aroo" };
    usWorld_t const old = us_begin();
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64, 64);
    unit->data.UnitUI = &ui;
    unit->data.UnitAbilities = &abilities;
    unit->s.player = 0;
    unit->stand = unit_stand;
    G_AddAncientRoot(unit);
    G_GetAncientRoot(unit)->mode = ANCIENT_ROOTED;
    M_SetShadow(unit, true);
    S_AncientBeginMorph(unit, false);
    T_EQ(unit->s.shadow, US_UNIT);
    T_ASSERT(unit->s.shadow_rect);
    G_GetAncientRoot(unit)->mode = ANCIENT_UPROOTED;
    S_AncientBeginMorph(unit, true);
    T_EQ(unit->s.shadow, US_HOUSE);
    T_EQ(unit->s.shadow_rect, 0);
    unit_stand(unit); /* leaves the rooting unfinished: it is a walker still */
    T_EQ(G_GetAncientRoot(unit)->mode, ANCIENT_UPROOTED);
    T_EQ(unit->s.shadow, US_UNIT);
    us_end(old);
}
#endif
