/* Warcraft III 1.29.2 world-ray picking regressions (issue #2842): GEOS+CLID union,
 * animated bone/node transforms, stale geoset default_bounds, and 1.29.2 CLID cylinder/plane
 * layout. Links the full renderer via test-renderer-fow. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"
#include "games/warcraft-3/renderer/w3m/r_war3map.h"
#include <stdlib.h>

extern int MDLX_ReadCLID(sizeBuf_t *sb, mdxModel_t *model);

static handle_t pick_alloc(long size) { return calloc(1, (size_t)size); }
static void pick_free(handle_t mem) { free(mem); }

/* Axis-aligned box geometry (8 vertices, 12 triangles) for picking fixtures. */
typedef struct {
    vec3_t verts[8];
    short tris[36];
    char groups[8];
    int group_sizes[1];
    int matrices[1];
    mdxGeoset_t geo;
} pickBoxGeo_t;

static void pick_make_box_geo(pickBoxGeo_t *out, vec3_t bmin, vec3_t bmax, int bone_id, bool zero_bounds) {
    static short const idx[36] = {
        0, 2, 1, 0, 3, 2,  4, 5, 6, 4, 6, 7,
        0, 1, 5, 0, 5, 4,  2, 3, 7, 2, 7, 6,
        0, 4, 7, 0, 7, 3,  1, 2, 6, 1, 6, 5,
    };
    memset(out, 0, sizeof(*out));
    out->verts[0] = (vec3_t){ bmin.x, bmin.y, bmin.z };
    out->verts[1] = (vec3_t){ bmax.x, bmin.y, bmin.z };
    out->verts[2] = (vec3_t){ bmax.x, bmax.y, bmin.z };
    out->verts[3] = (vec3_t){ bmin.x, bmax.y, bmin.z };
    out->verts[4] = (vec3_t){ bmin.x, bmin.y, bmax.z };
    out->verts[5] = (vec3_t){ bmax.x, bmin.y, bmax.z };
    out->verts[6] = (vec3_t){ bmax.x, bmax.y, bmax.z };
    out->verts[7] = (vec3_t){ bmin.x, bmax.y, bmax.z };
    memcpy(out->tris, idx, sizeof(idx));
    out->geo.vertices = out->verts;
    out->geo.num_vertices = 8;
    out->geo.triangles = out->tris;
    out->geo.num_triangles = 36;
    if (bone_id >= 0) {
        out->group_sizes[0] = 1;
        out->matrices[0] = bone_id;
        out->geo.vertexGroups = out->groups;
        out->geo.num_vertexGroups = 8;
        out->geo.matrixGroupSizes = out->group_sizes;
        out->geo.num_matrixGroupSizes = 1;
        out->geo.matrices = out->matrices;
        out->geo.num_matrices = 1;
    }
    if (!zero_bounds) {
        out->geo.default_bounds.box.min = bmin;
        out->geo.default_bounds.box.max = bmax;
    }
}

/* Constant linear Vec3 keytrack holding `delta` across [0..1000] ms. */
typedef struct {
    int time;
    vec3_t value;
} pickVec3Key_t;

typedef union {
    mdxKeyTrack_t header;
    uint8_t raw[offsetof(mdxKeyTrack_t, values) + sizeof(pickVec3Key_t) * 2];
} pickVec3Track_t;

static void pick_make_trans_track(pickVec3Track_t *t, vec3_t delta) {
    pickVec3Key_t const keys[2] = {
        { .time = 0, .value = delta },
        { .time = 1000, .value = delta },
    };
    memset(t, 0, sizeof(*t));
    t->header.keyframeCount = 2;
    t->header.datatype = TDATA_FLOAT3;
    t->header.linetype = TRACK_LINEAR;
    t->header.globalSeqId = UINT32_MAX;
    memcpy(t->raw + offsetof(mdxKeyTrack_t, values), keys, sizeof(keys));
}

static line3_t pick_ray_y(float x, float z) {
    return (line3_t){ .a = { x, -400.0f, z }, .b = { x, 400.0f, z } };
}

static line3_t pick_ray_down(float x, float y) {
    return (line3_t){ .a = { x, y, 400.0f }, .b = { x, y, -400.0f } };
}

/* Retail 1.29.2 tests both CLID and visible selectable GEOS triangles (0x919840).
 * Stock HumanTower has CLID z=0..72.5 while its roof rises to z~250; clicking the
 * upper tower shaft must still hit even when CLID exists. */
TEST(renderer_picking, geoset_mesh_picked_above_short_clid_box) {
    struct render_globals saved_tr = tr;
    pickBoxGeo_t tower, unselectable_geo, hidden_geo;
    mdxGeosetAnim_t hidden_anim = { .staticAlpha = 0.0f };
    mdxCollisionShape_t clid = {
        .node = { .node_id = 0, .parent_id = -1, .flags = MDLXNODE_CollisionShape },
        .type = SHAPETYPE_BOX,
        .vertex = { { -57, -57, 0 }, { 57, 57, 72.5f } },
    };
    mdxModel_t mdx = { 0 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t ent = { .number = 1, .model = &model, .scale = 1.0f };
    vec3_t hit = { 0 };
    traceHitTier_t tier = R_TRACE_HIT_NONE;
    traceHit_t rhit = { 0 };

    pick_make_box_geo(&tower, (vec3_t){ -10, -10, 0 }, (vec3_t){ 10, 10, 240 }, -1, false);
    pick_make_box_geo(&unselectable_geo, (vec3_t){ 90, -10, 0 }, (vec3_t){ 110, 10, 100 }, -1, false);
    unselectable_geo.geo.selectable = 4;
    pick_make_box_geo(&hidden_geo, (vec3_t){ -110, -10, 0 }, (vec3_t){ -90, 10, 100 }, -1, false);
    hidden_geo.geo.geosetAnim = &hidden_anim;
    tower.geo.next = &unselectable_geo.geo;
    unselectable_geo.geo.next = &hidden_geo.geo;

    mdx.geosets = &tower.geo;
    mdx.collisionShapes = &clid;
    mdx.nodes[0] = &clid.node;
    mdx.node_list[0] = &clid.node;
    mdx.num_nodes = 1;

    /* Upper tower shaft above CLID z=72.5 must hit via visible GEOS mesh (R_TRACE_HIT_MESH). */
    line3_t const upper = pick_ray_y(0.0f, 180.0f);
    T_ASSERT(MDLX_TraceModel(&ent, &upper, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_MESH);
    T_FEQ(hit.z, 180.0f, 0.1f);
    T_ASSERT(R_TraceModel(&ent, &upper, &rhit));
    T_EQ(rhit.tier, R_TRACE_HIT_MESH);
    T_FEQ(rhit.distance, 390.0f, 0.2f);

    /* Inside CLID box outside narrow spire must still hit via CLID (R_TRACE_HIT_VOLUME). */
    line3_t const clid_side = pick_ray_y(40.0f, 30.0f);
    T_ASSERT(MDLX_TraceModel(&ent, &clid_side, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_VOLUME);

    /* Unselectable (selectable & 4) and alpha-0 geosets must not be picked. */
    line3_t const unsel_ray = pick_ray_y(100.0f, 50.0f);
    line3_t const hidden_ray = pick_ray_y(-100.0f, 50.0f);
    T_ASSERT(!MDLX_TraceModel(&ent, &unsel_ray, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_NONE);
    T_ASSERT(!MDLX_TraceModel(&ent, &hidden_ray, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_NONE);

    tr = saved_tr;
}

/* Custom floating/hovering weapon models often lack CLID, animate via bone translation,
 * and carry zero/stale geoset default_bounds. Picking must skin vertices by the current
 * bone pose and not cull against zero default_bounds (1.29.2 0x918850). */
TEST(renderer_picking, animated_mesh_skinned_and_zero_default_bounds_not_culled) {
    struct render_globals saved_tr = tr;
    pickBoxGeo_t weapon;
    pickVec3Track_t trans;
    mdxSequence_t seq = { .name = "Stand", .interval = { 0, 1000 } };
    mdxBone_t bone = { .node = { .node_id = 0, .parent_id = -1, .flags = MDLXNODE_Bone } };
    vec3_t pivot = { 0, 0, 0 };
    mdxModel_t mdx = { 0 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t ent = { .number = 2, .model = &model, .scale = 1.0f, .frame = 500, .oldframe = 500 };
    vec3_t hit = { 0 };
    traceHitTier_t tier = R_TRACE_HIT_NONE;

    pick_make_box_geo(&weapon, (vec3_t){ -10, -10, 0 }, (vec3_t){ 10, 10, 20 }, 0, true);
    pick_make_trans_track(&trans, (vec3_t){ 160.0f, 0.0f, 80.0f });
    bone.node.translation = &trans.header;

    mdx.geosets = &weapon.geo;
    mdx.bones = &bone;
    mdx.sequences = &seq;
    mdx.num_sequences = 1;
    mdx.pivots = &pivot;
    mdx.num_pivots = 1;
    mdx.nodes[0] = &bone.node;
    mdx.node_list[0] = &bone.node;
    mdx.num_nodes = 1;
    mdx.bounds.box.min = (vec3_t){ -10, -10, 0 };
    mdx.bounds.box.max = (vec3_t){ 10, 10, 20 };
    mdx.bounds.radius = 20.0f;
    MDLX_PrepareInstancing(&mdx); /* bakes pick_motion_pad so broadphase covers animated bone offset */

    /* Bind-pose origin must miss; animated hovering position (160, 0, 90) must hit. */
    line3_t const bind_ray = pick_ray_y(0.0f, 10.0f);
    line3_t const anim_ray = pick_ray_y(160.0f, 90.0f);
    T_ASSERT(!MDLX_TraceModel(&ent, &bind_ray, &hit, &tier));
    T_ASSERT(MDLX_TraceModel(&ent, &anim_ray, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_MESH);
    T_FEQ(hit.x, 160.0f, 0.5f);
    T_FEQ(hit.z, 90.0f, 0.5f);

    tr = saved_tr;
}

/* Animated CLID nodes (HeroTinker, SeaGiant) and bone-parented CLID nodes (OwlScout)
 * must be evaluated in their animated node pose (1.29.2 0x918520). */
TEST(renderer_picking, animated_and_parented_clid_shapes_follow_node_transforms) {
    struct render_globals saved_tr = tr;
    pickVec3Track_t sphere_tr, bone_tr;
    mdxSequence_t seq = { .name = "Stand", .interval = { 0, 1000 } };
    mdxBone_t parent_bone = { .node = { .node_id = 0, .parent_id = -1, .flags = MDLXNODE_Bone } };
    mdxCollisionShape_t clid_sphere = {
        .node = { .node_id = 1, .parent_id = -1, .flags = MDLXNODE_CollisionShape },
        .type = SHAPETYPE_SPHERE,
        .vertex = { { 0, 0, 40 }, { 0 } },
        .radius = 25.0f,
    };
    mdxCollisionShape_t clid_box = {
        .node = { .node_id = 2, .parent_id = 0, .flags = MDLXNODE_CollisionShape },
        .type = SHAPETYPE_BOX,
        .vertex = { { -20, -20, 0 }, { 20, 20, 40 } },
    };
    vec3_t pivots[3] = { { 0 }, { 0 }, { 0 } };
    mdxModel_t mdx = { 0 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t ent = { .number = 3, .model = &model, .scale = 1.0f, .frame = 500, .oldframe = 500 };
    vec3_t hit = { 0 };
    traceHitTier_t tier = R_TRACE_HIT_NONE;

    pick_make_trans_track(&bone_tr, (vec3_t){ 0.0f, 140.0f, 0.0f });
    pick_make_trans_track(&sphere_tr, (vec3_t){ 160.0f, 0.0f, 0.0f });
    parent_bone.node.translation = &bone_tr.header;
    clid_sphere.node.translation = &sphere_tr.header;
    clid_sphere.next = &clid_box;

    mdx.bones = &parent_bone;
    mdx.collisionShapes = &clid_sphere;
    mdx.sequences = &seq;
    mdx.num_sequences = 1;
    mdx.pivots = pivots;
    mdx.num_pivots = 3;
    mdx.nodes[0] = &parent_bone.node;
    mdx.nodes[1] = &clid_sphere.node;
    mdx.nodes[2] = &clid_box.node;
    mdx.node_list[0] = &parent_bone.node;
    mdx.node_list[1] = &clid_sphere.node;
    mdx.node_list[2] = &clid_box.node;
    mdx.num_nodes = 3;

    /* Un-animated origin misses both shapes. */
    line3_t const origin_ray = pick_ray_down(0.0f, 0.0f);
    T_ASSERT(!MDLX_TraceModel(&ent, &origin_ray, &hit, &tier));

    /* Animated sphere at (160, 0, 40) hits. */
    line3_t const sphere_ray = pick_ray_down(160.0f, 0.0f);
    T_ASSERT(MDLX_TraceModel(&ent, &sphere_ray, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_VOLUME);
    T_FEQ(hit.x, 160.0f, 0.5f);

    /* Bone-parented box at (0, 140, 0..40) hits. */
    line3_t const box_ray = pick_ray_down(0.0f, 140.0f);
    T_ASSERT(MDLX_TraceModel(&ent, &box_ray, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_VOLUME);
    T_FEQ(hit.y, 140.0f, 0.5f);

    tr = saved_tr;
}

/* 1.29.2 hits a mesh only where it stands out of the terrain (#2769): the bare ground in front of a Gold Mine, whose
 * rocks go on 100 units below it, is not the mine. tools/parity/probes/input-place.j, hovered on a 20-pixel grid. */
TEST(renderer_picking, a_mesh_under_the_ground_is_not_hit) {
    struct render_globals saved_tr = tr;
    static war3mapVertex_t vertices[9 * 9];
    war3map_t map = { .width = 9, .height = 9, .center = { -512, -512 }, .vertices = vertices };
    pickBoxGeo_t rock;
    mdxModel_t mdx = { 0 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t ent = { .number = 1, .model = &model, .scale = 1.0f };
    vec3_t hit = { 0 };
    traceHitTier_t tier = R_TRACE_HIT_NONE;

    tr.world = &map;
    ent.origin.z = R_GetHeightAtPoint(0, 0);
    pick_make_box_geo(&rock, (vec3_t){ -50, -50, -100 }, (vec3_t){ 50, 50, 40 }, -1, false);
    mdx.geosets = &rock.geo;
    line3_t const front = { { 0, -200, ent.origin.z + 100 }, { 0, 200, ent.origin.z - 300 } }; /* enters 50 below */
    line3_t const top = { { 0, -200, ent.origin.z + 200 }, { 0, 200, ent.origin.z - 200 } };  /* enters at the top */
    T_ASSERT(!MDLX_TraceModel(&ent, &front, &hit, &tier));
    T_ASSERT(MDLX_TraceModel(&ent, &top, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_MESH);
    tr = saved_tr;
}

static size_t pick_put_clid_node(uint8_t *p, uint32_t id) {
    uint32_t const node_sz = 96;
    uint32_t const parent = UINT32_MAX, flags = MDLXNODE_CollisionShape;
    memset(p, 0, node_sz);
    memcpy(p, &node_sz, 4);
    memcpy(p + 84, &id, 4);
    memcpy(p + 88, &parent, 4);
    memcpy(p + 92, &flags, 4);
    return node_sz;
}

/* Retail 1.29.2 ReadCLID (0x90c354) and IntersectCLID (0x918520):
 * type 0 = Box (24B, unnormalized min/max), type 1 = Cylinder (20B: base, height, radius),
 * type 2 = Sphere (16B: center, radius), type 3 = Plane (8B: width, height; not ray-picked). */
TEST(renderer_picking, clid_1292_binary_cylinder_plane_and_inverted_box) {
    struct render_globals saved_tr = tr;
    refImport_t saved_ri = ri;
    uint8_t buf[512];
    uint8_t *p = buf;
    uint32_t t;
    float f[6];
    mdxModel_t mdx = { 0 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t ent = { .number = 4, .model = &model, .scale = 1.0f };
    vec3_t hit = { 0 };
    traceHitTier_t tier = R_TRACE_HIT_NONE;

    ri.MemAlloc = pick_alloc;
    ri.MemFree = pick_free;

    /* Shape 0: type=1 Cylinder at (0, 0, 0), height=100, radius=40 (20 bytes). */
    p += pick_put_clid_node(p, 0);
    t = 1; memcpy(p, &t, 4); p += 4;
    f[0] = 0.0f; f[1] = 0.0f; f[2] = 0.0f; f[3] = 100.0f; f[4] = 40.0f;
    memcpy(p, f, 20); p += 20;

    /* Shape 1: type=3 Plane width=120, height=120 (8 bytes). */
    p += pick_put_clid_node(p, 1);
    t = 3; memcpy(p, &t, 4); p += 4;
    f[0] = 120.0f; f[1] = 120.0f;
    memcpy(p, f, 8); p += 8;

    /* Shape 2: type=0 Inverted box v0=(240, 40, 80), v1=(160, -40, 0) (24 bytes). */
    p += pick_put_clid_node(p, 2);
    t = 0; memcpy(p, &t, 4); p += 4;
    f[0] = 240.0f; f[1] = 40.0f; f[2] = 80.0f; f[3] = 160.0f; f[4] = -40.0f; f[5] = 0.0f;
    memcpy(p, f, 24); p += 24;

    /* Shape 3: type=2 Sphere at (-200, 0, 50), radius=30 (16 bytes) after Plane & Box. */
    p += pick_put_clid_node(p, 3);
    t = 2; memcpy(p, &t, 4); p += 4;
    f[0] = -200.0f; f[1] = 0.0f; f[2] = 50.0f; f[3] = 30.0f;
    memcpy(p, f, 16); p += 16;

    sizeBuf_t sb = { .data = buf, .cursize = (uint32_t)(p - buf), .readcount = 0 };
    T_EQ(MDLX_ReadCLID(&sb, &mdx), 0);
    T_EQ(sb.readcount, sb.cursize);

    /* Cylinder hits side wall and top cap, misses outside radius and above top. */
    line3_t const cyl_side = pick_ray_y(30.0f, 50.0f);
    line3_t const cyl_cap = pick_ray_down(10.0f, 0.0f);
    line3_t const cyl_out_r = pick_ray_y(50.0f, 50.0f);
    line3_t const cyl_above = pick_ray_y(0.0f, 120.0f);
    T_ASSERT(MDLX_TraceModel(&ent, &cyl_side, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_VOLUME);
    T_ASSERT(MDLX_TraceModel(&ent, &cyl_cap, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_VOLUME);
    T_FEQ(hit.z, 100.0f, 0.5f);
    T_ASSERT(!MDLX_TraceModel(&ent, &cyl_out_r, &hit, &tier));
    T_ASSERT(!MDLX_TraceModel(&ent, &cyl_above, &hit, &tier));

    /* Inverted box misses (1.29.2 0x918bd0). */
    line3_t const inv_ray = pick_ray_y(200.0f, 40.0f);
    T_ASSERT(!MDLX_TraceModel(&ent, &inv_ray, &hit, &tier));

    /* Trailing sphere after Plane parses cleanly and hits at x=-200. */
    line3_t const sph_ray = pick_ray_y(-200.0f, 50.0f);
    T_ASSERT(MDLX_TraceModel(&ent, &sph_ray, &hit, &tier));
    T_EQ(tier, R_TRACE_HIT_VOLUME);

    MDLX_Release(&mdx);
    ri = saved_ri;
    tr = saved_tr;
}
