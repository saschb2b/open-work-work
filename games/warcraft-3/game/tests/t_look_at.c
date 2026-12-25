#ifdef BZ_TESTS
/*
 * t_look_at.c — SetUnitLookAt and ResetUnitLookAt (units/look_at.c, #2935): which part of a unit points where in each
 * viewer's copy of its state. The behaviour is 1.29.2's of tools/parity/probes/input-look-at.j
 * (docs/games/warcraft-3/turret-heads.md). Both natives did nothing before.
 */
#include "t_utils.h"

extern player_t *currentplayer;

#define LKA_X 128.0f // world x; the place of the unit that looks
#define LKA_FOE_X 640.0f // world x; its target's place, inside the test weapon's 800 range

static entityState_t lka_state(uint32_t viewer, edict_t *unit) {
    entityState_t state = unit->s;
    globals.CustomizeEntity(viewer, unit, &state);
    return state;
}

static void lka_run(uint32_t ms) {
    FOR_LOOP(i, ms / FRAMETIME) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
}

static void lka_begin(void) {
    reset_entities();
    setup_test_world();
    currentplayer = NULL;
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
}

static edict_t *lka_unit(uint32_t player, float x) {
    edict_t *unit = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 500, x, 0);
    unit->s.player = player, unit->s.model = 1;
    unit->think = monster_think;
    unit->targtype = TARG_GROUND;
    G_SetUnitFlag(unit, UNIT_FLAG_PAUSED, true);
    gi.LinkEntity(unit);
    return unit;
}

static bool lka_same(vec3_t a, int16_t const *b) { return a.x == b[0] && a.y == b[1] && a.z == b[2]; }

/* The state points nowhere and carries nothing else for it. */
static bool lka_nothing(entityState_t const *state) {
    return !state->look_at && !state->look_part && lka_same((vec3_t){ 0, 0, 0 }, state->look_offset);
}

static edict_t *lka_find(uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id) return &g_edicts[i];
    return NULL;
}

static cstring_t const lka_script =
    "globals\n"
    "  unit eye = null\n"
    "  unit foe = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set eye = CreateUnit(Player(0), 'hfoo', 128.0, 0.0, 0.0)\n"
    "  set foe = CreateUnit(Player(1), 'hpea', 640.0, 0.0, 180.0)\n"
    "endfunction\n"
    "function Look takes nothing returns nothing\n"
    "  call SetUnitLookAt(eye, \"Bone_Chest\", foe, 10.0, -20.0, 90.0)\n"
    "endfunction\n"
    "function LookAtNobody takes nothing returns nothing\n"
    "  call SetUnitLookAt(eye, \"bone_head\", null, 0.0, 0.0, 0.0)\n"
    "  call SetUnitLookAt(null, \"bone_head\", foe, 0.0, 0.0, 0.0)\n"
    "  call ResetUnitLookAt(null)\n"
    "endfunction\n"
    "function Reset takes nothing returns nothing\n"
    "  call ResetUnitLookAt(eye)\n"
    "endfunction\n";

static void lka_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_look_at, a_script_points_a_part_at_a_unit_and_gives_it_back) {
    lka_begin();
    T_ASSERT(run_test_jass(lka_script));
    edict_t *eye = lka_find(BZ_WC3_UNIT_FOOTMAN), *foe = lka_find(BZ_WC3_UNIT_PEASANT);
    foe->s.model = 1;
    entityState_t state = lka_state(0, eye);
    T_ASSERT(lka_nothing(&state));
    lka_call("Look");
    FOR_LOOP(viewer, 2) {
        state = lka_state(viewer, eye);
        T_EQ(state.look_at, foe->s.number);
        T_EQ(state.look_part, G_NameConfigstring("bone_chest"));
        T_ASSERT(lka_same((vec3_t){ 10, -20, 90 }, state.look_offset));
    }
    T_EQ(eye->s.look_at, 0u); /* each viewer's copy alone carries it */
    lka_call("LookAtNobody"); /* what it looks at stays */
    state = lka_state(0, eye);
    T_EQ(state.look_part, G_NameConfigstring("bone_chest"));
    lka_call("Reset");
    state = lka_state(0, eye);
    T_ASSERT(lka_nothing(&state));
    reset_entities();
}

/* The words 1.29.2 knows, in any case; one it does not know is the head's, and a text without a word does nothing. A
 * morphed form's Boneprops name its second head (Metamorphosis, a Druid's bear and crow). */
TEST(wc3_look_at, the_text_names_a_part_by_its_words) {
    static struct { cstring_t bone, props, part; } const names[] = {
        { "bone_head", NULL, "bone_head" },
        { "BONE_Chest", NULL, "bone_chest" },
        { "chest", NULL, "bone_head" },
        { "Bone_Head_Left", NULL, "bone_head" },
        { " bone_hand  left ", NULL, "bone_hand left" },
        { "bone_head", "alternate", "bone_head alternate" },
        { "bone_head", "alternate,left", "bone_head alternate left" },
        { "", "alternate", NULL },
        { "  ", NULL, NULL },
        { NULL, NULL, NULL },
    };
    lka_begin();
    edict_t *eye = lka_unit(0, LKA_X), *foe = lka_unit(0, LKA_FOE_X);
    FOR_LOOP(i, sizeof(names) / sizeof(*names)) {
        UnitProfile_t const profile = { .boneProps = names[i].props };
        eye->data.UnitProfile = &profile;
        G_FreeLookAt(eye);
        G_SetUnitLookAt(eye, names[i].bone, foe, &(vec3_t){ 0, 0, 90 });
        entityState_t const state = lka_state(0, eye);
        T_EQ(state.look_at, names[i].part ? foe->s.number : 0u);
        T_EQ(state.look_part, G_NameConfigstring(names[i].part));
    }
    eye->data.UnitProfile = NULL;
    reset_entities();
}

/* 1.29.2 keeps the part where the target was last. The slot of the target is another unit's some seconds later. */
TEST(wc3_look_at, a_removed_target_leaves_its_last_place) {
    lka_begin();
    edict_t *eye = lka_unit(0, LKA_X), *foe = lka_unit(0, LKA_FOE_X);
    uint32_t const number = foe->s.number;
    G_SetUnitLookAt(eye, "bone_head", foe, &(vec3_t){ 0, 0, 90 });
    foe->s.origin = (vec3_t){ -300, 200, 40 }; /* it went there after the call */
    foe->s.origin2 = (vec2_t){ -300, 200 };
    gi.LinkEntity(foe);
    lka_run(FRAMETIME);
    float const height = foe->s.origin.z;
    G_FreeEdict(foe);
    FOR_LOOP(reused, 2) {
        entityState_t const state = lka_state(0, eye);
        vec2_t const at = LookAtPoint(state.look_at);
        T_ASSERT(state.look_at & LOOK_AT_POINT);
        T_FEQ(at.x, -300.0f, 2.0f);
        T_FEQ(at.y, 200.0f, 2.0f);
        T_FEQ(state.look_offset[2], 90.0f + height, 1.0f);
        T_EQ(state.look_part, G_NameConfigstring("bone_head"));
        if (reused) break;
        level.time += 5000;
        T_EQ(lka_unit(0, 0)->s.number, number);
        lka_run(FRAMETIME);
    }
    reset_entities();
}

/* A dummy without a model is in nobody's snapshot, so the client could not find it. */
TEST(wc3_look_at, a_target_without_a_model_is_a_place) {
    lka_begin();
    edict_t *eye = lka_unit(0, LKA_X), *foe = lka_unit(0, LKA_FOE_X);
    foe->s.model = 0;
    foe->s.origin.z = 200.0f;
    G_SetUnitLookAt(eye, "bone_head", foe, &(vec3_t){ 0, 0, 50 });
    entityState_t const state = lka_state(0, eye);
    T_ASSERT(state.look_at & LOOK_AT_POINT);
    T_FEQ(LookAtPoint(state.look_at).x, LKA_FOE_X, 2.0f);
    T_EQ(state.look_offset[2], 250);
    reset_entities();
}

/* Player 1 stands by the unit and does not see what it looks at: the head would point at a hidden unit. */
TEST(wc3_look_at, a_viewer_is_not_told_of_a_target_in_its_fog) {
    lka_begin();
    edict_t *eye = lka_unit(0, LKA_X), *foe = lka_unit(0, LKA_FOE_X), *other = lka_unit(1, LKA_X - 100);
    FOR_LOOP(i, 2) level.alliances[i][1 - i] = 1u << ALLIANCE_PASSIVE;
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(1);
    eye->runtime.sight_radius.day = eye->runtime.sight_radius.night = 900.0f;
    other->runtime.sight_radius.day = other->runtime.sight_radius.night = 200.0f;
    G_SetUnitLookAt(eye, "bone_head", foe, &(vec3_t){ 0, 0, 90 });
    G_FowUpdate();
    T_ASSERT(G_FowPlayerCanSeeEntity(1, eye) && !G_FowPlayerCanSeeEntity(1, foe));
    entityState_t const own = lka_state(0, eye), theirs = lka_state(1, eye);
    T_EQ(own.look_at, foe->s.number);
    T_ASSERT(lka_nothing(&theirs));
    G_FowShutdown();
    reset_entities();
}

/* The attack of a tower aims its head and takes the place of what a script asked, for good. */
TEST(wc3_look_at, a_towers_attack_takes_over) {
    lka_begin();
    edict_t *tower = lka_unit(0, LKA_X), *foe = lka_unit(PLAYER_NEUTRAL_AGGRESSIVE, LKA_FOE_X), *decoy = lka_unit(0, 0);
    G_SetUnitFlag(tower, UNIT_FLAG_PAUSED, false);
    tower->aiflags |= AI_IMMOBILE;
    tower->unit_state->attack1 = (unitAttack_t){
        .type = ATK_NORMAL, .weapon = WPN_INSTANT, .damageBase = 10, .range = 800, .cooldown = 1.0f,
        .damagePoint = 0.3f, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
    };
    G_SetUnitLookAt(tower, "bone_chest", decoy, &(vec3_t){ 0, 0, 90 });
    lka_run(500);
    T_EQ(lka_state(0, tower).look_at, decoy->s.number); /* it looks for no target by itself yet */
    tower->runtime.acquisition_range = 900;
    lka_run(2000);
    entityState_t state = lka_state(0, tower);
    T_ASSERT(foe->health.value < 500);
    T_EQ(state.look_at, foe->s.number);
    T_EQ(state.look_part, 0);
    T_ASSERT(lka_same((vec3_t){ 0, 0, 0 }, state.look_offset));
    tower->runtime.acquisition_range = 0;
    G_FreeEdict(foe);
    lka_run(2000);
    state = lka_state(0, tower);
    T_ASSERT(lka_nothing(&state));
    reset_entities();
}

TEST(wc3_look_at, a_save_keeps_it) {
    cstring_t const filename = Test_TempPath("look-at.bin");
    lka_begin();
    T_ASSERT(run_test_jass(lka_script));
    lka_call("Look");
    T_ASSERT(WriteGame(filename));
    lka_call("Reset");
    T_ASSERT(ReadGame(filename));
    remove(filename);
    lookAt_t const *look = G_GetLookAt(lka_find(BZ_WC3_UNIT_FOOTMAN));
    T_NOT_NULL(look);
    if (look) {
        edict_t const *foe = lka_find(BZ_WC3_UNIT_PEASANT);
        T_STREQ(look->part, "bone_chest");
        T_EQ(look->target, foe->s.number);
        T_EQ(look->target_serial, foe->serial);
        T_FEQ(look->offset.z, 90.0f, 0.0f);
    }
    reset_entities();
}
#endif
