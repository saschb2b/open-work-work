/* Matrix groups of more bones than a vertex has slots, and meshes of more matrices than a draw holds (#3144).
 * 1.29.2 moves every vertex by the mean of all bones of its group and knows neither limit
 * (tools/parity/probes/layer-light.py, stages s6 and s7). Included by test_renderer_model.c. */

/* How much larger a vertex gets whose bone `large` is three times as large as the others. */
static float test_vertex_scale(mdxGeoset_t const *geo, vertex_t const *vertex, int large) {
    float scale = 0;
    FOR_LOOP(slot, MAX_SKIN_BONES) {
        if (!vertex->boneWeight[slot]) continue;
        mdxPaletteEntry_t const *entry = geo->matrixPalette + vertex->skin[slot];
        float sum = 0;
        FOR_LOOP(i, entry->count) sum += MDX_PaletteNodes(geo, entry)[i] == large ? 3 : 1;
        scale += vertex->boneWeight[slot] / 255.0f * sum / entry->count;
    }
    return scale;
}

/* Squares on 4 to 8 bones, one of them three times as large, measured 1.50, 1.40, 1.33, 1.29 and 1.25 times as large.
 * Ours left out the fifth and later bones: 1.50 for each, or 1.00 with the large bone among them. */
TEST(renderer_model, mdx_group_of_many_bones_moves_by_the_mean_of_them_all) {
    static float const want[] = { 1.50f, 1.40f, 1.3333f, 1.2857f, 1.25f };
    mdxModel_t model = {0};
    vec3_t pos[3] = { { 1, 2, 3 } }, normals[3] = { { 0, 0, 1 } };
    vec2_t uv[3] = { { 0 } };
    short triangles[] = { 0, 1, 2 };
    char groups[] = { 0, 0, 0 };
    int bones[] = { 0, 1, 2, 3, 4, 5, 6, 7 };
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    FOR_LOOP(i, sizeof(want) / sizeof(want[0])) FOR_LOOP(large, 2) {
        int size = 4 + (int)i;
        mdxGeoset_t geo = { .vertices = pos, .normals = normals, .texcoord = uv, .triangles = triangles, .num_vertices = 3,
            .num_normals = 3, .num_texcoord = 3, .num_triangles = 3, .vertexGroups = groups, .num_vertexGroups = 3,
            .matrices = bones, .num_matrices = size, .matrixGroupSizes = &size, .num_matrixGroupSizes = 1 };
        vertex_t vertices[3];
        uint16_t indices[3];
        model.geosets = &geo;
        MDX_PackModelGeometry(&model, vertices, indices);
        T_FEQ(test_vertex_scale(&geo, &vertices[1], large ? size - 1 : 0), want[i], 0.01f); /* a weight is a whole 255th */
        ri.MemFree(geo.matrixPalette);
    }
}

/* 213 triangles, each on its own bone, as NightElfCampaign3D's largest mesh: every bone past the 128th was the first. */
TEST(renderer_model, mdx_mesh_of_more_matrices_than_a_draw_holds_becomes_several) {
    enum { BONES = 213, VERTS = BONES * 3 };
    mdxModel_t model = {0};
    mdxGeosetAnim_t anim = {0};
    mdxMaterial_t material = {0};
    mdxGeoset_t last = {0}, *geo = calloc(1, sizeof(*geo));
    static vertex_t vertices[VERTS * 3];
    static uint16_t indices[VERTS];
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    *geo = (mdxGeoset_t){ .vertices = calloc(VERTS, sizeof(vec3_t)), .normals = calloc(VERTS, sizeof(vec3_t)),
        .texcoord = calloc(VERTS * 2, sizeof(vec2_t)), .triangles = calloc(VERTS, sizeof(short)), .vertexGroups = calloc(VERTS, 1),
        .matrices = calloc(BONES, sizeof(int)), .matrixGroupSizes = calloc(BONES, sizeof(int)), .geosetAnim = &anim,
        .material = &material, .num_vertices = VERTS, .num_normals = VERTS, .num_texcoord = VERTS, .num_texcoordChannels = 2,
        .num_triangles = VERTS, .num_vertexGroups = VERTS, .num_matrices = BONES, .num_matrixGroupSizes = BONES, .next = &last };
    FOR_LOOP(i, BONES) geo->matrices[i] = 300 + (int)i, geo->matrixGroupSizes[i] = 1;
    FOR_LOOP(i, VERTS) {
        geo->vertices[i].x = (float)i, geo->triangles[i] = (short)i, geo->vertexGroups[i] = (char)(i / 3);
        geo->texcoord[VERTS + i].y = (float)i;
    }
    model.geosets = geo;
    MDX_SplitGeosets(&model);
    mdxGeoset_t *rest = geo->next;
    T_ASSERT(rest != &last && rest->next == &last);
    T_EQ(geo->num_triangles, 128 * 3);
    T_EQ(rest->num_triangles, 85 * 3);
    T_ASSERT(rest->geosetAnim == &anim && rest->material == &material);
    T_EQ(rest->num_matrixGroupSizes, BONES); /* lit as the whole mesh is (u_manyGroups) */
    T_FEQ(rest->texcoord[VERTS + 400].y, 400, 0.001f);
    rest->next = NULL;
    MDX_PackModelGeometry(&model, vertices, indices);
    uint32_t base = 0, elem = 0;
    FOR_EACH_LIST(mdxGeoset_t, part, model.geosets) {
        T_ASSERT(part->num_matrixPalette <= MDX_MATRIX_PALETTE);
        FOR_LOOP(i, part->num_triangles) {
            vertex_t const *vertex = vertices + base + indices[elem + i];
            T_EQ((uint32_t)vertex->position.x, elem + i); /* in the file's order */
            T_EQ(part->matrixPalette[vertex->skin[0]].first, 300 + (int)(elem + i) / 3);
            T_EQ(vertex->boneWeight[0], 255);
        }
        base += part->num_vertices, elem += part->num_triangles;
    }
    T_EQ(elem, VERTS);
    MDLX_ReleaseModelGeoset(geo);
}
