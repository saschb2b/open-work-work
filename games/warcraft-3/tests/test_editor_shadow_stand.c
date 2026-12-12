/*
 * test_editor_shadow_stand.c - a shadow doodad casts the geosets its Stand sequence shows (games/warcraft-3/common/
 * w3_shadow.c, docs/editor/shadows.md). The Ashenvale fishing-village huts (ASv0..ASv4) carry a PortraitBackground
 * quad whose geoset animation hides it in Stand; read in its bind pose it baked a 1200-unit band of shadow into
 * war3map.shd beside every hut, which the maps of the 1.29.2 install (TidewaterGlades, AzerothGrandPrix,
 * NightElfX01) do not hold. The models here are the test's own: Stand and Portrait at times no retail model has.
 */
#include <stdlib.h>
#include <string.h>

#include "games/warcraft-3/common/w3_shadow.h"
#include "test.h"

#define SS_MDX 2048        // bytes; room for the test's MDX files
#define SS_SEQ 132         // bytes; one SEQS entry: name[80], interval, move speed, flags, rarity, sync, extent
#define SS_STAND0 1100     // the Stand sequence's first frame, no retail model's
#define SS_STAND1 1900     // the Stand sequence's last frame
#define SS_PORTRAIT0 3300  // the Portrait sequence's first frame
#define SS_GEOSETS 5       // the test model's geosets; geoset g's triangle stands at z = 10 * (g + 1)

/* One geoset animation: its geoset, static alpha and alpha keys (time, value), linear. */
typedef struct { uint32_t geoset; float alpha; uint32_t keys; int32_t time[2]; float value[2]; } ssGeoa_t;

/* The geosets' animations, as a hut's: 0 has none; 1 is PortraitBackground, 0 from Stand and 1 in Portrait; 2 shows
 * in Stand and hides in Portrait (a death-only geoset's mirror); 3 is hidden by its static alpha alone; 4 has keys
 * only outside Stand, so Stand shows its static alpha. */
static ssGeoa_t const ss_geoa[] = {
    { 1, 1.0f, 2, { SS_STAND0, SS_PORTRAIT0 }, { 0.0f, 1.0f } },
    { 2, 1.0f, 2, { SS_STAND0, SS_PORTRAIT0 }, { 1.0f, 0.0f } },
    { 3, 0.0f, 0, { 0, 0 }, { 0, 0 } },
    { 4, 1.0f, 1, { SS_PORTRAIT0, 0 }, { 0.0f, 0 } },
};

/* An MDX file: MDLX, VERS, SEQS (stand, then Portrait), GEOS of SS_GEOSETS one-triangle geosets and GEOA. */
static size_t SS_Mdx(uint8_t *out, cstring_t stand) {
    uint8_t *p = out;
#define SS_PUT(v) (memcpy(p, &(uint32_t){ (uint32_t)(v) }, 4), p += 4)
#define SS_FLT(v) (memcpy(p, &(float){ (float)(v) }, 4), p += 4)
#define SS_TAG(a, b, c, d) SS_PUT(MAKEFOURCC(a, b, c, d))
    SS_TAG('M', 'D', 'L', 'X'), SS_TAG('V', 'E', 'R', 'S'), SS_PUT(4), SS_PUT(800);
    SS_TAG('S', 'E', 'Q', 'S'), SS_PUT(2 * SS_SEQ);
    FOR_LOOP(s, 2) {
        memset(p, 0, SS_SEQ), strcpy((char *)p, s ? "Portrait" : stand), p += 80;
        SS_PUT(s ? SS_PORTRAIT0 : SS_STAND0), SS_PUT(s ? SS_PORTRAIT0 + 500 : SS_STAND1), p += SS_SEQ - 88;
    }
    SS_TAG('G', 'E', 'O', 'S');
    uint8_t *geos = p;
    SS_PUT(0);
    FOR_LOOP(g, SS_GEOSETS) {
        uint8_t *start = p;
        float const z = 10.0f * (g + 1), verts[3][3] = { { 0, 0, z }, { 8, 0, z }, { 0, 8, z } };
        uint16_t const corners[3] = { 0, 1, 2 };
        SS_PUT(0), SS_TAG('V', 'R', 'T', 'X'), SS_PUT(3), memcpy(p, verts, sizeof(verts)), p += sizeof(verts);
        SS_TAG('P', 'T', 'Y', 'P'), SS_PUT(1), SS_PUT(4), SS_TAG('P', 'C', 'N', 'T'), SS_PUT(1), SS_PUT(3);
        SS_TAG('P', 'V', 'T', 'X'), SS_PUT(3), memcpy(p, corners, sizeof(corners)), p += sizeof(corners);
        SS_TAG('M', 'A', 'T', 'S'), SS_PUT(0), memset(p, 0, 40), p += 40, SS_PUT(0);
        memcpy(start, &(uint32_t){ (uint32_t)(p - start) }, 4);
    }
    memcpy(geos, &(uint32_t){ (uint32_t)(p - geos - 4) }, 4);
    SS_TAG('G', 'E', 'O', 'A');
    uint8_t *geoa = p;
    SS_PUT(0);
    FOR_LOOP(i, sizeof(ss_geoa) / sizeof(*ss_geoa)) {
        ssGeoa_t const *a = &ss_geoa[i];
        uint8_t *start = p;
        SS_PUT(0), SS_FLT(a->alpha), SS_PUT(0), SS_FLT(1), SS_FLT(1), SS_FLT(1), SS_PUT(a->geoset);
        if (a->keys) {
            SS_TAG('K', 'G', 'A', 'O'), SS_PUT(a->keys), SS_PUT(1), SS_PUT(UINT32_MAX);
            FOR_LOOP(k, a->keys) SS_PUT(a->time[k]), SS_FLT(a->value[k]);
        }
        memcpy(start, &(uint32_t){ (uint32_t)(p - start) }, 4);
    }
    memcpy(geoa, &(uint32_t){ (uint32_t)(p - geoa - 4) }, 4);
#undef SS_TAG
#undef SS_FLT
#undef SS_PUT
    return (size_t)(p - out);
}

/* Which geosets a mesh holds, one bit per geoset by its triangle's z. */
static uint32_t SS_Geosets(w3Mesh_t const *mesh) {
    uint32_t bits = 0;
    FOR_EACH_ARRAY(vec3_t, v, mesh->verts) bits |= 1u << ((uint32_t)(v->z / 10.0f) - 1);
    return bits;
}

/* Posed in Stand the hut model casts its body (0), the geoset Stand shows (2) and the one whose keys lie outside
 * Stand (4), not PortraitBackground (1) or the geoset its static alpha hides (3). */
TEST(editor, shadows_cast_the_geosets_stand_shows) {
    uint8_t mdx[SS_MDX];
    size_t const size = SS_Mdx(mdx, "Stand");
    T_ASSERT(size <= sizeof(mdx));
    w3Mesh_t *mesh = W3_ReadMesh(mdx, size);
    T_NOT_NULL(mesh);
    if (mesh) {
        T_EQ(SS_Geosets(mesh), 0x15u);
        T_EQ(ARRAY_COUNT(mesh->verts), 9u);
        T_EQ(ARRAY_COUNT(mesh->corners), 9u);
        FOR_EACH_ARRAY(uint32_t, c, mesh->corners) T_ASSERT(*c < ARRAY_COUNT(mesh->verts));
        T_ASSERT(mesh->maxs.z == 50.0f);
    }
    free(mesh);
}

/* A model with no Stand sequence casts every geoset in its bind pose, as before; "Stand - 2" is a Stand. */
TEST(editor, shadows_without_a_stand_cast_every_geoset) {
    uint8_t mdx[SS_MDX];
    w3Mesh_t *mesh = W3_ReadMesh(mdx, SS_Mdx(mdx, "Standing"));
    T_NOT_NULL(mesh);
    if (mesh) T_EQ(SS_Geosets(mesh), 0x1Fu);
    free(mesh);
    mesh = W3_ReadMesh(mdx, SS_Mdx(mdx, "Stand - 2"));
    T_NOT_NULL(mesh);
    if (mesh) T_EQ(SS_Geosets(mesh), 0x15u);
    free(mesh);
}
