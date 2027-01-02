/*
 * r_art.c - pictures of a Reforged install in place of classic ones (fs_reforged, common/reforged_files.h).
 *
 * Where a classic picture is X.blp, Reforged has X_Diffuse with X_Normal (slope x and y), X_ORM (occlusion, roughness,
 * metal, team colour) and, for what glows, X_Emissive.
 */
#include "r_local.h"
#include "r_async.h"
#include "r_shader.h"
#include "common/reforged_files.h"

cstring_t R_TextureName(texture_t const *texture);

static uint32_t r_reforged_groups;

bool R_ReforgedArt(void) { return r_reforged_groups != 0; }
bool R_ReforgedGroup(reforgedGroup_t group) { return r_reforged_groups >> group & 1; }

/* r_reforged_groups says what of the install is to be drawn, 0 when it does not open (Reforged_Apply). Names that stand for other files
 * with the setting changed are forgotten on the side that redirects them, so a load finds the right one. */
bool R_TakeArtSetting(void) {
    uint32_t const groups = ri.CvarString ? (uint32_t)atoi(ri.CvarString("r_reforged_groups", "0")) : 0;
    if (groups == r_reforged_groups) return false;
    r_reforged_groups = UINT32_MAX;
    R_ForgetArt(), R_ForgetModels();
    r_reforged_groups = groups;
    return true;
}

/* Quiet when there is no such file: most names have no emissive map. */
static texture_t *R_LoadMap(cstring_t stem, int length, cstring_t map) {
    PATHSTR path;
    assetCandidates_t candidates;
    decodedTexture_t decoded;
    snprintf(path, sizeof(path), BZ_REFORGED_PREFIX "%.*s_%s.dds", length, stem, map);
    R_AssetCandidates(path, &candidates);
    R_DecodeTextureCandidates(&candidates, path, &decoded);
    if (!decoded.found) {
        R_FreeDecodedTexture(&decoded);
        return NULL;
    }
    return R_CommitDecodedTexture(path, &candidates, &decoded);
}

static texture_t *R_LoadMapped(cstring_t name) {
    cstring_t const dot = strrchr(name, '.');
    int const length = dot ? (int)(dot - name) : (int)strlen(name);
    texture_t *texture = R_LoadMap(name, length, "Diffuse");
    if (!texture || texture->art) return texture;
    texture->normals = R_LoadMap(name, length, "Normal");
    texture->orm = R_LoadMap(name, length, "ORM");
    texture->emissive = R_LoadMap(name, length, "Emissive");
    texture->art = texture;
    return texture;
}

texture_t *R_LoadArt(cstring_t name) {
    texture_t *texture = R_ReforgedGroup(REFORGED_ENVIRONMENT) ? R_LoadMapped(name) : NULL;
    return texture ? texture : R_LoadTexture(name);
}

/* A picture Reforged keeps under the classic name, without maps: water, selection circles. */
texture_t *R_LoadPlainArt(cstring_t name, reforgedGroup_t group) {
    PATHSTR path;
    if (!R_ReforgedGroup(group) || snprintf(path, sizeof(path), BZ_REFORGED_PREFIX "%s", name) >= (int)sizeof(path))
        return R_LoadTexture(name);
    return R_LoadTexture(path);
}

/* The frames of a tileset's water, <stem>00.blp and on. Reforged's for the Barrens are one flat colour: it draws the
 * waves of every water from one normal map beside the frames, <stem>_Normal. */
void R_LoadWaterArt(cstring_t stem, texture_t const **frames, uint32_t count) {
    texture_t *waves = R_ReforgedGroup(REFORGED_ENVIRONMENT) ? R_LoadMap(stem, (int)strlen(stem), "Normal") : NULL;
    FOR_LOOP(i, count) {
        PATHSTR path;
        snprintf(path, sizeof(path), "%s%02u.blp", stem, i);
        texture_t *frame = R_LoadPlainArt(path, REFORGED_ENVIRONMENT);
        if (!frame || frame == tr.texture[TEX_PLACEHOLDER]) fprintf(stderr, "Renderer: failed to load water frame %s\n", path);
        else if (waves) frame->normals = waves;
        frames[i] = frame;
    }
}

texture_t const *R_ArtOf(texture_t const *texture) {
    if (!R_ReforgedArt() || texture->art) return texture->art ? texture->art : texture;
    cstring_t name = R_TextureName(texture);
    /* A tileset's picture is named by its archive, "L.mpq\\...". */
    if (name && name[0] && !strncasecmp(name + 1, ".mpq", 4) && name[5]) name += 6;
    texture_t const *art = name ? R_LoadMapped(name) : NULL;
    ((texture_t *)texture)->art = art ? art : texture;
    return texture->art;
}

void R_BindSurface(texture_t const *texture, surfaceKind_t kind) {
    bool const mapped = texture && texture->orm && texture->normals && kind != SURFACE_WATER;
    bool const waves = texture && texture->normals && kind == SURFACE_WATER;
    tr.shader_default.state.surface = mapped ? SURFACE_MAPPED : waves ? SURFACE_WAVES : kind;
    if (waves) {
        tr.shader_default.state.waveTime = (float)(tr.viewDef.time % (BZ_WAVE_PERIOD * 1000)) / 1000.0f;
        R_BindTexture(texture->normals, BZ_NORMAL_UNIT);
    }
    if (mapped) {
        R_BindTexture(texture->orm, BZ_ORM_UNIT);
        tr.shader_default.state.occlusion = R_MapOcclusion(texture->orm);
        R_BindTexture(texture->normals, BZ_NORMAL_UNIT);
    }
    R_BindTexture(texture, 0);
}
