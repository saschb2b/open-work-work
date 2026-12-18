#ifdef BZ_TESTS
/*
 * t_projectile_presentation.c — 1.29.2 projectile scaling (scaleBull / uscb),
 * unscaled model-space launch origins, and first-frame visual origin seeding (#2763).
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

static edict_t *pp_unit(uint32_t id, uint32_t player, float x, float y, float facing_deg,
                        float scale, bool building, UnitUI_t const *ui, UnitWeapons_t const *weapons,
                        UnitProfile_t const *profile, unitAttack_t const *atk) {
    edict_t *u = make_combat_unit(id, 500.0f, x, y);
    u->s.player = player;
    u->s.origin.z = CM_GetHeightAtPoint(x, y);
    u->s.scale = scale;
    u->s.angle = u->facing = facing_deg * (float)M_PI / 180.0f;
    u->think = monster_think;
    u->targtype = TARG_GROUND;
    u->collision = building ? 64.0f : 16.0f;
    if (building) u->aiflags |= AI_IMMOBILE;
    u->unit_state->defense_type = 7;
    u->unit_state->armor_value = 0.0f;
    if (ui) u->data.UnitUI = ui;
    if (weapons) u->data.UnitWeapons = weapons;
    if (profile) u->data.UnitProfile = profile;
    if (atk) u->unit_state->attack1 = *atk;
    else u->unit_state->attack1.type = ATK_NONE;
    u->unit_state->attack2.type = ATK_NONE;
    gi.LinkEntity(u);
    return u;
}

static void pp_setup(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    level.framenum = 10;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
}

static edict_t *pp_find_missile(edict_t const *owner) {
    FILTER_EDICTS(e, e->inuse && e->owner == owner && e->movetype == MOVETYPE_FLYMISSILE) return e;
    return NULL;
}

/* Issue a real attack order and advance frames until `shooter` spawns its projectile. */
static edict_t *pp_fire_attack(edict_t *shooter, edict_t *target) {
    order_attack(shooter, target);
    FOR_LOOP(i, 10) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntity(shooter);
        edict_t *m = pp_find_missile(shooter);
        if (m) return m;
    }
    return NULL;
}

/* Retail 1.29.2: scaleBull ('uscb') scales both attack and spell missiles by the shooter's live
 * s.scale (modelScale or SetUnitScale) when enabled, and keeps them at 1.0 when disabled. */
TEST(wc3_projectile_presentation, scale_projectiles_follows_uscb_and_live_scale) {
    UnitUI_t ui_scale = { .modelScale = 2.0f, .scaleProjectiles = true };
    UnitUI_t ui_small = { .modelScale = 0.4f, .scaleProjectiles = true };
    UnitUI_t ui_fixed = { .modelScale = 2.0f, .scaleProjectiles = false };
    UnitWeapons_t weapons = { .attacksEnabled = 1, .acquisitionRange = 900 };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','g','t','w'), .attack[0] = { .speed = 900.0f, .homing = true } };
    unitAttack_t atk = { .type = ATK_PIERCE, .weapon = WPN_MISSILE, .damageBase = 10, .range = 900,
                         .rangeBuffer = 250, .cooldown = 2.0f, .damagePoint = 0.1f, .backswingPoint = 0.1f,
                         .targetsAllowed = WC3_TARGET_FLAG_GROUND,
                         .projectile = { .speed = 900.0f, .model = 1 } };
    edict_t *target, *shooter, *missile;
    umove_t spell_move = { .animation = "Stand" };

    pp_setup();
    target = pp_unit(MAKEFOURCC('h','f','o','o'), 1, 600.0f, 0.0f, 180.0f, 1.0f, false, NULL, NULL, NULL, NULL);

    /* Scaled-up tower with uscb=1 -> projectile scale 2.0. */
    shooter = pp_unit(MAKEFOURCC('h','g','t','w'), 0, 0.0f, 0.0f, 270.0f, 2.0f, true, &ui_scale, &weapons, &profile, &atk);
    missile = pp_fire_attack(shooter, target);
    T_NOT_NULL(missile);
    if (missile) T_FEQ(missile->s.scale, 2.0f, 0.001f);

    /* Scaled-down tower with uscb=1 -> projectile scale 0.4. */
    shooter = pp_unit(MAKEFOURCC('h','g','t','w'), 0, 0.0f, 128.0f, 270.0f, 0.4f, true, &ui_small, &weapons, &profile, &atk);
    missile = pp_fire_attack(shooter, target);
    T_NOT_NULL(missile);
    if (missile) T_FEQ(missile->s.scale, 0.4f, 0.001f);

    /* Scaled-up tower with uscb=0 -> projectile stays at 1.0. */
    shooter = pp_unit(MAKEFOURCC('h','g','t','w'), 0, 0.0f, 256.0f, 270.0f, 2.0f, true, &ui_fixed, &weapons, &profile, &atk);
    missile = pp_fire_attack(shooter, target);
    T_NOT_NULL(missile);
    if (missile) T_FEQ(missile->s.scale, 1.0f, 0.001f);

    /* Runtime scale change (SetUnitScale) on a mobile ranged unit with uscb=1 -> inherits live s.scale. */
    shooter = pp_unit(MAKEFOURCC('e','a','r','c'), 0, 0.0f, 0.0f, 0.0f, 2.5f, false, &ui_scale, &weapons, &profile, &atk);
    missile = pp_fire_attack(shooter, target);
    T_NOT_NULL(missile);
    if (missile) T_FEQ(missile->s.scale, 2.5f, 0.001f);

    /* Unit-targeted spell missiles (e.g. Storm Bolt AHtb) also honor uscb in 1.29.2. */
    shooter = pp_unit(MAKEFOURCC('H','m','k','g'), 0, 0.0f, -256.0f, 0.0f, 2.0f, false, &ui_scale, NULL, NULL, NULL);
    missile = S_SpawnUnitTargetSpellMissile(shooter, MAKEFOURCC('A','H','t','b'), target, 500.0f, &spell_move);
    T_NOT_NULL(missile);
    if (missile) T_FEQ(missile->s.scale, 2.0f, 0.001f);

    shooter = pp_unit(MAKEFOURCC('H','m','k','g'), 0, 0.0f, -384.0f, 0.0f, 2.0f, false, &ui_fixed, NULL, NULL, NULL);
    missile = S_SpawnUnitTargetSpellMissile(shooter, MAKEFOURCC('A','H','t','b'), target, 500.0f, &spell_move);
    T_NOT_NULL(missile);
    if (missile) T_FEQ(missile->s.scale, 1.0f, 0.001f);

    reset_entities();
}

/* Retail 1.29.2: (launchX, launchY, launchZ) rotates by the shooter's facing (BuildingAngle=270
 * for stationary towers, +launchY forward, +launchX right) and does NOT scale with s.scale. */
TEST(wc3_projectile_presentation, launch_origin_rotates_by_facing_without_model_scaling) {
    entityState_t tower_big = { .origin = { 100.0f, 200.0f, 10.0f }, .angle = 270.0f * (float)M_PI / 180.0f, .scale = 2.0f };
    entityState_t tower_small = { .origin = { 100.0f, 200.0f, 10.0f }, .angle = 270.0f * (float)M_PI / 180.0f, .scale = 0.5f };
    entityState_t archer_big = { .origin = { 0.0f, 0.0f, 0.0f }, .angle = 0.0f, .scale = 2.0f };
    /* Model space: +X = launchY (100), -Y = launchX (+50 -> -50), +Z = launchZ (160). */
    vec3_t const local = { 100.0f, -50.0f, 160.0f };
    mat4_t m_big, m_small, m_archer;
    vec3_t p_big, p_small, p_archer;

    M_GetEntityMatrix(&tower_big, &m_big);
    M_GetEntityMatrix(&tower_small, &m_small);
    M_GetEntityMatrix(&archer_big, &m_archer);
    p_big = Matrix4_multiply_vector3(&m_big, &local);
    p_small = Matrix4_multiply_vector3(&m_small, &local);
    p_archer = Matrix4_multiply_vector3(&m_archer, &local);

    /* Facing 270 deg (south): +launchY(100) -> -Y, +launchX(50) -> -X (west/right), +launchZ(160) -> +Z. */
    T_FEQ(p_big.x, 50.0f, 0.01f);
    T_FEQ(p_big.y, 100.0f, 0.01f);
    T_FEQ(p_big.z, 170.0f, 0.01f);
    T_FEQ(p_small.x, p_big.x, 0.01f);
    T_FEQ(p_small.y, p_big.y, 0.01f);
    T_FEQ(p_small.z, p_big.z, 0.01f);

    /* Facing 0 deg (east): +launchY(100) -> +X, +launchX(50) -> -Y (south/right), +launchZ(160) -> +Z. */
    T_FEQ(p_archer.x, 100.0f, 0.01f);
    T_FEQ(p_archer.y, -50.0f, 0.01f);
    T_FEQ(p_archer.z, 160.0f, 0.01f);
}

/* G_LaunchMissile advances simulation s.origin immediately on the damage-point tick (#1538),
 * while snapshots seed the launch origin hidden on frame 0 and deliver smooth 1-tick steps
 * all the way into impact without altering the impact tick. */
TEST(wc3_projectile_presentation, fast_tower_missile_seeds_launch_origin_and_glides_to_impact) {
    UnitUI_t ui = { .modelScale = 1.0f, .scaleProjectiles = true };
    UnitWeapons_t weapons = { .attacksEnabled = 1, .acquisitionRange = 900 };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','g','t','w'), .attack[0] = { .speed = 1800.0f, .homing = true } };
    unitAttack_t atk = { .type = ATK_PIERCE, .weapon = WPN_MISSILE, .damageBase = 25, .range = 900,
                         .rangeBuffer = 250, .cooldown = 5.0f, .damagePoint = 0.1f, .backswingPoint = 0.1f,
                         .targetsAllowed = WC3_TARGET_FLAG_GROUND, .origin = { 0.0f, 0.0f, 145.0f },
                         .projectile = { .speed = 1800.0f, .model = 1 } };
    edict_t *tower, *target, *missile;
    entityState_t snap;
    float launch_z;

    pp_setup();
    tower = pp_unit(MAKEFOURCC('h','g','t','w'), 0, 0.0f, 0.0f, 270.0f, 1.0f, true, &ui, &weapons, &profile, &atk);
    target = pp_unit(MAKEFOURCC('h','f','o','o'), 1, 500.0f, 0.0f, 180.0f, 1.0f, false, NULL, NULL, NULL, NULL);
    launch_z = tower->s.origin.z + 145.0f;

    /* Launch frame: sim steps ~180u ahead (#1538), snapshot seeds exact tower launch origin hidden. */
    missile = pp_fire_attack(tower, target);
    T_NOT_NULL(missile);
    if (!missile) { reset_entities(); return; }
    T_ASSERT(missile->s.origin.x > 150.0f); /* simulation stepped on launch tick (#1538) */
    snap = missile->s;
    globals.CustomizeEntity(0, missile, &snap);
    T_FEQ(snap.origin.x, 0.0f, 0.01f);
    T_FEQ(snap.origin.z, launch_z, 0.01f);
    T_ASSERT((snap.renderfx & RF_HIDDEN) != 0);

    /* Next frame: sim advances to ~360u; snapshot exposes step 1 (~180u) visibly so client lerps 0->180. */
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntity(missile);
    T_FEQ(target->health.value, 500.0f, 0.001f);
    snap = missile->s;
    globals.CustomizeEntity(0, missile, &snap);
    T_ASSERT(snap.origin.x > 150.0f && snap.origin.x < 210.0f);
    T_ASSERT((snap.renderfx & RF_HIDDEN) == 0);

    /* Impact frame: simulation hits on exact #1538 tick; snapshot delivers step 2 (~360u) while missile finishes glide. */
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntity(missile);
    T_ASSERT(target->health.value < 500.0f); /* damage resolved on exact simulation tick */
    T_ASSERT(missile->inuse);
    T_EQ(missile->movetype, MOVETYPE_NONE);
    snap = missile->s;
    globals.CustomizeEntity(0, missile, &snap);
    T_ASSERT(snap.origin.x > 320.0f && snap.origin.x < 400.0f);
    T_ASSERT((snap.renderfx & RF_HIDDEN) == 0);

    /* Arrival frame: final visual snapshot reaches target (500u) so client lerps 360->500 into the target. */
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntity(missile);
    T_ASSERT(missile->inuse);
    snap = missile->s;
    globals.CustomizeEntity(0, missile, &snap);
    T_FEQ(snap.origin.x, 500.0f, 0.1f);
    T_ASSERT((snap.renderfx & RF_HIDDEN) == 0);

    /* Cleanup frame: visual presentation completes and frees cleanly. */
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntity(missile);
    T_ASSERT(!missile->inuse);

    reset_entities();
}

/* Point-blank hit within one tick of the launch point still resolves and frees on frame 0 (#1538). */
TEST(wc3_projectile_presentation, point_blank_hit_frees_immediately_without_orphan_seed) {
    UnitUI_t ui = { .modelScale = 1.0f, .scaleProjectiles = true };
    UnitWeapons_t weapons = { .attacksEnabled = 1, .acquisitionRange = 900 };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','g','t','w'), .attack[0] = { .speed = 1800.0f, .homing = true } };
    unitAttack_t atk = { .type = ATK_PIERCE, .weapon = WPN_MISSILE, .damageBase = 25, .range = 900,
                         .rangeBuffer = 250, .cooldown = 5.0f, .damagePoint = 0.1f, .backswingPoint = 0.1f,
                         .targetsAllowed = WC3_TARGET_FLAG_GROUND,
                         .projectile = { .speed = 1800.0f, .model = 1 } };
    edict_t *tower, *target;

    pp_setup();
    tower = pp_unit(MAKEFOURCC('h','g','t','w'), 0, 0.0f, 0.0f, 270.0f, 1.0f, true, &ui, &weapons, &profile, &atk);
    target = pp_unit(MAKEFOURCC('h','f','o','o'), 1, 100.0f, 0.0f, 180.0f, 1.0f, false, NULL, NULL, NULL, NULL);

    order_attack(tower, target);
    FOR_LOOP(i, 5) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntity(tower);
        if (target->health.value < 500.0f) break;
    }
    T_ASSERT(target->health.value < 500.0f);
    T_NULL(pp_find_missile(tower));
    FILTER_EDICTS(e, e->inuse && e->owner == tower) {
        T_ASSERT(!(e->aiflags & AI_PROJECTILE_DEATH_PRESENTATION));
    }

    reset_entities();
}

/* Modeled projectile with an authored Death sequence glides into impact, then plays Death at the target. */
TEST(wc3_projectile_presentation, death_sequence_plays_after_visual_arrival) {
    UnitUI_t ui = { .modelScale = 1.0f, .scaleProjectiles = true };
    UnitWeapons_t weapons = { .attacksEnabled = 1, .acquisitionRange = 900 };
    UnitProfile_t profile = { .id = MAKEFOURCC('h','c','t','w'), .attack[0] = { .speed = 1800.0f, .homing = true } };
    unitAttack_t atk = { .type = ATK_PIERCE, .weapon = WPN_MISSILE, .damageBase = 25, .range = 900,
                         .rangeBuffer = 250, .cooldown = 5.0f, .damagePoint = 0.1f, .backswingPoint = 0.1f,
                         .targetsAllowed = WC3_TARGET_FLAG_GROUND,
                         .projectile = { .speed = 1800.0f } };
    edict_t *tower, *target, *missile;
    uint32_t model;
    entityState_t snap;

    pp_setup();
    model = G_RegisterModel("TestUI\\Models\\anim_projectile.mdx");
    atk.projectile.model = model;
    tower = pp_unit(MAKEFOURCC('h','c','t','w'), 0, 0.0f, 0.0f, 270.0f, 1.0f, true, &ui, &weapons, &profile, &atk);
    target = pp_unit(MAKEFOURCC('h','f','o','o'), 1, 300.0f, 0.0f, 180.0f, 1.0f, false, NULL, NULL, NULL, NULL);

    /* Launch frame: sim at 180u, hidden seed at 0u. */
    missile = pp_fire_attack(tower, target);
    T_NOT_NULL(missile);
    if (!missile) { reset_entities(); return; }

    /* Next frame: sim hits (300u - 180u = 120u < 180u). Death flag/anim set on edict, snapshot delivers 180u. */
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntity(missile);
    T_ASSERT(target->health.value < 500.0f);
    T_ASSERT(missile->inuse);
    T_ASSERT(missile->aiflags & AI_PROJECTILE_DEATH_PRESENTATION);
    T_STREQ(missile->animation->name, "Death");
    snap = missile->s;
    globals.CustomizeEntity(0, missile, &snap);
    T_ASSERT(snap.origin.x > 150.0f && snap.origin.x < 210.0f);

    /* Arrival frame: visual glide arrives at target (300u). */
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntity(missile);
    T_ASSERT(missile->inuse);
    snap = missile->s;
    globals.CustomizeEntity(0, missile, &snap);
    T_FEQ(snap.origin.x, 300.0f, 0.1f);

    /* Advance until Death finishes and frees cleanly. */
    FOR_LOOP(i, 20) {
        if (!missile->inuse) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntity(missile);
    }
    T_ASSERT(!missile->inuse);

    reset_entities();
}
#endif
