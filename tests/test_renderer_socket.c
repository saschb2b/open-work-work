/* Which attachment point of a unit's model an effect's name means (games/warcraft-3/renderer/r_socket.c, #3135): the
 * art was drawn at the first point that began with the name, or else at the unit's own place. The expected points are
 * those of 1.29.2 in tools/parity/probes/input-effect-points.j, input-effect-words.j, input-effect-first.j and
 * input-effect-scale.j. Linked into test_renderer_model. */
#include "test.h"
#include "games/warcraft-3/renderer/r_socket.h"
#include "renderer/r_game.h"

#define TSO_POINTS 8 // attachment points a fixture model holds

/* A model with nothing but attachment points, the n-th of them n + 1 units above its origin. */
typedef struct {
    mdxAttachment_t points[TSO_POINTS];
    vec3_t pivots[TSO_POINTS];
    mdxModel_t mdx;
    model_t model;
} tsoModel_t;

static void tso_build(tsoModel_t *fix, cstring_t const *names) {
    memset(fix, 0, sizeof(*fix));
    for (uint32_t i = 0; names[i]; i++) {
        mdxAttachment_t *point = fix->points + i;
        point->node.node_id = i, point->node.parent_id = UINT32_MAX;
        snprintf(point->node.name, sizeof(point->node.name), "%s", names[i]);
        fix->pivots[i].z = (float)(i + 1);
        fix->mdx.nodes[i] = fix->mdx.node_list[i] = &point->node;
        fix->mdx.num_nodes = (int)i + 1;
        if (i) fix->points[i - 1].next = point;
    }
    fix->mdx.attachments = fix->mdx.num_nodes ? fix->points : NULL;
    fix->mdx.pivots = fix->pivots, fix->mdx.num_pivots = fix->mdx.num_nodes;
    fix->model = MAKE(model_t, .modeltype = ID_MDLX, .mdx = &fix->mdx);
}

static cstring_t const tso_foot[] = { "Foot Left Ref", "Hand Right Ref", "Hand Left Ref", "Head - Ref", "Chest Ref", "Origin Ref", "OverHead Ref", NULL };
static cstring_t const tso_rider[] = { "Head Mount - Ref", "Chest Mount Ref", "Chest Mount Left Ref", "Head - Ref", "Chest Ref", NULL };
static cstring_t const tso_farm[] = { "Overhead Ref", "Origin Ref", "Sprite First Ref", "Sprite Second Ref", NULL };
static cstring_t const tso_demon[] = { "Hand Right Ref", "Hand Left Ref", "Hand Right Alternate Ref", "Hand Left Alternate Ref", "Chest Aternate Ref", NULL };

typedef struct { cstring_t const *model; cstring_t asked, point; } tsoCase_t;

TEST(renderer_socket, a_name_finds_the_point_with_its_words_in_any_order) {
    static tsoCase_t const cases[] = {
        { tso_foot, "Hand", "Hand Right Ref" }, /* the first hand of the file; "hand,left" in a script means this too */
        { tso_foot, "Hand Left", "Hand Left Ref" },
        { tso_foot, "Left Hand", "Hand Left Ref" }, /* a Footman's left foot comes first and has only the one word */
        { tso_foot, "Left", "Foot Left Ref" },
        { tso_foot, "Head", "Head - Ref" }, /* not "OverHead Ref": words are compared, not text */
        { tso_foot, "Overhead", "OverHead Ref" },
        { tso_foot, "Chest Mount", "Chest Ref" }, /* a Footman has no mount, but his chest */
        { tso_foot, "Mount", NULL },
        { tso_foot, "?", NULL },
        { tso_foot, "Weapon Left", NULL }, /* the first word must be there */
        { tso_rider, "Chest", "Chest Ref" }, /* the rider's: the horse's comes before it and has a word nobody asked for */
        { tso_rider, "Chest Mount", "Chest Mount Ref" },
        { tso_rider, "Head", "Head - Ref" },
        { tso_rider, "Chest Left", "Chest Mount Left Ref" },
        { tso_farm, "Second", "Sprite Second Ref" },
        { tso_farm, "Sprite", "Sprite First Ref" },
        { tso_demon, "Hand Left", "Hand Left Ref" },
        { tso_demon, "Hand Left Alternate", "Hand Left Alternate Ref" }, /* what Metamorphosis adds to each name */
        { tso_demon, "Chest Alternate", "Chest Aternate Ref" }, /* misspelt in the data: it counts as "Chest" */
        { tso_foot, "=Hand Left", "Hand Left Ref" },
        { tso_foot, "=Hand", NULL }, /* one of several arts of a buff takes no point with more words */
        { tso_foot, "=Chest Mount", NULL }, /* nor one with fewer */
        { tso_foot, "", NULL },
        { tso_foot, "*", "Foot Left Ref" }, /* art whose data names no point: the first of the file (#3368) */
        { tso_rider, "*", "Head Mount - Ref" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        tsoModel_t fix;
        tso_build(&fix, cases[i].model);
        mdxAttachment_t const *found = MDLX_FindSocket(&fix.mdx, cases[i].asked);
        T_STREQ(found ? found->node.name : "none", cases[i].point ? cases[i].point : "none");
        /* The words of the points are kept from the first search on. */
        T_ASSERT(MDLX_FindSocket(&fix.mdx, cases[i].asked) == found);
    }
}

/* A parent and the art on it, looked at by the pass that every view starts with. */
static bool tso_hidden(tsoModel_t const *fix, uint32_t parent_flags, cstring_t asked, float *height) {
    struct render_globals saved = tr;
    renderEntity_t scene[2] = {
        { .model = &fix->model, .number = 5, .scale = 1.0f, .flags = parent_flags },
        { .number = 6, .scale = 1.0f, .origin.z = 90.0f, .attachment_entity = 5, .attachment_name = asked },
    };
    mat4_t matrix = { 0 };
    tr.viewDef = MAKE(viewDef_t, .entities = scene, .num_entities = 2, .time = 7001);
    R_HideUnplacedArt(&tr.viewDef);
    T_ASSERT(!(scene[0].flags & RF_HIDDEN));
    if (R_W3ResolveAttachmentMatrix(&scene[1], &matrix) && height) *height = matrix.v[14];
    tr = saved;
    return scene[1].flags & RF_HIDDEN;
}

TEST(renderer_socket, art_without_a_point_shows_only_on_a_building) {
    static cstring_t const bare[] = { NULL };
    tsoModel_t foot, farm, none;
    float height = 0;
    tso_build(&foot, tso_foot);
    tso_build(&farm, tso_farm);
    tso_build(&none, bare);
    T_ASSERT(!tso_hidden(&foot, 0, "Hand Left", &height));
    T_FEQ(height, 3.0f, 0.001f);
    T_ASSERT(tso_hidden(&foot, 0, "Mount", NULL));
    T_ASSERT(tso_hidden(&farm, 0, "Weapon", NULL));
    T_ASSERT(!tso_hidden(&farm, RF_BUILDING, "Weapon", &height)); /* the first point of the file, whatever it is */
    T_FEQ(height, 1.0f, 0.001f);
    T_ASSERT(!tso_hidden(&farm, RF_BUILDING, "Sprite Second", &height));
    T_FEQ(height, 4.0f, 0.001f);
    T_ASSERT(tso_hidden(&farm, RF_BUILDING, "=Sprite Third", NULL)); /* a fire more than the building has places for */
    T_ASSERT(tso_hidden(&none, RF_BUILDING, "Origin", NULL));
}

/* A net and a heal's glow name no point (#3368). On a model without any they stay where the game put them. */
TEST(renderer_socket, art_that_names_no_point_hangs_on_the_first) {
    static cstring_t const bare[] = { NULL };
    tsoModel_t foot, none;
    float height = -1;
    tso_build(&foot, tso_foot);
    tso_build(&none, bare);
    T_ASSERT(!tso_hidden(&foot, 0, "*", &height));
    T_FEQ(height, 1.0f, 0.001f);
    T_ASSERT(!tso_hidden(&foot, RF_BUILDING, "*", NULL));
    height = -1;
    T_ASSERT(!tso_hidden(&none, 0, "*", &height));
    T_FEQ(height, -1.0f, 0.001f); /* no matrix: the art's own origin counts */
}

/* A hand that the animation takes away with the flesh takes the art along; it dropped to the corpse's own place. */
TEST(renderer_socket, art_goes_with_a_point_that_the_animation_hides) {
    uint8_t bytes[sizeof(mdxKeyTrack_t) + sizeof(int) + sizeof(float)] = { 0 };
    mdxKeyTrack_t *seen = (mdxKeyTrack_t *)bytes;
    mdxSequence_t bones = { .interval = { 0, 1000 } };
    tsoModel_t foot;
    tso_build(&foot, tso_foot);
    *seen = (mdxKeyTrack_t){ .keyframeCount = 1, .datatype = TDATA_FLOAT1, .globalSeqId = UINT32_MAX };
    foot.mdx.sequences = &bones, foot.mdx.num_sequences = 1;
    foot.points[2].Visibility = seen;
    T_ASSERT(tso_hidden(&foot, 0, "Hand Left", NULL));
    T_ASSERT(!tso_hidden(&foot, 0, "Hand Right", NULL));
    *(float *)((mdxKeyFrame_t *)seen->values)->data = 1.0f;
    T_ASSERT(!tso_hidden(&foot, 0, "Hand Left", NULL));
}

/* A unit in fog is not in the scene: its art keeps the place the game gave it. */
TEST(renderer_socket, art_whose_unit_is_not_in_the_scene_is_left_alone) {
    struct render_globals saved = tr;
    renderEntity_t art = { .number = 6, .attachment_entity = 5, .attachment_name = "Mount" };
    mat4_t matrix;
    tr.viewDef = MAKE(viewDef_t, .entities = &art, .num_entities = 1, .time = 7002);
    R_HideUnplacedArt(&tr.viewDef);
    T_ASSERT(!(art.flags & RF_HIDDEN));
    T_ASSERT(!R_W3ResolveAttachmentMatrix(&art, &matrix));
    tr = saved;
}
