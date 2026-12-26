#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../skills/s_hit_clock.h"
#include "../units/death_timing.h"

/* Regression tests for issues #2803 (dead units/towers remaining rendered and
 * attacking) and #2798 (dead units looping their last animation and sounds). */

#define DUL_SEQ_SIZE 132 // bytes; on-disk MDX SEQS record
#define DUL_MODL_SIZE 372 // bytes; on-disk MDX MODL payload
#define DUL_SEQ_MAX 12 // clips; the most a test gives one model
#define DUL_FILE_MAX (4 + 12 + 8 + DUL_MODL_SIZE + 8 + DUL_SEQ_MAX * DUL_SEQ_SIZE) // bytes; synthetic MDX buffer

static __typeof__(gi.AccessAsset) dul_prev_access;
static uint8_t dul_file[DUL_FILE_MAX];
static uint32_t dul_file_size;
static char dul_model_path[64];

static bool dul_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (strcmp(path, dul_model_path) || (mode != GAME_ASSET_READ && mode != GAME_ASSET_READ_HEAD))
        return dul_prev_access(path, mode, io);
    uint32_t const size = mode == GAME_ASSET_READ ? dul_file_size : MIN(io->size, dul_file_size);
    io->bytes = gi.MemAlloc(size + 1);
    memcpy(io->bytes, dul_file, size);
    io->size = size;
    return true;
}

static void dul_chunk(uint32_t tag, uint32_t size) {
    memcpy(dul_file + dul_file_size, &tag, 4);
    memcpy(dul_file + dul_file_size + 4, &size, 4);
    dul_file_size += 8;
}

uint32_t test_register_model(cstring_t unique_name, testSeq_t const *seqs, uint32_t count) {
    uint32_t const version = 800;
    assert(count <= DUL_SEQ_MAX);
    memset(dul_file, 0, sizeof(dul_file));
    dul_file_size = 0;
    memcpy(dul_file, "MDLX", 4);
    dul_file_size = 4;
    dul_chunk(MAKEFOURCC('V','E','R','S'), 4);
    memcpy(dul_file + dul_file_size, &version, 4);
    dul_file_size += 4;
    dul_chunk(MAKEFOURCC('M','O','D','L'), DUL_MODL_SIZE);
    dul_file_size += DUL_MODL_SIZE;
    dul_chunk(MAKEFOURCC('S','E','Q','S'), count * DUL_SEQ_SIZE);
    FOR_LOOP(i, count) {
        uint32_t const interval[2] = { seqs[i].start, seqs[i].end };
        snprintf((char *)dul_file + dul_file_size, 80, "%s", seqs[i].name);
        memcpy(dul_file + dul_file_size + 80, interval, sizeof(interval));
        dul_file[dul_file_size + 92] = seqs[i].once; /* behind the interval and the move speed */
        memcpy(dul_file + dul_file_size + 96, &seqs[i].rarity, sizeof(seqs[i].rarity));
        dul_file_size += DUL_SEQ_SIZE;
    }
    snprintf(dul_model_path, sizeof(dul_model_path), "Units\\Test\\dul_%s.mdx", unique_name);
    dul_prev_access = gi.AccessAsset;
    gi.AccessAsset = dul_access_asset;
    uint32_t const index = (uint32_t)G_RegisterModel(dul_model_path);
    G_GetAnimation(index, "stand");
    gi.AccessAsset = dul_prev_access;
    return index;
}

static edict_t *dul_make_unit(uint32_t class_id, uint32_t player, float x, float y) {
    edict_t *u = alloc_test_unit(class_id, x, y);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->s.flags |= EF_UNIT;
    u->stand = unit_stand;
    u->die = unit_die;
    u->think = monster_think;
    u->health.value = u->health.max_value = 400.0f;
    u->mana.value = u->mana.max_value = 200.0f;
    u->collision = 16.0f;
    u->runtime.acquisition_range = 600.0f;
    u->unit_state->attack1.type = ATK_NORMAL;
    u->unit_state->attack1.weapon = WPN_NORMAL;
    u->unit_state->attack1.damageBase = 20;
    u->unit_state->attack1.numberOfDice = 1;
    u->unit_state->attack1.sidesPerDie = 1;
    u->unit_state->attack1.range = 128.0f;
    u->unit_state->attack1.cooldown = 1.0f;
    u->unit_state->attack1.damagePoint = 0.2f;
    u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR;
    return u;
}

static void dul_step(edict_t *u, uint32_t ticks) {
    FOR_LOOP(i, ticks) {
        level.time += FRAMETIME;
        level.framenum++;
        if (u->inuse && u->think) u->think(u);
    }
}

/* #2798: unit_die must stop every active looping entity sound (movement,
 * construction, repair, ambient, ability) immediately and dead units must not
 * re-arm movement loops when animation queries run. */
TEST(wc3_dead_unit_lifecycle, die_clears_looping_sound_and_blocks_movement_loop) {
    reset_entities();
    setup_test_world();
    edict_t *u = dul_make_unit(MAKEFOURCC('h','k','n','i'), 0, 0.0f, 0.0f);
    G_InitSounds(u);
    u->sound->movement = 77;
    u->s.sound = 91; /* non-movement loop such as building/repair/ambient */
    u->s.flags |= EF_FRAME_CLOCK;

    unit_die(u, NULL);

    T_EQ(u->s.sound, 0);
    T_ASSERT(!(u->s.flags & EF_FRAME_CLOCK));

    G_SetUnitAnimation(u, "walk");
    T_EQ(u->s.sound, 0);
}

/* #2798: Cloak of Flames (AIcf) and Disease Cloud (Aap1) must not re-apply
 * target art / looping effects or leave plague clouds attached to dead units. */
TEST(wc3_dead_unit_lifecycle, die_clears_cloak_of_flames_and_disease_cloud_effects) {
    static char const slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AIcf\"\nC;Y2;X2;K\"ANpi\"\nC;Y2;X3;K1\nC;Y2;X4;K\"ground,enemy,neutral\"\n"
        "C;Y2;X5;K160\nC;Y2;X6;K10\nC;Y2;X7;K0\nC;Y2;X8;K\"BIcf\"\n"
        "C;Y3;X1;K\"Aap1\"\nC;Y3;X2;K\"Aapl\"\nC;Y3;X3;K1\nC;Y3;X4;K\"ground,enemy\"\n"
        "C;Y3;X5;K160\nC;Y3;X6;K10\nC;Y3;X7;K2\nC;Y3;X8;K\"Bapl\"\n"
        "C;Y4;X1;K\"Apxf\"\nC;Y4;X2;K\"Apxf\"\nC;Y4;X3;K1\nC;Y4;X4;K\"ground,enemy\"\n"
        "C;Y4;X5;K400\nC;Y4;X6;K15\nC;Y4;X7;K5\nC;Y4;X8;K\"Bpxf\"\nE\n";
    slkTestData_t *rows = parse_slk_string(slk);
    reset_entities();
    setup_test_world();
    slkTestData_t *saved = G_SetSLKRows("AbilityData", rows);
    edict_t *hero = dul_make_unit(MAKEFOURCC('H','p','a','l'), 0, 0.0f, 0.0f);
    edict_t *abom = dul_make_unit(MAKEFOURCC('u','a','b','o'), 0, 128.0f, 0.0f);
    edict_t *phoenix_tower = dul_make_unit(MAKEFOURCC('h','g','t','w'), 0, 64.0f, 0.0f);
    edict_t *enemy = dul_make_unit(MAKEFOURCC('h','f','o','o'), 1, 40.0f, 0.0f);
    static UnitAbilities_t const hero_ab = { .abilList = "AIcf" };
    static UnitAbilities_t const abom_ab = { .abilList = "Aap1" };
    static UnitAbilities_t const px_ab = { .abilList = "Apxf" };
    hero->data.UnitAbilities = &hero_ab;
    abom->data.UnitAbilities = &abom_ab;
    phoenix_tower->data.UnitAbilities = &px_ab;
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','u','p','c'), 1);

    S_RunAbilityUpdates(hero);
    T_NOT_NULL(unit_findstatus(hero, MAKEFOURCC('B','I','c','f')));
    S_RunAbilityUpdates(abom);
    edict_t *cloud = NULL;
    FILTER_EDICTS(fx, fx->inuse && fx->goalentity == abom && fx->summon_ability == MAKEFOURCC('A','a','p','1')) cloud = fx;
    T_NOT_NULL(cloud);
    if (cloud) cloud->s.sound = 55;

    unit_die(hero, enemy);
    unit_die(abom, enemy);
    unit_die(phoenix_tower, enemy);
    /* Even after positive corpse life write (1.29.2), dead units stay inert. */
    G_SetHealth(hero, 100.0f);
    G_SetHealth(phoenix_tower, 100.0f);

    T_ASSERT(!cloud || !cloud->inuse);
    float const hp_before = enemy->health.value;
    FOR_LOOP(i, 15) {
        level.time += FRAMETIME;
        level.framenum++;
        S_RunAbilityUpdates(hero);
        S_RunAbilityUpdates(abom);
        S_RunAbilityUpdates(phoenix_tower);
    }
    T_NULL(unit_findstatus(hero, MAKEFOURCC('B','I','c','f')));
    T_FEQ(enemy->health.value, hp_before, 0.01f);
    G_SetSLKRows("AbilityData", saved);
    free_slk_rows(rows);
}

/* #2803: dead units and towers must never return to stand, acquire targets,
 * or attack even if a caller invokes unit_stand, G_UnitAcquire, order_attack,
 * or writes positive life via SetWidgetLife on the corpse. */
TEST(wc3_dead_unit_lifecycle, dead_unit_cannot_stand_acquire_or_attack) {
    reset_entities();
    setup_test_world();
    edict_t *tower = dul_make_unit(MAKEFOURCC('h','g','t','w'), 0, 0.0f, 0.0f);
    edict_t *enemy = dul_make_unit(MAKEFOURCC('h','f','o','o'), 1, 96.0f, 0.0f);
    static UnitBalance_t const tower_bal = { .isBuilding = true, .maxHealth = 500.0f };
    static UnitData_t const tower_data = { .id = MAKEFOURCC('h','g','t','w'), .death = 2.0f, .deathType = 2 };
    tower->data.UnitBalance = &tower_bal;
    tower->data.UnitData = &tower_data;
    tower->s.flags |= EF_BUILDING;
    tower->runtime.flags |= UNIT_BALANCE_BUILDING;
    tower->aiflags |= AI_IMMOBILE;
    tower->goalentity = enemy;
    tower->orders->holding_position = true;
    tower->orders->attack_ordered = true;

    unit_die(tower, enemy);
    T_NULL(tower->goalentity);
    T_ASSERT(!tower->orders->holding_position);
    T_ASSERT(!tower->orders->attack_ordered);

    /* Positive corpse life write (valid in 1.29.2) must never revive or re-arm combat. */
    G_SetHealth(tower, 100.0f);
    T_ASSERT(M_IsDead(tower));
    T_ASSERT(!S_AttackCanTarget(tower, enemy));

    umove_t const *death_move = tower->currentmove;
    unit_stand(tower);
    T_ASSERT(tower->currentmove == death_move);
    unit_stand_no_queue(tower);
    T_ASSERT(tower->currentmove == death_move);
    G_UnitAcquire(tower);
    T_ASSERT(tower->currentmove == death_move);
    T_NULL(tower->goalentity);
    order_attack(tower, enemy);
    T_ASSERT(tower->currentmove == death_move);
    T_NULL(tower->goalentity);

    float const enemy_hp = enemy->health.value;
    dul_step(tower, 10);
    T_FEQ(enemy->health.value, enemy_hp, 0.01f);
}

/* #2803: SetWidgetLife uses 0.405 for units (0.401 for destructables, t_widget_death_events.c),
 * BlzSetUnitRealField(UNIT_RF_HP) kills at <= 0.405, and Unholy Frenzy drain
 * kills cleanly instead of leaving HP <= 0 without calling unit_die. */
TEST(wc3_dead_unit_lifecycle, widget_life_blz_hp_and_unholy_frenzy_kill_cleanly) {
    static cstring_t const slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\n"
        "C;Y2;X1;K\"B009\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\n"
        "E\n";
    slkTestData_t *rows = parse_slk_string(slk);
    reset_entities();
    setup_test_world();
    slkTestData_t *saved = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer u_deaths = 0\n"
        "  integer d_deaths = 0\n"
        "endglobals\n"
        "function on_u_death takes nothing returns nothing\n"
        "  set u_deaths = u_deaths + 1\n"
        "endfunction\n"
        "function on_d_death takes nothing returns nothing\n"
        "  set d_deaths = d_deaths + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit u1 = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit u2 = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  local destructable d = CreateDestructable('B009', 128.0, 0.0, 0.0, 1.0, 0)\n"
        "  local trigger t1 = CreateTrigger()\n"
        "  local trigger t2 = CreateTrigger()\n"
        "  local trigger td = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t1, u1, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(t1, function on_u_death)\n"
        "  call TriggerRegisterUnitEvent(t2, u2, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(t2, function on_u_death)\n"
        "  call TriggerRegisterDeathEvent(td, d)\n"
        "  call TriggerAddAction(td, function on_d_death)\n"
        "  call SetWidgetLife(u1, 0.4051)\n"
        "  call BJassAssert(not IsUnitType(u1, UNIT_TYPE_DEAD) and u_deaths == 0, \"0.4051 stays alive\")\n"
        "  call SetWidgetLife(u1, 0.405)\n"
        "  call BJassAssert(IsUnitType(u1, UNIT_TYPE_DEAD) and GetWidgetLife(u1) == 0.0 and u_deaths == 1, \"0.405 kills unit\")\n"
        "  call SetWidgetLife(u1, 100.0)\n"
        "  call BJassAssert(IsUnitType(u1, UNIT_TYPE_DEAD) and GetWidgetLife(u1) == 100.0 and u_deaths == 1, \"corpse stores life\")\n"
        "  call BlzSetUnitRealField(u2, ConvertUnitRealField('uhpc'), 0.405)\n"
        "  call BJassAssert(IsUnitType(u2, UNIT_TYPE_DEAD) and GetWidgetLife(u2) == 0.0 and u_deaths == 2, \"BlzSetUnitRealField kills unit\")\n"
        "  call SetWidgetLife(d, 0.405)\n"
        "  call BJassAssert(GetWidgetLife(d) > 0.0 and d_deaths == 0, \"destructable survives 0.405\")\n"
        "  call SetWidgetLife(d, 0.0)\n"
        "  call BJassAssert(GetWidgetLife(d) == 0.0, \"destructable dies at 0\")\n"
        "endfunction\n"));
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
    T_ASSERT(!jass_rterror_pending(level.vm));

    /* Unholy Frenzy drain kills cleanly through unit_die and stops on a corpse. */
    static char const uhf_slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
        "C;Y2;X1;K\"Auhf\"\nC;Y2;X2;K\"Auhf\"\nC;Y2;X3;K1\nC;Y2;X4;K0.75\nC;Y2;X5;K4\nE\n";
    slkTestData_t *uhf_rows = parse_slk_string(uhf_slk);
    slkTestData_t *saved_ab = G_SetSLKRows("AbilityData", uhf_rows);
    static UnitData_t const uhf_data = { .id = MAKEFOURCC('h','f','o','o'), .death = 1.0f, .deathType = 3 };
    edict_t *victim = dul_make_unit(MAKEFOURCC('h','f','o','o'), 0, 256.0f, 0.0f);
    victim->data.UnitData = &uhf_data;
    victim->health.value = 0.6f;
    victim->mana.value = 50.0f;
    static status_application_t const app = { .buff = "BUhf", .level = 1, .duration = 10.0f, .source_ability = MAKEFOURCC('A','u','h','f'), .data = MAKEFOURCC('A','u','h','f'), .rank = 1 };
    T_NOT_NULL(unit_applystatus(victim, &app));
    FOR_LOOP(i, 5) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntity(victim);
    }
    T_ASSERT(victim->svflags & SVF_DEADMONSTER);
    T_FEQ(victim->health.value, 0.0f, 0.001f);

    /* Dead unit with positive corpse life must not regenerate mana. */
    G_SetHealth(victim, 100.0f);
    victim->mana.value = 10.0f;
    victim->unit_state->mana_regen_bonus = 10.0f;
    level.time += FRAMETIME;
    level.framenum++;
    G_RunManaRegen(victim, FRAMETIME / 1000.0f);
    T_FEQ(victim->mana.value, 10.0f, 0.001f);
    G_SetSLKRows("AbilityData", saved_ab);
    free_slk_rows(uhf_rows);
}

/* #2798 & #2803: models lacking Death (even without exact "Stand") hide
 * visually on death while keeping their authored corpse lifetime; models with
 * Death but no Decay play Death once (never looping) and hide on Decay. */
TEST(wc3_dead_unit_lifecycle, missing_death_or_decay_clips_hide_and_never_loop) {
    static testSeq_t const seqs_no_death[] = {
        { "Birth", 100, 500 },
        { "Attack", 600, 900 },
    };
    static testSeq_t const seqs_no_decay[] = {
        { "Stand", 100, 500 },
        { "Death", 600, 800 },
    };
    static UnitData_t const corpse_data = { .id = MAKEFOURCC('h','f','o','o'), .death = 0.2f, .deathType = 3 };
    reset_entities();
    setup_test_world();
    game.constants.decayTime = 0.2f;
    game.constants.boneDecayTime = 0.2f;

    uint32_t const mdl_no_death = test_register_model("nodeath", seqs_no_death, 2);
    uint32_t const mdl_no_decay = test_register_model("nodecay", seqs_no_decay, 2);
    T_ASSERT(mdl_no_death != 0 && mdl_no_decay != 0);

    /* 1. Model with "Stand 1" + "Attack" and NO "Death": hides immediately on
     * death, holds frame, and still follows death + decay lifetime (retail 1.29.2). */
    edict_t *u1 = dul_make_unit(MAKEFOURCC('h','f','o','o'), 0, 0.0f, 0.0f);
    u1->s.model = mdl_no_death;
    u1->data.UnitData = &corpse_data;
    G_SetUnitAnimation(u1, "attack");
    u1->s.frame = 700;
    unit_die(u1, NULL);

    T_ASSERT(u1->s.renderfx & RF_HIDDEN);
    T_ASSERT(u1->aiflags & AI_HOLD_FRAME);
    dul_step(u1, 1);
    T_ASSERT(u1->inuse); /* handle lives through authored death + decay */
    T_EQ(u1->s.frame, 700);
    dul_step(u1, 10);
    T_ASSERT(!u1->inuse); /* freed on schedule */

    /* 2. Model with "Stand" + "Death" and NO "Decay": plays Death once without
     * wrapping, then hides on entering Decay and frees on schedule. */
    static UnitData_t const long_death_data = { .id = MAKEFOURCC('h','f','o','o'), .death = 0.5f, .deathType = 3 };
    edict_t *u2 = dul_make_unit(MAKEFOURCC('h','f','o','o'), 0, 128.0f, 0.0f);
    u2->s.model = mdl_no_decay;
    u2->data.UnitData = &long_death_data;
    G_SetUnitAnimation(u2, "stand");
    unit_die(u2, NULL);

    T_ASSERT(!(u2->s.renderfx & RF_HIDDEN));
    T_EQ(u2->s.frame, 600);
    uint32_t prev = u2->s.frame;
    FOR_LOOP(i, 4) {
        dul_step(u2, 1);
        T_ASSERT(u2->inuse);
        T_ASSERT(u2->s.frame >= prev); /* monotonic, never wraps back to 600 */
        prev = u2->s.frame;
    }
    T_EQ(u2->s.frame, 799); /* held on final Death frame while waiting for death_deadline */

    /* Cross death_deadline -> Decay (no Decay clip -> hidden + held). */
    dul_step(u2, 2);
    T_ASSERT(u2->inuse);
    T_ASSERT(u2->s.renderfx & RF_HIDDEN);
    T_ASSERT(u2->aiflags & AI_HOLD_FRAME);
    dul_step(u2, 10);
    T_ASSERT(!u2->inuse);
}

/* #2803: paused units still decay and are removed on the same schedule as
 * unpaused units (measured in retail 1.29.2 for hfoo, hgyr, hwtw). */
TEST(wc3_dead_unit_lifecycle, paused_dead_units_still_decay_and_free) {
    static UnitData_t const foot_data = { .id = MAKEFOURCC('h','f','o','o'), .death = 0.2f, .deathType = 3 };
    static UnitData_t const fly_data = { .id = MAKEFOURCC('h','g','y','r'), .death = 0.2f, .deathType = 0 };
    reset_entities();
    setup_test_world();
    game.constants.decayTime = 0.2f;
    game.constants.boneDecayTime = 0.2f;

    edict_t *foot = dul_make_unit(MAKEFOURCC('h','f','o','o'), 0, 0.0f, 0.0f);
    foot->data.UnitData = &foot_data;
    G_PauseUnit(foot, true);
    unit_die(foot, NULL);

    edict_t *flyer = dul_make_unit(MAKEFOURCC('h','g','y','r'), 0, 128.0f, 0.0f);
    flyer->data.UnitData = &fly_data;
    G_PauseUnit(flyer, true);
    unit_die(flyer, NULL);

    FOR_LOOP(i, 12) {
        level.time += FRAMETIME;
        level.framenum++;
        if (foot->inuse) foot->think(foot);
        if (flyer->inuse) flyer->think(flyer);
    }
    T_ASSERT(!foot->inuse);
    T_ASSERT(!flyer->inuse);
}

/* #2803: a building destroyed in sight must not stand in the fog as a known building once its tile returns there. What
 * the player saw of its remains stays as a still picture without a dot, and goes when they go (#3249, last_seen.c). */
TEST(wc3_dead_unit_lifecycle, a_building_seen_to_die_is_only_its_remains_in_the_fog) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);

    edict_t *b = dul_make_unit(MAKEFOURCC('h','w','t','w'), 1, 512.0f, 512.0f);
    b->s.model = 1;
    b->s.flags |= EF_BUILDING;
    b->runtime.flags |= UNIT_BALANCE_BUILDING;
    edict_t *scout = dul_make_unit(MAKEFOURCC('h','f','o','o'), 0, 512.0f, 384.0f);
    entityState_t state;

    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 400.0f;
    G_FowUpdate();
    T_ASSERT(globals.CanSeeEntity(0, b));

    unit_die(b, NULL);
    G_FowUpdate();
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 0.0f;
    G_FowUpdate();
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, b));
    T_ASSERT(G_LastLook(0, b) && G_LastLook(0, b)->remains);
    T_ASSERT(globals.RecallEntity(0, b, &state));
    T_EQ(EFX_GAME_VARIANT_GET(state.effect_flags), WC3_MINIMAP_CONTACT_NONE);
    G_FreeEdict(b);
    FOR_LOOP(i, globals.num_edicts) T_ASSERT(!g_edicts[i].inuse || !G_IsLeftPicture(&g_edicts[i]));
    G_FowShutdown();
}
#endif
