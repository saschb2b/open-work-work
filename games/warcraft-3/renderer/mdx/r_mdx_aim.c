/*
 * r_mdx_aim.c — a part of a model turns to what the game points it at: a tower's head to what the tower attacks (#2900),
 * the bone a script names with SetUnitLookAt to a unit (#2935). docs/games/warcraft-3/turret-heads.md.
 *
 * 1.29.2 takes one node of the model (0x967570) and gives it a rotation of its own in the world: its forward axis points
 * at the target. A tower's head is the node named bone_turret and stays level. A part a script names turns freely, with
 * its left axis level (0x80aa00, 0x80b7f0). The node's animated place and size stay, and what hangs on it follows. The
 * turn to a target, to another one and back to the animation takes 150 ms.
 *
 * The client says where renderEntity_t.look_at is and which part looks there. Everything here is presentation kept per
 * entity number: MDLX_AimObserve follows every entity of the scene, drawn or culled, and MDLX_PushEntityAnimationTime
 * begins the turning for every evaluation of an entity's pose (drawing, shadow, picking, lights), the same for all of
 * them in one frame. An entity that points nowhere costs one test and keeps sharing its pose.
 */
#include "r_mdx.h"
#include "renderer/r_local.h"
#include "games/warcraft-3/common/attach_words.h"

#define MDX_AIM_BLEND_MS 150 // milliseconds; 1.29.2's blend from the shown rotation to the next one (0x8104a0)

typedef struct mdxAim_s {
    uint32_t generation; /* renderEntity_t.generation the state belongs to */
    uint32_t target; /* renderEntity_t.look_at_target shown last; 0 = the animation */
    uint32_t last_time, start; /* milliseconds; the last frame it was observed in, and when the running blend began */
    mdxModel_t const *model; /* the entity's, which has the node */
    mdxNode_t const *node; /* the part that points there, or comes back from it */
    quaternion_t from, shown; /* world rotations: what the blend leaves, and what the last evaluation gave */
    bool valid, blending; /* valid: it points somewhere or comes back; at rest an entity has no state */
    bool from_known; /* false at a blend's start out of the animation, whose rotation only the pose can tell */
    bool shown_known; /* false until a pose of it was evaluated */
} mdxAim_t;

static mdxAim_t aims[MAX_GAME_ENTITIES]; /* by entity number; only entities that point somewhere are ever touched */

mdxAimScope_t mdx_aim; /* of the entity whose pose is evaluated now */

/* The words 1.29.2 knows in a bone's name, as bits. It reads the name up to the first it does not know (0x984a10): the
 * Tinker's Bone_Turret_Tank has none. */
uint16_t MDLX_BoneWords(cstring_t name) {
    uint16_t words = 0;
    int word;
    while (WC3_NextBoneWord(&name, WC3_BONE_BREAKS, &word) && word >= 0) words |= (uint16_t)(1u << word);
    return words;
}

/* The node an asked name means, NULL for none. In HeroDemonHunter.mdx "bone_head" is the elf's Bone_Head and "bone_head
 * alternate" the Bone_Head Alternate of the demon form, whose unit type adds the second word (Boneprops). */
mdxNode_t const *MDLX_FindBone(mdxModel_t const *model, cstring_t name) {
    uint32_t asked[WC3_BONE_ASKED_MAX], count = 0, best_rank = 0;
    mdxNode_t const *best = NULL;
    for (int word; count < WC3_BONE_ASKED_MAX && WC3_NextBoneWord(&name, WC3_BONE_BREAKS, &word);)
        asked[count++] = word < 0 ? 0 : 1u << word;
    FOR_LOOP(i, model->num_nodes) {
        uint32_t const rank = WC3_NameRank(model->node_list[i]->words, asked, count);
        if (rank > best_rank) best = model->node_list[i], best_rank = rank;
    }
    return best;
}

/* Begin pointing `node` at the entity's target, or going back from it, out of the rotation it shows. */
static void MDLX_AimTurn(mdxAim_t *state, uint32_t target, mdxNode_t const *node, bool seen, uint32_t now) {
    bool const same = state->node == node;
    state->from = state->shown;
    state->from_known = same && state->shown_known;
    state->shown_known = same && state->shown_known;
    state->target = target, state->node = node;
    state->blending = seen, state->start = now;
}

/* Follow what the entity points at; each frame of an entity in the scene. One that came into the scene with this frame
 * already points there: nobody saw the turn. Nor did anybody when it was not in the scene for longer than a blend. */
void MDLX_AimObserve(renderEntity_t const *entity, uint32_t now, bool came) {
    mdxAim_t *const state = &aims[entity->number];
    if (!entity->number || (!state->valid && !entity->look_at_target)) return;
    mdxModel_t const *model = entity->model && entity->model->modeltype == ID_MDLX ? entity->model->mdx : NULL;
    mdxNode_t const *node = NULL;
    if (model && entity->look_at_target)
        node = entity->look_part ? MDLX_FindBone(model, entity->look_part) : model->aim_node;
    uint32_t const target = node ? entity->look_at_target : 0;
    bool const same_life = state->valid && state->generation == entity->generation && state->model == model &&
                           now >= state->last_time;
    if (!same_life) {
        bool const seen = !state->valid && !came;
        *state = (mdxAim_t){ .generation = entity->generation, .model = model, .valid = target != 0 };
        if (target) MDLX_AimTurn(state, target, node, seen, now);
    } else if (state->target != target || (target && state->node != node)) {
        MDLX_AimTurn(state, target, target ? node : state->node, now - state->last_time < MDX_AIM_BLEND_MS, now);
    }
    if (state->blending && now - state->start >= MDX_AIM_BLEND_MS) state->blending = false;
    state->last_time = now;
    state->valid = state->target || state->blending;
}

/* Poses evaluated until MDLX_AimEnd are this entity's; returns what they were before. */
mdxAimScope_t MDLX_AimBegin(renderEntity_t const *entity) {
    mdxAimScope_t const previous = mdx_aim;
    mdxAim_t *const state = entity && entity->number < MAX_GAME_ENTITIES ? &aims[entity->number] : &aims[0];
    mdx_aim = (mdxAimScope_t){ 0 };
    if (state->valid) /* never that of entity 0 */
        mdx_aim = (mdxAimScope_t){ .state = state, .model = state->model, .node = state->node, .point = entity->look_at,
                                   .level = !entity->look_part };
    return previous;
}

void MDLX_AimEnd(mdxAimScope_t const *previous) { mdx_aim = *previous; }

/* The pose evaluated now is this entity's alone: no table of shared poses may give or take it. */
bool MDLX_AimActive(mdxModel_t const *model) { return mdx_aim.node && mdx_aim.model == model; }

static quaternion_t MDLX_AimRotation(mat4_t const *matrix) {
    mat4_t unit = *matrix;
    FOR_LOOP(i, 3) Vector3_normalize((vec3_t *)unit.m[i]);
    return Quaternion_fromMatrix(&unit);
}

/* The rotation that points the forward axis along `to` and keeps the left one level. */
static quaternion_t MDLX_AimAlong(vec3_t const *to) {
    mat4_t turn;
    vec3_t const left = { -to->y, to->x, 0.0f };
    Matrix4_identity(&turn);
    *(vec3_t *)turn.m[0] = *to;
    *(vec3_t *)turn.m[1] = left;
    *(vec3_t *)turn.m[2] = Vector3_cross(to, &left);
    return MDLX_AimRotation(&turn);
}

/* `global` is the node's animated matrix in the model's space. Replace its rotation with the aimed one about the
 * node's own pivot, where the animation puts it. */
void MDLX_AimNode(mdxModel_t const *model, mat4_t const *model_matrix, mdxNode_t const *node, mat4_t *global) {
    mdxAim_t *const state = mdx_aim.state;
    vec3_t pivot = { 0, 0, 0 };
    mat4_t world, unplace, turn;
    if (node->node_id < (uint32_t)model->num_pivots) pivot = model->pivots[node->node_id];
    Matrix4_multiply_affine(model_matrix, global, &world);
    vec3_t const at = Matrix4_multiply_vector3(&world, &pivot);
    quaternion_t rotation = MDLX_AimRotation(&world);
    if (state->blending && !state->from_known) state->from = rotation, state->from_known = true;
    if (state->target) {
        vec3_t to = Vector3_sub(&mdx_aim.point, &at);
        if (mdx_aim.level) to.z = 0.0f;
        /* A target right on the pivot, above or below it has no direction; the part stays as the animation holds it. */
        if (to.x * to.x + to.y * to.y > EPSILON) rotation = MDLX_AimAlong(&to);
    }
    if (state->blending) {
        float const t = (float)(state->last_time - state->start) / MDX_AIM_BLEND_MS;
        rotation = Quaternion_slerp(&state->from, &rotation, t);
        rotation = Quaternion_normalized(&rotation);
    }
    state->shown = rotation, state->shown_known = true;

    vec3_t const origin = { 0, 0, 0 }, place = Matrix4_multiply_vector3(global, &pivot);
    quaternion_t placed = MDLX_AimRotation(model_matrix);
    placed = Quaternion_unm(&placed);
    Matrix4_from_rotation_origin(&unplace, &placed, &origin);
    Matrix4_from_rotation_origin(&turn, &rotation, &origin);
    mat4_t const before = *global;
    Matrix4_multiply_affine(&unplace, &turn, global);
    FOR_LOOP(i, 3) {
        vec3_t *const axis = (vec3_t *)global->m[i];
        *axis = Vector3_scale(axis, Vector3_len((vec3_t const *)before.m[i]));
    }
    vec3_t const moved = Matrix4_multiply_vector3(global, &pivot);
    FOR_LOOP(i, 3) global->m[3][i] += ((float const *)&place)[i] - ((float const *)&moved)[i];
}
