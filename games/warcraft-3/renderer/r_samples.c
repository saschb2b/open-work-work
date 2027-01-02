/*
 * r_samples.c - the pairs of pictures beside the Reforged settings: each kind of art as it is classic and as Reforged
 * has it, drawn from the player's own two installs (docs/games/warcraft-3/reforged-art.md#the-page-of-pairs).
 *
 * A pair does not depend on the settings, for a name's prefix says which file it means (common/reforged_files.h). The
 * models load when a page first shows them and are given back when the next map registers.
 */
#include "r_reforged.h"
#include "common/reforged_files.h"
#include "client/model_matrix.h"

#define SAMPLE_PLATE MAKE(color32_t, 0, 0, 0, 150) // behind a picture, so that it stands out from the page
#define SAMPLE_FOV 30.0f // degrees

/* A model is looked at from a third of a circle beside its front, a little from above. */
typedef struct {
    cstring_t model, skin;  /* its name, and the picture a map's tables put on it: a tree has none of its own */
    float distance, height; /* world units: from the eye to the point looked at, and how high that is */
    cstring_t picture;      /* instead of a model */
} sample_t;

static sample_t const samples[REFORGED_GROUPS] = {
    [REFORGED_ENVIRONMENT] = { "Doodads\\Terrain\\LordaeronTree\\LordaeronTree0.mdx",
                               "ReplaceableTextures\\LordaeronTree\\LordaeronSummerTree", 900, 155 },
    [REFORGED_UNITS] = { "Units\\Human\\Footman\\Footman.mdx", NULL, 235, 46 },
    [REFORGED_HEROES] = { "Units\\Human\\Arthas\\Arthas.mdx", NULL, 265, 52 },
    [REFORGED_BUILDINGS] = { "Buildings\\Human\\TownHall\\TownHall.mdx", NULL, 900, 135 },
    [REFORGED_ICONS] = { .picture = "ReplaceableTextures\\CommandButtons\\BTNFootman" },
    [REFORGED_EFFECTS] = { "Abilities\\Spells\\NightElf\\EntanglingRoots\\EntanglingRootsTarget.mdx", NULL, 240, 32 },
};
static model_t *sample_models[REFORGED_GROUPS * 2];

void R_ReleaseSamples(void) {
    FOR_LOOP(i, REFORGED_GROUPS * 2) R_ReleaseRegisteredModel(sample_models[i]), sample_models[i] = NULL;
}

/* A model's name has its ending; a picture is X.blp, and a surface's in Reforged X_Diffuse.dds. */
static void Sample_Name(uint32_t which, cstring_t name, cstring_t end, string_t out, uint32_t out_size) {
    snprintf(out, out_size, "%s%s%s", which & 1 ? BZ_REFORGED_PREFIX : BZ_CLASSIC_PREFIX, name, end);
}

static texture_t const *Sample_Texture(uint32_t which, cstring_t name, cstring_t reforged_end) {
    PATHSTR path;
    Sample_Name(which, name, which & 1 ? reforged_end : ".blp", path, sizeof(path));
    texture_t const *texture = R_LoadTexture(path);
    return texture == tr.texture[TEX_PLACEHOLDER] ? NULL : texture;
}

static model_t const *Sample_Model(uint32_t which) {
    PATHSTR name;
    if (!sample_models[which]) {
        Sample_Name(which, samples[which / 2].model, "", name, sizeof(name));
        sample_models[which] = R_LoadRegisteredModel(name);
    }
    return sample_models[which];
}

/* Without an install the name of a Reforged file gives the classic one, which would stand for both. */
static bool Sample_HasReforged(void) {
    model_t const *model = Sample_Model(REFORGED_UNITS * 2 + 1);
    return model && model->modeltype == ID_MDLX && model->mdx->version == MDX_VERSION_REFORGED;
}

static void Sample_DrawModel(uint32_t which, sample_t const *sample, rect_t const *screen) {
    rect_t const scene = R_UISceneRect();
    size2_t const window = R_GetWindowSize();
    renderEntity_t entity = {
        .model = Sample_Model(which), .scale = 1, .instance_id = (uintptr_t)&sample_models[which],
        .flags = RF_NO_SHADOW | RF_NO_FOGOFWAR | RF_PORTRAIT_LIGHTING,
        .skin = sample->skin ? Sample_Texture(which, sample->skin, "_Diffuse.dds") : NULL,
    };
    if (!entity.model || !entity.model->modeltype) return; /* no such file */
    R_SetEntityAnimFrame(entity.model, "Stand", &entity);
    viewDef_t view = {
        .viewport = { (screen->x - scene.x) / scene.w, 1 - (screen->y + screen->h - scene.y) / scene.h,
                      screen->w / scene.w, screen->h / scene.h },
        .num_entities = 1, .entities = &entity,
        .rdflags = RDF_NOWORLDMODEL | RDF_NOFRUSTUMCULL | RDF_NOFOG | RDF_ISOLATED_PARTICLES,
    };
    uiModel_t const camera = {
        .eye = { sample->distance * .8f, sample->distance * -.45f, sample->height + sample->distance * .4f },
        .target = { 0, 0, sample->height }, .scale = { 1, 1, 1 }, .fov = SAMPLE_FOV, .znear = 10, .zfar = 8000,
    };
    view.scissor = view.viewport;
    M_ModelMatrix(&camera, view.viewport.w * window.width / (view.viewport.h * window.height), &view.viewProjectionMatrix);
    view.lightMatrix = view.viewProjectionMatrix;
    Matrix4_identity(&view.textureMatrix);
    R_RenderFrame(&view);
}

static void Sample_DrawPicture(uint32_t which, sample_t const *sample, rect_t const *screen) {
    float const side = MIN(screen->w, screen->h);
    texture_t const *texture = Sample_Texture(which, sample->picture, ".blp");
    if (!texture) return;
    R_DrawImage(texture, &(rect_t){ screen->x + (screen->w - side) / 2, screen->y + (screen->h - side) / 2, side, side },
                NULL, COLOR32_WHITE);
}

void R_DrawSample(uint32_t which, rect_t const *screen) {
    if (which >= REFORGED_GROUPS * 2) return;
    sample_t const *sample = &samples[which / 2];
    R_DrawFill(screen, SAMPLE_PLATE);
    if (which & 1 && !Sample_HasReforged()) return;
    if (sample->model) Sample_DrawModel(which, sample, screen);
    else Sample_DrawPicture(which, sample, screen);
}
