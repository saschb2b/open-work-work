/*
 * r_game_async.c — Warcraft III two-stage (worker CPU decode -> main-thread GL upload)
 * MDX model loader (#2308). Keeps all MDLX format details inside the game renderer.
 */
#include "renderer/r_local.h"
#include "renderer/r_async.h"
#include "renderer/r_game.h"
#include "mdx/r_mdx.h"
#include "r_model_file.h"
#include <stdlib.h>

typedef struct {
    assetCandidates_t candidates;
    decodedTexture_t dec;
    bool active;
} wc3DecodedModelTex_t;

struct decodedModel_s {
    mdxModel_t *mdx;
    mdxGeometryPack_t geom;
    wc3DecodedModelTex_t *textures;
    uint32_t num_textures;
    PATHSTR resolved_path;
};

/* Reads one candidate path by the rule of R_LoadModel (r_model_file.h). */
static void *W3_ReadModelCandidate(cstring_t candidate, uint32_t *out_size, bool *out_bad_format, char bad_tag[4]) {
    void *buffer = NULL;
    int const fileSize = R_W3ReadArtFile(candidate, &buffer);

    if (fileSize < 0 || !buffer) return NULL;
    if (R_W3IsMdx(buffer, fileSize)) {
        *out_size = (uint32_t)fileSize;
        return buffer;
    }
    if (out_bad_format) *out_bad_format = true;
    if (bad_tag) memcpy(bad_tag, buffer, MIN((size_t)fileSize, 4u));
    ri.FS_FreeFile(buffer);
    return NULL;
}

/* Worker-thread pure-CPU model decode: reads MDLX, parses blocks, packs vertices/UVs, and decodes all
 * uncached textures (BLP1/STB/PCX) without calling OpenGL or mutating main-thread renderer state. */
decodedModel_t *R_DecodeModel(cstring_t modelFilename, assetScopeSnapshot_t const *scope, bool optional) {
    assetCandidates_t candidates;
    void *buffer = NULL;
    uint32_t fileSize = 0;
    PATHSTR winner = { 0 };
    bool bad_format = false;
    char bad_tag[4] = { 0 };

    (void)optional;
    if (!modelFilename || !*modelFilename) return NULL;
    R_AssetCandidatesFromScope(modelFilename, scope, &candidates);
    FOR_LOOP(i, candidates.count) {
        buffer = W3_ReadModelCandidate(candidates.path[i], &fileSize, &bad_format, bad_tag);
        if (buffer) {
            snprintf(winner, sizeof(winner), "%s", candidates.path[i]);
            break;
        }
        if (bad_format) {
            fprintf(stderr, "Unknown model format %.4s in file %s\n", bad_tag, candidates.path[i]);
            return NULL;
        }
    }
    if (!buffer) return NULL;

    mdxModel_t *mdx = R_ParseModelMDLX_CPU(buffer, fileSize);
    ri.FS_FreeFile(buffer);
    if (!mdx) return NULL;
    R_NameModelTextures(mdx, winner);
    R_W3RetimeStandIn(winner, mdx);

    decodedModel_t *dec = calloc(1, sizeof(*dec));
    if (!dec) {
        MDLX_FreeParsedCPU(mdx);
        ri.MemFree(mdx);
        return NULL;
    }
    dec->mdx = mdx;
    snprintf(dec->resolved_path, sizeof(dec->resolved_path), "%s", winner);
    MDX_PackBuffersCPU(mdx, &dec->geom);

    if (mdx->num_textures > 0 && mdx->textures) {
        dec->num_textures = (uint32_t)mdx->num_textures;
        dec->textures = calloc(dec->num_textures, sizeof(*dec->textures));
        if (dec->textures) {
            FOR_LOOP(i, dec->num_textures) {
                cstring_t tpath = mdx->textures[i].path;
                bool dup = false;
                if (!tpath[0]) continue;
                FOR_LOOP(j, i) {
                    if (mdx->textures[j].path[0] && !strcasecmp(mdx->textures[j].path, tpath)) {
                        dup = true;
                        break;
                    }
                }
                if (dup) continue;
                R_AssetCandidatesFromScope(tpath, scope, &dec->textures[i].candidates);
                R_DecodeTextureCandidates(&dec->textures[i].candidates, tpath, &dec->textures[i].dec);
                dec->textures[i].active = true;
            }
        }
    }
    return dec;
}

void R_FreeDecodedModel(decodedModel_t *decoded) {
    if (!decoded) return;
    if (decoded->textures) {
        FOR_LOOP(i, decoded->num_textures) R_FreeDecodedTexture(&decoded->textures[i].dec);
        free(decoded->textures);
    }
    MDX_FreeGeometryPack(&decoded->geom);
    if (decoded->mdx) {
        MDLX_FreeParsedCPU(decoded->mdx);
        ri.MemFree(decoded->mdx);
    }
    free(decoded);
}

/* Main-thread finalize: uploads decoded textures & VBOs/VAOs to GL, prepares instancing, returns model_t. */
model_t *R_FinalizeDecodedModel(decodedModel_t *decoded, string_t resolvedPath, uint32_t resolvedPathSize) {
    if (!decoded || !decoded->mdx) {
        R_FreeDecodedModel(decoded);
        return NULL;
    }
    mdxModel_t *mdx = decoded->mdx;
    if (resolvedPath && resolvedPathSize)
        snprintf(resolvedPath, resolvedPathSize, "%s", decoded->resolved_path);

    FOR_LOOP(i, (uint32_t)mdx->num_textures) {
        mdxTexture_t *tex = &mdx->textures[i];
        if (!tex->path[0]) {
            tex->texid = -1;
            continue;
        }
        texture_t *loaded = NULL;
        if (decoded->textures && i < decoded->num_textures && decoded->textures[i].active)
            loaded = R_CommitDecodedTexture(tex->path, &decoded->textures[i].candidates, &decoded->textures[i].dec);
        else
            loaded = R_LoadTexture(tex->path);
        tex->texid = R_RegisterTextureHandle(loaded);
        tex->resolved = loaded ? R_FindTextureByID((uint32_t)tex->texid) : NULL;
        R_SetTextureWrap(tex->resolved, tex->nWrapping & 0x1, tex->nWrapping & 0x2);
    }
    MDX_UploadBuffersGPU(mdx, &decoded->geom);
    MDLX_PrepareInstancing(mdx);

    model_t *model = ri.MemAlloc(sizeof(model_t));
    model->mdx = mdx;
    model->modeltype = ID_MDLX;
    decoded->mdx = NULL;
    R_FreeDecodedModel(decoded);
    return model;
}
